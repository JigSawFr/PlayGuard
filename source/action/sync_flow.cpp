// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/sync_flow.hpp"

#include "action/agent_finals_logic.hpp"

#include <algorithm>
#include <atomic>
#include <format>
#include <aurore.hpp>
#include <aurore/extern/nlohmann/json.hpp>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <ctime>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

#include <aurore/cadran/ui/hooks.hpp>

#include "action/breaks_flow.hpp"
#include "action/week_budget_flow.hpp"
#include "action/game_scan.hpp"
#include "action/ha_update_flow.hpp"
#include "action/play_data.hpp"
#include "action/session_pause.hpp"
#include "action/sync_icons.hpp"
#include "action/title_names.hpp"
#include "action/sync_orders.hpp"
#include "action/sys_update_flow.hpp"
#include "app.hpp"
#include "core/console_info.h"
#include "bl_net.h"
#include "bl_tls.h"
#include "sync/sync_games.h"
#include "sync/sync_notices.h"
#include "sync/sync_state.h"
#include "sync/sync_system.h"
#include "ui/app_hooks.hpp"
#include "ui/play_ui.hpp"
#include "bl_relay_nx.h"
#include "util/agent_client.hpp"
#include "util/doc_buffer.hpp"
#include "util/lingering.hpp"
#include "util/config.hpp"
#include "util/diagnostics.hpp"
#include "util/game_cache.hpp"
#include "util/nro.hpp"
#include "util/paths.hpp"
#include "util/profiles.hpp"
#include "util/sync_files.hpp"
#include "util/title_id.hpp"
#include "util/klog.hpp"

namespace sync_flow
{

namespace
{
using Clock = std::chrono::steady_clock;

constexpr size_t LOG_LINES = 100;
constexpr size_t REPORT_MAX = 128 * 1024;
constexpr auto FETCH_EVERY = std::chrono::minutes(5);
constexpr auto ACCOUNTS_FRESH = std::chrono::minutes(15);
constexpr auto EXIT_WAIT = std::chrono::seconds(4);
// The largest document a builder is let grow to (a console with hundreds of games).
constexpr size_t DOC_LIMIT = 1024 * 1024;
constexpr int AGENT_POLL_MS = 100;
// The agent's link turns about every second; a connection's timeouts can
// hold one turn some twenty seconds. A minute without one: it is stuck.
constexpr uint64_t AGENT_QUIET_MS = 60000;
constexpr size_t AGENT_REPORT_LINES = 20;   // the agent's last lines in a report
constexpr size_t WATCHDOG_REPORT_LINES = 6;  // its watchdog's, from the SD card
constexpr auto PROBE_EVERY = std::chrono::seconds(5);
constexpr auto INTEGRATION_EVERY = std::chrono::seconds(30);
constexpr auto SPACE_EVERY = std::chrono::minutes(5);
constexpr size_t GAMES_MAX = 64 * 1024;   // the agent's slot (AGENT_DOC_LARGE): the most played that fit

// `text` with the broker's name as "<broker>": the lines logged go into the
// session file, which a report sent online carries, and the reports are
// public (the Remote access screen's own log keeps the name).
std::string without_broker(std::string text, const char* host)
{
    const size_t n = std::strlen(host);
    for (size_t at; n && (at = text.find(host)) != std::string::npos;) text.replace(at, n, "<broker>");
    return text;
}

// What the UI thread and the worker share. The worker never calls into
// Aurore but aurore::sync() and the logger; the UI never calls the engine.
struct Shared
{
    std::mutex m;
    std::condition_variable cv;
    bool stop = false, wake = false, finished = false;

    // UI -> worker
    bool reconf = false;
    SyncConf conf{};
    bool sync_now = false, state_changed = false, activity_changed = false, discovery_changed = false;
    std::string state, activity, system;    // the documents the engine publishes
    SyncDevice device{};                    // the console, for the discovery's device
    Clock::time_point state_at{};
    std::vector<std::string> profiles;
    std::map<std::string, std::pair<std::string, bool>> pubs;   // sub -> payload, retained (sent once online)
    std::deque<std::pair<uint32_t, SyncOutcome>> done;
    std::atomic<bool> read_only{ false };
    uint64_t posix_base = 0;
    Clock::time_point posix_at{};

    // worker -> UI
    std::deque<sync_orders::Order> orders;
    bool conf_saved = false;
    SyncConf saved{};
    bool integration_got = false;
    std::string integration;   // the Home Assistant integration's document ("" cleared)
    bool state_wanted = false;
    SyncStatus status{};
    size_t pending = 0;
    std::deque<std::string> log;
};

// ---- the worker (its own thread) ----

size_t copy_out(const std::string& doc, char* out, size_t cap)
{
    if (doc.size() >= cap && !doc.empty())
        aurore::Logger::warning("sync: a document of {} bytes does not fit the link's buffer of {}: not sent", doc.size(), cap);
    if (doc.empty() || doc.size() >= cap) return 0;
    std::memcpy(out, doc.data(), doc.size());
    return doc.size();
}

size_t host_state(void* ctx, char* out, size_t cap)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    // Older than a few seconds (Home Assistant's "Sync now", a reconnection):
    // the UI reads the console again and the newer state follows.
    if (Clock::now() - sh->state_at > std::chrono::seconds(5)) sh->state_wanted = true;
    return copy_out(sh->state, out, cap);
}

size_t host_activity(void* ctx, char* out, size_t cap)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    return copy_out(sh->activity, out, cap);
}

size_t host_system(void* ctx, char* out, size_t cap)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    return copy_out(sh->system, out, cap);
}

// Every Boréale homebrew's shared bell, from their files on the SD card
// (the link's thread: sync_notices_build's buffers are its own).
std::string s_sd_root;

size_t host_notices(void*, char* out, size_t cap)
{
    return sync_notices_build(s_sd_root.c_str(), (int64_t)std::time(nullptr), out, cap);
}

void host_device(void* ctx, SyncDevice* out)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    *out = sh->device;
}

void pump();

bool host_order(void* ctx, uint32_t id, const SyncIntent* intent, const char* entity, const char* payload,
                bool retained, SyncOutcome*)
{
    auto* sh = (Shared*)ctx;
    sync_orders::Order o;
    o.id = id;
    o.intent = *intent;
    o.entity = entity;
    o.payload = payload;
    o.retained = retained;
    {
        std::lock_guard<std::mutex> lk(sh->m);
        sh->orders.push_back(o);
    }
    aurore::sync([]() { pump(); });
    return false;   // answered from the UI thread (sync_engine_order_done)
}

size_t host_profiles(void* ctx, char (*names)[SYNC_PROFILE_MAX], size_t max)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    size_t n = 0;
    for (const auto& p : sh->profiles) {
        if (n == max) break;
        if (p.size() >= SYNC_PROFILE_MAX) continue;
        std::memcpy(names[n], p.c_str(), p.size() + 1);
        n++;
    }
    return n;
}

void host_conf_changed(void* ctx, const SyncConf* conf)
{
    auto* sh = (Shared*)ctx;
    {
        std::lock_guard<std::mutex> lk(sh->m);
        sh->saved = *conf;
        sh->conf_saved = true;
    }
    aurore::sync([]() { pump(); });
}

void host_integration(void* ctx, const char* doc, size_t len)
{
    auto* sh = (Shared*)ctx;
    {
        std::lock_guard<std::mutex> lk(sh->m);
        sh->integration.assign(doc, len);
        sh->integration_got = true;
    }
    aurore::sync([]() { pump(); });
}

bool host_read_only(void* ctx)
{
    return ((Shared*)ctx)->read_only.load();
}

uint64_t host_now_posix(void* ctx)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    if (!sh->posix_base) return 0;
    return sh->posix_base + (uint64_t)std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - sh->posix_at).count();
}

