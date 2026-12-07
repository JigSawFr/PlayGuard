// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/week_budget_logic.hpp"

#include <algorithm>
#include <cstdlib>

#include "util/date.hpp"
#include "util/week_start.hpp"

namespace week_budget_logic
{

namespace
{

constexpr const char* LEDGER_SCHEMA_KEY = "schema=";

uint32_t seconds_of(const std::vector<DaySpent>& v, const std::string& date)
{
    for (const DaySpent& d : v)
        if (d.date == date) return d.seconds;
    return 0;
}

// The newest valid date of the ledger, leaving out those more than
// LEDGER_FUTURE_DAYS after `limit` ("" or not a date: none left out).
uint32_t newest_ledger_date_seen(const std::vector<DaySpent>& v, std::string* date, const std::string& limit = "")
{
    uint32_t n = 0;
    const std::string last = date::parse_valid(limit) ? date::add_days(limit, LEDGER_FUTURE_DAYS) : std::string();
    for (const DaySpent& d : v) {
        if (!date::parse_valid(d.date)) continue;
        if (!last.empty() && d.date > last) continue;
        if (date->empty() || d.date > *date) *date = d.date;
        n++;
    }
    return n;
}

}   // namespace

Ledger parse_ledger(const std::string& text)
{
    Ledger l;
    size_t pos = 0;
    int schema = 1;
    std::vector<DaySpent> days;
    while (pos <= text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        if (line.rfind(LEDGER_SCHEMA_KEY, 0) == 0) {
            schema = static_cast<int>(std::strtol(line.c_str() + 7, nullptr, 10));
            continue;
        }
        const size_t eq = line.find('=');
        DaySpent d;
        if (eq == std::string::npos) {
            l.unknown.push_back(line);
            continue;
        }
        d.date = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);
        char* tail = nullptr;
        const long v = std::strtol(value.c_str(), &tail, 10);
        if (!date::parse_valid(d.date) || value.empty() || *tail != '\0' || v < 0 || v > 86400L * 2) {
            l.unknown.push_back(line);
            continue;
        }
        d.seconds = static_cast<uint32_t>(v);
        days.push_back(d);
    }
    if (schema > LEDGER_SCHEMA) {
        l.newer = true;
        l.unknown.clear();
        return l;
    }
    for (const DaySpent& d : days) ledger_note(l, d.date, d.seconds);
    return l;
}

std::string format_ledger(const Ledger& l)
{
    if (l.newer) return "";
    std::string out = std::string(LEDGER_SCHEMA_KEY) + std::to_string(LEDGER_SCHEMA) + "\n";
    for (const DaySpent& d : l.days) out += d.date + "=" + std::to_string(d.seconds) + "\n";
    for (const std::string& u : l.unknown) out += u + "\n";
    return out;
}

void ledger_note(Ledger& l, const std::string& date, uint32_t seconds)
{
    if (!date::parse_valid(date)) return;
    auto it = std::find_if(l.days.begin(), l.days.end(), [&](const DaySpent& d) { return d.date == date; });
    if (it != l.days.end()) {
        it->seconds = std::max(it->seconds, seconds);
    } else {
        l.days.push_back({ date, seconds });
        std::sort(l.days.begin(), l.days.end(), [](const DaySpent& a, const DaySpent& b) { return a.date < b.date; });
    }
    while (l.days.size() > LEDGER_KEEP) l.days.erase(l.days.begin());
}

