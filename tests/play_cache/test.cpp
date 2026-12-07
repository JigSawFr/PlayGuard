// Host tests for util/play_cache.hpp: the cached play data's file and the
// shift of its day windows.
#include "check.h"
#include <cstdio>
#include <cstring>
#include <memory>

#include "util/play_cache.hpp"

int main()
{
    auto s = std::make_unique<PlayStats>();
    std::memset(s.get(), 0, sizeof *s);
    s->windows_ok = true;
    s->now = 1760000000;
    for (int k = 0; k < 7; k++) s->day_wday[k] = (u8)((3 - k + 7) % 7);   // today: Wednesday
    s->count = 2;
    std::strcpy(s->games[0].name, "Game A");
    s->games[0].app_id = 0x0100000000010000ULL;
    s->games[0].totals_ok = true;
    s->games[0].total_s = 99999;
    for (int k = 0; k < 7; k++) s->games[0].day_s[k] = 100 * (k + 1);   // 100 today … 700 six days ago
    s->games[0].today_s = 100;
    s->games[0].week_s = 2800;
    s->games[1].app_id = 0x0100000000020000ULL;
    s->games[1].day_s[6] = 60;
    s->games[1].week_s = 60;
    s->prev_week_ok = true;
    s->prev_week_s = 4321;
    s->month_ok = true;
    s->games[0].month_s = 9000;
    s->hours_ok = true;
    s->hours.hour_s[0][17] = 1800;
    s->hours.sessions = 3;

    // Round trip; only the games held are written.
    const std::string bytes = play_cache::encode(*s);
    CHECK(bytes.size() < sizeof(PlayStats) / 10);
    auto back = std::make_unique<PlayStats>();
    CHECK(play_cache::decode(bytes, *back));
    CHECK(back->count == 2 && back->now == s->now && back->windows_ok);
    CHECK(back->prev_week_ok && back->prev_week_s == 4321);
    CHECK(back->month_ok && back->games[0].month_s == 9000);
    CHECK(back->hours_ok && back->hours.hour_s[0][17] == 1800 && back->hours.sessions == 3);
    CHECK(std::strcmp(back->games[0].name, "Game A") == 0 && back->games[0].total_s == 99999);
    CHECK(back->games[1].day_s[6] == 60);

    // A broken or foreign file is refused.
    CHECK(!play_cache::decode("", *back));
    CHECK(!play_cache::decode(bytes.substr(0, bytes.size() - 1), *back));
    std::string other = bytes;
    other[0] = 'X';
    CHECK(!play_cache::decode(other, *back));
    other = bytes;
    other[4] = 9;   // version
    CHECK(!play_cache::decode(other, *back));

    // Two days later: today and yesterday empty, the rest moved back.
    CHECK(play_cache::decode(bytes, *back));
    play_cache::shift_days(*back, 2);
    const GameStat& a = back->games[0];
    CHECK(a.day_s[0] == 0 && a.day_s[1] == 0 && a.day_s[2] == 100 && a.day_s[6] == 500);
    CHECK(a.today_s == 0 && a.week_s == 100 + 200 + 300 + 400 + 500);
    CHECK(!back->prev_week_ok);   // the week before is not known day by day
    CHECK(!back->month_ok && !back->hours_ok);   // nor the month and the hours
    CHECK(back->games[1].week_s == 0);
    CHECK(back->day_wday[0] == 5 && back->day_wday[2] == 3 && back->day_wday[6] == 6);   // Friday first
    CHECK(a.total_s == 99999);   // all time untouched

    // A week or more: nothing in the windows. The same day: unchanged.
    CHECK(play_cache::decode(bytes, *back));
    play_cache::shift_days(*back, 9);
    CHECK(back->windows_ok && back->games[0].week_s == 0 && back->games[0].today_s == 0);
    CHECK(play_cache::decode(bytes, *back));
    play_cache::shift_days(*back, 0);
    CHECK(back->games[0].week_s == 2800 && back->prev_week_ok);

    // Values a screen would index with or add up, out of range: a damaged
    // file, read as absent (and the output cleared).
    {
        auto bad = std::make_unique<PlayStats>();
        *bad = *s;
        bad->day_wday[3] = 200;
        CHECK(!play_cache::decode(play_cache::encode(*bad), *back) && back->count == 0);
        *bad = *s;
        bad->games[0].week_s = 0xFFFFFFFFu;
        CHECK(!play_cache::decode(play_cache::encode(*bad), *back));
        *bad = *s;
        bad->games[1].day_s[2] = 4000000000u;
        CHECK(!play_cache::decode(play_cache::encode(*bad), *back));
        *bad = *s;
        bad->hours.hour_s[6][23] = 4000000000u;
        CHECK(!play_cache::decode(play_cache::encode(*bad), *back));
        *bad = *s;
        bad->hours.longest_day = 7;
        CHECK(!play_cache::decode(play_cache::encode(*bad), *back));
        *bad = *s;
        bad->prev_week_s = 0xFFFFFFFFu;
        CHECK(!play_cache::decode(play_cache::encode(*bad), *back));
        CHECK(play_cache::decode(play_cache::encode(*s), *back));   // the real one still reads
    }

    // The clock went back: the windows are not shown.
    play_cache::shift_days(*back, -1);
    CHECK(!back->windows_ok);
    // Midnight passed while the read was in memory: advance() moves the
    // windows once and dates the read now, a second call finds nothing to do.
    CHECK(play_cache::decode(bytes, *back));
    back->now = 1000;
    CHECK(play_cache::advance(*back, 1, 90000));
    CHECK(back->now == 90000 && back->games[0].day_s[0] == 0 && back->games[0].day_s[1] == 100);
    CHECK(back->games[0].today_s == 0);
    // The same day, a clock gone back, windows already unusable: untouched.
    CHECK(!play_cache::advance(*back, 0, 95000) && back->now == 90000);
    CHECK(!play_cache::advance(*back, -1, 95000) && back->windows_ok);
    back->windows_ok = false;
    CHECK(!play_cache::advance(*back, 1, 95000) && back->now == 90000);
    return CHECK_DONE("play_cache assertions passed");
}
