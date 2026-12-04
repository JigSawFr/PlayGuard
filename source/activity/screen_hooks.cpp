// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/screen_hooks.hpp"

#include <dirent.h>
#include <sys/stat.h>

#include <aurore.hpp>

#include <string>
#include <utility>
#include <vector>

#include <aurore/cadran/ui/cadran_modal.hpp>
#include <aurore/cadran/ui/hooks.hpp>
#include <aurore/cadran/ui/prefs.hpp>

#include "action/export_flow.hpp"
#include "action/fw_gate.hpp"
#include "action/ha_update_flow.hpp"
#include "action/hbmenu_lock.hpp"
#include "action/log_logic.hpp"
#include "action/others_update.hpp"
#include "action/pin_lock.hpp"
#include "action/sys_update_flow.hpp"
#include "action/aurore_hooks_flow.hpp"
#include "action/frame_stats_flow.hpp"
#include "action/notices.hpp"
#include "action/pt_log_flow.hpp"
#include "action/shared_look.hpp"
#include "action/sync_flow.hpp"
#include "action/upload_flow.hpp"
#include "activity/firmware_gate_activity.hpp"
#include "activity/lock_activity.hpp"
#include "activity/main_activity.hpp"
#include "activity/notices_activity.hpp"
#include "tab/dev_tab.hpp"
#include "util/sync_files.hpp"
#include "util/table_export.hpp"
#include "app.hpp"
#include "core/sim_env.h"
#include "core/sysinfo.h"
#include "tab/tab_base.hpp"
#include "ui/app_hooks.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "bl_cache.h"
#include "util/paths.hpp"
#include "util/pt_upload.hpp"
#include "util/sync_files.hpp"
#ifndef __SWITCH__
#include "sim/sim_homebrew.hpp"
#endif
#include "view/title_state.hpp"

using namespace aurore::literals;

