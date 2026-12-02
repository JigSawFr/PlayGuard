// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/report_sections.hpp"
#include "core/fw_policy.h"

#include <dirent.h>

#include <algorithm>
#include <format>
#include <string>
#include <vector>

#include "action/fw_gate.hpp"
#include "action/hbmenu_lock.hpp"
#include "action/nintendo_dns.hpp"
#include "action/sync_flow.hpp"
#include "core/sysinfo.h"
#include "core/sysmodule_nx.h"
#include "util/agent_client.hpp"
#include "util/diagnostics.hpp"
#include "util/modules.hpp"
#include "util/pctl_ops_c.hpp"
#include "util/paths.hpp"
#include "util/sync_files.hpp"

namespace report_sections
{

namespace
{
constexpr size_t AGENT_FILE_MAX = 4096;   // the end of a file is what says how it ended

// The end of a text file, for the agent's files below.
std::string file_end(const std::string& file)
{
    std::string text;
    if (!paths::read_file(file, text)) return "(none)\n";
    if (text.size() > AGENT_FILE_MAX) text = "...\n" + text.substr(text.size() - AGENT_FILE_MAX);
    if (text.empty() || text.back() != '\n') text += "\n";
    return text;
}

// The files that say why the agent is not reporting while PlayGuard is closed:
// its registry entry, its watchdog and the crash reports of its program id.
// No broker setting (host, user, password) is written.
std::string agent_files_section()
{
    std::string out = "\n=== Agent files ===\n";
    // Whether the agent is there at all: a console where it is not installed, not set to start at
    // boot, or no longer running reports nothing while PlayGuard is closed, and none of the files
    // below says so (the watchdog only speaks while the agent runs).
    {
        const modules::Module& agent = modules::get(modules::Id::Agent);
        const modules::State st = modules::state(paths::sd_root(), agent);
        Result rc = 0;
        const bool running = sysmodule_running(agent.tid, &rc);
        out += std::format("--- agent module ---\ninstalled   : {}\nat boot     : {} (flags/boot2.flag)\n"
                           "update kept : {} (exefs.nsp.bak: an update not confirmed)\nversion     : {}\n"
                           "running     : {}{}\npg:agent    : {}\n",
                           st.installed ? "yes" : "no", st.at_boot ? "yes" : "no", st.backup ? "yes" : "no",
                           st.version.empty() ? "(none)" : st.version, running ? "yes" : "no",
                           R_FAILED(rc) ? std::format(" (could not be told: 0x{:08X})", (unsigned)rc) : "",
                           agent_client::available() ? "registered" : "not registered");
    }
    out += "--- " + sync_files::app_file() + " ---\n" + file_end(sync_files::app_file());
    const std::string watchdog = sync_files::system_dir() + "/agent_watchdog.log";
    out += "--- agent_watchdog.log (end) ---\n" + file_end(watchdog);
    const std::string crashes = paths::sd_root() + "/atmosphere/crash_reports";
    std::vector<std::string> names;
    if (DIR* d = opendir(crashes.c_str())) {
        while (const dirent* e = readdir(d)) {
            const std::string name = e->d_name;
            if (name.find("4200000000504741") != std::string::npos) names.push_back(name);
        }
        closedir(d);
    }
    std::sort(names.rbegin(), names.rend());
    out += std::format("--- atmosphere/crash_reports, agent: {} file(s) ---\n", names.size());
    for (size_t i = 0; i < names.size() && i < 3; i++) out += names[i] + "\n";
    if (!names.empty()) out += file_end(crashes + "/" + names[0]);
    return out;
}
}   // namespace

void install()
{
    diagnostic::add_header_line([]() { return "fw choice   : " + fw_gate::summary() + "\n"; });
    diagnostic::add_header_line([]() {
        SysInfo si;
        sysinfo_get(&si);
        return std::format("forwarder   : {}\ncompat      : {}\n", si.forwarder ? "yes" : "no", (int)sysinfo_compat(&si));
    });
    diagnostic::add_section(&hbmenu_lock::report);
    diagnostic::add_section(&nintendo_dns::report);
    diagnostic::add_section(&agent_files_section);
    diagnostic::add_section([]() {
        std::vector<char> buf(4096);
        time_clock_dump(buf.data(), buf.size());
        std::string out = buf.data();
        buf.assign(24576, '\0');
        pctl_dump(buf.data(), buf.size());
        out += buf.data();
        if (std::string(buf.data()).size() >= buf.size() - 1) out += "\n(report truncated)\n";
        return out + sync_flow::report_section();
    });
}

}   // namespace report_sections
