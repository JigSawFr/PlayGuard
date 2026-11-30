// activity_import — "Import" of the Activity tab: a file of the activity-daily
// format (util/activity_log.hpp) from the import folder of the SD card, or the
// archive of the other system (sysMMC / emuMMC), read off the UI thread, shown
// as a preview (rows, period, games, what is skipped and what overlaps), then
// merged into the archive as one batch (util/activity_archive.hpp). The
// batches already made are listed, each taken out in one step. The console's
// own readings win over an import, so an import never changes a limit.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

#include "util/activity_log.hpp"

namespace activity_import
{

// sd:/config/playguard/import: the files the list shows (.json, .csv).
std::string folder();

// The preview text of a read file, in the language shown (a pure function of
// its figures, named for the tests): the lines of the confirmation dialog.
std::string preview_text(size_t rows, size_t skipped, const size_t by_reason[activity_log::SKIP_KINDS], size_t games,
                         const std::string& first, const std::string& last, uint64_t seconds, size_t added,
                         size_t kept, size_t overlap_days);

// The menu: the files of the folder, the other system, the batches made.
void start();

}   // namespace activity_import
