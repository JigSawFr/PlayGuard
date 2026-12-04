// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "activity/main_activity.hpp"

#include <chrono>
#include <cstdlib>
#include <functional>
#include <memory>
#include <vector>

#include <aurore/cadran/ui/cadran_frame.hpp>
#include <aurore/cadran/ui/cadran_modal.hpp>
#include <aurore/cadran/ui/text_size.hpp>
#include <aurore/cadran/view/tab_badge.hpp>

#include "action/agent_update.hpp"
#include "action/bundled_modules.hpp"
#include "action/clock_check.hpp"
#include "action/data_notice.hpp"
#include "action/forwarder_flow.hpp"
#include "action/fw_gate.hpp"
#include "action/game_notice.hpp"
#include "action/hbmenu_lock.hpp"
#include "action/nintendo_dns.hpp"
#include "action/notices.hpp"
#include "action/pt_flow.hpp"
#include "action/rescue.hpp"
#include "action/rollback_flow.hpp"
#include "action/schedule_flow.hpp"
#include "action/session_pause.hpp"
#include "action/support_flow.hpp"
#include "action/update_flow.hpp"
#include "activity/forwarders_activity.hpp"
#include "activity/cadran_child_activity.hpp"
#include "activity/loading_activity.hpp"
#include "activity/modules_activity.hpp"
#include "activity/notices_activity.hpp"
#include "activity/onboarding_activity.hpp"
#include "app.hpp"
#include "tab/boreale_hub_tab.hpp"
#include "tab/tab_base.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/perf.hpp"
#include "util/pctl_ops_c.hpp"
#include "view/title_state.hpp"

using namespace aurore::literals;

// Ten tabs and three separators do not fit the 720p sidebar at Aurore's
// sizes (70 px items, 30 px separators): the last tabs fell below the edge.
// Tighter items there only; detail cells keep the shared 70 px.
static void compact_sidebar(aurore::View* tab_frame)
{
    auto* sidebar = tab_frame ? dynamic_cast<aurore::Sidebar*>(tab_frame->getView("aurore/tab_frame/sidebar")) : nullptr;
    aurore::SidebarItem* first = sidebar ? sidebar->getItem(0) : nullptr;
    aurore::Box* list = first ? first->getParent() : nullptr;
    if (!list) return;
    list->setPaddingTop(10);
    list->setPaddingBottom(10);
    for (aurore::View* v : list->getChildren()) {
        if (dynamic_cast<aurore::SidebarItem*>(v)) v->setHeight(46);
        else v->setHeight(16);   // a separator: its line is drawn at mid-height
    }
}

// The tabs by their place in the rail (ui::tab) and their name in the
// catalogues (playguard/tabs/…): the header's title says which is open, as the
// rail may be on its icons alone, some of which look alike.
static const std::pair<int, const char*> TAB_NAMES[] = {
    { ui::tab::dashboard, "dashboard" },     { ui::tab::play_timer, "play_timer" }, { ui::tab::activity, "activity" },
    { ui::tab::restrictions, "restrictions" }, { ui::tab::security, "security" },   { ui::tab::history, "history" },
    { ui::tab::console, "console" },         { ui::tab::preferences, "preferences" }, { ui::tab::about, "about" },
};

// The open tab's name ("" before the rail has one active). `just_opened` is the
// item whose event is firing: the one left is not made inactive yet then.
static std::string open_tab_name(aurore::View* tab_frame, const aurore::View* just_opened)
{
    auto* sidebar = tab_frame ? dynamic_cast<aurore::Sidebar*>(tab_frame->getView("aurore/tab_frame/sidebar")) : nullptr;
    if (!sidebar) return "";
    for (const auto& t : TAB_NAMES) {
        aurore::SidebarItem* item = sidebar->getItem(t.first);
        if (item && (just_opened ? item == just_opened : item->isActive())) return aurore::getStr(std::string("playguard/tabs/") + t.second);
    }
    return "";
}

