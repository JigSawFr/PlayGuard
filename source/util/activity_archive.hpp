// activity_archive — PlayGuard's own dated play-time history, kept on the SD
// card in the `activity-daily` format (util/activity_log.hpp), one file per
// year: nand/<system>/activity/<YYYY>.json. The console gives only the last
// seven days, one by one, so each read of the play data adds the six complete
// days before today (today is never kept: it is not over). A later reading
// of a day replaces the earlier one; the console wins over an import
// (activity_log::merge). Imported rows will live in the same files.
//
// day_rows() is pure; record() and load_all() read and write the folder they
// are given (the host tests use a temporary one). Called off the UI thread.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "util/activity_log.hpp"
#include "util/date.hpp"
#include "util/pctl_ops_c.hpp"
#include "util/table_export.hpp"

namespace activity_archive
{

// The complete days (1 to 6 days ago, as PlayStats.day_s) of `stats` as rows
// of source `console`: one per game and day with any play, for `account` (its
// nickname; "" for every account, which is what a read of every account
// holds). `today` is the local date `stats.now` falls on. `name_of` gives a
// game's name ("" when none is known; the row then has its title ID alone).
std::vector<activity_log::Row> day_rows(const PlayStats& stats, const date::Ymd& today, const std::string& account,
                                        const std::function<std::string(const GameStat&)>& name_of);

// The reading can be recorded: the log was read whole and the day windows are
// meaningful (not cut short by a clock set back, not after a failed read).
bool recordable(const PlayStats& stats);

// What record() and load_all() did.
struct Outcome
{
    size_t added    = 0;   // rows that were not in the archive
    size_t replaced = 0;   // rows the console's reading changed
    size_t files    = 0;   // year files written (record), or read (load_all)
    // Rows record() did not take: a date outside activity_log::MIN_YEAR..MAX_YEAR
    // or a time over activity_log::MAX_SECONDS (a file read by activity_log
    // never has them; this is for rows built by hand).
    size_t dropped  = 0;
    // Year files left as they were, with the reason in `error`: of a newer
    // schema, over the size limit, or that could not be written.
    size_t refused  = 0;
    std::string error;     // the first reason, in English (the log's)
};

// "<dir>/<year>.json".
std::string file_for(const std::string& dir, int year);

// Merges rows into the year files of `dir`, creating them: the console's
// (day_rows, `source` CONSOLE) or an import's (`source` its batch, see
// batch_source()). A file of a newer schema or too big is never written over;
// an unreadable one is put aside (`.bad`) and started again. Unchanged files
// are not rewritten. One call at a time (a lock).
Outcome record(const std::string& dir, const std::vector<activity_log::Row>& rows,
               const std::string& source = activity_log::CONSOLE);

// "import:<file>:<YYYY-MM-DD>": the source an import's rows carry (a `:` or a
// control character in the file's name becomes `_`; cut to 64 bytes).
std::string batch_source(const std::string& file, const date::Ymd& day);

// What an import would do, counted before anything is written (the preview).
struct Preview
{
    size_t rows = 0;             // valid rows of the file
    size_t skipped = 0;          // rows left out (activity_log::Document::skipped_total)
    size_t games = 0;            // distinct games (title ID, or name when none)
    std::string first, last;     // period covered ("" with no row)
    uint64_t seconds = 0;        // the rows' total
    activity_log::MergeStats merge;   // added, kept, adopted and the days that overlap
};
// `archive` is what load_all() gave. Nothing is changed.
Preview preview(const std::vector<activity_log::Row>& archive, const activity_log::Document& doc, const std::string& source);

// An import already made (rows of one source other than the console).
struct Batch
{
    std::string source;          // "import:<file>:<date>"
    size_t rows = 0;
    uint64_t seconds = 0;
    std::string first, last;
};
// The batches in `archive`, in source order.
std::vector<Batch> batches(const std::vector<activity_log::Row>& archive);

// Takes the rows of `source` out of every year file (a row the console has
// since read again is no longer the batch's: it stays). `removed` gets the count.
Outcome remove_batch(const std::string& dir, const std::string& source, size_t* removed = nullptr);

// Every row of every year file of `dir` (oldest first, sorted as an archive),
// the files that cannot be read counted in `refused`. `rows` is cleared first.
Outcome load_all(const std::string& dir, std::vector<activity_log::Row>* rows);

// The "Journal par jour" export of `rows` (an archive, sorted): CSV and JSON
// are the activity-daily format itself (activity_log::write_csv, write_json:
// what an import reads back, not a table with translated headers), XLSX and
// PDF a table in the language shown.
std::string journal_text(const std::vector<activity_log::Row>& rows, bool json);

struct JournalText
{
    std::string title, subtitle, sheet;
    std::string date, game, id, account, seconds;   // the column headers
};
table_export::Table journal_table(const std::vector<activity_log::Row>& rows, const JournalText& text);

}   // namespace activity_archive
