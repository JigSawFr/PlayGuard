// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/history.hpp"
#include "util/klog.hpp"

#include <aurore/extern/nlohmann/json.hpp>
#include <climits>
#include <cstdio>

#include "util/backup.hpp"
#include "util/json_util.hpp"
#include "util/paths.hpp"

namespace history
{

namespace
{
size_t values_for(const std::string& kind)
{
    if (kind == "limits") return 7;
    if (kind == "custom") return 3;
    if (kind == "level" || kind == "org" || kind == "vr" || kind == "alarm" || kind == "time_up") return 1;
    return 0;
}

bool read_values(const nlohmann::json& j, const char* key, std::vector<int>& out)
{
    out.clear();
    auto it = j.find(key);
    if (it == j.end()) return true;   // events have none
    if (!it->is_array()) return false;
    for (const auto& v : *it) {
        // Read as 64-bit: a larger value is refused, never narrowed into a valid one.
        if (!v.is_number_integer()) return false;
        if (v.is_number_unsigned() && v.get<unsigned long long>() > (unsigned long long)INT_MAX) return false;
        const long long n = v.get<long long>();
        if (n < INT_MIN || n > INT_MAX) return false;
        out.push_back((int)n);
    }
    return true;
}

bool in(int v, int lo, int hi) { return v >= lo && v <= hi; }

// Each value is one the console takes for `kind` (the ranges a backup restore
// accepts), so an undo never writes a value from a damaged file.
bool values_ok(const std::string& kind, const std::vector<int>& v)
{
    for (size_t i = 0; i < v.size(); i++) {
        bool ok = false;
        if (kind == "limits") ok = in(v[i], 0, backup::MAX_DAY_MINUTES) || v[i] == backup::DAY_NO_LIMIT;
        else if (kind == "level") ok = in(v[i], 0, backup::MAX_LEVEL);
        else if (kind == "org") ok = in(v[i], 0, backup::MAX_RATING_ORG);
        else if (kind == "custom") ok = i == 0 ? in(v[i], 0, backup::MAX_RATING_AGE) : in(v[i], 0, 1);
        else if (kind == "vr" || kind == "alarm" || kind == "time_up") ok = in(v[i], 0, 1);
        if (!ok) return false;
    }
    return true;
}

// The entries in the file, and whether there is a file at all: one that is
// there but cannot be read or parsed is damaged, which is not the same as
// none (a new history must not silently replace it). *newer: a newer
// version wrote it (no entries, not damaged, never written over).
bool load_array(nlohmann::json& entries, bool* newer = nullptr, nlohmann::json* extra = nullptr)
{
    entries = nlohmann::json::array();
    if (extra) *extra = nlohmann::json::object();
    if (newer) *newer = false;
    std::string text;
    if (!paths::read_file(paths::history_file(), text)) return !paths::exists_or_pending(paths::history_file());   // missing: fine
    return json_util::parse_with(text, [&entries, newer, extra](const nlohmann::json& j) {
        if (json_util::newer_schema(j, SCHEMA)) {
            klog::warn("history", "history.json was written by a newer PlayGuard (schema above {}), read as empty, never written", SCHEMA);
            if (newer) *newer = true;
            return true;
        }
        const nlohmann::json* in = json_util::array_at(j, "entries");
        if (!in) {
            klog::warn("history", "history.json has no entries list");
            return false;
        }
        entries = *in;
        // The other top-level keys (a newer version's, a person's note) are kept.
        if (extra && j.is_object())
            for (auto it = j.begin(); it != j.end(); ++it)
                if (it.key() != "schema" && it.key() != "entries") (*extra)[it.key()] = it.value();
        return true;
    });
}

// The entries of the file's array, newest first; a damaged one is skipped.
std::vector<Entry> entries_of(const nlohmann::json& entries)
{
    std::vector<Entry> out;
    for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
        const nlohmann::json& j = *it;
        if (!j.is_object()) continue;
        Entry e;
        try {
            if (!j.contains("kind") || !j["kind"].is_string()) continue;
            e.kind   = j["kind"].get<std::string>();
            e.when   = j.value("when", std::string());
            e.source = j.value("source", std::string());
            e.detail = j.value("detail", std::string());
            e.result = j.value("result", std::string());
            e.version = j.value("version", std::string());
            e.dev     = j.value("dev", false);
            e.commit  = j.value("commit", std::string());
            e.pr      = j.value("pr", 0);
        } catch (...) {
            continue;   // a field of the wrong type
        }
        if (!read_values(j, "before", e.before) || !read_values(j, "after", e.after)) continue;
        out.push_back(e);
    }
    return out;
}
}   // namespace

