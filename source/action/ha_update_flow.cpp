// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/ha_update_flow.hpp"
#include "kit_text.hpp"

#include <aurore.hpp>
#include <ctime>

#include "action/notices.hpp"
#include "activity/ha_update_activity.hpp"
#include "ui/play_ui.hpp"
#include "util/agent_latest.hpp"
#include "util/config.hpp"
#include "util/paths.hpp"
#include "util/sync_files.hpp"
#include "util/sys_updates.hpp"
#include "util/update.hpp"

using namespace aurore::literals;

namespace ha_update_flow
{

namespace
{
constexpr const char* NOTICE = "ha_integration";

bool s_loaded = false, s_checking = false, s_fetching_notes = false;
std::string s_doc;   // as on the SD card
sync_files::Integration s_info;

// What PlayGuard's own check found this session, when the agent's reading
// (latest.conf) was absent or old: kept in memory only, the agent is the one
// who keeps it on the SD card (as sys_update_flow does).
std::string s_own;
int64_t     s_own_at = 0;
// The release whose changelog was asked for this session: one try each.
std::string s_notes_tried;

// The newest release: the agent's reading while it is fresh, unless a check
// made here since is newer; else what that check found; else none known.
std::string latest()
{
    const agent_latest::Reading r = agent_latest::read();
    const int64_t now = (int64_t)std::time(nullptr);
    if (agent_latest::versions_fresh(r, now) && r.checked >= s_own_at) return r.integration;
    return s_own;
}

std::string changelog_file()
{
    return paths::cache_dir() + "/ha_changelog.md";
}

void load()
{
    if (s_loaded) return;
    s_loaded = true;
    if (!paths::read_file(sync_files::integration_file(), s_doc)) s_doc.clear();
    s_info = sync_files::parse_integration(s_doc);
}

// A check of its own only when the agent's reading is not fresh (the agent
// off, not installed, or not running) and none was made since PlayGuard opened.
bool due()
{
    const int64_t now = (int64_t)std::time(nullptr);
    return config::get().update_daily && !agent_latest::versions_fresh(agent_latest::read(), now) && s_own_at == 0;
}

// What changed since the installed version: the newer release's
// CHANGELOG.md, unless kept already or tried already this session.
void fetch_notes(const std::string& newer_release)
{
    if (s_fetching_notes || s_notes_tried == newer_release) return;
    std::string kept;
    if (!paths::read_file(changelog_file(), kept)) kept.clear();
    if (!changelog::release_notes(kept, newer_release).empty()) return;
    s_fetching_notes = true;
    s_notes_tried = newer_release;
    ui::in_background("integration changelog", [newer_release]() {
        std::string md, error;
        const bool fetched = sys_updates::fetch_integration_changelog(newer_release, &md, &error);
        if (ui::quitting()) return;
        aurore::sync([md, fetched, error]() {
            s_fetching_notes = false;
            if (!fetched) {
                aurore::Logger::warning("ha integration: changelog: {}", error);
                return;
            }
            const std::string file = changelog_file();
            ui::write_later("integration changelog", [file, md]() {
                paths::ensure_dir(paths::cache_dir());
                std::string err;
                if (!paths::atomic_write(file, md, &err))
                    aurore::Logger::warning("ha integration: changelog not kept: {}", err);
            }, file);
        });
    });
}

void note()
{
    const std::string newest = newer();
    if (newest.empty()) {
        notices::clear(NOTICE);
        return;
    }
    notices::set(NOTICE, notices::Level::Info, aurore::getStr("playguard/notices/ha_integration", newest),
                 aurore::getStr("playguard/notices/ha_integration_detail", s_info.version), kit_text::str("notices/whats_new"),
                 []() { open(); });
    fetch_notes(newest);
}

void check()
{
    if (s_checking || s_info.version.empty()) return;
    s_checking = true;
    const std::string installed = s_info.version;
    ui::in_background("integration update check", [installed]() {
        std::string error;
        const std::string found = sys_updates::fetch_integration(&error);
        if (ui::quitting()) return;
        aurore::sync([installed, found, error]() {
            s_checking = false;
            if (!error.empty()) aurore::Logger::warning("ha integration: update check: {}", error);
            if (found.empty()) return;   // what the last check found stays
            s_own = found;
            s_own_at = (int64_t)std::time(nullptr);
            if (update::compare_versions(found, installed) > 0)
                aurore::Logger::info("ha integration: {} installed, {} available", installed, found);
            else
                aurore::Logger::info("ha integration: {} installed, up to date", installed);
            note();
        });
    });
}

// A new document: the versions, the bell, a check when the version is new.
void apply(const std::string& doc)
{
    const std::string before = s_info.version;
    s_doc = doc;
    s_info = sync_files::parse_integration(doc);
    if (s_info.version.empty()) aurore::Logger::info("ha integration: none");
    else aurore::Logger::info("ha integration: {} (Home Assistant {})", s_info.version, s_info.homeassistant);
    note();
    if (!s_info.version.empty() && s_info.version != before && due()) check();
}
}   // namespace

void at_start()
{
    load();
    note();
    if (!s_info.version.empty() && due()) check();
}

void check_now()
{
    load();
    check();
}

void received(const std::string& doc)
{
    load();
    if (doc == s_doc) return;   // again at each connection
    sync_files::write_integration(doc);
    apply(doc);
}

void reload()
{
    std::string doc;
    if (!paths::read_file(sync_files::integration_file(), doc)) doc.clear();
    s_loaded = true;
    if (doc != s_doc) apply(doc);
}

std::string installed()
{
    load();
    return s_info.version;
}

std::string homeassistant()
{
    load();
    return s_info.homeassistant;
}

std::string newer()
{
    load();
    const std::string newest = latest();
    if (newest.empty() || s_info.version.empty() || update::compare_versions(newest, s_info.version) <= 0) return "";
    return newest;
}

void open()
{
    aurore::Application::pushActivity(new HaUpdateActivity());
}

std::vector<changelog::Line> changes()
{
    ui::settle_writes(changelog_file());   // the changelog the check just kept
    std::string md;
    const std::string newest = newer();
    if (newest.empty() || !paths::read_file(changelog_file(), md) || changelog::release_notes(md, newest).empty())
        return {};
    return changelog::newer_than(md, s_info.version);
}

}   // namespace ha_update_flow
