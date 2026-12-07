// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/sync_activity.hpp"

#include <cstring>
#include <format>
#include <string>
#include <vector>

#include <aurore/cadran/ui/cadran_kit.hpp>

#include "action/ha_update_flow.hpp"
#include "action/ntp_pick_flow.hpp"
#include "action/pin_lock.hpp"
#include "action/sync_conf_edit.hpp"
#include "action/sync_flow.hpp"
#include "activity/link_conf_activity.hpp"
#include "activity/log_activity.hpp"
#include "activity/published_activity.hpp"
#include "bl_agent_conf.h"
#include "bl_net.h"
#include "ui/play_ui.hpp"
#include "util/config.hpp"
#include "util/paths.hpp"
#include "util/pctl_ops_c.hpp"
#include "util/sync_files.hpp"
#include "view/ha_links.hpp"

#include "core/platform.h"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace
{
const SyncPolicy POLICIES[] = { SyncPolicy_Ask, SyncPolicy_Auto, SyncPolicy_Off };

std::string policy_text(SyncPolicy p)
{
    return aurore::getStr(std::string("playguard/sync/policies/") + sync_policy_name(p));
}

// When `then_ms` (the link's clock) was: "14:03" today, else the date and
// time; "" when unknown.
std::string since_text(uint64_t then_ms)
{
    if (!then_ms) return "";
    const uint64_t now = bl_now_ms();
    const uint64_t ago_s = now > then_ms ? (now - then_ms) / 1000 : 0;
    u64 posix = 0;
    if (!time_local_now(&posix, nullptr) || !posix) return "";
    std::string text = ui::time_text(posix - ago_s);   // "2026-10-08 14:03:12"
    const std::string today = ui::today_date() + " ";
    if (text.size() >= today.size() + 5 && text.starts_with(today))
        text = text.substr(today.size(), 5);
    return text;
}

// The settings' problem, worded ("" when ready).
std::string problem_text(const SyncConf& c)
{
    const char* p = sync_conf_problem(&c);
    if (!p) return "";
    if (!c.host[0]) return "playguard/sync/problem_host"_i18n;
    if (!c.username[0] && !c.allow_anonymous) return "playguard/sync/problem_user"_i18n;
    return p;
}
}   // namespace

void SyncActivity::onResume()
{
    klog::verbose("sync", "SyncActivity: resumed");
    if (this->broker_opened || this->published_opened) {
        // Back from the broker's or the published data's screen: their
        // settings may have changed.
        this->broker_opened = false;
        this->published_opened = false;
        this->conf = sync_files::load();
        this->agent = sync_files::load_agent();
        this->refresh();
    }
    ui::keep_focus(this);   // after a dialog whose opener went (ui.hpp)
}

