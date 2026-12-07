// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/pt_block_flow.hpp"
#include "kit_text.hpp"

#include <algorithm>
#include <format>
#include <aurore.hpp>

#include "ui/play_ui.hpp"
#include "util/diagnostics.hpp"
#include "util/klog.hpp"
#include "util/pctl_ops_c.hpp"
#include "util/pt_block.hpp"

using namespace aurore::literals;

namespace pt_block_flow
{

namespace
{
std::string firmware()
{
    SysInfo si;
    sysinfo_get(&si);
    return ui::fw_text(si);
}

void save_reference(const pt_block::Block& now)
{
    pt_block::Reference ref;
    ref.block    = now;
    ref.saved_at = ui::now_stamp();
    ref.firmware = firmware();
    std::string err;
    if (pt_block::save_reference(ref, &err)) {
        klog::info("pt_block", "reference saved (firmware {}, {} fields)", ref.firmware, now.size());
        ui::notify("playguard/dev/pt_block_saved"_i18n);
    } else {
        klog::error("pt_block", "reference not saved: {}", err);
        ui::error("playguard/dev/pt_block_save_err"_i18n, err);
    }
}

void save_report(const pt_block::Reference& ref, const pt_block::Block& now)
{
    std::string err;
    const std::string path = diagnostic::save(pt_block::report(ref, now, ui::now_stamp()), &err);
    if (path.empty()) {
        klog::error("pt_block", "report not saved: {}", err);
        ui::error(kit_text::str("toast/diag_err"), err);
    } else {
        klog::info("pt_block", "report saved: {}", path);
        ui::notify(kit_text::str("toast/diag_saved", path));
    }
}
}   // namespace

void open()
{
    PtState pt;
    pctl_play_timer_query(&pt);
    klog::debug("pt_block", "open: firmware {}supported, state {}", pt.fw_supported ? "" : "not ", pt.valid ? "read" : "unreadable");
    if (!pt.fw_supported) {
        ui::refuse(NXM_RC_FW_UNSUPPORTED);
        return;
    }
    if (!pt.valid) {
        klog::warn("pt_block", "play timer block unreadable: rc 0x{:X}", (unsigned)pt.config_rc);
        ui::error("playguard/dev/pt_block_err"_i18n, pt.config_rc);
        return;
    }
    pt_block::Block now;
    static_assert(sizeof(pt.block) == sizeof(now), "PtState.block is the 34 u16 of pt_block::Block");
    std::copy(std::begin(pt.block), std::end(pt.block), now.begin());

    pt_block::Reference ref;
    if (!pt_block::load_reference(&ref)) {
        klog::debug("pt_block", "no reference yet: offering to save one");
        ui::confirm("playguard/dev/pt_block_intro"_i18n, "playguard/dev/pt_block_save"_i18n,
                    [now]() { save_reference(now); });
        return;
    }

    std::array<std::string, 7> days;
    for (int d = 0; d < 7; d++) days[d] = ui::day_short(d);
    const auto changes = pt_block::diff(ref.block, now);
    klog::debug("pt_block", "compared with the reference of {}: {} field(s) changed", ref.saved_at, changes.size());
    for (const auto& c : changes)
        klog::verbose("pt_block", "field {}: {:04X} -> {:04X}", c.index, (unsigned)c.before, (unsigned)c.after);
    std::string text;
    if (changes.empty()) {
        text = aurore::getStr("playguard/dev/pt_block_same", ref.saved_at);
    } else {
        text = changes.size() == 1 ? aurore::getStr("playguard/dev/pt_block_changed_one", ref.saved_at)
                                   : aurore::getStr("playguard/dev/pt_block_changed", (int)changes.size(), ref.saved_at);
        text += "\n";
        for (const auto& c : changes)
            text += std::format("\n{}: {:04X} → {:04X} ({} → {})", pt_block::field_name(c.index, days),
                                (unsigned)c.before, (unsigned)c.after, (unsigned)c.before, (unsigned)c.after);
    }
    auto* dialog = ui::dialog(text);
    dialog->addButton("hints/ok"_i18n, []() {});
    dialog->addButton("playguard/dev/pt_block_report"_i18n, [ref, now]() { save_report(ref, now); });
    dialog->addButton("playguard/dev/pt_block_new"_i18n, [now]() { save_reference(now); });
    dialog->open();
}

}   // namespace pt_block_flow
