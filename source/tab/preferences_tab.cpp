// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/preferences_tab.hpp"

#include <vector>

#include <aurore/cadran/ui/cadran_frame.hpp>

#include "action/notices.hpp"
#include "action/sys_update_flow.hpp"
#include "ui/festive_overlay.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"

using namespace aurore::literals;

namespace
{
template <size_t N>
int index_of(const char* const (&list)[N], const std::string& value)
{
    for (size_t i = 0; i < N; i++)
        if (value == list[i]) return (int)i;
    return 0;
}

std::string tab_name(const std::string& tab)
{
    return aurore::getStr("playguard/tabs/" + tab);
}
}   // namespace

PreferencesTab::PreferencesTab()
    : TabBase("xml/tab/preferences.xml", false), list(this)
{
    language->registerClickAction([this](aurore::View*) {
        ui::pick_language(this->refresher());
        return true;
    });

    theme->registerClickAction([this](aurore::View*) {
        ui::pick_theme(this->refresher());
        return true;
    });
    // The colours: PlayGuard's, Aurore's presets or the user's theme files
    // (docs/themes.md), applied at once.
    palette->registerClickAction([this](aurore::View*) {
        ui::pick_palette(this->refresher());
        return true;
    });
    text_size->registerClickAction([this](aurore::View*) {
        ui::pick_text_size(this->refresher());
        return true;
    });
    effects->registerClickAction([this](aurore::View*) {
        std::vector<std::string> labels;
        for (const char* e : config::EFFECTS) labels.push_back(aurore::getStr(std::string("playguard/prefs/effects_values/") + e));
        // Automatic as Text size's (full on the TV), full, and still.
        const std::vector<std::string> icons = { "tv", "sparkle", "pause" };
        static_assert(sizeof(config::EFFECTS) / sizeof(config::EFFECTS[0]) == 3, "an icon for each choice");
        ui::pick("playguard/prefs/effects"_i18n, labels, index_of(config::EFFECTS, config::get().look.effects), [this](int i) {
            config::get().look.effects = config::EFFECTS[i];   // the next frame draws by it
            ui::save_config();
            this->refresh();
        }, true, {}, icons);
        return true;
    });

    // The main screen's sidebar: open, on its icons, or folding by itself.
    rail->registerClickAction([this](aurore::View*) {
        ui::pick_rail(this->refresher());
        return true;
    });

    start_tab->registerClickAction([this](aurore::View*) {
        std::vector<std::string> labels;
        for (const char* t : config::START_TABS) labels.push_back(tab_name(t));
        // Each tab's icon, as the sidebar draws it (ui/cadran_frame.cpp).
        const std::vector<std::string> icons = { "today", "timer",   "activity", "shield", "lock",
                                                 "history", "chip", "sparkle", "settings", "info" };
        static_assert(sizeof(config::START_TABS) / sizeof(config::START_TABS[0]) == 10, "an icon for each tab");
        ui::pick_grid("playguard/tools/start_tab"_i18n, labels, icons, index_of(config::START_TABS, config::get().start_tab), [this](int i) {
            config::get().start_tab = config::START_TABS[i];
            ui::save_config();
            this->refresh();
        });
        return true;
    });

    // The week's first day: the days of the play timer, the week of the hours
    // and the bedtime runs start there. Until one is chosen it is the
    // language's.
    week_start->registerClickAction([this](aurore::View*) {
        std::vector<std::string> labels;
        for (int d = 0; d < 7; d++) labels.push_back(ui::day_name(d));
        ui::pick("playguard/prefs/week_start"_i18n, labels, ui::week_first(), [this](int d) {
            config::get().week_start = d;
            ui::save_config();
            this->refresh();
        });
        return true;
    });

    start_child->init("playguard/prefs/start_child"_i18n, config::get().start_child, [](bool on) {
        config::get().start_child = on;
        ui::save_config();
    });
    intro->init("playguard/prefs/intro"_i18n, config::get().intro, [](bool on) {
        config::get().intro = on;
        ui::save_config();
    });
    // Seasonal decor: the kit's Christmas garland, firs and snow (kit_settings festive); its texts are the kit's.
    festive->init(ui::festive_setting_label(), config::get().festive, [](bool on) {
        config::get().festive = on;
        ui::save_config();
    });
    // The notification bell's kinds of entries (action/notices).
    notices_system->init("playguard/prefs/notices_system"_i18n, config::get().notices_system, [](bool on) {
        config::get().notices_system = on;
        ui::save_config();
        notices::apply_preferences();
        sys_update_flow::refresh_entries();
    });
    notices_summary->init("playguard/prefs/notices_summary"_i18n, config::get().notices_summary, [](bool on) {
        config::get().notices_summary = on;
        ui::save_config();
        notices::apply_preferences();
    });
    notices_reminders->init("playguard/prefs/notices_reminders"_i18n, config::get().notices_reminders, [](bool on) {
        config::get().notices_reminders = on;
        ui::save_config();
        notices::apply_preferences();
    });
    notices_ack_remind->init("playguard/prefs/notices_ack_remind"_i18n, config::get().notices_ack_remind, [](bool on) {
        config::get().notices_ack_remind = on;
        ui::save_config();
        notices::apply_preferences();
    });
    notices_others->init("playguard/prefs/notices_others"_i18n, config::get().notices_others, [](bool on) {
        config::get().notices_others = on;
        ui::save_config();
        notices::apply_preferences();
    });
    // The language, theme, text size and effects shared with the other
    // Boréale homebrews (action/shared_look): turned on, PlayGuard's become
    // theirs at their next start.
    look_shared->init("playguard/prefs/look_shared"_i18n, config::get().look_shared, [](bool on) {
        config::get().look_shared = on;
        ui::save_prefs();
    });
    // Support PlayGuard once a month at start-up (action/support_flow).
    support_reminder->init("playguard/prefs/support_reminder"_i18n, config::get().support_reminder, [](bool on) {
        config::get().support_reminder = on;
        ui::save_config();
    });

    this->list.tiles({ { "pf_language", "language" }, { "pf_theme", "contrast" }, { "pf_palette", "palette" },
                       { "pf_text_size", "eye" } }, false);
    this->list.apply({ { "pf_week_start", "calendar" }, { "pf_effects", "sparkle" }, { "pf_rail", "rail-auto" }, { "pf_look_shared", "palette" }, { "pf_start_tab", "home" }, { "pf_start_child", "timer" }, { "pf_intro", "bolt" }, { "pf_festive", "sparkle" }, { "pf_notices_system", "chip" }, { "pf_notices_summary", "calendar" },
                       { "pf_notices_reminders", "bell" }, { "pf_notices_ack_remind", "alert" }, { "pf_notices_others", "list" },
                       { "pf_support_reminder", "heart" } });
}

