// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/activity_archive.hpp"
#include "util/klog.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <mutex>

#include "util/paths.hpp"
#include "util/title_id.hpp"

namespace activity_archive
{

namespace
{
std::mutex s_lock;

std::string lower_id(uint64_t id)
{
    std::string s = title_id::text(id);
    for (char& c : s)
        if (c >= 'A' && c <= 'F') c = (char)(c - 'A' + 'a');
    return s;
}

// "2026.json" -> 2026; 0 for any other name.
int year_of(const std::string& name)
{
    if (name.size() != 9 || name.compare(4, 5, ".json") != 0) return 0;
    int y = 0;
    for (int i = 0; i < 4; i++) {
        if (name[i] < '0' || name[i] > '9') return 0;
        y = y * 10 + (name[i] - '0');
    }
    return y;
}

void note(Outcome& out, const std::string& why)
{
    out.refused++;
    klog::warn("archive", "activity archive: {}", why);
    if (out.error.empty()) out.error = why;
}
}   // namespace

bool recordable(const PlayStats& s)
{
    return !R_FAILED(s.rc) && !R_FAILED(s.events_rc) && s.windows_ok && !s.approximate && s.now != 0;
}

std::vector<activity_log::Row> day_rows(const PlayStats& s, const date::Ymd& today, const std::string& account,
                                        const std::function<std::string(const GameStat&)>& name_of)
{
    std::vector<activity_log::Row> rows;
    const int64_t base = date::days_from_civil(today);
    for (uint32_t i = 0; i < s.count && i < PLAYSTATS_MAX; i++) {
        const GameStat& g = s.games[i];
        for (int k = 1; k < 7; k++) {
            if (!g.day_s[k]) continue;
            activity_log::Row r;
            r.date     = date::format(date::civil_from_days(base - k));
            r.title_id = lower_id(g.app_id);
            r.name     = name_of ? name_of(g) : std::string();
            if (r.name.size() > activity_log::MAX_NAME) r.name.resize(activity_log::MAX_NAME);
            r.account = account.substr(0, activity_log::MAX_ACCOUNT);
            r.seconds = g.day_s[k];
            r.source  = activity_log::CONSOLE;
            rows.push_back(std::move(r));
        }
    }
    return rows;
}

std::string file_for(const std::string& dir, int year)
{
    char name[16];
    std::snprintf(name, sizeof name, "%04d.json", year);
    return dir + "/" + name;
}

Outcome record(const std::string& dir, const std::vector<activity_log::Row>& rows, const std::string& source)
{
    Outcome out;
    if (rows.empty()) return out;
    std::map<int, std::vector<activity_log::Row>> by_year;
    for (const activity_log::Row& r : rows) {
        if (!activity_log::plausible_date(r.date) || r.seconds > activity_log::MAX_SECONDS) {
            out.dropped++;   // never a "0000.json" or a "9999.json" that load_all would not read
            continue;
        }
        by_year[static_cast<int>(std::strtol(r.date.substr(0, 4).c_str(), nullptr, 10))].push_back(r);
    }

    std::lock_guard<std::mutex> lock(s_lock);
    for (auto& [year, incoming] : by_year) {
        const std::string path = file_for(dir, year);
        activity_log::Document doc;
        std::string text;
        const bool there = paths::read_file(path, text);
        if (!there && paths::exists_or_pending(path)) {
            note(out, "not read, left as it is: " + path);   // there, but not readable: never taken for none
            continue;
        }
        if (there) {
            const activity_log::Status st = activity_log::parse_json(text, &doc);
            if (st == activity_log::Status::Newer) {
                note(out, "newer schema in " + path);
                continue;
            }
            if (st == activity_log::Status::TooBig || st == activity_log::Status::TooManyRows) {
                note(out, "too big: " + path);
                continue;
            }
            if (st == activity_log::Status::Unreadable) {
                if (!paths::put_aside(path)) {
                    note(out, "unreadable and not put aside: " + path);
                    continue;
                }
                klog::warn("archive", "unreadable {} put aside as .bad, a new year file starts", path);
                doc = activity_log::Document();
            }
        }
        if (doc.source.empty()) doc.source = "PlayGuard";
        const activity_log::MergeStats st = activity_log::merge(&doc.rows, incoming, source);
        if (there && st.added == 0 && st.replaced == 0) {
            klog::verbose("archive", "{}: nothing new to add ({} rows offered)", path, incoming.size());
            continue;
        }
        std::string body = activity_log::write_json(doc);
        if (body.size() > activity_log::MAX_BYTES || doc.rows.size() > activity_log::MAX_ROWS) {
            note(out, "the year is full: " + path);
            continue;
        }
        std::string error;
        if (!paths::ensure_dir(dir) || !paths::atomic_write(path, body, &error)) {
            note(out, "not written: " + path + " " + error);
            continue;
        }
        klog::info("archive", "{} written: {} rows added, {} replaced (source {})", path, st.added, st.replaced, source);
        out.added += st.added;
        out.replaced += st.replaced;
        out.files++;
    }
    if (out.dropped) klog::debug("archive", "{} rows dropped: dates outside 0001-9999", out.dropped);
    return out;
}

Outcome load_all(const std::string& dir, std::vector<activity_log::Row>* rows)
{
    Outcome out;
    rows->clear();
    std::lock_guard<std::mutex> lock(s_lock);
    for (const std::string& name : paths::list_files(dir, ".json")) {
        if (!year_of(name)) continue;
        std::string text;
        activity_log::Document doc;
        if (!paths::read_file(dir + "/" + name, text) || activity_log::parse_json(text, &doc) != activity_log::Status::Ok) {
            note(out, "not read: " + name);
            continue;
        }
        klog::verbose("archive", "{} read: {} rows", name, doc.rows.size());
        for (activity_log::Row& r : doc.rows) rows->push_back(std::move(r));
        out.files++;
    }
    activity_log::sort_rows(rows);
    return out;
}

std::string batch_source(const std::string& file, const date::Ymd& day)
{
    std::string name = file.substr(0, 64);
    for (char& c : name)
        if (c == ':' || (unsigned char)c < 0x20) c = '_';
    return std::string("import:") + name + ":" + date::format(day);
}

Preview preview(const std::vector<activity_log::Row>& archive, const activity_log::Document& doc, const std::string& source)
{
    Preview p;
    p.rows    = doc.rows.size();
    p.skipped = doc.skipped_total();
    std::set<std::string> games;
    for (const activity_log::Row& r : doc.rows) {
        games.insert(r.title_id.empty() ? "n:" + r.name : "t:" + r.title_id);
        p.seconds += r.seconds;
        if (p.first.empty() || r.date < p.first) p.first = r.date;
        if (p.last.empty() || r.date > p.last) p.last = r.date;
    }
    p.games = games.size();
    std::vector<activity_log::Row> copy = archive;
    p.merge = activity_log::merge(&copy, doc.rows, source, false);
    return p;
}

std::vector<Batch> batches(const std::vector<activity_log::Row>& archive)
{
    std::map<std::string, Batch> by;
    for (const activity_log::Row& r : archive) {
        if (r.source.empty() || r.source == activity_log::CONSOLE) continue;
        Batch& b = by[r.source];
        b.source = r.source;
        b.rows++;
        b.seconds += r.seconds;
        if (b.first.empty() || r.date < b.first) b.first = r.date;
        if (b.last.empty() || r.date > b.last) b.last = r.date;
    }
    std::vector<Batch> out;
    for (auto& [k, b] : by) out.push_back(std::move(b));
    return out;
}

Outcome remove_batch(const std::string& dir, const std::string& source, size_t* removed)
{
    Outcome out;
    if (removed) *removed = 0;
    std::lock_guard<std::mutex> lock(s_lock);
    for (const std::string& name : paths::list_files(dir, ".json")) {
        if (!year_of(name)) continue;
        const std::string path = dir + "/" + name;
        std::string text;
        activity_log::Document doc;
        if (!paths::read_file(path, text) || activity_log::parse_json(text, &doc) != activity_log::Status::Ok) {
            note(out, "not read: " + name);
            continue;
        }
        const size_t before = doc.rows.size();
        doc.rows.erase(std::remove_if(doc.rows.begin(), doc.rows.end(),
                                      [&](const activity_log::Row& r) { return r.source == source; }),
                       doc.rows.end());
        if (doc.rows.size() == before) continue;
        std::string error;
        if (!paths::atomic_write(path, activity_log::write_json(doc), &error)) {
            note(out, "not written: " + path + " " + error);
            continue;
        }
        klog::info("archive", "{}: {} rows of source {} removed", path, before - doc.rows.size(), source);
        if (removed) *removed += before - doc.rows.size();
        out.files++;
    }
    return out;
}

std::string journal_text(const std::vector<activity_log::Row>& rows, bool json)
{
    if (!json) return activity_log::write_csv(rows);
    activity_log::Document doc;
    doc.source = "PlayGuard";
    doc.rows   = rows;
    return activity_log::write_json(doc);
}

table_export::Table journal_table(const std::vector<activity_log::Row>& rows, const JournalText& text)
{
    table_export::Table t;
    t.title    = text.title;
    t.subtitle = text.subtitle;
    t.sheet    = text.sheet;
    t.columns  = {
        { "date", text.date, false },
        { "name", text.game, false },
        { "title_id", text.id, false },
        { "account", text.account, false },
        { "seconds", text.seconds, true },
    };
    for (const activity_log::Row& r : rows)
        t.rows.push_back({ r.date, r.name, r.title_id, r.account, std::to_string(r.seconds) });
    return t;
}

}   // namespace activity_archive
