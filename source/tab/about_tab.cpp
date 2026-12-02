// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/about_tab.hpp"

#include <aurore/cadran/ui/cadran_frame.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/view/cadran_digits.hpp>

#include "action/sys_notes_flow.hpp"
#include "action/update_flow.hpp"
#include "activity/onboarding_activity.hpp"
#include "app.hpp"
#include "kit_text.hpp"
#include "tab/dev_tab.hpp"
#include "tab/help_tab.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "view/funding.hpp"

using namespace aurore::literals;

AboutTab::AboutTab()
    : TabBase("xml/tab/about.xml", false), list(this)
{
    namespace kit = cadran::kit;
    support_note->setSingleLine(false);
    update_cell->registerClickAction([](aurore::View*) {
        update_flow::check_now();
        return true;
    });

    // How PlayGuard updates (checking now is the line above).
    update_daily->init("playguard/tools/update_daily"_i18n, config::get().update_daily, [](bool on) {
        config::get().update_daily = on;
        ui::save_config();
    });
    update_via->registerClickAction([this](aurore::View*) {
        update_flow::choose_method(this->refresher());
        return true;
    });
    // PlayGuard's own entry in sphaira's GitHub menu (written when sphaira is
    // there, removed when off).
    sphaira_entry->init("playguard/tools/sphaira_entry"_i18n, config::get().sphaira_entry, [](bool on) {
        config::get().sphaira_entry = on;
        ui::save_config();
        update_flow::sync_sphaira_entry();
    });
    // The guide again (Help & diagnostics also has it).
    first_steps->setDetailText(ui::opens());
    first_steps->registerClickAction([](aurore::View*) {
        aurore::Application::pushActivity(new OnboardingActivity());
        return true;
    });


    help->setDetailText(ui::opens());
    help->registerClickAction([](aurore::View*) {
        ui::open_screen(new HelpTab(), kit_text::str("prefs/help"));
        return true;
    });

    // The developer tools: a line of their own once developer mode is on.
    dev->setDetailText(ui::opens());
    dev->registerClickAction([](aurore::View*) {
        ui::open_screen(new DevTab(), "playguard/dev/section"_i18n);
        return true;
    });

    // Who made it, what it builds on, its licence, and its source as a QR
    // code: one dialog (they were six lines). The funding links do not
    // change either: set once.
    credits->setDetailText(ui::opens("GPLv3"));
    credits->registerClickAction([](aurore::View*) {
        const auto line = [](const char* title, const std::string& value) {
            return aurore::getStr("playguard/common/line", aurore::getStr(title), value);
        };
        const std::string text = line("playguard/about/credit_author", "JigSawFr") + "\n" +
                                 line("playguard/about/credit_upstream", "playguard/about/credit_upstream_value"_i18n) + "\n" +
                                 line("playguard/about/credit_fixes", "anbingxi") + "\n" +
                                 line("playguard/about/credit_ui", "Aurore (Apache 2.0)") + "\n" +
                                 line("playguard/about/credit_family", "Boréale (boreale.dev)") + "\n" +
                                 line("playguard/tools/license", "GPLv3") + "\n" +
                                 line("playguard/tools/source", app::repo_url());
        ui::qr_dialog(text, app::repo_url());
        return true;
    });
    funding->addView(funding::cards(180, true));
    // The mark, the name and the version first.
    if (aurore::Box* column = this->list.content()) {
        aurore::Box* hero = kit::top_card(false);
        hero->setAxis(aurore::Axis::ROW);
        hero->setAlignItems(aurore::AlignItems::CENTER);
        hero->setMarginTop(10);
        hero->setMarginBottom(6);
        hero->setPadding(24, 30, 24, 30);
        // Ⓐ opens every version's notes, from the releases on GitHub, as for
        // Atmosphère and hekate on their rows in Console: the installed one,
        // the newer and the older ones. Seven presses of a hidden Ⓨ turn the
        // developer tools on.
        hero->setFocusable(true);
        hero->registerAction("playguard/sys_notes/hint"_i18n, aurore::BUTTON_A, [](aurore::View*) {
            sys_notes_flow::open(sys_notes::Which::PlayGuard);
            return true;
        }, false, false, aurore::SOUND_CLICK);
        hero->registerAction("", aurore::BUTTON_Y, [this](aurore::View*) {
            this->count_version_press();
            return true;
        }, true, false, aurore::SOUND_CLICK);
#if !defined(__SWITCH__) && !defined(__EMSCRIPTEN__)
        // The desktop build: the keyboard has no Ⓨ, so the Y key (smoke test). Not in
        // a browser, where the page presses Ⓨ itself for the Y key (web/README.md).
        hero->registerAction(aurore::AuroreKeyCombination(aurore::AURORE_KBD_KEY_Y), [this](aurore::View*) {
            this->count_version_press();
            return true;
        });
#endif
        auto* badge = new aurore::Box(aurore::Axis::ROW);
        badge->setWidth(84);
        badge->setHeight(84);
        badge->setCornerRadius(24);
        badge->setShrink(0);
        badge->setThemeColor("backgroundColor", "cadran/teal_soft");
        badge->setAlignItems(aurore::AlignItems::CENTER);
        badge->setJustifyContent(aurore::JustifyContent::CENTER);
        badge->setMarginRight(22);
        badge->addView(kit::icon("mark", 52, "cadran/teal"));
        hero->addView(badge);
        auto* text = new aurore::Box(aurore::Axis::COLUMN);
        text->setGrow(1.0f);
        text->setWidth(0);
        auto* name = new CadranDigits();
        name->setText("PlayGuard");
        name->setFontSize(36);
        text->addView(name);
        this->version_line = kit::label("", 16, "cadran/text2");
        this->version_line->setMarginTop(4);
        text->addView(this->version_line);
        aurore::Label* tagline = kit::label("playguard/cadran/about/tagline"_i18n, 15, "cadran/text3");
        tagline->setMarginTop(6);
        text->addView(tagline);
        hero->addView(text);
        column->addView(hero, 0);
    }
    this->list.apply({ { "ab_update", "download" }, { "ab_update_daily", "calendar" }, { "ab_update_via", "server" },
                       { "ab_sphaira_entry", "download" }, { "ab_first_steps", "sparkle" }, { "ab_help", "tools" }, { "ab_dev", "code" },
                       { "ab_credits", "user" } });
}

