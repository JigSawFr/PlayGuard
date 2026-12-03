// AboutTab — the installed PlayGuard and help with it: the hero (Ⓐ opens every
// version's release notes, SysNotesActivity; seven presses of a hidden Ⓨ turn the
// developer tools on), its updates (check now, every day, how, sphaira's menu),
// Help (Help & diagnostics on a screen of its own, Developer), the credits, how to
// support it (the funding links as QR codes, to scan with a phone) and "Made in
// France". The parts are boreale-kit's (view/about_rows, view/updates_rows); PlayGuard
// gives them its tagline, release notes, screens and credits.
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore/cadran/ui/cadran_list.hpp>

#include "tab/tab_base.hpp"
#include "view/about_rows.hpp"
#include "view/updates_rows.hpp"

class AboutTab : public TabBase
{
  public:
    AboutTab();
    static aurore::View* create();

  protected:
    void refresh() override;

  private:
    cadran::List list;
    AURORE_BIND(aurore::Box, updates_box, "ab_updates");
    updates_rows::Rows updates;   // boreale-kit's lines, added in the constructor
    about_rows::Rows   about;     // the hero, Help, the credits and Support, boreale-kit's too
};
