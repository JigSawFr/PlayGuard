// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/breaks_flow.hpp"

#include <aurore.hpp>

#include "app.hpp"
#include "util/paths.hpp"
#include "util/rules_file.hpp"
#include "util/klog.hpp"

namespace breaks_flow
{

namespace
{
break_logic::Settings settings_of(const rules_file::Rules& r)
{
    break_logic::Settings s;
    if (!r.valid || r.breaks_interval_min == 0) return s;
    s.enabled = true;
    s.interval_min = r.breaks_interval_min;
    s.pause_min = r.breaks_pause_min;
    return s;
}

std::string read_rules()
{
    std::string text;
    paths::read_file(rules_path(), text);
    return text;
}
}   // namespace

std::string rules_path()
{
    return paths::nand_dir() + "/rules.json";
}

break_logic::Settings load(bool* file_ok)
{
    const rules_file::Rules r = rules_file::parse(read_rules());
    if (file_ok) *file_ok = r.valid;
    return settings_of(r);
}

Result set(const break_logic::Settings& s, const PtState& pt)
{
    uint16_t week[7] = {};
    const bool week_ok = pt.fw_supported && pt.valid;
    if (week_ok)
        for (int d = 0; d < 7; d++) week[d] = pt.day_min[d] == PT_DAY_NOLIMIT ? 1440 : pt.day_min[d];
    // Read again here: the file may have changed since the screen read it.
    const break_logic::Write w = break_logic::rules_with(read_rules(), s, week, week_ok);
    if (w.status == break_logic::Write::Status::Newer) {
        klog::warn("breaks", "rules.json written by a newer version: left as it is");
        return Result::Newer;
    }
    if (w.status == break_logic::Write::Status::NoWeek) {
        klog::debug("breaks", "no week of limits to follow: rules not written");
        return Result::NoWeek;
    }
    if (w.text.empty()) {
        klog::verbose("breaks", "rules already say so, nothing to write");
        return Result::Written;
    }
    std::string why;
    if (!paths::ensure_dir(paths::nand_dir()) || !paths::atomic_write(rules_path(), w.text, &why)) {
        aurore::Logger::warning("breaks: rules.json not written: {}", why);
        return Result::NotWritten;
    }
    klog::info("breaks", "rules.json written ({} bytes)", w.text.size());
    return Result::Written;
}

break_logic::Block blocked_now(const PtState& pt)
{
    if (!pt.valid) return break_logic::Block::None;   // not read: nothing to say
    return break_logic::blocked(pt.alarm_only, !(pt.alarm_disabled_valid && pt.alarm_disabled));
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
    const rules_file::Rules file = rules_file::parse(read_rules());
    if (file.newer) {
        out.reason = SyncReason_NoRules;
        return out;
    }
    break_logic::Settings s = settings_of(file);
    const break_logic::Settings before = s;
    const bool interval = in.kind == SyncIntent_BreakInterval;
    // Without a file the pauses are off: turning them off is done, a pause's
    // length needs them on, and turning them on starts the file from the week.
    const auto res = interval ? break_logic::apply_interval(s, in.minutes) : break_logic::apply_pause(s, in.minutes);
    if (res == break_logic::OrderResult::BreaksOff) {
        out.reason = SyncReason_BreaksOff;
        return out;
    }
    if (res == break_logic::OrderResult::OutOfRange) {
        out.reason = SyncReason_OutOfRange;
        return out;
    }
    const bool same = s.enabled == before.enabled && (!s.enabled || (s.interval_min == before.interval_min && s.pause_min == before.pause_min));
    out.source = "remote_breaks";
    if (!same) {
        PtState pt;
        pctl_play_timer_query(&pt);
        const Result r = set(s, pt);
        if (r != Result::Written) {
            out.reason = r == Result::NotWritten ? SyncReason_Busy : SyncReason_NoRules;
            return out;
        }
        out.changed = true;
    }
    out.applied = true;
    out.reason = SyncReason_None;
    return out;
}

}   // namespace breaks_flow
