// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/file_limit.hpp"

#include <sys/stat.h>

#include "util/klog.hpp"
#include "util/paths.hpp"

namespace file_limit {

Read read_whole(const std::string& path, std::size_t max_bytes, std::string& out)
{
    out.clear();
    struct stat st{};
    std::string seen = path;
    if (::stat(seen.c_str(), &st) != 0) {
        seen = path + ".tmp";
        if (::stat(seen.c_str(), &st) != 0) {
            klog::debug("file", "{}: not there", path);
            return Read::Unreadable;
        }
    }
    if (!S_ISREG(st.st_mode)) {
        klog::debug("file", "{}: not a regular file", seen);
        return Read::Unreadable;
    }
    if (st.st_size < 0 || static_cast<unsigned long long>(st.st_size) > max_bytes) {
        klog::info("file", "{}: {} bytes, more than the {} allowed: not read", seen, static_cast<long long>(st.st_size), max_bytes);
        return Read::TooBig;
    }
    if (!paths::read_file(path, out)) {
        klog::warn("file", "{}: could not be read", seen);
        out.clear();
        return Read::Unreadable;
    }
    // Grown since the look (a file being written): as big as it is now.
    if (out.size() > max_bytes) {
        klog::info("file", "{}: grew to {} bytes while read, more than the {} allowed", seen, out.size(), max_bytes);
        out.clear();
        return Read::TooBig;
    }
    klog::verbose("file", "{}: {} bytes read", seen, out.size());
    return Read::Ok;
}

}   // namespace file_limit
