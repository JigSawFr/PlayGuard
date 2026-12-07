// backup_logic — the decisions behind backup_flow, without any UI: what a
// backup keeps of the console's answers, how the restore list names a
// backup, and the tally of a restore's writes. Plain C++ over the
// service-layer structs so the host tests can run it (tests/backup_logic).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "util/backup.hpp"
#include "util/pctl_ops_c.hpp"

namespace backup_logic
{

// The console's settings as read (pctl_status_fetch, pctl_play_timer_query):
// a value that was not read, or that a restore would refuse, stays unset.
// `created` and `firmware` are left to the caller.
backup::Snapshot snapshot_of(const PctlStatus& st, const PtState& pt);

// A readable backup in the restore list: "2026-10-07 18:30 · 23.0.1", the
// date alone without a firmware, the file name without a date.
std::string list_label(const std::string& name, const backup::Snapshot& s);

// The ids of the items a partial restore lists (the kit's partial_restore::Item
// ids) and which of them were chosen. Nothing chosen writes nothing.
namespace item
{
constexpr const char* LEVEL      = "level";
constexpr const char* CUSTOM     = "custom";
constexpr const char* VR         = "vr";
constexpr const char* ORG        = "org";
constexpr const char* DAYS       = "days";
constexpr const char* ALARM      = "alarm";
constexpr const char* FORWARDERS = "forwarders";
}   // namespace item

struct Selection
{
    bool level = false, custom = false, vr = false, org = false, days = false, alarm = false, forwarders = false;

    // The ids the screen gives back; one it does not know is ignored.
    static Selection from_ids(const std::vector<std::string>& ids);
    // Something goes through the play-timer write gate.
    bool timer() const { return days || alarm; }
    // Something goes to the console (the forwarders are put back apart).
    bool any_write() const { return level || custom || vr || org || days || alarm; }
};

// The writes of a restore: it goes on after a failure, and says at the end
// what failed (and the first error).
struct Tally
{
    Result                   first = 0;
    std::vector<std::string> failed;   // what failed, in the order tried
    size_t                   tried = 0;

    void add(Result rc, const std::string& what);
    // At least one write went through: the restore is worth recording.
    bool any_written() const { return tried > failed.size(); }
    // "Restriction level, VR mode".
    std::string failed_list() const;
};

// The backups on the SD card (file names, newest first), as backup_flow
// keeps them: listed on first use, again only once forgotten (a save, a
// prune) or replaced by a listing made anyway (the restore's). Today
// asks every 5 s for the newest, the backups tab for the count.
class Listing
{
  public:
    // The names; `list` (backup::list) runs only when none are kept.
    const std::vector<std::string>& names(const std::function<std::vector<std::string>()>& list);
    // Listed again next time.
    void forget() { listed = false; }
    // A listing made anyway, kept as it is.
    void set(std::vector<std::string> fresh);

  private:
    bool                     listed = false;
    std::vector<std::string> kept;
};

}   // namespace backup_logic