void AboutTab::count_version_press()
{
    if (app::dev_mode()) {
        ui::notify("playguard/dev/already_on"_i18n);
        return;
    }
    // Seven presses, at most 3 s apart.
    const aurore::Time now = aurore::getCPUTimeUsec();
    if (now - this->last_version_press > 3000000) this->version_presses = 0;
    this->last_version_press = now;
    const int left = 7 - ++this->version_presses;
    if (left > 0) {
        if (left == 1) ui::notify("playguard/dev/presses_left_one"_i18n);
        else if (left <= 3) ui::notify(aurore::getStr("playguard/dev/presses_left", left));
        return;
    }
    this->version_presses = 0;
    app::set_dev_mode(true, true, "playguard/dev/enabled"_i18n,
                      "playguard/dev/enabled"_i18n + " " + kit_text::str("toast/config_err"));
    ui::on_mode_changed();
}

void AboutTab::refresh()
{
    const auto& cfg = config::get();
    update_cell->setDetailText(cfg.update_checked.empty() ? "" : aurore::getStr("playguard/tools/update_last", cfg.update_checked));
    std::string flags;
    if (app::read_only()) flags += " · " + "playguard/tools/flag_read_only"_i18n;
    if (app::dev_mode()) flags += " · " + "playguard/tools/flag_dev"_i18n;
    // Developer mode: the commit too, to tell development builds apart.
    const std::string commit = app::dev_mode() && !app::commit().empty() ? " (" + app::commit() + ")" : "";
    // With the newer release the last update check found, as in Console.
    bool newer = false;
    const std::string status = sys_notes_flow::status_text(sys_notes::Which::PlayGuard, &newer) + commit + flags;
    update_daily->setOn(cfg.update_daily, false);
    update_via->setDetailText(update_flow::method_text());
    sphaira_entry->setOn(cfg.sphaira_entry, false);
    ui::set_visible(dev.getView(), app::dev_mode());
    this->list.sync();
    if (this->version_line) {
        // The newer release the last update check found, in amber.
        std::string version_text = app::commit().empty() ? app::display_version() : app::display_version() + " · " + app::commit();
        // A build of the release pull request is not the release: say so.
        if (app::release_pr() > 0)
            version_text += " · " + aurore::getStr("playguard/tools/release_candidate", std::to_string(app::release_pr()));
        this->version_line->setText(newer ? status : aurore::getStr("playguard/cadran/about/version", version_text) + flags);
        this->version_line->setThemeColor("textColor", newer ? "cadran/amber" : "cadran/text2");
    }
    cadran::set_pill("");
}

aurore::View* AboutTab::create()
{
    return new AboutTab();
}
