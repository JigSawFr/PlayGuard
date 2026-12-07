// Host tests for source/util/activity_archive.cpp: the complete days of a
// read as rows (1 to 6 days ago, never today, across a month and a year), a
// read that cannot be recorded, the year files (created, merged, unchanged not
// rewritten, a newer schema or a damaged file never written over, unknown keys
// kept), the whole archive read back and the Journal par jour export round
// trip (CSV and JSON read back by activity_log).
#include "check.h"
#include "fs.hpp"
#include "temp_dir.hpp"

#include <cstring>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "util/activity_archive.hpp"
#include "util/paths.hpp"

using activity_log::Row;

static std::unique_ptr<PlayStats> stats()
{
    auto s = std::make_unique<PlayStats>();
    std::memset(s.get(), 0, sizeof *s);
    s->windows_ok = true;
    s->now = 1767000000;   // read on 2025-12-29, but the tests give the date
    return s;
}

static GameStat& add(PlayStats& s, uint64_t id, const char* name)
{
    GameStat& g = s.games[s.count++];
    g.app_id = id;
    std::snprintf(g.name, sizeof g.name, "%s", name);
    return g;
}

static std::string name_of(const GameStat& g) { return g.name; }

static const date::Ymd NEW_YEAR = { 2027, 1, 3 };

static void test_day_rows()
{
    auto s = stats();
    GameStat& a = add(*s, 0x0100AAAABBBBCCCCULL, "Star Meadow");
    a.day_s[0] = 5000;   // today: never kept
    a.day_s[1] = 3600;   // 2027-01-02
    a.day_s[4] = 60;     // 2026-12-30
    a.day_s[6] = 120;    // 2026-12-28
    add(*s, 0x0100000000001234ULL, "");   // no play: no row
    GameStat& b = s->games[s->count - 1];
    b.day_s[3] = 10;     // 2012-12-31 -> 2026-12-31

    const auto rows = activity_archive::day_rows(*s, NEW_YEAR, "Ana", name_of);
    CHECK(rows.size() == 4);
    if (rows.size() != 4) return;
    CHECK(rows[0].date == "2027-01-02" && rows[0].seconds == 3600);
    CHECK(rows[0].title_id == "0100aaaabbbbcccc");   // lower case, as the format says
    CHECK(rows[0].name == "Star Meadow" && rows[0].account == "Ana" && rows[0].source == activity_log::CONSOLE);
    CHECK(rows[1].date == "2026-12-30" && rows[1].seconds == 60);   // the year before
    CHECK(rows[2].date == "2026-12-28" && rows[2].seconds == 120);
    CHECK(rows[3].date == "2026-12-31" && rows[3].title_id == "0100000000001234" && rows[3].name.empty());
    for (const Row& r : rows) CHECK(r.date != "2027-01-03");   // today is not over

    // Every account: an empty account.
    CHECK(activity_archive::day_rows(*s, NEW_YEAR, "", name_of)[0].account.empty());
    // A leap day.
    auto leap = stats();
    add(*leap, 0x0100000000005678ULL, "x").day_s[2] = 1;
    CHECK(activity_archive::day_rows(*leap, date::Ymd{ 2028, 3, 1 }, "", name_of)[0].date == "2028-02-28");
    // A name too long is cut, not refused.
    auto big = stats();
    add(*big, 1, "x").day_s[1] = 1;
    const auto cut = activity_archive::day_rows(*big, NEW_YEAR, "", [](const GameStat&) { return std::string(500, 'n'); });
    CHECK(cut.size() == 1 && cut[0].name.size() == activity_log::MAX_NAME);
}

static void test_recordable()
{
    auto s = stats();
    CHECK(activity_archive::recordable(*s));
    s->approximate = true;
    CHECK(!activity_archive::recordable(*s));
    s->approximate = false;
    s->windows_ok = false;
    CHECK(!activity_archive::recordable(*s));
    s->windows_ok = true;
    s->events_rc = 0x1234;
    CHECK(!activity_archive::recordable(*s));
    s->events_rc = 0;
    s->rc = 0x1234;
    CHECK(!activity_archive::recordable(*s));
}

static Row row(const char* date, const char* id, const char* account, uint64_t seconds)
{
    Row r;
    r.date = date;
    r.title_id = id;
    r.name = "Game";
    r.account = account;
    r.seconds = seconds;
    r.source = activity_log::CONSOLE;
    return r;
}

static std::string slurp(const std::string& path)
{
    std::string text;
    paths::read_file(path, text);
    return text;
}

