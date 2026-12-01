// MainActivity — root screen: a TabFrame (sidebar of tabs) described in
// resources/xml/activity/main.xml. The tabs live in source/tab/.
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>

#include <aurore/cadran/ui/guarded.hpp>

class MainActivity : public aurore::Activity
{
  public:
    // activity/main.xml.
    aurore::View* createContentView() override;

    void onContentAvailable() override;
    void onResume() override;

    ~MainActivity() override;

    // "PlayGuard", and the header's pill again (temporarily unlocked and
    // read-only say so on every tab: view/title_state).
    void update_title(const aurore::View* just_opened = nullptr);

    // Shows tab `position` (ui::tab) and focuses its content: the view
    // with id `row` when given and shown, else its first one.
    void open_tab(int position, const std::string& row = "");

    // Preferences › Start on the child screen: the first screen is this one
    // with the child screen over it (the parent comes in with the PIN, Ⓐ
    // there). Called before the screen is pushed; `open_child_if_asked` after.
    static void start_on_child();
    static void open_child_if_asked();

    // Quits (the closing screen first when a lock at exit was asked for:
    // the last frame the console keeps is that one, not PlayGuard's) and, on
    // the child screen, offers to turn parental controls back on, if they are
    // still temporarily unlocked, as the child screen is shown.
    static void quit();
    static void offer_relock();

    // Quits, but first asks to lock again when parental controls are still
    // temporarily unlocked (B twice on the sidebar, the child screen's B).
    static void quit_or_relock();

  private:
    // Midnight while the app is open: what start-up does for a new day
    // (extra time from the day before) is done then too.
    aurore::RepeatingTimer day_timer;
    std::string day;

    // The notification bell: Y opens its list, the footer says how many
    // entries are to do; the state behind it read again every minute.
    aurore::RepeatingTimer notice_timer;
    int notice_listener = 0;
    void update_notice_hint();

    // The checks of start-up, one per frame once the screen is drawn.
    void start_steps();
    // Start-up on the child screen: the steps wait for the parent (their
    // screens are not for the child), and run when this one is back on top.
    bool steps_waiting = false;
    ui::Alive alive = ui::make_alive();
};