void SyncActivity::onContentAvailable()
{
    klog::debug("sync", "SyncActivity: opened");
    intro->setSingleLine(false);
    note->setSingleLine(false);
    agent_note->setSingleLine(false);
    this->conf = sync_files::load();
    this->agent = sync_files::load_agent();

    broker->registerClickAction([this](aurore::View*) {
        klog::debug("sync", "tap: broker");
        // The screen is the kit's, shared with the other Boréale homebrews;
        // the PIN and what follows a change are PlayGuard's, through its hooks.
        SyncActivity::install_broker_hooks();
        this->broker_opened = true;
        aurore::Application::pushActivity(new LinkConfActivity());
        return true;
    });

    policy->registerClickAction([this](aurore::View*) {
        klog::debug("sync", "tap: policy");
        std::vector<std::string> labels;
        int selected = 0;
        for (size_t i = 0; i < 3; i++) {
            labels.push_back(policy_text(POLICIES[i]));
            if (POLICIES[i] == conf.policy) selected = (int)i;
        }
        ui::pick("playguard/sync/policy"_i18n, labels, selected, [this](int index) {
            SyncConf next = this->conf;
            next.policy = POLICIES[index];
            this->commit(next);
        });
        return true;
    });

    timer->init("playguard/sync/timer_writes"_i18n, conf.remote_timer_writes, [this](bool on) {
        if (!on) {
            SyncConf next = this->conf;
            next.remote_timer_writes = false;
            if (!this->commit(next)) timer->setOn(this->conf.remote_timer_writes, false);
            return;
        }
        // Back off until the parent confirms: the switch shows what is saved.
        timer->setOn(false, false);
        ui::confirm("playguard/sync/timer_writes_body"_i18n, "playguard/sync/timer_writes_confirm"_i18n, [this]() {
            SyncConf next = this->conf;
            next.remote_timer_writes = true;
            this->commit(next);
        }, nullptr, true);
    });

    discovery->init("playguard/sync/discovery"_i18n, conf.ha_discovery, [this](bool on) {
        SyncConf next = this->conf;
        next.ha_discovery = on;
        if (!this->commit(next)) discovery->setOn(this->conf.ha_discovery, false);
    });

    // The agent's own checks (agent.conf), on unless its file says 0: the
    // same PIN check as the link's settings, since they let it reach the network.
    agent_versions->init("playguard/sync/agent_versions"_i18n, agent.check_versions, [this](bool on) {
        sync_files::AgentSettings next = this->agent;
        next.check_versions = on;
        if (!this->commit_agent(next)) agent_versions->setOn(this->agent.check_versions, false);
    });
    agent_clock->init("playguard/sync/agent_clock"_i18n, agent.check_clock, [this](bool on) {
        sync_files::AgentSettings next = this->agent;
        next.check_clock = on;
        if (!this->commit_agent(next)) agent_clock->setOn(this->agent.check_clock, false);
    });
    // The agent starts from the server PlayGuard uses (region default included).
    ntp_pick::follow_agent(ntp_pick::current_server(), ui::guarded(this->alive, [this]() {
        this->agent = sync_files::load_agent();
        this->refresh();
    }));
    // The time server is PlayGuard's own (Tools › Clock); the agent follows it.
    agent_ntp->registerClickAction([this](aurore::View*) {
        klog::debug("sync", "tap: agent_ntp");
        if (!pin_lock::allow_change()) {
            ui::notify(pin_lock::refusal_text());
            return true;
        }
        ntp_pick::pick_server(ui::guarded(this->alive, [this]() {
            this->agent = sync_files::load_agent();
            this->refresh();
        }));
        return true;
    });

    // No setting changes here: shown whatever the link's state (the integration
    // is installed before the link works), without the PIN check. Once the
    // integration said which version Home Assistant runs: that version, and
    // its newer release's screen.
    this->refresh_ha_install();
    ha_install->registerClickAction([this](aurore::View*) {
        klog::debug("sync", "tap: ha_install");
        if (!ha_update_flow::newer().empty()) {
            ha_update_flow::open();
            return true;
        }
        char device[SYNC_ID_LEN + 1];
        sync_conf_device_id(&this->conf, device);
        ha_links::show(device);
        return true;
    });

    // What is published beside the parental controls: its own screen.
    published->registerClickAction([this](aurore::View*) {
        klog::debug("sync", "tap: published");
        this->published_opened = true;
        aurore::Application::pushActivity(new PublishedActivity());
        return true;
    });

    status->registerClickAction([this](aurore::View*) {
        klog::debug("sync", "tap: status");
        const sync_flow::Status st = sync_flow::status();
        std::string text = this->status_line;
        const SyncStatus& l = st.link;
        if (st.agent) {
            text += "\n\n" + aurore::getStr("playguard/sync/status_agent", st.agent_version);
            if (st.agent_read_only) text += "\n" + "playguard/sync/status_agent_read_only"_i18n;
        }
        if (st.running) {
            text += "\n\n" + aurore::getStr("playguard/sync/status_counts", (int)l.publishes, (int)l.orders,
                                          (int)l.rejected, (int)st.pending);
            if (l.protocol)
                text += "\n" + aurore::getStr("playguard/sync/status_protocol", l.protocol == MQTT_V5 ? "5.0" : "3.1.1");
            if (l.last_result[0]) text += "\n" + aurore::getStr("playguard/sync/status_last", l.last_result);
            if (l.error[0]) text += "\n" + aurore::getStr("playguard/sync/status_error", l.error);
        }
        ui::info(text);
        return true;
    });

    sync_now->registerClickAction([](aurore::View*) {
        klog::debug("sync", "tap: sync_now");
        if (!sync_flow::status().running) {
            ui::notify("playguard/sync/not_running"_i18n);
            return true;
        }
        sync_flow::sync_now();
        ui::notify("playguard/sync/sync_now_done"_i18n);
        return true;
    });

    log->registerClickAction([](aurore::View*) {
        klog::debug("sync", "tap: log");
        aurore::Application::pushActivity(new LogActivity());
        return true;
    });

    id->registerClickAction([this](aurore::View*) {
        klog::debug("sync", "tap: id");
        // This system's (an emuMMC is a device of its own: sync_conf_device_id).
        char device[SYNC_ID_LEN + 1];
        sync_conf_device_id(&conf, device);
        if (!device[0]) return true;
        ui::info(aurore::getStr("playguard/sync/id_body", device, std::format("{}/{}", conf.topic_prefix, device)));
        return true;
    });

    this->refresh();
    this->status_timer.setCallback([this]() { this->refresh_status(); });
    this->status_timer.start(1000);
}

