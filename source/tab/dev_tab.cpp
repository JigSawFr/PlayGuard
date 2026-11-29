// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/dev_tab.hpp"

#include <format>

#include <aurore/cadran/ui/cadran_list.hpp>

#include "action/self_test.hpp"
#include "action/cleanup_flow.hpp"
#include "action/dev_build_flow.hpp"
#include "action/fw_gate.hpp"
#include "action/log_prune_flow.hpp"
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
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/diagnostics.hpp"
#include "util/frame_stats.hpp"
#include "util/pt_log.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace
{
// The limits of the reports and crash files kept (config logs_keep*).
std::string logs_keep_text(int n)
{
    return n == 0 ? "playguard/tools/logs_keep_all"_i18n : aurore::getStr("playguard/tools/logs_keep_n", n);
}
std::string logs_days_text(int n)
{
    return n == 0 ? "playguard/tools/logs_days_never"_i18n : aurore::getStr("playguard/tools/logs_days_n", n);
}
std::string logs_mb_text(int n)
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

DevTab::DevTab()
    : TabBase("xml/tab/dev.xml", false)
{
    // Only the SD card: also offered in read-only mode.
    logs_note->setSingleLine(false);
    logs_note->setText(aurore::getStr("playguard/tools/logs_note", paths::logs_dir()));
    logs_keep->registerClickAction([this](aurore::View*) {
        pick_limit("playguard/tools/logs_keep"_i18n, config::LOGS_KEEP, config::get().logs_keep, logs_keep_text,
                   this->refresher());
        return true;
    });
    logs_keep_days->registerClickAction([this](aurore::View*) {
        pick_limit("playguard/tools/logs_keep_days"_i18n, config::LOGS_KEEP_DAYS, config::get().logs_keep_days,
                   logs_days_text, this->refresher());
        return true;
    });
    logs_keep_mb->registerClickAction([this](aurore::View*) {
        pick_limit("playguard/tools/logs_keep_mb"_i18n, config::LOGS_KEEP_MB, config::get().logs_keep_mb, logs_mb_text,
                   this->refresher());
        return true;
    });

    // Turning a developer switch off asks first: the switch goes back on
    // until it is confirmed. Turning one on does not ask.
    dev_mode->init("playguard/dev/mode"_i18n, app::dev_mode(), [this](bool on) {
        if (on) {
            app::set_dev_mode(true, true);
            ui::on_mode_changed();
            return;
        }
        this->dev_mode->setOn(true, false);
        ui::confirm("playguard/dev/mode_off_body"_i18n, "playguard/dev/mode_off_confirm"_i18n, []() {
            app::set_dev_mode(false, true);
            ui::on_mode_changed();
            // The screen is only for developer mode: back to About.
            aurore::sync([]() { aurore::Application::popActivity(); });
        });
    });
    dev_read_only->init("playguard/dev/read_only"_i18n, app::read_only(), [this](bool on) {
        if (on) {
            app::set_read_only(true);
            ui::on_mode_changed();
            return;
        }
        this->dev_read_only->setOn(true, false);
        const auto allow = []() {
            app::set_read_only(false);
            ui::on_mode_changed();
            pt_flow::relock_if_interrupted();   // kept while read-only
        };
        // Untested firmware: same warning as "Continue at my own risk".
        if (fw_gate::needed())
            ui::confirm_danger(aurore::getStr("playguard/fw_gate/risk_body", fw_gate::firmware()),
                               "playguard/fw_gate/risk_confirm"_i18n, allow);
        else
            ui::confirm("playguard/dev/read_only_off_body"_i18n, "playguard/dev/read_only_off_confirm"_i18n, allow);
    });
    dev_pt_log->init("playguard/dev/pt_log"_i18n, config::get().pt_log, [](bool on) {
        config::get().pt_log = on;
        ui::save_config();
        pt_log_flow::apply();
        if (on) ui::notify(aurore::getStr("playguard/dev/pt_log_on", pt_log::path()));
    });
    dev_frame_stats->init("playguard/dev/frame_stats"_i18n, config::get().frame_stats, [this](bool on) {
        config::get().frame_stats = on;
        ui::save_config();
        frame_stats_flow::apply();
        if (on) ui::notify(aurore::getStr("playguard/dev/frame_stats_on", frame_stats::path()));
        this->update_frame_stats();
    });
    dev_frame_stats_last->setSingleLine(false);
    // Cadran's background glow, off to weigh it with the frame statistics.
    dev_glow->init("playguard/dev/glow"_i18n, config::get().look.glow, [](bool on) {
        config::get().look.glow = on;
        ui::save_config();
    });
    this->stats_timer.setPeriod(1000);
    this->stats_timer.setCallback([this]() { this->update_frame_stats(); });
    dev_crypto->registerClickAction([this](aurore::View*) {
        crypto_flow::choose([this]() { this->refresh(); });
        return true;
    });
    dev_crypto_bench->registerClickAction([](aurore::View*) {
        crypto_flow::benchmark();
        return true;
    });
    dev_clear_cache->registerClickAction([](aurore::View*) {
        cleanup_flow::clear_cache();
        return true;
    });
    dev_clear_logs->registerClickAction([](aurore::View*) {
        cleanup_flow::clear_logs();
        return true;
    });
    dev_report->registerClickAction([](aurore::View*) {
        aurore::Application::pushActivity(new DiagnosticActivity());
        return true;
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
    dev_build->registerClickAction([](aurore::View*) {
        dev_build_flow::open();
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
    list.apply({ { "dv_mode", "code" }, { "dv_read_only", "eye" }, { "dv_launch", "gamepad" }, { "dv_data", "folder" },
                 { "dv_report", "file" }, { "dv_logs_keep", "folder" }, { "dv_logs_keep_days", "calendar" },
                 { "dv_logs_keep_mb", "save" }, { "dv_clear_cache", "trash" }, { "dv_clear_logs", "trash" },
                 { "dv_pt_log", "list" }, { "dv_frame_stats", "activity" }, { "dv_glow", "sparkle" },
                 { "dv_crypto", "lock" }, { "dv_crypto_bench", "activity" },
                 { "dv_self_test", "check" }, { "dv_pt_block", "timer" }, { "dv_gate", "shield" },
                 { "dv_forget", "refresh" }, { "dv_migrations", "folder" }, { "dv_build", "download" } });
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
    logs_keep->setDetailText(logs_keep_text(cfg.logs_keep));
    logs_keep_days->setDetailText(logs_days_text(cfg.logs_keep_days));
    logs_keep_mb->setDetailText(logs_mb_text(cfg.logs_keep_mb));
    dev_mode->setOn(app::dev_mode(), false);
    dev_read_only->setOn(app::read_only(), false);
    dev_pt_log->setOn(cfg.pt_log, false);
    dev_frame_stats->setOn(cfg.frame_stats, false);
    dev_crypto->setDetailText(crypto_flow::text());
    dev_glow->setOn(cfg.look.glow, false);
    this->update_frame_stats();
    // The block comparison reads what the phone app changes: only while it
    // is linked and can sync.
    PctlStatus st;
    pctl_status_fetch(&st);
    const bool phone_syncs = pairing_state::syncs(st);
    ui::set_visible_all({ { dev_frame_stats_last.getView(), frame_stats_flow::running() },
                          { dev_pt_block.getView(), phone_syncs },
                          { dev_gate.getView(), fw_gate::needed() } });
}

// The last second's line under the switch, while the statistics run (hidden
// otherwise); refreshed every second while this tab is on screen.
void DevTab::update_frame_stats()
{
    const bool on = frame_stats_flow::running();
    if (on && !this->stats_timer.isRunning()) this->stats_timer.start();
    else if (!on && this->stats_timer.isRunning()) this->stats_timer.stop();
    const std::string last = on ? frame_stats_flow::last() : std::string();
    dev_frame_stats_last->setText(last.empty() ? "playguard/dev/frame_stats_wait"_i18n : last);
    ui::set_visible(dev_frame_stats_last.getView(), on);
}
