// ntp_pick — the time server picker (region, then server) and the agent's
// copy of the choice. One setting: PlayGuard's `ntp_server` (config.json); the
// agent's `ntp_server` (agent.conf) only follows it.
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <string>

namespace ntp_pick
{
// The region an NTP host belongs to ("custom" for a host outside the lists).
std::string find_region(const std::string& host);
// Its localised name.
std::string region_label(const std::string& id);
// The pickers' icons: a server's flag or globe, a region's first server's.
std::string host_icon(const std::string& host);
std::string region_icon(const std::string& id);

// Region picker, then server picker, the way the Clock tab shows them. `host` is
// the current server; `done` receives the one the user picked, on the UI thread.
void choose(const std::string& host, std::function<void(const std::string& host)> done);

// Make the agent's time server (agent.conf) the one PlayGuard uses, written off
// the UI thread and only when the two differ. Not while PlayGuard is read-only
// or when a newer version wrote agent.conf. `done` (may be empty) runs on the UI
// thread after the write.
void follow_agent(const std::string& host, std::function<void()> done = {});
}   // namespace ntp_pick
