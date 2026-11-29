// sync_conf_edit — a change of a setting of sync.conf made from a screen of
// Console › Remote access (the link's screen and "Published data"): the PIN
// check of a console change, then the save off the UI thread, then the link
// (and the agent) read the file again.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>

#include <aurore/cadran/ui/guarded.hpp>

#include "sync/sync_conf.h"

namespace sync_conf_edit
{
// Shows `show(conf)` at once with `next`; what is on screen is `current` when
// the PIN is refused. False when refused (the screen shows `current` again);
// a save that fails says so and shows the file again. `show` runs only while
// `screen` is alive (ui::guarded), possibly more than once: it replaces the
// screen's copy of the settings, then draws them.
bool commit(const SyncConf& current, const SyncConf& next, const ui::Weak& screen,
            std::function<void(const SyncConf&)> show);
}   // namespace sync_conf_edit
