// DevTab — About › Developer, a screen of its own (shown once enabled by seven
// presses on About › Version), in sections: the two modes; how PlayGuard was
// launched and its data folder; the reports (the diagnostic report, how many
// are kept, clearing the cache and the log files); the measures (play-timer
// recording, frame statistics, glow, encryption); the firmware and the builds
// (self-test, block comparison, firmware screen, migrations, other builds).
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include "activity/dev_rows.hpp"
#include "tab/tab_base.hpp"

class DevTab : public TabBase
{
  public:
    DevTab();

  protected:
    void refresh() override;

  private:
    dev_rows::Rows rows;   // boreale-kit's lines (modes, reports, measures, build)

    AURORE_BIND(aurore::Box,         modes_box,    "dv_modes_box");
    AURORE_BIND(aurore::Box,         reports_box,  "dv_reports_box");
    AURORE_BIND(aurore::Box,         measures_box, "dv_measures_box");
    AURORE_BIND(aurore::Box,         build_box,    "dv_build_box");
    AURORE_BIND(aurore::DetailCell,  firmware,    "dv_firmware");
    AURORE_BIND(aurore::DetailCell,  ams,         "dv_ams");
    AURORE_BIND(aurore::DetailCell,  build_id,    "dv_build_id");
    AURORE_BIND(aurore::DetailCell,  launch,      "dv_launch");
    AURORE_BIND(aurore::DetailCell,  data,        "dv_data");
    AURORE_BIND(aurore::BooleanCell, dev_pt_log,  "dv_pt_log");
    AURORE_BIND(aurore::DetailCell,  dev_self_test, "dv_self_test");
    AURORE_BIND(aurore::DetailCell,  dev_pt_block,"dv_pt_block");
    AURORE_BIND(aurore::DetailCell,  dev_gate,    "dv_gate");
    AURORE_BIND(aurore::DetailCell,  dev_forget,  "dv_forget");
    AURORE_BIND(aurore::DetailCell,  dev_migrations, "dv_migrations");
};
