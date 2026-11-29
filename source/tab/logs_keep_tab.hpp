// LogsKeepTab — About › Developer › Reports kept: how many diagnostic reports,
// crash files, session logs and links of reports sent online are kept, by
// number, age and size (the newest always stays).
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

#include "tab/tab_base.hpp"

namespace logs_keep
{
// The three limits on one line ("The 20 newest · Never · No limit").
std::string summary();
}

class LogsKeepTab : public TabBase
{
  public:
    LogsKeepTab();

  protected:
    void refresh() override;

  private:
    AURORE_BIND(aurore::DetailCell, keep, "lk_keep");
    AURORE_BIND(aurore::DetailCell, days, "lk_days");
    AURORE_BIND(aurore::DetailCell, mb,   "lk_mb");
    AURORE_BIND(aurore::Label,      note, "lk_note");
};