void host_log(void* ctx, const char* line)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    // The link says what went wrong in words ("refused", "error"): Warning;
    // the rest of what it says is routine: Debug.
    const std::string text = without_broker(line, sh->conf.host);
    const bool bad = text.find("refused") != std::string::npos || text.find("error") != std::string::npos ||
                     text.find("failed") != std::string::npos || text.find("lost") != std::string::npos;
    if (bad) aurore::Logger::warning("sync: {}", text);
    else aurore::Logger::debug("sync: {}", text);
    sh->log.push_back(ui::now_hms() + "  " + line);
    while (sh->log.size() > LOG_LINES) sh->log.pop_front();
}

struct Link
{
    SyncEngine engine;
    BlTcp      tcp;
    BlTls      tls;
};

BlIo io_for(Link& l, const SyncConf& c)
{
    l.tcp.fd = -1;
    std::memset(&l.tls, 0, sizeof(l.tls));
    l.tls.tcp.fd = -1;
    return c.tls ? bl_tls_io(&l.tls, c.ca_file) : bl_tcp_io(&l.tcp);
}

void worker(std::shared_ptr<Shared> sh, SyncConf conf, std::string version)
{
    SyncHost host{};
    host.ctx = sh.get();
    host.state = host_state;
    host.activity = host_activity;
    host.order = host_order;
    host.report = nullptr;   // the UI thread writes it (an order)
    host.profiles = host_profiles;
    host.conf_changed = host_conf_changed;
    host.read_only = host_read_only;
    host.now_posix = host_now_posix;
    host.log = host_log;
    host.integration = host_integration;
    host.system = host_system;
    host.device = host_device;
    host.notices = host_notices;
    s_sd_root = paths::sd_root();

    // About 40 KiB: on the heap, not on this thread's stack.
    std::unique_ptr<Link> link(new Link());
    sync_engine_init(&link->engine, &conf, io_for(*link, conf), &host, bl_now_ms, "app", version.c_str());

    for (;;) {
        bool reconf = false, now = false, state = false, activity = false, discovery = false;
        SyncConf next{};
        std::deque<std::pair<uint32_t, SyncOutcome>> done;
        std::map<std::string, std::pair<std::string, bool>> pubs;
        {
            std::lock_guard<std::mutex> lk(sh->m);
            if (sh->stop) break;
            reconf = sh->reconf;
            next = sh->conf;
            now = sh->sync_now;
            state = sh->state_changed;
            activity = sh->activity_changed;
            discovery = sh->discovery_changed;
            sh->reconf = sh->sync_now = sh->state_changed = sh->activity_changed = sh->discovery_changed = false;
            done.swap(sh->done);
            if (sync_engine_online(&link->engine)) pubs.swap(sh->pubs);
        }
        SyncEngine* e = &link->engine;
        if (reconf) {
            if (next.tls != conf.tls || std::strcmp(next.ca_file, conf.ca_file)) {
                // Another stream under the session: a new one. Its order
                // ids go on from the old one's, so an answer still on its
                // way from the UI never lands on another order.
                const uint32_t next_id = e->next_id;
                sync_engine_stop(e);
                conf = next;
                sync_engine_init(e, &conf, io_for(*link, conf), &host, bl_now_ms, "app", version.c_str());
                e->next_id = next_id;
            } else {
                conf = next;
                sync_engine_reconfigure(e, &conf);
            }
        }
        for (const auto& d : done) sync_engine_order_done(e, d.first, &d.second);
        for (const auto& p : pubs)
            sync_engine_publish(e, p.first.c_str(), p.second.first.data(), p.second.first.size(), p.second.second);
        if (now) sync_engine_sync_now(e);
        if (state) sync_engine_state_changed(e);
        if (activity) sync_engine_activity_changed(e);
        if (discovery) sync_engine_discovery_changed(e);

        const int sleep = sync_engine_step(e, 250);

        std::unique_lock<std::mutex> lk(sh->m);
        sh->status = *sync_engine_status(e);
        sh->pending = sync_engine_pending(e);
        if (sleep > 0 && !sh->stop && !sh->wake)
            sh->cv.wait_for(lk, std::chrono::milliseconds(sleep > 1000 ? 1000 : sleep),
                            [&]() { return sh->stop || sh->wake; });
        sh->wake = false;
    }
    sync_engine_stop(&link->engine);   // "offline", DISCONNECT
    std::lock_guard<std::mutex> lk(sh->m);
    sh->status = *sync_engine_status(&link->engine);
    sh->status.state = SyncLink_Off;
    sh->finished = true;
    sh->cv.notify_all();
}

// ---- the UI thread ----

std::shared_ptr<Shared> s_shared;
std::thread s_worker;
SyncConf s_conf{};
bool s_started = false;
aurore::RepeatingTimer* s_timer = nullptr;
int s_listen = 0;
bool s_dirty = true;
Clock::time_point s_last_state{}, s_last_fetch{};
std::string s_state_body;   // the last state without its time stamp
std::deque<sync_orders::Order> s_queue;
bool s_order_running = false;
std::set<std::string> s_finals_sent;
bool s_old_cleared = false;
std::string s_names_sent, s_week_sent, s_games_sent;
std::vector<std::string> s_profiles_sent;
bool s_profiles_known = false;
int s_read_only_sent = -1;   // the discovery offers no control in read-only mode
uint32_t s_generation = 0;   // changes with the session: an answer never reaches another one

// Agent mode: the agent sysmodule holds the link (sync/agent_ipc.h, its
// pg:agent service); PlayGuard pushes what it reads of the console and carries
// out the orders the agent hands it. No worker then.
bool s_agent = false;           // PlayGuard's session on pg:agent
bool s_agent_refused = false;   // the agent runs but speaks another protocol: it keeps the link to itself
AgentHelloReply s_hello{};
AgentStatus s_agent_status{};
int s_agent_fg = -1;            // what the agent was last told (-1: nothing yet)
Clock::time_point s_agent_state_at{}, s_last_probe{}, s_integration_read{};
bool s_hold = false;            // an update of the agent runs
std::string s_agent_activity;
constexpr size_t AGENT_FINALS_KEEP = 40;
std::deque<std::pair<std::string, std::string>> s_agent_finals;   // date, document: waiting for room

void wake(Shared& sh)
{
    sh.wake = true;
    sh.cv.notify_all();
}

// The link runs from here: PlayGuard's own session, or the agent's.
bool running()
{
    return s_shared != nullptr || s_agent;
}

bool wanted()
{
    return s_conf.enabled && !sync_conf_problem(&s_conf);
}

// The link is up: the agent's, or PlayGuard's own session.
bool online()
{
    if (s_agent) return s_agent_status.link.state == SyncLink_Online;
    if (!s_shared) return false;
    std::lock_guard<std::mutex> lk(s_shared->m);
    return s_shared->status.state == SyncLink_Online;
}

void agent_lost();

// A pg:agent call's result: false when it failed. A session that went away
// (the agent stopped) is dropped; the next probe hands the link to PlayGuard.
bool agent_ok(Result rc, const char* what)
{
    if (R_SUCCEEDED(rc)) {
        klog::verbose("ipc", "{}: ok", what);
        return true;
    }
    aurore::Logger::warning("sync: agent {}: 0x{:08X}", what, (unsigned)rc);
    if (!agent_client::connected()) agent_lost();
    return false;
}

