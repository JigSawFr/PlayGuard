// Host tests for source/action/week_budget_logic.cpp: the weekly budget —
// today's limit, the days written ahead, a week that begins, midnight, an
// exhausted budget, extra time, a clock set back — and the day ledger's file.
#include "check.h"

#include <string>
#include <vector>

#include "action/week_budget_logic.hpp"

using namespace week_budget_logic;

// 2026-11-30 is a Monday. 1 h a day, 5 h a week, Monday first.
static Input base(const std::string& today)
{
    Input in;
    in.budget_min = 300;
    for (int d = 0; d < 7; d++) in.nominal[d] = 60;
    in.first_day = 1;
    in.today = today;
    in.spent_today_ok = true;
    return in;
}

static void test_off()
{
    Input in = base("2026-12-02");
    in.budget_min = 0;
    const Plan p = plan(in);
    CHECK(!p.active && p.effective[3] == 60 && !p.exhausted);
    // No date, no ledger: nothing to count from.
    in = base("");
    CHECK(!plan(in).active && plan(in).effective[1] == 60);
}

static void test_week_begins()
{
    Input in = base("2026-11-30");   // Monday, first day
    const Plan p = plan(in);
    CHECK(p.active && p.week_start == "2026-11-30" && p.week_end == "2026-12-06");
    for (int d = 0; d < 7; d++) CHECK(p.effective[d] == 60 && !p.lowered[d]);
    CHECK(p.left_min == 300 && !p.exhausted);
    // A budget under a day's limit holds every day at the budget.
    in.budget_min = 45;
    const Plan q = plan(in);
    for (int d = 0; d < 7; d++) CHECK(q.effective[d] == 45 && q.lowered[d]);
}

static void test_today_and_ahead()
{
    // Thursday 3 Dec: Mon 60, Tue 60, Wed 60 played = 180 min before today.
    Input in = base("2026-12-03");
    in.ledger = { { "2026-11-30", 3600 }, { "2026-12-01", 3600 }, { "2026-12-02", 3600 } };
    in.spent_today_s = 0;
    Plan p = plan(in);
    CHECK(p.played_before_s == 3 * 3600 && p.left_min == 120);
    CHECK(p.effective[4] == 60);   // Thursday: min(60, 120)
    CHECK(p.effective[5] == 60 && p.effective[6] == 60 && p.effective[0] == 60);   // ahead: 120 left
    CHECK(p.effective[1] == 60 && p.effective[2] == 60 && p.effective[3] == 60);   // gone by: nominal
    // 4 h before today: 1 h left in all, Thursday = 60, but 40 min played
    // today leaves 20 for the days to come.
    in.ledger = { { "2026-11-30", 3600 }, { "2026-12-01", 3600 }, { "2026-12-02", 3600 + 1800 }, { "2026-12-03", 0 } };
    in.nominal[1] = in.nominal[2] = in.nominal[3] = 120;   // nominal differs on gone-by days
    in.spent_today_s = 40 * 60;
    p = plan(in);
    CHECK(p.played_before_s == 3 * 3600 + 1800);
    CHECK(p.effective[4] == 60 && p.lowered[4] == false);   // E = min(60, 300-210=90) does not move
    CHECK(p.effective[5] == 50 && p.lowered[5] && p.effective[6] == 50 && p.effective[0] == 50);   // 300-210-40 left
    CHECK(p.effective[3] == 120 && p.effective[1] == 120);   // gone-by: nominal, not lowered
    CHECK(p.left_min == 50 && p.played_week_s == 3 * 3600 + 1800 + 2400);
    CHECK(taken_off_min(p, in, 5) == 10 && taken_off_min(p, in, 3) == 0);
}

