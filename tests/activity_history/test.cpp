// Host tests for util/activity_history.hpp: the dated archive added up per
// game, year and month, the one figure per date and game (every account or
// one), what imports gave, and the games of the archive that the console's
// read does not have.
#include "check.h"
#include <string>
#include <vector>

#include "util/activity_history.hpp"

using namespace activity_history;

static const std::string KART = "0100000000010000", FARM = "0100000000011000";

static activity_log::Row row(const char* date, const std::string& id, const char* name, const char* account, uint64_t s,
                             const char* source = "console")
{
    activity_log::Row r;
    r.date = date;
    r.title_id = id;
    r.name = name;
    r.account = account;
    r.seconds = s;
    r.source = source;
    return r;
}

static const Game* find(const History& h, const std::string& id)
{
    auto it = h.by_id.find(id);
    return it == h.by_id.end() ? nullptr : &h.games[it->second];
}

static void test_totals()
{
    const date::Ymd today{ 2026, 11, 30 };
    const std::vector<activity_log::Row> a = {
        row("2025-12-31", KART, "Kart", "", 600),
        row("2026-01-02", KART, "Kart", "", 1200),
        row("2026-11-20", KART, "Kart", "", 300),
        row("2026-11-20", FARM, "Farm", "", 4000),
        row("2026-03-05", FARM, "Farm", "", 7200, "import:old.csv:2026-11-29"),
    };
    const History h = build(a, "", today);
    CHECK(h.totals.seconds == 600 + 1200 + 300 + 4000 + 7200);
    CHECK(h.totals.year_s == 1200 + 300 + 4000 + 7200);          // 2025 is not this year
    CHECK(h.totals.imported_s == 7200 && h.totals.year_imported_s == 7200);
    CHECK(h.first == "2025-12-31" && h.last == "2026-11-20");
    // Most played first.
    CHECK(h.games.size() == 2 && h.games[0].title_id == FARM && h.games[1].title_id == KART);
    const Game* kart = find(h, KART);
    CHECK(kart && kart->name == "Kart" && kart->totals.seconds == 2100 && kart->totals.year_s == 1500);
    // Months, oldest first: Dec 2025, Jan 2026, Nov 2026.
    CHECK(kart->months.size() == 3);
    CHECK(kart->months[0].year == 2025 && kart->months[0].month == 12 && kart->months[0].seconds == 600);
    CHECK(kart->months[2].year == 2026 && kart->months[2].month == 11 && kart->months[2].seconds == 300);
    // Days since the first play (both ends counted), and this year's.
    CHECK(h.days_since_first() == 335);   // 31 December 2025 to 30 November 2026, both counted
    CHECK(h.days_this_year() == 334);   // 1 January to 30 November
}

static void test_days()
{
    // Dates counted, to the day.
    const date::Ymd today{ 2026, 3, 1 };
    History h = build({ row("2026-02-27", KART, "Kart", "", 60) }, "", today);
    CHECK(h.days_since_first() == 3);   // 27 and 28 February, 1 March
    CHECK(h.days_this_year() == 3);     // the archive starts later than 1 January
    h = build({ row("2025-02-27", KART, "Kart", "", 60) }, "", today);
    CHECK(h.days_this_year() == 60);    // 31 + 28 + 1
    h = build({}, "", today);
    CHECK(h.days_since_first() == 0 && h.games.empty() && h.first.empty());
}

static void test_accounts()
{
    const date::Ymd today{ 2026, 11, 30 };
    const std::vector<activity_log::Row> a = {
        row("2026-11-20", KART, "Kart", "", 900),           // every account
        row("2026-11-20", KART, "Kart", "Ana", 600),
        row("2026-11-20", KART, "Kart", "Bo", 300),
        row("2026-11-21", KART, "Kart", "Ana", 100),         // no row for every account: the accounts' added up
        row("2026-11-21", KART, "Kart", "Bo", 50),
        row("2026-11-22", FARM, "Farm", "", 70, "import:x.csv:2026-11-29"),
    };
    History all = build(a, "", today);
    CHECK(find(all, KART)->totals.seconds == 900 + 150);    // the "every account" row alone on the 20th
    CHECK(find(all, FARM)->totals.seconds == 70 && all.totals.imported_s == 70);

    History ana = build(a, "Ana", today);
    CHECK(ana.account == "Ana");
    CHECK(find(ana, KART)->totals.seconds == 700);           // her own rows only
    CHECK(find(ana, FARM) == nullptr);                       // "every account" cannot be told apart: left out
    CHECK(ana.totals.imported_s == 0);

    CHECK(build(a, "Nobody", today).games.empty());
}

static void test_lookup_and_names()
{
    const date::Ymd today{ 2026, 11, 30 };
    const std::vector<activity_log::Row> a = {
        row("2026-11-20", KART, "Kart", "", 100),
        row("2026-11-21", "", "Kart", "", 50, "import:x.csv:2026-11-29"),      // by name: joins the game of that name
        row("2026-11-21", "", "Puzzle", "", 25, "import:x.csv:2026-11-29"),    // a game of its own
        row("2026-11-22", FARM, "Farm", "", 10),                                 // deleted since
        row("2026-11-22", KART, "", "", 5),                                      // no name: the earlier one stays
    };
    const History h = build(a, "", today);
    CHECK(h.games.size() == 3);   // Kart, Farm, Puzzle
    const Game* kart = find(h, KART);
    CHECK(kart->totals.seconds == 155 && kart->totals.imported_s == 50 && kart->name == "Kart");
    // The console's game, by its ID or, for a game known by name, by that name.
    CHECK(h.figures(0x0100000000010000ULL, "Kart").seconds == 155);
    CHECK(h.figures(0x0100000000010000ULL, "Other").seconds == 155);
    CHECK(h.figures(0x0100000000099000ULL, "Puzzle").seconds == 25);
    CHECK(h.figures(0x0100000000099000ULL, "Nothing").seconds == 0);
    CHECK(h.figures(0x0100000000099000ULL, "").seconds == 0);
    // Months of a game: the ID's and the name's together.
    CHECK(h.months(0x0100000000010000ULL, "Kart").size() == 1 && h.months(0x0100000000010000ULL, "Kart")[0].seconds == 155);
    CHECK(h.months(0x0100000000099000ULL, "Puzzle")[0].seconds == 25);

    // The games of the archive the read does not have.
    const auto none = h.unmatched({ { 0x0100000000010000ULL, "Kart" }, { 0x0100000000011000ULL, "Farm" }, { 1, "Puzzle" } });
    CHECK(none.empty());
    const auto some = h.unmatched({ { 0x0100000000010000ULL, "Kart" } });
    CHECK(some.size() == 2);
}

static void test_robust()
{
    const date::Ymd today{ 2026, 11, 30 };
    // A bad date or no play is left out, never an error.
    const History h = build({ row("2026-13-40", KART, "Kart", "", 60), row("2026-11-01", KART, "Kart", "", 0),
                              row("2026-11-02", KART, "Kart", "", 60) }, "", today);
    CHECK(h.totals.seconds == 60 && h.first == "2026-11-02");
}

int main()
{
    test_totals();
    test_days();
    test_accounts();
    test_lookup_and_names();
    test_robust();
    return CHECK_DONE("activity_history tests passed");
}
