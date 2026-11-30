// Host tests for source/util/activity_log.cpp: the activity-daily exchange
// format (JSON and CSV): schema missing, newer and unknown fields, `;` CSV
// with a BOM, minutes for seconds, a name without a title ID, skipped rows
// counted by reason, the limits, the duplicates rule of the merge and the
// round trip.
#include "check.h"
#include <string>
#include <vector>

#include "util/activity_log.hpp"

using activity_log::Document;
using activity_log::Row;
using activity_log::Skip;
using activity_log::Status;

static const char* ID_A = "0100aaaabbbbcccc";
static const char* ID_B = "0100000000001234";

static Row row(const char* date, const char* id, const char* name, const char* account, uint64_t s,
               const char* source = "")
{
    Row r;
    r.date = date;
    r.title_id = id;
    r.name = name;
    r.account = account;
    r.seconds = s;
    r.source = source;
    return r;
}

static size_t skipped(const Document& d, Skip k) { return d.skipped[(int)k]; }

static void test_json_basics()
{
    Document d;
    const std::string text = R"({"schema": 1, "source": "a spreadsheet", "rows": [
      {"date": "2026-11-01", "title_id": "0100AAAABBBBCCCC", "name": "Star Meadow", "account": "Ana", "seconds": 3600},
      {"date": "2026-11-02", "name": "Star Meadow", "minutes": 30}
    ]})";
    CHECK(activity_log::parse(text, &d) == Status::Ok);
    CHECK(d.schema == 1 && d.source == "a spreadsheet" && d.rows.size() == 2 && d.skipped_total() == 0);
    CHECK(d.rows[0].title_id == ID_A);                      // lower-cased
    CHECK(d.rows[0].seconds == 3600 && d.rows[0].account == "Ana");
    // The name alone takes the ID the same name has elsewhere in the file.
    CHECK(d.rows[1].title_id == ID_A && d.rows[1].seconds == 1800 && d.rows[1].account.empty());
}

static void test_schema()
{
    Document d;
    // `schema` absent counts as 1.
    CHECK(activity_log::parse_json(R"({"rows": [{"date": "2026-11-01", "name": "x", "seconds": 5}]})", &d) == Status::Ok);
    CHECK(d.schema == 1 && d.rows.size() == 1);
    // A newer schema: refused with the number, no row, whatever the rows hold.
    CHECK(activity_log::parse_json(R"({"schema": 2, "rows": [{"date": "2026-11-01", "name": "x", "seconds": 5}]})", &d) ==
          Status::Newer);
    CHECK(d.schema == 2 && d.rows.empty());
    // Not a document at all.
    CHECK(activity_log::parse_json("not json", &d) == Status::Unreadable && d.rows.empty());
    CHECK(activity_log::parse_json("[1, 2]", &d) == Status::Unreadable);
    CHECK(activity_log::parse_json(R"({"schema": 1})", &d) == Status::Unreadable);   // no rows
}

static void test_unknown_fields()
{
    Document d;
    const std::string text = R"({"schema": 1, "generator": "ha", "rows": [
      {"date": "2026-11-01", "name": "x", "seconds": 5, "note": "kept", "future": {"a": 1}}]})";
    CHECK(activity_log::parse_json(text, &d) == Status::Ok);
    CHECK(d.rows.size() == 1 && d.skipped_total() == 0);
    // Written again, nothing the reader did not know is lost.
    const std::string out = activity_log::write_json(d);
    Document again;
    CHECK(activity_log::parse_json(out, &again) == Status::Ok);
    CHECK(out.find("\"generator\": \"ha\"") != std::string::npos);
    CHECK(out.find("\"note\":\"kept\"") != std::string::npos && out.find("\"future\":{\"a\":1}") != std::string::npos);
    CHECK(again.rows.size() == 1 && again.rows[0].seconds == 5);
}

