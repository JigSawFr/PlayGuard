// rules_file — nand/<system>/rules.json: the play timer's local rules and the
// week the parent set (the nominal one), which the agent reads to keep the
// console's limits at or below it. PlayGuard writes it, the agent
// (library/boreale-link, sync_rules) reads it. Plain C++ over a string, so a
// host suite runs it (tests/rules_file); the caller reads and writes the file.
//
//   {"schema":1,"active":true,"nominal":[60,60,60,60,60,60,1440],"week_budget_min":300}
//
//   nominal:         seven limits, Sunday first, minutes 0..1440, 1440 = none;
//   active:          false puts the nominal week back (the rules are off);
//   week_budget_min: the weekly budget in minutes, 0 or absent = none.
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

struct Rules
{
    bool valid = false;            // a readable schema-1 file with its seven limits
    bool newer = false;            // a later schema wrote it: no rules, left as it is
    bool active = true;
    uint16_t nominal[7] = {};
    uint16_t week_budget_min = 0;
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
