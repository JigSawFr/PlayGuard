// Host tests for source/core/core_log.h: nothing plugged in costs nothing and
// breaks nothing, the level is asked before a line is built, a line is cut to
// its buffer, the module and the level reach the writer.
#include "check.h"
#include <string.h>

#include "core_log.h"

static int s_enabled_calls, s_writes;
static CoreLogLevel s_max = CORE_LOG_INFO, s_last_level;
static char s_last_module[32], s_last_line[256];

static bool enabled(CoreLogLevel level)
{
    s_enabled_calls++;
    return level <= s_max;
}

static void write_line(CoreLogLevel level, const char *module, const char *line)
{
    s_writes++;
    s_last_level = level;
    snprintf(s_last_module, sizeof s_last_module, "%s", module);
    snprintf(s_last_line, sizeof s_last_line, "%s", line);
}

static void test_unplugged(void)
{
    core_log_set(NULL, NULL);
    CORE_LOG_E("m", "nobody listens %d", 1);   // must not crash
    CHECK(s_writes == 0);
    core_log_set(enabled, NULL);
    CORE_LOG_I("m", "no writer %d", 2);
    CHECK(s_writes == 0 && s_enabled_calls == 0);
}

static void test_levels_and_module(void)
{
    core_log_set(enabled, write_line);
    CORE_LOG_W("games", "kept %s %u", "x", 7u);
    CHECK(s_writes == 1 && s_last_level == CORE_LOG_WARNING);
    CHECK(strcmp(s_last_module, "games") == 0 && strcmp(s_last_line, "kept x 7") == 0);
    CORE_LOG_D("games", "too verbose");   // INFO is the most verbose wanted
    CORE_LOG_V("games", "too verbose");
    CHECK(s_writes == 1);
    s_max = CORE_LOG_VERBOSE;
    CORE_LOG_V("forwarder", "now wanted");
    CHECK(s_writes == 2 && s_last_level == CORE_LOG_VERBOSE && strcmp(s_last_module, "forwarder") == 0);
    CORE_LOG_E("m", "e");
    CHECK(s_last_level == CORE_LOG_ERROR);
}

static void test_cut_line(void)
{
    char big[600];
    memset(big, 'a', sizeof big - 1);
    big[sizeof big - 1] = 0;
    core_log_set(enabled, write_line);
    CORE_LOG_I("m", "%s", big);
    CHECK(strlen(s_last_line) == 223);   // the 224-byte buffer, its end included
    CHECK(s_last_line[0] == 'a' && s_last_line[222] == 'a');
}

int main(void)
{
    test_unplugged();
    test_levels_and_module();
    test_cut_line();
    core_log_set(NULL, NULL);
    return CHECK_DONE("core_log unplugged, level, module and cut-line assertions passed");
}
