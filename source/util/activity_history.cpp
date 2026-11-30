// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/activity_history.hpp"

#include <algorithm>
#include <cstdio>

namespace activity_history
{

namespace
{
// A date's one figure for one game, before it is added to the game.
struct Cell
{
    bool     has_all = false;
    uint64_t all = 0, all_import = 0;
    uint64_t each = 0, each_import = 0;   // the accounts' rows added up
};

std::string key_of(const activity_log::Row& r)
{
    return r.title_id.empty() ? "n:" + r.name : r.title_id;
}

std::string lower_id(uint64_t id)
{
    char buf[17];
    std::snprintf(buf, sizeof buf, "%016llx", (unsigned long long)id);
    return buf;
}

void add_to(Totals& t, uint64_t seconds, uint64_t imported, bool this_year)
{
    t.seconds += seconds;
    t.imported_s += imported;
    if (this_year) {
        t.year_s += seconds;
        t.year_imported_s += imported;
    }
}

void add_month(std::vector<MonthTotal>& months, int year, int month, uint64_t seconds)
{
    for (MonthTotal& m : months)
        if (m.year == year && m.month == month) {
            m.seconds += seconds;
            return;
        }
    months.push_back({ year, month, seconds });
}

void sort_months(std::vector<MonthTotal>& months)
{
    std::sort(months.begin(), months.end(), [](const MonthTotal& a, const MonthTotal& b) {
        return a.year != b.year ? a.year < b.year : a.month < b.month;
    });
}

void add_totals(Totals& to, const Totals& from)
{
    to.seconds += from.seconds;
    to.year_s += from.year_s;
    to.imported_s += from.imported_s;
    to.year_imported_s += from.year_imported_s;
}
}   // namespace

bool is_import(const std::string& source)
{
    return source.rfind("import:", 0) == 0;
}

History build(const std::vector<activity_log::Row>& archive, const std::string& account, const date::Ymd& today)
{
    History h;
    h.account = account;
    h.today = today;

    // Per game, per date.
    std::map<std::string, std::map<std::string, Cell>> cells;
    std::map<std::string, Game> games;
    std::map<std::string, std::string> name_date;
    for (const activity_log::Row& r : archive) {
        date::Ymd d;
        if (!date::parse_valid(r.date, &d) || r.seconds == 0) continue;
        if (!account.empty() && r.account != account) continue;
        const std::string key = key_of(r);
        Game& g = games[key];
        if (g.title_id.empty()) g.title_id = r.title_id;
        if (!r.name.empty() && r.date >= name_date[key]) {
            g.name = r.name;
            name_date[key] = r.date;
        }
        Cell& c = cells[key][r.date];
        const uint64_t imported = is_import(r.source) ? r.seconds : 0;
        if (account.empty() && r.account.empty()) {
            c.has_all = true;
            c.all += r.seconds;
            c.all_import += imported;
        } else {
            c.each += r.seconds;
            c.each_import += imported;
        }
    }

    for (auto& [key, by_date] : cells) {
        Game& g = games[key];
        for (const auto& [day, c] : by_date) {
            const uint64_t s  = c.has_all ? c.all : c.each;
            const uint64_t im = c.has_all ? c.all_import : c.each_import;
            if (s == 0) continue;
            date::Ymd d;
            date::parse_valid(day, &d);
            const bool year = d.year == today.year;
            add_to(g.totals, s, im, year);
            add_to(h.totals, s, im, year);
            add_month(g.months, d.year, d.month, s);
            if (h.first.empty() || day < h.first) h.first = day;
            if (h.last.empty() || day > h.last) h.last = day;
        }
    }

    // A game known by its name only joins the most played game of that name
    // that has a title ID (an import's row for a game also read here).
    std::map<std::string, std::string> titled;   // name -> key of the most played titled game
    for (auto& [key, g] : games) {
        if (g.title_id.empty() || g.name.empty()) continue;
        auto it = titled.find(g.name);
        if (it == titled.end() || g.totals.seconds > games[it->second].totals.seconds) titled[g.name] = key;
    }
    for (auto it = games.begin(); it != games.end();) {
        Game& g = it->second;
        auto into = g.title_id.empty() ? titled.find(g.name) : titled.end();
        if (into == titled.end()) {
            ++it;
            continue;
        }
        Game& to = games[into->second];
        add_totals(to.totals, g.totals);
        for (const MonthTotal& m : g.months) add_month(to.months, m.year, m.month, m.seconds);
        it = games.erase(it);
    }

    for (auto& [key, g] : games) {
        if (g.totals.seconds == 0) continue;
        sort_months(g.months);
        h.games.push_back(std::move(g));
    }
    // Most played first; a tie by name, then title ID, so the order is stable.
    std::sort(h.games.begin(), h.games.end(), [](const Game& a, const Game& b) {
        if (a.totals.seconds != b.totals.seconds) return a.totals.seconds > b.totals.seconds;
        return a.name != b.name ? a.name < b.name : a.title_id < b.title_id;
    });
    for (size_t i = 0; i < h.games.size(); i++) {
        if (!h.games[i].title_id.empty()) h.by_id[h.games[i].title_id] = i;
        else h.by_name[h.games[i].name] = i;
    }
    return h;
}

Totals History::figures(uint64_t app_id, const std::string& name) const
{
    Totals t;
    if (auto it = by_id.find(lower_id(app_id)); it != by_id.end()) add_totals(t, games[it->second].totals);
    if (!name.empty())
        if (auto it = by_name.find(name); it != by_name.end()) add_totals(t, games[it->second].totals);
    return t;
}

std::vector<MonthTotal> History::months(uint64_t app_id, const std::string& name) const
{
    std::vector<MonthTotal> out;
    auto take = [&](size_t i) {
        for (const MonthTotal& m : games[i].months) add_month(out, m.year, m.month, m.seconds);
    };
    if (auto it = by_id.find(lower_id(app_id)); it != by_id.end()) take(it->second);
    if (!name.empty())
        if (auto it = by_name.find(name); it != by_name.end()) take(it->second);
    sort_months(out);
    return out;
}

std::vector<const Game*> History::unmatched(const std::vector<Known>& known) const
{
    std::vector<bool> used(games.size(), false);
    for (const Known& k : known) {
        if (auto it = by_id.find(lower_id(k.app_id)); it != by_id.end()) used[it->second] = true;
        if (!k.name.empty())
            if (auto it = by_name.find(k.name); it != by_name.end()) used[it->second] = true;
    }
    std::vector<const Game*> out;
    for (size_t i = 0; i < games.size(); i++)
        if (!used[i]) out.push_back(&games[i]);
    return out;
}

int History::days_since_first() const
{
    date::Ymd f;
    if (first.empty() || !date::parse_valid(first, &f)) return 0;
    return (int)(date::days_from_civil(today) - date::days_from_civil(f)) + 1;
}

int History::days_this_year() const
{
    const int64_t jan1 = date::days_from_civil(date::Ymd{ today.year, 1, 1 });
    int64_t start = jan1;
    date::Ymd f;
    if (!first.empty() && date::parse_valid(first, &f) && f.year == today.year) start = std::max(start, date::days_from_civil(f));
    return (int)(date::days_from_civil(today) - start) + 1;
}

}   // namespace activity_history
