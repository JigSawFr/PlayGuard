// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/sync_worker.hpp"

#include <aurore.hpp>
#include <cstring>
#include <ctime>
#include <thread>

#include "bl_net.h"
#include "bl_relay_nx.h"
#include "bl_tls.h"
#include "sync/sync_notices.h"
#include "ui/play_ui.hpp"
#include "util/paths.hpp"

namespace sync_worker
{

// `text` with the broker's name as "<broker>": the lines logged go into the
// session file, which a report sent online carries, and the reports are
// public (the Remote access screen's own log keeps the name).
std::string without_broker(std::string text, const char* host)
{
    const size_t n = std::strlen(host);
    for (size_t at; n && (at = text.find(host)) != std::string::npos;) text.replace(at, n, "<broker>");
    return text;
}

namespace
{
constexpr size_t LOG_LINES = 100;

size_t copy_out(const std::string& doc, char* out, size_t cap)
{
    if (doc.size() >= cap && !doc.empty())
        aurore::Logger::warning("sync: a document of {} bytes does not fit the link's buffer of {}: not sent", doc.size(), cap);
    if (doc.empty() || doc.size() >= cap) return 0;
    std::memcpy(out, doc.data(), doc.size());
    return doc.size();
}

size_t host_state(void* ctx, char* out, size_t cap)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    // Older than a few seconds (Home Assistant's "Sync now", a reconnection):
    // the UI reads the console again and the newer state follows.
    if (Clock::now() - sh->state_at > std::chrono::seconds(5)) sh->state_wanted = true;
    return copy_out(sh->state, out, cap);
}

size_t host_activity(void* ctx, char* out, size_t cap)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    return copy_out(sh->activity, out, cap);
}

size_t host_system(void* ctx, char* out, size_t cap)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    return copy_out(sh->system, out, cap);
}

// Every Boréale homebrew's shared bell, from their files on the SD card
// (the link's thread: sync_notices_build's buffers are its own).
std::string s_sd_root;

size_t host_notices(void*, char* out, size_t cap)
{
    return sync_notices_build(s_sd_root.c_str(), (int64_t)std::time(nullptr), out, cap);
}

void host_device(void* ctx, SyncDevice* out)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    *out = sh->device;
}

bool host_order(void* ctx, uint32_t id, const SyncIntent* intent, const char* entity, const char* payload,
                bool retained, SyncOutcome*)
{
    auto* sh = (Shared*)ctx;
    sync_orders::Order o;
    o.id = id;
    o.intent = *intent;
    o.entity = entity;
    o.payload = payload;
    o.retained = retained;
    {
        std::lock_guard<std::mutex> lk(sh->m);
        sh->orders.push_back(o);
    }
    aurore::sync(sh->pump);
    return false;   // answered from the UI thread (sync_engine_order_done)
}

size_t host_profiles(void* ctx, char (*names)[SYNC_PROFILE_MAX], size_t max)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    size_t n = 0;
    for (const auto& p : sh->profiles) {
        if (n == max) break;
        if (p.size() >= SYNC_PROFILE_MAX) continue;
        std::memcpy(names[n], p.c_str(), p.size() + 1);
        n++;
    }
    return n;
}

void host_conf_changed(void* ctx, const SyncConf* conf)
{
    auto* sh = (Shared*)ctx;
    {
        std::lock_guard<std::mutex> lk(sh->m);
        sh->saved = *conf;
        sh->conf_saved = true;
    }
    aurore::sync(sh->pump);
}

void host_integration(void* ctx, const char* doc, size_t len)
{
    auto* sh = (Shared*)ctx;
    {
        std::lock_guard<std::mutex> lk(sh->m);
        sh->integration.assign(doc, len);
        sh->integration_got = true;
    }
    aurore::sync(sh->pump);
}

bool host_read_only(void* ctx)
{
    return ((Shared*)ctx)->read_only.load();
}

uint64_t host_now_posix(void* ctx)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    if (!sh->posix_base) return 0;
    return sh->posix_base + (uint64_t)std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - sh->posix_at).count();
}

