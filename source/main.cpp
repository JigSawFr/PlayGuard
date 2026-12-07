// PlayGuard — Aurore entry point: loads the preferences, registers the
// custom XML views, probes the pctl service and shows the tabbed main screen
// (or the init-error screen).
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  This program is free software under the GNU
// General Public License v3 or later; it comes with NO WARRANTY. See the
// LICENSE file or <https://www.gnu.org/licenses/gpl-3.0.html> for details.
#include <aurore.hpp>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cxxabi.h>
#include <exception>
#include <format>
#include <functional>
#include <typeinfo>
#include <vector>
#ifndef __SWITCH__
#include <fcntl.h>
#include <unistd.h>

#include "sim/sim_archive.hpp"
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include <aurore/cadran/ui/cut_text.hpp>
#include <aurore/cadran/view/cadran_digits.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>
#include <aurore/cadran/view/loading_bar.hpp>
#include <aurore/cadran/view/scroll_view.hpp>

#include "action/crypto_flow.hpp"
#include "action/aurore_hooks_flow.hpp"
#include "action/frame_stats_flow.hpp"
#include "action/screen_name_logic.hpp"
#include "util/lingering.hpp"
#include "util/perf.hpp"
#include "action/fw_gate.hpp"
#include "action/log_logic.hpp"
#include "action/log_prefs_flow.hpp"
#include "action/log_prune_flow.hpp"
#include "action/migration_flow.hpp"
#include "action/pin_lock.hpp"
#include "action/pt_flow.hpp"
#include "action/pt_log_flow.hpp"
#include "action/report_sections.hpp"
#include "action/rescue.hpp"
#include "action/rollback_flow.hpp"
#include "action/rollback_hooks.hpp"
#include "action/session_pause.hpp"
#include "action/sync_flow.hpp"
#include "activity/init_error_activity.hpp"
#include "activity/loading_activity.hpp"
#include "activity/lock_activity.hpp"
#include "activity/main_activity.hpp"
#include "activity/rescue_activity.hpp"
#include "activity/screen_hooks.hpp"
#include "app.hpp"
#include "bl_app.h"
#include "kit_text.hpp"
#include "core/gate_nx.h"
#include "core/platform.h"
#include "core/sim_env.h"
#include "tab/about_tab.hpp"
#include "tab/activity_tab.hpp"
#include "tab/boreale_hub_tab.hpp"
#include "tab/console_tab.hpp"
#include "tab/dashboard_tab.hpp"
#include "tab/history_tab.hpp"
#include "tab/play_timer_tab.hpp"
#include "tab/preferences_tab.hpp"
#include "tab/restrictions_tab.hpp"
#include "tab/security_tab.hpp"
#include "ui/festive_overlay.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/core_log_bridge.hpp"
#include "util/crash_dump.h"
#include "util/crash_report.hpp"
#include "util/data_cleanup.hpp"
#include "util/diagnostics.hpp"
#include "util/http.hpp"
#include "util/nand.hpp"
#include "util/paths.hpp"
#include "util/pctl_ops_c.hpp"
#include "util/session_log.hpp"
#include "util/startup.h"
#include "util/sync_files.hpp"
#include "view/cadran_week.hpp"
#include "view/loading_dial.hpp"
#include "view/loading_mark.hpp"
#include "view/made_in_france.hpp"
#include "view/notice_bell.hpp"
#include "view/play_days.hpp"
#include "view/play_hours.hpp"
#include "view/pt_ring.hpp"
#include "view/pt_state_header.hpp"

using namespace aurore::literals;

