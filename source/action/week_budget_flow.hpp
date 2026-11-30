// week_budget_flow — the weekly play budget as the screens use it: what
// rules.json and the console hold (the week the parent set, the week the
// budget holds), what was played this week, and the writes that follow a
// change of budget or of the week. The rule itself is
// action/week_budget_logic; the agent applies it every minute (boreale-link,
// sync_week), this only writes what cannot wait for it: the limits when the
// parent changes the budget or the week, so that a ceiling is never missing
// for a minute.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>

#include "action/week_budget_logic.hpp"
#include "sync/sync_apply.h"
#include "sync/sync_exec.h"
#include "util/pctl_ops_c.hpp"

namespace week_budget_flow
{

struct Status
{
    uint16_t budget_min = 0;            // 0: no budget (or rules.json is off)
    bool rules_on = false;              // rules.json holds an active week the parent set
    uint16_t nominal[7] = {};           // the week the parent set, Sunday first, 1440 = none
    bool played_ok = false;             // the week's play was read
    week_budget_logic::Plan plan;       // what the budget holds now (plan.active false without a budget)
};

// The state for the console's `pt` and the play data last read. The nominal
// week is rules.json's while it is on, else the console's.
Status status(const PtState& pt);

// True while a budget applies: the week editor then shows and saves the
// nominal week, not the one the budget lowered.
bool active();

// Sets the budget (0 switches it off): rules.json first, then the limits the
// rule asks for now (the nominal week back when it is off), through the
// write gate (PIN and unlock as any limit change). `done` runs after.
void set_budget(const PtState& pt, uint16_t minutes, std::function<void()> done);

// The week editor saved `nominal` (Sunday first, minutes, PT_DAY_NOLIMIT for
// none) while a budget applies: rules.json takes it as the nominal week and
// the console the limits the budget holds for it.
void save_week(const PtState& pt, const uint16_t nominal[7], std::function<void()> done);

// An order from Home Assistant (`week_budget`) taken while PlayGuard is open,
// as the agent takes it when it is not (boreale-link, exec_week_budget):
// rules.json's `week_budget_min` and nothing else. No console write here: the
// agent lowers the limits at its next reading (every minute), as it does for
// the pauses, so no unlock and no history. The answer is the order's outcome.
SyncOutcome take_order(const SyncIntent& in, bool remote_timer_writes);

}   // namespace week_budget_flow