// Quits, but first asks to lock again when parental controls are still
// temporarily unlocked (PIN › Unlock temporarily): leaving them so means
// no limit at all until a restart, which is easy to forget on the way out.
// Locking again waits for the screen to be gone, and closes the game PlayGuard
// runs over too (pt_flow::lock_at_exit): back to the HOME menu, locked. Until
// then, the closing screen.
void MainActivity::quit()
{
    if (!pt_flow::lock_at_exit_asked()) {
        aurore::Application::quit();
        return;
    }
    // Drawn before quitting: the last frame, the one the console keeps
    // behind its own screens, is this one rather than PlayGuard's.
    aurore::Application::pushActivity(new LoadingActivity(LoadingActivity::Mode::Closing),
                                    aurore::TransitionAnimation::NONE);
    aurore::sync([]() { aurore::sync([]() { aurore::sync([]() { aurore::Application::quit(); }); }); });
}

// The child screen is shown (the parent hands the console over, or PlayGuard
// starts there) while parental controls are still unlocked temporarily: the
// moment to turn them back on, not the one of quitting. The lock itself waits
// for the end, as at quitting (pt_flow::lock_at_exit).
void MainActivity::offer_relock()
{
    bool unlocked = false;
    if (app::read_only() || session_pause::active() || pt_flow::lock_at_exit_asked() ||
        R_FAILED(pctl_lock_state(nullptr, &unlocked)) || !unlocked)
        return;
    aurore::Logger::info("child screen while unlocked: asking to lock again");
    auto* dialog = ui::dialog("playguard/hints/child_unlocked"_i18n);
    dialog->addButton("playguard/hints/child_lock"_i18n, []() { pt_flow::lock_at_exit(); });
    dialog->addButton("playguard/hints/child_keep"_i18n, []() { pt_flow::keep_unlocked(); });
    cadran::style_dialog(dialog, cadran::Emphasis::DANGER);
    dialog->open();
}

void MainActivity::quit_or_relock()
{
    bool unlocked = false;
    // PlayGuard's own pause locks again by itself as it closes (session_pause::end).
    if (app::read_only() || session_pause::active() || R_FAILED(pctl_lock_state(nullptr, &unlocked)) || !unlocked) {
        aurore::Application::quit();
        return;
    }
    aurore::Logger::info("quitting while unlocked: asking to lock again");
    // Turning them back on first: Aurore focuses a dialog's first button, so
    // a quick A on the way out never leaves the console unlocked.
    auto* dialog = ui::dialog("playguard/hints/exit_unlocked"_i18n);
    dialog->addButton("playguard/hints/exit_lock"_i18n, []() {
        pt_flow::lock_at_exit();
        quit();
    });
    dialog->addButton("playguard/hints/exit_leave"_i18n, []() {
        pt_flow::keep_unlocked();   // chosen: the next start does not lock again
        aurore::Application::quit();
    });
    // The risky choice in coral, as ui::confirm_danger draws it.
    cadran::style_dialog(dialog, cadran::Emphasis::DANGER);
    dialog->open();
}

aurore::View* MainActivity::createContentView()
{
    return aurore::View::createFromXMLResource("activity/main.xml");
}

namespace
{
bool s_child_start = false;   // Preferences › Start on the child screen, for this start
}

void MainActivity::start_on_child()
{
    s_child_start = true;
}

void MainActivity::open_child_if_asked()
{
    if (!s_child_start) return;
    s_child_start = false;
    aurore::Application::pushActivity(new CadranChildActivity(), aurore::TransitionAnimation::NONE);
}

