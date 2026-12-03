// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/week_budget_flow.hpp"

#include <aurore.hpp>

#include <algorithm>
#include <array>

#include "action/play_data.hpp"
#include "action/pt_flow.hpp"
#include "app.hpp"
#include "ui/play_ui.hpp"
#include "util/date.hpp"
#include "util/rules_store.hpp"

using namespace aurore::literals;

namespace week_budget_flow
{

namespace
{
using week_budget_logic::NOLIMIT;

uint16_t wire(uint16_t console_minutes)
{
    return console_minutes == PT_DAY_NOLIMIT ? NOLIMIT : std::min<uint16_t>(console_minutes, NOLIMIT);
}

uint16_t to_console(uint16_t wire_minutes)
{
    return wire_minutes >= NOLIMIT ? PT_DAY_NOLIMIT : wire_minutes;
}

// The days played, from the play data last read: the last seven dates of
// every account, as the activity journal counts them.
bool played_days(std::vector<week_budget_logic::DaySpent>* out)
{
    const auto stats = play_data::latest("");
    if (!stats || !stats->windows_ok) return false;
    const std::string today = ui::today_date();
    for (int k = 0; k < 7; k++) {
        uint64_t s = 0;
        for (uint32_t g = 0; g < stats->count; g++) s += stats->games[g].day_s[k];
        out->push_back({ date::add_days(today, -k), (uint32_t)std::min<uint64_t>(s, UINT32_MAX) });
        aurore::Logger::verbose("week budget: {} played {} s over {} game(s)", out->back().date, s, stats->count);
    }
    return true;
}

week_budget_logic::Plan plan_for(const PtState& pt, uint16_t budget, const uint16_t nominal[7], bool* played_ok)
{
    week_budget_logic::Input in;
    in.budget_min = budget;
    std::copy(nominal, nominal + 7, in.nominal);
    in.first_day = ui::week_first();
    in.today = ui::today_date();
    *played_ok = played_days(&in.journal);
    if (!*played_ok) aurore::Logger::debug("week budget: no usable play data, the plan counts nothing played");
    // Today's play counts in the week too: the plan takes it from the ledger.
    in.ledger = in.journal;
    uint16_t current[7];
    for (int d = 0; d < 7; d++) current[d] = wire(pt.day_min[d]);
    in.current = current;
    const week_budget_logic::Plan plan = week_budget_logic::plan(in);
    aurore::Logger::debug("week budget: plan for {} min, week starts on day {}, played data {}, {}", budget, in.first_day,
                          *played_ok ? "read" : "missing", plan.active ? "active" : "not active");
    return plan;
}

// What the console should hold for the budget `budget` over `nominal`: the
// plan's week, or the nominal one without a budget.
std::array<uint16_t, 7> week_to_hold(const PtState& pt, uint16_t budget, const uint16_t nominal[7])
{
    bool ok = false;
    const week_budget_logic::Plan p = plan_for(pt, budget, nominal, &ok);
    std::array<uint16_t, 7> out{};
    for (int d = 0; d < 7; d++) out[d] = to_console(budget > 0 && p.active ? p.effective[d] : nominal[d]);
    aurore::Logger::verbose("week budget: the console should hold {} {} {} {} {} {} {} min", out[0], out[1], out[2], out[3],
                            out[4], out[5], out[6]);
    return out;
}

bool differs(const PtState& pt, const std::array<uint16_t, 7>& days)
{
    for (int d = 0; d < 7; d++)
        if (wire(days[d]) != wire(pt.day_min[d])) return true;
    return false;
}

// rules.json, then the limits when they differ, through the write gate.
void apply(const PtState& pt, const rules_file::Rules& rules, const std::array<uint16_t, 7>& days,
           const std::string& confirm_label, std::function<void()> done)
{
    std::array<uint16_t, 7> shown = days;
    pt_flow::confirm_write("", confirm_label, [pt, rules, shown, done](bool did_unlock) {
        std::string error;
        aurore::Logger::debug("week budget: saving rules.json ({} min a week), limits {}", rules.week_budget_min,
                              differs(pt, shown) ? "to write" : "unchanged");
        if (!rules_store::save(rules, &error)) {
            aurore::Logger::error("week budget: rules.json not saved: {}", error);
            ui::error("playguard/week_budget/save_err"_i18n, error);
            if (done) done();
            return;
        }
        Result rc = 0;
        if (differs(pt, shown)) rc = pt_flow::write_days(shown.data(), "week_budget");
        if (differs(pt, shown)) aurore::Logger::info("week budget: limits written, result 0x{:08X}", (unsigned)rc);
        pt_flow::finish_write(rc, did_unlock, "playguard/week_budget/saved"_i18n, "playguard/play_timer/write_err"_i18n,
                              done ? done : []() {});
    }, shown.data(), false, "");
}
}   // namespace

Status status(const PtState& pt)
{
    Status s;
    const rules_file::Rules r = rules_store::load();
    s.rules_on = r.valid && r.active;
    s.budget_min = s.rules_on ? r.week_budget_min : 0;
    for (int d = 0; d < 7; d++) s.nominal[d] = s.rules_on ? r.nominal[d] : wire(pt.day_min[d]);
    s.plan = plan_for(pt, s.budget_min, s.nominal, &s.played_ok);
    return s;
}

bool active()
{
    const rules_file::Rules r = rules_store::load();
    return r.valid && r.active && r.week_budget_min > 0;
}

void set_budget(const PtState& pt, uint16_t minutes, std::function<void()> done)
{
    if (!pt.valid) {
        aurore::Logger::warning("week budget: not set, the console's limits cannot be read");
        ui::notify("playguard/play_timer/perday/unavailable"_i18n);
        return;
    }
    rules_file::Rules r = rules_store::load();
    if (r.newer) {
        aurore::Logger::warning("week budget: rules.json was written by a newer version, left alone");
        ui::error("playguard/week_budget/save_err"_i18n, "rules.json was written by a newer version");
        return;
    }
    // The week the parent set: rules.json's while it is on, else what the
    // console holds now.
    const bool had = r.valid && r.active;
    aurore::Logger::info("week budget: set to {} min a week ({})", minutes, had ? "rules.json already on" : "rules.json created");
    if (!had) {
        r.valid = true;
        for (int d = 0; d < 7; d++) r.nominal[d] = wire(pt.day_min[d]);
    }
    r.week_budget_min = minutes;
    r.week_first_day = ui::week_first();
    // Another rule (the pauses) keeps the file on when the budget goes.
    r.active = minutes > 0 || (r.breaks_interval_min > 0 && r.breaks_pause_min > 0);
    const auto days = week_to_hold(pt, minutes, r.nominal);
    apply(pt, r, days, minutes > 0 ? "playguard/week_budget/apply"_i18n : "playguard/week_budget/remove"_i18n, done);
}

void save_week(const PtState& pt, const uint16_t nominal[7], std::function<void()> done)
{
    rules_file::Rules r = rules_store::load();
    if (!r.valid || r.newer) {
        aurore::Logger::warning("week budget: week not saved, rules.json is {}", r.newer ? "newer" : "not valid");
        ui::error("playguard/week_budget/save_err"_i18n, "rules.json is not usable");
        return;
    }
    for (int d = 0; d < 7; d++) r.nominal[d] = wire(nominal[d]);
    aurore::Logger::info("week budget: nominal week saved ({} min budget)", r.week_budget_min);
    r.week_first_day = ui::week_first();
    const auto days = week_to_hold(pt, r.week_budget_min, r.nominal);
    apply(pt, r, days, "playguard/week_budget/apply_week"_i18n, done);
}

SyncOutcome take_order(const SyncIntent& in, bool remote_timer_writes)
{
    SyncOutcome out;
    sync_outcome_init(&out);
    aurore::Logger::debug("week budget: order for {} min a week from the agent", in.minutes);
    if (!remote_timer_writes) {
        aurore::Logger::info("week budget: order refused, remote timer writes are off");
        out.reason = SyncReason_TimerWritesDisabled;
        return out;
    }
    if (app::read_only()) {
        aurore::Logger::info("week budget: order refused, the app is read-only");
        out.reason = SyncReason_ReadOnly;
        return out;
    }
    PtState pt;
    pctl_play_timer_query(&pt);
    uint16_t week[7] = {};
    const bool week_ok = pt.fw_supported && pt.valid;
    if (week_ok)
        for (int d = 0; d < 7; d++) week[d] = wire(pt.day_min[d]);
    // Read again here: the agent may have rewritten the file since.
    const auto res = week_budget_logic::order(rules_store::load(), in.minutes, week, week_ok, ui::week_first());
    out.source = "remote_week_budget";
    aurore::Logger::debug("week budget: order checked, status {}", (int)res.status);
    switch (res.status) {
        case week_budget_logic::OrderStatus::OutOfRange:
            aurore::Logger::warning("week budget: order out of range ({} min)", in.minutes);
            out.reason = SyncReason_OutOfRange;
            return out;
        case week_budget_logic::OrderStatus::NoWeek:
        case week_budget_logic::OrderStatus::Newer:
            aurore::Logger::warning("week budget: order refused, no usable rules.json");
            out.reason = SyncReason_NoRules;
            return out;
        case week_budget_logic::OrderStatus::Same: aurore::Logger::debug("week budget: order already in place"); break;
        case week_budget_logic::OrderStatus::Changed: {
            std::string error;
            if (!rules_store::save(res.rules, &error)) {
                aurore::Logger::warning("week budget: rules.json not written: {}", error);
                out.reason = SyncReason_Busy;
                return out;
            }
            out.changed = true;
            aurore::Logger::info("week budget: rules.json updated by the agent's order ({} min)", in.minutes);
            break;
        }
    }
    out.applied = true;
    out.reason = SyncReason_None;
    return out;
}

}   // namespace week_budget_flow