static void test_exhausted_tuesday()
{
    // Budget gone by Tuesday morning: 3 h played Monday (a weekend binge's
    // worth of extra time), 2 h Tuesday morning.
    Input in = base("2026-12-01");
    in.nominal[1] = in.nominal[2] = 180;   // Monday, Tuesday nominal 3 h
    in.nominal[3] = 120;
    in.ledger = { { "2026-11-30", 3 * 3600 + 1800 } };
    Plan p = plan(in);
    CHECK(p.effective[2] == 90);   // Tuesday: min(180, 300-210)
    CHECK(p.effective[3] == 90 && p.effective[0] == 60 && p.effective[6] == 60);   // Wednesday 120 nominal, 90 left
    in.spent_today_s = 90 * 60;
    p = plan(in);
    CHECK(p.exhausted && p.left_min == 0);
    CHECK(p.effective[3] == 0 && p.effective[4] == 0 && p.effective[0] == 0);   // ahead: nothing
    CHECK(p.effective[2] == 90);   // today's E did not move
    // Overplayed (time over the limit, a warning only): never negative.
    in.spent_today_s = 5 * 3600;
    p = plan(in);
    CHECK(p.exhausted && p.left_min == 0 && p.effective[3] == 0);
}

static void test_midnight()
{
    // Console asleep at midnight, awake in a game: the console rolls its day
    // over with the limit written ahead. Wednesday's value was written on
    // Tuesday from what was left then.
    Input in = base("2026-12-01");
    in.ledger = { { "2026-11-30", 3600 }, { "2026-12-01", 0 } };
    in.spent_today_s = 55 * 60;
    Plan p = plan(in);
    CHECK(p.effective[3] == 60 && p.effective[4] == 60);   // 300-60-55 = 185 left
    in.spent_today_s = 60 * 60;
    in.ledger = { { "2026-11-30", 3 * 3600 } };
    p = plan(in);
    CHECK(p.effective[3] == 60);   // 300-180-60 = 60
    in.ledger = { { "2026-11-30", 3 * 3600 + 1800 } };
    p = plan(in);
    CHECK(p.effective[3] == 30);   // 300-210-60 = 30 on Wednesday
}

static void test_hysteresis()
{
    Input in = base("2026-12-01");
    in.ledger = { { "2026-11-30", 4 * 3600 } };   // 1 h left in all
    in.spent_today_s = 0;
    uint16_t current[7] = { 60, 60, 60, 60, 60, 60, 60 };
    in.current = current;
    Plan p = plan(in);
    CHECK(p.effective[2] == 60 && !p.write[2]);          // Tuesday = today, equal
    // 50 min played: ahead = 10, falls by 50: written.
    in.spent_today_s = 50 * 60;
    p = plan(in);
    CHECK(p.effective[3] == 10 && p.write[3]);
    // 5 min played, 4 h before: ahead = 55, falls by 5: not written yet.
    in.spent_today_s = 5 * 60;
    p = plan(in);
    CHECK(p.effective[3] == 55 && !p.write[3]);
    // A day below what the rule gives is raised at once (a week begins).
    uint16_t low[7] = { 10, 10, 10, 10, 10, 10, 10 };
    in = base("2026-12-07");   // Monday
    in.current = low;
    p = plan(in);
    CHECK(p.write[1] && p.write[0] && p.effective[0] == 60);
}

static void test_extra_and_blocks()
{
    Input in = base("2026-12-01");
    in.ledger = { { "2026-11-30", 4 * 3600 } };
    in.extra_today_min = 30;
    Plan p = plan(in);
    CHECK(p.effective[2] == 90);   // E 60 raised by the 30 given
    in.extra_today_min = 0;
    in.block_today = true;
    p = plan(in);
    CHECK(p.effective[2] == 0 && p.effective[3] == 60);   // tomorrow the rule resumes
    in.block_today = false;
    in.block_all = true;
    p = plan(in);
    CHECK(p.suspended && !p.active && p.effective[2] == 60);
    // "No limit" days: the budget alone holds.
    in = base("2026-12-01");
    for (int d = 0; d < 7; d++) in.nominal[d] = NOLIMIT;
    in.ledger = { { "2026-11-30", 3600 * 4 } };
    p = plan(in);
    CHECK(p.effective[2] == 60 && p.effective[5] == 60);
    in.ledger.clear();
    CHECK(plan(in).effective[2] == 300);   // the budget alone holds a no-limit day
}