namespace
{
// A start-up step reached (util/startup.h), with the time since main().
void mark_step(StartupStep step, const char* name)
{
    startup_mark(step);
    aurore::Logger::debug("start-up: step {} after {} ms", name, startup_elapsed_ms(StartupStep_Main, step));
}

// The return addresses from the caller up, for a crash file: "" when
// none could be read (desktop).
std::string backtrace_here()
{
    CrashDump d{};
    if (!platform_code_range(&d.module_base, &d.module_size)) d.module_base = d.module_size = 0;
    d.frames = crash_dump_backtrace((uint64_t)(uintptr_t)__builtin_frame_address(0), platform_read64, nullptr, d.frame,
                                    CRASH_DUMP_FRAMES);
    if (d.frames == 0) return "";
    std::string out = "backtrace (innermost first, from the terminate handler):\n";
    for (size_t i = 0; i < d.frames; i++) {
        char where[40];
        crash_dump_where(&d, d.frame[i], where, sizeof(where));
        out += std::format("  #{:<3} {}\n", i, where);
    }
    return out;
}

// An exception nothing caught: what it said, the backtrace and the last
// lines logged go to a file of its own, logs/crashes/crash_<date>.txt
// (util/crash_report.hpp), then PlayGuard ends as a crash, so Atmosphère's
// report shows where it was thrown (the stack is not unwound yet). Left to
// std::terminate, it would abort(), which hbloader takes as a normal exit:
// back in hbmenu, Aurore's task thread, still running, crashed hbmenu
// instead.
[[noreturn]] void on_terminate()
{
    // Nothing here may throw: a second std::terminate inside the handler would
    // skip the report. Building the texts allocates (bad_alloc after an
    // out-of-memory), so each step is guarded and falls back to a literal.
    static bool in_handler = false;
    const bool nested = in_handler;   // a crash while reporting: the bare minimum
    in_handler = true;
    const char* name = nullptr;
    if (!nested) {
        try {
            std::string what = "no exception (std::terminate called directly)";
            if (std::exception_ptr e = std::current_exception()) {
                try {
                    std::rethrow_exception(e);
                } catch (const std::exception& x) {
                    what = std::string(typeid(x).name()) + ": " + x.what();
                } catch (...) {
                    what = "an exception not derived from std::exception";
                }
            }
            const std::string summary = "uncaught " + what;
            const std::string trace = backtrace_here();
            name = crash_report::write(std::time(nullptr), summary.c_str(), trace.empty() ? nullptr : trace.c_str());
            std::fprintf(stderr, "%s\n", summary.c_str());
        } catch (...) {
            // Out of memory while describing the exception: report without it.
            try {
                name = crash_report::write(std::time(nullptr), "uncaught exception (no memory to describe it)", nullptr);
            } catch (...) {
            }
        }
    } else {
        std::fputs("PlayGuard: a second failure while reporting a crash\n", stderr);
    }
    try {
        session_log::end_crash(name);
    } catch (...) {
    }
    platform_crash();
    std::abort();
}

// "PlayGuard 1.2.0 (abc1234)" for the session and crash files.
std::string build_name()
{
    return std::format("PlayGuard {} ({})", app::version(), app::commit().empty() ? "?" : app::commit());
}

// The multi-word prefixes of the app's lines: a module is one word of 11
// characters at most (log_logic::set_prefixes; the table outlives the program).
const log_logic::Prefix LOG_PREFIXES[] = {
    { "session pause: ", "pause" },      { "hbmenu lock: ", "hbmenu" },      { "release notes: ", "notes" },
    { "ha integration: ", "ha" },        { "week budget: ", "budget" },      { "extra time: ", "extra" },
    { "lock at exit: ", "lock" },        { "timer health: ", "timer" },      { "games list: ", "games" },
    { "games check: ", "games" },        { "games cache: ", "games" },       { "history list: ", "history" },
    { "rescue report: ", "rescue" },     { "rescue report ", "rescue" },     { "clock check at start-up: ", "clock" },
    { "shared bell: ", "shared" },       { "shared look: ", "shared" },      { "remote link: ", "link" },
    { "dev tools: ", "dev" },            { "system update check: ", "sysupdate" }, { "system versions: ", "sysupdate" },
    { "agent update: ", "agent" },       { "Icon picker: ", "icons" },       { "developer mode: ", "mode" },
    { "child screen while unlocked: ", "lock" }, { "quitting while unlocked: ", "lock" },
    { "Boréale registry: ", "registry" }, { "main screen opened", "ui" },    { "NTP ", "ntp" },
    { "pctl_", "pctl" },
};

// Aurore's lines for the journal until the kit plugs its own sink in
// (log_prefs_flow::apply() once the preferences are read): without it the
// start-up lines (migrations, session, system, rollback) would be lost.
// Dropped right after, or each line would be written twice.
aurore::HookToken s_start_sink;

void keep_log_lines()
{
    log_logic::set_prefixes(LOG_PREFIXES, sizeof(LOG_PREFIXES) / sizeof(LOG_PREFIXES[0]));
    s_start_sink = aurore::Logger::addSink(
        "start-journal", { aurore::LogLevel::LOG_DEBUG, {} },
        [](aurore::Logger::TimePoint when, aurore::LogLevel level, const std::string& module, const std::string& text) {
            static const char LEVELS[] = "EWIDV";
            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(when.time_since_epoch()).count() % 1000;
            const unsigned l = (unsigned)level;
            // The module and the level of the app's own lines, as the kit's sink does.
            const log_logic::Routed r = log_logic::from_sink(l < 5 ? LEVELS[l] : '?', module, text);
            const std::time_t t = std::chrono::system_clock::to_time_t(when);
            if (r.module.empty()) session_log::add(t, (int)ms, r.level, r.text);
            else session_log::add(t, (int)ms, r.level, r.module, r.text);
        });
}

// This run's session file, and a crash file for the run before it when it
// never ended (no end line: a crash PlayGuard did not catch, a hang closed
// from the HOME menu, the console turned off).
void start_session()
{
    const std::time_t now = std::time(nullptr);
    std::tm tmv{};
    char when[32] = "?";
    if (localtime_r(&now, &tmv)) std::strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", &tmv);
    const std::string header = std::format("=== PlayGuard session ===\nstarted : {}\nbuild   : {}\n\n", when, build_name());
    const std::string name = session_log::start(paths::sessions_dir(), now, header);
    crash_report::prepare(paths::crashes_dir(), build_name(), "", name);
    if (name.empty()) aurore::Logger::warning("logs: no session file in {}", paths::sessions_dir());

    session_log::Unfinished before;
    if (session_log::unfinished(paths::sessions_dir(), name, &before)) {
        const std::string details = "last lines of logs/sessions/" + before.name + ":\n" +
                                    session_log::last_lines(before.text, 60);
        const char* crash = crash_report::write(
            now, ("the run of " + before.name + " did not end: a crash PlayGuard did not catch, closed from the HOME "
                  "menu while it hung, or the console turned off").c_str(),
            details.c_str(), false);
        aurore::Logger::warning("logs: the last run ({}) did not end; {}", before.name,
                              *crash ? std::string("see logs/crashes/") + crash : std::string("no crash file written"));
    }
}

// The console, for the session and crash files: "firmware 22.5.0,
// Atmosphère 1.11.1, sysMMC, over a game".
std::string system_line(const SysInfo& si)
{
    const std::string fw = ui::hos_text(si.hos_version);
    const char* storage = diagnostic::storage_name(sysinfo_storage(&si));
    return std::format("firmware {}, Atmosphère {}, {}, {}", fw,
                       si.ams_valid ? std::format("{}.{}.{}", si.ams_major, si.ams_minor, si.ams_micro) : "unknown",
                       storage ? storage : "storage unknown",
                       si.applet_mode ? "from the Album (applet)"
                       : si.forwarder ? "from its HOME menu icon (forwarder)"
                                      : "over a game");
}

// The start-up after the loading screen, one step per frame so the loading
// screen moves along (aurore::sync runs a task after the frame is drawn, and
// one queued from a task waits for the next frame). It took a moment on the
// console (the service probe, the SD-card reads, the main screen's build),
// and the screen stayed black for it. Each step is timed for the diagnostic
// report (util/startup.h).

// The last step: `first` built and shown over the loading screen, which stays
// under it (Aurore's Application::clear() is private). It holds the focus
// the first screen hands back, so nothing focused is ever freed under the
// stack (ui::replace_screen pops a lock or recovery screen).
void show_first(aurore::Activity* first)
{
    // The loading scene ends here: its freezes are no longer set aside in the
    // diagnostic report (kit perf::set_loading).
    perf::set_loading(false);
    aurore::Logger::debug("start-up: loading scene over, showing the first screen");
    perf::Timed timed("First screen");   // the diagnostic report's timings
    aurore::Application::pushActivity(first, aurore::TransitionAnimation::NONE);
    MainActivity::open_child_if_asked();   // Preferences › Start on the child screen
    pt_log_flow::apply();   // Help & diagnostics › Developer › Record the play timer, when on (after fw_gate::prepare)
    frame_stats_flow::apply();  // Help & diagnostics › Developer › Frame statistics, when on
    aurore_hooks_flow::apply(); // the profiler's counters and the inspector's panel, in developer mode
    // Drawn when something changed, and once a second for what changes without
    // saying so (config.json: redraw_on_demand). The frame statistics count
    // the frames drawn and skipped, so they no longer cut it.
    aurore::Application::setRedrawOnDemand(config::get().redraw_on_demand);
    aurore::Logger::debug("start-up: redraw on demand {}", config::get().redraw_on_demand ? "on" : "off");
    crypto_flow::apply();       // Help & diagnostics › Developer › Encryption: which AES and SHA-256 the sealed secrets run on
    log_prune_flow::run();  // the reports and crashes past the limits of About › Help & diagnostics
    mark_step(StartupStep_FirstScreen, "firstscreen");
    rollback_flow::started();   // this build starts: nothing to go back from
    aurore::Logger::info("start-up: first screen ready after {} ms", startup_elapsed_ms(StartupStep_Main, StartupStep_FirstScreen));
}

// The first screen once the intro is over: checked once a frame.
void after_intro(LoadingActivity* loading, aurore::Activity* first)
{
    if (loading->inIntro()) {
        aurore::sync([loading, first]() { after_intro(loading, first); });
        return;
    }
    mark_step(StartupStep_Intro, "intro");
    show_first(first);
}

// Which first screen, once the console is probed: the recovery report, the
// lock screen or the main screen. Constructed only: show_first builds it.
aurore::Activity* choose_first()
{
    // Untested firmware: read-only (or the remembered choice) before any tab is built.
    fw_gate::prepare();
    {
        // What the agent sysmodule may do on PlayGuard's behalf (sync/nro_state.txt).
        SysInfo si;
        sysinfo_get(&si);
        char fw[16];
        sysinfo_version_string(si.hos_version, fw, sizeof(fw));
        sync_files::set_console(fw, app::read_only());
        sync_files::export_nro_state();
    }
    // PIN › Protect PlayGuard with the PIN: checked before every change from now on;
    // "To open PlayGuard" starts on the lock screen.
    pin_lock::install();
    // ... and again after a while away, over whatever is open.
    pin_lock::watch_focus([]() { LockActivity::lock_again(); });
    // The PIN entered pauses parental controls while PlayGuard is open; left
    // or closed, they are back on (after the lock screen's own check).
    session_pause::install();
    // The remote link (MQTT, Home Assistant), when sync.conf turns it on.
    // Before the relock below and the first screen: the agent's records
    // (relock pending, console lock, extra time) are adopted first, and what
    // it changed while PlayGuard was closed goes into the history as
    // PlayGuard's own, not as a change made outside it.
    sync_flow::start();
    // The playguard-rescue sysmodule acted on a RESCUE file: show what it
    // did and let the parent finish, before (and instead of) the lock
    // screen — they are here because they forgot the PIN. Only when the
    // console confirms it (and the sysmodule's proof, for an unlock): anyone
    // can write the report file, and an unconfirmed one leads to the lock
    // screen like any start.
    RescueProof proof;
    auto report = rescue::take(&proof);
    bool old_module = false;   // an unlock by a module from before the proof
    const bool confirmed = report && rescue::confirmed(*report, proof, &old_module);
    // Stopped in the middle of a change last time: lock again before any
    // screen, so a lock screen left with B does not leave the console
    // unlocked. Not after a confirmed recovery unlock: that one is wanted.
    if (!(confirmed && report->mode == RescueMode_Unlock)) pt_flow::relock_if_interrupted();
    if (report) return new RescueActivity(*report, confirmed, old_module);
    // Start on the child screen: instead of the lock screen, whose PIN its
    // Ⓐ asks for as the parent comes in.
    if (config::get().start_child) MainActivity::start_on_child();
    else if (pin_lock::at_start()) return new LockActivity();
    return new MainActivity();
}

void start(LoadingActivity* loading)
{
    mark_step(StartupStep_LoadingDrawn, "loadingdrawn");
    aurore::Logger::info("start-up: loading screen drawn after {} ms", startup_elapsed_ms(StartupStep_Main, StartupStep_LoadingDrawn));
    if (config::get().intro) {
        loading->startIntro();
        aurore::Logger::info("start-up: intro, {} ms at least", LoadingActivity::INTRO_US / 1000);
    }
    const bool probed = app::init();
    mark_step(StartupStep_Probed, "probed");
    if (!probed) {
        aurore::Logger::error("pctl probe failed (0x{:08X}) — showing InitErrorActivity", app::pctl_init_result());
        show_first(new InitErrorActivity());
        return;
    }
    loading->show(LoadingActivity::Step::Settings);
    aurore::sync([loading]() {
        aurore::Activity* first = choose_first();
        mark_step(StartupStep_Settings, "settings");
        loading->show(LoadingActivity::Step::Screen);
#ifndef __SWITCH__
        // Desktop simulation, for a screenshot of the loading screen.
        if (sim_env_flag("PLAYGUARD_SIM_HOLD_LOADING")) {
            aurore::Logger::info("start-up: held on the loading screen (PLAYGUARD_SIM_HOLD_LOADING)");
            delete first;
            return;
        }
#endif
        aurore::sync([loading, first]() { after_intro(loading, first); });
    });
}

// The system this is (sysMMC or emuMMC): its own folder, nand/<key>,
// before config::load() reads its state.json. What the versions before it
// kept for every system goes to the first one started. Then the system in
// the log and in a crash file.
void select_nand_and_log_system()
{
    SysInfo si;
    sysinfo_get(&si);
    const SysStorage storage = sysinfo_storage(&si);
    paths::set_nand(nand::key(storage == SysStorage_SysMMC   ? nand::Storage::SysMMC
                              : storage == SysStorage_EmuMMC ? nand::Storage::EmuMMC
                                                             : nand::Storage::Unknown));
    migration_flow::for_system();
#ifndef __SWITCH__
    sim_seed_activity_archive();   // four made-up months of day-by-day history
#endif
    const std::string system = system_line(si);
    aurore::Logger::info("start-up: {}, {}", build_name(), system);
    crash_report::prepare(paths::crashes_dir(), build_name(), system, session_log::current_name());
}

// The views the XML layouts name, and the bell in the main screen's header
// (Cadran's own look, the footer's hints and the header's badge and
// settings come with Aurore).
void register_views()
{
    aurore::Application::registerXMLView("ScrollView",      ScrollView::create);
    aurore::Application::registerXMLView("PtStateHeader",   PtStateHeader::create);
    aurore::Application::registerXMLView("PtRing",          PtRing::create);
    aurore::Application::registerXMLView("PlayDaysView",    PlayDaysView::create);
    aurore::Application::registerXMLView("PlayHoursView",   PlayHoursView::create);
    aurore::Application::registerXMLView("MadeInFrance",    MadeInFrance::create);
    aurore::Application::registerXMLView("DashboardTab",    DashboardTab::create);
    aurore::Application::registerXMLView("PlayTimerTab",    PlayTimerTab::create);
    aurore::Application::registerXMLView("ActivityTab",     ActivityTab::create);
    aurore::Application::registerXMLView("RestrictionsTab", RestrictionsTab::create);
    aurore::Application::registerXMLView("SecurityTab",     SecurityTab::create);
    aurore::Application::registerXMLView("HistoryTab",      HistoryTab::create);
    aurore::Application::registerXMLView("ConsoleTab",      ConsoleTab::create);
    aurore::Application::registerXMLView("BorealeHubTab",   BorealeHubTab::create);
    aurore::Application::registerXMLView("PreferencesTab",  PreferencesTab::create);
    aurore::Application::registerXMLView("AboutTab",        AboutTab::create);

    aurore::Application::registerXMLView("LoadingMark",     LoadingMark::create);
    aurore::Application::registerXMLView("LoadingDial",     LoadingDial::create);
    aurore::Application::registerXMLView("LoadingBar",      LoadingBar::create);
    aurore::Application::registerXMLView("CadranIcon",      CadranIcon::create);
    aurore::Application::registerXMLView("CadranDigits",    CadranDigits::create);
    aurore::Application::registerXMLView("CadranWeekView",  CadranWeekView::create);

    NoticeBell::install();   // the bell goes in the header's row at the right
}

// After the main loop: the play timer locked again if asked, the tasks and
// writes still running finished, the services closed, the session ended.
void shut_down()
{
    // The pause of parental controls over (closed from the HOME menu too:
    // the exit waits for this), then "Turn back on and quit": locked now
    // that the screen is gone (pt_flow.hpp).
    session_pause::end();
    pt_flow::lock_at_exit_if_asked();

    sync_flow::stop();   // the remote link: "offline" while the network is still up
    // Network tasks still running (an update check, a sign-in waiting for its
    // code): stopped, and waited for a moment, before what they use goes away.
    // The SD-card writes still queued (ui::write_later) are done first.
    http::abort_all();
    ui::finish_background(std::chrono::seconds(3));
    // Threads that outlived their owner's wait (a connection, an address
    // lookup): joined if they ended meanwhile, the rest left to the process.
    lingering::drain(std::chrono::milliseconds(500));
    pt_log_flow::stop();
    frame_stats_flow::stop();
    app::shutdown();
    http::cleanup();
    aurore::Logger::info("quit: after {} s", session_log::uptime_s());
    session_log::end("clean exit");
}

#ifndef __SWITCH__
FILE* s_stats = nullptr;   // PLAYGUARD_SIM_STATS's file, when asked (main())
aurore::Time s_stats_last = 0;
#endif

void close_stats()
{
#ifndef __SWITCH__
    if (s_stats) std::fclose(s_stats);
    s_stats = nullptr;
#endif
}

// A class name as the code spells it ("GamesActivity"), for the journal.
std::string readable_type(const char* mangled)
{
    int status = 0;
    char* name = abi::__cxa_demangle(mangled, nullptr, nullptr, &status);
    std::string out = status == 0 && name ? name : mangled;
    std::free(name);
    return out;
}

// The console's sleep and PlayGuard's focus. The wall clock jumps ahead of the
// monotonic one while the console sleeps (the process is stopped): a marker line
// ("session": the journal shows it apart). Looked at about twice a second.
void trace_session()
{
    static unsigned frame = 0;
    static auto steady_then = std::chrono::steady_clock::now();
    static auto wall_then = std::chrono::system_clock::now();
    static int focus = -1;
    if (++frame % 30 != 0) return;
    const auto steady = std::chrono::steady_clock::now();
    const auto wall = std::chrono::system_clock::now();
    const long long gap = std::chrono::duration_cast<std::chrono::seconds>((wall - wall_then) - (steady - steady_then)).count();
    if (gap >= 10) aurore::Logger::info("session: the console woke after about {} s of sleep", gap);
    steady_then = steady;
    wall_then = wall;
    const int now_focus = app::in_focus() ? 1 : 0;
    if (now_focus != focus) {
        aurore::Logger::debug("focus: PlayGuard {}", now_focus ? "in front" : "in the background");
        focus = now_focus;
    }
}

// Debug: which screen is on top and which tab is shown, logged when either
// changes (looked at every few frames: a screen that opens and closes in
// between is not seen). Verbose: the whole stack.
void trace_screens()
{
    static unsigned frame = 0;
    static aurore::Activity* last_top = nullptr;
    static size_t last_depth = 0;
    static aurore::View* last_tab = nullptr;
    if (++frame % 6 != 0) return;
    const std::vector<aurore::Activity*> stack = aurore::Application::getActivitiesStack();
    aurore::Activity* top = stack.empty() ? nullptr : stack.back();
    if (top != last_top || stack.size() != last_depth) {
        if (top)
            aurore::Logger::debug("screen: {} {} (depth {})", stack.size() >= last_depth ? "opened" : "back to",
                                  readable_type(typeid(*top).name()), stack.size());
        if (stack.size() > 1) {
            std::string names;
            for (aurore::Activity* a : stack) names += (names.empty() ? "" : " > ") + readable_type(typeid(*a).name());
            aurore::Logger::verbose("screen: stack {}", names);
        }
        last_top = top;
        last_depth = stack.size();
        // Developer › Frame statistics: the screen on top by its name (the main
        // screen goes by its tab).
        if (top) {
            const std::string name = dynamic_cast<MainActivity*>(top)
                                         ? TabBase::shown_screen()
                                         : screen_name_logic::activity_screen(readable_type(typeid(*top).name()));
            if (!name.empty()) frame_stats_flow::set_screen(name);
        }
    }
    for (aurore::Activity* a : stack) {
        auto* main = dynamic_cast<MainActivity*>(a);
        if (!main) continue;
        auto* frame_view = dynamic_cast<aurore::TabFrame*>(main->getView("main_tabs"));
        if (!frame_view || frame_view->getChildren().size() < 2) break;
        aurore::View* tab = frame_view->getChildren().back();
        if (tab != last_tab) {
            aurore::Logger::debug("tab: {} shown", readable_type(typeid(*tab).name()));
            last_tab = tab;
        }
        break;
    }
}

// One frame; false once PlayGuard quits.
bool run_frame()
{
    if (!aurore::Application::mainLoop()) return false;
    trace_screens();
    trace_session();
    // The lines the session file waits for, written off the UI thread
    // once they waited long enough (util/session_log.hpp).
    if (session_log::due()) ui::write_later("session log", []() { session_log::flush(); }, "session_log");
    frame_stats_flow::sample();   // Developer › Frame statistics, when on
    cut_text::sample();           // the desktop's texts cut short (PLAYGUARD_SIM_CUT_TEXT)
#ifndef __SWITCH__
    if (s_stats) {
        int draws = 0, fill = 0, stroke = 0, text = 0;
        nvgDebugGetStats(aurore::Application::getNVGContext(), &draws, &fill, &stroke, &text);
        const aurore::Time now = aurore::getCPUTimeUsec();
        std::fprintf(s_stats, "%lld %lld %d %d %d %d\n", (long long)now, (long long)(now - s_stats_last), draws, fill,
                     stroke, text);
        s_stats_last = now;
    }
#endif
    return true;
}
}   // namespace

