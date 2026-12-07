// Host tests for source/core/atomic_file.h: a file written whole or not at
// all, in the steps paths::atomic_write (boreale-kit) takes. Each state a
// power cut can leave (a ".part", a ".tmp" without the file) is built by hand
// and checked by what the next write and the next read do with it.
#include "check.h"
#include <stdlib.h>
#include <string.h>

#include "atomic_file.h"

static char s_dir[128];
static int s_levels[5];
static char s_last_line[256];

static bool enabled(CoreLogLevel level)
{
    (void)level;
    return true;
}

static void write_line(CoreLogLevel level, const char *module, const char *line)
{
    (void)module;
    s_levels[level]++;
    snprintf(s_last_line, sizeof s_last_line, "%s", line);
}

static void path_of(char *out, size_t size, const char *name, const char *suffix)
{
    snprintf(out, size, "%s/%s%s", s_dir, name, suffix);
}

static void put(const char *path, const char *text)
{
    // Created with an explicit mode (CodeQL: fopen's depends on the umask).
    const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    REQUIRE(fd >= 0);
    FILE *f = fdopen(fd, "wb");
    REQUIRE(f);
    fputs(text, f);
    fclose(f);
}

static bool has(const char *path)
{
    return atomic_file_exists_(path);
}

static bool text_is(const char *path, const char *want)
{
    char buf[256];
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    const size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = '\0';
    return strcmp(buf, want) == 0;
}

static void test_fresh_and_replace(void)
{
    char p[160], tmp[160], part[160];
    path_of(p, sizeof p, "pause.txt", "");
    path_of(tmp, sizeof tmp, "pause.txt", ".tmp");
    path_of(part, sizeof part, "pause.txt", ".part");
    CHECK(atomic_file_write(p, "one\n", 4));
    CHECK(text_is(p, "one\n") && !has(tmp) && !has(part));
    CHECK(atomic_file_write(p, "two two\n", 8));   // FAT: replaces by remove + rename
    CHECK(text_is(p, "two two\n") && !has(tmp) && !has(part));
    CHECK(atomic_file_write(p, "", 0));   // an empty file is a whole one
    CHECK(has(p) && text_is(p, ""));
}

static void test_cut_states(void)
{
    char p[160], tmp[160], part[160];
    path_of(p, sizeof p, "cut.txt", "");
    path_of(tmp, sizeof tmp, "cut.txt", ".tmp");
    path_of(part, sizeof part, "cut.txt", ".part");

    // Cut while writing: a half ".part" next to the old file. The old file
    // is what is read, the ".part" never; the next write drops it.
    put(p, "old\n");
    put(part, "ha");
    char buf[64];
    CHECK(atomic_file_read(p, buf, sizeof buf) == 4 && strcmp(buf, "old\n") == 0);
    CHECK(atomic_file_write(p, "new\n", 4));
    CHECK(text_is(p, "new\n") && !has(part) && !has(tmp));

    // Cut between "remove the file" and "rename the .tmp": the ".tmp" is the
    // only copy. Read takes it; the next write puts it in place, then replaces.
    remove(p);
    put(tmp, "whole\n");
    CHECK(!has(p));
    CHECK(atomic_file_read(p, buf, sizeof buf) == 6 && strcmp(buf, "whole\n") == 0);
    s_levels[CORE_LOG_WARNING] = 0;
    CHECK(atomic_file_write(p, "later\n", 6));
    CHECK(text_is(p, "later\n") && !has(tmp) && !has(part));
    CHECK(s_levels[CORE_LOG_WARNING] == 1);   // the ".tmp" taken over is said

    // Only a ".part" left (a first write cut short): nothing to read.
    remove(p);
    put(part, "x");
    CHECK(atomic_file_read(p, buf, sizeof buf) == 0 && buf[0] == '\0');
    CHECK(atomic_file_write(p, "ok\n", 3) && text_is(p, "ok\n") && !has(part));

    // A stale ".tmp" next to the file is an older copy: it goes.
    put(tmp, "stale\n");
    CHECK(atomic_file_write(p, "fresh\n", 6));
    CHECK(text_is(p, "fresh\n") && !has(tmp));
}

static void test_failures(void)
{
    char p[160], bad[200], buf[8];
    path_of(p, sizeof p, "keep.txt", "");
    put(p, "kept\n");
    // A folder that is not there: nothing written, the file untouched, said at Error.
    snprintf(bad, sizeof bad, "%s/nope/x.txt", s_dir);
    s_levels[CORE_LOG_ERROR] = 0;
    CHECK(!atomic_file_write(bad, "a", 1));
    CHECK(s_levels[CORE_LOG_ERROR] == 1 && strstr(s_last_line, "cannot open") != NULL);
    CHECK(text_is(p, "kept\n"));
    // A path too long for the buffers.
    char longp[600];
    memset(longp, 'a', sizeof longp - 1);
    longp[sizeof longp - 1] = '\0';
    s_levels[CORE_LOG_ERROR] = 0;
    CHECK(!atomic_file_write(longp, "a", 1) && s_levels[CORE_LOG_ERROR] == 1);
    // Read: absent, and a buffer of one byte.
    path_of(bad, sizeof bad, "absent.txt", "");
    CHECK(atomic_file_read(bad, buf, sizeof buf) == 0);
    CHECK(atomic_file_read(p, buf, 1) == 0 && buf[0] == '\0');
    CHECK(atomic_file_read(p, buf, 3) == 2 && strcmp(buf, "ke") == 0);   // cut to the buffer, NUL-ended
}

static void test_levels(void)
{
    char p[160];
    path_of(p, sizeof p, "lvl.txt", "");
    memset(s_levels, 0, sizeof s_levels);
    CHECK(atomic_file_write(p, "abc", 3));
    CHECK(s_levels[CORE_LOG_DEBUG] == 1);       // one line per write
    CHECK(s_levels[CORE_LOG_VERBOSE] >= 3);     // and one per step
    CHECK(s_levels[CORE_LOG_ERROR] == 0 && s_levels[CORE_LOG_WARNING] == 0);
}

int main(void)
{
    snprintf(s_dir, sizeof s_dir, "/tmp/pg-atomic-file-XXXXXX");
    REQUIRE(mkdtemp(s_dir) != NULL);
    core_log_set(enabled, write_line);
    test_fresh_and_replace();
    test_cut_states();
    test_failures();
    test_levels();
    core_log_set(NULL, NULL);
    char cmd[200];
    snprintf(cmd, sizeof cmd, "rm -rf %s", s_dir);
    if (system(cmd) != 0) fprintf(stderr, "temporary folder not removed: %s\n", s_dir);
    return CHECK_DONE("atomic_file write, cut-state, failure and log-level assertions passed");
}