namespace
{
// PlayGuard's logo (branding/mark.svg), Cadran's mark in the header: the
// icon's shield in the aurora's colours (Aurore's teal to violet) around the
// night, the play sign inside.
void mark(NVGcontext* vg, float w, float h)
{
    nvgScale(vg, w / 256.0f, h / 256.0f);
    nvgTranslate(vg, 128, 130);
    nvgScale(vg, 1.3f, 1.3f);
    nvgTranslate(vg, -128, -130);
    nvgBeginPath(vg);
    nvgMoveTo(vg, 128, 42);
    nvgBezierTo(vg, 154, 54, 180, 60, 204, 60);
    nvgLineTo(vg, 204, 126);
    nvgBezierTo(vg, 204, 172, 174, 200, 128, 218);
    nvgBezierTo(vg, 82, 200, 52, 172, 52, 126);
    nvgLineTo(vg, 52, 60);
    nvgBezierTo(vg, 76, 60, 102, 54, 128, 42);
    nvgClosePath(vg);
    nvgFillColor(vg, nvgRGB(0x0E, 0x1A, 0x33));
    nvgFill(vg);
    nvgStrokeWidth(vg, 16);
    nvgLineJoin(vg, NVG_ROUND);
    nvgStrokePaint(vg, nvgLinearGradient(vg, 52, 42, 204, 218, nvgRGB(0x00, 0xFF, 0xCC), nvgRGB(0x8A, 0x5C, 0xFF)));
    nvgStroke(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, 108, 98);
    nvgLineTo(vg, 156, 130);
    nvgLineTo(vg, 108, 162);
    nvgClosePath(vg);
    nvgFillColor(vg, nvgRGB(0xE8, 0xEE, 0xF7));
    nvgFill(vg);
    nvgStrokeWidth(vg, 10);
    nvgStrokeColor(vg, nvgRGB(0xE8, 0xEE, 0xF7));
    nvgStroke(vg);
}

// The header's pill over every screen: PlayGuard's own pause while the
// parent is in it (said calmly, as a state of the tab would be: it ends by
// itself), parental controls unlocked, then read-only; a tap goes where that
// is undone, or says why (view/title_state).
bool pill(cadran::PillMode& mode)
{
    using Kind = TitleState::Kind;
    const bool paused = ui::known_paused();
    const bool unlocked = ui::known_unlocked() && !paused;
    Kind kind;
    if (paused) {
        mode.text = "playguard/cadran/pill/paused"_i18n;
        mode.icon = "pause";
        mode.tone = cadran::Tone::OK;
        kind = Kind::PAUSED;
    } else if (unlocked) {
        mode.text = "playguard/cadran/pill/unlocked"_i18n;
        mode.icon = "unlock";
        kind = Kind::UNLOCKED;
    } else if (app::read_only()) {
        mode.text = "cadran/pill/read_only"_i18n;
        mode.icon = "pencil-off";
        kind = Kind::READ_ONLY;
    } else {
        return false;
    }
    mode.on_tap = [kind]() { TitleState::open(kind); };
    return true;
}

// The look PlayGuard shares with the other Boréale homebrews (config
// look_shared): its words, as config::sanitize keeps them.
shared_look::Look look_of(const config::Config& c)
{
    return { c.look.language, c.look.theme, c.look.text_size, c.look.effects };
}

bool look_ok(const std::string& key, const std::string& value)
{
    config::Config c = config::get();
    std::string*   field = key == "language" ? &c.look.language
                         : key == "theme"    ? &c.look.theme
                         : key == "text_size" ? &c.look.text_size
                         : key == "effects"   ? &c.look.effects
                                              : nullptr;
    if (!field) return false;
    *field = value;
    config::sanitize(c);
    return *field == value;
}

void write_shared(const std::string& text)
{
    std::string error;
    const std::string file = shared_look::file(paths::sd_root());
    if (text.empty()) return;
    if (!paths::ensure_dir(file.substr(0, file.rfind('/'))) || !paths::atomic_write(file, text, &error))
        aurore::Logger::warning("shared look: {} not written: {}", file, error);
}

// At start: the shared look's values replace PlayGuard's, before the first
// screen is drawn.
void follow_shared_look()
{
    config::Config& c = config::get();
    if (!c.look_shared) return;
    std::string text;
    paths::read_file(shared_look::file(paths::sd_root()), text);
    shared_look::Look look = look_of(c);
    write_shared(shared_look::follow(text, look, look_ok));
    c.look.language = look.language;
    c.look.theme = look.theme;
    c.look.text_size = look.text_size;
    c.look.effects = look.effects;
}

// After a change saved: the others take it at their next start.
void share_look()
{
    const config::Config& c = config::get();
    if (!c.look_shared) return;
    std::string text;
    paths::read_file(shared_look::file(paths::sd_root()), text);
    write_shared(shared_look::publish(text, look_of(c)));
}

// The screen names of the main screen's tabs, and their sidebar positions.
const std::pair<const char*, int> TABS[] = {
    { "tab/dashboard", ui::tab::dashboard },       { "tab/play_timer", ui::tab::play_timer },
    { "tab/activity", ui::tab::activity },         { "tab/restrictions", ui::tab::restrictions },
    { "tab/security", ui::tab::security },         { "tab/history", ui::tab::history },
    { "tab/console", ui::tab::console },           { "tab/boreale_hub", ui::tab::boreale },
    { "tab/preferences", ui::tab::preferences },
    { "tab/about", ui::tab::about },
};
}   // namespace