Damage check(size_t* count)
{
    nlohmann::json entries;
    if (count) *count = 0;
    if (load_array(entries)) {
        if (count) *count = entries_of(entries).size();
        return Damage::None;
    }
    // Damaged or unreadable: put it aside as history.json.bad (its undo
    // values can still be read by hand; the previous .bad is kept as .bad.1)
    // and start again.
    const bool aside = paths::put_aside(paths::history_file());
    if (aside) klog::warn("history", "damaged history.json put aside as .bad, a new one starts");
    else klog::error("history", "damaged history.json could not be put aside, left as it is");
    return aside ? Damage::PutAside : Damage::Stuck;
}

bool written_by_newer()
{
    nlohmann::json entries;
    bool newer = false;
    load_array(entries, &newer);
    return newer;
}

bool append(const Entry& e, std::string* error, bool* put_aside)
{
    if (put_aside) *put_aside = false;
    nlohmann::json entries, extra;
    bool newer = false;
    if (!load_array(entries, &newer, &extra)) {
        // Should putting it aside fail, write nothing: it would overwrite the old file.
        if (check() != Damage::PutAside) {
            klog::error("history", "entry '{}' not recorded: the history could not be read, nor put aside", e.kind);
            if (error) *error = "the change history could not be read, nor put aside";
            return false;
        }
        if (put_aside) *put_aside = true;
    }
    if (newer) {
        klog::warn("history", "entry '{}' not recorded: the file belongs to a newer PlayGuard", e.kind);
        return true;   // a newer version's: left as it is
    }
    nlohmann::json j;
    j["when"]   = e.when;
    j["kind"]   = e.kind;
    j["source"] = e.source;
    j["detail"] = e.detail;
    if (!e.before.empty()) j["before"] = e.before;
    if (!e.after.empty()) j["after"] = e.after;
    if (!e.result.empty()) j["result"] = e.result;
    if (!e.version.empty()) j["version"] = e.version;
    if (e.dev) j["dev"] = true;
    if (!e.commit.empty()) j["commit"] = e.commit;
    if (e.pr > 0) j["pr"] = e.pr;
    entries.push_back(j);
    while (entries.size() > MAX_ENTRIES) {
        entries.erase(entries.begin());
        klog::debug("history", "oldest entry dropped: more than {} entries", MAX_ENTRIES);
    }
    // One change per line: 500 of them stay small (about 50 KB) and readable.
    std::string text = "{\n \"schema\": " + std::to_string(SCHEMA) + ",\n \"entries\": [";
    for (size_t i = 0; i < entries.size(); i++)
        text += (i ? ",\n  " : "\n  ") + entries[i].dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    text += entries.empty() ? "]" : "\n ]";
    for (auto it = extra.begin(); it != extra.end(); ++it)
        text += ",\n " + nlohmann::json(it.key()).dump() + ": " +
                it.value().dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    text += "\n}\n";
    if (!paths::ensure_dir(paths::nand_dir())) {
        klog::error("history", "entry '{}' not recorded: the data folder cannot be created", e.kind);
        if (error) *error = "cannot create the data folder";
        return false;
    }
    const bool written = paths::atomic_write(paths::history_file(), text, error);
    if (written) klog::info("history", "entry recorded: {} from {} ({} entries)", e.kind, e.source, entries.size());
    else klog::error("history", "entry '{}' not written{}", e.kind, error ? ": " + *error : std::string());
    return written;
}

std::vector<Entry> load()
{
    nlohmann::json entries;
    load_array(entries);   // damaged: shown empty; the next change puts it aside
    return entries_of(entries);
}

bool undoable(const Entry& e)
{
    const size_t n = values_for(e.kind);
    return n > 0 && e.result.empty() && e.before.size() == n && e.after.size() == n && values_ok(e.kind, e.before) &&
           values_ok(e.kind, e.after);
}

}   // namespace history
