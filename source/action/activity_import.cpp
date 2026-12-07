// activity_import — see activity_import.hpp.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/activity_import.hpp"

#include <algorithm>
#include <aurore.hpp>
#include <ctime>
#include <format>
#include <memory>
#include <vector>

#include "core/local_time.h"
#include "action/play_data.hpp"
#include "ui/play_ui.hpp"
#include "util/activity_archive.hpp"
#include "util/file_limit.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace activity_import
{

namespace
{
std::string archive_dir() { return paths::nand_dir() + "/activity"; }

// The other system's archive, when this one is a sysMMC or an emuMMC.
std::string other_key()
{
    const std::string key = paths::nand_key();
    return key == "emummc" ? "sysmmc" : key == "sysmmc" ? "emummc" : "";
}
std::string other_dir() { return paths::data_dir() + "/nand/" + other_key() + "/activity"; }

date::Ymd today()
{
    const TimeRule* rule = time_console_rule();
    LocalTime t;
    if (rule && rule->to_local(rule->ctx, (uint64_t)std::time(nullptr), &t)) return { t.year, t.month, t.day };
    std::time_t now = std::time(nullptr);
    std::tm tm {};
    gmtime_r(&now, &tm);
    return { tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday };
}

std::string reason_text(const size_t by_reason[activity_log::SKIP_KINDS])
{
    std::string out;
    for (int k = 0; k < activity_log::SKIP_KINDS; k++) {
        if (!by_reason[k]) continue;
        if (!out.empty()) out += ", ";
        out += aurore::getStr(std::format("playguard/activity/import_skip/{}", k), (int)by_reason[k]);
    }
    return out;
}

struct Read
{
    activity_log::Document doc;
    activity_log::Status status = activity_log::Status::Ok;
    std::vector<activity_log::Row> archive;
    activity_archive::Preview preview;
    std::string source;
    std::string label;   // the file, or the system
    bool unreadable = false;   // the file could not be read from the card
};

// The batch's name for the user: the file between "import:" and ":<date>".
std::string batch_file(const std::string& source)
{
    const size_t last = source.rfind(':');
    if (source.compare(0, 7, "import:") != 0 || last == std::string::npos || last < 7) return source;
    return source.substr(7, last - 7);
}

std::string batch_date(const std::string& source)
{
    const size_t last = source.rfind(':');
    return last == std::string::npos ? "" : source.substr(last + 1);
}

void confirm_import(std::shared_ptr<Read> read)
{
    const activity_archive::Preview& p = read->preview;
    size_t by_reason[activity_log::SKIP_KINDS];
    for (int k = 0; k < activity_log::SKIP_KINDS; k++) by_reason[k] = read->doc.skipped[k];
    const std::string body =
        read->label + "\n\n" +
        preview_text(p.rows, p.skipped, by_reason, p.games, p.first, p.last, p.seconds, p.merge.added, p.merge.kept,
                     p.merge.overlap_days);
    if (!p.merge.added) {
        ui::info(body);
        return;
    }
    ui::confirm(body, "playguard/activity/import_do"_i18n, [read]() {
        ui::in_background("activity import", [read]() {
            const activity_archive::Outcome out = activity_archive::record(archive_dir(), read->doc.rows, read->source);
            aurore::sync([out, added = read->preview.merge.added]() {
                play_data::reload_history();
                if (out.refused) ui::error("playguard/activity/import_err"_i18n, out.error);
                else ui::notify(aurore::getStr("playguard/activity/imported", (int)out.added ? (int)out.added : (int)added));
            });
        });
    });
}

// The file read and checked off the UI thread, the preview made, then shown.
void open_read(std::string label, std::string source, std::function<void(Read&)> fill)
{
    ui::in_background("activity import read", [label, source, fill]() {
        auto read    = std::make_shared<Read>();
        read->label  = label;
        read->source = source;
        fill(*read);
        if (read->status == activity_log::Status::Ok && !read->unreadable) {
            activity_archive::load_all(archive_dir(), &read->archive);
            read->preview = activity_archive::preview(read->archive, read->doc, read->source);
        }
        if (ui::quitting()) return;
        aurore::sync([read]() {
            if (read->unreadable) {
                ui::error("playguard/activity/import_err"_i18n, "playguard/activity/import_unreadable"_i18n);
                return;
            }
            switch (read->status) {
            case activity_log::Status::Ok:
                if (read->doc.rows.empty()) ui::error("playguard/activity/import_err"_i18n, "playguard/activity/import_empty"_i18n);
                else confirm_import(read);
                break;
            case activity_log::Status::Newer:
                ui::error("playguard/activity/import_err"_i18n,
                          aurore::getStr("playguard/activity/import_newer", read->doc.schema));
                break;
            case activity_log::Status::TooBig:
            case activity_log::Status::TooManyRows:
                ui::error("playguard/activity/import_err"_i18n,
                          aurore::getStr("playguard/activity/import_big", activity_log::MAX_BYTES / (1024 * 1024),
                                         (int)activity_log::MAX_ROWS));
                break;
            default:
                ui::error("playguard/activity/import_err"_i18n, "playguard/activity/import_format"_i18n);
                break;
            }
        });
    });
}

void import_file(const std::string& name)
{
    open_read(name, activity_archive::batch_source(name, today()), [name](Read& r) {
        std::string text;
        // The size first: a file far over the format's limit is refused as it
        // is (as "too big"), not read whole into memory.
        const file_limit::Read got = file_limit::read_whole(folder() + "/" + name, activity_log::MAX_BYTES, text);
        if (got == file_limit::Read::TooBig) {
            r.status = activity_log::Status::TooBig;
            return;
        }
        if (got != file_limit::Read::Ok) {
            r.unreadable = true;
            return;
        }
        r.status = activity_log::parse(text, &r.doc);
    });
}

void import_other_system()
{
    const std::string key = other_key();
    open_read(aurore::getStr(key == "emummc" ? "playguard/activity/import_from_emummc" : "playguard/activity/import_from_sysmmc"),
              activity_archive::batch_source(key, today()), [](Read& r) {
                  const activity_archive::Outcome out = activity_archive::load_all(other_dir(), &r.doc.rows);
                  r.unreadable = out.files == 0 && out.refused > 0;
                  // The other system's rows are all valid: read by the same format when written.
              });
}

void list_batches()
{
    ui::in_background("activity batches", []() {
        auto rows = std::make_shared<std::vector<activity_log::Row>>();
        activity_archive::load_all(archive_dir(), rows.get());
        auto bs = std::make_shared<std::vector<activity_archive::Batch>>(activity_archive::batches(*rows));
        if (ui::quitting()) return;
        aurore::sync([bs]() {
            if (bs->empty()) {
                ui::notify("playguard/activity/import_no_batch"_i18n);
                return;
            }
            std::vector<std::string> labels, details;
            for (const auto& b : *bs) {
                labels.push_back(batch_file(b.source) + " · " + batch_date(b.source));
                details.push_back(aurore::getStr("playguard/activity/import_batch", (int)b.rows, b.first, b.last,
                                                 ui::fmt_duration(b.seconds)));
            }
            ui::pick("playguard/activity/import_batches"_i18n, labels, 0,
                     [bs](int i) {
                         const std::string source = (*bs)[i].source;
                         ui::confirm_danger(
                             aurore::getStr("playguard/activity/import_remove_ask", batch_file(source), (int)(*bs)[i].rows),
                             "playguard/activity/import_remove"_i18n, [source]() {
                                 ui::in_background("activity batch removal", [source]() {
                                     size_t removed = 0;
                                     const activity_archive::Outcome out = activity_archive::remove_batch(archive_dir(), source, &removed);
                                     aurore::sync([out, removed]() {
                                         play_data::reload_history();
                                         if (out.refused) ui::error("playguard/activity/import_err"_i18n, out.error);
                                         else ui::notify(aurore::getStr("playguard/activity/import_removed", (int)removed));
                                     });
                                 });
                             });
                     },
                     false, details);
        });
    });
}
}   // namespace

std::string folder() { return paths::data_dir() + "/import"; }

std::string preview_text(size_t rows, size_t skipped, const size_t by_reason[activity_log::SKIP_KINDS], size_t games,
                         const std::string& first, const std::string& last, uint64_t seconds, size_t added,
                         size_t kept, size_t overlap_days)
{
    std::string out = aurore::getStr("playguard/activity/import_read", (int)rows, first, last, (int)games,
                                     ui::fmt_duration(seconds));
    out += "\n" + aurore::getStr("playguard/activity/import_new", (int)added, (int)kept);
    if (overlap_days) out += "\n" + aurore::getStr("playguard/activity/import_overlap", (int)overlap_days);
    if (skipped) out += "\n" + aurore::getStr("playguard/activity/import_skipped", (int)skipped, reason_text(by_reason));
    return out;
}

void start()
{
    ui::in_background("activity import list", []() {
        auto names = std::make_shared<std::vector<std::string>>(paths::list_files(folder(), ".json"));
        for (const std::string& n : paths::list_files(folder(), ".csv")) names->push_back(n);
        std::sort(names->begin(), names->end());
        const bool other = !other_key().empty() && !paths::list_files(other_dir(), ".json").empty();
        if (ui::quitting()) return;
        aurore::sync([names, other]() {
            std::vector<std::string> labels = *names;
            std::vector<std::string> icons(labels.size(), "file");
            const size_t system_at = labels.size();
            if (other) {
                labels.push_back("playguard/activity/import_other"_i18n);
                icons.push_back("folder");
            }
            const size_t batches_at = labels.size();
            labels.push_back("playguard/activity/import_batches"_i18n);
            icons.push_back("history");
            if (names->empty() && !other) ui::notify(aurore::getStr("playguard/activity/import_folder", folder()));
            ui::pick("playguard/activity/import_title"_i18n, labels, 0,
                     [names, other, system_at, batches_at](int i) {
                         if ((size_t)i == batches_at) list_batches();
                         else if (other && (size_t)i == system_at) import_other_system();
                         else import_file((*names)[i]);
                     },
                     false, {}, icons);
        });
    });
}

}   // namespace activity_import
