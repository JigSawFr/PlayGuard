// breaks_flow — the eye-care pauses' setting, kept in `nand/<system>/rules.json`
// (`breaks`, util/rules_file.hpp) where the agent reads it; this side reads the
// file every time it needs it, never keeps a copy (the agent rewrites the key
// on an order from Home Assistant). The rule itself is action/break_logic. No
// console write: the file is the whole change, so no unlock and no history.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

#include "action/break_logic.hpp"
#include "sync/sync_apply.h"
#include "sync/sync_exec.h"
#include "util/pctl_ops_c.hpp"

namespace breaks_flow
{

// nand/<system>/rules.json.
std::string rules_path();

// The pauses as the file says them now; off when there is none (or it is
// unusable, or a later schema's). `file_ok`: a usable rules.json was read (the
// state tells Home Assistant "not known" otherwise).
break_logic::Settings load(bool* file_ok = nullptr);

// Whether the settings are written: why not, when not.
enum class Result
{
    Written,    // or already as asked
    NoWeek,     // no rules.json yet, and the console's week could not be read
    Newer,      // rules.json is a later version's: left as it is
    NotWritten, // the SD card refused
};

// Writes `s` (turning the pauses on starts rules.json from the console's
// week when there is none). `pt`: the console's play timer, as read.
Result set(const break_logic::Settings& s, const PtState& pt);

// What `pt` and the console's alarm say about the pauses working now.
break_logic::Block blocked_now(const PtState& pt);

// An order from Home Assistant (`break_interval`, `break_pause`) taken while
// PlayGuard is open, as the agent takes it when it is not
// (boreale-link, exec_breaks); the answer is the order's outcome.
SyncOutcome take_order(const SyncIntent& in, bool remote_timer_writes);

}   // namespace breaks_flow
