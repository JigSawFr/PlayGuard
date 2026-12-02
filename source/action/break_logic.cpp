// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/break_logic.hpp"

#include <algorithm>

#include "util/rules_file.hpp"

namespace break_logic
{

namespace
{
uint32_t day_limit_s(uint32_t limit_min)
{
    return std::min<uint32_t>(limit_min, kDayEndS / 60) * 60;
}

// A = min(E, t0 + I), in seconds.
uint32_t alarm_for(uint32_t t0_s, const Settings& s, uint32_t limit_min)
{
    const uint64_t a = static_cast<uint64_t>(t0_s) + static_cast<uint64_t>(s.interval_min) * 60;
    return static_cast<uint32_t>(std::min<uint64_t>(a, day_limit_s(limit_min)));
}

// The limit the console holds for the alarm: whole minutes, rounded up. The
// console speaks only once the play time reaches it, so a block is over only
// past that, not past the alarm's second (the agent's rule).
uint32_t alarm_limit_s(uint32_t alarm_s)
{
    return (alarm_s + 59) / 60 * 60;
}

void begin_block(State& st, uint32_t played_s)
{
    st.t0_s = played_s;
    st.idle_s = 0;
}

Step make(const State& st, const Settings& s, uint32_t limit_min, Event ev)
{
    Step out;
    out.event = ev;
    out.alarm_s = alarm_for(st.t0_s, s, limit_min);
    out.rule = out.alarm_s < day_limit_s(limit_min);
    out.limit_min = (out.alarm_s + 59) / 60;
    return out;
}
}   // namespace

bool valid(const Settings& s)
{
    return s.interval_min >= kMinInterval && s.interval_min <= kMaxInterval && s.pause_min >= kMinPause &&
           s.pause_min <= kMaxPause && s.pause_min < s.interval_min;
}

Settings from_json(const nlohmann::json& rules)
{
    Settings s;
    if (!rules.is_object()) return s;
    const auto it = rules.find("breaks");
    if (it == rules.end() || !it->is_object()) return s;
    const auto interval = it->find("interval");
    const auto pause = it->find("pause");
    if (interval == it->end() || pause == it->end() || !interval->is_number_integer() || !pause->is_number_integer())
        return Settings();
    const int64_t i = interval->get<int64_t>();
    const int64_t p = pause->get<int64_t>();
    if (i < kMinInterval || i > kMaxInterval || p < kMinPause || p > kMaxPause) return Settings();
    s.interval_min = static_cast<int>(i);
    s.pause_min = static_cast<int>(p);
    s.enabled = valid(s);
    return s.enabled ? s : Settings();
}

void to_json(nlohmann::json& rules, const Settings& s)
{
    if (!rules.is_object()) return;
    if (!s.enabled || !valid(s)) {
        rules.erase("breaks");
        return;
    }
    nlohmann::json b = nlohmann::json::object();
    const auto old = rules.find("breaks");
    if (old != rules.end() && old->is_object()) b = *old;   // keep what a newer version added
    b["interval"] = s.interval_min;
    b["pause"] = s.pause_min;
    rules["breaks"] = b;
}

OrderResult apply_interval(Settings& s, int minutes)
{
    Settings n = s;
    if (minutes == 0) {
        n.enabled = false;
    } else {
        if (!n.enabled) n.pause_min = minutes > 5 ? 5 : minutes - 1;
        n.interval_min = minutes;
        n.enabled = true;
    }
    if (n.enabled && !valid(n)) return OrderResult::OutOfRange;
    s = n;
    return OrderResult::Applied;
}

OrderResult apply_pause(Settings& s, int minutes)
{
    if (!s.enabled) return OrderResult::BreaksOff;
    Settings n = s;
    n.pause_min = minutes;
    if (!valid(n)) return OrderResult::OutOfRange;
    s = n;
    return OrderResult::Applied;
}

Write rules_with(const std::string& text, const Settings& s, const uint16_t (&week)[7], bool week_ok)
{
    const bool on = s.enabled && valid(s);
    rules_file::Rules r = rules_file::parse(text);
    if (r.newer) return { Write::Status::Newer, "" };
    const bool had = r.valid;
    if (!had) {
        if (!on) return {};   // nothing to turn off
        if (!week_ok) return { Write::Status::NoWeek, "" };
        // Started from the console's week, keeping the keys of a file that was
        // there (r.raw), none otherwise.
        r.valid = true;
        r.active = true;
        for (int d = 0; d < 7; d++) r.nominal[d] = week[d];
    }
    const uint16_t interval = on ? static_cast<uint16_t>(s.interval_min) : 0;
    const uint16_t pause = on ? static_cast<uint16_t>(s.pause_min) : 0;
    if (had && interval == r.breaks_interval_min && pause == r.breaks_pause_min) return {};
    r.breaks_interval_min = interval;
    r.breaks_pause_min = pause;
    return { Write::Status::Ok, rules_file::format(r) };
}

Block blocked(bool warn_only, bool alarm_on)
{
    if (!warn_only) return Block::SuspendMode;
    if (!alarm_on) return Block::AlarmOff;
    return Block::None;
}

Step step(State& st, const Settings& s, uint32_t limit_min, const Reading& r)
{
    Event ev = Event::None;
    if (!st.started) {
        st.started = true;
        begin_block(st, r.played_s);
        st.rested = false;
    } else if (r.played_s < st.last_s) {
        // The play time went back: a new day.
        begin_block(st, r.played_s);
        st.rested = false;
        ev = Event::NewDay;
    } else {
        const uint64_t dt = r.at_s > st.last_at_s ? r.at_s - st.last_at_s : 0;
        if (r.played_s == st.last_s) {
            st.idle_s = static_cast<uint32_t>(std::min<uint64_t>(st.idle_s + dt, UINT32_MAX));
            if (!st.rested && st.idle_s >= static_cast<uint32_t>(s.pause_min) * 60) {
                st.rested = true;
                // A pause only matters when something was played since the last block began.
                if (r.played_s > st.t0_s) {
                    begin_block(st, r.played_s);
                    ev = Event::Paused;
                }
            }
        } else {
            st.idle_s = 0;
            st.rested = false;
            const uint32_t a = alarm_for(st.t0_s, s, limit_min);
            // Played on past the alarm, which is below the day's limit: the next one is I minutes on.
            if (a < day_limit_s(limit_min) && r.played_s > alarm_limit_s(a)) {
                begin_block(st, r.played_s);
                ev = Event::Continued;
            }
        }
    }
    st.last_s = r.played_s;
    st.last_at_s = r.at_s;
    return make(st, s, limit_min, ev);
}

uint32_t next_in_s(const State& st, const Settings& s, uint32_t limit_min, uint32_t played_s)
{
    const uint32_t a = alarm_for(st.t0_s, s, limit_min);
    if (a >= day_limit_s(limit_min) || played_s >= a) return 0;
    return a - played_s;
}

}   // namespace break_logic