static void test_record()
{
    TempDir tmp("activity_archive");
    const std::string dir = tmp.path() + "/activity";
    const char* id = "0100aaaabbbbcccc";

    // Two years in one call: two files.
    auto out = activity_archive::record(dir, { row("2026-12-30", id, "", 100), row("2027-01-02", id, "", 200),
                                               row("2027-01-02", id, "Ana", 150) });
    CHECK(out.added == 3 && out.files == 2 && out.refused == 0);
    std::vector<Row> all;
    out = activity_archive::load_all(dir, &all);
    CHECK(out.files == 2 && all.size() == 3);
    CHECK(all.size() == 3 && all[0].date == "2026-12-30" && all[1].date == "2027-01-02" && all[2].date == "2027-01-02");

    // The same read again: nothing changes, nothing is rewritten.
    const std::string before = slurp(activity_archive::file_for(dir, 2027));
    CHECK(before.find("\"schema\": 1") != std::string::npos);
    out = activity_archive::record(dir, { row("2027-01-02", id, "", 200) });
    CHECK(out.added == 0 && out.replaced == 0 && out.files == 0);
    CHECK(slurp(activity_archive::file_for(dir, 2027)) == before);

    // A later reading of a day replaces the figure; the account's row stays apart.
    out = activity_archive::record(dir, { row("2027-01-02", id, "", 260) });
    CHECK(out.replaced == 1 && out.added == 0 && out.files == 1);
    activity_archive::load_all(dir, &all);
    CHECK(all.size() == 3 && all[1].seconds == 260 && all[2].seconds == 150);

    // The console wins over an import; another file's unknown keys are kept.
    activity_log::Document doc;
    CHECK(activity_log::parse_json(R"({"schema":1,"future":{"a":1},"rows":[
        {"date":"2027-02-01","title_id":"0100aaaabbbbcccc","seconds":90,"source":"import:a.csv:2027-02-02","note":"kept"}]})", &doc) ==
          activity_log::Status::Ok);
    CHECK(paths::atomic_write(activity_archive::file_for(dir, 2027), activity_log::write_json(doc)));
    out = activity_archive::record(dir, { row("2027-02-01", id, "", 30), row("2027-02-01", "0100000000000001", "", 40) });
    CHECK(out.added == 1 && out.replaced == 1);
    const std::string kept = slurp(activity_archive::file_for(dir, 2027));
    CHECK(kept.find("\"future\"") != std::string::npos && kept.find("\"note\"") != std::string::npos);
    activity_archive::load_all(dir, &all);
    CHECK(all.size() == 3 && all[2].seconds == 30 && all[2].source == activity_log::CONSOLE);

    // No row: nothing to do.
    out = activity_archive::record(dir, {});
    CHECK(out.files == 0 && out.refused == 0);
}

static void test_refused_files()
{
    TempDir tmp("activity_archive");
    const std::string dir = tmp.path();
    CHECK(paths::ensure_dir(dir));
    const std::string newer = R"({"schema": 9, "rows": []})";
    CHECK(paths::atomic_write(activity_archive::file_for(dir, 2026), newer));

    // A newer schema: read as absent, never written over.
    auto out = activity_archive::record(dir, { row("2026-05-01", "0100aaaabbbbcccc", "", 10) });
    CHECK(out.refused == 1 && out.files == 0 && !out.error.empty());
    CHECK(slurp(activity_archive::file_for(dir, 2026)) == newer);
    std::vector<Row> all;
    out = activity_archive::load_all(dir, &all);
    CHECK(all.empty() && out.refused == 1);

    // Another year still works.
    out = activity_archive::record(dir, { row("2026-05-01", "0100aaaabbbbcccc", "", 10), row("2027-05-01", "0100aaaabbbbcccc", "", 10) });
    CHECK(out.refused == 1 && out.files == 1 && out.added == 1);

    // A damaged file is put aside and the year starts again.
    CHECK(paths::atomic_write(activity_archive::file_for(dir, 2025), "not json at all"));
    out = activity_archive::record(dir, { row("2025-05-01", "0100aaaabbbbcccc", "", 10) });
    CHECK(out.refused == 0 && out.added == 1 && out.files == 1);
    CHECK(paths::file_exists(activity_archive::file_for(dir, 2025) + ".bad"));

    // There but not readable: never taken for none.
    const std::string locked = activity_archive::file_for(dir, 2024);
    if (fs::write_unreadable(locked)) {
        out = activity_archive::record(dir, { row("2024-05-01", "0100aaaabbbbcccc", "", 10) });
        CHECK(out.files == 0 && out.added == 0 && !out.error.empty());
        CHECK(fs::exists(locked) && !fs::exists(locked + ".bad"));
    }
    chmod(locked.c_str(), 0644);
    std::remove(locked.c_str());

    // Files that are not a year are left alone.
    CHECK(paths::atomic_write(dir + "/notes.json", "{}"));
    activity_archive::load_all(dir, &all);
    CHECK(all.size() == 2);   // 2025 and 2027 (2026 is a newer schema)
}

