// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include <functional>

#include "util/config.hpp"
#include "util/klog.hpp"

#include "core/gate.h"

#include <aurore/extern/nlohmann/json.hpp>
#include <initializer_list>
#include <iterator>

#include "util/date.hpp"
#include "util/json_util.hpp"
#include "util/app_paths.hpp"
#include "util/paths.hpp"

static_assert(config::SCHEMA == GATE_CONFIG_SCHEMA, "core/gate.h reads the schema of config.json");

namespace config
{

static Config s_config;
static Loaded s_loaded = Loaded::Missing;
// The files as read, for the keys this version does not know: a save keeps
// them (a rollback or a newer build finds its settings). A file a newer
// version wrote (its "schema" above SCHEMA) is read as missing and never
// written over: the settings changed meanwhile stay in memory.
static nlohmann::json s_shared_read = nlohmann::json::object(), s_state_read = nlohmann::json::object();
static bool s_shared_newer = false, s_state_newer = false;

Config& get() { return s_config; }
Loaded loaded() { return s_loaded; }
bool shared_newer() { return s_shared_newer; }
bool state_newer() { return s_state_newer; }

namespace
{
// One field at a time: a field of the wrong type keeps its default, the
// others are still read (a hand-edited or older file loses one setting, not
// the remembered firmware choice). Each reader returns false when the field is
// there but refused, so related fields can be dropped together.
bool read_string(const nlohmann::json& j, const char* key, std::string& out)
{
    auto it = j.find(key);
    if (it == j.end()) return true;
    if (!it->is_string()) return false;
    out = it->get<std::string>();
    return true;
}

// Exactly a JSON boolean / integer: no 1 for true, no 90.5 for 90.
bool read_bool(const nlohmann::json& j, const char* key, bool& out)
{
    auto it = j.find(key);
    if (it == j.end()) return true;
    if (!it->is_boolean()) return false;
    out = it->get<bool>();
    return true;
}

// A JSON integer read as 64-bit (an unsigned one above INT64_MAX would wrap
// to a negative) and kept only within +-1000000, so no value is narrowed.
bool small_int(const nlohmann::json& v, int& out)
{
    if (!v.is_number_integer()) return false;
    if (v.is_number_unsigned() && v.get<unsigned long long>() > 1000000ULL) return false;
    const long long n = v.get<long long>();
    if (n < -1000000 || n > 1000000) return false;
    out = (int)n;
    return true;
}

bool read_int(const nlohmann::json& j, const char* key, int& out)
{
    auto it = j.find(key);
    if (it == j.end()) return true;
    return small_int(*it, out);
}

// A list of integers; one value of another type (30.5, "30") or out of range
// refuses the whole list (left empty, which sanitize() never keeps), as for
// a single value: skipping it would turn [15, 30.5, 30, 60] into a valid set.
std::vector<int> read_int_list(const nlohmann::json& list)
{
    std::vector<int> v;
    for (const auto& a : list) {
        int n;
        if (!small_int(a, n)) return {};
        v.push_back(n);
    }
    return v;
}

void clear_extra(Config& c)
{
    c.extra_weekday = -1;
    c.extra_date.clear();
    c.extra_base = c.extra_value = 0;
}

void clear_schedule(Config& c)
{
    c.schedule_file.clear();
    c.schedule_name.clear();
    c.schedule_from.clear();
    c.schedule_to.clear();
    c.schedule_applied = false;
    c.schedule_prev.clear();
}

void clear_bonus(Config& c)
{
    c.bonus_weekday = -1;
    c.bonus_date.clear();
    c.bonus_base = c.bonus_value = 0;
}

void one_of(std::string& value, std::initializer_list<const char*> allowed, const char* fallback)
{
    for (const char* a : allowed)
        if (value == a) return;
    value = fallback;
}

// "YYYY-MM-DD", digits where they belong.
bool is_date(const std::string& s) { return date::parse_shape(s); }
// A date that exists ("2026-02-30" and "2026-13-01" do not): the dates a record
// acts on, which would otherwise be compared as text and never come.
bool is_real_date(const std::string& s) { return date::parse_valid(s); }

// "" (every account) or a user account's uid, 32 upper-case hex digits.
bool account_key_ok(const std::string& s)
{
    if (s.empty()) return true;
    if (s.size() != 32) return false;
    for (char ch : s)
        if (!((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F'))) return false;
    return true;
}
}   // namespace

void sanitize(Config& c)
{
    bool language_ok = false;
    for (const char* l : LANGUAGES) language_ok |= c.look.language == l;
    if (!language_ok) c.look.language = "system";
    one_of(c.look.theme, { "system", "light", "dark" }, "dark");
    one_of(c.look.text_size, { "auto", "normal", "large" }, "auto");
    one_of(c.look.effects, { "auto", "full", "reduced" }, "full");
    one_of(c.look.rail, { "auto", "open", "icons" }, "auto");
    one_of(c.crypto, { "auto", "software", "hardware" }, "auto");
    one_of(c.update_via, { "", "inplace", "auto", "sphaira", "appstore", "manual" }, "inplace");
    one_of(c.pin_lock, { "off", "changes", "open" }, "changes");
    one_of(c.dev_builds_order, { "newest", "number" }, "newest");
    one_of(c.fw_gate_choice, { "", "read_only", "probe", "risk" }, "");
    if (c.fw_gate_choice.empty()) c.fw_gate_fw.clear(), c.fw_gate_app.clear();
    if (c.ntp_server.size() > MAX_HOST) c.ntp_server.clear();
    // The network clock and the console part of Tools are in Console now.
    if (c.start_tab == "clock" || c.start_tab == "tools") c.start_tab = "console";
    bool tab_ok = false;
    for (const char* t : START_TABS) tab_ok |= c.start_tab == t;
    if (!tab_ok) c.start_tab = "dashboard";
    bool set_ok = false;
    for (const auto& set : EXTRA_SETS)
        set_ok |= c.extra_amounts == std::vector<int>(std::begin(set), std::end(set));
    if (!set_ok) c.extra_amounts = { 15, 30, 60 };
    if (c.activity_period < 0 || c.activity_period > 5) c.activity_period = 1;
    if (c.week_start < 0 || c.week_start > 6) c.week_start = -1;   // not a day: the language's
    if (c.activity_account != "last" && !account_key_ok(c.activity_account)) c.activity_account = "last";
    if (!account_key_ok(c.activity_account_last)) c.activity_account_last.clear();
    if (c.export_format < 0 || c.export_format > 3) c.export_format = 0;
    bool keep_ok = false;
    for (int k : BACKUP_KEEP) keep_ok |= c.backup_keep == k;
    if (!keep_ok) c.backup_keep = 0;
    keep_ok = false;
    for (int k : LOGS_KEEP) keep_ok |= c.logs_keep == k;
    if (!keep_ok) c.logs_keep = 20;
    keep_ok = false;
    for (int k : LOGS_KEEP_DAYS) keep_ok |= c.logs_keep_days == k;
    if (!keep_ok) c.logs_keep_days = 0;
    keep_ok = false;
    for (int k : LOGS_KEEP_MB) keep_ok |= c.logs_keep_mb == k;
    if (!keep_ok) c.logs_keep_mb = 0;
    if (!is_date(c.update_checked)) c.update_checked.clear();
    if (c.update_latest.size() > 32) c.update_latest.clear();
    if (c.update_snooze_version.size() > 32 || !is_date(c.update_snooze_until))
        c.update_snooze_version.clear(), c.update_snooze_until.clear();
    if (!is_date(c.support_reminded)) c.support_reminded.clear();
    if (c.seen_version.size() > 32) c.seen_version.clear();
    if (c.agent_update_skipped.size() > 64) c.agent_update_skipped.clear();
    if (c.crash_seen.size() > 64) c.crash_seen.clear();
    if (!is_date(c.summary_seen)) c.summary_seen.clear();
    if (c.screens_seen < 0) c.screens_seen = 0;
    if (!is_date(c.console_lock_since)) c.console_lock_since.clear();
    {
        std::vector<std::string> read;
        for (const auto& s : c.notices_read)
            if (!s.empty() && s.size() <= 96) read.push_back(s);
        if (read.size() > 48) read.erase(read.begin(), read.end() - 48);
        c.notices_read = read;
        std::vector<std::string> acked;
        for (const auto& s : c.notices_acked)
            if (!s.empty() && s.size() <= 96) acked.push_back(s);
        if (acked.size() > 16) acked.erase(acked.begin(), acked.end() - 16);
        c.notices_acked = acked;
    }

    std::vector<std::string> servers;
    for (const auto& s : c.custom_servers)
        if (!s.empty() && s.size() <= MAX_HOST && servers.size() < MAX_CUSTOM_SERVERS) servers.push_back(s);
    c.custom_servers = servers;

    // A pending extra-time record must describe a real weekday limit, or it
    // could later "put back" a nonsense value (or "no limit").
    const bool weekday_ok = c.extra_weekday >= 0 && c.extra_weekday <= 6;
    // extra_base may be "no limit" (0xFFFF): No more play today on a day
    // that had no limit puts "no limit" back.
    const bool base_ok    = (c.extra_base >= 0 && c.extra_base <= 1440) || c.extra_base == 0xFFFF;
    const bool values_ok  = base_ok && c.extra_value >= 0 && c.extra_value <= 1440 && is_real_date(c.extra_date);
    if (!weekday_ok || !values_ok) clear_extra(c);
    // A planned bonus raises a real limit (never "no limit") for one date.
    const bool bonus_ok = c.bonus_weekday >= 0 && c.bonus_weekday <= 6 && c.bonus_base >= 0 &&
                          c.bonus_base < c.bonus_value && c.bonus_value <= 1440 && is_real_date(c.bonus_date);
    if (!bonus_ok) clear_bonus(c);
    // A scheduled profile: a profile file, two dates in order, and once in
    // force the seven limits to put back (else it could put back nonsense).
    bool schedule_ok = !c.schedule_file.empty() && is_real_date(c.schedule_from) &&
                       is_real_date(c.schedule_to) && c.schedule_from <= c.schedule_to;
    if (schedule_ok && c.schedule_applied) {
        schedule_ok = c.schedule_prev.size() == 7;
        for (int v : c.schedule_prev) schedule_ok = schedule_ok && ((v >= 0 && v <= 1440) || v == 0xFFFF);
    }
    if (!schedule_ok) clear_schedule(c);

    // The limits console lock saved to put back: exactly seven, each a real
    // limit (0..1440 min) or "no limit" (0xFFFF). Otherwise drop them (turning
    // the lock off then clears the limit rather than restoring nonsense).
    bool prev_ok = c.console_lock_prev.size() == 7;
    for (int v : c.console_lock_prev)
        prev_ok = prev_ok && ((v >= 0 && v <= 1440) || v == 0xFFFF);
    if (!prev_ok) c.console_lock_prev.clear();
}

// What belongs to the system PlayGuard runs on (state.json, util/nand.hpp):
// the console lock, the extra-time record, a planned bonus, a scheduled
// profile, a pending relock and the firmware choice. Read from state.json, or from config.json when this
// system has no state.json yet (the versions before it kept them there).
static void clear_system(Config& c)
{
    c.console_lock = false;
    c.console_lock_prev.clear();
    c.console_lock_since.clear();
    c.relock_pending = false;
    c.fw_gate_fw.clear(), c.fw_gate_app.clear(), c.fw_gate_choice.clear();
    clear_extra(c);
    clear_bonus(c);
    clear_schedule(c);
}

static void read_system(const nlohmann::json& j, Config& c)
{
    read_bool(j, "console_lock", c.console_lock);
    read_string(j, "console_lock_since", c.console_lock_since);
    auto prev = j.find("console_lock_prev");
    if (prev != j.end() && prev->is_array())
        c.console_lock_prev = read_int_list(*prev);   // sanitize() keeps it only when it is seven valid limits
    read_bool(j, "relock_pending", c.relock_pending);

    // The firmware choice and the extra-time record are all-or-nothing. Every
    // field is read (&=, no short circuit; clang warns about a bool `a & b`).
    bool gate_ok = read_string(j, "fw_gate_fw", c.fw_gate_fw);
    gate_ok &= read_string(j, "fw_gate_app", c.fw_gate_app);
    gate_ok &= read_string(j, "fw_gate_choice", c.fw_gate_choice);
    if (!gate_ok) c.fw_gate_fw.clear(), c.fw_gate_app.clear(), c.fw_gate_choice.clear();
    bool extra_ok = read_int(j, "extra_weekday", c.extra_weekday);
    extra_ok &= read_string(j, "extra_date", c.extra_date);
    extra_ok &= read_int(j, "extra_base", c.extra_base);
    extra_ok &= read_int(j, "extra_value", c.extra_value);
    if (!extra_ok) clear_extra(c);
    bool bonus_ok = read_int(j, "bonus_weekday", c.bonus_weekday);
    bonus_ok &= read_string(j, "bonus_date", c.bonus_date);
    bonus_ok &= read_int(j, "bonus_base", c.bonus_base);
    bonus_ok &= read_int(j, "bonus_value", c.bonus_value);
    if (!bonus_ok) clear_bonus(c);
    bool schedule_ok = read_string(j, "schedule_file", c.schedule_file);
    schedule_ok &= read_string(j, "schedule_name", c.schedule_name);
    schedule_ok &= read_string(j, "schedule_from", c.schedule_from);
    schedule_ok &= read_string(j, "schedule_to", c.schedule_to);
    schedule_ok &= read_bool(j, "schedule_applied", c.schedule_applied);
    if (auto sp = j.find("schedule_prev"); sp != j.end() && sp->is_array()) c.schedule_prev = read_int_list(*sp);
    if (!schedule_ok) clear_schedule(c);
}

// The file as JSON, or null when it is not a JSON object.
static nlohmann::json parse_object(const std::string& text)
{
    nlohmann::json j(nullptr);
    json_util::parse_with(text, [&j](nlohmann::json parsed) {
        if (parsed.is_object()) j = std::move(parsed);
        return true;
    });
    return j;
}

// There but not readable as settings: defaults, and the file is put aside
// before anything (support_flow, fw_gate save by themselves at start-up)
// writes the defaults over it.
static void damaged()
{
    s_config = Config{};
    s_loaded = paths::put_aside(paths::config_file()) ? Loaded::PutAside : Loaded::Stuck;
    if (s_loaded == Loaded::PutAside) klog::warn("config", "config.json is damaged: put aside as .bad, defaults used");
    else klog::error("config", "config.json is damaged and could not be put aside: defaults used, nothing will be written over it");
}

static void load_shared()
{
    std::string text;
    if (!paths::read_file(paths::config_file(), text)) {
        if (paths::exists_or_pending(paths::config_file())) damaged();   // missing: a first run, silently
        else {
            s_config.screens_seen = SCREENS_LAYOUT;                      // a first run: nothing moved for it
            klog::info("config", "no config.json: first run, defaults used");
        }
        return;
    }
    const nlohmann::json j = parse_object(text);
    if (j.is_null()) {
        damaged();
        return;
    }
    s_loaded = Loaded::Read;
    if (json_util::newer_schema(j, SCHEMA)) {
        klog::warn("config", "config.json was written by a newer PlayGuard (schema above {}): read-only for this run", SCHEMA);
        s_shared_newer = true;
        s_config.screens_seen = SCREENS_LAYOUT;   // never written: no card to dismiss for good
        return;
    }
    s_shared_read = j;

    Config& c = s_config;
    read_string(j, "language", c.look.language);
    read_string(j, "theme", c.look.theme);
    read_string(j, "theme_file", c.look.theme_file);
    read_string(j, "text_size", c.look.text_size);
    read_string(j, "effects", c.look.effects);
    read_string(j, "rail", c.look.rail);
    read_string(j, "ntp_server", c.ntp_server);
    read_bool(j, "advanced", c.advanced);
    read_bool(j, "auto_relock", c.auto_relock);
    read_bool(j, "extra_auto_restore", c.extra_auto_restore);
    read_bool(j, "dev_mode", c.dev_mode);
    read_bool(j, "pt_log", c.pt_log);
    read_string(j, "crypto", c.crypto);
    read_bool(j, "frame_stats", c.frame_stats);
    read_bool(j, "cadran_glow", c.look.glow);
    read_string(j, "update_via", c.update_via);
    read_bool(j, "update_daily", c.update_daily);
    read_bool(j, "sphaira_entry", c.sphaira_entry);
    read_bool(j, "festive", c.festive);
    read_string(j, "update_checked", c.update_checked);
    read_string(j, "update_latest", c.update_latest);
    read_string(j, "update_snooze_version", c.update_snooze_version);
    read_string(j, "update_snooze_until", c.update_snooze_until);
    read_string(j, "start_tab", c.start_tab);
    read_int(j, "activity_period", c.activity_period);
    read_int(j, "week_start", c.week_start);
    read_bool(j, "games_grid", c.games_grid);
    read_bool(j, "check_grid", c.check_grid);
    read_string(j, "activity_account", c.activity_account);
    read_string(j, "activity_account_last", c.activity_account_last);
    read_int(j, "export_format", c.export_format);
    read_int(j, "backup_keep", c.backup_keep);
    read_int(j, "logs_keep", c.logs_keep);
    read_int(j, "logs_keep_days", c.logs_keep_days);
    read_int(j, "logs_keep_mb", c.logs_keep_mb);
    read_bool(j, "clock_check", c.clock_check);
    read_bool(j, "start_child", c.start_child);
    read_bool(j, "intro", c.intro);
    read_bool(j, "redraw_on_demand", c.redraw_on_demand);
    read_string(j, "dev_builds_order", c.dev_builds_order);
    read_string(j, "pin_lock", c.pin_lock);
    read_bool(j, "pin_ask_again", c.pin_ask_again);
    read_bool(j, "pin_pauses", c.pin_pauses);
    read_bool(j, "onboarding_at_start", c.onboarding_at_start);
    read_bool(j, "support_reminder", c.support_reminder);
    read_string(j, "support_reminded", c.support_reminded);
    read_string(j, "seen_version", c.seen_version);
    read_string(j, "agent_update_skipped", c.agent_update_skipped);
    read_string(j, "crash_seen", c.crash_seen);
    read_bool(j, "notices_system", c.notices_system);
    read_bool(j, "notices_summary", c.notices_summary);
    read_bool(j, "notices_reminders", c.notices_reminders);
    read_string(j, "summary_seen", c.summary_seen);
    read_int(j, "screens_seen", c.screens_seen);
    auto read = j.find("notices_read");
    if (read != j.end() && read->is_array())
        for (const auto& v : *read)
            if (v.is_string()) c.notices_read.push_back(v.get<std::string>());
    auto acked = j.find("notices_acked");
    if (acked != j.end() && acked->is_array())
        for (const auto& v : *acked)
            if (v.is_string()) c.notices_acked.push_back(v.get<std::string>());
    read_bool(j, "notices_ack_remind", c.notices_ack_remind);
    read_bool(j, "notices_others", c.notices_others);
    read_bool(j, "look_shared", c.look_shared);
    auto amounts = j.find("extra_amounts");
    if (amounts != j.end() && amounts->is_array())
        c.extra_amounts = read_int_list(*amounts);   // sanitize() keeps it only when it is one of EXTRA_SETS
    auto servers = j.find("custom_servers");
    if (servers != j.end() && servers->is_array())
        for (const auto& v : *servers)
            if (v.is_string()) c.custom_servers.push_back(v.get<std::string>());
    read_system(j, c);   // the versions before state.json; replaced by it below
}

// state.json: missing keeps what config.json had (nothing, or what a version
// before state.json kept there); damaged is put aside like config.json, with
// the same notice, and this system's fields start from their defaults.
static void load_state()
{
    std::string text;
    if (!paths::read_file(paths::state_file(), text)) {
        if (!paths::exists_or_pending(paths::state_file())) return;
    } else {
        const nlohmann::json j = parse_object(text);
        if (!j.is_null()) {
            clear_system(s_config);
            if (json_util::newer_schema(j, SCHEMA)) {
                s_state_newer = true;
                klog::warn("config", "state.json was written by a newer PlayGuard (schema above {}): read-only for this run", SCHEMA);
            } else {
                s_state_read = j;
                read_system(j, s_config);
            }
            return;
        }
    }
    clear_system(s_config);
    const bool aside = paths::put_aside(paths::state_file());
    if (aside) klog::warn("config", "state.json is damaged: put aside as .bad, this system's settings start from their defaults");
    else klog::error("config", "state.json is damaged and could not be put aside: left as it is");
    if (!aside) s_loaded = Loaded::Stuck;
    else if (s_loaded != Loaded::Stuck) s_loaded = Loaded::PutAside;
}

void load()
{
    s_config = Config{};
    s_loaded = Loaded::Missing;
    s_shared_read = nlohmann::json::object();
    s_state_read = nlohmann::json::object();
    s_shared_newer = s_state_newer = false;
    load_shared();
    load_state();
    sanitize(s_config);
    klog::debug("config", "settings loaded (shared {}, state {})", s_shared_newer ? "newer, kept as it is" : "read",
                s_state_newer ? "newer, kept as it is" : "read");
}

static void (*s_saved_hook)() = nullptr;

void set_saved_hook(void (*hook)())
{
    s_saved_hook = hook;
}

bool write(const Snapshot& snap)
{
    // Both, even when the first fails; an empty one is not written (a newer
    // version's file).
    const bool shared = snap.shared.empty() || paths::atomic_write(paths::config_file(), snap.shared);
    const bool system = snap.system.empty() || paths::atomic_write(paths::state_file(), snap.system);
    if (!shared) klog::error("config", "config.json not written");
    if (!system) klog::error("config", "state.json not written");
    if (shared && system) klog::verbose("config", "settings written ({} + {} bytes)", snap.shared.size(), snap.system.size());
    return shared && system;
}

bool snapshot(Snapshot& snap)
{
    if (s_loaded == Loaded::Stuck) {
        klog::warn("config", "settings not written: a damaged file could not be put aside and would be overwritten");
        return false;   // it would overwrite the unreadable file
    }
    const auto dump = [](const nlohmann::json& j) {
        return j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) + "\n";
    };
    nlohmann::json j = s_shared_read;
    // The one-time clean-up of keys retired when the newest versions moved to
    // the agent's latest.conf (action/sys_update_flow, action/ha_update_flow):
    // a save drops them. Remove the two sys_ lines in the second release after
    // 1.3.0 and the two ha_ lines in the second release after the one that
    // retired them (suivi.md of plans/playguard names both).
    j.erase("sys_latest");
    j.erase("sys_checked");
    j.erase("ha_latest");
    j.erase("ha_checked");
    j["schema"]          = SCHEMA;
    j["language"]        = s_config.look.language;
    j["theme"]           = s_config.look.theme;
    j["theme_file"]      = s_config.look.theme_file;
    j["text_size"]       = s_config.look.text_size;
    j["effects"]         = s_config.look.effects;
    j["rail"]            = s_config.look.rail;
    j["ntp_server"]      = s_config.ntp_server;
    j["custom_servers"]  = s_config.custom_servers;
    j["advanced"]        = s_config.advanced;
    j["auto_relock"]     = s_config.auto_relock;
    j["extra_auto_restore"] = s_config.extra_auto_restore;
    j["dev_mode"]        = s_config.dev_mode;
    j["pt_log"]          = s_config.pt_log;
    j["crypto"]          = s_config.crypto;
    j["frame_stats"]     = s_config.frame_stats;
    j["cadran_glow"]     = s_config.look.glow;
    j["update_via"]      = s_config.update_via;
    j["update_daily"]    = s_config.update_daily;
    j["sphaira_entry"]   = s_config.sphaira_entry;
    j["festive"]         = s_config.festive;
    j["update_checked"]  = s_config.update_checked;
    j["update_latest"]   = s_config.update_latest;
    j["update_snooze_version"] = s_config.update_snooze_version;
    j["update_snooze_until"]   = s_config.update_snooze_until;
    j["start_tab"]       = s_config.start_tab;
    j["extra_amounts"]   = s_config.extra_amounts;
    j["activity_period"] = s_config.activity_period;
    if (s_config.week_start >= 0) j["week_start"] = s_config.week_start;
    else j.erase("week_start");   // the file is the base of a save: a value no longer chosen must go
    j["games_grid"]      = s_config.games_grid;
    j["check_grid"]      = s_config.check_grid;
    j["activity_account"]      = s_config.activity_account;
    j["activity_account_last"] = s_config.activity_account_last;
    j["export_format"]   = s_config.export_format;
    j["backup_keep"]     = s_config.backup_keep;
    j["logs_keep"]       = s_config.logs_keep;
    j["logs_keep_days"]  = s_config.logs_keep_days;
    j["logs_keep_mb"]    = s_config.logs_keep_mb;
    j["clock_check"] = s_config.clock_check;
    j["start_child"]     = s_config.start_child;
    j["intro"]           = s_config.intro;
    j["redraw_on_demand"] = s_config.redraw_on_demand;
    j["dev_builds_order"] = s_config.dev_builds_order;
    j["pin_lock"]        = s_config.pin_lock;
    j["pin_ask_again"]   = s_config.pin_ask_again;
    j["pin_pauses"]      = s_config.pin_pauses;
    j["onboarding_at_start"] = s_config.onboarding_at_start;
    j["support_reminder"] = s_config.support_reminder;
    j["support_reminded"] = s_config.support_reminded;
    j["seen_version"]    = s_config.seen_version;
    j["agent_update_skipped"] = s_config.agent_update_skipped;
    j["crash_seen"]      = s_config.crash_seen;
    j["notices_system"]    = s_config.notices_system;
    j["notices_summary"]   = s_config.notices_summary;
    j["notices_reminders"] = s_config.notices_reminders;
    j["notices_read"]      = s_config.notices_read;
    j["notices_acked"]     = s_config.notices_acked;
    j["notices_ack_remind"] = s_config.notices_ack_remind;
    j["notices_others"]     = s_config.notices_others;
    j["look_shared"]        = s_config.look_shared;
    j["summary_seen"]      = s_config.summary_seen;
    j["screens_seen"]      = s_config.screens_seen;

    nlohmann::json st = s_state_read;
    st["schema"]            = SCHEMA;
    st["console_lock"]      = s_config.console_lock;
    st["console_lock_prev"] = s_config.console_lock_prev;
    st["console_lock_since"] = s_config.console_lock_since;
    st["fw_gate_fw"]        = s_config.fw_gate_fw;
    st["fw_gate_app"]       = s_config.fw_gate_app;
    st["fw_gate_choice"]    = s_config.fw_gate_choice;
    st["extra_weekday"]     = s_config.extra_weekday;
    st["extra_date"]        = s_config.extra_date;
    st["extra_base"]        = s_config.extra_base;
    st["extra_value"]       = s_config.extra_value;
    st["bonus_weekday"]     = s_config.bonus_weekday;
    st["bonus_date"]        = s_config.bonus_date;
    st["bonus_base"]        = s_config.bonus_base;
    st["bonus_value"]       = s_config.bonus_value;
    st["schedule_file"]     = s_config.schedule_file;
    st["schedule_name"]     = s_config.schedule_name;
    st["schedule_from"]     = s_config.schedule_from;
    st["schedule_to"]       = s_config.schedule_to;
    st["schedule_applied"]  = s_config.schedule_applied;
    st["schedule_prev"]     = s_config.schedule_prev;
    st["relock_pending"]    = s_config.relock_pending;
    // This system's fields live in state.json now, not in config.json where
    // the versions before it kept them.
    for (const auto& item : st.items())
        if (item.key() != "schema") j.erase(item.key());
    snap.shared = s_shared_newer ? std::string() : dump(j);
    snap.system = s_state_newer ? std::string() : dump(st);
    if (s_saved_hook) s_saved_hook();
    return true;
}

}   // namespace config

// What the kit reads and writes of the settings (kit_settings.hpp).
namespace kit_settings
{

Settings& get() { return config::get(); }

std::function<bool()> snapshot()
{
    config::Snapshot snap;
    if (!config::snapshot(snap)) return {};
    return [snap]() { return config::write(snap); };
}

}   // namespace kit_settings
