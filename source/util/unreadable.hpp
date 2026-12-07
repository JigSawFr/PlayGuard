// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
// A file that is there but could not be read is not a file that is missing:
// reading it as "none" and writing the defaults back would erase it.
#pragma once

#include <string>

#include "util/paths.hpp"

namespace unreadable
{

// `path` (or its .tmp) is there and its content could not be read.
inline bool file(const std::string& path)
{
    std::string text;
    return paths::exists_or_pending(path) && !paths::read_file(path, text);
}

// Makes room to write `path` without losing what it holds: true when there is
// nothing in the way or it was moved to `path`.bad (paths::put_aside); false
// when it could not be moved, and nothing must then be written over it.
// `*aside` tells whether a file was moved.
inline bool clear_for_write(const std::string& path, bool* aside = nullptr)
{
    if (aside) *aside = false;
    if (!file(path)) return true;
    if (!paths::put_aside(path)) return false;
    if (aside) *aside = true;
    return true;
}

}   // namespace unreadable
