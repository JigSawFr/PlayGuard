// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/pt_log_flow.hpp"

#include <atomic>
#include <format>
#include <aurore.hpp>

#include "app.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/pctl_ops_c.hpp"
#include "util/pt_log.hpp"

namespace pt_log_flow
{

namespace
{
constexpr int PERIOD_MS = 30000;

aurore::RepeatingTimer* s_timer = nullptr;   // made at the first start: Aurore must be up
bool s_running = false;
pt_log::Previous s_prev;
std::atomic<bool> s_warned{ false };   // one log line when the SD card refuses, not one every 30 s
pt_log::Spent s_spent;   // the last reading's 1952 and clock, to see time that did not count

// A line now. `event`: why, when it is not the 30 s tick.
void record(std::string event = "")
{
    u64 posix = 0;
    LocalTime l {};
    const bool local = time_local_now(&posix, &l);
    const std::string stamp = local ? std::format("{:04d}-{:02d}-{:02d} {:02d}:{:02d}:{:02d}", (int)l.year,
                                                  (int)l.month, (int)l.day, (int)l.hour, (int)l.minute, (int)l.second)
                                    : std::string("?");
    PtSample s;
    pctl_play_timer_sample(&s);
    const std::string idle = pt_log::not_counted(&s_spent, posix, s);
    if (!idle.empty()) event = event.empty() ? idle : event + "; " + idle;
    // Read here, written off the UI thread (with the other SD-card writes, in order).
    const std::string line = pt_log::row(stamp, posix, s, &s_prev, event);
    ui::append_later("pt_log", "pt_log", [line]() {
        std::string error;
        if (pt_log::append(line, &error)) s_warned = false;
        else if (!s_warned.exchange(true)) aurore::Logger::warning("pt_log: {}", error);
    });
}

void start()
{
    if (s_running) return;
    s_prev = {};   // the first line of a run carries both hex columns
    s_spent = {};
    s_running = true;
    record("recording started");
    if (!s_timer) {
        s_timer = new aurore::RepeatingTimer();
        s_timer->setPeriod(PERIOD_MS);
        s_timer->setCallback([]() { record(); });
    }
    s_timer->start();
}
}   // namespace

void apply()
{
    if (app::dev_mode() && config::get().pt_log) start();
    else stop();
}

void stop()
{
    if (!s_running) return;
    if (s_timer) s_timer->stop();
    s_running = false;
}

void note(const std::string& event)
{
    if (!s_running) return;
    // On the main thread, after the change that called this has returned.
    aurore::sync([event]() {
        if (s_running) record(event);
    });
}

}   // namespace pt_log_flow
