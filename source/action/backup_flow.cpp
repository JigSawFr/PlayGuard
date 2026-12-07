// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/backup_flow.hpp"

#include <algorithm>
#include <aurore.hpp>
#include <memory>
#include <utility>
#include <vector>

#include <aurore/cadran/ui/cadran_text.hpp>

#include "action/backup_logic.hpp"
#include "action/forwarder_flow.hpp"
#include "action/hbmenu_lock.hpp"
#include "action/history_flow.hpp"
#include "action/notices.hpp"
#include "action/partial_restore_flow.hpp"
#include "action/pt_flow.hpp"
#include "app.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/pctl_ops_c.hpp"
#include "util/pt_block.hpp"

using namespace aurore::literals;

namespace backup_flow
{

namespace
{
// "2 h every day", or "Mon 2 h · Tue 2 h · …" (Monday first).
std::string days_text(const std::array<uint16_t, 7>& days)
{
    bool uniform = true;
    for (int d = 1; d < 7; d++) uniform &= days[d] == days[0];
    if (uniform)
        return days[0] == PT_DAY_NOLIMIT ? "playguard/common/no_limit"_i18n
                                         : aurore::getStr("playguard/play_timer/state/every_day", ui::fmt_limit(days[0]));
    std::string out;
    for (int i = 1; i <= 7; i++) {
        const int d = i % 7;
        if (!out.empty()) out += " · ";
        out += ui::day_short(d) + " " + ui::fmt_limit(days[d]);
    }
    return out;
}

// What the backup holds, one item per thing a restore writes: the console's
// value now and the backup's, as the screen shows them (an item whose two
// values are the same is listed, not written). A value the console does not
// report counts as different. The limits stay one item: the write gate draws
// the week (pt_flow::confirm_write).
std::vector<partial_restore::Item> items_of(const backup::Snapshot& s, size_t forwarders_missing)
{
    PctlStatus st;
    pctl_status_fetch(&st);
    PtState pt;
    pctl_play_timer_query(&pt);
    std::vector<partial_restore::Item> items;
    auto add = [&](const char* id, const std::string& label, bool known, const std::string& now, const std::string& then,
                   bool restorable = true, const std::string& note = "") {
        partial_restore::Item it;
        it.id = id;
        it.label = label;
        it.now = now;
        it.then = then;
        it.known = known;
        it.restorable = restorable;
        it.note = note;
        aurore::Logger::verbose("backup: item '{}': console {}, backup '{}', {}", id, known ? now : "?", then,
                                it.writable() ? "to write" : it.differs() ? "not written" : "same");
        items.push_back(std::move(it));
    };

    if (s.level)
        add(backup_logic::item::LEVEL, "playguard/restrictions/section_level"_i18n, st.safety_level_ok,
            ui::level_name(st.safety_level), ui::level_name(*s.level));
    if (s.level == PctlSafetyLevel_Custom && s.custom) {
        auto custom_text = [](int age, bool sns, bool comm) {
            return ui::age_text(age) + " · " + "playguard/restrictions/sns"_i18n + ": " + ui::yes_no(sns) + " · " +
                   "playguard/restrictions/comm"_i18n + ": " + ui::yes_no(comm);
        };
        add(backup_logic::item::CUSTOM, "playguard/restrictions/section_custom"_i18n, st.settings_ok,
            custom_text(st.settings.rating_age, st.settings.sns_post_restriction, st.settings.free_communication_restriction),
            custom_text(s.custom->rating_age, s.custom->sns_restricted, s.custom->comm_restricted));
    }
    if (s.vr_restricted.has_value())
        add(backup_logic::item::VR, "playguard/restrictions/vr"_i18n, st.stereo_vision_ok, ui::yes_no(st.stereo_vision_restricted),
            ui::yes_no(*s.vr_restricted));
    if (s.rating_org)
        add(backup_logic::item::ORG, "playguard/restrictions/org"_i18n, st.rating_org_ok, pctl_rating_org_name(st.rating_org),
            pctl_rating_org_name(*s.rating_org));
    if (s.days) {
        std::array<uint16_t, 7> now{};
        for (int d = 0; d < 7; d++) now[d] = pt.day_min[d];
        add(backup_logic::item::DAYS, "playguard/play_timer/section_limit"_i18n, pt.valid, days_text(now), days_text(*s.days));
    }
    // A debug-class command: written only with the advanced actions shown.
    if (s.alarm_disabled.has_value()) {
        auto on_off = [](bool disabled) { return disabled ? "playguard/common/off"_i18n : "playguard/common/on"_i18n; };
        const bool advanced = config::get().advanced;
        add(backup_logic::item::ALARM, "playguard/play_timer/alarm"_i18n, pt.alarm_disabled_valid, on_off(pt.alarm_disabled),
            on_off(*s.alarm_disabled), advanced, "playguard/backup/not_restored_advanced"_i18n);
    }
    // The forwarders the backup made that are not on the HOME menu now.
    if (forwarders_missing > 0) {
        partial_restore::Item it;
        it.id = backup_logic::item::FORWARDERS;
        it.label = "playguard/backup/item_forwarders"_i18n;
        it.now = aurore::getStr("playguard/backup/fw_missing", (int)forwarders_missing);
        it.then = "playguard/backup/fw_put_back"_i18n;
        items.push_back(std::move(it));
    }
    // The bedtime is kept in the backup's raw block, but not written back:
    // listed, with why, when the backup had one on.
    pt_block::Block raw;
    if (!s.raw_block.empty() && pt_block::from_hex(s.raw_block, &raw)) {
        PtBedtime bed[7];
        pt_bedtime_decode(raw.data(), bed);
        bool any = false;
        for (const PtBedtime& b : bed) any = any || b.on;
        if (any)
            add("bedtime", "playguard/play_timer/section_bedtime"_i18n, true, "playguard/common/off"_i18n, "playguard/common/on"_i18n, false,
                "playguard/backup/bedtime_note"_i18n);
    }
    return items;
}

// Writes every value of the backup, in the order the service needs (the level
// before the custom settings), and goes on after a failure so that one value
// the console refuses does not leave the others unrestored.
void write_all(const backup::Snapshot& s, const backup_logic::Selection& sel, bool did_unlock, std::function<void()> refresh)
{
    PctlStatus was;   // for the history: what each value was before
    pctl_status_fetch(&was);
    backup_logic::Tally tally;
    auto check = [&](Result rc, const std::string& what) {
        tally.add(rc, what);
        if (R_SUCCEEDED(rc)) aurore::Logger::debug("backup: restored {}", what);
        else aurore::Logger::warning("backup: {} not restored, 0x{:08X}", what, (unsigned)rc);
    };
    aurore::Logger::info("backup: restoring the backup of {}", s.created.empty() ? "?" : s.created);
    if (s.level && sel.level) {
        const Result rc = pctl_set_safety_level(*s.level);
        check(rc, "playguard/restrictions/section_level"_i18n);
        if (R_SUCCEEDED(rc) && was.safety_level_ok)
            history_flow::record_values("level", { (int)was.safety_level }, { (int)*s.level }, "backup");
    }
    // After the level: the service needs it first.
    if (sel.custom && s.level == PctlSafetyLevel_Custom && s.custom) {
        PctlCustomSettings cs = { s.custom->rating_age, s.custom->sns_restricted, s.custom->comm_restricted };
        const Result crc = pctl_set_custom_settings(&cs);
        check(crc, "playguard/restrictions/section_custom"_i18n);
        if (R_SUCCEEDED(crc) && was.settings_ok)
            history_flow::record_values("custom", history_flow::custom_values(was.settings), history_flow::custom_values(cs), "backup");
    }
    if (s.vr_restricted.has_value() && sel.vr) {
        const Result rc = pctl_set_stereo_vision_restricted(*s.vr_restricted);
        check(rc, "playguard/restrictions/vr"_i18n);
        if (R_SUCCEEDED(rc) && was.stereo_vision_ok)
            history_flow::record_values("vr", { was.stereo_vision_restricted ? 1 : 0 }, { *s.vr_restricted ? 1 : 0 }, "backup");
    }
    if (s.rating_org && sel.org) {
        const Result rc = pctl_set_rating_org(*s.rating_org);
        check(rc, "playguard/restrictions/org"_i18n);
        if (R_SUCCEEDED(rc) && was.rating_org_ok)
            history_flow::record_values("org", { (int)was.rating_org }, { (int)*s.rating_org }, "backup");
    }
    if (s.days && sel.days) check(pt_flow::write_days(s.days->data(), "backup"), "playguard/play_timer/section_limit"_i18n);
    if (s.alarm_disabled.has_value() && sel.alarm && config::get().advanced)
        check(pt_flow::write_alarm_disabled(*s.alarm_disabled, "backup"), "playguard/play_timer/alarm"_i18n);
    // Recorded only when something was restored: every write refused
    // changed nothing.
    if (tally.any_written()) history_flow::record_event("restore", "", s.created);
    aurore::Logger::info("backup: restore done, {}", tally.any_written() ? "something written" : "nothing written");

    pt_flow::finish_write(tally.first, did_unlock, "playguard/backup/restored"_i18n,
                          aurore::getStr("playguard/backup/restore_err", tally.failed_list()), refresh);
}

// The backup's forwarders that are not on the HOME menu now: offered to be
// put back (remembered again, installed again), after the rest. The lock
// is the parent's to put back (its checks first): only said.
void offer_forwarders(const backup::Snapshot& s, bool put_back)
{
    if (!s.forwarders || app::read_only()) return;
    // Not chosen: left as they are; the lock is said all the same.
    const std::vector<forwarders::Made> missing =
        put_back ? forwarder_flow::missing_from(s.forwarders->made) : std::vector<forwarders::Made>{};
    const bool relock = s.forwarders->hbmenu_locked && !hbmenu_lock::locked();
    const auto tell_lock = [relock]() {
        if (relock)
            aurore::sync([]() {
                ui::notice("lock", ui::Check::Info, "playguard/backup/forwarders_lock_title"_i18n,
                           "playguard/backup/forwarders_lock"_i18n);
            });
    };
    aurore::Logger::debug("backup: {} forwarder(s) of the backup missing, lock {}", missing.size(),
                          relock ? "to put back" : "fine");
    if (missing.empty()) return tell_lock();
    std::string names;
    for (const auto& m : missing) names += (names.empty() ? "" : ", ") + m.name;
    aurore::sync([missing, names, tell_lock]() {
        ui::confirm(aurore::getStr("playguard/backup/forwarders_body", (int)missing.size(), names),
                    "playguard/backup/forwarders_put_back"_i18n,
                    [missing, tell_lock]() { forwarder_flow::put_back_all(missing, [tell_lock](bool) { tell_lock(); }); },
                    [tell_lock]() { tell_lock(); });
    });
}

void restore(const backup::Snapshot& s, std::function<void()> refresh)
{
    if (ui::refuse_read_only()) return;
    const std::vector<forwarders::Made> missing =
        (s.forwarders && !app::read_only()) ? forwarder_flow::missing_from(s.forwarders->made) : std::vector<forwarders::Made>{};
    partial_restore_flow::Request req;
    req.title = "playguard/backup/pick_title"_i18n + " · " + (s.created.empty() ? "?" : s.created);
    req.items = items_of(s, missing.size());
    aurore::Logger::debug("backup: restore asked for {}, {} item(s), {} forwarder(s) missing", s.created, req.items.size(),
                          missing.size());
    // The console already has these values: say so, and touch nothing (no
    // unlock, no write, no "restored" in the history); the lock may still
    // need a word.
    req.nothing_to_write = [s]() {
        aurore::Logger::info("backup: nothing to write, the console already holds the backup's values");
        ui::info(aurore::getStr("playguard/backup/backed_up_on", s.created.empty() ? "?" : s.created) + "\n\n" +
                 "playguard/backup/nothing_differs"_i18n);
        offer_forwarders(s, true);
    };
    req.apply = [s, refresh](const std::vector<std::string>& ids) {
        const backup_logic::Selection sel = backup_logic::Selection::from_ids(ids);
        for (const std::string& id : ids) aurore::Logger::debug("backup: chosen '{}'", id);
        aurore::Logger::info("backup: {} item(s) chosen to restore", ids.size());
        const auto then = [s, sel, refresh]() {
            if (refresh) refresh();
            // The PIN is not in the backup (after "Delete all", there is none).
            PctlStatus st;
            pctl_status_fetch(&st);
            if (sel.any_write() && st.pin_length_ok && st.pin_length == 0) {
                aurore::Logger::debug("backup: no PIN on the console, saying it is not in the backup");
                aurore::sync([]() { ui::info("playguard/backup/no_pin_note"_i18n); });
            }
            offer_forwarders(s, sel.forwarders);
        };
        // Only the forwarders chosen: nothing for the console.
        if (!sel.any_write()) return then();
        auto run = [s, sel, then](bool did_unlock) { write_all(s, sel, did_unlock, then); };
        // Limits to write: through the play-timer gate (unlock first when the
        // timer is counting down; the list was the confirmation, the gate adds
        // only the unlock and the week).
        if (sel.timer())
            pt_flow::confirm_write("", "playguard/backup/restore_confirm"_i18n, run, sel.days && s.days ? s.days->data() : nullptr, true);
        else run(false);
    };
    partial_restore_flow::run(std::move(req));
}

backup_logic::Listing s_listing;   // the backups on the SD card

std::string save_snapshot(std::string* error)
{
    s_listing.forget();   // list again next time: one more file, fewer once pruned, or a failed save
    notices::sd_written();
    const backup::Snapshot s = capture();
    if (s.empty()) {
        aurore::Logger::error("backup: the console's values cannot be read, nothing saved");
        *error = "playguard/backup/unreadable_console"_i18n;
        return "";
    }
    const std::string path = backup::save(s, error);
    if (path.empty()) aurore::Logger::error("backup: not saved: {}", *error);
    else aurore::Logger::info("backup: saved to {}", path);
    // History › Backups kept: the oldest beyond that number go (never the new one).
    if (!path.empty()) {
        aurore::Logger::debug("backup: keeping the last {}", config::get().backup_keep);
        backup::prune((size_t)config::get().backup_keep, path);
    }
    return path;
}
}   // namespace

const std::vector<std::string>& names()
{
    return s_listing.names([]() { return backup::list(); });
}

size_t count()
{
    return names().size();
}

backup::Snapshot capture()
{
    PctlStatus st;
    pctl_status_fetch(&st);
    PtState pt;
    pctl_play_timer_query(&pt);
    backup::Snapshot s = backup_logic::snapshot_of(st, pt);

    const std::string fw = ui::hos_text(sysinfo_hos_version());
    s.firmware = fw;

    s.created = ui::now_stamp();
    // What Console › Forwarders made, and the lock, when there is any.
    backup::Forwarders made{ forwarders::list(), hbmenu_lock::locked() };
    if (!made.made.empty() || made.hbmenu_locked) s.forwarders = std::move(made);
    return s;
}

void save_now()
{
    std::string err;
    const std::string path = save_snapshot(&err);
    if (path.empty()) ui::error("playguard/backup/save_err"_i18n, err);
    else ui::notify(aurore::getStr("playguard/backup/saved", path));
}

void choose_and_restore(std::function<void()> refresh)
{
    // Listed again (what the parent picks from must be on the SD card now),
    // and kept for Today and the count.
    const auto names = backup::list();
    s_listing.set(names);
    aurore::Logger::debug("backup: {} backup(s) on the SD card", names.size());
    if (names.empty()) {
        ui::notify("playguard/backup/none"_i18n);
        return;
    }
    // Loaded once: the restore uses exactly what the list showed.
    auto loaded = std::make_shared<std::vector<std::pair<bool, backup::Snapshot>>>();
    std::vector<std::string> labels;
    for (const auto& name : names) {
        backup::Snapshot s;
        const bool ok = backup::load(name, s);
        loaded->emplace_back(ok, s);
        if (!ok) aurore::Logger::warning("backup: {} cannot be read", name);
        else aurore::Logger::verbose("backup: {} read, made {}", name, s.created);
        if (!ok) labels.push_back(aurore::getStr("playguard/backup/unreadable", name));
        else labels.push_back(backup_logic::list_label(name, s));
    }
    ui::pick("playguard/backup/pick_title"_i18n, labels, 0, [loaded, refresh](int index) {
        const auto& entry = (*loaded)[(size_t)index];
        if (!entry.first) ui::notify("playguard/backup/unreadable_file"_i18n);
        else restore(entry.second, refresh);
    }, false);
}

void backup_then(std::function<void()> next)
{
    std::string err;
    const std::string path = save_snapshot(&err);
    if (!path.empty()) {
        aurore::Logger::debug("backup: saved before a delete, going on");
        ui::notify(aurore::getStr("playguard/backup/saved", path));
        next();
        return;
    }
    aurore::Logger::warning("backup: not saved before a delete ({}), the parent decides", err);
    aurore::sync([err, next]() {
        ui::confirm_danger(aurore::getStr("playguard/backup/before_delete_err", err),
                           "playguard/backup/delete_anyway"_i18n, next);
    });
}

}   // namespace backup_flow