// Finished days wait for room in the agent (it holds a few until published).
void agent_flush_finals()
{
    while (s_agent && !s_agent_finals.empty()) {
        const std::string date = s_agent_finals.front().first;
        const Result rc = agent_client::push_final(date, s_agent_finals.front().second);
        if (rc == AGENT_RC_FULL) {
            klog::verbose("ipc", "final {}: the agent has no room yet", date);
            return;
        }
        const bool ok = agent_ok(rc, "final");
        if (!s_agent) return;   // gone (the list went with it)
        const agent_finals_logic::Next next = agent_finals_logic::after_push(rc);
        if (next == agent_finals_logic::Next::Wait) {
            // A call that failed: the finished day is kept, tried again at the next tick.
            klog::debug("ipc", "final {} not sent (0x{:08X}): kept for the next try", date, (unsigned)rc);
            return;
        }
        if (!ok) aurore::Logger::warning("sync: final {} refused by the agent (0x{:08X}): dropped", date, (unsigned)rc);
        else klog::debug("ipc", "final {} sent to the agent", date);
        s_agent_finals.pop_front();   // sent, or refused for good (too large): dropped
    }
}

void post_publish(const std::string& sub, const std::string& payload, bool retained)
{
    klog::debug("link", "publish {} ({} bytes{}), {}", sub, payload.size(), retained ? ", retained" : "", s_agent ? "through the agent" : "own session");
    if (s_agent) {
        if (sub == "names") agent_ok(agent_client::push(AgentCmd_PushNames, payload), "names");
        else if (sub == "week") agent_ok(agent_client::push(AgentCmd_PushWeek, payload), "week");
        else if (sub == "games") agent_ok(agent_client::push(AgentCmd_PushGames, payload), "games");
        else if (sub.starts_with("activity/")) {
            s_agent_finals.push_back({ sub.substr(9), payload });
            // A day kept after a failed call waits for the next tick: not for ever.
            while (s_agent_finals.size() > AGENT_FINALS_KEEP) {
                aurore::Logger::warning("sync: final {} dropped, {} days waiting for the agent", s_agent_finals.front().first, s_agent_finals.size());
                s_agent_finals.pop_front();
            }
            agent_flush_finals();
        }
        // A report: the agent writes and publishes its own.
        return;
    }
    if (!s_shared) return;
    std::lock_guard<std::mutex> lk(s_shared->m);
    s_shared->pubs[sub] = { payload, retained };
    wake(*s_shared);
}

std::string date_text(int year, unsigned month, unsigned day)
{
    return std::format("{:04d}-{:02d}-{:02d}", year, month, day);
}

// The local date `back` days before today ("" when the clock cannot say).
std::string date_before(const LocalTime& today, int back)
{
    if (!today.year) return "";
    const s64 days = calendar_days_from_civil(today.year, today.month, today.day) - back;
    int y;
    unsigned m, d;
    calendar_civil_from_days(days, &y, &m, &d);
    return date_text(y, m, d);
}

// The state document, without its time stamp, to tell a change.
std::string without_ts(const std::string& doc)
{
    const size_t at = doc.find("\"ts\":");
    if (at == std::string::npos) return doc;
    size_t end = at + 5;
    while (end < doc.size() && doc[end] >= '0' && doc[end] <= '9') end++;
    return doc.substr(0, at) + doc.substr(end);
}

// Every account's data, when each was read by this run not long ago (the
// Activity tab's account filter reads them); else none: a partial split
// would be wrong.
std::vector<std::pair<PlayAccount, std::shared_ptr<const PlayStats>>> accounts_fresh()
{
    std::vector<std::pair<PlayAccount, std::shared_ptr<const PlayStats>>> out;
    const auto& list = play_data::accounts();
    if (list.empty()) return out;
    for (const auto& a : list) {
        const play_data::Key key = play_data::key_of(&a);
        if (!play_data::fresh(key, std::chrono::duration_cast<std::chrono::seconds>(ACCOUNTS_FRESH))) return {};
        out.push_back({ a, play_data::latest(key) });
    }
    return out;
}

// Today's activity (k = 0) or a finished day's (k = 1..6).
// Only games go to the broker by their ID or name (sync/sync_titles.h): a
// homebrew's time is told as one total, homebrew_s / homebrew_min.
bool is_game(uint64_t id)
{
    return title_names::kind(id) == SyncTitle_Game;
}

std::string activity_doc(const PlayStats& stats, int k, const std::string& date, uint64_t ts)
{
    std::vector<SyncAppTime> apps;
    uint32_t homebrew_s = 0;
    for (uint32_t i = 0; i < stats.count; i++) {
        const uint32_t s = k == 0 ? stats.games[i].today_s : stats.games[i].day_s[k];
        if (!s) continue;
        if (is_game(stats.games[i].app_id)) apps.push_back({ stats.games[i].app_id, s });
        else homebrew_s += s;
    }
    std::vector<SyncAccountTime> accounts;
    const auto fresh = accounts_fresh();
    for (const auto& a : fresh) {
        SyncAccountTime t{};
        t.uid[0] = a.first.uid[0];
        t.uid[1] = a.first.uid[1];
        for (uint32_t i = 0; a.second && i < a.second->count; i++)
            t.seconds += k == 0 ? a.second->games[i].today_s : a.second->games[i].day_s[k];
        accounts.push_back(t);
    }
    SyncActivity act{};
    act.source = "app";
    act.ts = ts;
    act.local_date = date.c_str();
    act.final = k > 0;
    act.apps = apps.data();
    act.n_apps = apps.size();
    act.homebrew_s = homebrew_s;
    act.accounts = fresh.empty() ? nullptr : accounts.data();
    act.n_accounts = accounts.size();
    // While PlayGuard is in front, no game is being played.
    act.now_playing = 0;
    return doc_buffer::build_sized("activity doc", 16384 + apps.size() * 64, DOC_LIMIT,
                                   [&](char* out, size_t cap) { return sync_activity_build(&act, out, cap); });
}

std::string names_doc(const PlayStats& stats, uint64_t ts)
{
    // The games' names only: a homebrew's nor the console's own programs' go out.
    std::vector<SyncAppName> apps;
    for (uint32_t i = 0; i < stats.count; i++)
        if (stats.games[i].name[0] && is_game(stats.games[i].app_id))
            apps.push_back({ stats.games[i].app_id, stats.games[i].name });
    std::vector<SyncAccountName> accounts;
    for (const auto& a : play_data::accounts()) accounts.push_back({ { a.uid[0], a.uid[1] }, a.nickname });
    return doc_buffer::build_sized("names doc", 8192 + apps.size() * 300, DOC_LIMIT, [&](char* out, size_t cap) {
        return sync_names_build(ts, apps.data(), apps.size(), accounts.data(), accounts.size(), out, cap);
    });
}

