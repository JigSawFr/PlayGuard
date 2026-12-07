// refresh_gate — lets an expensive part of a refresh run every so often.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
//
// A tab refreshed every second reads the SD card (module states, the
// homebrews' list) on the UI thread each time. This answers "is it time?" for
// the part that does: the first call, one after `interval`, and one after
// `invalidate()` (the screen came back, something changed) say yes.
#pragma once
#include <chrono>

class RefreshGate
{
  public:
    using Clock = std::chrono::steady_clock;

    bool due(Clock::time_point now, std::chrono::milliseconds interval)
    {
        if (!armed_ || now - last_ >= interval || now < last_) {
            armed_ = true;
            last_  = now;
            return true;
        }
        return false;
    }
    bool due(std::chrono::milliseconds interval) { return due(Clock::now(), interval); }

    // The next call says yes.
    void invalidate() { armed_ = false; }

  private:
    bool             armed_ = false;
    Clock::time_point last_{};
};
