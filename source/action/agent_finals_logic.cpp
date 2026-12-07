// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/agent_finals_logic.hpp"

#include "sync/agent_ipc.h"

namespace agent_finals_logic
{

Next after_push(uint32_t rc)
{
    if (rc == 0) return Next::Done;
    // What the agent refuses for good: the same document would be refused again.
    if (rc == AGENT_RC_TOO_LARGE || rc == AGENT_RC_BAD_INPUT || rc == AGENT_RC_UNKNOWN_CMD) return Next::Drop;
    return Next::Wait;
}

}   // namespace agent_finals_logic
