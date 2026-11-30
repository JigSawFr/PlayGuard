// break_logic — the eye-care pauses: after I minutes of play in a row the
// console asks for a pause, without any UI or console call, so the host tests
// can run it (tests/break_logic).
//
// The console only knows one limit per day, so the pause is a limit used as an
// alarm: the agent arms A = min(E, t0 + I) as the day's limit, E being the
// day's effective limit and t0 the play time at the start of the block. At
// t = A the console says time is up. A pause is the play time (1952) not moving
// for at least P minutes, whatever the reason (sleep, HOME menu, console off):
// the block starts again at t0 = t. Playing on past A starts a new block there
// (the reminder comes back I minutes later). When A reaches E the rule is
// gone: it is the day's limit, in the mode the parent set.
//
// rules.json (docs/contributing/formats.md) carries the settings as
//     "breaks": {"interval": 30, "pause": 5}
// minutes both; no "breaks" key (or an invalid one) is off. The agent reads
// the same keys (boreale-link, sync_rules).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>

#include <aurore/extern/nlohmann/json.hpp>

namespace break_logic
{

constexpr int kMinInterval = 5;     // minutes of play in a row, least and most
constexpr int kMaxInterval = 240;
constexpr int kMinPause = 1;        // minutes of rest, least and most
constexpr int kMaxPause = 60;
constexpr uint32_t kDayEndS = 24 * 3600;   // the console's "no limit" (1440 min)

struct Settings
{
    bool enabled = false;
    int interval_min = 30;
    int pause_min = 5;
};

// Usable: an interval and a pause in range, the pause shorter than the interval.
bool valid(const Settings& s);

// Reads "breaks" of a rules.json document; anything unusable is off.
Settings from_json(const nlohmann::json& rules);
// Writes the settings into the document, keeping every other key (a newer
// version's too). Off removes the key.
void to_json(nlohmann::json& rules, const Settings& s);

// Why the pauses cannot work now, in the order the screen says it.
enum class Block
{
    None,
    SuspendMode,   // the timer suspends play: the console would stop the game at each pause
    AlarmOff,      // the end-of-time alarm is off (1458 alarm_off): no message would show
};
Block blocked(bool warn_only, bool alarm_on);

// What the rule remembers between two readings.
struct State
{
    bool started = false;
    uint32_t t0_s = 0;        // play time at the start of the block
    uint32_t last_s = 0;      // play time at the last reading
    uint64_t last_at_s = 0;   // the clock at the last reading
    uint32_t idle_s = 0;      // time the play time has not moved
    bool rested = false;      // the pause was counted for this stretch of idleness
};

struct Reading
{
    uint32_t played_s;   // today's play time (1952)
    uint64_t at_s;       // a clock in seconds, never going back (the same one each reading)
};

enum class Event
{
    None,
    Paused,      // a pause of at least P minutes: a new block starts
    Continued,   // played on past the alarm: a new block starts there
    NewDay,      // the play time went back (a new day): start again
};

struct Step
{
    Event event = Event::None;
    bool rule = false;       // the alarm is below the day's limit: the console is to be given limit_min
    uint32_t alarm_s = 0;    // A, the end of the block (the day's limit when no rule)
    uint32_t limit_min = 0;  // A as the console's limit, in whole minutes, rounded up
};

// One reading. `limit_min` is the day's effective limit E (1440 = none), the
// nominal one or the weekly rule's. `s` must be valid and enabled.
Step step(State& st, const Settings& s, uint32_t limit_min, const Reading& r);

// Seconds of play left before the alarm, 0 when it is not below the limit.
uint32_t next_in_s(const State& st, const Settings& s, uint32_t limit_min, uint32_t played_s);

}   // namespace break_logic
