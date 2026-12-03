// HelpTab — About › Help & diagnostics, a screen of its own: first steps,
// sending a report online, and the diagnostic report (export, and the GitHub
// account it is sent with, shown once signed in). What is for developers is
// in DevTab (About › Developer).
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include "tab/tab_base.hpp"
#include "view/help_rows.hpp"

class HelpTab : public TabBase
{
  public:
    HelpTab();

  protected:
    void refresh() override;

  private:
    AURORE_BIND(aurore::Box, column, "hp_column");
    help_rows::Rows rows;   // boreale-kit's lines
};
