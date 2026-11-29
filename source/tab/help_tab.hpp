// HelpTab — About › Help & diagnostics, a screen of its own: first steps,
// sending a report online, and the diagnostic report (export, and the GitHub
// account it is sent with, shown once signed in). What is for developers is
// in DevTab (About › Developer).
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include "tab/tab_base.hpp"

class HelpTab : public TabBase
{
  public:
    HelpTab();

  protected:
    void refresh() override;

  private:
    AURORE_BIND(aurore::DetailCell,  first_steps, "hp_first_steps");
    AURORE_BIND(aurore::DetailCell,  export_cell, "hp_export");
    AURORE_BIND(aurore::Label,       export_note, "hp_export_note");
    AURORE_BIND(aurore::DetailCell,  upload,      "hp_upload");
    AURORE_BIND(aurore::DetailCell,  github,      "hp_github");
    AURORE_BIND(aurore::Label,       upload_note, "hp_upload_note");
};
