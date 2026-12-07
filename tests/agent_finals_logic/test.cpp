// Host tests for source/action/agent_finals_logic.cpp: what becomes of a
// finished day after the agent's answer.
#include "check.h"

#include "action/agent_finals_logic.hpp"
#include "sync/agent_ipc.h"

using agent_finals_logic::Next;
using agent_finals_logic::after_push;

int main()
{
    CHECK(after_push(0) == Next::Done);
    // Refused for good: dropped, so one bad document does not block the others.
    CHECK(after_push(AGENT_RC_TOO_LARGE) == Next::Drop);
    CHECK(after_push(AGENT_RC_BAD_INPUT) == Next::Drop);
    CHECK(after_push(AGENT_RC_UNKNOWN_CMD) == Next::Drop);
    // Anything that can pass keeps the day: no room, no session, a protocol
    // error, a failed call (the agent restarting).
    CHECK(after_push(AGENT_RC_FULL) == Next::Wait);
    CHECK(after_push(AGENT_RC_NO_SESSION) == Next::Wait);
    CHECK(after_push(AGENT_RC_PROTOCOL) == Next::Wait);
    CHECK(after_push(0xF601) == Next::Wait);   // a service call that failed
    return CHECK_DONE("agent_finals_logic tests passed");
}
