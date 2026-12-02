// SyncActivity — Console › Remote access: the remote link's settings that are
// PlayGuard's (sync.conf: what orders from Home Assistant may do, what is
// published, on the screen "Published data"; the broker's, link.conf, are
// boreale-kit's screen, opened from here), the agent's own checks (agent.conf), its live status, "Sync now" and its log. Every change
// of a setting goes through the PIN check of a console change (Security ›
// Protect PlayGuard with the PIN): the link can change the console.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>
#include <memory>
#include <string>
#include <vector>

#include <aurore/cadran/ui/guarded.hpp>

#include "sync/sync_conf.h"
#include "util/sync_files.hpp"

class SyncActivity : public aurore::Activity
{
  public:
    CONTENT_FROM_XML_RES("activity/sync.xml");

    // What the kit's broker screen asks of PlayGuard (PIN, the console's id,
    // the link read again); set once, before the screen opens.
    static void install_broker_hooks();

    void onContentAvailable() override;
    void onResume() override;
    ~SyncActivity() override;

  private:
    SyncConf conf{};
    sync_files::AgentSettings agent{};   // agent.conf: the agent's own network checks
    // False once the screen is gone: a save finishing after it touches nothing
    // (ui::guarded).
    ui::Alive alive = ui::make_alive();
    aurore::RepeatingTimer status_timer;
    std::string status_line;   // what the status cell says
    bool broker_opened = false;   // the kit's broker screen was opened from here
    bool published_opened = false;   // so was "Published data"

    void refresh();
    void refresh_status();
    void refresh_ha_install();   // the integration's cell: installed, newer release
    // After the PIN check: shows `next`, saves sync.conf off the UI thread
    // (ui::write_later), then applies it. False when refused (the settings on
    // screen go back); a save that fails says so and shows the file again.
    bool commit(SyncConf next);
    // The same for agent.conf (the agent's checks and its time server): the
    // PIN check, then the save off the UI thread; the agent reads the file again
    // by its date. False when refused (the settings on screen go back).
    bool commit_agent(const sync_files::AgentSettings& next);
    AURORE_BIND(aurore::Label,       intro,     "sy_intro");
    AURORE_BIND(aurore::DetailCell,  broker,    "sy_broker");
    AURORE_BIND(aurore::DetailCell,  policy,    "sy_policy");
    AURORE_BIND(aurore::BooleanCell, timer,     "sy_timer");
    AURORE_BIND(aurore::DetailCell,  ha_install, "sy_ha_install");
    AURORE_BIND(aurore::BooleanCell, discovery, "sy_discovery");
    AURORE_BIND(aurore::DetailCell,  published, "sy_published");
    AURORE_BIND(aurore::DetailCell,  status,    "sy_status");
    AURORE_BIND(aurore::DetailCell,  sync_now,  "sy_sync_now");
    AURORE_BIND(aurore::DetailCell,  log,       "sy_log");
    AURORE_BIND(aurore::DetailCell,  id,        "sy_id");
    AURORE_BIND(aurore::BooleanCell, agent_versions, "sy_agent_versions");
    AURORE_BIND(aurore::BooleanCell, agent_clock, "sy_agent_clock");
    AURORE_BIND(aurore::DetailCell,  agent_ntp, "sy_agent_ntp");
    AURORE_BIND(aurore::Label,       agent_note, "sy_agent_note");
    AURORE_BIND(aurore::Label,       note,      "sy_note");
};