Plan plan(const Input& in)
{
    Plan p;
    for (int d = 0; d < 7; d++) p.effective[d] = std::min<uint16_t>(in.nominal[d], NOLIMIT);

    // The date the rules count from: never before one the ledger has seen, so
    // a clock set back cannot give the week's budget back.
    std::string newest;
    newest_ledger_date_seen(in.ledger, &newest, in.today);
    std::string day = in.today;
    if (!date::parse_valid(day)) {
        if (newest.empty() || in.budget_min == 0) return p;   // no date at all
        day = newest;
    }
    if (!newest.empty() && day < newest) {
        day = newest;
        p.clock_back = true;
    }
    if (in.budget_min == 0) return p;
    if (in.block_all) {
        p.suspended = true;
        return p;
    }

    const int wday = date::weekday(day);
    const int first = (in.first_day >= 0 && in.first_day <= 6) ? in.first_day : 1;
    const int place = week_start::place(wday, first);
    p.week_start = date::add_days(day, -place);
    p.week_end = date::add_days(p.week_start, 6);
    if (p.week_start.empty() || p.week_end.empty()) return p;

    const uint32_t budget_s = static_cast<uint32_t>(std::min<uint16_t>(in.budget_min, BUDGET_MAX)) * 60u;

    // W: the days of this week before today, the larger of the ledger and the
    // journal (the journal counts every account and homebrew, the ledger the
    // console's counter): never more than the budget is given back.
    uint32_t before = 0;
    for (int i = 0; i < place; i++) {
        const std::string d = date::add_days(p.week_start, i);
        before += std::max(seconds_of(in.ledger, d), seconds_of(in.journal, d));
    }
    // Today: the counter, and what the ledger already holds for the date (the
    // console zeroes its counter when the clock is changed).
    uint32_t today = seconds_of(in.ledger, day);
    if (in.spent_today_ok) today = std::max(today, in.spent_today_s);
    p.played_before_s = before;
    p.played_week_s = before + today;

    const uint32_t left_before_s = budget_s > before ? budget_s - before : 0;
    const uint32_t left_now_s = budget_s > p.played_week_s ? budget_s - p.played_week_s : 0;
    p.left_min = static_cast<int>(left_now_s / 60u);
    p.exhausted = left_now_s < 60u;
    p.active = true;

    for (int i = 0; i < 7; i++) {
        const int d = week_start::day_at(i, first);
        const uint16_t nominal = std::min<uint16_t>(in.nominal[d], NOLIMIT);
        uint32_t v;
        if (i < place) {
            v = nominal;   // gone by: back next week with its own limit
        } else if (i == place) {
            v = std::min<uint32_t>(nominal, left_before_s / 60u);
            if (in.block_today) v = 0;
            else v = std::min<uint32_t>(NOLIMIT, v + in.extra_today_min);
        } else {
            v = std::min<uint32_t>(nominal, left_now_s / 60u);
        }
        p.effective[d] = static_cast<uint16_t>(v);
        p.lowered[d] = v < nominal;
        if (in.current) {
            const int cur = in.current[d];
            const int diff = cur - static_cast<int>(v);
            // A day to come is only rewritten once its limit falls by a step
            // (or rises at all); today and gone-by days follow the rule at once.
            if (i > place && diff > 0 && diff < AHEAD_STEP_MIN) p.write[d] = false;
            else p.write[d] = diff != 0;
        }
    }
    return p;
}

int taken_off_min(const Plan& p, const Input& in, int weekday)
{
    if (weekday < 0 || weekday > 6 || !p.active) return 0;
    const int nominal = std::min<uint16_t>(in.nominal[weekday], NOLIMIT);
    return std::max(0, nominal - static_cast<int>(p.effective[weekday]));
}

OrderResult order(const rules_file::Rules& current, uint16_t minutes, const uint16_t console_week[7], bool week_ok,
                  int first_day)
{
    OrderResult out;
    if (current.newer) {
        out.status = OrderStatus::Newer;
        return out;
    }
    if (minutes > BUDGET_MAX) {
        out.status = OrderStatus::OutOfRange;
        return out;
    }
    const bool had = current.valid && current.active;
    if ((had ? current.week_budget_min : 0) == minutes) return out;   // Same
    out.rules = current;
    if (!had) {
        if (!week_ok) {
            out.status = OrderStatus::NoWeek;
            return out;
        }
        out.rules.valid = true;
        for (int d = 0; d < 7; d++) out.rules.nominal[d] = std::min<uint16_t>(console_week[d], NOLIMIT);
    }
    out.rules.week_budget_min = minutes;
    out.rules.week_first_day = first_day;
    out.rules.active = minutes > 0 || (out.rules.breaks_interval_min > 0 && out.rules.breaks_pause_min > 0);
    out.status = OrderStatus::Changed;
    return out;
}

}   // namespace week_budget_logic