void install_screen_hooks()
{
    ui::hooks::Hooks& h = ui::hooks::get();

    h.is_main = [](aurore::Activity* a) { return dynamic_cast<MainActivity*>(a) != nullptr; };
    h.open_tab = [](aurore::Activity* main, int position, const std::string& row) {
        static_cast<MainActivity*>(main)->open_tab(position, row);
    };
    h.update_title = [](aurore::Activity* main) { static_cast<MainActivity*>(main)->update_title(); };
    h.push_main = [](int position, const std::string& row) {
        auto* main = new MainActivity();
        aurore::Application::pushActivity(main, aurore::TransitionAnimation::NONE);
        main->open_tab(position, row);
    };

    h.refresh_shown = []() { TabBase::refresh_shown(); };
    h.shown_screen = []() { return TabBase::shown_screen(); };
    h.main_screen = []() { return TabBase::main_screen(); };
    h.is_tab = [](aurore::View* v) { return dynamic_cast<TabBase*>(v) != nullptr; };
    h.tab_position = [](const std::string& screen) {
        for (const auto& [name, position] : TABS)
            if (screen == name) return position;
        return -1;
    };
    h.settings_tab = []() { return ui::tab::preferences; };
    // main.xml's order: Today | timer, activity, restrictions, security, history | console, boreale | preferences, about.
    h.rail_icons = []() {
        return std::vector<std::string>{ "today", "", "timer", "activity", "shield", "lock",
                                         "history", "", "chip", "sparkle", "", "settings", "info" };
    };
    // The lines of PlayGuard's own screens that Cadran dresses, and their icons.
    h.screen_icons = []() {
        return std::vector<std::pair<const char*, const char*>>{
            // First steps
            { "ob_pin", "key" }, { "ob_limit", "timer" }, { "ob_clock", "globe" }, { "ob_unlink", "phone" },
            { "ob_alarm", "bell" }, { "ob_protect", "lock" }, { "ob_at_start", "sparkle" }, { "ob_close", "check" },
            { "ob_support", "heart" },
            // A firmware not checked yet
            { "fg_update", "download" }, { "fg_read_only", "eye" }, { "fg_probe", "tools" }, { "fg_risk", "alert" },
            { "fg_remember", "save" }, { "fg_quit", "stop" },
            // Recovery
            { "rc_reset_pin", "key" }, { "rc_delete", "trash" }, { "rc_continue", "chevron-right" },
            // The play timer's Advanced
            { "pa_show", "eye" }, { "pa_alarm", "bell" }, { "pa_pause", "pause" }, { "pa_resume", "today" },
            { "pa_diag", "code" },
            // A game
            { "ga_today", "today" }, { "ga_week", "calendar" }, { "ga_total", "history" },
            { "ga_launches", "gamepad" }, { "ga_first", "flag" }, { "ga_last", "timer" }, { "ga_rating", "shield" },
        };
    };

    h.send_report = []() { upload_flow::choose(); };

    // PlayGuard itself, for the header: its version and commit, its logo,
    // its pill's states, the console's clock, a tab's name.
    h.version = []() { return app::display_version(); };
    h.commit = []() { return app::badge_commit(); };
    h.is_release = []() { return app::is_release(); };
    h.read_only = []() { return app::read_only(); };
    h.pill = pill;
    h.today = []() { return ui::today_date(); };
    h.mark = mark;
    h.tab_title = [](const std::string& screen) {
        return screen.starts_with("tab/") ? aurore::getStr("playguard/tabs/" + screen.substr(4)) : std::string();
    };
    // The look's preferences live in config.json, and in the look the
    // Boréale homebrews share while Preferences says so (action/shared_look);
    // the simulators' flags are PLAYGUARD_SIM_* (core/sim_env.h).
    h.save_prefs = []() {
        const bool saved = ui::save_config();
        share_look();
        return saved;
    };
    // Preferences › Palette lists the user's theme files there, after Aurore's presets.
    h.themes_dir = []() { return paths::themes_dir(); };
    h.env_flag = [](const char* name) { return sim_env_flag((std::string("PLAYGUARD_SIM_") + name).c_str()); };
    follow_shared_look();
    ui::use_prefs(config::get().look);

    // The notes PlayGuard adds to its dialogs, drawn small at the bottom with
    // their icon: the linked phone app and its help before unlinking, what
    // the DNS's blocking changes, the unlock, a game about to be suspended.
    cadran::add_note("playguard/pairing/note", "phone");
    cadran::add_note("playguard/pairing/decode_note", "code");
    cadran::add_note("playguard/cadran/today/dns_sync_note", "phone");
    cadran::add_note("playguard/cadran/today/dns_time_note", "globe");
    cadran::add_note("playguard/play_timer/gate/body", "unlock");
    cadran::add_note("playguard/cadran/dialog/unlock_short", "unlock");
    cadran::add_note("playguard/play_timer/suspend_warning", "alert", true);

    // What PlayGuard's own ui/ and view/ ask (ui/app_hooks.hpp).
    ui::app_hooks::Hooks& a = ui::app_hooks::get();
    a.open_notices = []() { NoticesActivity::open(); };
    a.open_firmware_screen = []() { aurore::Application::pushActivity(new FirmwareGateActivity()); };
    // The hook is boreale-kit's name for "the screen of the developer switches".
    a.make_dev_tab = []() -> aurore::View* { return new DevTab(); };
    a.note_write = [](const char* what, bool ok) { notices::note_write(what, ok); };
    a.lock_screen_up = []() {
        for (aurore::Activity* act : aurore::Application::getActivitiesStack())
            if (dynamic_cast<LockActivity*>(act)) return true;
        return false;
    };
    a.error_key = [](const std::string& key) -> std::string {
        // Read-only for a firmware not checked yet: the firmware screen turns
        // it off, not the developer switch.
        return key == "read_only" && fw_gate::needed() ? "read_only_fw" : "";
    };
    a.may_replace_self = [](bool hand_over) {
        if (hand_over) return pin_lock::before_handing_over(hbmenu_lock::locked());
        // Replacing PlayGuard can undo everything it guards: the PIN is asked
        // whenever one is set, whatever Protect PlayGuard with the PIN says
        // (unless it was entered since PlayGuard opened).
        if (pin_lock::confirm()) return true;
        ui::refuse(pin_lock::refusal_text());
        return false;
    };
    a.update_checked = [](const update::Result& r) { others_update::check(r); };
    a.also_check = []() {
        sys_update_flow::check_now();   // Atmosphère, hekate, firmware: in the notification bell
        ha_update_flow::check_now();    // the Home Assistant integration, once known: there too
    };
    a.also_at_start = []() {
        sys_update_flow::at_start();
        ha_update_flow::at_start();
    };
    a.report_files = []() -> std::function<ui::app_hooks::Hooks::ReportFiles()> {
        // The recorder's file only while it records: the developer is after it.
        const bool pt_log = config::get().pt_log;
        return [pt_log]() { return pt_upload::debug_files(pt_log); };
    };
    // The shared icon cache (boreale-link's bl_cache, config/boreale/cache/icons):
    // what the diagnostic report's "caches" section counts, in developer mode.
    a.icon_cache_stats = [](uint64_t* files, uint64_t* bytes) {
        std::string dir = paths::sd_root();
        if (dir.empty()) return false;
        if (dir.back() != '/') dir += '/';
        dir += BL_CACHE_ICONS_DIR;
        DIR* d = opendir(dir.c_str());
        if (!d) return false;
        *files = 0;
        *bytes = 0;
        while (const dirent* e = readdir(d)) {
            if (e->d_name[0] == '.') continue;
            struct stat st;
            if (stat((dir + "/" + e->d_name).c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;
            (*files)++;
            *bytes += (uint64_t)st.st_size;
        }
        closedir(d);
        return true;
    };
    // The journal screen (boreale-kit): the agent's file and what it answers over IPC,
    // the settings written into agent.conf, and the table export of the lines shown.
    a.agent_log_file = []() { return sync_files::agent_log_file(); };
    a.agent_log_lines = []() { return sync_flow::log_lines(); };
    a.save_agent_log = [](const std::string& level, int max_kb, int keep_files, bool* changed, std::string* error) {
        return sync_files::save_agent_log(level, max_kb, keep_files, changed, error);
    };
    a.save_agent_ntp = [](const std::string& host, bool* changed, std::string* error) {
        return sync_files::save_agent_ntp(host, changed, error);
    };
    a.export_log = [](const std::vector<log_logic::Line>& shown) {
        table_export::Table t;
        t.title    = "PlayGuard — " + "playguard/sync/log"_i18n;
        t.subtitle = ui::now_stamp();
        t.sheet    = "playguard/sync/log"_i18n;
        t.columns  = {
            { "when", "playguard/history/when"_i18n, false },
            { "level", "kit/log/level"_i18n, false },
            { "module", "kit/log/module"_i18n, false },
            { "text", "playguard/history/columns/details"_i18n, false },
        };
        for (const log_logic::Line& l : shown)
            t.rows.push_back({ l.time, log_logic::level_name(l.level), l.module, l.text });
        export_flow::choose("export journal", "journal", [t]() { return t; });
    };
    a.notice_set = [](const std::string& id, const std::string& title, const std::string& text, const std::string& button,
                      std::function<void()> action, bool action_needed) {
        notices::set(id, action_needed ? notices::Level::Action : notices::Level::Info, title, text, button, std::move(action));
    };
    a.notice_clear = [](const std::string& id) { notices::clear(id); };
#ifndef __SWITCH__
    // The simulated SD card's files first (PLAYGUARD_SIM_FORWARDERS puts the
    // patches forwarders need there).
    a.before_patch_report = []() {
        if (sim_env_flag("PLAYGUARD_SIM_FORWARDERS")) sim_homebrew::seed(paths::sd_root());
    };
#endif
    a.mode_changed = []() {
        pt_log_flow::apply();
        frame_stats_flow::apply();
        aurore_hooks_flow::apply();
        sync_flow::changed();   // read-only mode is in the remote link's state
        SysInfo si;             // and in what the agent may do
        sysinfo_get(&si);
        char fw[16];
        sysinfo_version_string(si.hos_version, fw, sizeof(fw));
        sync_files::set_console(fw, app::read_only());
        sync_files::export_nro_state();
    };
}
