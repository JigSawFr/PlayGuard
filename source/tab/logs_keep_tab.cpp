// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/logs_keep_tab.hpp"

#include <aurore/cadran/ui/cadran_list.hpp>

#include "action/log_prune_flow.hpp"
#include "kit_text.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace
{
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

std::string logs_keep::summary()
{
    const auto& cfg = config::get();
    return keep_text(cfg.logs_keep) + " · " + days_text(cfg.logs_keep_days) + " · " + mb_text(cfg.logs_keep_mb);
}

LogsKeepTab::LogsKeepTab()
    : TabBase("xml/tab/logs_keep.xml", false)
{
    // Only the SD card: also offered in read-only mode.
    note->setSingleLine(false);
    note->setText(aurore::getStr("playguard/tools/logs_note", paths::logs_dir()));
    keep->registerClickAction([this](aurore::View*) {
        pick_limit("playguard/tools/logs_keep"_i18n, config::LOGS_KEEP, config::get().logs_keep, keep_text,
                   this->refresher());
        return true;
    });
    days->registerClickAction([this](aurore::View*) {
        pick_limit("playguard/tools/logs_keep_days"_i18n, config::LOGS_KEEP_DAYS, config::get().logs_keep_days,
                   days_text, this->refresher());
        return true;
    });
    mb->registerClickAction([this](aurore::View*) {
        pick_limit("playguard/tools/logs_keep_mb"_i18n, config::LOGS_KEEP_MB, config::get().logs_keep_mb, mb_text,
                   this->refresher());
        return true;
    });
    cadran::List list(this, true);
    list.apply({ { "lk_keep", "folder" }, { "lk_days", "calendar" }, { "lk_mb", "save" } });
}

void LogsKeepTab::refresh()
{
    const auto& cfg = config::get();
    keep->setDetailText(keep_text(cfg.logs_keep));
    days->setDetailText(days_text(cfg.logs_keep_days));
    mb->setDetailText(mb_text(cfg.logs_keep_mb));
}
