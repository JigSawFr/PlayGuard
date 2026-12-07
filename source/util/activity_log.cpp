// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/activity_log.hpp"

#include <algorithm>
#include <cctype>
#include <set>
#include <unordered_map>

#include "util/date.hpp"
#include "util/json_util.hpp"
#include "util/klog.hpp"

namespace activity_log
{

bool plausible_date(const std::string& date)
{
    date::Ymd d;
    return date::parse_valid(date, &d) && d.year >= MIN_YEAR && d.year <= MAX_YEAR;
}

namespace
{
using nlohmann::json;

// ---- a row as read, before it is checked -----------------------------------

struct Raw
{
    std::string date, title_id, name, account, source;
    bool        has_seconds = false, has_minutes = false;
    bool        bad_number = false;   // a time that is there but is not a whole number ≥ 0
    uint64_t    seconds = 0, minutes = 0;
    std::string extra;
};

std::string trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) a++;
    while (b > a && std::isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}

std::string lower(std::string s)
{
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

bool is_hex16(const std::string& s)
{
    if (s.size() != 16) return false;
    return std::all_of(s.begin(), s.end(), [](char c) { return std::isxdigit((unsigned char)c) != 0; });
}

// Digits only, at most 15 of them (no overflow, nothing near MAX_SECONDS lost).
bool parse_uint(const std::string& s, uint64_t* out)
{
    if (s.empty() || s.size() > 15) return false;
    uint64_t v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + (uint64_t)(c - '0');
    }
    *out = v;
    return true;
}

// The row's checks, in the order a person would fix them.
bool validate(const Raw& raw, Row* out, Skip* why)
{
    Row r;
    r.date = raw.date;
    if (!plausible_date(r.date)) return *why = Skip::BadDate, false;
    r.title_id = lower(raw.title_id);
    r.name     = raw.name;
    r.account  = raw.account;
    if (r.title_id.empty() && r.name.empty()) return *why = Skip::NoGame, false;
    if (!r.title_id.empty() && !is_hex16(r.title_id)) return *why = Skip::BadTitleId, false;
    if (r.name.size() > MAX_NAME || r.account.size() > MAX_ACCOUNT) return *why = Skip::TooLong, false;
    if (raw.bad_number) return *why = Skip::BadSeconds, false;
    if (raw.has_seconds) r.seconds = raw.seconds;
    else if (raw.has_minutes && raw.minutes <= MAX_SECONDS / 60) r.seconds = raw.minutes * 60;
    else return *why = Skip::BadSeconds, false;
    if (r.seconds > MAX_SECONDS) return *why = Skip::BadSeconds, false;
    r.source = raw.source;
    r.extra  = raw.extra;
    *out     = std::move(r);
    return true;
}

// ---- games: a title ID, or an exact name -----------------------------------

// A name seen with a title ID gives that ID to a row that has only the name;
// a name seen with two IDs is ambiguous and gives none.
struct NameIndex
{
    std::unordered_map<std::string, std::string> id_of;   // "" = ambiguous