void MainActivity::onContentAvailable()
{
    // For the desktop smoke test: the start screens (lock, rescue) lead here.
    aurore::Logger::info("main screen opened");
    this->update_title();
    compact_sidebar(this->getView("main_tabs"));
    // The header names the tab each time another one opens.
    if (auto* frame = this->getView("main_tabs"))
        if (auto* sidebar = dynamic_cast<aurore::Sidebar*>(frame->getView("aurore/tab_frame/sidebar")))
            for (const auto& t : TAB_NAMES)
                if (aurore::SidebarItem* item = sidebar->getItem(t.first))
                    item->getActiveEvent()->subscribe([this](aurore::View* opened) { this->update_title(opened); });
    // The frame after the design boards.
    cadran::style_frame(dynamic_cast<aurore::AppletFrame*>(this->getContentView()), this->getView("main_tabs"));

    // B on the sidebar quits (the tabs themselves send B back to the sidebar),
    // but only when pressed twice within 2 s: one stray B never closes the app.
    this->getContentView()->registerAction("hints/exit"_i18n, aurore::BUTTON_B, [](aurore::View*) {
        static aurore::Time last_press = 0;
        const aurore::Time now = aurore::getCPUTimeUsec();
        if (last_press && now - last_press < 2000000) {
            last_press = 0;
            quit_or_relock();
            return true;
        }
        last_press = now;
        ui::notify("playguard/hints/exit_again"_i18n);
        return true;
    });

    // Y: the notification bell's list, from any tab, its count in the footer.
    // A tab with its own Ⓨ shows that one instead (the focused view's wins).
    // With − below, the footer's optional keys: left out of it, − first, when
    // a screen's own keys need their room (Aurore, patch 0020).
    aurore::setHintsOptionalOwner(this->getContentView());
    this->getContentView()->registerAction("playguard/notices/hint"_i18n, aurore::BUTTON_Y, [](aurore::View*) {
        NoticesActivity::open();
        return true;
    });
#if !defined(__SWITCH__) && !defined(__EMSCRIPTEN__)
    // The desktop build: the keyboard has no Ⓨ, so the Y key (smoke test). Not in
    // a browser, where the page presses Ⓨ itself for the Y key (web/README.md).
    this->getContentView()->registerAction(aurore::AuroreKeyCombination(aurore::AURORE_KBD_KEY_Y), [](aurore::View*) {
        NoticesActivity::open();
        return true;
    });
#endif
    // −: the language and the theme, in the footer (also a tap on them in
    // the header, which shows them).
    this->getContentView()->registerAction("playguard/quick/hint"_i18n, aurore::BUTTON_BACK, [](aurore::View*) {
        ui::quick_settings(TabBase::refresh_shown);
        return true;
    });
#if !defined(__SWITCH__) && !defined(__EMSCRIPTEN__)
    this->getContentView()->registerAction(aurore::AuroreKeyCombination(aurore::AURORE_KBD_KEY_MINUS), [](aurore::View*) {
        ui::quick_settings(TabBase::refresh_shown);
        return true;
    });
#endif
    this->notice_listener = notices::listen([this]() { this->update_notice_hint(); });
    this->update_notice_hint();

    // Preferences › Start on: that tab rather than Today (first, so the
    // questions below keep the focus they take); the one another Boréale
    // homebrew's bell opened PlayGuard at, if any.
    const std::string start_tab = app::open_route().empty() ? config::get().start_tab : app::open_route();
    int start = 0;
    for (const char* t : config::START_TABS) {
        if (start_tab == t) break;
        start++;
    }
    if (start > 0 && start < (int)(sizeof(config::START_TABS) / sizeof(config::START_TABS[0]))) {   // ui::tab::of knows them all
        aurore::sync([this, start]() {
            auto* frame = dynamic_cast<aurore::TabFrame*>(this->getView("main_tabs"));
            if (frame && ui::on_top(this)) frame->focusTab(ui::tab::of(start));
        });
    }

    // Stopped in the middle of a change last time: lock again first. Then, for
    // a limit changed for an earlier day, put the usual one back (extra time:
    // by itself; no more play today: asked, or as the preference says).
    aurore::sync([]() {
        pt_flow::relock_if_interrupted();
        pt_flow::offer_extra_time_restore();
        schedule_flow::check(true);   // a profile scheduled for a period: its start or its end
    });
    // Background checks and what the bell shows, after the first frame: the
    // screen is drawn first, then one step per frame, in this order (the
    // firmware screen, the first steps, "What's new" and the reminders each
    // claim the one start screen in turn: ui::claim_start_screen). Several
    // read the SD card or the HOME menu (a second or more on a console), which
    // the PIN's start waited for before the screen showed.
    if (s_child_start) this->steps_waiting = true;
    else this->start_steps();

    this->notice_timer.setPeriod(60000);
    this->notice_timer.setCallback([this]() {
        if (!app::in_focus() || !ui::on_top(this)) return;
        notices::sweep_if_stale();
    });
    this->notice_timer.start();

    this->day = ui::today_date();
    this->day_timer.setPeriod(30000);
    this->day_timer.setCallback([this]() {
        // Only on the main screen, not behind a dialog: the date is compared
        // again at the next tick otherwise.
        if (!app::in_focus() || !ui::on_top(this)) return;
        const std::string today = ui::today_date();
        schedule_flow::check(false);   // asked once a day, when nothing else was in front
        if (today == this->day) {
            pt_flow::retry_extra_time_restore();   // only after a state that could not be read
            return;
        }
        this->day = today;
        pt_flow::offer_extra_time_restore();
    });
    this->day_timer.start();
}

