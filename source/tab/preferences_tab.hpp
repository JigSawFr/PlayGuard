// PreferencesTab — PlayGuard itself: language, theme, palette and text
// size as tiles, visual effects, the look shared with the other homebrews, the
// week start, the sidebar and the start tabs, the intro, seasonal decor and the monthly
// "Support PlayGuard" reminder; the kinds of notifications; the logs. The first group
// and the reminders are boreale-kit's (view/prefs_rows), the others PlayGuard's. A setting
// that shapes one feature lives in that feature's tab; the change history and backups
// have their own (History & backups), checking how PlayGuard updates, the first steps
// and Help & diagnostics are in About.
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore/cadran/ui/cadran_list.hpp>

#include "tab/tab_base.hpp"
#include "view/prefs_rows.hpp"

class PreferencesTab : public TabBase
{
  public:
    PreferencesTab();
    static aurore::View* create();

  protected:
    void refresh() override;

  private:
    cadran::List       list;
    prefs_rows::Rows   rows;   // boreale-kit's lines
    aurore::DetailCell*  week_start = nullptr;
    aurore::DetailCell*  rail = nullptr;
    aurore::DetailCell*  start_tab = nullptr;
    aurore::BooleanCell* start_child = nullptr;
    aurore::BooleanCell* notices_system = nullptr;
    aurore::BooleanCell* notices_summary = nullptr;
    aurore::BooleanCell* notices_reminders = nullptr;
    aurore::BooleanCell* notices_ack_remind = nullptr;
    aurore::BooleanCell* notices_others = nullptr;
    aurore::DetailCell*  log_level = nullptr;
    aurore::DetailCell*  log_max_kb = nullptr;
    aurore::DetailCell*  log_keep_files = nullptr;
    aurore::DetailCell*  logs_keep = nullptr;
    aurore::DetailCell*  logs_days = nullptr;
    aurore::DetailCell*  logs_mb = nullptr;
};
