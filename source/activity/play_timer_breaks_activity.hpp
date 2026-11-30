// PlayTimerBreaksActivity — Play timer › Pauses: after how much play in a row
// the console asks for a break, and how long a break lasts to count. The two
// settings are kept in rules.json (action/breaks_flow), read again each time
// the screen is shown or changed: the agent applies them, and Home Assistant
// can change them too. Says what keeps them from working (the timer
// suspending play, the end-of-time alarm off, no agent on the card).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>

#include "action/break_logic.hpp"
#include "util/pctl_ops_c.hpp"

class PlayTimerBreaksActivity : public aurore::Activity
{
  public:
    CONTENT_FROM_XML_RES("activity/play_timer_breaks.xml");

    void onContentAvailable() override;

  private:
    PtState pt = {};

    void refresh();
    void apply(break_logic::OrderResult (*change)(break_logic::Settings&, int), int minutes);
    void pick_interval();
    void pick_pause();

    AURORE_BIND(aurore::Label,      note,     "pb_note");
    AURORE_BIND(aurore::DetailCell, interval, "pb_interval");
    AURORE_BIND(aurore::DetailCell, pause,    "pb_pause");
    AURORE_BIND(aurore::Label,      state,    "pb_state");
};
