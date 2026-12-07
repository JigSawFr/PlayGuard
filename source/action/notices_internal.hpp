// notices — what notices.cpp (the store) gives notices_sources.cpp (what feeds
// it). Not for the rest of PlayGuard: action/notices.hpp is its API.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <string>

#include "action/notices.hpp"

namespace notices::detail
{

// The bell as the other Boréale homebrews see it, written when it changed.
void write_shared_bell();
// The other homebrews' entries to do (read off the UI thread at start-up,
// applied on it).
int  read_others(bool enabled, const std::string& locale);
void apply_others(int count);
void count_others();
// "Open <tab>", the label of an entry that opens a tab.
std::string open_label(const char* tab);
// An entry ignored 30 days ago counts again.
void recheck_acks();
// The SD card's free space, asked again at most once a minute.
bool sd_free_kept(uint64_t* bytes);
void forget_free();
// One entry that is there while `on`, gone otherwise.
void toggle(bool on, const std::string& id, Level level, const std::string& title, const std::string& detail,
            const std::string& action_label = "", std::function<void()> action = nullptr,
            const std::string& print = "");
// The same for an entry the parent may ignore: fixed (resolved()) when what it
// is about was read (`known`) and is fine.
void toggle_or_resolve(bool known, bool on, const std::string& id, Level level, const std::string& title,
                       const std::string& detail, const std::string& action_label = "",
                       std::function<void()> action = nullptr, const std::string& print = "");

}   // namespace notices::detail