std::string week_doc(const PlayStats& stats, const LocalTime& today, uint64_t ts)
{
    nlohmann::json j;
    j["schema"] = SYNC_SCHEMA;
    j["ts"] = ts;
    nlohmann::json days = nlohmann::json::array();
    for (int k = 6; k >= 0; k--) days.push_back(date_before(today, k));
    j["days"] = days;
    nlohmann::json games = nlohmann::json::array();
    uint32_t homebrew_s[7] = { 0 };   // the homebrews' days, as one total
    for (uint32_t i = 0; i < stats.count; i++) {
        const GameStat& g = stats.games[i];
        if (!g.week_s) continue;
        if (!is_game(g.app_id)) {
            for (int k = 0; k < 7; k++) homebrew_s[k] += g.day_s[k];
            continue;
        }
        nlohmann::json min = nlohmann::json::array();
        for (int k = 6; k >= 0; k--) min.push_back(g.day_s[k] / 60);
        nlohmann::json game = { { "app_id", title_id::text(g.app_id) }, { "min", min } };
        game["total_min"] = g.totals_ok ? nlohmann::json(g.total_s / 60) : nlohmann::json(nullptr);
        game["launches"] = g.totals_ok ? nlohmann::json(g.launches) : nlohmann::json(nullptr);
        games.push_back(game);
    }
    j["games"] = games;
    nlohmann::json homebrew = nlohmann::json::array();
    for (int k = 6; k >= 0; k--) homebrew.push_back(homebrew_s[k] / 60);
    j["homebrew_min"] = homebrew;
    nlohmann::json accounts = nlohmann::json::array();
    for (const auto& a : accounts_fresh()) {
        nlohmann::json min = nlohmann::json::array();
        for (int k = 6; k >= 0; k--) {
            uint32_t s = 0;
            for (uint32_t i = 0; a.second && i < a.second->count; i++) s += a.second->games[i].day_s[k];
            min.push_back(s / 60);
        }
        accounts.push_back({ { "uid", title_id::text(a.first.uid[0]) + title_id::text(a.first.uid[1]) }, { "min", min } });
    }
    j["accounts"] = accounts;
    return j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

// The games document: the installed games (the last check of them, Console ›
// Check the installed games) and the played ones, most played first; the
// homebrews as counts only: the .nro files of the SD card, the forwarders
// installed (PlayGuard's own among them) and their play time.
std::string games_doc(const PlayStats& stats, uint64_t ts)
{
    game_cache::Cache cache;
    const bool listed = game_scan::load(&cache);   // after a save of it still queued
    std::map<uint64_t, SyncGame> by_id;
    auto game_of = [&by_id](uint64_t id) -> SyncGame& {
        auto it = by_id.find(id);
        if (it != by_id.end()) return it->second;
        SyncGame g{};
        g.app_id = id;
        g.total_min = g.launches = -1;
        return by_id.emplace(id, g).first->second;
    };
    int installed = 0, forwarders = 0;
    for (const GameFacts& f : cache.games) {
        if (!is_game(f.app_id)) {
            const SyncTitleKind k = title_names::kind(f.app_id);
            forwarders += k == SyncTitle_Homebrew || k == SyncTitle_PlayGuard;
            continue;
        }
        installed++;
        SyncGame& g = game_of(f.app_id);
        g.installed = true;
        if (f.name[0]) g.name = f.name;
        if (f.display_version[0]) g.version = f.display_version;
    }
    int64_t total_s = 0, homebrew_s = 0;
    for (uint32_t i = 0; i < stats.count; i++) {
        const GameStat& s = stats.games[i];
        if (!is_game(s.app_id)) {
            if (s.totals_ok) {
                total_s += (int64_t)s.total_s;
                homebrew_s += (int64_t)s.total_s;
            }
            continue;
        }
        SyncGame& g = game_of(s.app_id);
        if (!g.name && s.name[0]) g.name = s.name;
        if (!s.totals_ok) continue;
        g.total_min = (int64_t)(s.total_s / 60);
        g.launches = s.launches;
        g.first_played = s.first_played;
        g.last_played = s.last_played;
        total_s += (int64_t)s.total_s;
    }
    std::vector<SyncGame> games;
    for (const auto& e : by_id) games.push_back(e.second);
    std::stable_sort(games.begin(), games.end(),
                     [](const SyncGame& a, const SyncGame& b) { return a.total_min > b.total_min; });
    SyncGames doc{};
    doc.ts = ts;
    doc.installed = listed ? installed : -1;
    doc.forwarders = listed ? forwarders : -1;
    doc.homebrews = (int)nro::find(paths::sd_root()).size();
    doc.homebrew_min = R_SUCCEEDED(stats.stats_rc) ? homebrew_s / 60 : -1;
    doc.accounts = play_data::accounts().empty() ? -1 : (int)play_data::accounts().size();
    doc.total_min = R_SUCCEEDED(stats.stats_rc) ? total_s / 60 : -1;
    doc.games = games.data();
    doc.n_games = games.size();
    return doc_buffer::build_sized("games doc", GAMES_MAX, GAMES_MAX,
                                   [&](char* out, size_t cap) { return sync_games_build(&doc, out, cap, nullptr); });
}

// The system document: the console read now, the space left every 5
// minutes (hekate as PlayGuard read it this run), the serial number only
// with publish_serial: the one Console › Serial number shows (ui::real_serial,
// Atmosphère's PRODINFO backup of this console when blanked), which the
// agent publishes too (sync_files::set_serial, nro_state.txt). `device`: the
// console as it read it, for the discovery.
std::string system_doc(const SysInfo& si, uint64_t ts, SyncDevice* device)
{
    static ConsoleSpace sd{ -1, -1 }, nand{ -1, -1 };
    static std::string hekate;
    static Clock::time_point space_at{};
    static std::string handed;   // what nro_state.txt says
    const auto now = Clock::now();
    if (space_at == Clock::time_point{} || now - space_at >= SPACE_EVERY) {
        space_at = now;
        console_space_read(&sd, &nand);
        hekate = sys_update_flow::installed_hekate();
    }
    const std::string serial = s_conf.publish_serial ? ui::real_serial(si).serial : "";
    if (serial != handed) {
        handed = serial;
        sync_files::set_serial(serial);
        sync_files::export_nro_state();
    }
    ConsoleLive live;
    console_live_read(&live);
    sync_device_of(&si, &live, device);
    const std::string version = app::version();
    SyncSystem s{ ts, &si, &live, &sd, &nand, hekate.c_str(), version.c_str(), nullptr,
                  serial.empty() ? nullptr : serial.c_str(), &s_conf, nullptr, nullptr, nullptr };
    return doc_buffer::build_sized("system doc", 4096, DOC_LIMIT, [&](char* out, size_t cap) { return sync_system_build(&s, out, cap); });
}

// After each read of the play log (this run's, for every account): today's
// activity, the names, the week, the games, the finished days.
void on_play_data()
{
    if (!running() || !play_data::fresh("", std::chrono::seconds(60))) return;
    auto stats = play_data::latest("");
    if (!stats || R_FAILED(stats->rc) || !stats->windows_ok) return;
    u64 posix = 0;
    LocalTime today{};
    if (!time_local_now(&posix, &today)) return;
    const std::string date = date_text(today.year, today.month, today.day);

    const std::string activity = activity_doc(*stats, 0, date, posix);
    if (s_agent) {
        if (activity != s_agent_activity && agent_ok(agent_client::push(AgentCmd_PushActivity, activity), "activity"))
            s_agent_activity = activity;
        if (!running()) return;
    } else {
        std::lock_guard<std::mutex> lk(s_shared->m);
        if (s_shared->activity != activity) s_shared->activity_changed = true;
        s_shared->activity = activity;
        wake(*s_shared);
    }
    // Play time and the games go out only while they are published
    // (sync.conf's publish_activity, publish_games).
    const bool activity_on = s_conf.publish_activity, games_on = s_conf.publish_games;
    const std::string names = names_doc(*stats, posix);
    if (without_ts(names) != without_ts(s_names_sent)) {
        s_names_sent = names;
        if (activity_on) post_publish("names", names, true);
    }
    // For the agent's "now playing": every title's name, the homebrews' too
    // (the one in front is named whatever it is).
    std::vector<std::pair<uint64_t, std::string>> list;
    for (uint32_t i = 0; i < stats->count; i++) {
        const std::string name = play_data::known_name(stats->games[i]);
        if (!name.empty()) list.push_back({ stats->games[i].app_id, name });
    }
    static std::string s_names_written;
    const std::string names_text = sync_files::names_text(list);
    if (names_text != s_names_written) {
        s_names_written = names_text;
        sync_files::write_names(list);
    }
    const std::string week = week_doc(*stats, today, posix);
    if (activity_on && without_ts(week) != without_ts(s_week_sent)) {
        s_week_sent = week;
        post_publish("week", week, true);
    }
    const std::string games = games_on ? games_doc(*stats, posix) : "";
    if (!games.empty() && without_ts(games) != without_ts(s_games_sent)) {
        s_games_sent = games;
        post_publish("games", games, true);
    }
    // Every game played, for their icons (action/sync_icons, which adds
    // the installed ones).
    std::vector<sync_icons_logic::Played> played;
    for (uint32_t i = 0; i < stats->count; i++) {
        const GameStat& g = stats->games[i];
        played.push_back({ g.app_id, g.totals_ok ? g.last_played : 0, g.week_s });
    }
    sync_icons::set_played(played);
    for (int k = 1; k <= 6 && activity_on; k++) {
        const std::string day = date_before(today, k);
        if (day.empty() || s_finals_sent.count(day)) continue;
        s_finals_sent.insert(day);
        post_publish("activity/" + day, activity_doc(*stats, k, day, posix), true);
    }
    if (!s_old_cleared) {
        // The broker keeps the last 14 finished days.
        s_old_cleared = true;
        for (int k = 15; k <= 30; k++) post_publish("activity/" + date_before(today, k), "", true);
    }
}

void build_state()
{
    if (!running() || !app::in_focus()) return;   // pctl stays the system's while in the background
    PctlStatus st;
    pctl_status_fetch(&st);
    PtState pt;
    pctl_play_timer_query(&pt);
    // PlayGuard's own pause while the parent is here is not an unlock: the
    // state as it is for the child, as the screens show it.
    session_pause::shown_as_locked(&st, &pt);
    PtSample sample;
    pctl_play_timer_sample(&sample);
    bool accurate = false;
    const bool accurate_ok = R_SUCCEEDED(time_network_accuracy(&accurate));
    SysInfo si;
    sysinfo_get(&si);
    u64 posix = 0;
    LocalTime today{};
    const bool dated = time_local_now(&posix, &today);
    const std::string date = dated ? date_text(today.year, today.month, today.day) : "";
    const SyncRecords rec = sync_files::records_from(config::get());
    const std::string version = app::version();

    std::string last_result;
    if (s_agent) {
        last_result = s_agent_status.link.last_result;
    } else {
        std::lock_guard<std::mutex> lk(s_shared->m);
        last_result = s_shared->status.last_result;
    }
    auto stats = play_data::latest("");
    const bool activity_ok = stats && play_data::fresh("", std::chrono::minutes(15)) && stats->windows_ok;

    SyncSnapshot s{};
    s.source = "app";
    s.ts = posix;
    s.local_date = date.c_str();
    s.weekday = dated ? today.wday : -1;
    s.local_min_ok = dated;
    s.local_min = dated ? today.hour * 60 + today.minute : 0;
    s.clock_accurate_ok = accurate_ok;
    s.clock_accurate = accurate;
    s.conf = &s_conf;
    s.sys = &si;
    char nickname[0x80];
    console_nickname_read(nickname);
    s.nickname = nickname;
    s.app_version = version.c_str();
    s.agent_version = s_agent ? s_hello.version : nullptr;
    s.read_only = app::read_only();
    s.status = &st;
    s.timer = &pt;
    s.spent_ok = R_SUCCEEDED(sample.session_rc) && R_SUCCEEDED(sample.spent_rc);
    s.spent_ns = sample.spent_ns;
    s.records = &rec;
    s.activity_ok = activity_ok;
    s.activity_s = activity_ok ? (uint32_t)play_data::today_total_s(*stats) : 0;
    s.now = SyncNow_PlayGuard;   // in front: no title has the focus but PlayGuard
    s.agent = s_agent;
    s.last_result = last_result.c_str();
    // The profile order's choices (Home Assistant's select).
    char profile_names[16][SYNC_PROFILE_MAX];
    size_t n_profiles = 0;
    for (const auto& p : profiles::list()) {
        if (p.name.size() >= SYNC_PROFILE_MAX || n_profiles == 16) continue;
        std::snprintf(profile_names[n_profiles++], SYNC_PROFILE_MAX, "%s", p.name.c_str());
    }
    s.profiles = profile_names;
    s.n_profiles = n_profiles;
    // The eye-care pauses, as rules.json says them now (the agent may have
    // rewritten it); when the next one is due, only the agent knows.
    bool rules_ok = false;
    const break_logic::Settings pauses = breaks_flow::load(&rules_ok);
    SyncBreaksView breaks_view{};
    breaks_view.enabled = pauses.enabled;
    breaks_view.interval_min = pauses.interval_min;
    breaks_view.pause_min = pauses.pause_min;
    if (rules_ok) s.breaks = &breaks_view;
    // The weekly budget, as rules.json says it now, with what was played this
    // week when the plan can be worked out (the agent publishes the same).
    SyncWeekView week_view{};
    if (rules_ok) {
        const week_budget_flow::Status wk = week_budget_flow::status(pt);
        week_view.enabled = wk.rules_on && wk.budget_min > 0;
        week_view.budget_min = week_view.enabled ? wk.budget_min : 0;
        week_view.week_known = week_view.enabled && wk.played_ok && wk.plan.active;
        if (week_view.week_known) {
            week_view.played_min = (int)(wk.plan.played_week_s / 60);
            week_view.left_min = wk.plan.left_min;
        }
        s.week = &week_view;
    }
    // The profile in effect: the saved one whose seven limits are the timer's.
    const std::string profile_now = pt.fw_supported && pt.valid ? profiles::match(pt.day_min) : "";
    s.profile_now = profile_now.empty() ? nullptr : profile_now.c_str();

    std::string doc(16384, '\0');
    const size_t n = sync_state_build(&s, &doc[0], doc.size());
    if (!n) return;
    doc.resize(n);
    const std::string body = without_ts(doc);
    if (s_agent) {
        // The agent publishes what it gets at once: a change, or the poll's
        // fresh time stamp.
        const auto now = Clock::now();
        const int every = s_conf.poll_s > 2 ? s_conf.poll_s - 1 : 1;
        if (body == s_state_body && now - s_agent_state_at < std::chrono::seconds(every)) return;
        if (s_read_only_sent != (app::read_only() ? 1 : 0)) {
            // nro_state.txt says it (ui::on_mode_changed): the agent reads it
            // again and its discovery follows.
            s_read_only_sent = app::read_only() ? 1 : 0;
            agent_ok(agent_client::reload(), "reload");
        }
        if (s_agent && agent_ok(agent_client::push(AgentCmd_PushState, doc), "state")) {
            s_state_body = body;
            s_agent_state_at = now;
        }
        return;
    }
    SyncDevice device;
    const std::string system = system_doc(si, posix, &device);
    std::lock_guard<std::mutex> lk(s_shared->m);
    s_shared->state = doc;
    s_shared->system = system;
    s_shared->device = device;
    s_shared->state_at = Clock::now();
    s_shared->read_only = app::read_only();
    if (s_read_only_sent != (app::read_only() ? 1 : 0)) {
        s_read_only_sent = app::read_only() ? 1 : 0;
        s_shared->discovery_changed = true;
        wake(*s_shared);
    }
    if (posix) {
        s_shared->posix_base = posix;
        s_shared->posix_at = Clock::now();
    }
    if (body != s_state_body) {
        s_state_body = body;
        s_shared->state_changed = true;
        wake(*s_shared);
    }
}

// The saved profiles: the discovery's select and the agent's profiles.txt.
void check_profiles()
{
    const auto list = profiles::list();
    std::vector<std::string> names;
    for (const auto& p : list) names.push_back(p.name);
    if (s_profiles_known && names == s_profiles_sent) return;
    s_profiles_known = true;
    s_profiles_sent = names;
    sync_files::write_profiles(list);
    if (s_agent) {
        agent_ok(agent_client::reload(), "reload");   // its discovery's select
        return;
    }
    if (!s_shared) return;
    std::lock_guard<std::mutex> lk(s_shared->m);
    s_shared->profiles = names;
    s_shared->discovery_changed = true;
    wake(*s_shared);
}

void post_done(uint32_t id, const SyncOutcome& out)
{
    if (s_agent) {
        AgentResult r{};
        r.id = id;
        r.rc = out.rc;
        r.applied = out.applied;
        r.changed = out.changed;
        r.reason = (uint8_t)out.reason;
        r.relock_failed = out.relock_failed;
        agent_ok(agent_client::order_result(r), "result");
        return;
    }
    if (!s_shared) return;
    std::lock_guard<std::mutex> lk(s_shared->m);
    s_shared->done.push_back({ id, out });
    wake(*s_shared);
}

// "Export a diagnostic report" from Home Assistant: saved on the SD card,
// and published when the settings allow it.
SyncOutcome export_report()
{
    SyncOutcome out;
    sync_outcome_init(&out);
    std::string report = diagnostic::current_report();
    std::string error;
    if (diagnostic::save(report, &error).empty()) {
        out.reason = SyncReason_Busy;
        aurore::Logger::warning("sync: report not saved: {}", error);
        return out;
    }
    out.applied = true;
    if (s_conf.publish_report) {
        if (report.size() > REPORT_MAX) report.resize(REPORT_MAX);
        post_publish("report", report, true);
    }
    return out;
}

void next_order();

void finish_order(const sync_orders::Order& o, const SyncOutcome& out, uint32_t generation)
{
    // The new state first: the engine publishes it right after the event.
    s_dirty = true;
    build_state();
    // A session that ended meanwhile keeps the order on the broker: the
    // next one gets it again.
    if (generation == s_generation) post_done(o.id, out);
    sync_orders::tell(o, out);
    if (out.applied && out.changed && ui::hooks::get().refresh_shown) ui::hooks::get().refresh_shown();
    s_order_running = false;
    aurore::sync([]() { next_order(); });
}

// The lock screen (Security › Protect PlayGuard with the PIN › To open PlayGuard) is up and
// the policy asks on the console: nobody may answer before the PIN.
bool locked_out()
{
    if (s_conf.policy != SyncPolicy_Ask) return false;
    return ui::app_hooks::get().lock_screen_up && ui::app_hooks::get().lock_screen_up();
}

// One order at a time, only in the foreground (an order may open a dialog
// and reads the console), never behind the lock screen.
void next_order()
{
    if (s_order_running || s_queue.empty() || !app::in_focus() || locked_out()) return;
    const sync_orders::Order o = s_queue.front();
    s_queue.pop_front();
    s_order_running = true;
    const uint32_t generation = s_generation;
    if (o.intent.kind == SyncIntent_ExportReport) {
        finish_order(o, export_report(), generation);
        return;
    }
    sync_orders::run(o, s_conf.policy, s_conf.remote_timer_writes,
                     [o, generation](const SyncOutcome& out) { finish_order(o, out, generation); });
}

void pump()
{
    if (!s_shared) return;
    std::deque<sync_orders::Order> orders;
    bool saved = false, wanted = false, integration_got = false;
    SyncConf conf{};
    std::string integration;
    {
        std::lock_guard<std::mutex> lk(s_shared->m);
        orders.swap(s_shared->orders);
        saved = s_shared->conf_saved;
        conf = s_shared->saved;
        s_shared->conf_saved = false;
        wanted = s_shared->state_wanted;
        s_shared->state_wanted = false;
        integration_got = s_shared->integration_got;
        integration.swap(s_shared->integration);
        s_shared->integration_got = false;
    }
    if (wanted) s_dirty = true;
    if (integration_got) ha_update_flow::received(integration);
    if (saved) {
        // Only what the link may change: Home Assistant's discovery switch,
        // and the old tree once cleared.
        s_conf.ha_discovery = conf.ha_discovery;
        std::memcpy(s_conf.legacy_prefix, conf.legacy_prefix, sizeof(s_conf.legacy_prefix));
        const SyncConf c = s_conf;
        ui::write_later("sync.conf", [c]() {
            std::string error;
            if (!sync_files::save(c, &error)) aurore::Logger::warning("sync: sync.conf not saved: {}", error);
        }, "sync.conf");
    }
    for (auto& o : orders) s_queue.push_back(std::move(o));
    next_order();
}

void apply_conf();

// In agent mode, every second: the foreground, the agent's status, the
// finished days waiting, and the next order.
void agent_tick()
{
    const bool fg = app::in_focus();
    if ((fg ? 1 : 0) != s_agent_fg) {
        aurore::Logger::debug("sync: PlayGuard {} the foreground, telling the agent", fg ? "is in" : "left");
        if (!agent_ok(agent_client::set_foreground(fg), "foreground")) return;
        s_agent_fg = fg ? 1 : 0;
        if (fg) s_dirty = true;   // back in front: PlayGuard reads the console again
    }
    AgentStatus st;
    if (!agent_ok(agent_client::status(&st), "status")) return;
    s_agent_status = st;
    klog::verbose("ipc", "agent status read, {} order(s) of ours waiting", s_queue.size());
    agent_flush_finals();
    // The integration's document, as the agent keeps it (sync/integration.json).
    if (Clock::now() - s_integration_read >= INTEGRATION_EVERY) {
        s_integration_read = Clock::now();
        ha_update_flow::reload();
    }
    // One at a time, in the foreground (next_order says when).
    if (s_agent && fg && !s_order_running && s_queue.empty()) {
        AgentOrder a;
        if (agent_ok(agent_client::pop_order(&a), "order") && a.id) {
            sync_orders::Order o;
            o.id = a.id;
            o.intent = a.intent;
            o.entity.assign(a.entity, strnlen(a.entity, sizeof(a.entity)));
            o.payload.assign(a.payload, strnlen(a.payload, sizeof(a.payload)));
            o.retained = a.retained;
            aurore::Logger::info("sync: order {} from the agent: {}={}", o.id, o.entity, o.payload);
            aurore::Logger::debug("sync: order {} retained {}, kind {}", o.id, o.retained ? "yes" : "no", (int)o.intent.kind);
            s_queue.push_back(o);
        }
    }
    next_order();
}

void tick()
{
    const auto now = Clock::now();
    // The agent started or stopped (Console › Optional modules, a crash): the
    // link follows.
    if (!s_hold && wanted() && !s_agent && now - s_last_probe >= PROBE_EVERY) {
        s_last_probe = now;
        if (agent_client::available() ? !s_agent_refused : !s_shared) apply_conf();
    }
    if (s_agent) agent_tick();
    if (!running()) return;
    pump();
    sync_icons::step(s_conf, online());
    if (!app::in_focus()) return;
    if (s_dirty || now - s_last_state >= std::chrono::seconds(s_conf.poll_s)) {
        s_dirty = false;
        s_last_state = now;
        build_state();
        check_profiles();
    }
    if (!play_data::busy("") && !play_data::fresh("", std::chrono::duration_cast<std::chrono::seconds>(FETCH_EVERY)) &&
        now - s_last_fetch >= FETCH_EVERY) {
        s_last_fetch = now;
        play_data::fetch(nullptr);
    }
}

void launch()
{
    auto sh = std::make_shared<Shared>();
    sh->conf = s_conf;
    sh->read_only = app::read_only();
    // What the first discovery needs, before the worker connects.
    const auto list = profiles::list();
    s_profiles_sent.clear();
    for (const auto& p : list) s_profiles_sent.push_back(p.name);
    sh->profiles = s_profiles_sent;
    sync_files::write_profiles(list);
    SysInfo si;
    sysinfo_get(&si);
    ConsoleLive live;
    console_live_read(&live);
    sync_device_of(&si, &live, &sh->device);
    try {
        s_worker = std::thread(worker, sh, s_conf, app::version());
    } catch (const std::system_error& e) {
        aurore::Logger::error("sync: no thread for the remote link ({})", e.what());
        return;
    }
    s_shared = sh;
    s_dirty = true;
    s_profiles_known = true;
    s_finals_sent.clear();
    s_old_cleared = false;
    s_names_sent.clear();
    s_week_sent.clear();
    s_state_body.clear();
    s_read_only_sent = app::read_only() ? 1 : 0;
    aurore::Logger::info("sync: remote link started (port {}{})", s_conf.port, s_conf.tls ? ", TLS" : "");
    on_play_data();
}

// Stops the worker: "offline" and DISCONNECT, waited for a few seconds,
// then joined. One still in a connection after that is never detached (on the
// console detach() throws and ends PlayGuard) nor left joinable in s_worker
// (its destruction would): it goes to util/lingering, joined once it has ended
// (the shared state is its own), or left to the process at exit.
void halt()
{
    if (!s_shared) return;
    std::shared_ptr<Shared> sh = s_shared;
    s_shared.reset();
    s_generation++;
    std::unique_lock<std::mutex> lk(sh->m);
    sh->stop = true;
    wake(*sh);
    const bool ended = sh->cv.wait_for(lk, EXIT_WAIT, [&]() { return sh->finished; });
    lk.unlock();
    if (s_worker.joinable()) {
        if (ended) {
            s_worker.join();
        } else {
            aurore::Logger::warning("sync: the remote link's worker did not end in time; kept to be joined later");
            lingering::keep(std::move(s_worker), [sh]() {
                std::lock_guard<std::mutex> g(sh->m);
                return sh->finished;
            }, "remote link worker");
        }
    }
    // Orders not carried out stay retained on the broker: the next session
    // gets them again.
    s_queue.clear();
}

// PlayGuard's session on the agent ends: it reads the console by itself
// again, and answers the orders it handed out "waiting" (they stay on the
// broker).
void agent_leave()
{
    if (!s_agent) return;
    agent_client::close();
    s_agent = false;
    s_generation++;
    s_queue.clear();
    s_agent_finals.clear();
}

void agent_lost()
{
    if (!s_agent) return;
    aurore::Logger::warning("session: the agent went away");
    agent_leave();
    s_last_probe = {};   // the next second: PlayGuard's own session, or the agent again
}

// What the agent did while PlayGuard was closed: its records (extra time
// given, the console lock, a relock pending) and its changes, into the
// history with the time they were made.
void agent_adopt()
{
    // Not when PlayGuard saved after the agent's last change: the agent then
    // reads PlayGuard's (nro_state.txt) at once.
    if (sync_files::agent_records_newer()) {
        AgentRecords r{};
        if (agent_ok(agent_client::records(&r), "records") && r.valid &&
            sync_files::records_into(r.records, config::get())) {
            ui::save_config();
            aurore::Logger::info("sync: the agent's records adopted");
        }
    } else {
        agent_ok(agent_client::reload(), "reload");
    }
    const auto events = sync_files::take_agent_events();
    const TimeRule* rule = time_console_rule();
    for (const auto& ev : events) {
        LocalTime t{};
        std::string when;
        if (rule && rule->to_local(rule->ctx, ev.ts, &t))
            when = std::format("{:04d}-{:02d}-{:02d} {:02d}:{:02d}", (int)t.year, (int)t.month, (int)t.day, (int)t.hour,
                               (int)t.minute);
        sync_orders::import(ev, when);
    }
    // The taken file goes once the history's queue has written the events (the
    // same queue, after them): a stop before that takes them again next time.
    ui::append_later("agent events", "history", []() { sync_files::finish_agent_events(); });
    if (!events.empty()) aurore::Logger::info("sync: {} change(s) of the agent in the history", events.size());
}

// The agent runs: its session is the link, PlayGuard's own stops. True when
// the agent holds the link (PlayGuard's session or not).
bool agent_join()
{
    s_agent_refused = false;
    if (!agent_client::available()) return false;
    AgentHelloReply r{};
    Result rc = 0;
    if (!agent_client::open(&r, &rc)) {
        aurore::Logger::warning("sync: the agent did not answer (0x{:08X})", (unsigned)rc);
        return false;
    }
    s_hello = r;
    s_hello.version[sizeof(s_hello.version) - 1] = '\0';
    klog::debug("ipc", "pg:agent opened: version {}, protocol {}, accepted {}", s_hello.version, (unsigned)r.protocol, (unsigned)r.accepted);
    halt();   // "offline" from PlayGuard's own session first; the agent says "online" again below
    if (!r.accepted) {
        // Another protocol: the agent keeps the link to itself (Console ›
        // Optional modules updates it).
        s_agent_refused = true;
        aurore::Logger::warning("sync: the agent {} speaks protocol {}, PlayGuard {}", s_hello.version, r.protocol,
                              AGENT_PROTOCOL);
        return true;
    }
    s_agent = true;
    s_agent_fg = -1;
    s_agent_status = AgentStatus{};
    s_agent_state_at = {};
    s_agent_activity.clear();
    s_agent_finals.clear();
    s_dirty = true;
    s_finals_sent.clear();
    s_old_cleared = false;
    s_names_sent.clear();
    s_week_sent.clear();
    s_state_body.clear();
    s_read_only_sent = app::read_only() ? 1 : 0;
    s_profiles_known = false;
    aurore::Logger::info("session: the agent {} holds the link", s_hello.version);
    agent_adopt();
    if (s_agent) agent_ok(agent_client::sync_now(), "sync now");
    if (s_agent) on_play_data();
    return true;
}

void apply_conf()
{
    if (!wanted()) {
        halt();
        if (s_agent) agent_ok(agent_client::reload(), "reload");   // the agent stops its link too
        agent_leave();
        s_agent_refused = false;
        return;
    }
    if (s_agent) {
        agent_ok(agent_client::reload(), "reload");   // sync.conf again
        return;
    }
    if (agent_join()) return;
    if (!s_shared) {
        launch();
        return;
    }
    std::lock_guard<std::mutex> lk(s_shared->m);
    s_shared->conf = s_conf;
    s_shared->reconf = true;
    s_shared->read_only = app::read_only();
    wake(*s_shared);
}
}   // namespace