static void test_csv()
{
    Document d;
    // `;` as the separator, a BOM, columns in another order and an unknown one, CRLF.
    const std::string text = "\xEF\xBB\xBFName;Date;Minutes;Colour;Account\r\n"
                             "Star Meadow;2026-11-01;90;red;Ana\r\n"
                             "\r\n"
                             "\"Quest; the sequel\";2026-11-02;5;;\r\n";
    CHECK(activity_log::parse_csv(text, &d) == Status::Ok);
    CHECK(d.rows.size() == 2 && d.skipped_total() == 0);
    CHECK(d.rows[0].name == "Star Meadow" && d.rows[0].seconds == 5400 && d.rows[0].account == "Ana");
    CHECK(d.rows[1].name == "Quest; the sequel" && d.rows[1].seconds == 300 && d.rows[1].account.empty());

    // Seconds win over minutes; `,` is the default separator; quotes and doubled quotes.
    CHECK(activity_log::parse("date,title_id,seconds,minutes,name\n2026-11-03,0100000000001234,61,99,\"The \"\"Big\"\" One\"\n", &d) ==
          Status::Ok);
    CHECK(d.rows.size() == 1 && d.rows[0].seconds == 61 && d.rows[0].name == "The \"Big\" One");

    // A header without a date, a game or a time is not this format.
    CHECK(activity_log::parse_csv("when,game,time\n1,2,3\n", &d) == Status::Unreadable);
    CHECK(activity_log::parse_csv("date,seconds\n2026-11-01,5\n", &d) == Status::Unreadable);   // no game column
    CHECK(activity_log::parse_csv("", &d) == Status::Unreadable);
}

static void test_skipped_rows()
{
    Document d;
    const std::string text = "date,title_id,name,account,seconds\n"
                             "2026-11-01,,Fine,,10\n"                 // ok
                             "2026-13-01,,Bad month,,10\n"            // BadDate
                             "2026-02-30,,Bad day,,10\n"              // BadDate
                             "01/11/2026,,Other shape,,10\n"          // BadDate
                             "2026-11-01,,,,10\n"                     // NoGame
                             "2026-11-01,0100,Short id,,10\n"         // BadTitleId
                             "2026-11-01,0100zzzzbbbbcccc,Not hex,,10\n"   // BadTitleId
                             "2026-11-01,,No time,,\n"                // BadSeconds
                             "2026-11-01,,Negative,,-5\n"             // BadSeconds
                             "2026-11-01,,Decimal,,1.5\n"             // BadSeconds
                             "2026-11-01,,A month,,999999999\n"       // BadSeconds (over the cap)
                             "2026-11-01,,Two days,,86401\n"          // BadSeconds (a row is one day)
                             "2026-11-01,,Edge,,86400\n"              // ok: exactly 24 hours
                             "2016-12-31,,Before the Switch,,10\n"    // BadDate
                             "0000-01-01,,Year zero,,10\n"            // BadDate
                             "2100-01-01,,Far future,,10\n"           // BadDate
                             "9999-12-31,,Last day,,10\n";            // BadDate
    CHECK(activity_log::parse_csv(text, &d) == Status::Ok);
    CHECK(d.rows.size() == 2);
    CHECK(skipped(d, Skip::BadDate) == 7 && skipped(d, Skip::NoGame) == 1 && skipped(d, Skip::BadTitleId) == 2 &&
          skipped(d, Skip::BadSeconds) == 5 && d.skipped_total() == 15);

    // JSON: a row that is not an object, a text where a number goes, a long name.
    const std::string longname(activity_log::MAX_NAME + 1, 'x');
    const std::string j = R"({"rows": [1, {"date": "2026-11-01", "name": "x", "seconds": "5"},
        {"date": "2026-11-01", "name": "x", "seconds": 5.5}, {"date": "2026-11-01", "name": ")" + longname +
                          R"(", "seconds": 5}, {"date": "2026-11-01", "name": "ok", "seconds": 0}]})";
    CHECK(activity_log::parse_json(j, &d) == Status::Ok);
    CHECK(d.rows.size() == 1 && d.rows[0].seconds == 0);
    CHECK(skipped(d, Skip::NotARow) == 1 && skipped(d, Skip::BadSeconds) == 2 && skipped(d, Skip::TooLong) == 1);
}

static void test_repeated_rows_are_added_up()
{
    Document d;
    CHECK(activity_log::parse_csv("date,title_id,name,seconds\n"
                                  "2026-11-01,0100aaaabbbbcccc,Star Meadow,100\n"
                                  "2026-11-01,,Star Meadow,50\n"        // the name alone: the same game
                                  "2026-11-01,,Other,7\n"
                                  "2026-11-02,0100aaaabbbbcccc,,10\n",
                                  &d) == Status::Ok);
    CHECK(d.rows.size() == 3 && d.summed == 1);
    CHECK(d.rows[0].seconds == 150 && d.rows[0].title_id == ID_A);
    CHECK(d.rows[1].title_id.empty() && d.rows[1].name == "Other");

    // A total over the cap stays at the cap, so what is written reads back.
    CHECK(activity_log::parse_csv("date,name,seconds\n2026-11-01,x,80000\n2026-11-01,x,80000\n", &d) == Status::Ok);
    CHECK(d.rows.size() == 1 && d.rows[0].seconds == activity_log::MAX_SECONDS);
}

