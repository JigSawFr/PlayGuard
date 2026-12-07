// doc_buffer — a document written by a C builder into a buffer of unknown need.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
//
// The builders of source/sync (sync_*_build) write into a caller's buffer and
// return the length, 0 when it did not fit (or on any error): a fixed guess
// turned a document that grew (many games, long names) into an empty one,
// silently. `build_sized` tries again with a buffer twice as large, up to a
// limit, and says when it gives up.
#pragma once
#include <cstddef>
#include <string>

#include "util/klog.hpp"

namespace doc_buffer {

// `build(char* out, size_t cap)` returns the length written (1..cap - 1) or 0.
// Starts at `first` bytes, doubling up to `limit` (the last try is `limit`
// itself); the document, or an empty string after the last failure.
template <class Build>
std::string build_sized(const char* what, std::size_t first, std::size_t limit, Build build)
{
    std::size_t cap = first < 64 ? 64 : first;
    for (;;) {
        if (cap > limit) cap = limit;
        std::string out(cap, '\0');
        const std::size_t n = build(&out[0], out.size());
        if (n > 0 && n < cap) {
            out.resize(n);
            klog::verbose("doc", "{}: {} bytes (buffer {})", what, n, cap);
            return out;
        }
        if (cap >= limit) {
            klog::warn("doc", "{}: not built, not even in {} bytes", what, limit);
            return {};
        }
        klog::debug("doc", "{}: did not fit in {} bytes, trying {}", what, cap, cap * 2);
        cap *= 2;
    }
}

}   // namespace doc_buffer