SyncActivity::~SyncActivity()
{
    *alive = false;
}

bool SyncActivity::commit(SyncConf next)
{
    return sync_conf_edit::commit(this->conf, next, this->alive, [this](const SyncConf& shown) {
        this->conf = shown;
        this->refresh();
    });
}

bool SyncActivity::commit_agent(const sync_files::AgentSettings& next)
{
    if (!pin_lock::allow_change()) {
        klog::info("sync", "agent setting change refused by the PIN gate");
        ui::notify(pin_lock::refusal_text());
        this->refresh();
        return false;
    }
    klog::info("sync", "agent settings changed");
    this->agent = next;
    this->refresh();
    const ui::Weak screen = this->alive;
    ui::write_later("agent.conf", [screen, next, this]() {
        std::string error;
        const bool saved = sync_files::save_agent(next, &error);
        aurore::sync([screen, saved, error, this]() {
            if (!saved) ui::error("playguard/sync/save_err"_i18n + " — " + error);
            // What is on the card, saved or not.
            ui::guarded(screen, [this]() {
                this->agent = sync_files::load_agent();
                this->refresh();
            })();
        });
    }, "agent.conf");
    return true;
}

void SyncActivity::install_broker_hooks()
{
    static bool done = false;
    if (done) return;
    done = true;
    LinkConfActivity::Hooks& h = LinkConfActivity::hooks();
    // The link can change the console: the same PIN as a console change.
    h.allowed = []() {
        if (pin_lock::allow_change()) return true;
        ui::notify(pin_lock::refusal_text());
        return false;
    };
    // The broker's settings were saved: the console gets its id once the link
    // is on, then the link (and the agent) read the settings again.
    h.changed = []() {
        uint8_t random[4] = { 0, 0, 0, 0 };
        const bool have_random = platform_random(random, sizeof(random));
        ui::write_later("sync.conf", [random, have_random]() {
            SyncConf c = sync_files::load();
            std::string error;
            const bool needs_id = c.enabled && !sync_conf_id_valid(c.console_id);
            const bool no_random = needs_id && !have_random;
            bool failed = false;
            if (needs_id && have_random) {
                sync_files::ensure_id(c, random);
                failed = !sync_files::save(c, &error);
            }
            aurore::sync([no_random, failed, error]() {
                if (no_random) ui::error("playguard/sync/no_random"_i18n);
                else if (failed) ui::error("playguard/sync/save_err"_i18n + " — " + error);
                sync_files::export_nro_state();
                sync_flow::reload();
            });
        }, "sync.conf");
    };
}

