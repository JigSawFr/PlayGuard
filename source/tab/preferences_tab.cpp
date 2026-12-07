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
#include "ui/play_ui.hpp"
#include "kit_text.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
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
    ui::pick(title, labels, selected, [&values, &field, done, title](int i) {
        klog::info("tab", "prefs: limit '{}' {} -> {}", title, field, values[i]);
        field = values[i];
        ui::save_config();
        log_prune_flow::run();
        done();
    });
}
}   // namespace

namespace
{
aurore::DetailCell* detail(aurore::Box* column, const char* id, const std::string& title, std::function<void()> act,
                           bool opens = false)
{
    auto* cell = new aurore::DetailCell();
    cell->setId(id);
    cell->setText(title);
    if (opens) cell->setOpens(true);
    const std::string name = id;
    cell->registerClickAction([act, name](aurore::View*) {
        klog::debug("tab", "prefs: tap {}", name);
        act();
        return true;
    });
    column->addView(cell);
    return cell;
}

aurore::BooleanCell* toggle(aurore::Box* column, const char* id, const std::string& title, bool on, std::function<void(bool)> set)
{
    auto* cell = new aurore::BooleanCell();
    cell->setId(id);
    const std::string name = id;
    cell->init(title, on, [name, set = std::move(set)](bool now) {
        klog::info("tab", "prefs: switch {} -> {}", name, now);
        set(now);
    });
    column->addView(cell);
    return cell;
}

void header(aurore::Box* column, const std::string& title)
{
    auto* h = new aurore::Header();
    h->setTitle(title);
    h->setMarginTop(24);
    h->setMarginBottom(8);
    column->addView(h);
}

// The two switches of the intro and the shared look live in PlayGuard's config.
prefs_rows::Hooks prefs_hooks()
{
    prefs_rows::Hooks h;
    h.intro = []() { return config::get().intro; };
    h.set_intro = [](bool on) {
        klog::info("tab", "prefs: intro {} -> {}", config::get().intro, on);
        config::get().intro = on;
        ui::save_config();
    };
    h.look_shared = []() { return config::get().look_shared; };
    // The language, theme, text size and effects shared with the other
    // Boréale homebrews (action/shared_look): turned on, PlayGuard's become
    // theirs at their next start.
    h.set_look_shared = [](bool on) {
        klog::info("tab", "prefs: shared look {} -> {}", config::get().look_shared, on);
        config::get().look_shared = on;
        ui::save_prefs();
    };
    return h;
}

// A notification kind of the bell (action/notices): its switch, saved at once.
aurore::BooleanCell* notice_toggle(aurore::Box* column, const char* id, const std::string& title, bool config::Config::*field,
                                   std::function<void()> then = nullptr)
{
    return toggle(column, id, title, config::get().*field, [field, then](bool on) {
        config::get().*field = on;
        ui::save_config();
        notices::apply_preferences();
        if (then) then();
    });
}
}   // namespace

