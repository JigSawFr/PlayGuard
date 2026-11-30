// rules_file — nand/<system>/rules.json: the play timer's local rules and the
// week the parent set (the nominal one), which the agent reads to keep the
// console's limits at or below it. PlayGuard writes it, the agent
// (library/boreale-link, sync_rules) reads it. Plain C++ over a string, so a
// host suite runs it (tests/rules_file); the caller reads and writes the file.
//
//   {"schema":1,"active":true,"nominal":[60,60,60,60,60,60,1440],"week_budget_min":300,"week_first_day":1}
//
//   nominal:         seven limits, Sunday first, minutes 0..1440, 1440 = none;
//   active:          false puts the nominal week back (the rules are off);
//   week_budget_min: the weekly budget in minutes, 0 or absent = none;
//   week_first_day: the day the budget's week begins on, 0 Sunday to 6
//                   Saturday (PlayGuard's "The week begins on", the language's
//                   day until chosen); absent = Monday, as the agent reads it.
//   breaks:          {"interval":30,"pause":5}, the eye-care pauses (minutes
//                    both); absent or unusable = off. The agent rewrites this
//                    key on an order from Home Assistant (boreale-link,
//                    sync_rules_set_breaks): read the file again before every
//                    write, never write from a copy kept since the screen opened.
//
// Keys this version does not know stay as the file had them on a rewrite; a
// newer schema reads as absent and is never written over
// (docs/contributing/formats.md).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>

namespace rules_file
{

constexpr int SCHEMA = 1;
constexpr int BREAKS_MIN_INTERVAL = 5, BREAKS_MAX_INTERVAL = 240;
constexpr int BREAKS_MIN_PAUSE = 1, BREAKS_MAX_PAUSE = 60;

struct Rules
{
    bool valid = false;            // a readable schema-1 file with its seven limits
    bool newer = false;            // a later schema wrote it: no rules, left as it is
    bool active = true;
    uint16_t nominal[7] = {};
    uint16_t week_budget_min = 0;
    int week_first_day = -1;       // 0..6, -1 absent (the agent takes Monday)
    // The eye-care pauses: minutes of play in a row and of rest; both 0 = off.
    // The bounds are break_logic's (kept here because util sits below action/).
    uint16_t breaks_interval_min = 0;
    uint16_t breaks_pause_min = 0;
    std::string raw;               // the document as read, to keep what is not known
};

// The file's text. Anything unusable (not JSON, no `nominal` of seven limits
// in 0..1440, a `schema` below 1) leaves `valid` false; a newer schema sets
// `newer` as well.
Rules parse(const std::string& text);

// The text to write: `r`'s known keys over `r.raw`'s others. "" when `r.newer`
// (never written over).
std::string format(const Rules& r);

}   // namespace rules_file
