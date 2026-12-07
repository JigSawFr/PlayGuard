// agent_finals_logic — what to do with a finished day the agent was sent
// (sync_flow's list of finals waiting for room). Plain C++ so the host tests
// can run it (tests/agent_finals_logic).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>

namespace agent_finals_logic
{

enum class Next
{
    Done,   // sent: leave it out of the list and go on to the next
    Wait,   // not now (no room, a call that failed): keep it, try again at the next tick
    Drop,   // the agent will never take it (too large, bad input): forget it
};

// `rc` is the agent's answer to push_final. A failure that can pass (the link,
// no session, no room) keeps the day: it is the only copy of a day that is over.
Next after_push(uint32_t rc);

}   // namespace agent_finals_logic
