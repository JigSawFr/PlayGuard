// activity_log — the exchange format of PlayGuard's dated play-time history
// (`activity-daily`, schema 1): one row per local date × game × account, in
// JSON or CSV. It reads a file the app, a spreadsheet or another tool wrote,
// checks each row (a bad one is counted and skipped, never an error for the
// whole file), writes the same format back, and merges rows into an archive
// with the rule for duplicates (the console wins over an import; between two
// imports the first stays). Nothing here touches the SD card or the console:
// text in, text out, host-tested (tests/activity_log). Imported rows serve
// the display and the export, never the limits.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace activity_log
{

// "schema" of the JSON form. A file of a newer schema is read as absent
// (Status::Newer, no row) and never written over; a missing one counts as 1.
constexpr int SCHEMA = 1;

// One file: at most 2 MB and 50 000 rows (the reader checks the size before
// it parses), so a stray file never costs the console its memory.
constexpr size_t MAX_BYTES = 2u * 1024 * 1024;
constexpr size_t MAX_ROWS  = 50000;
// A row is one day of one game: above 24 hours is a mistake, not a day of
// play; it is skipped.
constexpr uint64_t MAX_SECONDS = 86400u;
// The days a row can carry: the Switch came out in 2017; a year past 2099 is a
// typing mistake. Outside, the row is skipped (BadDate) and never filed.
constexpr int MIN_YEAR = 2017;
constexpr int MAX_YEAR = 2099;
// "YYYY-MM-DD" is a real day within MIN_YEAR..MAX_YEAR.
bool plausible_date(const std::string& date);
constexpr size_t   MAX_NAME    = 256;   // bytes
constexpr size_t   MAX_ACCOUNT = 64;    // bytes

// A row's source when the console read it (an import's is its batch:
// "import:<file>:<date>").
constexpr const char* CONSOLE = "console";

struct Row
{
    std::string date;       // local date, "2026-11-29" (a real day)
    std::string title_id;   // 16 hex digits, lower case; "" when only the name is known
    std::string name;       // "" when only the title ID is known
    std::string account;    // the account's nickname; "" = every account
    uint64_t    seconds = 0;
    std::string source;     // CONSOLE or a batch; "" in a file that gives none
    // The keys of the row this version does not know, as a JSON object's
    // text, kept when the row is written again ("" when there are none).
    std::string extra;
};

// Why a row was skipped.
enum class Skip
{
    BadDate,       // not AAAA-MM-JJ, not a real day, or outside MIN_YEAR..MAX_YEAR
    NoGame,        // neither a title ID nor a name
    BadTitleId,    // not 16 hex digits
    BadSeconds,    // none, negative, not an integer, over MAX_SECONDS
    TooLong,       // a name or an account longer than MAX_NAME / MAX_ACCOUNT
    NotARow,       // a JSON row that is not an object
};
constexpr int SKIP_KINDS = 6;

enum class Status
{
    Ok,
    TooBig,        // more than MAX_BYTES
    TooManyRows,   // more than MAX_ROWS
    Newer,         // a JSON of a newer schema: read as absent (Document::schema says which)
    Unreadable,    // no JSON, no CSV header with a date, a game and a time
};

struct Document
{
    int         schema = SCHEMA;   // the file's (CSV: SCHEMA)
    std::string source;            // where the file says it comes from ("" when it does not)
    std::vector<Row> rows;         // valid rows, a repeated date × game × account added up
    size_t skipped[SKIP_KINDS] = {};
    size_t summed = 0;             // rows folded into an earlier one (same date × game × account)
    // The top-level keys this version does not know, as a JSON object's
    // text, kept by write_json() ("" when there are none).
    std::string extra;

    size_t skipped_total() const;
};

// The JSON form: {"schema": 1, "source": "…", "rows": [ … ]}. `out` is
// cleared first; on any status but Ok it holds no row.
Status parse_json(const std::string& text, Document* out);
// The CSV form: a header line (date, title_id, name, account, seconds or
// minutes; any order, any case, other columns ignored), `,` or `;` as the
// separator, a UTF-8 BOM accepted, `minutes` read as 60 × seconds when no
// `seconds` is given.
Status parse_csv(const std::string& text, Document* out);
// Either: a text starting with `{` is JSON, the rest CSV.
Status parse(const std::string& text, Document* out);

// One row per line, the keys the document did not know kept (top level and
// each row's). Rows keep the order they are given in.
std::string write_json(const Document& doc);
// A header and one row per line (date, title_id, name, account, seconds). A
// name that a spreadsheet would read as a formula gets a leading `'`, which
// parse_csv() takes off.
std::string write_csv(const std::vector<Row>& rows);

// Date, then game, then account: the order an archive is written in.
void sort_rows(std::vector<Row>* rows);

struct MergeStats
{
    size_t added    = 0;   // rows that were not in the archive
    size_t replaced = 0;   // rows of the archive the console's reading replaced
    size_t kept     = 0;   // rows left as they were in the archive (an earlier import, or the console)
    size_t adopted  = 0;   // name-only rows that took the title ID of a game of that exact name
    size_t overlap_days = 0;   // days (dates) with at least one row already in the archive
};

// Merges `incoming` into `archive`. A row is the same as another one when its
// date, game and account are the same; a game is its title ID, or, with none,
// its exact name (a name seen with a title ID, in the archive or in
// `incoming`, takes that ID; otherwise the game stays a game of its own).
//   - not in the archive: added, with `source`;
//   - in the archive, `source` is CONSOLE: the console wins, the row is
//     replaced (counted only when its figure or source changed);
//   - in the archive, `source` is an import: the archive's row stays (the
//     console's, or the first import's).
// `apply` false only counts (the preview). `incoming` is not changed; the
// archive is sorted (sort_rows) when applied.
MergeStats merge(std::vector<Row>* archive, const std::vector<Row>& incoming, const std::string& source,
                 bool apply = true);

}   // namespace activity_log
