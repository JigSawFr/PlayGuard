/* The C sources sys_notes.cpp links, in one file: the fuzz rule compiles a
 * single C file (see sys_notes_FUZZ_CSRC in the Makefile). */
#include "core/calendar.c"
#include "core/console_info_pure.c"
#include "bl_latest.c"
#include "bl_kv.c"
