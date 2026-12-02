// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/preferences_tab.hpp"

#include <vector>

#include <aurore/cadran/ui/cadran_frame.hpp>

#include <functional>

#include "action/log_prefs_flow.hpp"
#include "activity/log_activity.hpp"
#include "action/log_prune_flow.hpp"
#include "action/notices.hpp"
#include "action/sys_update_flow.hpp"
#include "ui/festive_overlay.hpp"
#include "ui/play_ui.hpp"
#include "kit_text.hpp"
#include "util/config.hpp"
#include "util/paths.hpp"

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

// The limits of the reports and crash files kept (config logs_keep*).
std::string keep_text(int n)
{
    return n == 0 ? "playguard/tools/logs_keep_all"_i18n : aurore::getStr("playguard/tools/logs_keep_n", n);
}
std::string days_text(int n)
{
    return n == 0 ? "playguard/tools/logs_days_never"_i18n : aurore::getStr("playguard/tools/logs_days_n", n);
}
std::string mb_text(int n)
{
    return n == 0 ? "playguard/common/no_limit"_i18n : kit_text::str("dev/size_mb", n);
}

// A picker over `values` for `field`; the limits apply at once.
template <size_t N>
void pick_limit(const std::string& title, const int (&values)[N], int& field, std::string (*text)(int),
                std::function<void()> done)
{
    std::vector<std::string> labels;
    int selected = 0;
    for (size_t i = 0; i < N; i++) {
        labels.push_back(text(values[i]));
        if (values[i] == field) selected = (int)i;
    }
    ui::pick(title, labels, selected, [&values, &field, done](int i) {
        field = values[i];
        ui::save_config();
        log_prune_flow::run();
        done();
    });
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

    // Logs: what the journals record and how their files rotate (action/log_prefs_flow), and how
    // many reports are kept (the newest always stays).
    logs_note->setSingleLine(false);
    logs_note->setText("playguard/prefs/log_note"_i18n + "\n\n" + aurore::getStr("playguard/tools/logs_note", paths::logs_dir()));
    log_open->registerClickAction([](aurore::View*) {
        aurore::Application::pushActivity(new LogActivity(LogActivity::Source::App));
        return true;
    });
    log_level->registerClickAction([this](aurore::View*) {
        log_prefs_flow::pick_level(this->refresher());
        return true;
    });
    log_max_kb->registerClickAction([this](aurore::View*) {
        log_prefs_flow::pick_max_kb(this->refresher());
        return true;
    });
    log_keep_files->registerClickAction([this](aurore::View*) {
        log_prefs_flow::pick_keep_files(this->refresher());
        return true;
    });
    logs_keep->registerClickAction([this](aurore::View*) {
        pick_limit("playguard/tools/logs_keep"_i18n, config::LOGS_KEEP, config::get().logs_keep, keep_text,
                   this->refresher());
        return true;
    });
    logs_days->registerClickAction([this](aurore::View*) {
        pick_limit("playguard/tools/logs_keep_days"_i18n, config::LOGS_KEEP_DAYS, config::get().logs_keep_days,
                   days_text, this->refresher());
        return true;
    });
    logs_mb->registerClickAction([this](aurore::View*) {
        pick_limit("playguard/tools/logs_keep_mb"_i18n, config::LOGS_KEEP_MB, config::get().logs_keep_mb, mb_text,
                   this->refresher());
        return true;
    });

    this->list.tiles({ { "pf_language", "language" }, { "pf_theme", "contrast" }, { "pf_palette", "palette" },
                       { "pf_text_size", "eye" } }, false);
    this->list.apply({ { "pf_week_start", "calendar" }, { "pf_effects", "sparkle" }, { "pf_rail", "rail-auto" }, { "pf_look_shared", "palette" }, { "pf_start_tab", "home" }, { "pf_start_child", "timer" }, { "pf_intro", "bolt" }, { "pf_festive", "sparkle" }, { "pf_notices_system", "chip" }, { "pf_notices_summary", "calendar" },
                       { "pf_notices_reminders", "bell" }, { "pf_notices_ack_remind", "alert" }, { "pf_notices_others", "list" },
                       { "pf_support_reminder", "heart" }, { "pf_log_open", "list" }, { "pf_log_level", "list" }, { "pf_log_max_kb", "save" },
                       { "pf_log_keep_files", "folder" }, { "pf_logs_keep", "folder" }, { "pf_logs_days", "calendar" },
                       { "pf_logs_mb", "save" } });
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
    log_level->setDetailText(log_prefs_flow::level_label(log_prefs_flow::level_index()));
    log_max_kb->setDetailText(log_prefs_flow::size_text(cfg.log_max_kb));
    log_keep_files->setDetailText(std::to_string(cfg.log_keep_files));
    logs_keep->setDetailText(keep_text(cfg.logs_keep));
    logs_days->setDetailText(days_text(cfg.logs_keep_days));
    logs_mb->setDetailText(mb_text(cfg.logs_keep_mb));
    this->list.sync();
    cadran::set_pill("");
}

aurore::View* PreferencesTab::create()
{
    return new PreferencesTab();
}
