// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/sync_flow.hpp"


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
#include "action/sync_agent.hpp"
#include "action/sync_docs.hpp"
#include "action/sync_icons.hpp"
#include "action/title_names.hpp"
#include "action/sync_orders.hpp"
#include "action/sync_worker.hpp"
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
sync_agent::State& A()
{
    return sync_agent::state();
}

using sync_worker::Shared;
using sync_worker::without_broker;
using sync_worker::wake;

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

// The link runs from here: PlayGuard's own session, or the agent's.
bool running()
{
    return s_shared != nullptr || A().active;
}

bool wanted()
{
    return s_conf.enabled && !sync_conf_problem(&s_conf);
}

// The link is up: the agent's, or PlayGuard's own session.
bool online()
{
    if (A().active) return A().status.link.state == SyncLink_Online;
    if (!s_shared) return false;
    std::lock_guard<std::mutex> lk(s_shared->m);
    return s_shared->status.state == SyncLink_Online;
}

void post_publish(const std::string& sub, const std::string& payload, bool retained)
{
    klog::debug("link", "publish {} ({} bytes{}), {}", sub, payload.size(), retained ? ", retained" : "", A().active ? "through the agent" : "own session");
    if (A().active) {
        if (sub == "names") sync_agent::ok(agent_client::push(AgentCmd_PushNames, payload), "names");
        else if (sub == "week") sync_agent::ok(agent_client::push(AgentCmd_PushWeek, payload), "week");
        else if (sub == "games") sync_agent::ok(agent_client::push(AgentCmd_PushGames, payload), "games");
        else if (sub.starts_with("activity/")) sync_agent::add_final(sub.substr(9), payload);
        // A report: the agent writes and publishes its own.
        return;
    }
    if (!s_shared) return;
    std::lock_guard<std::mutex> lk(s_shared->m);
    s_shared->pubs[sub] = { payload, retained };
    wake(*s_shared);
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
    const std::string date = sync_docs::date_text(today.year, today.month, today.day);

    const std::string activity = sync_docs::activity_doc(*stats, 0, date, posix);
    if (A().active) {
        if (activity != A().activity && sync_agent::ok(agent_client::push(AgentCmd_PushActivity, activity), "activity"))
            A().activity = activity;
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
    const std::string names = sync_docs::names_doc(*stats, posix);
    if (sync_docs::without_ts(names) != sync_docs::without_ts(s_names_sent)) {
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
    const std::string week = sync_docs::week_doc(*stats, today, posix);
    if (activity_on && sync_docs::without_ts(week) != sync_docs::without_ts(s_week_sent)) {
        s_week_sent = week;
        post_publish("week", week, true);
    }
    const std::string games = games_on ? sync_docs::games_doc(*stats, posix) : "";
    if (!games.empty() && sync_docs::without_ts(games) != sync_docs::without_ts(s_games_sent)) {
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
        const std::string day = sync_docs::date_before(today, k);
        if (day.empty() || s_finals_sent.count(day)) continue;
        s_finals_sent.insert(day);
        post_publish("activity/" + day, sync_docs::activity_doc(*stats, k, day, posix), true);
    }
    if (!s_old_cleared) {
        // The broker keeps the last 14 finished days.
        s_old_cleared = true;
        for (int k = 15; k <= 30; k++) post_publish("activity/" + sync_docs::date_before(today, k), "", true);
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
    const std::string date = dated ? sync_docs::date_text(today.year, today.month, today.day) : "";
    const SyncRecords rec = sync_files::records_from(config::get());
    const std::string version = app::version();

    std::string last_result;
    if (A().active) {
        last_result = A().status.link.last_result;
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
    s.agent_version = A().active ? A().hello.version : nullptr;
    s.read_only = app::read_only();
    s.status = &st;
    s.timer = &pt;
    s.spent_ok = R_SUCCEEDED(sample.session_rc) && R_SUCCEEDED(sample.spent_rc);
    s.spent_ns = sample.spent_ns;
    s.records = &rec;
    s.activity_ok = activity_ok;
    s.activity_s = activity_ok ? (uint32_t)play_data::today_total_s(*stats) : 0;
    s.now = SyncNow_PlayGuard;   // in front: no title has the focus but PlayGuard
    s.agent = A().active;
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
    const std::string body = sync_docs::without_ts(doc);
    if (A().active) {
        // The agent publishes what it gets at once: a change, or the poll's
        // fresh time stamp.
        const auto now = Clock::now();
        const int every = s_conf.poll_s > 2 ? s_conf.poll_s - 1 : 1;
        if (body == s_state_body && now - A().state_at < std::chrono::seconds(every)) return;
        if (s_read_only_sent != (app::read_only() ? 1 : 0)) {
            // nro_state.txt says it (ui::on_mode_changed): the agent reads it
            // again and its discovery follows.
            s_read_only_sent = app::read_only() ? 1 : 0;
            sync_agent::ok(agent_client::reload(), "reload");
        }
        if (A().active && sync_agent::ok(agent_client::push(AgentCmd_PushState, doc), "state")) {
            s_state_body = body;
            A().state_at = now;
        }
        return;
    }
    SyncDevice device;
    const std::string system = sync_docs::system_doc(si, posix, s_conf, &device);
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
    if (A().active) {
        sync_agent::ok(agent_client::reload(), "reload");   // its discovery's select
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
    if (A().active) {
        AgentResult r{};
        r.id = id;
        r.rc = out.rc;
        r.applied = out.applied;
        r.changed = out.changed;
        r.reason = (uint8_t)out.reason;
        r.relock_failed = out.relock_failed;
        sync_agent::ok(agent_client::order_result(r), "result");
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
    if ((fg ? 1 : 0) != A().fg) {
        aurore::Logger::debug("sync: PlayGuard {} the foreground, telling the agent", fg ? "is in" : "left");
        if (!sync_agent::ok(agent_client::set_foreground(fg), "foreground")) return;
        A().fg = fg ? 1 : 0;
        if (fg) s_dirty = true;   // back in front: PlayGuard reads the console again
    }
    AgentStatus st;
    if (!sync_agent::ok(agent_client::status(&st), "status")) return;
    A().status = st;
    klog::verbose("ipc", "agent status read, {} order(s) of ours waiting", s_queue.size());
    sync_agent::flush_finals();
    // The integration's document, as the agent keeps it (sync/integration.json).
    if (Clock::now() - A().integration_read >= INTEGRATION_EVERY) {
        A().integration_read = Clock::now();
        ha_update_flow::reload();
    }
    // One at a time, in the foreground (next_order says when).
    if (A().active && fg && !s_order_running && s_queue.empty()) {
        AgentOrder a;
        if (sync_agent::ok(agent_client::pop_order(&a), "order") && a.id) {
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
    if (!A().hold && wanted() && !A().active && now - A().last_probe >= PROBE_EVERY) {
        A().last_probe = now;
        if (agent_client::available() ? !A().refused : !s_shared) apply_conf();
    }
    if (A().active) agent_tick();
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
    sh->pump = pump;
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
        s_worker = std::thread(sync_worker::run, sh, s_conf, app::version());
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

// The agent runs: its session is the link, PlayGuard's own stops. True when
// the agent holds the link (PlayGuard's session or not).
bool agent_join()
{
    A().refused = false;
    if (!agent_client::available()) return false;
    AgentHelloReply r{};
    Result rc = 0;
    if (!agent_client::open(&r, &rc)) {
        aurore::Logger::warning("sync: the agent did not answer (0x{:08X})", (unsigned)rc);
        return false;
    }
    A().hello = r;
    A().hello.version[sizeof(A().hello.version) - 1] = '\0';
    klog::debug("ipc", "pg:agent opened: version {}, protocol {}, accepted {}", A().hello.version, (unsigned)r.protocol, (unsigned)r.accepted);
    halt();   // "offline" from PlayGuard's own session first; the agent says "online" again below
    if (!r.accepted) {
        // Another protocol: the agent keeps the link to itself (Console ›
        // Optional modules updates it).
        A().refused = true;
        aurore::Logger::warning("sync: the agent {} speaks protocol {}, PlayGuard {}", A().hello.version, r.protocol,
                              AGENT_PROTOCOL);
        return true;
    }
    A().active = true;
    A().fg = -1;
    A().status = AgentStatus{};
    A().state_at = {};
    A().activity.clear();
    A().finals.clear();
    s_dirty = true;
    s_finals_sent.clear();
    s_old_cleared = false;
    s_names_sent.clear();
    s_week_sent.clear();
    s_state_body.clear();
    s_read_only_sent = app::read_only() ? 1 : 0;
    s_profiles_known = false;
    aurore::Logger::info("session: the agent {} holds the link", A().hello.version);
    sync_agent::adopt();
    if (A().active) sync_agent::ok(agent_client::sync_now(), "sync now");
    if (A().active) on_play_data();
    return true;
}

void apply_conf()
{
    if (!wanted()) {
        halt();
        if (A().active) sync_agent::ok(agent_client::reload(), "reload");   // the agent stops its link too
        sync_agent::leave();
        A().refused = false;
        return;
    }
    if (A().active) {
        sync_agent::ok(agent_client::reload(), "reload");   // sync.conf again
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
    // The agent session ends: the orders held for it are dropped, and an answer
    // from before never reaches the next session.
    sync_agent::set_on_leave([]() {
        s_generation++;
        s_queue.clear();
    });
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
    sync_agent::leave();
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
        for (int k = 1; k <= 14; k++) post_publish("activity/" + sync_docs::date_before(today, k), "", true);
}

void sync_now()
{
    s_dirty = true;
    s_names_sent.clear();
    s_week_sent.clear();
    s_finals_sent.clear();
    sync_icons::again();
    if (A().active) {
        sync_agent::ok(agent_client::sync_now(), "sync now");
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
    if (A().active) sync_agent::leave();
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
    if (A().active) sync_agent::leave();
    if (then) then();
}

void hold(bool on)
{
    A().hold = on;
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
    st.agent = A().active;
    st.agent_refused = A().refused;
    if (A().active || A().refused) st.agent_version = A().hello.version;
    if (A().active) {
        st.link = A().status.link;
        st.pending = A().status.pending + s_queue.size();
        st.agent_read_only = A().status.read_only;
        // Its turns stamp the status with the system tick, which PlayGuard
        // reads too.
        const uint64_t now = bl_now_ms();
        if (A().status.uptime_ms && now > A().status.uptime_ms) st.agent_quiet_ms = now - A().status.uptime_ms;
    } else if (s_shared) {
        std::lock_guard<std::mutex> lk(s_shared->m);
        st.link = s_shared->status;
        st.pending = s_shared->pending + s_queue.size();
    }
    return st;
}

std::vector<std::string> log_lines()
{
    if (A().active) {
        std::string text;
        std::vector<std::string> lines;
        if (!sync_agent::ok(agent_client::log(&text), "log")) return lines;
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
