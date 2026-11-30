// export_flow — "Export" of the Activity tab and the History screen: the
// format asked (the one chosen last selected, and remembered), then a table
// saved to exports/ (util/table_export.hpp), encoded and written off the UI
// thread; a toast says where, a dialog why not.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <string>

#include "util/activity_archive.hpp"
#include "util/table_export.hpp"

namespace export_flow
{

// `make` builds the table once a format is picked (UI thread); it is saved
// as exports/<stem>_<date and time>.<ext>. `what` (a string literal) names
// the write in the log.
void choose(const char* what, const std::string& stem, std::function<table_export::Table()> make);

// "Journal par jour": the day-by-day history kept on the SD card
// (util/activity_archive), the format asked, then every row of the archive
// saved to exports/ as journal_<date and time>.<ext>. CSV and JSON are the
// activity-daily format (what an import reads back), XLSX and PDF a table
// with `text`'s headers. The archive is read off the UI thread; `none` is
// the toast when it holds no day yet.
void choose_journal(const activity_archive::JournalText& text, const std::string& none);

}   // namespace export_flow