    void add(const std::vector<Row>& rows)
    {
        for (const Row& r : rows) {
            if (r.name.empty() || r.title_id.empty()) continue;
            auto it = id_of.find(r.name);
            if (it == id_of.end()) id_of.emplace(r.name, r.title_id);
            else if (it->second != r.title_id) it->second.clear();
        }
    }
    // The title ID a name-only row takes, "" when none.
    std::string id_for(const Row& r) const
    {
        if (!r.title_id.empty() || r.name.empty()) return std::string();
        auto it = id_of.find(r.name);
        return it == id_of.end() ? std::string() : it->second;
    }
    std::string game(const Row& r) const
    {
        const std::string id = r.title_id.empty() ? id_for(r) : r.title_id;
        return id.empty() ? "n:" + r.name : "t:" + id;
    }
};

std::string row_key(const Row& r, const NameIndex& idx)
{
    return r.date + '\x1f' + idx.game(r) + '\x1f' + r.account;
}

// A repeated date × game × account (a spreadsheet kept by hand, a long
// session split in two) is added up; names take the title ID they go with.
void fold(Document* doc)
{
    NameIndex idx;
    idx.add(doc->rows);
    std::vector<Row> out;
    std::unordered_map<std::string, size_t> at;
    for (Row& r : doc->rows) {
        const std::string id = idx.id_for(r);
        if (!id.empty()) r.title_id = id;
        const std::string key = row_key(r, idx);
        auto it = at.find(key);
        if (it == at.end()) {
            at.emplace(key, out.size());
            out.push_back(std::move(r));
            continue;
        }
        Row& first = out[it->second];
        first.seconds = std::min<uint64_t>(first.seconds + r.seconds, MAX_SECONDS);
        if (first.name.empty()) first.name = r.name;
        if (first.source.empty()) first.source = r.source;
        doc->summed++;
        klog::verbose("activity", "rows folded: {} added up to the row of {}", r.date, first.date);
    }
    klog::debug("activity", "rows folded: {} -> {} ({} added up)", doc->rows.size(), out.size(), doc->summed);
    doc->rows = std::move(out);
}

void clear(Document* doc) { *doc = Document(); }

std::string strip_bom(const std::string& s)
{
    return s.compare(0, 3, "\xEF\xBB\xBF") == 0 ? s.substr(3) : s;
}

// ---- JSON ------------------------------------------------------------------

// The text of an object holding the keys of `j` that are not in `known`.
std::string unknown_keys(const json& j, std::initializer_list<const char*> known)
{
    json extra = json::object();
    for (auto it = j.begin(); it != j.end(); ++it) {
        bool is_known = false;
        for (const char* k : known) is_known = is_known || it.key() == k;
        if (!is_known) extra[it.key()] = it.value();
    }
    return extra.empty() ? std::string() : extra.dump(-1, ' ', false, json::error_handler_t::replace);
}

// A time key: absent, a whole number ≥ 0 (read), or anything else (bad).
void read_time(const json& j, const char* key, bool* has, uint64_t* value, bool* bad)
{
    const auto it = j.find(key);
    if (it == j.end() || it->is_null()) return;
    if (it->is_number_unsigned()) {
        *has   = true;
        *value = it->get<uint64_t>();
        // Past the cap anyway; kept in range for the multiplication.
        if (*value > MAX_SECONDS * 2) *value = MAX_SECONDS * 2;
    } else {
        *bad = true;   // negative, fractional, text
    }
}

void read_row_json(const json& j, Document* doc)
{
    Skip why = Skip::NotARow;
    Row  row;
    if (!j.is_object()) {
        doc->skipped[(int)why]++;
        klog::verbose("activity", "JSON row skipped: not an object");
        return;
    }
    Raw raw;
    raw.date     = json_util::string_at(j, "date");
    raw.title_id = trim(json_util::string_at(j, "title_id"));
    raw.name     = json_util::string_at(j, "name");
    raw.account  = json_util::string_at(j, "account");
    raw.source   = json_util::string_at(j, "source");
    read_time(j, "seconds", &raw.has_seconds, &raw.seconds, &raw.bad_number);
    read_time(j, "minutes", &raw.has_minutes, &raw.minutes, &raw.bad_number);
    raw.extra = unknown_keys(j, { "date", "title_id", "name", "account", "seconds", "minutes", "source" });
    if (validate(raw, &row, &why)) doc->rows.push_back(std::move(row));
    else {
        doc->skipped[(int)why]++;
        klog::verbose("activity", "JSON row skipped: reason {} (date '{}')", (int)why, raw.date);
    }
}

// ---- CSV -------------------------------------------------------------------

// The next record of `t` from `pos` (quotes, "" for a quote, a separator or a
// line break inside quotes); false at the end of the text. A blank line gives
// an empty `fields`.
bool next_record(const std::string& t, size_t* pos, char sep, std::vector<std::string>* fields)
{
    fields->clear();
    size_t i = *pos;
    if (i >= t.size()) return false;
    std::string cur;
    bool in_quotes = false;
    for (; i < t.size(); i++) {
        const char c = t[i];
        if (in_quotes) {
            if (c == '"') {
                if (i + 1 < t.size() && t[i + 1] == '"') { cur += '"'; i++; }
                else in_quotes = false;
            } else {
                cur += c;
            }
        } else if (c == '"') {
            in_quotes = true;
        } else if (c == sep) {
            fields->push_back(trim(cur));
            cur.clear();
        } else if (c == '\n' || c == '\r') {
            if (c == '\r' && i + 1 < t.size() && t[i + 1] == '\n') i++;
            i++;
            break;
        } else {
            cur += c;
        }
    }
    fields->push_back(trim(cur));
    *pos = i;
    if (fields->size() == 1 && fields->front().empty()) fields->clear();   // a blank line
    return true;
}

// A name a spreadsheet would read as a formula is written with a leading `'`.
bool formula_start(char c) { return c == '=' || c == '+' || c == '-' || c == '@'; }

std::string unprotect(const std::string& s)
{
    return s.size() > 1 && s[0] == '\'' && formula_start(s[1]) ? s.substr(1) : s;
}

std::string csv_field(const std::string& s)
{
    std::string v = s;
    if (!v.empty() && (formula_start(v[0]) || v[0] == '\t')) v.insert(0, "'");
    if (v.find_first_of(",;\"\r\n") == std::string::npos && (v.empty() || (v.front() != ' ' && v.back() != ' '))) return v;
    std::string out = "\"";
    for (char c : v) {
        if (c == '"') out += '"';
        out += c;
    }
    return out + "\"";
}

// `,` or `;`, by what the header line holds more of.
char sniff_separator(const std::string& t)
{
    size_t commas = 0, semis = 0;
    for (char c : t) {
        if (c == '\n' || c == '\r') break;
        if (c == ',') commas++;
        else if (c == ';') semis++;
    }
    return semis > commas ? ';' : ',';
}
}   // namespace

