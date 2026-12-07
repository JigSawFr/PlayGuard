// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "tab/history_tab.hpp"

#include <vector>

#include <aurore/cadran/ui/cadran_frame.hpp>

#include "action/backup_flow.hpp"
#include "action/history_flow.hpp"
#include "action/notice_logic.hpp"
#include "activity/history_activity.hpp"
#include "app.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/app_paths.hpp"
#include "util/paths.hpp"
#include "util/perf.hpp"

using namespace aurore::literals;

namespace
{
std::string keep_text(int keep)
{
    return keep == 0 ? "playguard/tools/backup_keep_all"_i18n : aurore::getStr("playguard/tools/backup_keep_n", keep);
}
}   // namespace

HistoryTab::HistoryTab()
    : TabBase("xml/tab/history.xml", false), list(this)
{
    // The bell's "no backup for 30 days" is fixed here.
    this->mark(backup_save.getView(), { "backup" });
    backup_note->setSingleLine(false);
    changes->registerClickAction([](aurore::View*) {
        klog::debug("tab", "history: changes list opened ({} entries)", history_flow::count());
        aurore::Application::pushActivity(new HistoryActivity());
        return true;
    });
    // Saving a backup only writes to the SD card: also offered in read-only mode.
    backup_note->setText(aurore::getStr("playguard/tools/backup_note", paths::backups_dir()));
    backup_save->registerClickAction([this](aurore::View*) {
        klog::info("tab", "history: backup save asked ({} kept, keep setting {})", backup_flow::names().size(),
                   config::get().backup_keep);
        backup_flow::save_now();
        this->refresh();
        return true;
    });
    backup_restore->registerClickAction([this](aurore::View*) {
        if (ui::refuse_read_only()) {
            klog::info("tab", "history: restore refused (read-only)");
            return true;
        }
        klog::info("tab", "history: restore asked ({} backups)", backup_flow::names().size());
        backup_flow::choose_and_restore(this->refresher());
        return true;
    });
    backup_keep->registerClickAction([this](aurore::View*) {
        std::vector<std::string> labels;
        int selected = 0;
        for (size_t i = 0; i < sizeof(config::BACKUP_KEEP) / sizeof(config::BACKUP_KEEP[0]); i++) {
            labels.push_back(keep_text(config::BACKUP_KEEP[i]));
            if (config::BACKUP_KEEP[i] == config::get().backup_keep) selected = (int)i;
        }
        ui::pick("playguard/tools/backup_keep"_i18n, labels, selected, [this](int i) {
            klog::info("tab", "history: backups kept {} -> {}", config::get().backup_keep, config::BACKUP_KEEP[i]);
            config::get().backup_keep = config::BACKUP_KEEP[i];
            ui::save_config();
            this->refresh();
        });
        return true;
    });

    this->list.tiles({ { "hs_changes", "history" }, { "hs_last_backup", "save" } }, false);
    this->list.apply({ { "hs_backup_save", "save" }, { "hs_backup_restore", "restore" },
                       { "hs_backup_keep", "folder" } });
}

void HistoryTab::refresh()
{
    perf::Timed timed("History refresh");   // the diagnostic report's timings
    const size_t n = history_flow::count();
    klog::verbose("tab", "history: refresh ({} changes)", n);
    ui::set_detail(changes, std::to_string(n));

    // The newest backup's day, with a warning once one is due (none yet, or
    // none for 30 days: the bell's "backup" entry), a check otherwise.
    const std::vector<std::string>& backups = backup_flow::names();
    const bool due = notice_logic::backup_due(backups, ui::today_date());
    ui::set_detail(last_backup, backups.empty() ? "playguard/backup/tile_none"_i18n
                                                : notice_logic::backup_date(backups.front()));
    ui::tile_tone(last_backup, due);
    klog::debug("tab", "history: {} backups, newest {}, backup due {}", backups.size(),
                backups.empty() ? std::string("none") : backups.front(), due);

    backup_keep->setDetailText(keep_text(config::get().backup_keep));
    backup_restore->setDetailText(backups.empty() ? "" : aurore::getStr("playguard/tools/backup_count", (int)backups.size()));
    // Read-only: restoring would write; it stays in sight, greyed.
    ui::show_writable(backup_restore, !app::read_only());
    this->list.sync();
    cadran::set_pill("");
}

aurore::View* HistoryTab::create()
{
    return new HistoryTab();
}