int main(int argc, char* argv[])
{
    mark_step(StartupStep_Main, "main");
#ifdef __SWITCH__
    // Started by a forwarder protected with the PIN as its gate (one made
    // before the gate had its own .nro, core/gate_nx.h): the PIN screen and
    // nothing else of PlayGuard, then the homebrew or the HOME menu.
    if (gate_nx_run()) return EXIT_SUCCESS;
#endif
    keep_log_lines();
    core_log_bridge::install();
    std::set_terminate(on_terminate);
    app::set_self_path(argc > 0 ? argv[0] : nullptr);
    app::set_open_route(argc, argv);

    migration_flow::at_start();
    mark_step(StartupStep_Migrations, "migrations");
    start_session();
    mark_step(StartupStep_Session, "session");
    // A way out of main() that skips the end of this function.
    std::atexit([]() { session_log::end("exit"); });
    // Before anything that could crash: the last start of a build just
    // installed never reached its first screen? Then the previous build is
    // offered (action/rollback_flow.hpp).
    rollback_hooks::install();
    if (rollback_flow::at_start()) {
        session_log::end("exit at start-up (the start-up screen of the previous build)");
        return EXIT_SUCCESS;
    }
    mark_step(StartupStep_Rollback, "rollback");
    select_nand_and_log_system();
    mark_step(StartupStep_System, "system");

    // What ui/ and view/ ask of the screens above them, before any opens.
    install_screen_hooks();
    // What PlayGuard adds to the diagnostic report (util/diagnostics.hpp).
    report_sections::install();
    // Under logs/ but not logs: the block reference and its interrupted
    // write (util/pt_block.hpp), which "Delete the log files" leaves.
    data_cleanup::keep_log("play_timer/block.json");
    data_cleanup::keep_log("play_timer/block.json.tmp");

    // Preferences first: their language replaces the console's once Aurore
    // has read it (Aurore's Cadran, in Application::init()).
    config::load();
    mark_step(StartupStep_Preferences, "preferences");
    // Remote link: what the agent sysmodule needs of the settings follows
    // every save (nro_state.txt, only once the link was set up), its files
    // written off the UI thread as the settings are.
    sync_files::set_writer([](const std::string& file, std::function<void()> write) {
        ui::write_later("remote link file", std::move(write), file);
    });
    sync_files::set_on_failure([](const std::string& file, const std::string& why) {
        aurore::Logger::error("remote link: {} not saved: {}", file, why);
        aurore::sync([]() { ui::notify(kit_text::str("toast/save_err"), ui::Toast::Refused); });
    });
    config::set_saved_hook(sync_files::export_nro_state);
    // What the journals record and how their files rotate (Preferences › Logs):
    // the app's and, in agent.conf, the agent's.
    log_prefs_flow::apply();
    s_start_sink.reset();   // the kit's sink (Logger::addSink "journal") takes over
    aurore_hooks_flow::install();
    {
        const config::Loaded how = config::loaded();
        const char* what = how == config::Loaded::Read ? "read" : how == config::Loaded::Missing ? "missing (first run)"
                           : how == config::Loaded::PutAside ? "unreadable, put aside, defaults used"
                                                             : "unreadable and could not be put aside, never written";
        if (how == config::Loaded::Read || how == config::Loaded::Missing) aurore::Logger::info("config: {}", what);
        else aurore::Logger::error("config: {}", what);
        if (config::shared_newer() || config::state_newer())
            aurore::Logger::warning("config: written by a newer version ({}{}), read as missing and never written over",
                                    config::shared_newer() ? "config.json" : "", config::state_newer() ? " state.json" : "");
    }

    if (!aurore::Application::init()) {
        aurore::Logger::error("Unable to init Aurore Application");
        session_log::end("exit: Aurore could not start");
        return EXIT_FAILURE;
    }
    mark_step(StartupStep_Borealis, "borealis");
    // In the Boréale homebrews' registry, for the others to know it is there
    // (written only when its version or place changed).
    ui::write_later("Boréale registry", []() {
        std::string why;
        if (!sync_files::register_app(app::build(BL_APP_VERSION_MAX), app::self_path(), &why))
            aurore::Logger::error("Boréale registry: {} not saved: {}", sync_files::app_file(), why);
    }, sync_files::app_file());

    // PlayGuard's own colours, before the window reads the theme file that
    // may change them.
    ui::install_palette();
    // From 1 to 28 December: the garland and the firs over the screens, and
    // a greeting on the 24th to 26th (boreale-kit).
    // (not for the simulator's comparing screenshots, which must not change with the date)
    if (!sim_env_flag("PLAYGUARD_SIM_NO_FESTIVE")) ui::festive_install();

    // Aurore starts Cadran itself: the preferences' language (in init()), then
    // their font and theme, the palettes after the design boards, the text
    // size, the footer's hints, the header's version badge and settings, and
    // every screen's look (in createWindow()).
    aurore::Application::createWindow("playguard/title"_i18n);
    mark_step(StartupStep_Window, "window");

    // No cross-fade when a screen opens or closes: on the console's LCD the
    // two screens blended for 200 ms read as ghosting. 2 ms, not 0: Aurore
    // still runs (and ends) its animations, in whole milliseconds, and a
    // picker's takes half of it.
    aurore::getStyle().addMetric("aurore/animations/show", 2.0f);

    // We own the quit path (B on the sidebar / error screen).
    aurore::Application::setGlobalQuit(false);

    register_views();

    // The loading screen first, with nothing slow before it, and drawn at once
    // (no fade: a frame at alpha 0 is a black one). The rest of the start-up
    // runs from the end of that first frame.
    auto* loading = new LoadingActivity();
    perf::set_loading(true);   // ends in show_first
    aurore::Application::pushActivity(loading, aurore::TransitionAnimation::NONE);
    aurore::sync([loading]() { start(loading); });

    // Game icons kept between runs, shared with the other Boréale homebrews.
    playstats_set_cache_root(paths::sd_root().c_str());
    // Aurore joins its task thread before mainLoop() returns: a play-data
    // or icon read running there stops now, not after every game is read.
    aurore::Application::getExitEvent()->subscribe([]() { playstats_cancel(); });

#ifndef __SWITCH__
    // Desktop measurement (PLAYGUARD_SIM_STATS=<file>, tools/perf_frames.sh):
    // one line per frame, "<time us> <frame us> <draw calls> <fill tris>
    // <stroke tris> <text tris>", the counters nanovg's own
    // (nvgDebugGetStats). The FPS limiter is turned off so the frame time is
    // the work alone.
    if (const char* path = sim_env("PLAYGUARD_SIM_STATS")) {
        // Created with an explicit mode (CodeQL: fopen's depends on the umask).
        const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (fd >= 0) {
            s_stats = fdopen(fd, "w");
            if (!s_stats) close(fd);
        }
        aurore::Application::setLimitedFPS(0);
    }
    s_stats_last = aurore::getCPUTimeUsec();
#endif
#ifdef __EMSCRIPTEN__
    // In a browser a frame must hand the thread back to the page (web/README.md):
    // the browser calls one per display refresh, and main() returns at once.
    emscripten_set_main_loop([]() {
        if (run_frame()) return;
        emscripten_cancel_main_loop();
        close_stats();
        shut_down();
    }, 0, false);
    return EXIT_SUCCESS;
#else
    while (run_frame()) {}
    close_stats();

    shut_down();
    return EXIT_SUCCESS;
#endif
}