void PreferencesTab::refresh()
{
    const auto& cfg = config::get();
    language->setDetailText(ui::language_name(true));
    theme->setDetailText(ui::theme_name(true));
    palette->setDetailText(ui::palette_name());
    text_size->setDetailText(ui::text_size_name(true));
    effects->setDetailText(aurore::getStr("playguard/prefs/effects_values/" + std::string(config::EFFECTS[index_of(config::EFFECTS, cfg.look.effects)])));
    rail->setDetailText(ui::rail_name());
    week_start->setDetailText(ui::day_name(ui::week_first()));
    start_tab->setDetailText(tab_name(config::START_TABS[index_of(config::START_TABS, cfg.start_tab)]));
    start_child->setOn(cfg.start_child, false);
    intro->setOn(cfg.intro, false);
    festive->setOn(cfg.festive, false);
    notices_system->setOn(cfg.notices_system, false);
    notices_summary->setOn(cfg.notices_summary, false);
    notices_reminders->setOn(cfg.notices_reminders, false);
    notices_ack_remind->setOn(cfg.notices_ack_remind, false);
    notices_others->setOn(cfg.notices_others, false);
    look_shared->setOn(cfg.look_shared, false);
    support_reminder->setOn(cfg.support_reminder, false);
    this->list.sync();
    cadran::set_pill("");
}

aurore::View* PreferencesTab::create()
{
    return new PreferencesTab();
}
