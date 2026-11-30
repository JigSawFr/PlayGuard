// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_archive.hpp"

#include <cstdint>
#include <string>
#include <vector>

#include "core/local_time.h"
#include "sim/sim_games.h"
#include "util/activity_archive.hpp"
#include "util/paths.hpp"
#include "util/title_id.hpp"

namespace
{
constexpr int DAYS = 120;   // the oldest made-up day, counted back from today
constexpr int FIRST = 7;    // the last six days are the console's reading

// The same number for the same game and day, whatever the run.
uint32_t mix(uint64_t id, int day)
{
    uint64_t x = id * 0x9E3779B97F4A7C15ULL + (uint64_t)day * 0xBF58476D1CE4E5B9ULL;
    x ^= x >> 29;
    x *= 0x94D049BB133111EBULL;
    x ^= x >> 32;
    return (uint32_t)x;
}
}   // namespace

void sim_seed_activity_archive()
{
    const std::string dir = paths::nand_dir() + "/activity";
    if (!paths::list_files(dir, ".json").empty()) return;

    u64 now = 0;
    time_local_now(&now, nullptr);
    const TimeRule* rule = time_console_rule();
    LocalTime today;
    if (!now || !rule || !rule->to_local(rule->ctx, now, &today)) return;
    const int64_t base = date::days_from_civil(date::Ymd{ today.year, today.month, today.day });

    std::vector<activity_log::Row> rows;
    for (size_t i = 0; i < SIM_GAME_COUNT; i++) {
        const SimGame& g = SIM_GAMES[i];
        if (!g.played || !g.name[0] || !g.play.total_min) continue;
        // The games played the most are played most days; the rest now and then.
        const uint32_t often = g.play.total_min > 2000 ? 55 : g.play.total_min > 500 ? 35 : 15;
        for (int d = FIRST; d <= DAYS; d++) {
            const uint32_t r = mix(g.id, d);
            const date::Ymd day = date::civil_from_days(base - d);
            const int wday = (int)((base - d + 4) % 7);   // 0 = Sunday (1970-01-01 was a Thursday)
            const uint32_t chance = often + ((wday == 0 || wday == 6) ? 25 : 0);
            if (r % 100 >= chance) continue;
            const uint64_t seconds = (uint64_t)(15 + (r >> 8) % 105) * 60;   // 15 min to 2 h
            activity_log::Row all;
            all.date     = date::format(day);
            all.title_id = title_id::text(g.id);
            for (char& c : all.title_id)
                if (c >= 'A' && c <= 'F') c = (char)(c - 'A' + 'a');
            all.name    = g.name;
            all.seconds = seconds;
            all.source  = activity_log::CONSOLE;
            rows.push_back(all);
            // Alice 2/3 of it, Léo 1/3, as the Activity tab's accounts.
            all.account = "Alice";
            all.seconds = seconds * 2 / 3;
            rows.push_back(all);
            all.account = "Léo";
            all.seconds = seconds - seconds * 2 / 3;
            rows.push_back(all);
        }
    }
    const activity_archive::Outcome out = activity_archive::record(dir, rows);
    (void)out;

    // A spreadsheet from "another console", older than the archive: dates
    // made up, one game by its name alone, a line that is no date.
    std::string csv = "date;name;seconds\n";
    size_t named = 0;
    for (size_t i = 0; i < SIM_GAME_COUNT && named < 2; i++) {
        const SimGame& g = SIM_GAMES[i];
        if (!g.played || !g.name[0] || !g.play.total_min) continue;
        named++;
        for (int d = 0; d < 25; d++) {
            if (mix(g.id, 1000 + d) % 100 >= 45) continue;
            csv += date::format(date::civil_from_days(base - 150 + d)) + ";" + g.name + ";" +
                   std::to_string((15 + mix(g.id, 2000 + d) % 90) * 60) + "\n";
        }
    }
    csv += "last spring;Broken line;60\n";
    std::string error;
    if (paths::ensure_dir(paths::data_dir() + "/import"))
        (void)paths::atomic_write(paths::data_dir() + "/import/old-console.csv", csv, &error);
}
