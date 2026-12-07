// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/sync_files.hpp"
#include "util/klog.hpp"

#include <aurore/extern/nlohmann/json.hpp>
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>

#include "bl_agent_conf.h"
#include "bl_log.h"
#include "sync/sync_discovery.h"
#include "util/json_util.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/unreadable.hpp"
#include "util/title_id.hpp"

namespace sync_files
{

namespace
{
Writer s_writer = nullptr;
Failed s_failed = nullptr;

// `text` to `dir`/`name`: at once, or through the writer.
void write(const std::string& dir, const char* name, std::string text)
{
    const std::string file = dir + "/" + name;
    auto job = [dir, file, text]() {
        // Written again at the next change; a refusal is said meanwhile.
        std::string why = "cannot make its folder";
        if (paths::ensure_dir(dir) && paths::atomic_write(file, text, &why)) {
            klog::verbose("link", "{} written ({} bytes)", file, text.size());
            return;
        }
        klog::error("link", "{} not written: {}", file, why);
        if (s_failed) s_failed(file, why);
    };
    if (s_writer) s_writer(file, job);
    else job();
}
}   // namespace

void set_writer(Writer writer)
{
    s_writer = writer;
}

void set_on_failure(Failed failed)
{
    s_failed = failed;
}

std::string conf_file()
{
    return paths::data_dir() + "/sync.conf";
}

std::string link_file()
{
    std::string root = paths::sd_root();
    if (root.empty() || root.back() != '/') root += '/';
    return root + BL_LINK_CONF_FILE;
}

std::string agent_file()
{
    std::string root = paths::sd_root();
    if (root.empty() || root.back() != '/') root += '/';
    return root + BL_AGENT_CONF_FILE;
}

std::string app_file()
{
    std::string root = paths::sd_root();
    if (root.empty() || root.back() != '/') root += '/';
    char file[BL_APP_PATH_MAX];
    bl_app_path(SYNC_MODULE, file, sizeof(file));
    return root + file;
}

bool register_app(const std::string& version, const std::string& nro, std::string* error)
{
    BlApp a;
    bl_app_defaults(&a);
    std::string before;
    const std::string file = app_file();
    if (unreadable::file(file)) {
        klog::warn("link", "settings not saved: {}", "the registry entry could not be read, left as it is");
        if (error) *error = "the registry entry could not be read, left as it is";
        return false;
    }
    if (paths::read_file(file, before)) bl_app_parse(&a, before.data(), before.size());
    if (!bl_app_may_write(&a)) return true;   // a newer version's: it says what it knows
    std::snprintf(a.name, sizeof(a.name), "PlayGuard");
    std::snprintf(a.version, sizeof(a.version), "%s", version.c_str());
    std::snprintf(a.repo, sizeof(a.repo), "boreale-labs/PlayGuard");
    a.publish = true;   // the agent carries PlayGuard's module (a setting of its own comes with the shared screens)
    const std::string under_root = !nro.empty() && nro[0] == '/' ? nro.substr(1) : nro;
    if (!under_root.empty() && under_root.size() < sizeof(a.nro))
        std::snprintf(a.nro, sizeof(a.nro), "%s", under_root.c_str());
    std::string text(2048, '\0');
    const size_t n = bl_app_write(&a, &text[0], text.size());
    if (n == 0) {
        klog::warn("link", "settings not saved: {}", "the registry entry does not fit");
        if (error) *error = "the registry entry does not fit";
        return false;
    }
    text.resize(n);
    if (text == before) return true;   // the SD card is not written at each start
    paths::ensure_dir(file.substr(0, file.rfind('/')));
    const bool written = paths::atomic_write(file, text, error);
    if (written) klog::info("link", "{} written ({} bytes)", file, text.size());
    else klog::error("link", "{} not written{}", file, error ? ": " + *error : std::string());
    return written;
}

std::string dir()
{
    return paths::data_dir() + "/sync";
}

std::string system_dir()
{
    return paths::nand_dir() + "/sync";
}

bool exists()
{
    struct stat st;
    return stat(conf_file().c_str(), &st) == 0;
}

namespace
{
// A file that is there but could not be read is never written over (its
// defaults would replace what it holds): the save is refused and says so.
bool refuse_unreadable(const std::string& path, const char* name, std::string* error)
{
    if (!unreadable::file(path)) return false;
    klog::warn("link", "settings not saved: {}", std::string(name) + " could not be read, left as it is");
    if (error) *error = std::string(name) + " could not be read, left as it is";
    return true;
}

// link.conf as it is on the SD card (its defaults when there is none):
// `found` says whether it was read.
BlLinkConf read_link(bool& found)
{
    BlLinkConf l;
    bl_link_conf_defaults(&l);
    std::string text;
    found = paths::read_file(link_file(), text);
    if (found) bl_link_conf_parse(&l, text.data(), text.size());
    return l;
}

// The broker's part of `c` into link.conf, its unknown keys kept; left as it
// is when a newer version wrote it.
bool save_link(const SyncConf& c, std::string* error)
{
    if (refuse_unreadable(link_file(), "link.conf", error)) return false;
    bool found = false;
    BlLinkConf l = read_link(found);
    if (!bl_link_conf_may_write(&l)) {
        klog::warn("link", "settings not saved: {}", "link.conf left as it is: written by a newer version");
        if (error) *error = "link.conf left as it is: written by a newer version";
        return false;
    }
    sync_conf_to_link(&c, &l);
    std::string text(4096, '\0');
    const size_t n = bl_link_conf_write(&l, &text[0], text.size());
    if (n == 0) {
        klog::warn("link", "settings not saved: {}", "the settings do not fit");
        if (error) *error = "the settings do not fit";
        return false;
    }
    text.resize(n);
    const std::string file = link_file();
    paths::ensure_dir(file.substr(0, file.rfind('/')));
    const bool written = paths::atomic_write(file, text, error);
    if (written) klog::info("link", "{} written ({} bytes)", file, text.size());
    else klog::error("link", "{} not written{}", file, error ? ": " + *error : std::string());
    return written;
}
// sync.conf, PlayGuard's own keys.
bool save_conf(const SyncConf& c, std::string* error)
{
    if (refuse_unreadable(conf_file(), "sync.conf", error)) return false;
    if (const char* why = sync_conf_unwritable(&c)) {
        klog::warn("link", "settings not saved: {}", std::string("sync.conf left as it is: ") + why);
        if (error) *error = std::string("sync.conf left as it is: ") + why;
        return false;
    }
    std::string text(8192, '\0');
    const size_t n = sync_conf_write(&c, &text[0], text.size());
    if (n == 0) {
        klog::warn("link", "settings not saved: {}", "the settings do not fit");
        if (error) *error = "the settings do not fit";
        return false;
    }
    text.resize(n);
    paths::ensure_dir(paths::data_dir());
    const bool written = paths::atomic_write(conf_file(), text, error);
    if (written) klog::info("link", "{} written ({} bytes)", conf_file(), text.size());
    else klog::error("link", "{} not written{}", conf_file(), error ? ": " + *error : std::string());
    return written;
}

// The broker's keys a sync.conf from before link.conf (schema 1 or 2) still
// holds: dropped from the lines kept, so the next save leaves nothing of them.
// Goes with the release that follows 1.4.0 (workbench's plans/playguard/suivi.md).
void drop_broker_keys(SyncConf& c)
{
    static const char* const keys[] = {"enabled", "host", "port", "tls", "ca_file", "mqtt_version", "username", "password",
                                       "allow_anonymous", "console_id", "console_name", "topic_prefix", "discovery_prefix"};
    std::string kept(c.file.kept, c.file.len), out;
    size_t at = 0;
    while (at < kept.size()) {
        size_t end = kept.find('\n', at);
        end = end == std::string::npos ? kept.size() : end + 1;
        const size_t eq = kept.find('=', at);
        const std::string key = eq != std::string::npos && eq < end ? kept.substr(at, eq - at) : std::string();
        bool broker = false;
        for (const char* k : keys) broker = broker || key == k;
        if (!broker) out.append(kept, at, end - at);
        at = end;
    }
    std::memcpy(c.file.kept, out.data(), out.size());
    c.file.kept[out.size()] = '\0';
    c.file.len = out.size();
}
}   // namespace

std::string agent_log_file()
{
    std::string root = paths::sd_root();
    if (root.empty() || root.back() != '/') root += '/';
    return root + BL_AGENT_LOG_FILE;
}

AgentSettings load_agent()
{
    BlAgentConf a;
    bl_agent_conf_defaults(&a);
    std::string text;
    if (paths::read_file(agent_file(), text)) bl_agent_conf_parse(&a, text.data(), text.size());
    return {a.check_versions, a.check_clock, a.ntp_server};
}

bool agent_written_by_newer()
{
    BlAgentConf a;
    bl_agent_conf_defaults(&a);
    std::string text;
    if (!paths::read_file(agent_file(), text)) return false;
    bl_agent_conf_parse(&a, text.data(), text.size());
    return !bl_agent_conf_may_write(&a);
}

bool save_agent(const AgentSettings& s, std::string* error)
{
    if (refuse_unreadable(agent_file(), "agent.conf", error)) return false;
    BlAgentConf a;
    bl_agent_conf_defaults(&a);
    std::string text;
    if (paths::read_file(agent_file(), text)) bl_agent_conf_parse(&a, text.data(), text.size());
    if (!bl_agent_conf_may_write(&a)) {
        klog::warn("link", "settings not saved: {}", "agent.conf left as it is: written by a newer version");
        if (error) *error = "agent.conf left as it is: written by a newer version";
        return false;
    }
    bl_agent_conf_set_check_versions(&a, s.check_versions);
    bl_agent_conf_set_check_clock(&a, s.check_clock);
    if (!bl_agent_conf_set_ntp_server(&a, s.ntp_server.c_str())) {
        klog::warn("link", "settings not saved: {}", "not a valid server name");
        if (error) *error = "not a valid server name";
        return false;
    }
    text.assign(1024, '\0');
    const size_t n = bl_agent_conf_write(&a, &text[0], text.size());
    if (n == 0) {
        klog::warn("link", "settings not saved: {}", "the settings do not fit");
        if (error) *error = "the settings do not fit";
        return false;
    }
    text.resize(n);
    const std::string file = agent_file();
    paths::ensure_dir(file.substr(0, file.rfind('/')));
    const bool written = paths::atomic_write(file, text, error);
    if (written) klog::info("link", "{} written ({} bytes)", file, text.size());
    else klog::error("link", "{} not written{}", file, error ? ": " + *error : std::string());
    return written;
}

bool save_agent_log(const std::string& level, int max_kb, int keep_files, bool* changed, std::string* error)
{
    if (changed) *changed = false;
    if (refuse_unreadable(agent_file(), "agent.conf", error)) return false;
    BlAgentConf a;
    bl_agent_conf_defaults(&a);
    std::string text;
    if (paths::read_file(agent_file(), text)) bl_agent_conf_parse(&a, text.data(), text.size());
    if (!bl_agent_conf_may_write(&a)) {
        klog::warn("link", "settings not saved: {}", "agent.conf left as it is: written by a newer version");
        if (error) *error = "agent.conf left as it is: written by a newer version";
        return false;
    }
    BlLogLevel lv = a.log_level;
    if (!bl_log_level_parse(level.c_str(), &lv)) lv = BL_LOG_INFO;
    const uint32_t kb = bl_log_clamp_kb((uint32_t)std::max(0, max_kb));
    const uint32_t keep = bl_log_clamp_keep((uint32_t)std::max(0, keep_files));
    if (lv == a.log_level && kb == a.log_max_kb && keep == a.log_keep_files) return true;
    bl_agent_conf_set_log_level(&a, lv);
    bl_agent_conf_set_log_rotation(&a, kb, keep);
    text.assign(1024, '\0');
    const size_t n = bl_agent_conf_write(&a, &text[0], text.size());
    if (n == 0) {
        klog::warn("link", "settings not saved: {}", "the settings do not fit");
        if (error) *error = "the settings do not fit";
        return false;
    }
    text.resize(n);
    const std::string file = agent_file();
    paths::ensure_dir(file.substr(0, file.rfind('/')));
    if (!paths::atomic_write(file, text, error)) {
        klog::error("link", "{} not written{}", file, error ? ": " + *error : std::string());
        return false;
    }
    klog::info("link", "{} written ({} bytes)", file, text.size());
    if (changed) *changed = true;
    return true;
}

bool save_agent_ntp(const std::string& host, bool* changed, std::string* error)
{
    if (changed) *changed = false;
    if (refuse_unreadable(agent_file(), "agent.conf", error)) return false;
    BlAgentConf a;
    bl_agent_conf_defaults(&a);
    std::string text;
    if (paths::read_file(agent_file(), text)) bl_agent_conf_parse(&a, text.data(), text.size());
    if (!bl_agent_conf_may_write(&a)) {
        klog::warn("link", "settings not saved: {}", "agent.conf left as it is: written by a newer version");
        if (error) *error = "agent.conf left as it is: written by a newer version";
        return false;
    }
    if (host == a.ntp_server) return true;
    if (!bl_agent_conf_set_ntp_server(&a, host.c_str())) {
        klog::warn("link", "settings not saved: {}", "not a valid server name");
        if (error) *error = "not a valid server name";
        return false;
    }
    text.assign(1024, '\0');
    const size_t n = bl_agent_conf_write(&a, &text[0], text.size());
    if (n == 0) {
        klog::warn("link", "settings not saved: {}", "the settings do not fit");
        if (error) *error = "the settings do not fit";
        return false;
    }
    text.resize(n);
    const std::string file = agent_file();
    paths::ensure_dir(file.substr(0, file.rfind('/')));
    if (!paths::atomic_write(file, text, error)) {
        klog::error("link", "{} not written{}", file, error ? ": " + *error : std::string());
        return false;
    }
    klog::info("link", "{} written ({} bytes)", file, text.size());
    if (changed) *changed = true;
    return true;
}

bool written_by_newer()
{
    std::string text;
    if (paths::read_file(conf_file(), text)) {
        SyncConf c;
        sync_conf_defaults(&c);
        sync_conf_parse(&c, text.data(), text.size());
        if (c.file.schema > SYNC_CONF_SCHEMA) return true;
    }
    bool found = false;
    const BlLinkConf l = read_link(found);
    return found && !bl_link_conf_may_write(&l);
}

SyncConf load()
{
    SyncConf c;
    sync_conf_defaults(&c);
    std::string text;
    const bool conf = paths::read_file(conf_file(), text);
    if (conf && sync_conf_parse(&c, text.data(), text.size())) drop_broker_keys(c);
    // The broker's settings are link.conf's alone, shared with every Boréale
    // homebrew: a broker key left in sync.conf is an unknown one, kept.
    bool found = false;
    const BlLinkConf l = read_link(found);
    if (found) sync_conf_from_link(&c, &l);
    c.emummc = paths::nand_key() == "emummc";
    return c;
}

bool save(const SyncConf& c, std::string* error)
{
    // Both before either: one that cannot be read must not leave the other half-saved.
    if (refuse_unreadable(link_file(), "link.conf", error) || refuse_unreadable(conf_file(), "sync.conf", error))
        return false;
    return save_conf(c, error) && save_link(c, error);
}

bool ensure_id(SyncConf& c, const uint8_t random[4])
{
    if (sync_conf_id_valid(c.console_id)) return false;
    std::snprintf(c.console_id, sizeof(c.console_id), "%02x%02x%02x%02x", random[0], random[1], random[2], random[3]);
    return true;
}

SyncRecords records_from(const config::Config& c)
{
    SyncRecords r;
    sync_records_clear(&r);
    if (c.extra_weekday >= 0 && c.extra_weekday <= 6 && c.extra_date.size() == 10) {
        r.extra_weekday = (int8_t)c.extra_weekday;
        std::snprintf(r.extra_date, sizeof(r.extra_date), "%s", c.extra_date.c_str());
        r.extra_base = (uint16_t)c.extra_base;
        r.extra_value = (uint16_t)c.extra_value;
    }
    r.console_lock = c.console_lock;
    r.console_lock_prev_ok = c.console_lock_prev.size() == 7;
    for (size_t i = 0; r.console_lock_prev_ok && i < 7; i++) r.console_lock_prev[i] = (uint16_t)c.console_lock_prev[i];
    r.relock_pending = c.relock_pending;
    return r;
}

bool records_into(const SyncRecords& r, config::Config& c)
{
    const config::Config before = c;
    if (r.extra_weekday >= 0 && r.extra_weekday <= 6) {
        c.extra_weekday = r.extra_weekday;
        c.extra_date = r.extra_date;
        c.extra_base = r.extra_base;
        c.extra_value = r.extra_value;
    } else {
        c.extra_weekday = -1;
        c.extra_date.clear();
    }
    c.console_lock = r.console_lock;
    c.console_lock_prev.clear();
    if (r.console_lock_prev_ok) c.console_lock_prev.assign(r.console_lock_prev, r.console_lock_prev + 7);
    c.relock_pending = r.relock_pending;
    return before.extra_weekday != c.extra_weekday || before.extra_date != c.extra_date ||
           before.extra_base != c.extra_base || before.extra_value != c.extra_value ||
           before.console_lock != c.console_lock || before.console_lock_prev != c.console_lock_prev ||
           before.relock_pending != c.relock_pending;
}

// A value on one line: line breaks would start another key.
static std::string one_line(const std::string& s)
{
    std::string out;
    for (char ch : s) out += (ch == '\n' || ch == '\r') ? ' ' : ch;
    return out;
}

namespace
{
std::string s_firmware;
bool s_read_only = true;   // until set_console() says otherwise
std::string s_serial;      // set_serial()
}   // namespace

void set_serial(const std::string& serial)
{
    s_serial = one_line(serial);
}

void set_console(const std::string& firmware, bool read_only)
{
    s_firmware = firmware;
    s_read_only = read_only;
}

std::string nro_state_text(const config::Config& c)
{
    const SyncRecords r = records_from(c);
    char buf[512];
    const size_t n = sync_records_write(&r, buf, sizeof(buf));
    std::string out = "# Written by PlayGuard for the agent sysmodule (docs/sync-protocol.md).\n";
    out.append(buf, n);
    out += "extra_auto_restore=" + std::string(c.extra_auto_restore ? "1" : "0") + "\n";
    out += "fw_gate_fw=" + one_line(c.fw_gate_fw) + "\n";
    out += "fw_gate_app=" + one_line(c.fw_gate_app) + "\n";
    out += "fw_gate_choice=" + one_line(c.fw_gate_choice) + "\n";
    out += "pin_lock=" + one_line(c.pin_lock) + "\n";
    out += "read_only=" + std::string(s_read_only || s_firmware.empty() ? "1" : "0") + "\n";
    out += "firmware=" + one_line(s_firmware) + "\n";
    if (!s_serial.empty()) out += "serial=" + s_serial + "\n";
    return out;
}

void export_nro_state()
{
    // Not while the settings cannot be saved either (a damaged config.json
    // that could not be put aside): the agent keeps what it last read.
    if (!exists() || config::loaded() == config::Loaded::Stuck) return;
    write(system_dir(), "nro_state.txt", nro_state_text(config::get()));
}

std::string profiles_text(const std::vector<profiles::Profile>& list)
{
    std::string out = "# Written by PlayGuard: the saved profiles, minutes Sunday first (65535: no limit).\n";
    for (const auto& p : list) {
        const std::string name = one_line(p.name);
        if (name.empty()) continue;
        for (size_t i = 0; i < 7; i++) out += (i ? "," : "") + std::to_string(p.days[i]);
        out += "=" + name + "\n";
    }
    return out;
}

void write_profiles(const std::vector<profiles::Profile>& list)
{
    write(dir(), "profiles.txt", profiles_text(list));
}

std::string names_text(const std::vector<std::pair<uint64_t, std::string>>& names)
{
    std::string out = "# Written by PlayGuard: game names for the agent's \"now playing\".\n";
    for (const auto& n : names) {
        const std::string name = one_line(n.second);
        if (name.empty()) continue;
        out += title_id::text(n.first) + "=" + name + "\n";
    }
    return out;
}

void write_names(const std::vector<std::pair<uint64_t, std::string>>& names)
{
    write(system_dir(), "names.txt", names_text(names));
}

std::string icons_file()
{
    return system_dir() + "/icons.txt";
}

void write_icons(const std::string& text)
{
    write(system_dir(), "icons.txt", text);
}

std::string integration_file()
{
    return system_dir() + "/integration.json";
}

namespace
{
std::string version_of(const nlohmann::json& j, const char* key)
{
    const auto it = j.find(key);
    if (it == j.end() || !it->is_string()) return "";
    const std::string v = it->get<std::string>();
    if (v.empty() || v.size() > 24 || v[0] < '0' || v[0] > '9') return "";
    for (const char c : v)
        if (!std::isalnum((unsigned char)c) && c != '.' && c != '+' && c != '-') return "";
    return v;
}
}   // namespace

Integration parse_integration(const std::string& doc)
{
    Integration out;
    const nlohmann::json j = nlohmann::json::parse(doc, nullptr, false);
    if (!j.is_object() || json_util::newer_schema(j, INTEGRATION_SCHEMA)) return out;
    out.version = version_of(j, "version");
    out.homeassistant = version_of(j, "homeassistant");
    return out;
}

void write_integration(const std::string& doc)
{
    if (!doc.empty()) {
        write(system_dir(), "integration.json", doc);
        return;
    }
    const std::string file = integration_file();
    auto job = [file]() { std::remove(file.c_str()); };
    if (s_writer) s_writer(file, job);
    else job();
}

namespace
{
std::vector<std::string> split(const std::string& s, char sep)
{
    std::vector<std::string> out;
    size_t at = 0;
    for (;;) {
        const size_t end = s.find(sep, at);
        out.push_back(s.substr(at, end == std::string::npos ? std::string::npos : end - at));
        if (end == std::string::npos) return out;
        at = end + 1;
    }
}

bool parse_int(const std::string& s, long long lo, long long hi, long long* out)
{
    if (s.empty() || s.size() > 20) return false;
    long long  v = 0;
    const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || end != s.data() + s.size() || v < lo || v > hi) return false;
    *out = v;
    return true;
}

bool parse_values(const std::string& s, size_t n, std::vector<int>* out)
{
    out->clear();
    if (!n) return s.empty();
    for (const std::string& part : split(s, ',')) {
        long long v = 0;
        if (!parse_int(part, -1, 65535, &v)) return false;
        out->push_back((int)v);
    }
    return out->size() == n;
}
}   // namespace

