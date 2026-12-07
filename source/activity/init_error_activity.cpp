// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "activity/init_error_activity.hpp"

#include <format>

#include "app.hpp"
#include "ui/play_ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

void InitErrorActivity::onContentAvailable()
{
    klog::debug("init_error", "InitErrorActivity: opened");
    // No Help & diagnostics here to send a report from.
    this->error_code->setText(ui::rc_text(app::pctl_init_result(), false));

    SysInfo si;
    sysinfo_get(&si);
    const std::string fw = ui::hos_text(si.hos_version);
    std::string ams = si.ams_valid ? std::format("{}.{}.{}", si.ams_major, si.ams_minor, si.ams_micro)
                                   : "cadran/common/unavailable"_i18n;
    this->error_fw->setText(aurore::getStr("playguard/init_error/firmware", fw, ams, ui::storage_short(si)));

    this->getContentView()->registerAction("hints/exit"_i18n, aurore::BUTTON_B, [](aurore::View*) {
        aurore::Application::quit();
        return true;
    });
}