size_t Document::skipped_total() const
{
    size_t n = 0;
    for (size_t k : skipped) n += k;
    return n;
}

Status parse_json(const std::string& text, Document* out)
{
    clear(out);
    if (text.size() > MAX_BYTES) {
        klog::warn("activity", "JSON import refused: {} bytes, above {}", text.size(), MAX_BYTES);
        return Status::TooBig;
    }
    json j;
    if (!json_util::parse(strip_bom(text), &j) || !j.is_object()) {
        klog::warn("activity", "JSON import refused: {} bytes are not a JSON object", text.size());
        return Status::Unreadable;
    }
    out->schema = (int)std::clamp<int64_t>(json_util::integer_or(j, "schema", 1), 0, 1000000);
    if (json_util::newer_schema(j, SCHEMA)) {
        klog::warn("activity", "JSON import refused: schema {} is newer than {}", out->schema, SCHEMA);
        return Status::Newer;
    }
    const json* rows = json_util::array_at(j, "rows");
    if (!rows) {
        klog::warn("activity", "JSON import refused: no 'rows' list");
        return Status::Unreadable;
    }
    if (rows->size() > MAX_ROWS) {
        klog::warn("activity", "JSON import refused: {} rows, above {}", rows->size(), MAX_ROWS);
        return Status::TooManyRows;
    }
    out->source = json_util::string_at(j, "source");
    out->extra  = unknown_keys(j, { "schema", "source", "rows" });
    out->rows.reserve(rows->size());
    for (const json& r : *rows) read_row_json(r, out);
    fold(out);
    klog::debug("activity", "JSON import read: schema {}, {} of {} rows kept, {} skipped, {} added up", out->schema,
                out->rows.size(), rows->size(), out->skipped_total(), out->summed);
    return Status::Ok;
}

