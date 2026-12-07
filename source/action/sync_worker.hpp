// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
// sync_worker — the thread that owns PlayGuard's own remote-link session
// (sync_flow, "autonomous mode"; with the agent, none runs).
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "action/sync_orders.hpp"
#include "sync/sync_engine.h"

namespace sync_worker
{

using Clock = std::chrono::steady_clock;

// `text` with the broker's name as "<broker>" (the reports are public).
std::string without_broker(std::string text, const char* host);

// What the UI thread and the worker share. The worker never calls into
// Aurore but aurore::sync() and the logger; the UI never calls the engine.
struct Shared
{
    std::mutex m;
    std::condition_variable cv;
    bool stop = false, wake = false, finished = false;

    // UI -> worker
    bool reconf = false;
    SyncConf conf{};
    bool sync_now = false, state_changed = false, activity_changed = false, discovery_changed = false;
    std::string state, activity, system;    // the documents the engine publishes
    SyncDevice device{};                    // the console, for the discovery's device
    Clock::time_point state_at{};
    std::vector<std::string> profiles;
    std::map<std::string, std::pair<std::string, bool>> pubs;   // sub -> payload, retained (sent once online)
    std::deque<std::pair<uint32_t, SyncOutcome>> done;
    std::atomic<bool> read_only{ false };
    uint64_t posix_base = 0;
    Clock::time_point posix_at{};

    // worker -> UI
    std::deque<sync_orders::Order> orders;
    bool conf_saved = false;
    SyncConf saved{};
    bool integration_got = false;
    std::string integration;   // the Home Assistant integration's document ("" cleared)
    bool state_wanted = false;
    SyncStatus status{};
    size_t pending = 0;
    std::deque<std::string> log;

    // The UI thread's pump, queued through aurore::sync when the worker has
    // something for it (an order, a saved conf, the integration).
    void (*pump)() = nullptr;
};

// Wakes the worker (the caller holds sh.m).
inline void wake(Shared& sh)
{
    sh.wake = true;
    sh.cv.notify_all();
}

// The worker's body: runs until sh->stop, then says "offline" and sets
// sh->finished.
void run(std::shared_ptr<Shared> sh, SyncConf conf, std::string version);

}   // namespace sync_worker