bool agent_records_newer()
{
    struct stat agent, nro;
    if (stat((system_dir() + "/agent_state.txt").c_str(), &agent) != 0) return false;
    if (stat((system_dir() + "/nro_state.txt").c_str(), &nro) != 0) return true;
    // Strictly newer: the SD card's (FAT) times are 2 s apart at best, so two
    // saves close together read as equal, and a tie goes to PlayGuard's own
    // file (the agent reads it at its next reload) rather than to a silent
    // overwrite of what was just saved here.
    const bool newer = agent.st_mtime > nro.st_mtime;
    if (agent.st_mtime == nro.st_mtime) klog::debug("sync", "agent_state.txt and nro_state.txt have the same time: PlayGuard's is kept");
    return newer;
}

std::vector<AgentEvent> parse_agent_events(const std::string& text, std::string* rejected)
{
    std::vector<AgentEvent> out;
    for (std::string line : split(text, '\n')) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const auto reject = [&] {
            if (rejected) *rejected += line + "\n";
        };
        const std::vector<std::string> f = split(line, '\t');
        // The console lock's field came last; a line without it is older,
        // one with more fields newer (what this version knows is read).
        if (f.size() < 10) {
            reject();
            continue;
        }
        AgentEvent e;
        long long ts = 0, applied = 0, change = 0, n = 0, lock = -1;
        if (!parse_int(f[0], 1, 0x7FFFFFFFFFFFLL, &ts) || !parse_int(f[3], 0, 1, &applied) ||
            !parse_int(f[5], 0, 64, &change) || !parse_int(f[6], 0, 7, &n)) {
            reject();
            continue;
        }
        if (f[1].empty() || !parse_values(f[8], (size_t)n, &e.before) || !parse_values(f[9], (size_t)n, &e.after) ||
            (f.size() >= 11 && !parse_int(f[10], -1, 1, &lock))) {
            reject();
            continue;
        }
        e.ts = (uint64_t)ts;
        e.entity = f[1];
        e.payload = f[2];
        e.applied = applied != 0;
        e.reason = f[4];
        e.change = (int)change;
        e.source = f[7].empty() ? "remote" : f[7];
        e.console_lock_after = (int)lock;
        out.push_back(std::move(e));
    }
    return out;
}

