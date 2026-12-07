// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/lingering.hpp"

#include <mutex>
#include <utility>
#include <vector>

#include "util/klog.hpp"

namespace lingering {
namespace {

struct Kept {
    std::thread thread;
    std::function<bool()> finished;
    const char* what;
};

std::mutex& lock()
{
    static std::mutex m;
    return m;
}

// Never destroyed: a still-running std::thread destroyed at exit would end
// the program (std::terminate); the process ends it instead.
std::vector<Kept>& kept()
{
    static auto* v = new std::vector<Kept>();
    return *v;
}

}   // namespace

void keep(std::thread&& thread, std::function<bool()> finished, const char* what)
{
    if (!thread.joinable()) return;
    std::size_t total = 0;
    {
        std::lock_guard<std::mutex> lk(lock());
        kept().push_back({ std::move(thread), std::move(finished), what });
        total = kept().size();
    }
    klog::warn("lingering", "{} did not end in time: kept to be joined later ({} kept)", what, total);
}

std::size_t reap()
{
    // Taken out of the list first, joined without the lock: a join waits for
    // the thread's last lines, which may log.
    std::vector<Kept> done;
    std::size_t left = 0;
    {
        std::lock_guard<std::mutex> lk(lock());
        auto& all = kept();
        for (auto it = all.begin(); it != all.end();) {
            if (it->finished && it->finished()) {
                done.push_back(std::move(*it));
                it = all.erase(it);
            } else {
                ++it;
            }
        }
        left = all.size();
    }
    for (Kept& k : done) {
        k.thread.join();
        klog::debug("lingering", "{} ended and was joined ({} still kept)", k.what, left);
    }
    return left;
}

std::size_t pending()
{
    std::lock_guard<std::mutex> lk(lock());
    return kept().size();
}

std::size_t drain(std::chrono::milliseconds budget)
{
    const auto until = std::chrono::steady_clock::now() + budget;
    std::size_t left = reap();
    while (left > 0 && std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        left = reap();
    }
    if (left > 0) klog::warn("lingering", "{} thread(s) still running at exit: left to the process", left);
    else klog::verbose("lingering", "no thread left running");
    return left;
}

}   // namespace lingering
