// WeekBudgetActivity — Play timer › Weekly limit: the budget of play time
// for the whole week, on top of the limits of each day (3 h, 5 h … or any
// duration), what was played this week against it, and the days it lowers.
// The agent keeps the console's limits at or below it (rules.json, the
// weekly budget in docs/features.md).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>

#include "util/pctl_ops_c.hpp"

class WeekBudgetActivity : public aurore::Activity
{
  public:
    CONTENT_FROM_XML_RES("activity/week_budget.xml");

    void onContentAvailable() override;
    ~WeekBudgetActivity() override;

  private:
    PtState pt = {};
    int play_listener = -1;

    void refresh();
    void pick_budget();

    AURORE_BIND(aurore::Label,      intro,  "wb_intro");
    AURORE_BIND(aurore::DetailCell, budget, "wb_budget");
    AURORE_BIND(aurore::Label,      status, "wb_status");
    AURORE_BIND(aurore::Label,      lowered, "wb_lowered");
    AURORE_BIND(aurore::Label,      note,   "wb_note");
};