std::string take_agent_icons()
{
    const std::string file = system_dir() + "/agent_icons.txt", taken = file + ".read";
    struct stat st;
    if (stat(taken.c_str(), &st) != 0 && std::rename(file.c_str(), taken.c_str()) != 0) return "";
    std::string text;
    paths::read_file(taken, text);
    std::remove(taken.c_str());
    return text;
}

namespace {
// Set when the taken file holds nothing but what is in the history's queue now:
// finish_agent_events() may remove it.
bool g_events_taken = false;
}   // namespace

std::vector<AgentEvent> take_agent_events()
{
    const std::string file = system_dir() + "/agent_events.log", taken = file + ".read";
    struct stat st;
    g_events_taken = false;
    // A file left by a run that stopped before removing it comes first.
    if (stat(taken.c_str(), &st) != 0 && std::rename(file.c_str(), taken.c_str()) != 0) return {};
    std::string text, rejected;
    paths::read_file(taken, text);
    std::vector<AgentEvent> out = parse_agent_events(text, &rejected);
    klog::debug("sync", "agent events: {} line(s) read, {} refused", out.size(), rejected.empty() ? 0 : split(rejected, '\n').size() - 1);
    // The lines this version cannot read are kept for a later one, in
    // agent_events.log.rejected; when that fails, the taken file keeps them
    // (and only them: the others are in the history now).
    if (!rejected.empty()) {
        const std::string aside = file + ".rejected";
        std::string kept;
        paths::read_file(aside, kept);
        // The same lines again (the taken file given back after a stop): kept once.
        const bool again = kept.find(rejected) != std::string::npos;
        if (!again && !paths::atomic_write(aside, kept + rejected)) {
            klog::warn("sync", "agent events: the refused lines could not be kept aside");
            if (!paths::atomic_write(taken, rejected)) return {};   // nothing lost: all of it again next time
            return out;
        }
    }
    // Not removed yet: the history writes the events later (a queue), and a
    // stop before that would lose them. The caller removes it once they are
    // queued behind them (finish_agent_events): at least once.
    g_events_taken = true;
    return out;
}

void finish_agent_events()
{
    if (!g_events_taken) return;
    g_events_taken = false;
    const std::string taken = system_dir() + "/agent_events.log.read";
    if (std::remove(taken.c_str()) != 0 && errno != ENOENT) klog::warn("sync", "agent events: {} not removed", taken);
    else klog::verbose("sync", "agent events: taken file removed");
}

}   // namespace sync_files