static void test_export_round_trip()
{
    std::vector<Row> rows = { row("2026-12-30", "0100aaaabbbbcccc", "", 100), row("2027-01-02", "0100aaaabbbbcccc", "Ana", 200) };
    rows[1].name = "=Formula, \"quoted\"";
    for (bool json : { false, true }) {
        activity_log::Document back;
        CHECK(activity_log::parse(activity_archive::journal_text(rows, json), &back) == activity_log::Status::Ok);
        CHECK(back.skipped_total() == 0 && back.rows.size() == 2);
        if (back.rows.size() != 2) continue;
        for (size_t i = 0; i < 2; i++) {
            CHECK(back.rows[i].date == rows[i].date && back.rows[i].title_id == rows[i].title_id);
            CHECK(back.rows[i].name == rows[i].name && back.rows[i].account == rows[i].account);
            CHECK(back.rows[i].seconds == rows[i].seconds);
        }
    }
    // The table for a spreadsheet or a PDF: seconds are numbers.
    activity_archive::JournalText t;
    t.date = "Date";
    t.game = "Game";
    t.id = "ID";
    t.account = "Account";
    t.seconds = "Seconds";
    const auto table = activity_archive::journal_table(rows, t);
    CHECK(table.columns.size() == 5 && table.columns[4].numeric && table.rows.size() == 2 && table.rows[0][4] == "100");
}

static void test_import()
{
    TempDir tmp("activity_import");
    const std::string dir = tmp.path() + "/activity";
    const char* id = "0100aaaabbbbcccc";
    activity_archive::record(dir, { row("2027-01-02", id, "", 200) });

    CHECK(activity_archive::batch_source("a:b\n.csv", date::Ymd{ 2027, 2, 3 }) == "import:a_b_.csv:2027-02-03");

    // A file with one day the console has, one new, one nameless, one skipped.
    activity_log::Document doc;
    CHECK(activity_log::parse_csv("date,title_id,name,seconds\n2027-01-02,0100aaaabbbbcccc,Game,999\n"
                                  "2026-06-01,0100aaaabbbbcccc,Game,60\n2026-06-02,,Other,30\nnope,,x,1\n", &doc) ==
          activity_log::Status::Ok);
    std::vector<Row> archive;
    activity_archive::load_all(dir, &archive);
    const std::string src = activity_archive::batch_source("a.csv", date::Ymd{ 2027, 2, 3 });
    const auto pv = activity_archive::preview(archive, doc, src);
    CHECK(pv.rows == 3 && pv.skipped == 1 && pv.games == 2 && pv.seconds == 1089);
    CHECK(pv.first == "2026-06-01" && pv.last == "2027-01-02");
    CHECK(pv.merge.added == 2 && pv.merge.kept == 1 && pv.merge.overlap_days == 1);
    activity_archive::load_all(dir, &archive);
    CHECK(archive.size() == 1);   // the preview wrote nothing

    auto out = activity_archive::record(dir, doc.rows, src);
    CHECK(out.added == 2 && out.files == 1);
    activity_archive::load_all(dir, &archive);
    CHECK(archive.size() == 3 && archive[2].seconds == 200 && archive[2].source == activity_log::CONSOLE);
    const auto bs = activity_archive::batches(archive);
    CHECK(bs.size() == 1 && bs[0].source == src && bs[0].rows == 2 && bs[0].seconds == 90);
    CHECK(bs[0].first == "2026-06-01" && bs[0].last == "2026-06-02");

    // The same file again: nothing is added; a second file does not take the first's days.
    CHECK(activity_archive::record(dir, doc.rows, "import:b.csv:2027-02-04").added == 0);

    // The console reads a day of the batch again: it is the console's now, and stays on removal.
    activity_archive::record(dir, { row("2026-06-01", id, "", 75) });
    size_t removed = 0;
    out = activity_archive::remove_batch(dir, src, &removed);
    CHECK(out.refused == 0 && removed == 1 && out.files == 1);
    activity_archive::load_all(dir, &archive);
    CHECK(archive.size() == 2 && activity_archive::batches(archive).empty());
    CHECK(archive[0].date == "2026-06-01" && archive[0].seconds == 75);

    // Nothing to remove: nothing is rewritten.
    out = activity_archive::remove_batch(dir, src, &removed);
    CHECK(removed == 0 && out.files == 0);
}

