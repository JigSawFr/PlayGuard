// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
// The documents the remote link publishes (activity, names, week, games,
// system), built from the play log; split out of sync_flow.cpp.
#include "action/sync_docs.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <map>
#include <memory>
#include <aurore.hpp>
#include <aurore/extern/nlohmann/json.hpp>

#include "action/game_scan.hpp"
#include "action/play_data.hpp"
#include "action/sys_update_flow.hpp"
#include "action/title_names.hpp"
#include "app.hpp"
#include "core/console_info.h"
#include "sync/sync_games.h"
#include "sync/sync_state.h"
#include "sync/sync_system.h"
#include "ui/play_ui.hpp"
#include "util/doc_buffer.hpp"
#include "util/game_cache.hpp"
#include "util/nro.hpp"
#include "util/paths.hpp"
#include "util/sync_files.hpp"
#include "util/title_id.hpp"

namespace sync_docs
{

namespace
{
using Clock = std::chrono::steady_clock;

constexpr auto ACCOUNTS_FRESH = std::chrono::minutes(15);
// The largest document a builder is let grow to (a console with hundreds of games).
constexpr size_t DOC_LIMIT = 1024 * 1024;
constexpr auto SPACE_EVERY = std::chrono::minutes(5);
constexpr size_t GAMES_MAX = 64 * 1024;   // the agent's slot (AGENT_DOC_LARGE): the most played that fit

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

}   // namespace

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
std::string system_doc(const SysInfo& si, uint64_t ts, const SyncConf& conf, SyncDevice* device)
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
    const std::string serial = conf.publish_serial ? ui::real_serial(si).serial : "";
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
                  serial.empty() ? nullptr : serial.c_str(), &conf, nullptr, nullptr, nullptr };
    return doc_buffer::build_sized("system doc", 4096, DOC_LIMIT, [&](char* out, size_t cap) { return sync_system_build(&s, out, cap); });
}

}   // namespace sync_docs