Status parse_csv(const std::string& text, Document* out)
{
    clear(out);
    if (text.size() > MAX_BYTES) {
        klog::warn("activity", "CSV import refused: {} bytes, above {}", text.size(), MAX_BYTES);
        return Status::TooBig;
    }
    const std::string t = strip_bom(text);
    const char sep = sniff_separator(t);
    size_t pos = 0;
    std::vector<std::string> f;

    // The header: the first line that is not blank.
    std::vector<std::string> header;
    while (next_record(t, &pos, sep, &f)) {
        if (f.empty()) continue;
        for (std::string& h : f) h = lower(h);
        header = f;
        break;
    }
    auto col = [&](const char* name) {
        const auto it = std::find(header.begin(), header.end(), name);
        return it == header.end() ? -1 : (int)(it - header.begin());
    };
    const int c_date = col("date"), c_id = col("title_id"), c_name = col("name"), c_acc = col("account"),
              c_sec = col("seconds"), c_min = col("minutes"), c_src = col("source");
    if (c_date < 0 || (c_id < 0 && c_name < 0) || (c_sec < 0 && c_min < 0)) {
        klog::warn("activity", "CSV import refused: the header ({} columns) lacks a date, a game or a time column", header.size());
        return Status::Unreadable;
    }
    klog::debug("activity", "CSV header: {} columns, separator '{}'", header.size(), sep);

    auto cell = [&](int c) { return c >= 0 && (size_t)c < f.size() ? f[(size_t)c] : std::string(); };
    // An empty cell is absent; text that is not a whole number ≥ 0 is bad.
    auto time = [&](int c, bool* has, uint64_t* v, bool* bad) {
        const std::string s = cell(c);
        if (s.empty()) return;
        if (parse_uint(s, v)) *has = true;
        else *bad = true;
    };
    size_t records = 0;
    while (next_record(t, &pos, sep, &f)) {
        if (f.empty()) continue;
        if (++records > MAX_ROWS) {
            clear(out);
            klog::warn("activity", "CSV import refused: more than {} rows", MAX_ROWS);
            return Status::TooManyRows;
        }
        Raw raw;
        raw.date     = cell(c_date);
        raw.title_id = cell(c_id);
        raw.name     = unprotect(cell(c_name));
        raw.account  = unprotect(cell(c_acc));
        raw.source   = cell(c_src);
        time(c_sec, &raw.has_seconds, &raw.seconds, &raw.bad_number);
        time(c_min, &raw.has_minutes, &raw.minutes, &raw.bad_number);
        Row  row;
        Skip why = Skip::NotARow;
        if (validate(raw, &row, &why)) out->rows.push_back(std::move(row));
        else {
            out->skipped[(int)why]++;
            klog::verbose("activity", "CSV record {} skipped: reason {} (date '{}')", records, (int)why, raw.date);
        }
    }
    fold(out);
    klog::debug("activity", "CSV import read: {} of {} records kept, {} skipped, {} added up", out->rows.size(), records,
                out->skipped_total(), out->summed);
    return Status::Ok;
}

Status parse(const std::string& text, Document* out)
{
    const std::string t = strip_bom(text);
    size_t i = 0;
    while (i < t.size() && std::isspace((unsigned char)t[i])) i++;
    const bool json_text = i < t.size() && t[i] == '{';
    klog::debug("activity", "import of {} bytes read as {}", text.size(), json_text ? "JSON" : "CSV");
    return json_text ? parse_json(text, out) : parse_csv(text, out);
}

std::string write_json(const Document& doc)
{
    auto dump = [](const json& j) { return j.dump(-1, ' ', false, json::error_handler_t::replace); };
    std::string out = "{\n \"schema\": " + std::to_string(SCHEMA) + ",";
    if (!doc.source.empty()) out += "\n \"source\": " + dump(json(doc.source)) + ",";
    if (!doc.extra.empty()) {
        const json extra = json::parse(doc.extra, nullptr, false);
        if (extra.is_object())
            for (auto it = extra.begin(); it != extra.end(); ++it)
                out += "\n " + dump(json(it.key())) + ": " + dump(it.value()) + ",";
    }
    out += "\n \"rows\": [";
    for (size_t i = 0; i < doc.rows.size(); i++) {
        const Row& r = doc.rows[i];
        json j       = json::object();
        if (!r.extra.empty()) {
            const json extra = json::parse(r.extra, nullptr, false);
            if (extra.is_object()) j = extra;
        }
        j["date"] = r.date;
        if (!r.title_id.empty()) j["title_id"] = r.title_id;
        if (!r.name.empty()) j["name"] = r.name;
        if (!r.account.empty()) j["account"] = r.account;
        j["seconds"] = r.seconds;
        if (!r.source.empty() && r.source != doc.source) j["source"] = r.source;
        out += (i ? ",\n  " : "\n  ") + dump(j);
    }
    out += doc.rows.empty() ? "]\n}\n" : "\n ]\n}\n";
    klog::debug("activity", "JSON written: {} rows, {} bytes", doc.rows.size(), out.size());
    return out;
}

