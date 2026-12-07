// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/fw_gate.hpp"
#include "core/fw_policy.h"

#include <utility>

#include <aurore.hpp>

#include "action/update_flow.hpp"
#include "activity/firmware_gate_activity.hpp"
#include "app.hpp"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/pctl_ops_c.hpp"
#include "util/update.hpp"

namespace fw_gate
{

namespace
{
const char* const NAMES[] = { "read_only", "probe", "risk" };

std::string s_choice;            // applied this session ("" before any choice)
bool        s_remembered = false;

bool from_name(const std::string& name, Choice* out)
{
    for (int i = 0; i < 3; i++)
        if (name == NAMES[i]) {
            *out = (Choice)i;
            return true;
        }
    return false;
}

void apply_session(Choice c)
{
    app::set_read_only(c != Choice::Risk);
    if (c == Choice::Probe) app::set_dev_mode(true, false);
    s_choice = NAMES[std::to_underlying(c)];
    klog::debug("fw_gate", "choice applied to this session: {} (read-only {})", s_choice, c != Choice::Risk ? "on" : "off");
}
}   // namespace

bool needed()
{
    SysInfo si;
    sysinfo_get(&si);
    return sysinfo_compat(&si) == SysCompat_UntestedNewer;
}

std::string firmware()
{
    return ui::hos_text(sysinfo_hos_version());
}

std::string tested_max()
{
    return ui::hos_text(PCTL_FW_TESTED_MAX);
}

void prepare()
{
    if (!needed()) {
        klog::verbose("fw_gate", "firmware {} is tested: no gate", firmware());
        return;
    }
    klog::warn("fw_gate", "firmware {} is newer than the tested {}: read-only until a choice is made", firmware(), tested_max());
    app::set_read_only(true);
    const auto& cfg = config::get();
    Choice c;
    if (cfg.fw_gate_fw == firmware() && cfg.fw_gate_app == app::version() && from_name(cfg.fw_gate_choice, &c)) {
        apply_session(c);
        s_remembered = true;
        klog::info("fw_gate", "choice remembered for firmware {} and this version: {}", firmware(), cfg.fw_gate_choice);
    } else {
        klog::debug("fw_gate", "no remembered choice for firmware {} and this version", firmware());
    }
}

void on_main_screen()
{
    if (!needed()) return;
    if (!s_remembered) {
        klog::debug("fw_gate", "main screen: the firmware screen is pushed");
        ui::claim_start_screen("the firmware screen");   // first: nothing asked before it
        aurore::sync([]() { aurore::Application::pushActivity(new FirmwareGateActivity()); });
        return;
    }
    update_flow::check_once([](const update_flow::Offer& o) {
        if (o.result.verdict != update::Verdict::UpdateSupports) {
            klog::debug("fw_gate", "update check: the offer does not support this firmware");
            return;
        }
        klog::info("fw_gate", "an update supporting firmware {} is offered: {}", firmware(), o.result.latest.version);
        ui::notify(aurore::getStr("playguard/fw_gate/update_toast", o.result.latest.version, firmware()));
    });
}

void apply(Choice choice, bool remember)
{
    klog::info("fw_gate", "choice made: {}, {}", NAMES[std::to_underlying(choice)], remember ? "remembered" : "for this session only");
    apply_session(choice);
    s_remembered = remember;
    auto& cfg = config::get();
    if (remember) {
        cfg.fw_gate_fw     = firmware();
        cfg.fw_gate_app    = app::version();
        cfg.fw_gate_choice = NAMES[std::to_underlying(choice)];
        ui::save_config();
    } else {
        forget();
    }
}

void forget()
{
    s_remembered = false;
    auto& cfg = config::get();
    if (cfg.fw_gate_fw.empty() && cfg.fw_gate_app.empty() && cfg.fw_gate_choice.empty()) return;
    klog::info("fw_gate", "remembered choice forgotten");
    cfg.fw_gate_fw.clear();
    cfg.fw_gate_app.clear();
    cfg.fw_gate_choice.clear();
    ui::save_config();
}

std::string summary()
{
    if (s_choice.empty()) return needed() ? "pending" : "none";
    return s_remembered ? s_choice + " (remembered)" : s_choice;
}

}   // namespace fw_gate