void host_log(void* ctx, const char* line)
{
    auto* sh = (Shared*)ctx;
    std::lock_guard<std::mutex> lk(sh->m);
    // The link says what went wrong in words ("refused", "error"): Warning;
    // the rest of what it says is routine: Debug.
    const std::string text = without_broker(line, sh->conf.host);
    const bool bad = text.find("refused") != std::string::npos || text.find("error") != std::string::npos ||
                     text.find("failed") != std::string::npos || text.find("lost") != std::string::npos;
    if (bad) aurore::Logger::warning("sync: {}", text);
    else aurore::Logger::debug("sync: {}", text);
    sh->log.push_back(ui::now_hms() + "  " + line);
    while (sh->log.size() > LOG_LINES) sh->log.pop_front();
}

struct Link
{
    SyncEngine engine;
    BlTcp      tcp;
    BlTls      tls;
};

BlIo io_for(Link& l, const SyncConf& c)
{
    l.tcp.fd = -1;
    std::memset(&l.tls, 0, sizeof(l.tls));
    l.tls.tcp.fd = -1;
    return c.tls ? bl_tls_io(&l.tls, c.ca_file) : bl_tcp_io(&l.tcp);
}

}   // namespace

void run(std::shared_ptr<Shared> sh, SyncConf conf, std::string version)
{
    SyncHost host{};
    host.ctx = sh.get();
    host.state = host_state;
    host.activity = host_activity;
    host.order = host_order;
    host.report = nullptr;   // the UI thread writes it (an order)
    host.profiles = host_profiles;
    host.conf_changed = host_conf_changed;
    host.read_only = host_read_only;
    host.now_posix = host_now_posix;
    host.log = host_log;
    host.integration = host_integration;
    host.system = host_system;
    host.device = host_device;
    host.notices = host_notices;
    s_sd_root = paths::sd_root();

    // About 40 KiB: on the heap, not on this thread's stack.
    std::unique_ptr<Link> link(new Link());
    sync_engine_init(&link->engine, &conf, io_for(*link, conf), &host, bl_now_ms, "app", version.c_str());

    for (;;) {
        bool reconf = false, now = false, state = false, activity = false, discovery = false;
        SyncConf next{};
        std::deque<std::pair<uint32_t, SyncOutcome>> done;
        std::map<std::string, std::pair<std::string, bool>> pubs;
        {
            std::lock_guard<std::mutex> lk(sh->m);
            if (sh->stop) break;
            reconf = sh->reconf;
            next = sh->conf;
            now = sh->sync_now;
            state = sh->state_changed;
            activity = sh->activity_changed;
            discovery = sh->discovery_changed;
            sh->reconf = sh->sync_now = sh->state_changed = sh->activity_changed = sh->discovery_changed = false;
            done.swap(sh->done);
            if (sync_engine_online(&link->engine)) pubs.swap(sh->pubs);
        }
        SyncEngine* e = &link->engine;
        if (reconf) {
            if (next.tls != conf.tls || std::strcmp(next.ca_file, conf.ca_file)) {
                // Another stream under the session: a new one. Its order
                // ids go on from the old one's, so an answer still on its
                // way from the UI never lands on another order.
                const uint32_t next_id = e->next_id;
                sync_engine_stop(e);
                conf = next;
                sync_engine_init(e, &conf, io_for(*link, conf), &host, bl_now_ms, "app", version.c_str());
                e->next_id = next_id;
            } else {
                conf = next;
                sync_engine_reconfigure(e, &conf);
            }
        }
        for (const auto& d : done) sync_engine_order_done(e, d.first, &d.second);
        for (const auto& p : pubs)
            sync_engine_publish(e, p.first.c_str(), p.second.first.data(), p.second.first.size(), p.second.second);
        if (now) sync_engine_sync_now(e);
        if (state) sync_engine_state_changed(e);
        if (activity) sync_engine_activity_changed(e);
        if (discovery) sync_engine_discovery_changed(e);

        const int sleep = sync_engine_step(e, 250);

        std::unique_lock<std::mutex> lk(sh->m);
        sh->status = *sync_engine_status(e);
        sh->pending = sync_engine_pending(e);
        if (sleep > 0 && !sh->stop && !sh->wake)
            sh->cv.wait_for(lk, std::chrono::milliseconds(sleep > 1000 ? 1000 : sleep),
                            [&]() { return sh->stop || sh->wake; });
        sh->wake = false;
    }
    sync_engine_stop(&link->engine);   // "offline", DISCONNECT
    std::lock_guard<std::mutex> lk(sh->m);
    sh->status = *sync_engine_status(&link->engine);
    sh->status.state = SyncLink_Off;
    sh->finished = true;
    sh->cv.notify_all();
}

}   // namespace sync_worker
