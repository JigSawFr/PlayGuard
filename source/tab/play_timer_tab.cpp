// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/play_timer_tab.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <vector>

#include <aurore/cadran/ui/cadran_frame.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>

#include "action/break_logic.hpp"
#include "action/breaks_flow.hpp"
#include "action/console_lock.hpp"
#include "action/outside_watch.hpp"
#include "action/play_data.hpp"
#include "action/pt_flow.hpp"
#include "action/pt_logic.hpp"
#include "action/session_pause.hpp"
#include "action/week_budget_flow.hpp"
#include "activity/play_timer_advanced_activity.hpp"
#include "activity/play_timer_breaks_activity.hpp"
#include "activity/play_timer_perday_activity.hpp"
#include "activity/profiles_activity.hpp"
#include "activity/week_budget_activity.hpp"
#include "app.hpp"
#include "tab/clock_tab.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/date.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "util/profiles.hpp"
#include "util/week_start.hpp"

using namespace aurore::literals;

namespace
{
// "+15 min / +30 min / +1 h"
std::string amounts_text(const int (&set)[3])
{
    std::string text;
    for (int m : set) text += (text.empty() ? "+" : " / +") + ui::fmt_limit((uint16_t)m);
    return text;
}

int extra_set_index(const std::vector<int>& amounts)
{
    for (size_t i = 0; i < sizeof(config::EXTRA_SETS) / sizeof(config::EXTRA_SETS[0]); i++)
        if (amounts == std::vector<int>(std::begin(config::EXTRA_SETS[i]), std::end(config::EXTRA_SETS[i]))) return (int)i;
    return 0;
}

// "2 h", "1 h to 3 h", "no limit": the days `days` of `v`.
std::string range(const uint16_t* v, std::initializer_list<int> days)
{
    uint16_t lo = PT_DAY_NOLIMIT, hi = 0;
    bool none = false;
    for (int d : days) {
        if (v[d] == PT_DAY_NOLIMIT) {
            none = true;
            continue;
        }
        lo = std::min(lo, v[d]);
        hi = std::max(hi, v[d]);
    }
    if (lo == PT_DAY_NOLIMIT) return "playguard/cadran/week/no_limit"_i18n;
    if (lo == hi && !none) return ui::fmt_limit(lo);
    return aurore::getStr("playguard/play_timer/profile_range", ui::fmt_limit(lo),
                        none ? "playguard/cadran/week/no_limit"_i18n : ui::fmt_limit(hi));
}

// The week in a sentence: the same every day, or weekdays and weekend.
std::string summary_of(const uint16_t* v)
{
    bool same = true;
    for (int d = 1; d < 7; d++) same = same && v[d] == v[0];
    if (same) return v[0] == PT_DAY_NOLIMIT ? "playguard/play_timer/perday/pick_no_limit"_i18n
                                            : aurore::getStr("playguard/cadran/week/every_day", ui::fmt_limit(v[0]));
    return aurore::getStr("playguard/cadran/week/summary", range(v, { 1, 2, 3, 4, 5 }), range(v, { 6, 0 }));
}

std::string limit_text(uint16_t minutes)
{
    return minutes == PT_DAY_NOLIMIT ? "—" : ui::fmt_limit(minutes);
}

// The seven limits in minutes (-1: none), Sunday first, for a journal line.
std::string week_minutes(const uint16_t* v)
{
    std::string out;
    for (int d = 0; d < 7; d++) out += (d ? " " : "") + std::to_string(v[d] == PT_DAY_NOLIMIT ? -1 : (int)v[d]);
    return out;
}
}   // namespace