void start()
{
    if (s_started) return;
    s_started = true;
    s_conf = sync_files::load();
    s_timer = new aurore::RepeatingTimer();
    s_timer->setCallback([]() { tick(); });
    s_timer->start(1000);
    s_listen = play_data::listen([]() { on_play_data(); });
    apply_conf();
}

void stop()
{
    if (!s_started) return;
    sync_icons::stop();
    halt();
    agent_leave();
    if (s_timer) {
        s_timer->stop();
        delete s_timer;
        s_timer = nullptr;
    }
    play_data::unlisten(s_listen);
    s_started = false;
}

void reload()
{
    const SyncConf was = s_conf;
    s_conf = sync_files::load();
    s_dirty = true;
    if (s_started) apply_conf();
    // What is published again goes out at once.
    if (s_conf.publish_activity != was.publish_activity) {
        s_names_sent.clear();
        s_week_sent.clear();
        s_finals_sent.clear();
    }
    if (s_conf.publish_games != was.publish_games) s_games_sent.clear();
    // Play time no longer published: the finished days go from the broker
    // too (the link clears today's, the week and the names itself).
    u64 posix = 0;
    LocalTime today{};
    if (was.publish_activity && !s_conf.publish_activity && running() && time_local_now(&posix, &today))
        for (int k = 1; k <= 14; k++) post_publish("activity/" + date_before(today, k), "", true);
}

