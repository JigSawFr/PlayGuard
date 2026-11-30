// pt_log — the play-timer recorder of the developer tools: every 30 s while
// PlayGuard is open, one CSV line of what the play timer reports (pctl
// PtSample: 1006, 1453, 1455, 1458, 1454, 1952, 1459, 1954/1956/1957, 1960 and
// the 145601 block), in logs/play_timer/log.csv. Left running over midnight,
// or until the time is up, it answers what one report cannot: when the time
// spent resets, what 1459 says near the end (docs/parental-controls.md).
// This part is plain C++ (no libnx, no UI) for the host tests
// (tests/pt_log); action/pt_log_flow runs it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "core/pctl_ops.h"

namespace pt_log
{

// Past this size the file becomes log.old.csv (replacing the
// previous one) and a new one starts: two days at one line every 30 s.
constexpr size_t MAX_BYTES = 2 * 1024 * 1024;

std::string path();       // logs/play_timer/log.csv
std::string old_path();   // logs/play_timer/log.old.csv

// The first line of the file.
std::string header();

// What the line before held, so the two long hex columns (1459 and the
// block) are written only when they change: empty means "as above".
struct Previous
{
    std::string display, block;
};

// One line (ending in "\n") for the reading `s` taken at `posix` (user clock,
// UTC seconds), `local` being the same time as the console shows it
// ("2026-10-09 20:10:52"). A failed read is written "!" and its result code
// ("!0x0001188E"); times are in seconds, decimals only when not whole.
// `event`, the last column, says why this line was written when it was not
// the 30 s tick (an action of PlayGuard, the clock moving…), quoted as CSV
// needs.
std::string row(const std::string& local, uint64_t posix, const PtSample& s, Previous* prev,
                const std::string& event = "");

// The time spent (1952) against the time that went by (the user clock, in
// seconds) since the last reading: "play not counted for 1800 s" when 1952
// moved by CLOCK_NOT_COUNTED_MIN_S or more less than the clock did, whatever
// the reason (the console asleep, the HOME menu, a game closed). "" otherwise,
// on the first reading, when the reading failed, and when 1952 went down
// (the day's reset). Updates *last. A clock changed in System Settings reads
// the same way for as long as it moved forward: note it down.
constexpr int64_t NOT_COUNTED_MIN_S = 60;
struct Spent
{
    bool     known = false;
    uint64_t posix = 0, spent_s = 0;
};
std::string not_counted(Spent* last, uint64_t posix, const PtSample& s);

// The end of `text` (a CSV of this format) in at most `max_bytes`, cut at a
// line start, with the header line put back in front when it was cut off.
std::string tail(const std::string& text, size_t max_bytes);

// Appends `line` to path(), writing the header first in a new file, and moves
// the file to old_path() once it is over MAX_BYTES, or when it starts with
// another header (columns of an earlier version). False, and a short
// English reason in *error, when the SD card refused.
bool append(const std::string& line, std::string* error = nullptr);

}   // namespace pt_log
