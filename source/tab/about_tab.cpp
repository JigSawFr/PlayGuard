// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/about_tab.hpp"

#include <aurore/cadran/ui/cadran_frame.hpp>

#include "action/sys_notes_flow.hpp"
#include "app.hpp"
#include "kit_text.hpp"
#include "tab/dev_tab.hpp"
#include "tab/help_tab.hpp"
#include "ui/inline_box.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "view/made_in_france.hpp"

using namespace aurore::literals;

namespace
{
// The version line when a newer release is known: the release the last update
// check found, with the commit in developer mode and the modes, as Console's.
std::string newer_status(bool* newer)
{
    std::string flags;
    if (app::read_only()) flags += " · " + kit_text::str("about/flag_read_only");
    if (app::dev_mode()) flags += " · " + kit_text::str("about/flag_dev");
    const std::string commit = app::dev_mode() && !app::commit().empty() ? " (" + app::commit() + ")" : "";
    return sys_notes_flow::status_text(sys_notes::Which::PlayGuard, newer) + commit + flags;
}

about_rows::Hooks hooks()
{
    about_rows::Hooks h;
    h.tagline = "playguard/cadran/about/tagline"_i18n;
    h.open_notes = []() {
        klog::info("tab", "about: release notes opened");
        sys_notes_flow::open(sys_notes::Which::PlayGuard);
    };
    h.newer_status = newer_status;
    h.release_pr = app::release_pr;   // "RC #n" on the version line of a release pull request build
    h.turn_dev_mode_on = []() {
        klog::info("tab", "about: developer mode turned on (was {})", app::dev_mode());
        app::set_dev_mode(true, true, "playguard/dev/enabled"_i18n,
                          "playguard/dev/enabled"_i18n + " " + kit_text::str("toast/config_err"));
    };
    h.open_help = []() {
        klog::debug("tab", "about: help opened");
        ui::open_screen(new HelpTab(), kit_text::str("prefs/help"));
    };
    h.open_dev = []() {
        klog::debug("tab", "about: developer section opened (developer mode {})", app::dev_mode());
        ui::open_screen(new DevTab(), "playguard/dev/section"_i18n);
    };
    // The credits besides the kit's (the developer, the interface, the family, the licence, the source).
    h.credits = { { "playguard/about/credit_upstream"_i18n, "playguard/about/credit_upstream_value"_i18n },
                  { "playguard/about/credit_fixes"_i18n, "anbingxi" } };
    return h;
}
}   // namespace

AboutTab::AboutTab()
    : TabBase("xml/tab/about.xml", false), list(this), about(hooks())
{
    aurore::Box* column = this->list.content();
    // The hero first, then the updates (the XML's box), Help, the credits and Support.
    about.add_hero(column);
    updates = updates_rows::add(updates_box, this->refresher());
    ui::inline_box(updates_box);   // its lines join the column, so that the list dresses them as the others
    about.add_help(column);
    about.add_credits(column);
    about.add_support(column);
    auto* made_in_france = new MadeInFrance();
    made_in_france->setMarginTop(32);
    made_in_france->setMarginBottom(8);
    column->addView(made_in_france);

    std::vector<std::pair<const char*, const char*>> icons;
    for (const auto& i : about_rows::ICONS) icons.emplace_back(i.id, i.icon);
    for (const auto& i : updates_rows::ICONS) icons.emplace_back(i.id, i.icon);
    this->list.apply(icons);
}

void AboutTab::refresh()
{
    klog::verbose("tab", "about: refresh");
    updates_rows::refresh(updates);
    about.refresh();
    this->list.sync();
    cadran::set_pill("");
}

aurore::View* AboutTab::create()
{
    return new AboutTab();
}
