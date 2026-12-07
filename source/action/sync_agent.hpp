// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
// sync_agent — what PlayGuard keeps of its session on the agent sysmodule
// (util/agent_client, pg:agent): the link's state, the finished days waiting
// for room, the calls' results, the session's end. UI thread only.
// sync_flow decides when the agent is joined and what is pushed.
#pragma once

#include <chrono>
#include <deque>
#include <string>
#include <utility>

#include "sync/agent_ipc.h"

namespace sync_agent
{

using Clock = std::chrono::steady_clock;

struct State
{
    bool active = false;    // PlayGuard's session on pg:agent
    bool refused = false;   // the agent runs but speaks another protocol: it keeps the link to itself
    AgentHelloReply hello{};
    AgentStatus status{};
    int fg = -1;            // what the agent was last told (-1: nothing yet)
    Clock::time_point state_at{}, last_probe{}, integration_read{};
    bool hold = false;      // an update of the agent runs
    std::string activity;   // today's activity as the agent holds it
    std::deque<std::pair<std::string, std::string>> finals;   // date, document: waiting for room
};

State& state();

// Called when the session ends (left, or lost): sync_flow drops the orders
// it holds for the agent and starts another generation.
void set_on_leave(void (*fn)());

// A pg:agent call's result: false when it failed. A session that went away
// (the agent stopped) is dropped; the next probe hands the link to PlayGuard.
bool ok(Result rc, const char* what);
// A finished day, kept until the agent has room (the oldest are dropped).
void add_final(const std::string& date, const std::string& doc);
void flush_finals();
// PlayGuard's session on the agent ends.
void leave();
void lost();
// What the agent did while PlayGuard was closed, into PlayGuard's records
// and history.
void adopt();

}   // namespace sync_agent
