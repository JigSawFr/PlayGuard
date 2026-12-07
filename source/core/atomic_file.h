// atomic_file — a whole file written so that a cut never leaves half of it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
//
// The C side of paths::atomic_write (boreale-kit, util/paths.cpp), for what
// `source/core` and the sysmodules write (the gate's pause file, the rescue
// sysmodule's reports and Atmosphère's config): the same files, the same
// steps, so each side reads what the other left.
//
//   1. "<path>.part" is written, flushed and fsync'ed: a write cut short
//      (power off, SD card full) leaves only a ".part", dropped by the next
//      write, never taken for the file.
//   2. The ".part" becomes "<path>.tmp": a ".tmp" is always a whole file.
//   3. The file is removed (FAT's rename does not replace) and the ".tmp"
//      renamed over it. Stopped between the two, the ".tmp" is the only good
//      copy: atomic_file_read takes it when the file is missing, and the next
//      write puts it in place first.
//
// Header only (static inline), so no build list (gate, rescue, host tests)
// has to name a source. Lines go through core_log (nothing plugged in: one
// pointer test): Error for a write that failed, Warning for a ".tmp" taken
// over, Debug for each write, Verbose for each step.
#ifndef PLAYGUARD_ATOMIC_FILE_H
#define PLAYGUARD_ATOMIC_FILE_H

#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stddef.h>
#include <sys/stat.h>
#include <unistd.h>

#include "core_log.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ATOMIC_FILE_PATH_MAX 256

static inline bool atomic_file_exists_(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

// `path` with `suffix` after it in `out`; false when it does not fit.
static inline bool atomic_file_sibling_(const char *path, const char *suffix, char *out, size_t size)
{
    return snprintf(out, size, "%s%s", path, suffix) < (int)size;
}

// `n` bytes of `data` to `path`, as above. Created 0644, never fopen's 0666.
// False (the file untouched, or its ".tmp" the good copy) when a step failed.
static inline bool atomic_file_write(const char *path, const char *data, size_t n)
{
    char tmp[ATOMIC_FILE_PATH_MAX], part[ATOMIC_FILE_PATH_MAX];
    if (!atomic_file_sibling_(path, ".tmp", tmp, sizeof(tmp)) || !atomic_file_sibling_(path, ".part", part, sizeof(part))) {
        core_logf(CORE_LOG_ERROR, "file", "%s: path too long to write", path);
        return false;
    }
    core_logf(CORE_LOG_DEBUG, "file", "write %s: %u B", path, (unsigned)n);

    // A write stopped between removing the file and renaming its ".tmp":
    // that ".tmp" is the only good copy, put in place before a newer one
    // takes its name.
    if (!atomic_file_exists_(path) && atomic_file_exists_(tmp)) {
        const bool put = rename(tmp, path) == 0;
        core_logf(CORE_LOG_WARNING, "file", "%s: file missing, its .tmp %s", path, put ? "put in place" : "could not be put in place");
    }

    const int fd = open(part, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    FILE *f = fd >= 0 ? fdopen(fd, "wb") : NULL;
    if (!f) {
        const int err = errno;
        if (fd >= 0) close(fd);
        core_logf(CORE_LOG_ERROR, "file", "%s: cannot open for writing (errno %d)", part, err);
        return false;
    }
    bool ok = fwrite(data, 1, n, f) == n;
    int err = ok ? 0 : errno;
    core_logf(CORE_LOG_VERBOSE, "file", "%s: %s", part, ok ? "written" : "write failed");
    if (ok && fflush(f) != 0) {
        ok = false;
        err = errno;
    }
    // On the card before the old file goes: a power loss after the rename
    // cannot leave an empty file in its place.
    if (ok && fsync(fileno(f)) != 0) {
        ok = false;
        err = errno;
    }
    if (fclose(f) != 0 && ok) {
        ok = false;
        err = errno;
    }
    if (!ok) {
        remove(part);
        core_logf(CORE_LOG_ERROR, "file", "%s: write cut short (errno %d), nothing replaced", path, err);
        return false;
    }
    core_logf(CORE_LOG_VERBOSE, "file", "%s: flushed to the card", part);

    // An older ".tmp" next to the file goes (FAT: no rename over a file);
    // without the file it is kept, and this write fails rather than lose it.
    if (atomic_file_exists_(path)) remove(tmp);
    if (rename(part, tmp) != 0) {
        const int e = errno;
        remove(part);
        core_logf(CORE_LOG_ERROR, "file", "%s: .part could not become .tmp (errno %d)", path, e);
        return false;
    }
    core_logf(CORE_LOG_VERBOSE, "file", "%s: whole, as .tmp", path);
    remove(path);
    if (rename(tmp, path) != 0) {
        // The old file is gone and the new one complete: kept as ".tmp".
        core_logf(CORE_LOG_ERROR, "file", "%s: .tmp could not replace the file (errno %d), kept as .tmp", path, errno);
        return false;
    }
    core_logf(CORE_LOG_VERBOSE, "file", "%s: replaced", path);
    return true;
}

// `path` into `out` (`cap` - 1 bytes at most, NUL-ended), its length; 0 when
// there is neither the file nor a ".tmp" (a write stopped between its last two
// steps). A ".part" is never read.
static inline size_t atomic_file_read(const char *path, char *out, size_t cap)
{
    char tmp[ATOMIC_FILE_PATH_MAX];
    if (cap == 0) return 0;
    out[0] = '\0';
    FILE *f = fopen(path, "rb");
    if (!f && atomic_file_sibling_(path, ".tmp", tmp, sizeof(tmp))) {
        f = fopen(tmp, "rb");
        if (f) core_logf(CORE_LOG_WARNING, "file", "%s: missing, its .tmp read instead", path);
    }
    if (!f) {
        core_logf(CORE_LOG_VERBOSE, "file", "%s: absent", path);
        return 0;
    }
    const size_t n = fread(out, 1, cap - 1, f);
    fclose(f);
    out[n] = '\0';
    core_logf(CORE_LOG_VERBOSE, "file", "%s: read %u B", path, (unsigned)n);
    return n;
}

#ifdef __cplusplus
}
#endif

#endif
