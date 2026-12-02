// Host tests for source/action/break_logic.cpp: the eye-care pauses.
#include "check.h"

#include "action/break_logic.hpp"

using namespace break_logic;

static Settings cfg(int i = 30, int p = 5)
{
    Settings s;
    s.enabled = true;
    s.interval_min = i;
    s.pause_min = p;
    return s;
}

// The agent's cadence: a reading every 60 s of the clock.
static Step at(State& st, const Settings& s, uint32_t limit, uint32_t played, uint64_t clock)
{
    return step(st, s, limit, Reading{played, clock});
}

int main()
{
    // Validity.
    CHECK(valid(cfg()));
    CHECK(valid(cfg(2, 1)));      // short blocks are for trying the pauses (developer mode offers them)
    CHECK(!valid(cfg(1, 1)));
    CHECK(!valid(cfg(241, 5)));
    CHECK(!valid(cfg(30, 0)));
    CHECK(!valid(cfg(30, 61)));
    CHECK(!valid(cfg(10, 10)));   // a pause as long as the block

    // rules.json: read, write, keep what is not ours.
    {
        auto j = nlohmann::json::parse(R"({"schema":1,"x":7,"breaks":{"interval":45,"pause":10,"later":true}})");
        const Settings s = from_json(j);
        CHECK(s.enabled && s.interval_min == 45 && s.pause_min == 10);
        Settings t = s;
        t.interval_min = 60;
        to_json(j, t);
        CHECK(j["breaks"]["interval"] == 60 && j["breaks"]["later"] == true && j["x"] == 7);
        t.enabled = false;
        to_json(j, t);
        CHECK(!j.contains("breaks") && j["x"] == 7);
    }
    CHECK(!from_json(nlohmann::json::parse("{}")).enabled);
    CHECK(!from_json(nlohmann::json::parse(R"({"breaks":5})")).enabled);
    CHECK(!from_json(nlohmann::json::parse(R"({"breaks":{"interval":30}})")).enabled);
    CHECK(!from_json(nlohmann::json::parse(R"({"breaks":{"interval":"30","pause":5}})")).enabled);
    CHECK(!from_json(nlohmann::json::parse(R"({"breaks":{"interval":2,"pause":5}})")).enabled);
    CHECK(!from_json(nlohmann::json::parse(R"({"breaks":{"interval":10,"pause":10}})")).enabled);
    CHECK(!from_json(nlohmann::json::parse("[1]")).enabled);

    // Conditions.
    CHECK(blocked(true, true) == Block::None);
    CHECK(blocked(false, true) == Block::SuspendMode);
    CHECK(blocked(false, false) == Block::SuspendMode);   // the mode is said first
    CHECK(blocked(true, false) == Block::AlarmOff);

    // 2 h a day in blocks of 30 min: the first alarm at 30 min.
    {
        State st;
        const Settings s = cfg(30, 5);
        Step r = at(st, s, 120, 0, 1000);
        CHECK(r.rule && r.alarm_s == 1800 && r.limit_min == 30 && r.event == Event::None);
        // Playing: nothing changes.
        r = at(st, s, 120, 60, 1060);
        CHECK(r.alarm_s == 1800 && r.event == Event::None);
        CHECK(next_in_s(st, s, 120, 60) == 1740);
        // A pause of 5 min (the play time stays) restarts the block there.
        r = at(st, s, 120, 60, 1120);   // 60 s idle
        CHECK(r.event == Event::None && r.alarm_s == 1800);
        r = at(st, s, 120, 60, 1360);   // 300 s idle
        CHECK(r.event == Event::Paused && r.alarm_s == 60 + 1800 && r.limit_min == 31);
        // One event per pause.
        r = at(st, s, 120, 60, 1420);
        CHECK(r.event == Event::None && r.alarm_s == 1860);
    }

    // A pause too short does not count.
    {
        State st;
        const Settings s = cfg(30, 5);
        at(st, s, 120, 0, 0);
        at(st, s, 120, 600, 600);
        Step r = at(st, s, 120, 600, 840);   // 240 s idle
        CHECK(r.event == Event::None && r.alarm_s == 1800);
        r = at(st, s, 120, 660, 900);        // played again: the idle time starts over
        r = at(st, s, 120, 660, 1140);
        CHECK(r.event == Event::None && r.alarm_s == 1800);
    }

    // A long sleep is one reading: seen at the first reading after the wake.
    {
        State st;
        const Settings s = cfg(30, 5);
        at(st, s, 120, 0, 0);
        at(st, s, 120, 1200, 1200);
        Step r = at(st, s, 120, 1200, 1200 + 3 * 3600);
        CHECK(r.event == Event::Paused && r.alarm_s == 1200 + 1800);
    }

    // Nothing played since the block began: a pause changes nothing.
    {
        State st;
        const Settings s = cfg(30, 5);
        at(st, s, 120, 100, 0);
        Step r = at(st, s, 120, 100, 600);
        CHECK(r.event == Event::None && r.alarm_s == 1900);
    }

    // The alarm is written as whole minutes, rounded up: a reading between the
    // alarm and that minute is not yet "played on past it" (the console has not
    // spoken), so the limit stays (same rule as the agent's).
    {
        State st;
        const Settings s = cfg(30, 5);
        Step r = at(st, s, 1440, 1234, 1000);   // alarm 3034, written as 51 min = 3060
        CHECK(r.alarm_s == 3034 && r.limit_min == 51);
        r = at(st, s, 1440, 3040, 1000 + 1806);
        CHECK(r.event == Event::None && r.alarm_s == 3034 && r.limit_min == 51);
        r = at(st, s, 1440, 3061, 1000 + 1827);
        CHECK(r.event == Event::Continued && r.alarm_s == 3061 + 1800 && r.limit_min == 82);
    }

    // Playing on past the alarm: the reminder comes back I minutes later.
    {
        State st;
        const Settings s = cfg(30, 5);
        at(st, s, 120, 0, 0);
        at(st, s, 120, 1800, 1800);   // the alarm: the console speaks
        Step r = at(st, s, 120, 1860, 1860);
        CHECK(r.event == Event::Continued && r.alarm_s == 1860 + 1800 && r.limit_min == 61);
        r = at(st, s, 120, 1920, 1920);
        CHECK(r.event == Event::None && r.alarm_s == 3660);
    }

    // The block reaches the day's limit: the rule is gone.
    {
        State st;
        const Settings s = cfg(30, 5);
        at(st, s, 40, 0, 0);
        Step r = at(st, s, 40, 1800, 1800);
        CHECK(r.rule && r.alarm_s == 1800);
        r = at(st, s, 40, 1860, 1860);   // continued: A = min(40 min, 31 + 30) = E
        CHECK(r.event == Event::Continued && !r.rule && r.alarm_s == 2400 && r.limit_min == 40);
        CHECK(next_in_s(st, s, 40, 1860) == 0);
        // Past E nothing more happens.
        r = at(st, s, 40, 2460, 2460);
        CHECK(r.event == Event::None && !r.rule);
    }

    // A weekly rule lowers E: the alarm follows it.
    {
        State st;
        const Settings s = cfg(30, 5);
        at(st, s, 120, 0, 0);
        Step r = at(st, s, 20, 60, 60);
        CHECK(!r.rule && r.alarm_s == 1200);
    }

    // No limit (1440): the pauses go on all day.
    {
        State st;
        const Settings s = cfg(30, 5);
        Step r = at(st, s, 1440, 0, 0);
        CHECK(r.rule && r.alarm_s == 1800);
    }

    // The interval changed: the alarm follows at once, the block is the same.
    {
        State st;
        at(st, cfg(30, 5), 120, 0, 0);
        at(st, cfg(30, 5), 120, 600, 600);
        Step r = at(st, cfg(45, 5), 120, 660, 660);
        CHECK(r.alarm_s == 2700);
    }

    // A new day: the play time went back.
    {
        State st;
        const Settings s = cfg(30, 5);
        at(st, s, 120, 0, 0);
        at(st, s, 120, 3000, 3000);
        Step r = at(st, s, 120, 0, 3060);
        CHECK(r.event == Event::NewDay && r.alarm_s == 1800);
    }

    // A clock that did not move does not make a pause.
    {
        State st;
        const Settings s = cfg(30, 5);
        at(st, s, 120, 0, 100);
        at(st, s, 120, 600, 700);
        Step r = at(st, s, 120, 600, 700);
        CHECK(r.event == Event::None);
        r = at(st, s, 120, 600, 650);   // never back
        CHECK(r.event == Event::None);
    }

    // Orders from Home Assistant, as the agent takes them.
    {
        Settings s;   // off
        CHECK(apply_pause(s, 10) == OrderResult::BreaksOff && !s.enabled);
        CHECK(apply_interval(s, 45) == OrderResult::Applied && s.enabled && s.interval_min == 45 && s.pause_min == 5);
        CHECK(apply_pause(s, 15) == OrderResult::Applied && s.pause_min == 15);
        CHECK(apply_pause(s, 45) == OrderResult::OutOfRange && s.pause_min == 15);   // unchanged
        CHECK(apply_interval(s, 10) == OrderResult::OutOfRange && s.interval_min == 45);   // the pause is longer
        CHECK(apply_interval(s, 60) == OrderResult::Applied && s.interval_min == 60 && s.pause_min == 15);
        CHECK(apply_interval(s, 0) == OrderResult::Applied && !s.enabled);
        Settings t;   // turned on with an interval of 5: the pause is shorter
        CHECK(apply_interval(t, 5) == OrderResult::Applied && t.pause_min == 4);
        Settings u = cfg(30, 20);   // an interval that would not exceed the pause
        CHECK(apply_interval(u, 15) == OrderResult::OutOfRange && u.interval_min == 30);
    }

    // rules.json written with the settings.
    {
        const uint16_t week[7] = { 60, 60, 60, 60, 60, 60, 1440 };
        const std::string file = R"({"schema":1,"active":true,"nominal":[30,30,30,30,30,30,90],"week_budget_min":300,"x":[1]})";
        // On: the other keys stay, the week is the file's, not the console's.
        Write w = rules_with(file, cfg(45, 10), week, true);
        CHECK(w.status == Write::Status::Ok);
        const Settings back = from_json(nlohmann::json::parse(w.text));
        CHECK(back.enabled && back.interval_min == 45 && back.pause_min == 10);
        CHECK(w.text.find("\"x\":[1]") != std::string::npos && w.text.find("\"week_budget_min\":300") != std::string::npos);
        CHECK(w.text.find("[30,30,30,30,30,30,90]") != std::string::npos);
        // The same again, or off from off: nothing to write.
        CHECK(rules_with(w.text, cfg(45, 10), week, true).text.empty());
        Settings off;
        CHECK(rules_with(file, off, week, true).text.empty());
        // Off removes the key.
        CHECK(rules_with(w.text, off, week, true).text.find("breaks") == std::string::npos);
        // No file: started from the console's week only to turn the pauses on.
        w = rules_with("", cfg(30, 5), week, true);
        CHECK(w.status == Write::Status::Ok && w.text.find("[60,60,60,60,60,60,1440]") != std::string::npos);
        CHECK(w.text.find("\"active\":true") != std::string::npos);
        CHECK(rules_with("", off, week, true).text.empty() && rules_with("", off, week, true).status == Write::Status::Ok);
        CHECK(rules_with("", cfg(30, 5), week, false).status == Write::Status::NoWeek);
        // A damaged file: restarted, the keys it had kept.
        w = rules_with(R"({"schema":1,"y":2})", cfg(30, 5), week, true);
        CHECK(w.status == Write::Status::Ok && w.text.find("\"y\":2") != std::string::npos);
        // A newer schema is never written over.
        CHECK(rules_with(R"({"schema":2,"nominal":[1,1,1,1,1,1,1]})", cfg(30, 5), week, true).status == Write::Status::Newer);
    }

    CHECK_DONE("break_logic");
}
