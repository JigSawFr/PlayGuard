// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/sync_agent.hpp"

#include <format>

#include <aurore.hpp>

#include "action/agent_finals_logic.hpp"
#include "action/sync_orders.hpp"
#include "core/local_time.h"
#include "ui/app_hooks.hpp"
#include "ui/play_ui.hpp"
#include "util/agent_client.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/sync_files.hpp"

namespace sync_agent
{

namespace
{
State S;
void (*s_on_leave)() = nullptr;
constexpr size_t AGENT_FINALS_KEEP = 40;
}   // namespace

State& state()
{
    return S;
}

void set_on_leave(void (*fn)())
{
    s_on_leave = fn;
}

// A pg:agent call's result: false when it failed. A session that went away
// (the agent stopped) is dropped; the next probe hands the link to PlayGuard.
bool ok(Result rc, const char* what)
{
    if (R_SUCCEEDED(rc)) {
        klog::verbose("ipc", "{}: ok", what);
        return true;
    }
    aurore::Logger::warning("sync: agent {}: 0x{:08X}", what, (unsigned)rc);
    if (!agent_client::connected()) lost();
    return false;
}

// Finished days wait for room in the agent (it holds a few until published).
void flush_finals()
{
    while (S.active && !S.finals.empty()) {
        const std::string date = S.finals.front().first;
        const Result rc = agent_client::push_final(date, S.finals.front().second);
        if (rc == AGENT_RC_FULL) {
            klog::verbose("ipc", "final {}: the agent has no room yet", date);
            return;
        }
        const bool sent = ok(rc, "final");
        if (!S.active) return;   // gone (the list went with it)
        const agent_finals_logic::Next next = agent_finals_logic::after_push(rc);
        if (next == agent_finals_logic::Next::Wait) {
            // A call that failed: the finished day is kept, tried again at the next tick.
            klog::debug("ipc", "final {} not sent (0x{:08X}): kept for the next try", date, (unsigned)rc);
            return;
        }
        if (!sent) aurore::Logger::warning("sync: final {} refused by the agent (0x{:08X}): dropped", date, (unsigned)rc);
        else klog::debug("ipc", "final {} sent to the agent", date);
        S.finals.pop_front();   // sent, or refused for good (too large): dropped
    }
}

void add_final(const std::string& date, const std::string& doc)
{
    S.finals.push_back({ date, doc });
    // A day kept after a failed call waits for the next tick: not for ever.
    while (S.finals.size() > AGENT_FINALS_KEEP) {
        aurore::Logger::warning("sync: final {} dropped, {} days waiting for the agent", S.finals.front().first, S.finals.size());
        S.finals.pop_front();
    }
    flush_finals();
}

// PlayGuard's session on the agent ends: it reads the console by itself
// again, and answers the orders it handed out "waiting" (they stay on the
// broker).
void leave()
{
    if (!S.active) return;
    agent_client::close();
    S.active = false;
    if (s_on_leave) s_on_leave();
    S.finals.clear();
}

void lost()
{
    if (!S.active) return;
    aurore::Logger::warning("session: the agent went away");
    leave();
    S.last_probe = {};   // the next second: PlayGuard's own session, or the agent again
}

// What the agent did while PlayGuard was closed: its records (extra time
// given, the console lock, a relock pending) and its changes, into the
// history with the time they were made.
void adopt()
{
    // Not when PlayGuard saved after the agent's last change: the agent then
    // reads PlayGuard's (nro_state.txt) at once.
    if (sync_files::agent_records_newer()) {
        AgentRecords r{};
        if (ok(agent_client::records(&r), "records") && r.valid &&
            sync_files::records_into(r.records, config::get())) {
            ui::save_config();
            aurore::Logger::info("sync: the agent's records adopted");
        }
    } else {
        ok(agent_client::reload(), "reload");
    }
    const auto events = sync_files::take_agent_events();
    const TimeRule* rule = time_console_rule();
    for (const auto& ev : events) {
        LocalTime t{};
        std::string when;
        if (rule && rule->to_local(rule->ctx, ev.ts, &t))
            when = std::format("{:04d}-{:02d}-{:02d} {:02d}:{:02d}", (int)t.year, (int)t.month, (int)t.day, (int)t.hour,
                               (int)t.minute);
        sync_orders::import(ev, when);
    }
    // The taken file goes once the history's queue has written the events (the
    // same queue, after them): a stop before that takes them again next time.
    ui::append_later("agent events", "history", []() { sync_files::finish_agent_events(); });
    if (!events.empty()) aurore::Logger::info("sync: {} change(s) of the agent in the history", events.size());
}

}   // namespace sync_agent
