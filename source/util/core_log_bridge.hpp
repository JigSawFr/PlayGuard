// The journal for the C service layer (source/core/core_log.h): plugs its two
// callbacks into the kit's klog, so a line of core/*.c reaches the same journal
// and obeys the same level as the app's own.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

namespace core_log_bridge
{
/// Once, early in main(); the lines flow as soon as klog has a sink.
void install();
}   // namespace core_log_bridge
