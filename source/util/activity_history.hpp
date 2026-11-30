// activity_history — what the dated archive (util/activity_archive) says about
// one account's play time, for the Activity tab's periods "This year" and "All
// history", a game's months, and the "of which … imported" mention: the rows
// of the archive (the console's own days and the imports) added up per game,
// per year and per month. Pure (no file, no console), so the host tests run it
// (tests/activity_history).
//
// One figure per date × game: for every account, the row with no account if
// there is one, else the accounts' rows added up; for one account, its own row
// (a row of "every account" cannot be told apart per account, so it is left
// out). The archive never holds today: the caller adds it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "util/activity_log.hpp"
#include "util/date.hpp"

namespace activity_history
{

struct MonthTotal
{
    int      year = 0, month = 0;   // month 1 to 12
    uint64_t seconds = 0;
};

// A game's figures: its play time in the archive, in the year of `today`, and
// the part of it that came from imports.
struct Totals
{
    uint64_t seconds = 0;
    uint64_t year_s = 0;
    uint64_t imported_s = 0;        // of `seconds`
    uint64_t year_imported_s = 0;   // of `year_s`
};

struct Game
{
    std::string title_id;   // 16 hex digits; "" when the archive knows the name only
    std::string name;       // the latest name given, "" when none
    Totals      totals;
    std::vector<MonthTotal> months;   // oldest first
};

// A game of the console's read, as the history looks it up.
struct Known
{
    uint64_t    app_id = 0;
    std::string name;
};

class History
{
  public:
    std::string account;          // the nickname the figures are for; "" every account
    date::Ymd   today;            // the local date the figures were built for
    std::string first, last;      // first and last date with any play ("" with none)
    Totals      totals;           // every game together
    std::vector<Game> games;      // most played first

    // `known`'s totals (its title ID, or a game of the archive with no ID and
    // its exact name: both added up). All zero when the archive has none.
    Totals figures(uint64_t app_id, const std::string& name) const;
    // The same game's months, oldest first, the two kinds merged.
    std::vector<MonthTotal> months(uint64_t app_id, const std::string& name) const;
    // The games of the archive that none of `known` is (a game deleted since,
    // an import's game never played here), in `games` order.
    std::vector<const Game*> unmatched(const std::vector<Known>& known) const;

    // Days from the first date with play to today, both counted; 0 with none.
    int days_since_first() const;
    // Days of this year up to today, or since the first date when it is later.
    int days_this_year() const;

    // Built by build(): the lookups.
    std::map<std::string, size_t> by_id, by_name;
};

// "import:…" rows (activity_log::batch sources) are imports.
bool is_import(const std::string& source);

// `archive` as load_all() gives it. `account` "" for every account, else a
// nickname. A row with no account is "every account".
History build(const std::vector<activity_log::Row>& archive, const std::string& account, const date::Ymd& today);

}   // namespace activity_history
