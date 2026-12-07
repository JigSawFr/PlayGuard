// export_flow — the format picked, then the table exported (see export_flow.hpp).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/export_flow.hpp"

#include <aurore.hpp>
#include <format>
#include <vector>

#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/app_paths.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace export_flow
{

namespace
{
// The format asked, the one chosen last selected and remembered.
void pick_format(std::function<void(table_export::Format)> then)
{
    std::vector<std::string> labels;
    for (int f = 0; f < 4; f++) labels.push_back(aurore::getStr(std::format("playguard/activity/formats/{}", f)));
    ui::pick("playguard/activity/export_title"_i18n, labels, config::get().export_format, [then](int index) {
        klog::debug("export", "format {} picked", index);
        config::get().export_format = index;
        ui::save_config();
        then((table_export::Format)index);
    });
}
}   // namespace

void choose_journal(const activity_archive::JournalText& text, const std::string& none)
{
    pick_format([text, none](table_export::Format format) {
        const std::string failed = "playguard/activity/export_err"_i18n;
        klog::info("export", "day-by-day log asked, format {}", (int)format);
        ui::write_later("export day-by-day log", [text, none, format, failed]() {
            std::vector<activity_log::Row> rows;
            const activity_archive::Outcome read = activity_archive::load_all(paths::nand_dir() + "/activity", &rows);
            klog::debug("export", "day-by-day log: {} row(s) read", rows.size());
            if (rows.empty()) {
                if (read.refused) {
                    klog::error("export", "day-by-day log not read: {}", read.error);
                    ui::error(failed, read.error);
                } else {
                    klog::info("export", "day-by-day log: nothing to export");
                    ui::notify(none);
                }
                return;
            }
            std::string err, path;
            if (format == table_export::Format::Csv || format == table_export::Format::Json) {
                const bool json = format == table_export::Format::Json;
                path = table_export::save_text(activity_archive::journal_text(rows, json), table_export::extension(format),
                                               paths::exports_dir(), "journal_daily", &err);
            } else {
                path = table_export::save(activity_archive::journal_table(rows, text), format, paths::exports_dir(),
                                          "journal_daily", &err);
            }
            if (path.empty()) {
                klog::error("export", "day-by-day log not written: {}", err);
                ui::error(failed, err);
            } else {
                klog::info("export", "day-by-day log written: {}", path);
                ui::notify(aurore::getStr("playguard/activity/exported", path));
            }
        });
    });
}

void choose(const char* what, const std::string& stem, std::function<table_export::Table()> make)
{
    pick_format([what, stem, make](table_export::Format format) {
        const table_export::Table t = make();
        klog::info("export", "{} asked, format {}", what, (int)format);
        // Encoded (a PDF, a zip for XLSX) and written off the UI thread.
        const std::string failed = "playguard/activity/export_err"_i18n;
        ui::write_later(what, [t, format, failed, stem]() {
            std::string err;
            const std::string path = table_export::save(t, format, paths::exports_dir(), stem, &err);
            if (path.empty()) {
                klog::error("export", "{} not written: {}", stem, err);
                ui::error(failed, err);
            } else {
                klog::info("export", "{} written: {}", stem, path);
                ui::notify(aurore::getStr("playguard/activity/exported", path));
            }
        });
    });
}

}   // namespace export_flow
