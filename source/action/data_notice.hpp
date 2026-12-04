// data_notice — tells the parent, once, that PlayGuard found one of its own
// files damaged: config.json (the settings were reset, the file kept as
// config.json.bad), history.json (a new history started, the old one kept as
// history.json.bad), or a recovery report it could not read. Each one is an
// entry of the notification bell (action/notices), a toast at start-up points
// to it; a reset of the settings is also recorded in the change history.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>

#include "util/config.hpp"
#include "util/history.hpp"

namespace data_notice
{

// rescue::take() found a report it cannot read (it is removed all the same).
void rescue_unreadable();
// history::append() put a damaged history.json aside: told at start-up, or
// at once when that is past.
void history_put_aside();

// What the start-up found in the files, read off the UI thread (scan) and
// shown on it (at_start).
struct Scan
{
    config::Loaded cfg     = config::Loaded::Missing;
    history::Damage hist   = history::Damage::None;
    size_t          entries = 0;   // the history's, counted by the same reading
    bool            newer_config = false, newer_state = false, newer_history = false, newer_forwarders = false;
};

// MainActivity, once per start, on a task of its own (it reads the SD card):
// puts a damaged history aside now (history::check) and reads the "written by
// a newer PlayGuard" marks. Touches no screen and no notice.
Scan scan();

// MainActivity, once per start, on the UI thread: shows what `scanned` says, if
// anything.
void at_start(const Scan& scanned);

}   // namespace data_notice
