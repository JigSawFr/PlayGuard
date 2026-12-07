// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/dev_tab.hpp"

#include <format>

#include <aurore/cadran/ui/cadran_list.hpp>

#include "action/self_test.hpp"
#include "action/cleanup_flow.hpp"
#include "action/dev_build_flow.hpp"
#include "action/fw_gate.hpp"
#include "action/migration_flow.hpp"
#include "action/pairing_state.hpp"
#include "action/pt_block_flow.hpp"
#include "action/pt_flow.hpp"
#include "action/crypto_flow.hpp"
#include "action/frame_stats_flow.hpp"
#include "action/pt_log_flow.hpp"
#include "activity/diagnostic_activity.hpp"
#include "activity/firmware_gate_activity.hpp"
#include "app.hpp"
#include "kit_text.hpp"
#include "core/sysinfo.h"
#include "ui/inline_box.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/diagnostics.hpp"
#include "util/frame_stats.hpp"
#include "util/pt_log.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace
{
// What PlayGuard does its own way in boreale-kit's developer lines.
dev_rows::Hooks dev_hooks()
{
    dev_rows::Hooks h;
    h.set_dev_mode = [](bool on) { app::set_dev_mode(on, true); };
    h.set_read_only = [](bool on) { app::set_read_only(on); };
    // The screen is only for developer mode: back to About.
    h.dev_mode_off = []() {
        // The screen the tap was made on, not whatever is on top a frame later.
        const auto& stack = aurore::Application::getActivitiesStack();
        if (!stack.empty()) ui::pop_screen(stack.back());
    };
    h.confirm_read_only_off = [](std::function<void()> allow) {
        const auto then = [allow]() {
            allow();
            pt_flow::relock_if_interrupted();   // kept while read-only
        };
        // Untested firmware: same warning as "Continue at my own risk".
        if (fw_gate::needed())
            ui::confirm_danger(aurore::getStr("playguard/fw_gate/risk_body", fw_gate::firmware()),
                               "playguard/fw_gate/risk_confirm"_i18n, then);
        else
            ui::confirm(kit_text::str("dev/read_only_off_body"), kit_text::str("dev/read_only_off_confirm"), then);
    };
    // The build reading: the next version for a development build, the pull
    // request for a release candidate.
    h.display_version = []() { return app::display_version(); };
    h.release_pr      = app::release_pr;
    return h;
}
}   // namespace

DevTab::DevTab()
    : TabBase("xml/tab/dev.xml", false), rows(dev_hooks())
{
    rows.add_modes(modes_box);
    rows.add_reports(reports_box);
    rows.add_measures(measures_box);
    rows.add_build(build_box);
    // Their lines join the screen's column, in order, so that the list dresses them as the others.
    ui::inline_box(modes_box);
    ui::inline_box(reports_box);
    ui::inline_box(measures_box);
    ui::inline_box(build_box);
    rows.bind_build_reading(build_id);   // the kit's Build line, in PlayGuard's tile list
    dev_pt_log->init("playguard/dev/pt_log"_i18n, config::get().pt_log, [](bool on) {
        config::get().pt_log = on;
        ui::save_config();
        pt_log_flow::apply();
        if (on) ui::notify(aurore::getStr("playguard/dev/pt_log_on", pt_log::path()));
    });
    // What PlayGuard checks on this console by itself, for docs/hardware-test.md.
    dev_self_test->registerClickAction([](aurore::View*) {
        self_test::open();
        return true;
    });
    dev_pt_block->registerClickAction([](aurore::View*) {
        pt_block_flow::open();
        return true;
    });
    dev_gate->registerClickAction([](aurore::View*) {
        aurore::Application::pushActivity(new FirmwareGateActivity());
        return true;
    });
    dev_forget->registerClickAction([](aurore::View*) {
        ui::confirm("playguard/dev/forget_body"_i18n, "playguard/dev/forget_confirm"_i18n, []() {
            fw_gate::forget();
            ui::notify("playguard/dev/forgotten"_i18n);
        }, nullptr, true);
        return true;
    });
    dev_migrations->registerClickAction([](aurore::View*) {
        migration_flow::replay();
        return true;
    });

    cadran::List list(this, true);
    // What the console runs and where PlayGuard keeps its files, as readings
    // (tiles like the Console screen's) rather than a list of right-aligned
    // values; the two switches above stay lines.
    // Two rows so that the longest values (the launch mode in some languages)
    // are not cut short.
    if (aurore::Box* tiles = list.tiles({ { "dv_firmware", "chip" }, { "dv_ams", "bolt" }, { "dv_build_id", "info" } }, false))
        tiles->setMarginBottom(8);
    if (aurore::Box* tiles = list.tiles({ { "dv_launch", "gamepad" }, { "dv_data", "folder" } }, false))
        tiles->setMarginBottom(20);
    std::vector<std::pair<const char*, const char*>> icons = { { "dv_pt_log", "list" }, { "dv_self_test", "check" }, { "dv_pt_block", "timer" },
                                                                { "dv_gate", "shield" }, { "dv_forget", "refresh" }, { "dv_migrations", "folder" } };
    for (const auto& i : dev_rows::ICONS) icons.emplace_back(i.id, i.icon);
    list.apply(icons);
}

void DevTab::refresh()
{
    const auto& cfg = config::get();
    // How PlayGuard was opened and where it keeps its files.
    SysInfo si;
    sysinfo_get(&si);
    launch->setDetailText(si.applet_mode ? "playguard/tools/mode_applet"_i18n
                        : si.forwarder ? "playguard/tools/mode_forwarder"_i18n
                                       : "playguard/tools/mode_app"_i18n);
    data->setDetailText(paths::data_dir());
    firmware->setDetailText(ui::hos_text(si.hos_version));
    ams->setDetailText(si.ams_valid ? std::format("{}.{}.{}", si.ams_major, si.ams_minor, si.ams_micro)
                                    : "cadran/common/unavailable"_i18n);
    dev_pt_log->setOn(cfg.pt_log, false);
    rows.refresh();
    // The block comparison reads what the phone app changes: only while it
    // is linked and can sync.
    PctlStatus st;
    pctl_status_fetch(&st);
    const bool phone_syncs = pairing_state::syncs(st);
    ui::set_visible_all({ { dev_pt_block.getView(), phone_syncs },
                          { dev_gate.getView(), fw_gate::needed() } });
}
