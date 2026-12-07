// Host tests for source/util/rules_store.cpp: nand/<system>/rules.json on the
// SD card, read and written whole. No file reads as no rules; a written file
// reads back; a write keeps the keys this version does not know; a file from a
// newer schema is never written over; an unusable file reads as absent.
#include "check.h"
#include "temp_dir.hpp"

#include <string>

#include "util/paths.hpp"
#include "util/rules_store.hpp"

static rules_file::Rules sample()
{
    rules_file::Rules r;
    r.valid = true;
    r.active = true;
    for (int i = 0; i < 7; i++) r.nominal[i] = (uint16_t)(30 + i);
    r.week_budget_min = 240;
    return r;
}

static void test_path()
{
    CHECK(rules_store::file() == paths::nand_dir() + "/rules.json");
}

static void test_missing()
{
    TempDir tmp("rules_store_missing", TempDir::Enter);
    const rules_file::Rules r = rules_store::load();
    CHECK(!r.valid && !r.newer);
}

static void test_round_trip()
{
    TempDir tmp("rules_store_rt", TempDir::Enter);
    std::string err;
    CHECK(rules_store::save(sample(), &err));
    CHECK(err.empty());
    const rules_file::Rules r = rules_store::load();
    CHECK(r.valid && !r.newer && r.active);
    CHECK(r.nominal[0] == 30 && r.nominal[6] == 36 && r.week_budget_min == 240);
    // Written again over itself: the same rules.
    CHECK(rules_store::save(r, &err));
    CHECK(rules_store::load().week_budget_min == 240);
}

static void test_keeps_unknown_keys()
{
    TempDir tmp("rules_store_keep", TempDir::Enter);
    CHECK(paths::ensure_dir(paths::nand_dir()));
    CHECK(paths::atomic_write(rules_store::file(),
        R"({"schema":1,"nominal":[1,1,1,1,1,1,1],"future_key":{"a":[1,2]}})", nullptr));
    rules_file::Rules r = rules_store::load();
    CHECK(r.valid);
    r.week_budget_min = 90;
    CHECK(rules_store::save(r));
    std::string text;
    CHECK(paths::read_file(rules_store::file(), text));
    CHECK(text.find("future_key") != std::string::npos);
    CHECK(rules_store::load().week_budget_min == 90);
}

static void test_newer_never_overwritten()
{
    TempDir tmp("rules_store_newer", TempDir::Enter);
    CHECK(paths::ensure_dir(paths::nand_dir()));
    const std::string newer = R"({"schema":99,"nominal":[1,1,1,1,1,1,1]})";
    CHECK(paths::atomic_write(rules_store::file(), newer, nullptr));
    rules_file::Rules r = rules_store::load();
    CHECK(!r.valid && r.newer);
    std::string err;
    CHECK(!rules_store::save(r, &err));
    CHECK(!err.empty());
    std::string text;
    CHECK(paths::read_file(rules_store::file(), text));
    CHECK(text == newer);
}

static void test_unusable()
{
    TempDir tmp("rules_store_bad", TempDir::Enter);
    CHECK(paths::ensure_dir(paths::nand_dir()));
    for (const char* bad : {"", "not json", "{}", R"({"schema":1,"nominal":[1,2,3]})", R"({"schema":0,"nominal":[1,1,1,1,1,1,1]})"}) {
        CHECK(paths::atomic_write(rules_store::file(), bad, nullptr));
        CHECK(!rules_store::load().valid);
    }
}

int main()
{
    test_path();
    test_missing();
    test_round_trip();
    test_keeps_unknown_keys();
    test_newer_never_overwritten();
    test_unusable();
    CHECK_DONE("rules_store");
}