static void test_sources_and_clock()
{
    // The journal fills a day the agent did not run; the larger of the two wins.
    Input in = base("2026-12-02");   // Wednesday
    in.journal = { { "2026-11-30", 3600 }, { "2026-12-01", 7200 } };
    in.ledger = { { "2026-11-30", 1800 }, { "2026-12-01", 600 } };
    Plan p = plan(in);
    CHECK(p.played_before_s == 3 * 3600 && p.left_min == 120);
    // A clock set back a day: the date never goes under one the ledger saw.
    in = base("2026-12-01");
    in.ledger = { { "2026-11-30", 3600 }, { "2026-12-02", 3 * 3600 } };
    in.spent_today_s = 0;   // the console zeroed its counter
    p = plan(in);
    CHECK(p.clock_back && p.week_start == "2026-11-30");
    CHECK(p.played_week_s == 4 * 3600 && p.left_min == 60);
    CHECK(p.effective[4] == 60 && p.effective[3] == 60);
    // A clock set back across a week boundary does not reset the week.
    in = base("2026-11-29");   // Sunday, last day of the previous week
    in.ledger = { { "2026-12-02", 3 * 3600 } };
    p = plan(in);
    CHECK(p.clock_back && p.week_start == "2026-11-30" && p.played_week_s == 3 * 3600);
    // A date far in the future (a clock that was wrong once) does not hold
    // the week there: today counts from today.
    in = base("2026-12-02");
    in.ledger = { { "2026-12-01", 600 }, { "2099-01-01", 7200 } };
    p = plan(in);
    CHECK(!p.clock_back && p.week_start == "2026-11-30" && p.played_before_s == 600);
    // Not more than a week ahead: still a clock set back, kept.
    in = base("2026-12-02");
    in.ledger = { { "2026-12-09", 600 } };
    p = plan(in);
    CHECK(p.clock_back && p.week_start == "2026-12-07");
    // No date at all but a ledger: counted from its newest date.
    in = base("");
    in.ledger = { { "2026-12-01", 600 } };
    p = plan(in);
    CHECK(p.active && p.week_start == "2026-11-30");
    // Sunday-first weeks: Sunday 29 Nov starts a week.
    in = base("2026-11-29");
    in.first_day = 0;
    in.ledger.clear();
    p = plan(in);
    CHECK(p.week_start == "2026-11-29" && p.week_end == "2026-12-05" && p.left_min == 300);
    // A first day out of range counts as Monday.
    in.first_day = 9;
    CHECK(plan(in).week_start == "2026-11-23");
}

static void test_ledger()
{
    Ledger l = parse_ledger("schema=1\n2026-12-01=3600\n2026-11-30=900\nfuture_key=1\n2026-12-01=1200\nbad=x\n");
    CHECK(!l.newer && l.days.size() == 2);
    CHECK(l.days[0].date == "2026-11-30" && l.days[1].date == "2026-12-01" && l.days[1].seconds == 3600);   // never down
    CHECK(l.unknown.size() == 2);
    ledger_note(l, "2026-12-01", 100);
    CHECK(l.days[1].seconds == 3600);
    ledger_note(l, "2026-12-01", 4000);
    CHECK(l.days[1].seconds == 4000);
    ledger_note(l, "not a date", 5);
    CHECK(l.days.size() == 2);
    const std::string text = format_ledger(l);
    CHECK(text.rfind("schema=1\n", 0) == 0 && text.find("future_key=1") != std::string::npos);
    const Ledger back = parse_ledger(text);
    CHECK(back.days.size() == 2 && back.days[1].seconds == 4000 && back.unknown.size() == 2);
    // Absent schema counts as 1; a newer one is read as empty and never written.
    CHECK(parse_ledger("2026-12-01=60\n").days.size() == 1);
    const Ledger n = parse_ledger("schema=2\n2026-12-01=60\n");
    CHECK(n.newer && n.days.empty() && format_ledger(n).empty());
    // Only the newest 14 dates stay.
    Ledger big;
    for (int i = 1; i <= 20; i++) ledger_note(big, "2026-11-" + std::string(i < 10 ? "0" : "") + std::to_string(i), 60);
    CHECK(big.days.size() == LEDGER_KEEP && big.days.front().date == "2026-11-07" && big.days.back().date == "2026-11-20");
    CHECK(parse_ledger("").days.empty());
}

