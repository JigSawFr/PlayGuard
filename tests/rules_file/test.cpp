// Host tests for source/util/rules_file.cpp: rules.json read with the schema
// rule (missing, newer, unknown field), and written back keeping what it does
// not know.
#include "check.h"

#include <string>

#include "util/rules_file.hpp"

using namespace rules_file;

static void test_reads()
{
    Rules r = parse(R"({"schema":1,"active":true,"nominal":[60,60,60,60,60,60,1440],"week_budget_min":300})");
    CHECK(r.valid && !r.newer && r.active);
    CHECK(r.nominal[0] == 60 && r.nominal[6] == 1440 && r.week_budget_min == 300);
    // The agent's minimal file: no budget.
    r = parse(R"({"schema":1,"nominal":[0,1,2,3,4,5,6]})");
    CHECK(r.valid && r.active && r.week_budget_min == 0 && r.nominal[6] == 6);
    r = parse(R"({"schema":1,"active":false,"nominal":[1,1,1,1,1,1,1],"week_budget_min":-4})");
    CHECK(r.valid && !r.active && r.week_budget_min == 0);
    r = parse(R"({"schema":1,"nominal":[1,1,1,1,1,1,1],"week_budget_min":99999})");
    CHECK(r.week_budget_min == 7 * 24 * 60);
}

static void test_first_day()
{
    Rules r = parse(R"({"schema":1,"nominal":[1,1,1,1,1,1,1],"week_budget_min":300,"week_first_day":0})");
    CHECK(r.valid && r.week_first_day == 0);
    // Absent, out of range or not a number: absent (the agent takes Monday).
    CHECK(parse(R"({"nominal":[1,1,1,1,1,1,1]})").week_first_day == -1);
    CHECK(parse(R"({"nominal":[1,1,1,1,1,1,1],"week_first_day":7})").week_first_day == -1);
    CHECK(parse(R"({"nominal":[1,1,1,1,1,1,1],"week_first_day":"1"})").week_first_day == -1);
    // Written when set, the key gone when not.
    r.week_first_day = 6;
    CHECK(parse(format(r)).week_first_day == 6);
    r.week_first_day = -1;
    CHECK(format(r).find("week_first_day") == std::string::npos);
}

static void test_schema()
{
    // No schema counts as 1.
    CHECK(parse(R"({"nominal":[1,1,1,1,1,1,1]})").valid);
    // A newer schema reads as absent, and is never written over.
    Rules n = parse(R"({"schema":2,"nominal":[1,1,1,1,1,1,1],"week_budget_min":60})");
    CHECK(!n.valid && n.newer && n.week_budget_min == 0);
    CHECK(format(n).empty());
    CHECK(!parse(R"({"schema":0,"nominal":[1,1,1,1,1,1,1]})").valid);
}

static void test_damaged()
{
    for (const char* t : { "", "nope", "[]", "{}", R"({"schema":1})", R"({"nominal":[1,2,3]})",
                           R"({"nominal":[1,1,1,1,1,1,1441]})", R"({"nominal":[1,1,1,1,1,1,-1]})",
                           R"({"nominal":[1,1,1,1,1,1,"a"]})", R"({"nominal":[1,1,1,1,1,1,1,1]})" }) {
        const Rules r = parse(t);
        CHECK(!r.valid && !r.newer);
    }
}

static void test_rewrite_keeps_unknown()
{
    Rules r = parse(R"({"schema":1,"nominal":[60,60,60,60,60,60,60],"breaks":{"every":45},"x":[1,2]})");
    CHECK(r.valid);
    r.week_budget_min = 240;
    r.nominal[2] = 30;
    const std::string out = format(r);
    const Rules back = parse(out);
    CHECK(back.valid && back.week_budget_min == 240 && back.nominal[2] == 30 && back.active);
    CHECK(out.find("\"breaks\":{\"every\":45}") != std::string::npos);
    CHECK(out.find("\"x\":[1,2]") != std::string::npos);
    // The budget switched off leaves no key behind.
    Rules off = back;
    off.week_budget_min = 0;
    CHECK(format(off).find("week_budget_min") == std::string::npos);
    // A rewrite of nothing read makes a fresh document.
    Rules fresh;
    for (int d = 0; d < 7; d++) fresh.nominal[d] = 90;
    CHECK(parse(format(fresh)).valid);
}

static void test_breaks()
{
    Rules r = parse(R"({"schema":1,"nominal":[60,60,60,60,60,60,1440],"breaks":{"interval":30,"pause":5,"x":1}})");
    CHECK(r.valid && r.breaks_interval_min == 30 && r.breaks_pause_min == 5);
    // Off: absent, or unusable (out of range, pause not shorter, not numbers).
    for (const char* b : { "", ",\"breaks\":{\"interval\":4,\"pause\":1}", ",\"breaks\":{\"interval\":241,\"pause\":5}",
                           ",\"breaks\":{\"interval\":30,\"pause\":0}", ",\"breaks\":{\"interval\":30,\"pause\":30}",
                           ",\"breaks\":{\"interval\":\"30\",\"pause\":5}", ",\"breaks\":7", ",\"breaks\":{\"every\":45}" }) {
        const Rules o = parse(std::string(R"({"schema":1,"nominal":[1,1,1,1,1,1,1])") + b + "}");
        CHECK(o.valid && o.breaks_interval_min == 0 && o.breaks_pause_min == 0);
    }
    // Written: the other keys stay, and what a newer version added to `breaks`.
    r.breaks_pause_min = 10;
    const std::string out = format(r);
    const Rules back = parse(out);
    CHECK(back.breaks_interval_min == 30 && back.breaks_pause_min == 10);
    CHECK(out.find("\"x\":1") != std::string::npos);
    // Off removes the key; a file with no change keeps even an unusable one.
    Rules off = back;
    off.breaks_interval_min = off.breaks_pause_min = 0;
    CHECK(format(off).find("breaks") == std::string::npos);
    Rules odd = parse(R"({"schema":1,"nominal":[1,1,1,1,1,1,1],"breaks":{"every":45}})");
    CHECK(format(odd).find("\"every\":45") != std::string::npos);
    // On from nothing.
    Rules fresh = parse(R"({"schema":1,"nominal":[1,1,1,1,1,1,1]})");
    fresh.breaks_interval_min = 45;
    fresh.breaks_pause_min = 5;
    CHECK(parse(format(fresh)).breaks_interval_min == 45);
}

int main()
{
    test_breaks();
    test_reads();
    test_first_day();
    test_schema();
    test_damaged();
    test_rewrite_keeps_unknown();
    CHECK_DONE("rules_file");
}