PlayTimerTab::PlayTimerTab()
    : TabBase("xml/tab/play_timer.xml"), list(this)
{
    namespace kit = cadran::kit;
    static_cast<aurore::Box*>(this->getView("pt_week_card"))->addView(aurore::View::createFromXMLResource("view/cadran_week_card.xml"));
    // The keys and the bars' key on two lines when the text is larger.
    kit::wrap(this->getView("cpt_keys_idle"));
    kit::wrap(this->getView("pt_chips"));
    this->list.apply({ { "pt_split", "calendar" }, { "pt_week_budget", "timer" }, { "pt_today", "today" }, { "pt_console_lock", "gamepad" }, { "pt_clock", "globe" },
                       { "pt_bedtime_reset", "moon" }, { "pt_breaks", "eye" }, { "pt_extra_amounts", "plus" },
                       { "pt_extra_auto", "refresh" }, { "pt_advanced", "settings" }, { "pt_remove", "trash" } });
    // Removing the limit: last, apart, in coral (as Security's "Delete all").
    if (cadran::Card* danger = this->list.card_of("pt_remove"))
        danger->setAccent("cadran/coral_line");

    // The week: edited here, saved together (+ or Save), as in the per-day editor.
    week_editor->set_can_edit([this]() {
        if (ui::refuse_read_only()) {
            klog::info("tab", "play timer: edit refused (read-only)");
            return false;
        }
        if (this->pt.valid) return true;
        klog::warn("tab", "play timer: edit refused, the console's timer could not be read");
        ui::notify("playguard/play_timer/perday/unavailable"_i18n);
        return false;
    });
    week_editor->set_on_change([this](int day, uint16_t minutes) {
        klog::debug("tab", "play timer: day {} edited {} -> {} min (65535 = none)", day, (int)this->pending[day], (int)minutes);
        this->pending[day] = minutes;
        this->rerender();
    });
    week_editor->set_on_pick([this](int day) {
        klog::debug("tab", "play timer: limit picker opened for day {} (now {})", day, (int)this->pending[day]);
        pt_flow::pick_limit(aurore::getStr("playguard/play_timer/perday/pick_title", ui::day_name(day)), this->pending[day],
                            [this, day](uint16_t minutes) {
                                klog::debug("tab", "play timer: day {} picked {} -> {} min", day, (int)this->pending[day], (int)minutes);
                                this->pending[day] = minutes;
                                this->rerender();
                            });
    });
    week_editor->set_on_copy([this](int day, bool weekend) {
        klog::debug("tab", "play timer: day {} copied to the {} ({} min)", day, weekend ? "weekend" : "weekdays", (int)this->pending[day]);
        for (int d = 0; d < 7; d++)
            if ((d == 0 || d == 6) == weekend) this->pending[d] = this->pending[day];
        this->rerender();
    });
    week_editor->set_on_focus([this](int day) { this->show_played_key(day); });
    week_editor->set_on_mode([this](bool editing) {
        klog::verbose("tab", "play timer: week editor {}", editing ? "editing" : "idle");
        keys_idle->setVisibility(editing ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
        keys_edit->setVisibility(editing ? aurore::Visibility::VISIBLE : aurore::Visibility::GONE);
    });
    // The footer has no room for a sixth hint while a day is edited (+ Save,
    // the bell, language and theme, B, A): Ⓧ still reads the console again
    // (it does every 5 s anyway), out of sight; on the week it opens the
    // day's picker, which the keys under the week say.
    this->registerAction("playguard/hints/refresh"_i18n, aurore::BUTTON_X, [this](aurore::View*) {
        this->refresh();
        return true;
    }, true);
    save_button->registerClickAction([this](aurore::View*) {
        klog::debug("tab", "play timer: Save pressed");
        this->save();
        return true;
    });
    discard_button->registerClickAction([this](aurore::View*) {
        klog::debug("tab", "play timer: Discard pressed");
        this->discard();
        return true;
    });

    // The chips.
    profile_chip->registerClickAction([](aurore::View*) {
        klog::debug("tab", "play timer: profiles screen opened ({} saved)", profiles::count());
        aurore::Application::pushActivity(new ProfilesActivity());
        return true;
    });
    uniform_chip->registerClickAction([this](aurore::View*) {
        klog::debug("tab", "play timer: uniform limit chip pressed");
        if (ui::refuse_read_only()) return true;
        pt_flow::choose_uniform_limit(this->pt, this->refresher());
        return true;
    });
    bed_chip->registerClickAction([this](aurore::View*) {
        klog::debug("tab", "play timer: bedtime chip pressed");
        pt_flow::choose_bedtime(this->pt, this->refresher());
        return true;
    });
    time_up_chip->registerClickAction([this](aurore::View*) {
        klog::debug("tab", "play timer: time-up chip pressed");
        pt_flow::choose_time_up(this->pt, this->refresher());
        return true;
    });
    // The network clock's state, next to the bedtime: the limit counts on it.
    clock_chip->registerClickAction([](aurore::View*) {
        klog::debug("tab", "play timer: clock screen opened (from the chip)");
        ClockTab::open_screen();
        return true;
    });
    remove_cell->registerClickAction([this](aurore::View*) {
        klog::debug("tab", "play timer: remove-limit pressed");
        if (!ui::refuse_read_only()) this->remove_limit();
        return true;
    });

    fw_note->setSingleLine(false);
    bedtime_note->setSingleLine(false);
    limit_note->setSingleLine(false);
    // The "time's up" alarm is a switch of Advanced.
    this->mark(advanced.getView(), { "alarm_off" });
    this->enable_auto_refresh(5000);

    // Extra time and no more play today are Today's: a line to it.
    ui::set_detail(today, ui::opens("playguard/tabs/dashboard"_i18n));
    today->registerClickAction([](aurore::View* view) {
        klog::debug("tab", "play timer: went to Today");
        ui::go_to_tab(view, ui::tab::dashboard);
        return true;
    });
    // The network clock decides whether the limit counts right: its screen
    // (ClockTab), with the count of what the bell says is to do about it.
    this->mark(clock_cell.getView(), { "clock" });
    clock_cell->setDetailText(ui::opens());
    clock_cell->registerClickAction([](aurore::View*) {
        klog::debug("tab", "play timer: clock screen opened (from the row)");
        ClockTab::open_screen();
        return true;
    });
    // Every day's limit at 0 (action/console_lock), the previous ones back
    // when it is turned off.
    this->mark(console_lock_cell.getView(), { "console_lock_long" });
    console_lock_note->setSingleLine(false);
    console_lock_cell->registerClickAction([this](aurore::View*) {
        if (ui::refuse_read_only()) return true;
        PtState fresh;   // read again: the tab's is up to 5 s old
        pctl_play_timer_query(&fresh);
        klog::info("tab", "play timer: console lock {} -> {} asked (firmware supported {})", console_lock::active(), !console_lock::active(),
                   fresh.fw_supported);
        if (!fresh.fw_supported) {
            klog::warn("tab", "play timer: console lock refused, firmware not supported");
            ui::error("", NXM_RC_FW_UNSUPPORTED);
            return true;
        }
        PctlStatus s;
        pctl_status_fetch(&s);
        if (!(s.pin_length_ok && s.pin_length > 0)) {   // nothing gates play without a PIN
            klog::info("tab", "play timer: console lock refused, no PIN set");
            ui::info("playguard/console_lock/needs_pin"_i18n);
            return true;
        }
        console_lock::set(!console_lock::active(), fresh, this->refresher());
        return true;
    });
    ui::set_detail(split, ui::opens());
    split->registerClickAction([](aurore::View*) {
        klog::debug("tab", "play timer: week split opened");
        if (ui::refuse_read_only()) return true;
        aurore::Application::pushActivity(PlayTimerPerDayActivity::week_split());
        return true;
    });
    week_budget->registerClickAction([](aurore::View*) {
        klog::debug("tab", "play timer: week budget screen opened");
        if (ui::refuse_read_only()) return true;
        aurore::Application::pushActivity(new WeekBudgetActivity());
        return true;
    });
    bedtime_reset->registerClickAction([this](aurore::View*) {
        klog::debug("tab", "play timer: bedtime end chooser opened");
        pt_flow::choose_bedtime_end(this->pt, this->refresher());
        return true;
    });

    // The extra-time settings: PlayGuard's own, kept with the actions they shape.
    ui::guard_switch(extra_auto);
    extra_amounts->registerClickAction([this](aurore::View*) {
        if (ui::refuse_read_only()) return true;
        std::vector<std::string> labels;
        for (const auto& set : config::EXTRA_SETS) labels.push_back(amounts_text(set));
        ui::pick("playguard/tools/extra_amounts"_i18n, labels, extra_set_index(config::get().extra_amounts), [this](int i) {
            klog::info("tab", "play timer: extra amounts set {} -> {}", extra_set_index(config::get().extra_amounts), i);
            config::get().extra_amounts.assign(std::begin(config::EXTRA_SETS[i]), std::end(config::EXTRA_SETS[i]));
            ui::save_config();
            this->refresh();
        });
        return true;
    });
    extra_auto->init("playguard/tools/extra_auto"_i18n, config::get().extra_auto_restore, [](bool on) {
        klog::info("tab", "play timer: extra time auto restore {} -> {}", config::get().extra_auto_restore, on);
        config::get().extra_auto_restore = on;
        ui::save_config();
    });
    breaks_cell->registerClickAction([](aurore::View*) {
        klog::debug("tab", "play timer: breaks screen opened");
        aurore::Application::pushActivity(new PlayTimerBreaksActivity());
        return true;
    });
    ui::set_detail(advanced, ui::opens());
    advanced->registerClickAction([](aurore::View*) {
        klog::debug("tab", "play timer: advanced screen opened");
        aurore::Application::pushActivity(new PlayTimerAdvancedActivity());
        return true;
    });
}

void PlayTimerTab::refresh()
{
    // The changes not saved yet stay over a new read, as in the per-day editor.
    const bool keep = this->changes();
    klog::verbose("tab", "play timer: refresh (unsaved changes kept {})", keep);
    perf::Timed timed("Play timer refresh");   // the diagnostic report's timings
    // The time of day, for every helper below (the state, the week chart,
    // the outside watch, the timer health), read once, as on Today.
    ui::SameTime same_time;

    pctl_play_timer_query(&this->pt);
    ui::note_unlocked(this->pt.temporary_unlocked_valid, this->pt.temporary_unlocked);
    // Paused for the parent here: the timer as it is for the child.
    session_pause::shown_as_locked(nullptr, &this->pt);
    state_header->show(this->pt);
    outside_watch::observe(this->pt);

    const bool fw_ok    = this->pt.fw_supported;
    if (klog::enabled(session_log::DEBUG))   // the week is only formatted when the line is written
        klog::debug("tab", "play timer: console read (valid {}, firmware ok {}, enabled {}, limits {}, bedtime {})", this->pt.valid, fw_ok,
                    this->pt.enabled, this->pt.valid ? week_minutes(this->pt.day_min) : std::string("n/a"), this->pt.bedtime_valid);
    const bool writable = fw_ok && !app::read_only();

    ui::set_visible(fw_note.getView(), !fw_ok);
    for (aurore::View* v : { (aurore::View*)limit_header.getView(), (aurore::View*)split.getView(), (aurore::View*)week_budget.getView(),
                           (aurore::View*)today.getView(), (aurore::View*)limit_note.getView(),
                           (aurore::View*)lock_header.getView(), (aurore::View*)console_lock_cell.getView(),
                           (aurore::View*)console_lock_note.getView() })
        ui::set_visible(v, fw_ok);
    // When the time is up: only with something set (pt_configured), the
    // only time the choice means anything.
    ui::set_visible(time_up_chip.getView(), fw_ok && this->pt.valid && pt_configured(this->pt.block));
    const int wd = ui::today_weekday();
    // Read-only: the actions that write stay in sight, greyed (A says why).
    for (aurore::DetailCell* c : { (aurore::DetailCell*)split.getView(), (aurore::DetailCell*)week_budget.getView(), (aurore::DetailCell*)console_lock_cell.getView(),
                                 (aurore::DetailCell*)bedtime_reset.getView(),
                                 (aurore::DetailCell*)extra_amounts.getView(), (aurore::DetailCell*)extra_auto.getView() })
        ui::show_writable(c, writable);
    const bool locked = console_lock::active();
    ui::set_detail(console_lock_cell, locked ? "playguard/common/on"_i18n : "playguard/common/off"_i18n);
    console_lock_cell->detail->setThemeColor("textColor", locked ? "cadran/amber" : "cadran/text2");
    ui::set_text(console_lock_note, locked ? "playguard/console_lock/note_on"_i18n : "playguard/console_lock/note_off"_i18n);
    for (aurore::View* v : { (aurore::View*)bedtime_header.getView(), (aurore::View*)bedtime_reset.getView(),
                           (aurore::View*)bedtime_note.getView() })
        ui::set_visible(v, fw_ok);
    // The pauses are a setting of the agent's rules.json: the line shows what is set.
    const break_logic::Settings pauses = breaks_flow::load();
    ui::set_detail(breaks_cell, pauses.enabled ? aurore::getStr("playguard/breaks/summary", ui::fmt_played(pauses.interval_min),
                                                              ui::fmt_played(pauses.pause_min))
                                              : "playguard/common/off"_i18n);
    for (aurore::View* v : { (aurore::View*)breaks_header.getView(), (aurore::View*)breaks_cell.getView(),
                           (aurore::View*)extra_header.getView(), (aurore::View*)extra_amounts.getView(),
                           (aurore::View*)extra_auto.getView(), (aurore::View*)advanced.getView(),
                           (aurore::View*)remove_cell.getView() })
        ui::set_visible(v, fw_ok);
    ui::show_writable(remove_cell, writable, "cadran/coral", "cadran/text2");
    const auto& cfg = config::get();
    ui::set_detail(extra_amounts, amounts_text(config::EXTRA_SETS[extra_set_index(cfg.extra_amounts)]));
    extra_auto->setOn(cfg.extra_auto_restore, false);

    // When play is allowed again after bedtime, every day, once the console's
    // answer confirms where the bedtime is (pt_logic::bedtime_layout_ok);
    // else what the console reports for today.
    const std::string na = "cadran/common/unavailable"_i18n;
    PtBedtime same;
    if (pt_logic::bedtime_layout_ok(this->pt, wd)) {
        const bool uniform = pt_logic::bedtime_uniform(this->pt, &same);
        ui::set_detail(bedtime_reset, uniform && same.on ? date::hh_mm(same.end_hour, same.end_minute)
                                      : uniform ? "—" : "playguard/play_timer/bedtime_varies"_i18n);
    } else {
        ui::set_detail(bedtime_reset, this->pt.bedtime_reset_valid
            ? date::hh_mm(this->pt.bedtime_reset_hour, this->pt.bedtime_reset_minute) : na);
    }

    // While a weekly budget applies the console holds the week it lowered:
    // the editor shows and saves the week the parent set (rules.json's).
    const week_budget_flow::Status budget = week_budget_flow::status(this->pt);
    this->budget_on = budget.rules_on && budget.budget_min > 0;
    klog::debug("tab", "play timer: weekly budget {} min (rules on {})", (int)budget.budget_min, budget.rules_on);
    for (int d = 0; d < 7; d++)
        this->base[d] = this->budget_on ? (budget.nominal[d] >= 1440 ? PT_DAY_NOLIMIT : budget.nominal[d]) : this->pt.day_min[d];
    ui::set_detail(week_budget, budget.budget_min > 0 ? ui::fmt_played(budget.budget_min) : "playguard/common/off"_i18n);

    this->list.sync();
    if (this->pt.valid && !keep)
        for (int d = 0; d < 7; d++) this->pending[d] = this->base[d];
    ui::set_visible(top.getView(), this->pt.fw_supported);
    if (!this->pt.fw_supported) cadran::set_pill("playguard/play_timer/fw_too_old_short"_i18n, "alert", cadran::Tone::WARN);
    else if (!this->pt.valid || !pt_configured(this->pt.block)) cadran::set_pill("playguard/cadran/pill/timer_none"_i18n, "timer");
    else if (this->pt.enabled_valid && this->pt.enabled) cadran::set_pill("playguard/cadran/pill/timer_on"_i18n, "timer");
    else cadran::set_pill("playguard/cadran/pill/timer_off"_i18n, "pause", cadran::Tone::WARN);
    this->rerender();
    if (this->play_listener < 0) this->play_listener = play_data::listen([this]() { this->show_played(); });
    this->show_played();
}

bool PlayTimerTab::changes() const
{
    if (!this->pt.valid) return false;
    for (int d = 0; d < 7; d++)
        if (this->pending[d] != this->base[d]) return true;
    return false;
}

void PlayTimerTab::save()
{
    if (!this->pt.valid) {
        klog::warn("tab", "play timer: save impossible, the console's timer could not be read");
        ui::notify("playguard/play_timer/perday/unavailable"_i18n);
        return;
    }
    if (!this->changes()) {
        klog::debug("tab", "play timer: save with no change");
        ui::notify("playguard/play_timer/perday/no_changes"_i18n);
        return;
    }
    if (ui::refuse_read_only()) {
        klog::info("tab", "play timer: save refused (read-only)");
        return;
    }
    klog::info("tab", "play timer: week save asked [{}] -> [{}] (budget {})", week_minutes(this->base), week_minutes(this->pending), this->budget_on);
    // As the per-day editor: no question unless the timer is counting down
    // (then the one dialog explains the temporary unlock).
    std::array<uint16_t, 7> snapshot;
    for (int d = 0; d < 7; d++) snapshot[d] = this->pending[d];
    // A weekly budget applies: the week is the nominal one, the console
    // gets what the budget holds for it (action/week_budget_flow).
    if (this->budget_on) {
        week_budget_flow::save_week(this->pt, snapshot.data(), this->refresher());
        return;
    }
    pt_flow::confirm_write("", "playguard/play_timer/confirm_set"_i18n, [this, snapshot](bool did_unlock) {
        Result rc = pt_flow::write_days(snapshot.data(), "per_day");
        if (R_FAILED(rc)) klog::error("tab", "play timer: week write failed, rc 0x{:x} (unlocked for it: {})", (unsigned)rc, did_unlock);
        else klog::info("tab", "play timer: week written [{}] (unlocked for it: {})", week_minutes(snapshot.data()), did_unlock);
        pt_flow::finish_write(rc, did_unlock, "playguard/play_timer/written_days"_i18n,
                              "playguard/play_timer/write_err"_i18n, this->refresher());
    }, snapshot.data(), false, "playguard/cadran/week/save_title"_i18n);
}

void PlayTimerTab::discard()
{
    if (!this->changes()) {
        klog::debug("tab", "play timer: discard with nothing to discard");
        ui::notify("playguard/play_timer/perday/nothing_to_discard"_i18n);
        return;
    }
    ui::confirm("playguard/play_timer/perday/discard_body"_i18n, "playguard/play_timer/perday/discard_confirm"_i18n, [this]() {
        klog::info("tab", "play timer: unsaved changes discarded [{}] -> [{}]", week_minutes(this->pending), week_minutes(this->base));
        for (int d = 0; d < 7; d++) this->pending[d] = this->base[d];
        this->rerender();
    }, nullptr, true);
}

PlayTimerTab::~PlayTimerTab()
{
    play_data::unlisten(this->play_listener);
}

void PlayTimerTab::show_played()
{
    // Every account's play, the last seven days (today's included), on their
    // weekdays: what the week's limits held, as Activity counts it.
    const auto stats = play_data::latest("");
    uint32_t minutes[7] = {};
    const bool ok = stats && stats->windows_ok;
    if (ok)
        for (int k = 0; k < 7; k++) {
            uint64_t s = 0;
            for (uint32_t g = 0; g < stats->count; g++) s += stats->games[g].day_s[k];
            if (stats->day_wday[k] < 7) minutes[stats->day_wday[k]] = (uint32_t)(s / 60);
        }
    for (int d = 0; d < 7; d++) this->played_min[d] = minutes[d];
    this->played_ok = ok;
    klog::verbose("tab", "play timer: played minutes per weekday {} {} {} {} {} {} {} (ok {})", minutes[0], minutes[1], minutes[2], minutes[3],
                  minutes[4], minutes[5], minutes[6], ok);
    this->week_editor->show_played(minutes, ok);
    this->show_played_key(this->week_editor->focused_day());
    if (!play_data::fresh("", std::chrono::minutes(5)) && !play_data::busy("")) play_data::fetch(nullptr);
}

void PlayTimerTab::show_played_key(int day)
{
    // A day focused: its figures (played, against the limit shown); else
    // what the bars' fill is.
    // No day with a limit: nothing is filled, no key.
    bool limits = false;
    for (int d = 0; d < 7; d++) limits = limits || this->pending[d] != PT_DAY_NOLIMIT;
    ui::set_visible(played_key.getView(), this->played_ok && (limits || day >= 0));
    // A day played past its limit: its bar in coral, said by the key.
    bool over = false;
    for (int d = 0; d < 7; d++)
        over = over || (this->pending[d] != PT_DAY_NOLIMIT && this->pending[d] > 0 && this->played_min[d] >= this->pending[d]);
    ui::set_visible(over_key.getView(), this->played_ok && over && day < 0);
    if (!this->played_ok) return;
    std::string text = "playguard/cadran/week/played_key"_i18n;
    if (day >= 0 && day < 7) {
        const std::string played = ui::fmt_played((uint16_t)std::min<uint32_t>(this->played_min[day], 24 * 60));
        // A day after today: what was played on it last week, said so.
        const std::string name = CadranWeekView::last_week(day)
                                     ? aurore::getStr("playguard/cadran/week/last_week_day", ui::day_name(day))
                                     : ui::day_name(day);
        text = this->pending[day] == PT_DAY_NOLIMIT
                   ? aurore::getStr("playguard/cadran/week/played_day_free", name, played)
                   : aurore::getStr("playguard/cadran/week/played_day", name, played, ui::fmt_played(this->pending[day]));
    }
    ui::set_text(played_text, text);
}

void PlayTimerTab::rerender()
{
    const PtState& timer = this->pt;
    cadran::kit::set_kicker(kicker, "playguard/play_timer/week_title"_i18n);
    summary->setText(timer.valid ? summary_of(this->pending) : "cadran/common/unavailable"_i18n);
    if (timer.valid) week_editor->show(this->pending, this->base);

    // The profile these limits are, else the one the console's are or how
    // many are saved.
    const std::string profile = timer.valid ? profiles::match(this->pending) : "";
    const std::string current = timer.valid ? profiles::match(timer.day_min) : "";
    const size_t count = current.empty() ? profiles::count() : 0;
    const std::string saved = !current.empty() ? current
                              : count == 1 ? "playguard/play_timer/profiles_count_one"_i18n
                              : count ? aurore::getStr("playguard/play_timer/profiles_count", (int)count) : "";
    if (!profile.empty()) profile_name->setText(aurore::getStr("playguard/cadran/week/profile", profile));
    else if (!saved.empty() && !this->changes()) profile_name->setText("playguard/play_timer/profiles"_i18n + " · " + saved);
    else profile_name->setText("playguard/play_timer/profiles"_i18n);

    // The changes not saved yet: how many, the first one.
    int changed = 0, first = -1;
    for (int i = 0; i < 7; i++) {   // from the week's first day
        const int d = week_start::day_at(i, ui::week_first());
        if (timer.valid && this->pending[d] != this->base[d]) {
            changed++;
            if (first < 0) first = d;
        }
    }
    klog::verbose("tab", "play timer: rerender, {} unsaved day(s), profile '{}'", changed, profile);
    if (changed) {
        pending_text->setText((changed == 1 ? "playguard/play_timer/perday/unsaved_count_one"_i18n : aurore::getStr("playguard/play_timer/perday/unsaved_count", changed)) + " · " +
                              aurore::getStr("playguard/cadran/week/first_change",
                                           ui::day_short(first),
                                           limit_text(this->base[first]), limit_text(this->pending[first])));
        pending_text->setThemeColor("textColor", "cadran/amber");
    } else {
        // A bonus planned raises its day for now: said, so that day's bar is
        // understood. Nothing waiting and no bonus: no line.
        const std::string bonus = pt_flow::bonus_text();
        pending_text->setText(bonus);
        pending_text->setThemeColor("textColor", "cadran/text3");
    }
    ui::set_visible(this->getView("pt_pending_row"), changed > 0 || !pt_flow::bonus_text().empty());
    this->show_played_key(this->week_editor->focused_day());   // a day over its limit may no longer be
    pending_dot->setVisibility(changed ? aurore::Visibility::VISIBLE : aurore::Visibility::GONE);
    // The buttons go with the changes; the focus they had to the week.
    aurore::View* focus = aurore::Application::getCurrentFocus();
    if (!changed && (focus == save_button.getView() || focus == discard_button.getView()))
        aurore::Application::giveFocus(week_editor.getView());
    ui::set_visible(save_button.getView(), changed > 0);
    ui::set_visible(discard_button.getView(), changed > 0);
    // + saves from anywhere on the tab while there is something to save.
    if (changed && !this->save_action) {
        this->save_action = this->registerAction("", aurore::BUTTON_START, [this](aurore::View*) {
            this->save();
            return true;
        });
    } else if (!changed && this->save_action) {
        this->unregisterAction(this->save_action);
        this->save_action = 0;
    }
    if (changed) this->updateActionHint(aurore::BUTTON_START, aurore::getStr("playguard/play_timer/perday/save_hint", changed));
    aurore::Application::getGlobalHintsUpdateEvent()->fire();

    // Bedtime: the time and when play is allowed again, every day.
    PtBedtime same;
    std::string start = "—", end;
    if (pt_logic::bedtime_layout_ok(timer, ui::today_weekday())) {
        if (!pt_logic::bedtime_uniform(timer, &same)) start = pt_flow::bedtime_days_text(timer);
        else if (!same.on) start = "playguard/common/off"_i18n;
        else {
            start = date::hh_mm(same.hour, same.minute);
            end = date::hh_mm(same.end_hour, same.end_minute);
        }
    } else if (timer.bedtime_valid) {
        start = timer.bedtime_enabled ? date::hh_mm(timer.bedtime_hour, timer.bedtime_minute) : "playguard/common/off"_i18n;
    }
    // Each day's under the week, when they differ.
    std::string beds[7];
    if (pt_logic::bedtime_layout_ok(timer, ui::today_weekday()) && timer.valid && !pt_logic::bedtime_uniform(timer, nullptr))
        for (int d = 0; d < 7; d++) beds[d] = timer.bed[d].on ? date::hh_mm(timer.bed[d].hour, timer.bed[d].minute) : "—";
    week_editor->show_bedtimes(beds);
    bed_value->setText(start);
    bed_end->setText(end);
    bed_arrow->setVisibility(end.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
    bed_end->setVisibility(end.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
    time_up_value->setText(pt_flow::time_up_text(timer));
    bool network_ok = false;
    const bool clock_known = R_SUCCEEDED(time_network_accuracy(&network_ok));
    clock_chip_value->setText(!clock_known ? "cadran/common/unavailable"_i18n
                              : network_ok ? "playguard/dashboard/clock_ok"_i18n : "playguard/dashboard/clock_bad"_i18n);
    clock_chip_value->setThemeColor("textColor", !clock_known ? "cadran/text3" : network_ok ? "cadran/teal" : "cadran/amber");
}

void PlayTimerTab::remove_limit()
{
    klog::info("tab", "play timer: limit removal asked");
    pt_flow::confirm_write("playguard/play_timer/remove_body"_i18n, "playguard/play_timer/remove_confirm"_i18n,
                           [this](bool did_unlock) {
                               Result rc = pt_flow::clear_days("remove");
                               if (R_FAILED(rc)) klog::error("tab", "play timer: limit removal failed, rc 0x{:x}", (unsigned)rc);
                               else klog::info("tab", "play timer: limit removed (unlocked for it: {})", did_unlock);
                               pt_flow::finish_write(rc, did_unlock, "playguard/play_timer/removed"_i18n,
                                                     "playguard/play_timer/remove_err"_i18n,
                                                     this->refresher());
                           }, nullptr, true);
}

aurore::View* PlayTimerTab::create()
{
    return new PlayTimerTab();
}
