// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/play_timer_breaks_activity.hpp"

#include <algorithm>
#include <vector>

#include "action/breaks_flow.hpp"
#include "app.hpp"
#include "ui/play_ui.hpp"
#include "util/modules.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace
{
constexpr int INTERVALS[] = { 0, 30, 45, 60, 90 };   // 0: the pauses off
constexpr int PAUSES[] = { 5, 10, 15 };

// The index of `value` among `values` (taken as they are listed), else the
// "Other…" row after them.
template <size_t N>
int index_of(const int (&values)[N], int value)
{
    for (size_t i = 0; i < N; i++)
        if (values[i] == value) return static_cast<int>(i);
    return static_cast<int>(N);
}
}   // namespace

void PlayTimerBreaksActivity::onContentAvailable()
{
    note->setSingleLine(false);
    state->setSingleLine(false);
    interval->registerClickAction([this](aurore::View*) {
        if (!ui::refuse_read_only()) this->pick_interval();
        return true;
    });
    pause->registerClickAction([this](aurore::View*) {
        if (!ui::refuse_read_only()) this->pick_pause();
        return true;
    });
    this->refresh();
}

void PlayTimerBreaksActivity::refresh()
{
    pctl_play_timer_query(&this->pt);
    // Read from the file each time: the agent may have rewritten it since.
    const break_logic::Settings s = breaks_flow::load();
    ui::set_detail(interval, s.enabled ? ui::fmt_played(s.interval_min) : "playguard/common/off"_i18n);
    ui::set_detail(pause, s.enabled ? ui::fmt_played(s.pause_min) : "—");
    const bool writable = !app::read_only();
    ui::show_writable(interval, writable);
    ui::show_writable(pause, writable && s.enabled);

    // What keeps the pauses from working, most to least obvious.
    std::string why;
    if (!this->pt.fw_supported) {
        why = "playguard/play_timer/fw_too_old"_i18n;
    } else if (s.enabled) {
        switch (breaks_flow::blocked_now(this->pt)) {
            case break_logic::Block::SuspendMode: why = "playguard/breaks/blocked_suspend"_i18n; break;
            case break_logic::Block::AlarmOff: why = "playguard/breaks/blocked_alarm"_i18n; break;
            case break_logic::Block::None: break;
        }
        // The agent applies them (PlayGuard does not run while the console is played).
        if (why.empty() && !modules::state(paths::sd_root(), modules::get(modules::Id::Agent)).installed)
            why = "playguard/breaks/blocked_agent"_i18n;
    }
    ui::set_visible(state.getView(), !why.empty());
    ui::set_text(state, why);
    state->setThemeColor("textColor", "cadran/amber");
}

void PlayTimerBreaksActivity::apply(break_logic::OrderResult (*change)(break_logic::Settings&, int), int minutes)
{
    pctl_play_timer_query(&this->pt);
    break_logic::Settings s = breaks_flow::load();
    if (change(s, minutes) != break_logic::OrderResult::Applied) {
        ui::notify("playguard/breaks/range"_i18n);
        return;
    }
    switch (breaks_flow::set(s, this->pt)) {
        case breaks_flow::Result::Written: break;
        case breaks_flow::Result::NoWeek: ui::error("playguard/breaks/no_week"_i18n); break;
        case breaks_flow::Result::Newer: ui::error("playguard/breaks/newer"_i18n); break;
        case breaks_flow::Result::NotWritten: ui::error("playguard/breaks/write_err"_i18n); break;
    }
    this->refresh();
}

void PlayTimerBreaksActivity::pick_interval()
{
    const break_logic::Settings s = breaks_flow::load();
    std::vector<std::string> options;
    for (int v : INTERVALS) options.push_back(v == 0 ? "playguard/common/off"_i18n : ui::fmt_played(v));
    options.push_back("playguard/breaks/other"_i18n);
    const int current = s.enabled ? index_of(INTERVALS, s.interval_min) : 0;
    ui::pick("playguard/breaks/interval"_i18n, options, current, [this, s](int i) {
        if (i < static_cast<int>(std::size(INTERVALS))) {
            this->apply(break_logic::apply_interval, INTERVALS[i]);
            return;
        }
        ui::prompt_minutes("playguard/breaks/interval"_i18n, s.enabled ? s.interval_min : 30,
                           [this](uint16_t v) { this->apply(break_logic::apply_interval, v); });
    });
}

void PlayTimerBreaksActivity::pick_pause()
{
    const break_logic::Settings s = breaks_flow::load();
    if (!s.enabled) return;
    std::vector<std::string> options;
    for (int v : PAUSES) options.push_back(ui::fmt_played(v));
    options.push_back("playguard/breaks/other"_i18n);
    ui::pick("playguard/breaks/pause"_i18n, options, index_of(PAUSES, s.pause_min), [this, s](int i) {
        if (i < static_cast<int>(std::size(PAUSES))) {
            this->apply(break_logic::apply_pause, PAUSES[i]);
            return;
        }
        ui::prompt_minutes("playguard/breaks/pause"_i18n, s.pause_min, [this](uint16_t v) { this->apply(break_logic::apply_pause, v); });
    });
}