static void test_limits()
{
    Document d;
    CHECK(activity_log::parse_json(std::string(activity_log::MAX_BYTES + 1, ' '), &d) == Status::TooBig);
    CHECK(activity_log::parse_csv(std::string(activity_log::MAX_BYTES + 1, 'a'), &d) == Status::TooBig);
    CHECK(d.rows.empty());

    std::string csv = "date,name,seconds\n";
    for (size_t i = 0; i < activity_log::MAX_ROWS; i++) csv += "2026-11-01,g" + std::to_string(i) + ",1\n";
    CHECK(csv.size() < activity_log::MAX_BYTES);
    CHECK(activity_log::parse_csv(csv, &d) == Status::Ok && d.rows.size() == activity_log::MAX_ROWS);
    csv += "2026-11-01,one more,1\n";
    CHECK(activity_log::parse_csv(csv, &d) == Status::TooManyRows && d.rows.empty());

    // The row count is checked before any row is read.
    std::string json = R"({"rows": [)";
    for (size_t i = 0; i <= activity_log::MAX_ROWS; i++) json += i ? ",1" : "1";
    json += "]}";
    CHECK(json.size() < activity_log::MAX_BYTES);
    CHECK(activity_log::parse_json(json, &d) == Status::TooManyRows && d.rows.empty() && d.skipped_total() == 0);
}

static void test_round_trip()
{
    std::vector<Row> rows = {
        row("2026-11-01", ID_A, "Star Meadow", "Ana", 3600, "console"),
        row("2026-11-01", "", "Name only, with \"quotes\"; and a comma", "", 61),
        row("2026-11-02", ID_B, "", "", 0),
        row("2026-11-03", "", "=SUM(A1)", "+Bob", 5),   // read as a formula by a spreadsheet
        row("2026-11-04", "", "  padded  ", "", 9),
    };
    rows[4].name = "padded";   // the reader trims what a spreadsheet pads

    // JSON
    Document in;
    in.source = "round trip";
    in.rows = rows;
    Document back;
    CHECK(activity_log::parse_json(activity_log::write_json(in), &back) == Status::Ok);
    CHECK(back.source == "round trip" && back.rows.size() == rows.size() && back.skipped_total() == 0);
    for (size_t i = 0; i < rows.size() && i < back.rows.size(); i++) {
        CHECK(back.rows[i].date == rows[i].date && back.rows[i].title_id == rows[i].title_id &&
              back.rows[i].name == rows[i].name && back.rows[i].account == rows[i].account &&
              back.rows[i].seconds == rows[i].seconds);
    }
    CHECK(back.rows[0].source == "console");   // a row's own source is kept

    // CSV: a formula-looking name is written protected, and read back as it was.
    const std::string csv = activity_log::write_csv(rows);
    CHECK(csv.find("'=SUM(A1)") != std::string::npos && csv.find("'+Bob") != std::string::npos);
    Document from_csv;
    CHECK(activity_log::parse_csv(csv, &from_csv) == Status::Ok);
    CHECK(from_csv.rows.size() == rows.size() && from_csv.skipped_total() == 0);
    for (size_t i = 0; i < rows.size() && i < from_csv.rows.size(); i++) {
        CHECK(from_csv.rows[i].date == rows[i].date && from_csv.rows[i].title_id == rows[i].title_id &&
              from_csv.rows[i].name == rows[i].name && from_csv.rows[i].account == rows[i].account &&
              from_csv.rows[i].seconds == rows[i].seconds);
    }
}

