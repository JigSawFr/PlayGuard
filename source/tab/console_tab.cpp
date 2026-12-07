// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/console_tab.hpp"
#include "core/fw_policy.h"

#include <aurore/cadran/ui/cadran_frame.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/view/tab_badge.hpp>

#include "action/fw_gate.hpp"
#include "action/game_notice.hpp"
#include "action/sys_notes_flow.hpp"
#include "action/sigpatch_flow.hpp"
#include "action/sys_update_flow.hpp"
#include "activity/firmware_gate_activity.hpp"
#include "activity/game_check_activity.hpp"
#include "core/sysinfo.h"
#include "ui/play_ui.hpp"
#include "util/klog.hpp"
#include "util/patches.hpp"
#include "util/paths.hpp"
#include "util/perf.hpp"
#include "view/row_icon.hpp"

using namespace aurore::literals;

ConsoleTab::ConsoleTab()
    : TabBase("xml/tab/console.xml"), list(this)
{
    games->registerClickAction([](aurore::View*) {
        klog::debug("tab", "console: installed-games check opened");
        aurore::Application::pushActivity(new GameCheckActivity());
        return true;
    });

    // The release notes of each (installed and newer versions).
    const std::pair<aurore::DetailCell*, sys_notes::Which> notes_cells[] = {
        { fw.getView(), sys_notes::Which::Firmware },
        { ams.getView(), sys_notes::Which::Atmosphere },
        { hekate.getView(), sys_notes::Which::Hekate },
        { syspatch.getView(), sys_notes::Which::SysPatch },
    };
    for (const auto& n : notes_cells) {
        const sys_notes::Which which = n.second;
        n.first->registerAction("playguard/sys_notes/hint"_i18n, aurore::BUTTON_A, [which](aurore::View*) {
            klog::debug("tab", "console: release notes opened (item {})", (int)which);
            sys_notes_flow::open(which);
            return true;
        });
    }

    // What the notification bell says is to do here, on its row.
    this->mark(games.getView(), { "games" });
    this->mark(storage.getView(), { "sd_space" });
    this->mark(game_patches.getView(), { "patches" });

    // The other system's parental controls: an info icon on the row, the text a
    // press away (a paragraph under it took half the screen).
    storage_info = RowIcon::on_row(storage.getView(), RowIcon::Kind::Info);
    storage->registerClickAction([this](aurore::View*) {
        klog::debug("tab", "console: storage row pressed (note shown: {})", !this->storage_note.empty());
        if (!this->storage_note.empty()) ui::info(this->storage_note);
        return true;
    });
    // The real serial number, whole, and where it comes from: a press away
    // (the row masks its middle). When emuMMC does not blank it, the icon is
    // a warning and the press says so first.
    serial_info = RowIcon::on_row(serial.getView(), RowIcon::Kind::Info);
    serial->registerClickAction([](aurore::View*) {
        SysInfo si;
        sysinfo_get(&si);
        std::string text = ui::real_serial(si).note;
        klog::debug("tab", "console: serial note opened (emuMMC warning {})", ui::serial_warning(si));
        if (ui::serial_warning(si)) text = "playguard/tools/serial_note_emummc"_i18n + (text.empty() ? "" : "\n\n" + text);
        ui::info(text);
        return true;
    });

    // What the game patches found: an icon (a warning when something needs a
    // look), the text by A.
    patches_icon = RowIcon::on_row(game_patches.getView(), RowIcon::Kind::Info);
    game_patches->registerClickAction([this](aurore::View*) {
        // sigpatch files beside sys-patch: what was found and, in the same
        // question, whether to set them aside (action/sigpatch_flow.hpp).
        klog::debug("tab", "console: game patches row pressed (sigpatch offer {})", sigpatch_flow::offered());
        if (!sigpatch_flow::offered()) {
            if (!this->patches_note.empty()) ui::info(this->patches_note);
            return true;
        }
        sigpatch_flow::set_aside([this](bool) { this->refresh(); }, this->patches_note);
        return true;
    });

    // On a firmware newer than the checked one, the firmware screen again.
    compat->registerClickAction([](aurore::View*) {
        klog::debug("tab", "console: compatibility row pressed (firmware gate needed {})", fw_gate::needed());
        if (fw_gate::needed()) aurore::Application::pushActivity(new FirmwareGateActivity());
        else ui::info("playguard/tools/compat_ok_info"_i18n);
        return true;
    });
    // What the console runs, as tiles above the rest (first in the XML).
    if (aurore::Box* tiles = this->list.tiles(
            { { "cn_fw", "chip" }, { "cn_ams", "bolt" }, { "cn_hekate", "flag" }, { "cn_syspatch", "shield" } }, false))
        tiles->setMarginBottom(20);
    // The screens of their own as tiles under them, each one's count of
    // things to do (mark()) in its corner rather than under its title.
    if (aurore::Box* tools = this->list.tiles({ { "cn_games", "gamepad" } }, false)) {
        tools->setMarginBottom(20);
        for (const char* tile : { "cn_games" }) {
            auto* cell = (aurore::DetailCell*)this->getView(tile);
            TabBadge* badge = TabBadge::on_row(cell);
            aurore::Box* head = this->list.head(tile);
            if (!badge || !head) continue;
            cell->removeView(badge, false);
            auto* push = new aurore::Box();
            push->setGrow(1.0f);
            head->addView(push);
            head->addView(badge);
        }
    }
    this->list.apply({ { "cn_compat", "check" }, { "cn_storage", "folder" },
                       { "cn_serial", "tag" }, { "cn_patches", "shield" } });
}

