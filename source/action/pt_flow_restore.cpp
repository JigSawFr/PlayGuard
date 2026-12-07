// pt_flow: putting the usual limit back after extra time or a planned bonus,
// when the day it was given for is over (the records in config extra_* and
// bonus_*, written by pt_flow_extra.cpp).
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "action/pt_flow.hpp"

#include <aurore.hpp>
#include <aurore/cadran/ui/cadran_modal.hpp>
#include "action/console_lock.hpp"
#include "action/pin_lock.hpp"
#include "action/pt_flow_internal.hpp"
#include "action/pt_logic.hpp"
#include "app.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
using namespace aurore::literals;

namespace pt_flow
{

// Puts `base` back on weekday `wd`, if it still holds the extra time (`value`).
static void restore_extra(int wd, uint16_t base, uint16_t value, std::function<void()> refresh)
{
    confirm_write("", "playguard/play_timer/confirm_set"_i18n, [wd, base, value, refresh](bool did_unlock) {
        PtState now;
        pctl_play_timer_query(&now);
        if (!now.valid || now.day_min[wd] != value) {
            // Changed meanwhile: nothing left to put back. Unreadable: the
            // record stays, to try again (pt_logic::restore_action says Later).
            if (now.valid) clear_extra_record();
            finish_write(NXM_RC_STATE_UNKNOWN, did_unlock, "", "playguard/play_timer/write_err"_i18n, refresh);
            return;
        }
        uint16_t days[7];
        for (int i = 0; i < 7; i++) days[i] = now.day_min[i];
        days[wd] = base;
        Result rc = write_days(days, "restore_extra");
        if (R_SUCCEEDED(rc)) clear_extra_record();
        finish_write(rc, did_unlock,
                     aurore::getStr("playguard/dashboard/extra_restored", ui::day_name_in_text(wd), ui::fmt_limit(base)),
                     "playguard/play_timer/write_err"_i18n, refresh);
    });
}

bool restore_pending(const PtState& pt)
{
    if (console_lock::active()) return false;   // put back once the lock is off
    return pt_logic::restore_action(extra_record(), ui::today_date(), pt, app::read_only()) == pt_logic::Restore::Offer;
}

int extra_today_minutes(const PtState& pt)
{
    ui::SameTime same;   // the date and the weekday, of one moment
    return pt_logic::extra_today_min(extra_record(), ui::today_date(), ui::today_weekday(), pt);
}

std::string restore_label()
{
    const pt_logic::ExtraRecord rec = extra_record();
    if (rec.weekday < 0 || rec.weekday > 6) return "";
    return aurore::getStr("playguard/dashboard/extra_pending", ui::day_name_in_text(rec.weekday), ui::fmt_limit(rec.base));
}

std::string bonus_text()
{
    const pt_logic::BonusRecord rec = bonus_record();
    if (rec.weekday < 0) return "";
    return aurore::getStr("playguard/cadran/week/bonus", ui::day_name(rec.weekday), "+" + ui::fmt_limit((uint16_t)(rec.value - rec.base)));
}

bool restore_lowers()
{
    return pt_logic::restore_tightens(extra_record());
}

// Set when a restore had to wait for a state that could not be read: the
// main screen's 30-second check tries again (retry_extra_time_restore).
static bool s_restore_retry = false;

// Extra time from an earlier day, put back with no question: the limit only
// goes down, so, as for locking again, the PIN is not asked
// (pin_lock::Tightening), and nobody keeps the extra time by answering a
// dialog. The play timer is still never written while it counts down: the
// temporary unlock comes first, and the console is locked again right after.
// `pt` was just read (restore_action said Offer). `asked`: from Today
// or the bell, where a failure is said; at start-up it is only logged, and the
// bell keeps its entry. `clear` drops the record once put back, `source` names
// the change in the history (a planned bonus is put back the same way).
static void put_back_by_itself(const pt_logic::ExtraRecord& rec, const PtState& pt, bool asked,
                               std::function<void()> refresh, std::function<void()> clear = clear_extra_record,
                               const char* source = "restore_extra")
{
    if (!pt_logic::state_known(pt)) {
        s_restore_retry = true;
        if (asked) ui::refuse(NXM_RC_STATE_UNKNOWN);
        return;
    }
    const int wd = rec.weekday;
    uint16_t days[7];
    for (int i = 0; i < 7; i++) days[i] = pt.day_min[i];
    days[wd] = rec.base;

    pin_lock::Tightening no_pin;
    const bool unlock = pt_logic::needs_unlock(pt);
    if (unlock) {
        // As in confirm_write: the record first, so that a stop before the
        // lock below locks again at the next start.
        if (!set_relock_pending(true)) {
            config::get().relock_pending = false;   // not on the card: not in memory either
            aurore::Logger::warning("extra time: not put back, the unlock could not be recorded");
            if (asked) ui::error("playguard/play_timer/write_err"_i18n, NXM_RC_NOT_SAVED);
            return;
        }
        const Result rc = pctl_unlock_restriction_temporarily();
        if (R_FAILED(rc)) {
            settle_failed_unlock();
            aurore::Logger::warning("extra time: not put back, the unlock failed ({:#x})", (unsigned)rc);
            if (asked) ui::error("playguard/play_timer/gate/failed"_i18n, rc);
            return;
        }
    }
    const Result rc = write_days(days, source);
    if (R_SUCCEEDED(rc)) clear();
    // The unlock was this function's own, never the user's: locked again
    // whatever the "lock again automatically" preference says.
    Result relock = 0;
    if (unlock) {
        relock = pctl_relock();
        if (R_SUCCEEDED(relock)) set_relock_pending(false);
    }
    const std::string done =
        aurore::getStr("playguard/dashboard/extra_restored", ui::day_name_in_text(wd), ui::fmt_limit(rec.base));
    if (R_FAILED(relock)) {
        // Said even at start-up: the console may be left unlocked.
        ui::error("playguard/toast/relock_err"_i18n, relock,
                  R_SUCCEEDED(rc) ? done : "playguard/play_timer/write_err"_i18n + " — " + ui::rc_text(rc, false));
    } else if (R_SUCCEEDED(rc)) {
        ui::notify(done);
    } else {
        aurore::Logger::warning("extra time: not put back ({:#x})", (unsigned)rc);
        if (asked) ui::notify_result(rc, "", "playguard/play_timer/write_err"_i18n);
    }
    if (refresh) refresh();
}

// A bonus planned for a day now over: its limit put back by itself (it only
// goes down), once no extra-time record waits on its own day's limit.
static void offer_bonus_restore(std::function<void()> refresh, bool asked)
{
    const pt_logic::BonusRecord bonus = bonus_record();
    if (bonus.weekday < 0 || app::read_only() || console_lock::active()) return;
    s_restore_retry = false;
    PtState pt;
    pctl_play_timer_query(&pt);
    switch (pt_logic::bonus_action(bonus, ui::today_date(), pt, app::read_only())) {
        case pt_logic::Restore::None:   return;
        case pt_logic::Restore::Later:  s_restore_retry = pt.fw_supported; return;
        case pt_logic::Restore::Forget: clear_bonus_record(); return;   // changed since
        case pt_logic::Restore::Offer:  break;
    }
    pt_logic::ExtraRecord rec;
    rec.weekday = bonus.weekday;
    rec.date    = bonus.date;
    rec.base    = bonus.base;
    rec.value   = bonus.value;
    // On its weekday again (a week on) and below the time played: the next day.
    if (pt_logic::restore_way(rec, pt, ui::today_weekday(), false) == pt_logic::RestoreWay::Wait) return;
    put_back_by_itself(rec, pt, asked, refresh, clear_bonus_record, "restore_bonus");
}

void offer_extra_time_restore(std::function<void()> refresh, bool asked)
{
    const pt_logic::ExtraRecord rec = extra_record();
    // No extra time to put back (yet): a bonus planned may be.
    if (rec.weekday < 0 || rec.weekday > 6 || !pt_logic::day_over(rec.date, ui::today_date())) {
        offer_bonus_restore(refresh, asked);
        return;
    }
    // Kept for when the firmware screen leaves read-only mode.
    if (app::read_only()) {
        if (asked) ui::refuse_read_only();
        return;
    }
    // The lock holds every day at 0; the record waits for its limits to come back.
    if (console_lock::active()) return;

    PtState pt;
    pctl_play_timer_query(&pt);
    s_restore_retry = false;
    switch (pt_logic::restore_action(rec, ui::today_date(), pt, app::read_only())) {
        case pt_logic::Restore::None:   return;
        case pt_logic::Restore::Later:                                  // not read: again soon
            s_restore_retry = pt.fw_supported;
            if (asked) ui::refuse(pt.fw_supported ? NXM_RC_STATE_UNKNOWN : NXM_RC_FW_UNSUPPORTED);
            return;
        case pt_logic::Restore::Forget:                                 // changed since
            clear_extra_record();
            offer_bonus_restore(refresh, asked);
            return;
        case pt_logic::Restore::Offer:  break;
    }
    const int wd = rec.weekday;
    const uint16_t base = rec.base, value = rec.value;
    switch (pt_logic::restore_way(rec, pt, ui::today_weekday(), config::get().extra_auto_restore)) {
        case pt_logic::RestoreWay::ByItself:
            put_back_by_itself(rec, pt, asked, refresh);
            if (config::get().extra_weekday < 0) offer_bonus_restore(refresh, asked);   // put back: the bonus next
            return;
        case pt_logic::RestoreWay::Wait:
            // Asked for: as any change, the suspend warning first (and the PIN).
            if (asked) restore_extra(wd, base, value, refresh);
            return;
        case pt_logic::RestoreWay::Direct:   // no question (the unlock and the PIN, if needed, still ask)
            restore_extra(wd, base, value, refresh);
            return;
        case pt_logic::RestoreWay::Ask:
            break;
    }
    // Lowered for that day only (no more play): keeping that is stricter
    // still; putting the limit back raises it, through the PIN as any change.
    auto* dialog = ui::dialog(aurore::getStr("playguard/dashboard/stop_restore_body", rec.date, ui::day_name_in_text(wd),
                                           ui::fmt_limit(value), ui::fmt_limit(base)));
    dialog->addButton(aurore::getStr("playguard/dashboard/extra_keep", ui::fmt_limit(value)), [refresh]() {
        clear_extra_record();
        if (refresh) refresh();
    });
    dialog->addButton("playguard/dashboard/extra_restore"_i18n, [wd, base, value, refresh]() {
        aurore::sync([wd, base, value, refresh]() { restore_extra(wd, base, value, refresh); });
    });
    // B: decide later (the record stays; Today keeps a line for it).
    dialog->setCancelable(true);
    cadran::style_dialog(dialog, cadran::Emphasis::PRIMARY);
    dialog->open();
}

void retry_extra_time_restore()
{
    if (!s_restore_retry) return;
    offer_extra_time_restore();
}

}   // namespace pt_flow