// Hostile files: absurd dates, doubles, negative or huge times. Nothing may
// reach the archive that would skew "all time" or its limits.
static void test_hostile_import()
{
    TempDir tmp("activity_hostile");
    const std::string dir = tmp.path() + "/activity";
    const char* id = "0100aaaabbbbcccc";
    activity_archive::record(dir, { row("2027-01-02", id, "", 200) });
    const std::string src = activity_archive::batch_source("evil.csv", date::Ymd{ 2027, 2, 3 });

    // Absurd dates, a negative, a decimal and a huge time: all skipped by the reader.
    const std::string text = "date,title_id,name,account,seconds\n"
                             "0000-01-01,0100aaaabbbbcccc,Game,,60\n"
                             "1969-12-31,0100aaaabbbbcccc,Game,,60\n"
                             "2100-01-01,0100aaaabbbbcccc,Game,,60\n"
                             "9999-12-31,0100aaaabbbbcccc,Game,,60\n"
                             "2026-02-30,0100aaaabbbbcccc,Game,,60\n"
                             "2026-06-01,0100aaaabbbbcccc,Game,,-5\n"
                             "2026-06-01,0100aaaabbbbcccc,Game,,18446744073709551615\n"
                             "2026-06-01,0100aaaabbbbcccc,Game,,99999999999999999999\n"
                             "2026-06-01,0100aaaabbbbcccc,Game,,86401\n"
                             "2026-06-01,0100aaaabbbbcccc,Game,,86400\n";   // the only valid one
    activity_log::Document doc;
    CHECK(activity_log::parse_csv(text, &doc) == activity_log::Status::Ok);
    CHECK(doc.rows.size() == 1 && doc.skipped_total() == 9);
    std::vector<Row> archive;
    activity_archive::load_all(dir, &archive);
    const auto pv = activity_archive::preview(archive, doc, src);
    CHECK(pv.rows == 1 && pv.seconds == 86400 && pv.first == "2026-06-01" && pv.last == "2026-06-01");

    // Doubles in one file are added up, never beyond a day; again later, nothing is added.
    CHECK(activity_log::parse_csv("date,title_id,name,seconds\n" + std::string("2026-06-01,0100aaaabbbbcccc,G,80000\n") +
                                      "2026-06-01,0100aaaabbbbcccc,G,80000\n2026-06-01,,G,5\n",
                                  &doc) == activity_log::Status::Ok);
    CHECK(doc.rows.size() == 1 && doc.rows[0].seconds == activity_log::MAX_SECONDS && doc.summed == 2);
    auto out = activity_archive::record(dir, doc.rows, src);
    CHECK(out.added == 1 && out.dropped == 0);
    CHECK(activity_archive::record(dir, doc.rows, "import:b.csv:2027-02-04").added == 0);
    CHECK(activity_archive::record(dir, doc.rows, src).added == 0);
    activity_archive::load_all(dir, &archive);
    CHECK(archive.size() == 2);

    // Rows built by hand (not read from a file): the same limits hold in record().
    std::vector<Row> hand = { row("0000-01-01", id, "", 60), row("9999-01-01", id, "", 60), row("1969-12-31", id, "", 60),
                              row("not-a-date", id, "", 60), row("2026-07-01", id, "", UINT64_MAX),
                              row("2026-07-02", id, "", 604800), row("2026-07-03", id, "", 3600) };
    out = activity_archive::record(dir, hand, src);
    CHECK(out.dropped == 6 && out.added == 1 && out.refused == 0);
    activity_archive::load_all(dir, &archive);
    CHECK(archive.size() == 3);
    for (const Row& r : archive) CHECK(r.date >= "2017" && r.date < "2100" && r.seconds <= activity_log::MAX_SECONDS);
    // No file for a year outside the range was created.
    CHECK(!paths::file_exists(activity_archive::file_for(dir, 0)) && !paths::file_exists(activity_archive::file_for(dir, 9999)));
    CHECK(!paths::file_exists(activity_archive::file_for(dir, 1969)));

    // The archive's total is a sum of rows that are each a day at most, over at most 50 000 rows:
    // it cannot wrap a 64-bit count.
    CHECK(activity_log::MAX_ROWS * activity_log::MAX_SECONDS < UINT64_MAX / 1000);
}

int main()
{
    test_day_rows();
    test_recordable();
    test_record();
    test_refused_files();
    test_export_round_trip();
    test_import();
    test_hostile_import();
    return CHECK_DONE("activity_archive tests passed");
}