static rules_file::Rules file_on()
{
    rules_file::Rules r;
    r.valid = true;
    for (int d = 0; d < 7; d++) r.nominal[d] = 60;
    r.week_budget_min = 300;
    return r;
}

// The order `week_budget` from Home Assistant, as the agent takes it.
static void test_order()
{
    const uint16_t console[7] = { 120, 90, 90, 90, 90, 90, 1440 };
    // Changed: only the budget moves, the week the parent set stays.
    OrderResult r = order(file_on(), 420, console, true, 1);
    CHECK(r.status == OrderStatus::Changed && r.rules.week_budget_min == 420 && r.rules.nominal[0] == 60 && r.rules.active);
    // The same number: nothing to write.
    CHECK(order(file_on(), 300, console, true, 1).status == OrderStatus::Same);
    // Off: the key goes; the rules go off with it unless the pauses need them.
    r = order(file_on(), 0, console, true, 1);
    CHECK(r.status == OrderStatus::Changed && r.rules.week_budget_min == 0 && !r.rules.active);
    rules_file::Rules paused = file_on();
    paused.breaks_interval_min = 30;
    paused.breaks_pause_min = 5;
    r = order(paused, 0, console, true, 1);
    CHECK(r.status == OrderStatus::Changed && r.rules.active && r.rules.breaks_interval_min == 30);
    // No file: off is done, a budget starts the file from the console's week.
    CHECK(order(rules_file::Rules{}, 0, console, true, 1).status == OrderStatus::Same);
    r = order(rules_file::Rules{}, 600, console, true, 0);
    CHECK(r.status == OrderStatus::Changed && r.rules.valid && r.rules.nominal[0] == 120 && r.rules.nominal[6] == NOLIMIT &&
          r.rules.week_budget_min == 600 && r.rules.week_first_day == 0);
    CHECK(order(rules_file::Rules{}, 600, console, false, 0).status == OrderStatus::NoWeek);
    // The rules off (`active` false) with a stale budget count as no budget.
    rules_file::Rules off = file_on();
    off.active = false;
    CHECK(order(off, 0, console, true, 1).status == OrderStatus::Same);
    r = order(off, 300, console, true, 1);
    CHECK(r.status == OrderStatus::Changed && r.rules.active && r.rules.nominal[0] == 120);
    // Out of range, and a later version's file is left alone.
    CHECK(order(file_on(), BUDGET_MAX + 1, console, true, 1).status == OrderStatus::OutOfRange);
    CHECK(order(file_on(), BUDGET_MAX, console, true, 1).status == OrderStatus::Changed);
    rules_file::Rules newer;
    newer.newer = true;
    CHECK(order(newer, 300, console, true, 1).status == OrderStatus::Newer);
}

int main()
{
    test_off();
    test_week_begins();
    test_today_and_ahead();
    test_exhausted_tuesday();
    test_midnight();
    test_hysteresis();
    test_extra_and_blocks();
    test_sources_and_clock();
    test_ledger();
    test_order();
    CHECK_DONE("week_budget_logic");
}
