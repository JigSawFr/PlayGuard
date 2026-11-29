// PublishedActivity — Console › Remote access › Published data: what PlayGuard
// publishes to the broker beside the parental controls (always published), one
// switch each (sync.conf). Every change goes through the PIN check of a
// console change, like the rest of the link's settings (sync_conf_edit).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>
#include <string>
#include <vector>

#include <aurore/cadran/ui/guarded.hpp>

#include "sync/sync_conf.h"

class PublishedActivity : public aurore::Activity
{
  public:
    CONTENT_FROM_XML_RES("activity/published.xml");

    // "5/8": how many of the switches are on, of how many (the line of the
    // link's screen that opens this one).
    static std::string summary(const SyncConf& conf);

    void onContentAvailable() override;
    ~PublishedActivity() override;

  private:
    SyncConf conf{};
    // False once the screen is gone: a save finishing after it touches nothing
    // (ui::guarded).
    ui::Alive alive = ui::make_alive();

    void refresh();
    bool commit(SyncConf next);
    // What is published: each switch, its title and its setting.
    struct Item {
        aurore::BooleanCell* cell;
        const char* title;
        bool SyncConf::*flag;
    };
    std::vector<Item> items();

    AURORE_BIND(aurore::Label,       note,        "pb_note");
    AURORE_BIND(aurore::BooleanCell, pub_activity, "pb_activity");
    AURORE_BIND(aurore::BooleanCell, pub_games,   "pb_games");
    AURORE_BIND(aurore::BooleanCell, pub_icons,   "pb_icons");
    AURORE_BIND(aurore::BooleanCell, pub_console, "pb_console");
    AURORE_BIND(aurore::BooleanCell, pub_network, "pb_network");
    AURORE_BIND(aurore::BooleanCell, pub_hardware, "pb_hardware");
    AURORE_BIND(aurore::BooleanCell, serial,      "pb_serial");
    AURORE_BIND(aurore::BooleanCell, report,      "pb_report");
};
