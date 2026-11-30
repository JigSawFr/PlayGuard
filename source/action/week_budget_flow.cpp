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
    // Today's play counts in the week too: the plan takes it from the ledger.
    in.ledger = in.journal;
    uint16_t current[7];
    for (int d = 0; d < 7; d++) current[d] = wire(pt.day_min[d]);
    in.current = current;
    return week_budget_logic::plan(in);
}

// What the console should hold for the budget `budget` over `nominal`: the
// plan's week, or the nominal one without a budget.
std::array<uint16_t, 7> week_to_hold(const PtState& pt, uint16_t budget, const uint16_t nominal[7])
{
    bool ok = false;
    const week_budget_logic::Plan p = plan_for(pt, budget, nominal, &ok);
    std::array<uint16_t, 7> out{};
    for (int d = 0; d < 7; d++) out[d] = to_console(budget > 0 && p.active ? p.effective[d] : nominal[d]);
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
        if (!rules_store::save(rules, &error)) {
            ui::error("playguard/week_budget/save_err"_i18n, error);
            if (done) done();
            return;
        }
        Result rc = 0;
        if (differs(pt, shown)) rc = pt_flow::write_days(shown.data(), "week_budget");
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
        ui::notify("playguard/play_timer/perday/unavailable"_i18n);
        return;
    }
    rules_file::Rules r = rules_store::load();
    if (r.newer) {
        ui::error("playguard/week_budget/save_err"_i18n, "rules.json was written by a newer version");
        return;
    }
    // The week the parent set: rules.json's while it is on, else what the
    // console holds now.
    const bool had = r.valid && r.active;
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
        ui::error("playguard/week_budget/save_err"_i18n, "rules.json is not usable");
        return;
    }
    for (int d = 0; d < 7; d++) r.nominal[d] = wire(nominal[d]);
    r.week_first_day = ui::week_first();
    const auto days = week_to_hold(pt, r.week_budget_min, r.nominal);
    apply(pt, r, days, "playguard/week_budget/apply_week"_i18n, done);
}

SyncOutcome take_order(const SyncIntent& in, bool remote_timer_writes)
{
    SyncOutcome out;
    sync_outcome_init(&out);
    if (!remote_timer_writes) {
        out.reason = SyncReason_TimerWritesDisabled;
        return out;
    }
    if (app::read_only()) {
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
    switch (res.status) {
        case week_budget_logic::OrderStatus::OutOfRange: out.reason = SyncReason_OutOfRange; return out;
        case week_budget_logic::OrderStatus::NoWeek:
        case week_budget_logic::OrderStatus::Newer: out.reason = SyncReason_NoRules; return out;
        case week_budget_logic::OrderStatus::Same: break;
        case week_budget_logic::OrderStatus::Changed: {
            std::string error;
            if (!rules_store::save(res.rules, &error)) {
                aurore::Logger::warning("week budget: rules.json not written: {}", error);
                out.reason = SyncReason_Busy;
                return out;
            }
            out.changed = true;
            break;
        }
    }
    out.applied = true;
    out.reason = SyncReason_None;
    return out;
}

}   // namespace week_budget_flow
