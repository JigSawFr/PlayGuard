// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/sys_update_flow.hpp"

#include <aurore.hpp>
#include <format>
#include <memory>
#include <mutex>
#include <ctime>
#include <string>
#include <utility>

#include "action/notices.hpp"
#include "action/sys_notes_flow.hpp"
#include "ui/play_ui.hpp"
#include "util/agent_latest.hpp"
#include "util/patches.hpp"
#include "util/paths.hpp"
#include "util/pctl_ops_c.hpp"
#include "util/sys_updates.hpp"
#include "util/update.hpp"

using namespace aurore::literals;

namespace sys_update_flow
{

namespace
{
bool s_checking = false;

// What PlayGuard's own check found this session, when the agent's reading
// (latest.conf) was absent or old: kept in memory only, the agent is the one
// who keeps it on the SD card.
sys_updates::Latest s_own;
int64_t             s_own_at = 0;

// The same kept on the SD card (a cache, like the release lists), so the
// Console tab shows it at once on the next opening instead of after "Check
// for updates". Read once, off the UI thread (at_start).
bool s_kept_read = false;

std::string kept_file() { return paths::cache_dir() + "/sys_latest.json"; }

void keep_own()
{
    const std::string text = sys_updates::encode_latest(s_own, s_own_at);
    aurore::Logger::verbose("system versions: keeping the reading ({} bytes)", text.size());
    ui::write_later("system versions", [text]() {
        std::string err;
        // Only saves a wait on the next opening: a write that fails is just logged.
        if (!paths::ensure_dir(paths::cache_dir()) || !paths::atomic_write(kept_file(), text, &err))
            aurore::Logger::warning("system versions: cannot keep them ({})", err);
    }, "sys_latest");
}


// One entry: `latest` newer than `running`, else none.
void entry(const char* id, const std::string& latest, const std::string& running, const std::string& title,
           const std::string& detail)
{
    if (latest.empty() || running.empty() || update::compare_versions(latest, running) <= 0) notices::clear(id);
    else notices::set(id, notices::Level::Info, title, detail);
}

// The entries from what the last check found, against what runs now.
void note()
{
    const sys_updates::Latest latest = latest_versions();
    SysInfo si;
    sysinfo_get(&si);
    const std::string ams = si.ams_valid ? std::format("{}.{}.{}", si.ams_major, si.ams_minor, si.ams_micro) : "";
    const std::string fw = ui::hos_text(si.hos_version);
    const std::string hekate = installed_hekate();
    aurore::Logger::verbose("system versions: running Atmosphère {}, hekate {}, firmware {}; latest {}, {}, {}", ams, hekate, fw,
                            latest.atmosphere, latest.hekate, latest.firmware);
    entry("sys_atmosphere", latest.atmosphere, ams, aurore::getStr("playguard/notices/sys_atmosphere", latest.atmosphere),
          aurore::getStr("playguard/notices/sys_atmosphere_detail", ams));
    entry("sys_hekate", latest.hekate, hekate, aurore::getStr("playguard/notices/sys_hekate", latest.hekate),
          aurore::getStr("playguard/notices/sys_hekate_detail", hekate));
    // What the notes of Atmosphère and hekate say of that firmware, when they
    // say something: set once they are read (sys_notes_flow::load() calls
    // refresh_entries() then), so the entry does not change under the parent.
    if (!sys_notes_flow::ready()) return;
    const std::string advice = sys_notes_flow::firmware_advice();
    entry("sys_firmware", latest.firmware, si.hos_version ? std::string(fw) : "",
          aurore::getStr("playguard/notices/sys_firmware", latest.firmware),
          aurore::getStr("playguard/notices/sys_firmware_detail", std::string(fw)) + (advice.empty() ? "" : "\n" + advice));
}

void check()
{
    if (s_checking) {
        aurore::Logger::debug("system update check: already running");
        return;
    }
    s_checking = true;
    aurore::Logger::debug("system update check: started");
    ui::in_background("system update check", []() {
        std::string error;
        const sys_updates::Latest found = sys_updates::fetch(&error);
        // The release lists too (one request each): how far behind, and
        // whether the newest firmware is supported yet.
        const sys_notes::Cache lists = ui::quitting() ? sys_notes::Cache{} : sys_notes_flow::fetch_lists();
        if (ui::quitting()) return;
        aurore::sync([found, error, lists]() {
            sys_notes_flow::keep(lists);
            s_checking = false;
            if (!error.empty()) aurore::Logger::warning("system update check: {}", error);
            else aurore::Logger::info("system update check: Atmosphère {}, hekate {}, firmware {}, syspatch {}",
                                      found.atmosphere.empty() ? "?" : found.atmosphere, found.hekate.empty() ? "?" : found.hekate,
                                      found.firmware.empty() ? "?" : found.firmware, found.syspatch.empty() ? "?" : found.syspatch);
            // What could not be read keeps what the last check found.
            if (!found.atmosphere.empty()) s_own.atmosphere = found.atmosphere;
            if (!found.hekate.empty()) s_own.hekate = found.hekate;
            if (!found.firmware.empty()) s_own.firmware = found.firmware;
            if (!found.syspatch.empty()) s_own.syspatch = found.syspatch;
            if (!found.atmosphere.empty() || !found.hekate.empty() || !found.firmware.empty() || !found.syspatch.empty())
                s_own_at = (int64_t)std::time(nullptr);
            if (s_own_at != 0) keep_own();
            note();
            // Tools › Console shows them as the check ends.
            ui::refresh_shown_tab();
        });
    });
}
}   // namespace

// The agent's reading while it is fresh, unless a check made here since is
// newer; else what that check found; else nothing known.
sys_updates::Latest latest_versions()
{
    const agent_latest::Reading r = agent_latest::read();
    const int64_t now = (int64_t)std::time(nullptr);
    if (agent_latest::versions_fresh(r, now) && r.checked >= s_own_at) return r.versions;
    return s_own;
}

// bootloader/update.bin is what hekate loads when it is newer than the
// payload that started it: the version on the SD card. The version sits in
// the first KB of a file of about 200 KB: only that is read, once (the
// Console tab asks for it each time it is shown).
std::string installed_hekate()
{
    static std::mutex lock;
    static bool read = false;
    static std::string version;
    std::lock_guard<std::mutex> guard(lock);
    if (read) return version;
    read = true;
    std::string path = paths::sd_root();
    if (path.empty() || path.back() != '/') path += '/';
    std::string bytes;
    if (paths::read_ends(path + "bootloader/update.bin", 1024, 0, bytes)) version = sys_updates::hekate_version(bytes);
    return version;
}

std::string installed_syspatch()
{
    const patches::Report& r = ui::patch_report();
    return r.syspatch_installed ? sys_updates::syspatch_version(r.log_version) : "";
}

std::string with_latest(const char* which, const std::string& running, bool* newer)
{
    const sys_updates::Latest l = latest_versions();
    const std::string w = which;
    const std::string& latest = w == "atmosphere" ? l.atmosphere
                                : w == "hekate"   ? l.hekate
                                : w == "syspatch" ? l.syspatch
                                                  : l.firmware;
    *newer = !latest.empty() && !running.empty() && update::compare_versions(latest, running) > 0;
    return *newer ? aurore::getStr("playguard/tools/available", running, latest) : running;
}

void at_start()
{
    // The release notes kept, read in the background for the entries below.
    sys_notes_flow::load();
    note();
    if (std::exchange(s_kept_read, true)) return;
    // What the last check found, read off the UI thread, shown at once; a new
    // check only when it is old (or none was kept). Nothing blocks the first screen.
    const std::string file = kept_file();
    ui::in_background("system versions cache", [file]() {
        auto latest = std::make_shared<sys_updates::Latest>();
        auto at     = std::make_shared<int64_t>(0);
        std::string text;
        if (!paths::read_file(file, text) || !sys_updates::decode_latest(text, latest.get(), at.get())) {
            *at = 0;
            aurore::Logger::debug("system versions: no kept reading ({} bytes read)", text.size());
        }
        if (ui::quitting()) return;
        aurore::sync([latest, at]() {
            // A check made meanwhile is newer: it keeps its result.
            if (s_own_at == 0 && *at != 0) {
                s_own    = *latest;
                s_own_at = *at;
                note();
                ui::refresh_shown_tab();
            }
            // The agent's reading (latest.conf) is the check, while it is fresh;
            // here only when it is not (the agent off, not installed, or not
            // running) and PlayGuard's own is absent or over a day old, whatever
            // "Check for updates every day" says: the tiles are not left empty.
            const int64_t now = (int64_t)std::time(nullptr);
            const bool own_fresh = s_own_at != 0 && s_own_at <= now && now - s_own_at < agent_latest::VERSIONS_FRESH_S;
            const bool agent_fresh = agent_latest::versions_fresh(agent_latest::read(), now);
            aurore::Logger::debug("system versions: agent reading {}, own reading {}", agent_fresh ? "fresh" : "old or absent",
                                  own_fresh ? "fresh" : "old or absent");
            if (!agent_fresh && !own_fresh) check();
        });
    });
}

void refresh_entries()
{
    note();
}

void check_now()
{
    check();
}

}   // namespace sys_update_flow
