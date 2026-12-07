// week_budget_logic — the weekly play budget, without any UI or console: from
// the budget, the week the parent set (the nominal one), what was played this
// week and today, it says which limit each day of the week should hold. The
// console only keeps one limit per weekday, so the budget acts by writing
// that limit (the agent does it every minute, PlayGuard shows it). Plain C++
// over strings and integers, so a host suite runs it (tests/week_budget_logic).
//
// The rule, for a budget B and a nominal limit N[d] (minutes, 1440 = none),
// with W the time played this week up to this morning (today left out):
//   - today:           E = min(N[today], max(0, B - W)). The console counts
//                      today's time against E itself, so one write at the first
//                      reading of the day holds both ceilings;
//   - days to come:    min(N[d], max(0, B - W - played today)), written ahead
//                      so that midnight is covered before the agent has run;
//   - days gone by:    their nominal limit (they only come back next week);
//   - a week begins:   min(N[d], B).
// Every figure rounds down: the budget is never exceeded by a rounding.
//
// docs/contributing/formats.md lists the files this reads (rules.json, the
// day ledger); plans/playguard/demandes-externes/limite-hebdomadaire.md has
// the whole design.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "util/rules_file.hpp"

namespace week_budget_logic
{

// "No limit" in a week of minutes, as rules.json and the wire say it.
constexpr uint16_t NOLIMIT = 1440;
// The biggest budget: seven days of 24 h.
constexpr uint16_t BUDGET_MAX = 7 * 24 * 60;
// A day to come is rewritten ahead only when its limit falls by at least this
// many minutes: the overrun a missed write can cause is bounded by it.
constexpr int AHEAD_STEP_MIN = 15;
// The ledger keeps this many dates, the newest ones.
constexpr size_t LEDGER_KEEP = 14;
constexpr int LEDGER_SCHEMA = 1;
// A ledger date this many days after today is a clock that was wrong (a
// battery that died, a date typed with a wrong year), not a day that was played:
// plan() does not count from it, or the week stays in that future.
constexpr int LEDGER_FUTURE_DAYS = 7;

// What was played on one local date ("YYYY-MM-DD"), in seconds.
struct DaySpent
{
    std::string date;
    uint32_t seconds = 0;
};

// nand/<system>/sync/week_ledger.txt: the last value of the console's counter
// seen for each local date, fixed when the day changes. `schema=1`, then one
// `YYYY-MM-DD=seconds` line per date. Unknown lines are kept on rewrite; a
// newer schema reads as empty and is never written over.
struct Ledger
{
    std::vector<DaySpent> days;           // sorted by date, at most LEDGER_KEEP
    std::vector<std::string> unknown;     // lines this version does not know
    bool newer = false;                   // a later schema: read as absent
};
Ledger parse_ledger(const std::string& text);
// The text to write, "" when `l.newer` (never written over).
std::string format_ledger(const Ledger& l);
// A value seen for a date: it never goes down, a new date is added, and only
// the newest LEDGER_KEEP dates stay.
void ledger_note(Ledger& l, const std::string& date, uint32_t seconds);

// What the rules see.
struct Input
{
    uint16_t budget_min = 0;              // 0: no budget (the rule is off)
    uint16_t nominal[7] = {};             // Sunday first, minutes, NOLIMIT for none
    int first_day = 1;                    // the week begins on this weekday (0 Sunday)
    std::string today;                    // local date "YYYY-MM-DD", "" unknown
    uint32_t spent_today_s = 0;           // the console's counter for today
    bool spent_today_ok = false;          // it was read
    std::vector<DaySpent> ledger;         // the agent's day ledger
    std::vector<DaySpent> journal;        // the activity journal (pdm), all accounts
    uint16_t extra_today_min = 0;         // extra time a parent gave today
    bool block_today = false;             // "no more play today"
    bool block_all = false;               // all games blocked: the rule stands aside
    const uint16_t* current = nullptr;    // what the console holds now (7), to spare writes
};

struct Plan
{
    bool active = false;                  // a budget applies and the date is known
    bool suspended = false;               // block_all: nothing is written
    uint16_t effective[7] = {};           // the week to hold, Sunday first
    bool lowered[7] = {};                 // that day's limit is below its nominal one
    bool write[7] = {};                   // that day differs enough from `current` to write
    uint32_t played_before_s = 0;         // W: this week up to this morning
    uint32_t played_week_s = 0;           // W and today
    int left_min = 0;                     // what is left of the budget, rounded down
    bool exhausted = false;               // nothing is left this week
    std::string week_start;               // the first date of this week, "" unknown
    std::string week_end;                 // its last date
    bool clock_back = false;              // the date is before one the ledger has seen
};

// The week to hold now. Without a budget, without a date or while suspended,
// `effective` is the nominal week and nothing is to be written.
Plan plan(const Input& in);

// "Plafonné par la limite de la semaine": a day's limit is lowered by the budget.
// The minutes the rule takes off a day, 0 when it does not.
int taken_off_min(const Plan& p, const Input& in, int weekday);

// An order from Home Assistant (`week_budget`: minutes, 0 = none) as the
// agent takes it (boreale-link, exec_week_budget): rules.json's `week_budget_min`
// only, every other key as it was.
enum class OrderStatus
{
    Changed,      // `rules` is what to write
    Same,         // already as asked: nothing to write
    OutOfRange,   // above BUDGET_MAX
    NoWeek,       // a budget to start the file with, and the console's week was not read
    Newer,        // rules.json is a later version's: left as it is
};

struct OrderResult
{
    OrderStatus status = OrderStatus::Same;
    rules_file::Rules rules;
};

// `current`: rules.json as read. `console_week`: the limits the console holds
// (Sunday first, minutes, NOLIMIT for none), `week_ok` that they were read:
// a budget set with no usable file (or with the rules off) starts the file
// from them, as the screen does. `first_day`: the day the week begins on.
// Turning the budget off with no file is done; the file stays on while
// another rule (the pauses) needs it.
OrderResult order(const rules_file::Rules& current, uint16_t minutes, const uint16_t console_week[7], bool week_ok,
                  int first_day);

}   // namespace week_budget_logic
