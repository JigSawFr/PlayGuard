// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
// The documents the remote link publishes, built from the play log.
#pragma once

#include <cstdint>
#include <string>

#include <aurore.hpp>
#include "core/calendar.h"
#include "core/playstats.h"
#include "core/sysinfo.h"
#include "sync/sync_conf.h"
#include "sync/sync_discovery.h"

namespace sync_docs
{

std::string date_text(int year, unsigned month, unsigned day);
// The local date `back` days before today ("" when the clock cannot say).
std::string date_before(const LocalTime& today, int back);
// A document without its time stamp, to tell a change.
std::string without_ts(const std::string& doc);

// Today's activity (k = 0) or a finished day's (k = 1..6).
std::string activity_doc(const PlayStats& stats, int k, const std::string& date, uint64_t ts);
std::string names_doc(const PlayStats& stats, uint64_t ts);
std::string week_doc(const PlayStats& stats, const LocalTime& today, uint64_t ts);
std::string games_doc(const PlayStats& stats, uint64_t ts);
// The console read now; `device`: the console as read, for the discovery.
std::string system_doc(const SysInfo& si, uint64_t ts, const SyncConf& conf, SyncDevice* device);

}   // namespace sync_docs
