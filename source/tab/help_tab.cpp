// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/help_tab.hpp"

#include <aurore/cadran/ui/cadran_list.hpp>

#include "action/github_login_flow.hpp"
#include "action/upload_flow.hpp"
#include "activity/onboarding_activity.hpp"
#include "kit_text.hpp"
#include "ui/play_ui.hpp"
#include "util/diagnostics.hpp"
#include "util/github_auth.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

HelpTab::HelpTab()
    : TabBase("xml/tab/help.xml", false)
{
    export_note->setSingleLine(false);

    first_steps->registerClickAction([](aurore::View*) {
        aurore::Application::pushActivity(new OnboardingActivity());
        return true;
    });
    export_note->setText(aurore::getStr("playguard/tools/export_note", paths::logs_dir()));

    export_cell->registerClickAction([](aurore::View*) {
        std::string err;
        std::string path = diagnostic::save(diagnostic::current_report(), &err);
        if (path.empty()) ui::error(kit_text::str("toast/diag_err"), err);
        else ui::notify(kit_text::str("toast/diag_saved", path));
        return true;
    });

    // Only reads and the network: also offered in read-only mode.
    upload_note->setSingleLine(false);
    upload->registerClickAction([](aurore::View*) {
        upload_flow::choose();
        return true;
    });
    // The account a report goes with: signing out takes it off the console.
    // Shown once signed in (Send a report online signs in).
    github->registerClickAction([this](aurore::View*) {
        github_login_flow::open(this->refresher());
        return true;
    });

    cadran::List list(this, true);
    list.apply({ { "hp_first_steps", "sparkle" }, { "hp_upload", "upload" }, { "hp_export", "file" }, { "hp_github", "user" } });
}

void HelpTab::refresh()
{
    // Signing out takes the account off the console: the line is there once
    // signed in (Send a report online signs in).
    const bool signed_in = !github_auth::token().empty();
    ui::set_visible(github.getView(), signed_in);
    github->setDetailText(signed_in ? "playguard/github/signed_in_short"_i18n : "playguard/github/not_signed_in"_i18n);
}