void SyncActivity::refresh()
{
    klog::verbose("sync", "SyncActivity: refresh");
    intro->setText(aurore::getStr("playguard/sync/intro", sync_files::link_file(), sync_files::conf_file()));
    const char* color = nullptr;
    broker->setDetailText(LinkConfActivity::summary(&color));
    broker->detail->setThemeColor("textColor", color);
    policy->setDetailText(policy_text(conf.policy));
    timer->setOn(conf.remote_timer_writes, false);
    discovery->setOn(conf.ha_discovery, false);
    agent_versions->setOn(agent.check_versions, false);
    agent_clock->setOn(agent.check_clock, false);
    agent_ntp->setDetailText(ntp_pick::current_server());
    agent_note->setText(sync_files::agent_written_by_newer() ? "playguard/sync/agent_newer"_i18n
                                                            : "playguard/sync/agent_note"_i18n);
    published->setDetailText(PublishedActivity::summary(conf));
    char device[SYNC_ID_LEN + 1];
    sync_conf_device_id(&conf, device);
    id->setDetailText(device[0] ? std::string(device) : "playguard/sync/none"_i18n);
    note->setText("playguard/sync/note"_i18n);
    this->refresh_status();
}

void SyncActivity::refresh_ha_install()
{
    // An action row, whatever the state: its chevron says it opens a screen (the
    // steps, or the newer integration's release when there is one).
    const std::string installed = ha_update_flow::installed();
    const std::string newer = installed.empty() ? std::string() : ha_update_flow::newer();
    ha_install->setText("playguard/sync/ha_connect"_i18n);
    ha_install->setDetailText((newer.empty() ? "playguard/sync/ha_connect_hint"_i18n
                                             : aurore::getStr("playguard/tools/available", installed, newer)));
    ha_install->detail->setThemeColor("textColor", newer.empty() ? "cadran/text2" : "cadran/amber");
}

void SyncActivity::refresh_status()
{
    this->refresh_ha_install();
    const sync_flow::Status st = sync_flow::status();
    std::string text;
    const char* color = "cadran/text2";
    if (sync_files::written_by_newer()) {
        text = "playguard/sync/state_newer"_i18n;
        color = "cadran/amber";
    } else if (!conf.enabled) {
        text = "playguard/sync/state_off"_i18n;
    } else if (!st.ready) {
        text = aurore::getStr("playguard/sync/state_incomplete", problem_text(conf));
        color = "cadran/amber";
    } else if (st.agent_refused) {
        text = aurore::getStr("playguard/sync/state_agent_refused", st.agent_version);
        color = "cadran/amber";
    } else if (!st.running) {
        text = "playguard/sync/state_stopped"_i18n;
        color = "cadran/amber";
    } else {
        switch (st.link.state) {
            case SyncLink_Online: {
                const std::string since = since_text(st.link.online_since_ms);
                text = since.empty() ? "playguard/sync/state_online"_i18n
                                     : aurore::getStr("playguard/sync/state_online_since", since);
                color = "cadran/teal";
                break;
            }
            case SyncLink_Connecting: text = "playguard/sync/state_connecting"_i18n; break;
            case SyncLink_Waiting:
                text = st.link.error[0] ? aurore::getStr("playguard/sync/state_retry", st.link.error)
                                        : "playguard/sync/state_waiting"_i18n;
                color = "cadran/amber";
                break;
            default: text = "playguard/sync/state_off"_i18n; break;
        }
        if (st.agent) text = aurore::getStr("playguard/sync/state_agent", text);
    }
    if (text == this->status_line) return;
    this->status_line = text;
    status->setDetailText(text);
    status->detail->setThemeColor("textColor", color);
}