static void test_merge_duplicates_rule()
{
    std::vector<Row> archive = {
        row("2026-11-01", ID_A, "Star Meadow", "", 100, activity_log::CONSOLE),
        row("2026-11-02", ID_A, "Star Meadow", "", 200, "import:first:2026-11-10"),
    };
    const std::vector<Row> imported = {
        row("2026-11-01", ID_A, "Star Meadow", "", 999),   // the console already has it
        row("2026-11-02", ID_A, "Star Meadow", "", 888),   // an earlier import has it
        row("2026-11-03", ID_A, "Star Meadow", "", 300),   // new
        row("2026-11-03", ID_A, "Star Meadow", "Ana", 50), // new: another account
    };

    // The preview changes nothing.
    auto preview = activity_log::merge(&archive, imported, "import:second:2026-11-11", false);
    CHECK(archive.size() == 2 && archive[0].seconds == 100);
    CHECK(preview.added == 2 && preview.kept == 2 && preview.replaced == 0 && preview.overlap_days == 2);

    auto st = activity_log::merge(&archive, imported, "import:second:2026-11-11");
    CHECK(st.added == 2 && st.kept == 2 && st.replaced == 0 && st.overlap_days == 2);
    CHECK(archive.size() == 4);
    CHECK(archive[0].seconds == 100 && archive[0].source == activity_log::CONSOLE);   // the console stays
    CHECK(archive[1].seconds == 200 && archive[1].source == "import:first:2026-11-10");   // the first import stays
    CHECK(archive[2].date == "2026-11-03" && archive[2].account.empty() && archive[2].source == "import:second:2026-11-11");
    CHECK(archive[3].account == "Ana");

    // The console reading wins over an import and over itself, once its figure differs.
    const std::vector<Row> console = {
        row("2026-11-02", ID_A, "Star Meadow", "", 250),   // over the first import
        row("2026-11-01", ID_A, "Star Meadow", "", 100),   // the same figure: nothing to do
        row("2026-11-03", ID_A, "Star Meadow", "", 310),   // over the second import
    };
    auto cs = activity_log::merge(&archive, console, activity_log::CONSOLE);
    CHECK(cs.replaced == 2 && cs.kept == 1 && cs.added == 0);
    CHECK(archive[1].seconds == 250 && archive[1].source == activity_log::CONSOLE);
    CHECK(archive[2].seconds == 310 && archive[2].source == activity_log::CONSOLE);

    // Running the same import again changes nothing.
    auto again = activity_log::merge(&archive, imported, "import:second:2026-11-11");
    CHECK(again.added == 0 && archive.size() == 4);
}

static void test_merge_games()
{
    std::vector<Row> archive = { row("2026-11-01", ID_A, "Star Meadow", "", 100, activity_log::CONSOLE) };

    // A name alone is matched on its exact name against a game with an ID.
    auto st = activity_log::merge(&archive, { row("2026-11-01", "", "Star Meadow", "", 5),
                                              row("2026-11-02", "", "Star Meadow", "", 7),
                                              row("2026-11-02", "", "star meadow", "", 9) },   // not exact: a game of its own
                                  "import:a:2026-11-10");
    CHECK(st.kept == 1 && st.added == 2 && st.adopted == 1);
    CHECK(archive.size() == 3);
    // Sorted by date, then game (a name-only game before an ID).
    CHECK(archive[1].title_id.empty() && archive[1].name == "star meadow" && archive[1].seconds == 9);
    CHECK(archive[2].title_id == ID_A && archive[2].date == "2026-11-02" && archive[2].seconds == 7);

    // An unknown name stays a game of its own, and a later import finding its ID gives it to the archive's row.
    auto st2 = activity_log::merge(&archive, { row("2026-11-05", ID_B, "Rally Dash", "", 1) }, "import:b:2026-11-11");
    CHECK(st2.added == 1);
    std::vector<Row> only_name = { row("2026-11-06", "", "Rally Dash", "", 4) };
    auto st3 = activity_log::merge(&only_name, { row("2026-11-07", ID_B, "Rally Dash", "", 2) }, "import:c:2026-11-12");
    CHECK(st3.added == 1 && st3.adopted == 1 && only_name[0].title_id == ID_B);

    // A name seen with two IDs is ambiguous: a name-only row takes neither.
    std::vector<Row> amb = { row("2026-11-01", ID_A, "Twin", "", 1, activity_log::CONSOLE),
                             row("2026-11-01", ID_B, "Twin", "", 2, activity_log::CONSOLE) };
    auto st4 = activity_log::merge(&amb, { row("2026-11-01", "", "Twin", "", 3) }, "import:d:2026-11-13");
    CHECK(st4.added == 1 && st4.adopted == 0 && amb.size() == 3);
}

int main()
{
    test_json_basics();
    test_schema();
    test_unknown_fields();
    test_csv();
    test_skipped_rows();
    test_repeated_rows_are_added_up();
    test_limits();
    test_round_trip();
    test_merge_duplicates_rule();
    test_merge_games();
    return CHECK_DONE("activity_log read, skip, limit, round-trip and merge assertions passed");
}