PreferencesTab::PreferencesTab()
    : TabBase("xml/tab/preferences.xml", false), list(this), rows(prefs_hooks())
{
    aurore::Box* column = this->list.content();
    // The app: language, theme, palette, text size, effects and the shared look (boreale-kit's) ...
    rows.add_look(column);
    // ... PlayGuard's own lines among them: the sidebar and the tabs it starts on, ...
    week_start = detail(column, "pf_week_start", "playguard/prefs/week_start"_i18n, [this]() {
        // The week's first day: the days of the play timer, the week of the hours
        // and the bedtime runs start there. Until one is chosen it is the language's.
        std::vector<std::string> labels;
        for (int d = 0; d < 7; d++) labels.push_back(ui::day_name(d));
        ui::pick("playguard/prefs/week_start"_i18n, labels, ui::week_first(), [this](int d) {
            klog::info("tab", "prefs: week start {} -> {}", config::get().week_start, d);
            config::get().week_start = d;
            ui::save_config();
            this->refresh();
        });
    });
    // The main screen's sidebar: open, on its icons, or folding by itself.
    rail = detail(column, "pf_rail", aurore::getStr("cadran/prefs/rail"), [this]() { ui::pick_rail(this->refresher()); });
    start_tab = detail(column, "pf_start_tab", "playguard/tiles/start_tab"_i18n, [this]() {
        std::vector<std::string> labels;
        for (const char* t : config::START_TABS) labels.push_back(tab_name(t));
        // Each tab's icon, as the sidebar draws it (ui/cadran_frame.cpp).
        const std::vector<std::string> icons = { "today", "timer",   "activity", "shield", "lock",
                                                 "history", "chip", "sparkle", "settings", "info" };
        static_assert(sizeof(config::START_TABS) / sizeof(config::START_TABS[0]) == 10, "an icon for each tab");
        ui::pick_grid("playguard/tools/start_tab"_i18n, labels, icons, index_of(config::START_TABS, config::get().start_tab), [this](int i) {
            klog::info("tab", "prefs: start tab '{}' -> '{}'", config::get().start_tab, config::START_TABS[i]);
            config::get().start_tab = config::START_TABS[i];
            ui::save_config();
            this->refresh();
        });
    });
    start_child = toggle(column, "pf_start_child", "playguard/prefs/start_child"_i18n, config::get().start_child, [](bool on) {
        klog::info("tab", "prefs: start on the child {} -> {}", config::get().start_child, on);
        config::get().start_child = on;
        ui::save_config();
    });
    // ... then the intro, the seasonal decor and the monthly support reminder (boreale-kit's).
    rows.add_reminders(column);
    rows.set_on_change(this->refresher());

    // The notification bell's kinds of entries (action/notices).
    header(column, "playguard/prefs/section_notices"_i18n);
    notices_system = notice_toggle(column, "pf_notices_system", "playguard/prefs/notices_system"_i18n, &config::Config::notices_system,
                                   []() { sys_update_flow::refresh_entries(); });
    notices_summary = notice_toggle(column, "pf_notices_summary", "playguard/prefs/notices_summary"_i18n, &config::Config::notices_summary);
    notices_reminders = notice_toggle(column, "pf_notices_reminders", "playguard/prefs/notices_reminders"_i18n, &config::Config::notices_reminders);
    notices_ack_remind = notice_toggle(column, "pf_notices_ack_remind", "playguard/prefs/notices_ack_remind"_i18n, &config::Config::notices_ack_remind);
    notices_others = notice_toggle(column, "pf_notices_others", "playguard/prefs/notices_others"_i18n, &config::Config::notices_others);

    // Logs: what the journals record and how their files rotate (action/log_prefs_flow), and how
    // many reports are kept (the newest always stays).
    header(column, "playguard/prefs/section_logs"_i18n);
    detail(column, "pf_log_open", "kit/log/open"_i18n, []() {
        aurore::Application::pushActivity(new LogActivity(LogActivity::Source::App));
    }, true);
    log_level = detail(column, "pf_log_level", "kit/log/recorded"_i18n, [this]() { log_prefs_flow::pick_level(this->refresher()); });
    log_max_kb = detail(column, "pf_log_max_kb", "kit/log/max_kb"_i18n, [this]() { log_prefs_flow::pick_max_kb(this->refresher()); });
    log_keep_files = detail(column, "pf_log_keep_files", "kit/log/keep_files"_i18n, [this]() { log_prefs_flow::pick_keep_files(this->refresher()); });
    logs_keep = detail(column, "pf_logs_keep", "playguard/tools/logs_keep"_i18n, [this]() {
        pick_limit("playguard/tools/logs_keep"_i18n, config::LOGS_KEEP, config::get().logs_keep, keep_text, this->refresher());
    });
    logs_days = detail(column, "pf_logs_days", "playguard/tools/logs_keep_days"_i18n, [this]() {
        pick_limit("playguard/tools/logs_keep_days"_i18n, config::LOGS_KEEP_DAYS, config::get().logs_keep_days, days_text, this->refresher());
    });
    logs_mb = detail(column, "pf_logs_mb", "playguard/tools/logs_keep_mb"_i18n, [this]() {
        pick_limit("playguard/tools/logs_keep_mb"_i18n, config::LOGS_KEEP_MB, config::get().logs_keep_mb, mb_text, this->refresher());
    });
    auto* note = new aurore::Label();
    note->setSingleLine(false);
    note->setText("kit/log/note"_i18n + "\n\n" + aurore::getStr("playguard/tools/logs_note", paths::logs_dir()));
    note->setFontSize(20);
    note->setMarginTop(10);
    note->setMarginBottom(6);
    note->setThemeColor("textColor", "cadran/text3");
    column->addView(note);

    std::vector<std::pair<const char*, const char*>> tiles;
    for (const auto& i : prefs_rows::TILES) tiles.emplace_back(i.id, i.icon);
    this->list.tiles(tiles, false);
    std::vector<std::pair<const char*, const char*>> icons = { { "pf_week_start", "calendar" }, { "pf_rail", "rail-auto" },
        { "pf_start_tab", "home" }, { "pf_start_child", "timer" }, { "pf_notices_system", "chip" }, { "pf_notices_summary", "calendar" },
        { "pf_notices_reminders", "bell" }, { "pf_notices_ack_remind", "alert" }, { "pf_notices_others", "list" },
        { "pf_log_open", "list" }, { "pf_log_level", "list" }, { "pf_log_max_kb", "save" }, { "pf_log_keep_files", "folder" },
        { "pf_logs_keep", "folder" }, { "pf_logs_days", "calendar" }, { "pf_logs_mb", "save" } };
    for (const auto& i : prefs_rows::ICONS) icons.emplace_back(i.id, i.icon);
    this->list.apply(icons);
}

void PreferencesTab::refresh()
{
    const auto& cfg = config::get();
    klog::verbose("tab", "prefs: refresh (start tab {}, week start {}, log level {})", cfg.start_tab, cfg.week_start,
                  log_prefs_flow::level_index());
    rows.refresh();
    rail->setDetailText(ui::rail_name());
    week_start->setDetailText(ui::day_name(ui::week_first()));
    start_tab->setDetailText(tab_name(config::START_TABS[index_of(config::START_TABS, cfg.start_tab)]));
    start_child->setOn(cfg.start_child, false);
    notices_system->setOn(cfg.notices_system, false);
    notices_summary->setOn(cfg.notices_summary, false);
    notices_reminders->setOn(cfg.notices_reminders, false);
    notices_ack_remind->setOn(cfg.notices_ack_remind, false);
    notices_others->setOn(cfg.notices_others, false);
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
