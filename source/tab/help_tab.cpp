// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/help_tab.hpp"

#include <aurore/cadran/ui/cadran_list.hpp>

#include "activity/onboarding_activity.hpp"
#include "kit_text.hpp"
#include "ui/inline_box.hpp"
#include "ui/play_ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

HelpTab::HelpTab()
    : TabBase("xml/tab/help.xml", false)
{
    // Getting started (boreale-kit), the guide again (the app's own line), then Diagnostics (boreale-kit).
    help_rows::add_start(column, rows);
    auto* first_steps = new aurore::DetailCell();
    first_steps->setId("hp_first_steps");
    first_steps->setText("playguard/onboarding/open"_i18n);
    first_steps->setOpens(true);
    first_steps->registerClickAction([](aurore::View*) {
        klog::info("tab", "help: guide opened again");
        aurore::Application::pushActivity(new OnboardingActivity());
        return true;
    });
    column->addView(first_steps);
    help_rows::add_diagnostics(column, rows, this->refresher());
    ui::inline_box(column);   // its lines join the screen's column, so that the list dresses them

    std::vector<std::pair<const char*, const char*>> icons = { { "hp_first_steps", "sparkle" }, { help_rows::ID_UPLOAD, "upload" } };
    for (const auto& i : help_rows::ICONS) icons.emplace_back(i.id, i.icon);
    cadran::List list(this, true);
    list.apply(icons);
}

void HelpTab::refresh()
{
    // Signing out takes the account off the console: the line is there once signed in.
    klog::verbose("tab", "help: refresh");
    help_rows::refresh(rows, false);
}
