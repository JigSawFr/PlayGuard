// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "core_log_bridge.hpp"

#include "core/core_log.h"
#include "util/klog.hpp"

namespace core_log_bridge
{
namespace
{
// CoreLogLevel and session_log's levels share their numbers (0 error … 4 verbose).
bool enabled(CoreLogLevel level)
{
    return klog::enabled(static_cast<int>(level));
}

void write(CoreLogLevel level, const char* module, const char* line)
{
    static const char LEVELS[] = "EWIDV";
    const int l = static_cast<int>(level);
    klog::emit(l >= 0 && l < 5 ? LEVELS[l] : 'I', module, line);
}
}   // namespace

void install()
{
    core_log_set(&enabled, &write);
}
}   // namespace core_log_bridge
