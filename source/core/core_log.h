// core_log — the journal for the C service layer (see source/core/*.c).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
//
// C code cannot call aurore's Logger, and `source/core` stays allocation-free and
// shared with the sysmodules. A line goes through two callbacks the app plugs in
// once (see source/util/core_log_bridge.cpp): `enabled(level)` is asked before
// anything is formatted, `write(level, module, text)` gets the line (the module is the word that tags it in the journal). Nothing plugged in
// (a host test, a sysmodule, the gate): every call is a test of one pointer.
// The line is built in a fixed buffer on the stack and cut when longer.
#ifndef PLAYGUARD_CORE_LOG_H
#define PLAYGUARD_CORE_LOG_H

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CORE_LOG_ERROR = 0,
    CORE_LOG_WARNING = 1,
    CORE_LOG_INFO = 2,
    CORE_LOG_DEBUG = 3,
    CORE_LOG_VERBOSE = 4,
} CoreLogLevel;

typedef bool (*CoreLogEnabledFn)(CoreLogLevel level);
typedef void (*CoreLogWriteFn)(CoreLogLevel level, const char *module, const char *line);

// One definition shared by every file that includes this header (weak), so no
// build list has to name a core_log.c.
__attribute__((weak)) CoreLogEnabledFn core_log_enabled_fn = NULL;
__attribute__((weak)) CoreLogWriteFn core_log_write_fn = NULL;

static inline void core_log_set(CoreLogEnabledFn enabled, CoreLogWriteFn write)
{
    core_log_enabled_fn = enabled;
    core_log_write_fn = write;
}

static inline void core_logv(CoreLogLevel level, const char *module, const char *fmt, va_list ap)
{
    char line[224];
    vsnprintf(line, sizeof line, fmt, ap);
    core_log_write_fn(level, module, line);
}

static inline void core_logf(CoreLogLevel level, const char *module, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));
static inline void core_logf(CoreLogLevel level, const char *module, const char *fmt, ...)
{
    if (!core_log_write_fn || (core_log_enabled_fn && !core_log_enabled_fn(level))) return;
    va_list ap;
    va_start(ap, fmt);
    core_logv(level, module, fmt, ap);
    va_end(ap);
}

#define CORE_LOG_E(module, ...) core_logf(CORE_LOG_ERROR, module, __VA_ARGS__)
#define CORE_LOG_W(module, ...) core_logf(CORE_LOG_WARNING, module, __VA_ARGS__)
#define CORE_LOG_I(module, ...) core_logf(CORE_LOG_INFO, module, __VA_ARGS__)
#define CORE_LOG_D(module, ...) core_logf(CORE_LOG_DEBUG, module, __VA_ARGS__)
#define CORE_LOG_V(module, ...) core_logf(CORE_LOG_VERBOSE, module, __VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif
