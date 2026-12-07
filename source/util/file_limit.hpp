// file_limit — a whole file read only when it is small enough.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once
#include <cstddef>
#include <string>

namespace file_limit {

enum class Read { Ok, Unreadable, TooBig };

// The size of `path` (or of its ".tmp", as paths::read_file falls back to it)
// is looked at first: a file of more than `max_bytes` is `TooBig` and not read,
// so a file picked by mistake (a 4 GB video in the import folder) never
// fills the memory. `Unreadable`: missing, not a file, or a read error. `out`
// holds the content only on `Ok`.
Read read_whole(const std::string& path, std::size_t max_bytes, std::string& out);

}   // namespace file_limit