void sync_now()
{
    s_dirty = true;
    s_names_sent.clear();
    s_week_sent.clear();
    s_finals_sent.clear();
    sync_icons::again();
    if (s_agent) {
        agent_ok(agent_client::sync_now(), "sync now");
    } else if (s_shared) {
        std::lock_guard<std::mutex> lk(s_shared->m);
        s_shared->sync_now = true;
        wake(*s_shared);
    } else {
        return;
    }
    tick();
    if (!play_data::busy("")) play_data::fetch(nullptr);
}

void changed()
{
    s_dirty = true;
}

namespace
{
// The agent said "offline" (or 2 s went by): PlayGuard's session on it ends.
// The same through the agent's own control (bl:link's Info): it said "offline"
// (or 5 s went by), PlayGuard's session on it, if there is one, ends.
void wait_offline_control(int left, std::function<void()> then)
{
    BlRelayInfo info;
    if (left > 0 && bl_relay_info(&info) == 0 && info.online) {
        aurore::delay(AGENT_POLL_MS, [left, then]() { wait_offline_control(left - 1, then); });
        return;
    }
    if (s_agent) agent_leave();
    if (then) then();
}

// pg:agent registered (or 3 s went by): the link moves to the agent.
void wait_agent(int left)
{
    if (left > 0 && !agent_client::available()) {
        aurore::delay(AGENT_POLL_MS, [left]() { wait_agent(left - 1); });
        return;
    }
    reload();
}
}   // namespace