std::string write_csv(const std::vector<Row>& rows)
{
    std::string out = "date,title_id,name,account,seconds\n";
    for (const Row& r : rows)
        out += r.date + ',' + r.title_id + ',' + csv_field(r.name) + ',' + csv_field(r.account) + ',' +
               std::to_string(r.seconds) + '\n';
    klog::debug("activity", "CSV written: {} rows, {} bytes", rows.size(), out.size());
    return out;
}

void sort_rows(std::vector<Row>* rows)
{
    std::stable_sort(rows->begin(), rows->end(), [](const Row& a, const Row& b) {
        if (a.date != b.date) return a.date < b.date;
        const std::string ga = a.title_id.empty() ? "n:" + a.name : "t:" + a.title_id;
        const std::string gb = b.title_id.empty() ? "n:" + b.name : "t:" + b.title_id;
        if (ga != gb) return ga < gb;
        return a.account < b.account;
    });
}

MergeStats merge(std::vector<Row>* archive, const std::vector<Row>& incoming, const std::string& source, bool apply)
{
    MergeStats st;
    const bool from_console = source == CONSOLE;

    NameIndex idx;
    idx.add(*archive);
    idx.add(incoming);

    std::unordered_map<std::string, size_t> at;
    for (size_t i = 0; i < archive->size(); i++) at.emplace(row_key((*archive)[i], idx), i);

    std::set<std::string> overlap;
    std::vector<Row> added;
    std::unordered_map<std::string, size_t> added_at;   // rows of `incoming` added, for a repeated key
    for (const Row& in : incoming) {
        const std::string key = row_key(in, idx);
        auto it = at.find(key);
        if (it == at.end()) {
            auto again = added_at.find(key);
            if (again != added_at.end()) {   // twice in `incoming`: the first stays (a document folds them)
                st.kept++;
                continue;
            }
            added_at.emplace(key, added.size());
            Row r  = in;
            r.source = source;
            if (r.title_id.empty() && !idx.id_for(r).empty()) {
                r.title_id = idx.id_for(r);
                st.adopted++;
            }
            added.push_back(std::move(r));
            st.added++;
            continue;
        }
        overlap.insert(in.date);
        Row& have = (*archive)[it->second];
        if (!from_console) {
            st.kept++;
            continue;
        }
        if (have.seconds == in.seconds && have.source == CONSOLE) {
            st.kept++;   // nothing to change
            continue;
        }
        st.replaced++;
        if (apply) {
            have.seconds = in.seconds;
            have.source  = CONSOLE;
            if (have.name.empty()) have.name = in.name;
            if (have.title_id.empty()) have.title_id = in.title_id;
        }
    }
    st.overlap_days = overlap.size();
    klog::debug("activity", "merge from '{}' ({}): {} incoming into {} archived rows -> {} added, {} replaced, {} kept, {} adopted, {} overlapping days",
                source, apply ? "applied" : "preview", incoming.size(), archive->size(), st.added, st.replaced, st.kept, st.adopted,
                st.overlap_days);

    for (Row& r : *archive)   // a name-only row that now has its game's title ID
        if (r.title_id.empty() && !idx.id_for(r).empty()) {
            st.adopted++;
            if (apply) r.title_id = idx.id_for(r);
        }
    if (!apply) return st;
    for (Row& r : added) archive->push_back(std::move(r));
    sort_rows(archive);
    return st;
}

}   // namespace activity_log
