// DevTab — About › Developer, a screen of its own (shown once enabled by seven
// presses on About › Version), in sections: the two modes; how PlayGuard was
// launched and its data folder; the reports (the diagnostic report, how many
// are kept, clearing the cache and the log files); the measures (play-timer
// recording, frame statistics, glow, encryption); the firmware and the builds
// (self-test, block comparison, firmware screen, migrations, other builds).
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include "tab/tab_base.hpp"

class DevTab : public TabBase
{
  public:
    DevTab();

  protected:
    void refresh() override;

  private:
    aurore::RepeatingTimer stats_timer;   // the frame statistics' last line, every second while they run

    void update_frame_stats();

    AURORE_BIND(aurore::BooleanCell, dev_mode,    "dv_mode");
    AURORE_BIND(aurore::BooleanCell, dev_read_only, "dv_read_only");
    AURORE_BIND(aurore::DetailCell,  launch,      "dv_launch");
    AURORE_BIND(aurore::DetailCell,  data,        "dv_data");
    AURORE_BIND(aurore::DetailCell,  dev_report,  "dv_report");
    AURORE_BIND(aurore::DetailCell,  logs_keep,   "dv_logs_keep");
    AURORE_BIND(aurore::DetailCell,  logs_keep_days, "dv_logs_keep_days");
    AURORE_BIND(aurore::DetailCell,  logs_keep_mb, "dv_logs_keep_mb");
    AURORE_BIND(aurore::Label,       logs_note,   "dv_logs_note");
    AURORE_BIND(aurore::DetailCell,  dev_clear_cache, "dv_clear_cache");
    AURORE_BIND(aurore::DetailCell,  dev_clear_logs, "dv_clear_logs");
    AURORE_BIND(aurore::BooleanCell, dev_pt_log,  "dv_pt_log");
    AURORE_BIND(aurore::BooleanCell, dev_frame_stats, "dv_frame_stats");
    AURORE_BIND(aurore::Label,       dev_frame_stats_last, "dv_frame_stats_last");
    AURORE_BIND(aurore::BooleanCell, dev_glow, "dv_glow");
    AURORE_BIND(aurore::DetailCell,  dev_crypto,  "dv_crypto");
    AURORE_BIND(aurore::DetailCell,  dev_crypto_bench, "dv_crypto_bench");
    AURORE_BIND(aurore::DetailCell,  dev_self_test, "dv_self_test");
    AURORE_BIND(aurore::DetailCell,  dev_pt_block,"dv_pt_block");
    AURORE_BIND(aurore::DetailCell,  dev_gate,    "dv_gate");
    AURORE_BIND(aurore::DetailCell,  dev_forget,  "dv_forget");
    AURORE_BIND(aurore::DetailCell,  dev_migrations, "dv_migrations");
    AURORE_BIND(aurore::DetailCell,  dev_build,   "dv_build");
};