void agent_stopping(std::function<void()> then)
{
    // The agent's own control (bl:link, the same for every Boréale homebrew) works
    // whether or not PlayGuard has a session on it (another homebrew may have
    // installed it): it leaves the broker, "offline" said, and stays away until
    // it is stopped or told to come back (agent_update does, at its end).
    if (bl_relay_available() && bl_relay_shutdown() == 0) {
        wait_offline_control(20, std::move(then));
        return;
    }
    // No agent answers (none installed, or one that does not know the commands):
    // nothing to wait for.
    if (s_agent) agent_leave();
    if (then) then();
}

void hold(bool on)
{
    s_hold = on;
}

void agent_started()
{
    // pg:agent is there once the agent is up, a moment after its start.
    wait_agent(30);
}

Status status()
{
    Status st;
    st.enabled = s_conf.enabled;
    st.ready = s_conf.enabled && !sync_conf_problem(&s_conf);
    st.running = running();
    st.agent = s_agent;
    st.agent_refused = s_agent_refused;
    if (s_agent || s_agent_refused) st.agent_version = s_hello.version;
    if (s_agent) {
        st.link = s_agent_status.link;
        st.pending = s_agent_status.pending + s_queue.size();
        st.agent_read_only = s_agent_status.read_only;
        // Its turns stamp the status with the system tick, which PlayGuard
        // reads too.
        const uint64_t now = bl_now_ms();
        if (s_agent_status.uptime_ms && now > s_agent_status.uptime_ms) st.agent_quiet_ms = now - s_agent_status.uptime_ms;
    } else if (s_shared) {
        std::lock_guard<std::mutex> lk(s_shared->m);
        st.link = s_shared->status;
        st.pending = s_shared->pending + s_queue.size();
    }
    return st;
}

