// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "action/ntp_pick.hpp"

#include <algorithm>
#include <vector>

#include <aurore/cadran/ui/cadran_kit.hpp>

#include "app.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/ntp_servers.hpp"
#include "util/paths.hpp"
#include "util/sync_files.hpp"

using namespace aurore::literals;

namespace ntp_pick
{
std::string region_label(const std::string& id)
{
    return aurore::getStr("playguard/clock/region_names/" + id);
}

// A server's icon in the pickers: its flag or globe from the Twemoji set of
// img/emoji/ (ntp::host_emoji()); a big provider's, or one whose picture the
// set lacks, a server.
std::string host_icon(const std::string& host)
{
    const std::string hex = ntp::host_emoji(host);
    if (hex.empty() || !paths::file_exists(std::string(AURORE_ASSET("img/emoji/")) + hex + ".png")) return "server";
    return "img/emoji/" + hex + ".png";
}

// A region's: its first server's (Europe's flag, the globe turned to the
// Americas…); the saved servers, the save icon.
std::string region_icon(const std::string& id)
{
    for (const auto& r : ntp::regions())
        if (id == r.id) return host_icon(r.hosts.front());
    return "save";
}

std::string find_region(const std::string& host)
{
    for (const auto& r : ntp::regions())
        for (const char* h : r.hosts)
            if (host == h) return r.id;
    return "custom";
}


void choose(const std::string& host, std::function<void(const std::string&)> done)
{
    std::vector<std::string> ids, labels, icons;
    for (const auto& r : ntp::regions()) { ids.push_back(r.id); labels.push_back(region_label(r.id)); }
    if (!config::get().custom_servers.empty()) { ids.push_back("custom"); labels.push_back(region_label("custom")); }
    for (const std::string& id : ids) icons.push_back(region_icon(id));
    int selected = (int)(std::find(ids.begin(), ids.end(), find_region(host)) - ids.begin());
    if (selected >= (int)ids.size()) selected = 0;
    klog::verbose("ntp", "picker: current {} (region {})", host, ids[selected]);
    ui::pick("playguard/clock/region"_i18n, labels, selected, [host, ids, done](int index) {
        const std::string region = ids[index];
        std::vector<std::string> hosts;
        if (region == "custom") hosts = config::get().custom_servers;
        else
            for (const auto& r : ntp::regions())
                if (region == r.id) hosts.assign(r.hosts.begin(), r.hosts.end());
        if (hosts.empty()) return;
        int at = (int)(std::find(hosts.begin(), hosts.end(), host) - hosts.begin());
        if (at >= (int)hosts.size()) at = 0;
        std::vector<std::string> host_icons;
        for (const std::string& h : hosts) host_icons.push_back(host_icon(h));
        ui::pick("playguard/clock/server"_i18n, hosts, at, [hosts, region, done](int i) {
            klog::debug("ntp", "picker: {} ({})", hosts[i], region);
            done(hosts[i]);
        }, true, {}, host_icons);
    }, true, {}, icons);
}

void follow_agent(const std::string& host, std::function<void()> done)
{
    if (host.empty() || app::read_only() || sync_files::agent_written_by_newer()) {
        klog::verbose("ntp", "agent follows {}: skipped ({})", host.empty() ? "(none)" : host,
                      host.empty() ? "no server" : app::read_only() ? "read-only" : "agent.conf from a newer version");
        return;
    }
    sync_files::AgentSettings now = sync_files::load_agent();
    if (now.ntp_server == host) {
        klog::verbose("ntp", "agent already uses {}", host);
        return;
    }
    klog::info("ntp", "agent time server {} -> {} (follows PlayGuard)", now.ntp_server, host);
    now.ntp_server = host;
    ui::write_later("agent.conf", [now, host, done]() {
        std::string error;
        if (!sync_files::save_agent(now, &error)) klog::warn("ntp", "agent.conf not saved: {}", error);
        if (done) aurore::sync(done);
    }, "agent.conf");
}
}   // namespace ntp_pick