void ConsoleTab::refresh()
{
    perf::Timed timed("Console refresh");   // the diagnostic report's timings
    SysInfo si;
    sysinfo_get(&si);
    klog::verbose("tab", "console: refresh");
    // Each tile: the installed version after a check once a check knows it is
    // the newest, or a warning when the last update check found a newer one
    // (sys_update_flow), named under it with how many releases behind, in
    // amber.
    // The common rule: a check = as it should be, a warning = something to do,
    // nothing = neutral. The firmware also answers for compatibility (PlayGuard
    // checked on it, or not): a check without any update check, a warning when
    // it is untested or unsupported.
    const SysCompat compat_now = sysinfo_compat(&si);
    const bool compat_good     = compat_now == SysCompat_Ok;
    const bool compat_bad      = compat_now == SysCompat_UntestedNewer || compat_now == SysCompat_PlayTimerUnsupported;
    if (compat_bad) klog::warn("tab", "console: firmware compatibility state {} (untested or unsupported)", (int)compat_now);
    else klog::debug("tab", "console: firmware compatibility state {}", (int)compat_now);
    const auto version_tile = [](aurore::DetailCell* cell, sys_notes::Which which, int fit = 0) {
        const sys_notes_flow::Status s = sys_notes_flow::status(which);
        std::string text = s.installed.empty() ? "cadran/common/unavailable"_i18n : s.installed;
        std::string note;
        if (s.newer) {
            note = aurore::getStr("playguard/tools/tile_newer", s.latest);
            if (s.behind > 1) note += " · " + aurore::getStr("playguard/tools/tile_behind", (int)s.behind);
        }
        const bool warn = s.newer || fit < 0;
        // An action tile has one reading: the version, its news after it.
        if (!note.empty()) text += " · " + note;
        cell->setDetailText(text);
        ui::tile_tone(cell, warn);
        klog::debug("tab", "console: version tile item {}: installed '{}', newer {} ({} behind), warning {}", (int)which, s.installed,
                    s.newer, (int)s.behind, warn);
    };
    version_tile(fw, sys_notes::Which::Firmware, compat_bad ? -1 : compat_good ? 1 : 0);
    // Atmosphère is running (PlayGuard runs on it): fine unless a newer one is out.
    version_tile(ams, sys_notes::Which::Atmosphere, 1);
    // hekate: only when its bootloader/update.bin is on the SD card.
    version_tile(hekate, sys_notes::Which::Hekate);
    ui::set_visible(hekate.getView(), !sys_update_flow::installed_hekate().empty());
    // sys-patch: when it is installed; its version from its log.ini
    // (unavailable when it does not log).
    const patches::Report& report = ui::patch_report();
    version_tile(syspatch, sys_notes::Which::SysPatch);
    ui::set_visible(syspatch.getView(), report.syspatch_installed);
    // The games tile says its state too when nothing is wrong (the bell's reason
    // replaces it otherwise), so it is not a bare title.
    const int checked = game_notice::checked_count();
    games->setDetailText(checked < 0 ? "" : aurore::getStr("playguard/tools/games_ok", checked));
    const char* c = "cadran/text2";
    const std::string compat_value = ui::compat_text(si, &c);
    // Checked: the line's icon says it (a teal check) and no word is needed;
    // anything else, a warning in the value's colour and the words.
    const SysCompat compat_state = sysinfo_compat(&si);
    const bool compat_ok = compat_state == SysCompat_Ok;
    compat->setDetailText(compat_ok ? "" : compat_value);
    compat->detail->setThemeColor("textColor", c);
    const bool compat_warns = compat_state == SysCompat_UntestedNewer || compat_state == SysCompat_PlayTimerUnsupported;
    cadran::List::recolor_icon(compat, compat_ok ? "check" : "alert",
                           compat_ok ? "cadran/teal" : compat_warns ? "cadran/amber" : "cadran/coral");

    storage->setDetailText(ui::storage_text(si));
    this->storage_note = ui::other_storage_note(si);
    storage->setFocusable(!this->storage_note.empty());
    storage_info->set_shown(!this->storage_note.empty());
    serial->setDetailText(ui::serial_text(si));
    serial->detail->setThemeColor("textColor", ui::serial_warning(si) ? "cadran/amber" : "cadran/text2");
    serial_info->set_kind(ui::serial_warning(si) ? RowIcon::Kind::Warning : RowIcon::Kind::Info);
    serial_info->set_shown(ui::serial_warning(si) || !ui::real_serial(si).note.empty());

    c = "cadran/text2";
    game_patches->setDetailText(ui::patches_text(report, &c));
    game_patches->detail->setThemeColor("textColor", c);
    bool warn = false;
    klog::debug("tab", "console: {} game(s) checked, sys-patch installed {}", checked, report.syspatch_installed);
    this->patches_note = ui::patches_note(report, si, &warn);
    patches_icon->set_kind(warn ? RowIcon::Kind::Warning : RowIcon::Kind::Info);
    patches_icon->set_shown(!this->patches_note.empty());
    this->list.sync();
    cadran::set_pill("");
}

aurore::View* ConsoleTab::create()
{
    return new ConsoleTab();
}