// The steps run one frame after the other, the first two frames after the
// screen is built: drawn first. A step is timed for the diagnostic report.
void MainActivity::start_steps()
{
    struct Step
    {
        const char* name;
        std::function<void()> run;
        // A step that waits for a task of its own: runs, then calls `finish`
        // on the main thread (run is empty then).
        std::function<void(std::function<void()>)> run_async = nullptr;
    };
    auto steps = std::make_shared<std::vector<Step>>();
    steps->push_back({ "Start-up: checks", [this]() {
        // A newer version (daily when opted in, and while one is known and not
        // installed: its screen), a network clock off (opt-in), the installed
        // games (off the main thread: the bell says which cannot start).
        update_flow::at_start(this);
        clock_check::at_start();
        game_notice::at_start();
    } });
    steps->push_back({ "Start-up: first screens", []() {
        // Firmware newer than the verified one: the firmware screen (or the
        // remembered choice). Nothing set up yet (no PIN): the first steps,
        // once per start, unless the firmware screen opens (one screen per
        // start).
        fw_gate::on_main_screen();
        if (OnboardingActivity::wanted_at_start() && ui::claim_start_screen("first steps"))
            aurore::sync([]() { aurore::Application::pushActivity(new OnboardingActivity()); });
    } });
    // Settings, history or a recovery report found damaged, a build gone back
    // from, a crash since the last start, the recovery module's version, what
    // the other homebrews have to do: in the notification bell. The files are
    // read on a task of their own (a tenth of a second or more on a cold SD
    // card), the notices set after, on the main thread.
    steps->push_back({ "Start-up: data notices", nullptr, [](std::function<void()> finish) {
        const bool others_enabled = config::get().notices_others;
        const std::string crash_seen = config::get().crash_seen;
        ui::in_background("data notices", [finish, others_enabled, crash_seen]() {
            const auto start = std::chrono::steady_clock::now();
            struct Read
            {
                data_notice::Scan data;
                notices::StartScan bell;
                rescue::VersionScan rescue;
            };
            auto read = std::make_shared<Read>();
            read->data   = data_notice::scan();
            read->bell   = notices::scan_start(others_enabled, crash_seen);
            read->rescue = rescue::scan_version();
            aurore::Logger::debug("start-up: data notices read in {:.1f} ms",
                                  std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
            if (ui::quitting()) return;
            aurore::sync([finish, read]() {
                {
                    perf::Timed timed("Start-up: data notices shown");
                    data_notice::at_start(read->data);
                    rollback_flow::note_went_back();
                    notices::note_crash(read->bell);
                    notices::publish(read->bell);
                    rescue::note_version(read->rescue);
                }
                finish();
            });
        });
    } });
    // The HOME menu is read on a task of its own (a second or more with many
    // games), then the homebrew menu's lock and the forwarders made here (the
    // bell) are worked out on the main thread from that reading.
    steps->push_back({ "Start-up: HOME menu read", nullptr, [](std::function<void()> finish) {
        forwarder_flow::prefetch_home_menu(std::move(finish));
    } });
    steps->push_back({ "Start-up: homebrew menu", []() {
        hbmenu_lock::at_start([]() { aurore::Application::pushActivity(new ForwardersActivity()); });
        forwarder_flow::release_home_menu();
    } });
    // The Boréale tab's list of homebrews, read now on a task of its own: its
    // first refresh only copies it.
    steps->push_back({ "Start-up: homebrews list", nullptr, [](std::function<void()> finish) {
        BorealeHubTab::prefetch_apps(std::move(finish));
    } });
    steps->push_back({ "Start-up: DNS.mitm", []() { nintendo_dns::at_start(); } });
    steps->push_back({ "Start-up: reminders", [this]() {
        // Then, with nothing else in front: "What's new" after an update, else
        // the monthly "Support PlayGuard" reminder. The agent sysmodule on the
        // SD card is not the one this PlayGuard carries: the offer to update it.
        support_flow::at_start(this);
        agent_update::at_start(this, bundled_modules::dir());
    } });
    // What the bell shows, read now and every minute after that: Today reads
    // the same every 5 s while it is shown.
    steps->push_back({ "Start-up: bell", []() { notices::sweep(); } });

    auto next = std::make_shared<std::function<void(size_t)>>();
    *next = [this, steps, next, alive = std::weak_ptr<bool>(this->alive)](size_t i) {
        if (alive.expired() || i >= steps->size()) return;
        const Step& step = (*steps)[i];
        if (step.run_async) {
            // Timed from here to the end of the task, on the main thread.
            const auto start = std::chrono::steady_clock::now();
            const char* name = step.name;
            step.run_async([next, i, start, name]() {
                perf::record(name, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
                aurore::sync([next, i]() { (*next)(i + 1); });
            });
            return;
        }
        {
            perf::Timed timed(step.name);
            step.run();
        }
        aurore::sync([next, i]() { (*next)(i + 1); });
    };
    // Two frames first: the first one draws the screen.
    aurore::sync([next]() { aurore::sync([next]() { (*next)(0); }); });
}

MainActivity::~MainActivity()
{
    notices::unlisten(this->notice_listener);
    if (aurore::getHintsOptionalOwner() == this->getContentView()) aurore::setHintsOptionalOwner(nullptr);
}

void MainActivity::update_notice_hint()
{
    const int n = notices::bell_count();
    this->getContentView()->updateActionHint(aurore::BUTTON_Y, n > 0 ? aurore::getStr("playguard/notices/hint_count", n)
                                                                    : "playguard/notices/hint"_i18n);
    aurore::Application::getGlobalHintsUpdateEvent()->fire();
    // Each tab counts its own entries to do (notice_logic::tab_of), on a
    // badge by its name: where to look, without opening the list.
    auto* frame   = this->getView("main_tabs");
    auto* sidebar = frame ? dynamic_cast<aurore::Sidebar*>(frame->getView("aurore/tab_frame/sidebar")) : nullptr;
    if (!sidebar) return;
    static const std::pair<int, const char*> TABS[] = {
        { ui::tab::dashboard, "dashboard" }, { ui::tab::play_timer, "play_timer" }, { ui::tab::activity, "activity" },
        { ui::tab::security, "security" },   { ui::tab::history, "history" },       { ui::tab::console, "console" },
        { ui::tab::boreale, "boreale" }, { ui::tab::preferences, "preferences" }, { ui::tab::about, "about" },
    };
    for (const auto& t : TABS)
        if (TabBadge* badge = TabBadge::of(sidebar->getItem(t.first))) badge->set_count(notices::tab_count(t.second));
}

void MainActivity::open_tab(int position, const std::string& row)
{
    auto* frame = dynamic_cast<aurore::TabFrame*>(this->getView("main_tabs"));
    if (!frame) return;
    aurore::sync([frame, position, row]() {
        frame->focusTab(position);   // replaces the tab content
        const auto& children = frame->getChildren();
        if (children.size() < 2) return;
        aurore::View* focus = children.back();
        if (aurore::View* cell = row.empty() ? nullptr : focus->getView(row))
            if (cell->getVisibility() == aurore::Visibility::VISIBLE) focus = cell;
        aurore::Application::giveFocus(focus);
    });
}

void MainActivity::update_title(const aurore::View* just_opened)
{
    // "PlayGuard · Security": the app and the open tab, which the rail on its
    // icons alone does not name; what the user must know whatever the tab (temporarily
    // unlocked: the play timer is not counting; read-only) is the header's
    // pill, which a tap undoes (view/title_state).
    auto* frame = dynamic_cast<aurore::AppletFrame*>(this->getContentView());
    if (!frame) return;
    const std::string tab = open_tab_name(this->getView("main_tabs"), just_opened);
    // With the larger text, the tab's name alone: the app's name before it
    // pushes the version out of the header in some languages (cut-text check).
    frame->setTitle(tab.empty() ? "playguard/title"_i18n : text_size::larger() ? tab : "playguard/title"_i18n + "  ·  " + tab);
    // The header's pill says when parental controls are unlocked or the app
    // read-only, on every screen.
    cadran::refresh_pill();
}

// Back from a dialog or a screen: a tab may have hidden the view that opened
// it meanwhile (Today's refresh, every 5 s and on new play data).
void MainActivity::onResume()
{
    ui::keep_focus(this);
    // The parent came in from the child screen: the start-up checks, now.
    if (this->steps_waiting && ui::on_top(this)) {
        this->steps_waiting = false;
        this->start_steps();
    }
}