std::vector<std::string> log_lines()
{
    if (s_agent) {
        std::string text;
        std::vector<std::string> lines;
        if (!agent_ok(agent_client::log(&text), "log")) return lines;
        for (size_t at = 0; at < text.size();) {
            size_t end = text.find('\n', at);
            if (end == std::string::npos) end = text.size();
            if (end > at) lines.push_back(text.substr(at, end - at));
            at = end + 1;
        }
        return lines;
    }
    if (!s_shared) return {};
    std::lock_guard<std::mutex> lk(s_shared->m);
    return std::vector<std::string>(s_shared->log.begin(), s_shared->log.end());
}

std::string report_section()
{
    const SyncConf c = s_started ? s_conf : sync_files::load();
    const Status st = status();
    static const char* const STATES[] = { "off", "waiting", "connecting", "online" };
    std::string out = "\n=== Remote link ===\n";
    if (!sync_files::exists()) return out + "not set up\n";
    out += std::format("settings    : enabled={} ready={} tls={} mqtt={} user={} anonymous={} policy={} timer_writes={} "
                       "discovery={} report={} activity={} poll={}s\n",
                       c.enabled ? 1 : 0, st.ready ? 1 : 0, c.tls ? 1 : 0, sync_mqtt_version_name(c.mqtt_version),
                       c.username[0] ? "set" : "none",
                       c.allow_anonymous ? 1 : 0, sync_policy_name(c.policy), c.remote_timer_writes ? 1 : 0,
                       c.ha_discovery ? 1 : 0, c.publish_report ? 1 : 0, c.publish_activity ? 1 : 0, c.poll_s);
    if (!ha_update_flow::installed().empty())
        out += std::format("integration : {} (Home Assistant {}){}\n", ha_update_flow::installed(),
                           ha_update_flow::homeassistant().empty() ? "?" : ha_update_flow::homeassistant(),
                           ha_update_flow::newer().empty() ? "" : ", " + ha_update_flow::newer() + " available");
    if (st.agent || st.agent_refused)
        out += std::format("agent       : {} {}\n", st.agent_version,
                           st.agent ? (st.agent_read_only ? "(holds the link, read-only)" : "(holds the link)")
                                    : "(another protocol: not used)");
    // A link that stopped turning keeps its last status: say so, the
    // session line below is then that old view.
    if (st.agent && st.agent_quiet_ms >= AGENT_QUIET_MS)
        out += std::format("agent loop  : last turn {} s ago (stuck: its status below is that old)\n",
                           st.agent_quiet_ms / 1000);
    // The agent's last lines, its watchdog's among them: what it did while
    // PlayGuard was not there to log it.
    std::string tail;
    if (st.agent) {
        const std::vector<std::string> lines = log_lines();
        for (size_t i = lines.size() > AGENT_REPORT_LINES ? lines.size() - AGENT_REPORT_LINES : 0; i < lines.size(); i++)
            tail += "  " + without_broker(lines[i], c.host) + "\n";
        if (!tail.empty()) tail = "agent's log : its last lines, oldest first\n" + tail;
    }
    // The agent's watchdog keeps its lines on the SD card too: a console
    // restarted to free the link has lost the log above.
    std::string kept;
    if (paths::read_file(sync_files::system_dir() + "/agent_watchdog.log", kept)) {
        std::vector<std::string> stops;
        for (size_t at = 0; at < kept.size();) {
            size_t end = kept.find('\n', at);
            if (end == std::string::npos) end = kept.size();
            if (end > at) stops.push_back(kept.substr(at, end - at));
            at = end + 1;
        }
        if (!stops.empty()) tail += "agent stops : its watchdog's last lines (SD card), oldest first\n";
        for (size_t i = stops.size() > WATCHDOG_REPORT_LINES ? stops.size() - WATCHDOG_REPORT_LINES : 0;
             i < stops.size(); i++)
            tail += "  " + stops[i] + "\n";
    }
    if (!st.running) return out + "session     : not running\n" + tail;
    const SyncStatus& l = st.link;
    out += std::format("session     : {} mqtt={} connects={} publishes={} orders={} rejected={} dropped={} pending={}\n",
                       STATES[l.state <= SyncLink_Online ? l.state : 0],
                       l.protocol == MQTT_V5 ? "5.0" : l.protocol == MQTT_V311 ? "3.1.1" : "-", l.connects, l.publishes,
                       l.orders, l.rejected, l.dropped, st.pending);
    // "cannot find <host>": reports are public, the broker's name is not.
    if (l.error[0]) out += std::format("last error  : {}\n", without_broker(l.error, c.host));
    if (l.last_result[0]) out += std::format("last order  : {}\n", l.last_result);
    return out + tail;
}

}   // namespace sync_flow
