// gate — a forwarder protected with the PIN (Console › Forwarders): its
// loader starts the gate first, "<gate> --pin-gate <the homebrew's argv>";
// the gate asks for the PIN (the system's PIN screen), then hands over to
// the homebrew or ends the forwarder. The gate is a tiny .nro of its own
// (gate/, written to config/playguard/gate.nro), or PlayGuard itself for a
// forwarder made before it (main.cpp); both run gate_nx.c.
//
// This part is plain C, no libnx (host-tested, tests/gate): the argv, the
// free hours a forwarder may have (no PIN asked then), the log of each try
// that PlayGuard reads into the change history.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GATE_FLAG "--pin-gate"
// In the data directory (sd:/config/playguard/):
#define GATE_NRO_NAME   "gate.nro"         // the gate, as PlayGuard writes it from its romfs
#define GATE_RULES_NAME "gate_rules.txt"   // the free hours, one forwarder a line
#define GATE_LOG_NAME   "gate_log.txt"     // each try, until PlayGuard reads them
#define GATE_LOG_MAX    0x8000             // the gate stops writing past it
#define GATE_CLOSED_NAME "gate_closed.txt" // the hours it never opens, as GATE_RULES_NAME's lines
#define GATE_PAUSE_NAME "gate_pause.txt"   // the pause after refusals: its rule, then each forwarder's
#define GATE_PAUSE_MAX  0x4000
#define GATE_WAIT_NAME  "gate_wait.txt"    // how long the opening screen stays, in ms (gate_wait_parse)

// The homebrew to start, from the gate's argv as one string ("<gate path>
// --pin-gate [rules] <argv>"): its path ("sdmc:/…", unquoted, into `nro`)
// and its argv (*argv, pointing into `raw`). False when it is not a gate's
// argv, or the path does not fit. The rules (GateRules) are skipped.
bool gate_argv_parse(const char *raw, char *nro, size_t nro_size, const char **argv);

// Free hours: on the days of `days` (bit 0 Sunday … bit 6 Saturday), from
// `from` to `to` (minutes of the day, 0..1440); `to` before `from` runs
// past midnight (into the next day, from a day of `days`).
typedef struct {
    uint8_t  days;
    uint16_t from, to;
} GateHours;

// Whether `h` lets the homebrew start without the PIN at `wday` (0 Sunday)
// and `minute` (0..1439). Never with no day or an empty span.
bool gate_hours_free(const GateHours *h, int wday, int minute);

// A line of the rules file: "<days hex>\t<from>\t<to>\t<nro>\n". Length, or
// 0 when it does not fit or `h` is not valid.
size_t gate_rule_format(const GateHours *h, const char *nro, char *buf, size_t size);
// The hours for `nro` in the rules file's text; false when it has none.
bool gate_rule_find(const char *text, size_t len, const char *nro, GateHours *out);

// The rules a forwarder carries, in its gate's argv: PlayGuard writes them
// into the forwarder's RomFS, on the console's own storage, where the SD
// card cannot change them (a forwarder made again when they change). One
// made before carries none: its free hours are not honoured then (the PIN
// asked), its hours without any access and its pause read from the files
// below. Tokens between "--pin-gate" and the homebrew's path:
//   --gate-rules              it carries them (always first)
//   --gate-free=<days hex>,<from>,<to>    free hours, up to GATE_SPANS
//   --gate-closed=<days hex>,<from>,<to>  hours it never opens, as many
//   --gate-pause=<tries>,<minutes>        the pause after refusals (0,0: never)
//   --gate-limit              closed once the day's play time is used up
#define GATE_SPANS 4
typedef struct {
    bool      carried;
    GateHours free[GATE_SPANS];
    unsigned  free_n;
    GateHours closed[GATE_SPANS];
    unsigned  closed_n;
    bool      has_pause;
    unsigned  pause_tries, pause_minutes;
    bool      limit;
} GateRules;

// As gate_argv_parse, with the rules read into *rules (zeroed first; may be
// NULL). A token it does not know, or one it cannot read, is skipped: a
// span dropped asks the PIN more often, never less.
bool gate_argv_rules(const char *raw, char *nro, size_t nro_size, const char **argv, GateRules *rules);
// The tokens for `r`, each after a space (" --gate-rules --gate-free=41,540,1200"),
// "--gate-rules" always; spans that are not valid left out. Length, 0 when
// it does not fit.
size_t gate_rules_format(const GateRules *r, char *buf, size_t size);
// Whether one of `spans` (n of them) holds `wday` and `minute` (gate_hours_free).
bool gate_spans_hold(const GateHours *spans, unsigned n, int wday, int minute);

// The console clock (System Settings sets it) moved away from the network
// clock (they cannot): more than GATE_CLOCK_SLACK seconds apart. The gate's
// rules then hold at their strictest (gate_nx.c). False when the network
// clock could not be read (`network_ok`).
#define GATE_CLOCK_SLACK (5 * 60)
bool gate_clocks_differ(uint64_t console, bool network_ok, uint64_t network);
// Whether free hours may open without the PIN: only by a console clock the
// network clock vouches for (read, and not apart from it). Without one, the
// console clock alone says nothing (anyone can set it into them): the PIN.
bool gate_free_trusted(bool network_ok, bool clocks_differ);

typedef enum {
    GateResult_Pin = 0,     // the PIN entered: started
    GateResult_Free = 1,    // in its free hours, or no PIN on the console: started
    GateResult_Refused = 2, // left with B: not started
    GateResult_Error = 3,   // the PIN screen did not open: not started
    GateResult_Paused = 4,  // paused after refusals: the PIN not asked, not started
    GateResult_Closed = 5,  // in its hours without any access: not started
    GateResult_Limit = 6,   // the day's play time used up (GateRules.limit): not started
    GateResult_Other = 7,   // a result a newer gate wrote: read back only, never written
} GateResult;

// A line of the log: "<YYYY-MM-DD HH:MM>\t<gate_result_name>\t<nro>\n".
size_t gate_log_format(const char *when, GateResult r, const char *nro, char *buf, size_t size);
// One line back (without its "\n"); false for anything else. `when` and
// `nro` point into `line`, with their lengths. A result this version does not
// know is GateResult_Other.
bool gate_log_parse(const char *line, size_t len, const char **when, size_t *when_len, GateResult *r,
                    const char **nro, size_t *nro_len);

const char *gate_result_name(GateResult r);   // "pin", "free", "refused", "error", "paused", "closed", "limit", "other"

// The opening screen once it starts (the PIN entered, or its free hours),
// as PlayGuard's own intro: its bar fills over that long, Ⓐ or Ⓑ skip the
// rest. Its file (GATE_WAIT_NAME, PlayGuard's, Console › Forwarders): the
// milliseconds, "2000\n"; 0 for none (a glimpse, as before it). Not a rule:
// on the SD card, not in the forwarder, read at each start.
#define GATE_WAIT_MS     800   // PlayGuard's intro: LoadingActivity::INTRO_US is this
#define GATE_WAIT_MAX_MS 10000
// The file's milliseconds, at most GATE_WAIT_MAX_MS; GATE_WAIT_MS without
// a file (NULL) or one it cannot read.
unsigned gate_wait_parse(const char *text, size_t len);

// PlayGuard's own language and theme (Preferences), from its config.json
// (GATE_CONFIG_NAME): the gate speaks and looks as PlayGuard does, not as
// the console does. `language`: libnx's SetLanguage number (gate_text.h),
// -1 for the console's ("system", none, or one it does not know). `theme`:
// GateTheme_*, dark without a file or a key, as PlayGuard's default.
#define GATE_CONFIG_NAME "config.json"
enum { GateTheme_Dark = 0, GateTheme_Light, GateTheme_System };
typedef struct {
    int language;
    int theme;
} GateLook;
// The "schema" of config.json this reads (config::SCHEMA, checked in config.cpp).
#define GATE_CONFIG_SCHEMA 1

// The top-level "language" and "theme" of `json` (`len` bytes, NULL for
// none); what it cannot read keeps its default, and a file whose "schema" is
// newer than GATE_CONFIG_SCHEMA is read as none.
void gate_look_parse(const char *json, size_t len, GateLook *out);
// "fr-CA" (config::LANGUAGES) as a SetLanguage number; -1 for "system" or
// one it does not know.
int gate_language_of(const char *code, size_t len);

// The pause after refusals (GATE_PAUSE_NAME): `tries` refused in a row (the
// PIN screen left with B) and the forwarder does not ask again for
// `minutes`. Its file: "rule\t<tries>\t<minutes>\n" (PlayGuard's; tries 0:
// never), then "<streak>\t<until>\t<nro>\n" per forwarder (the gate's:
// the refusals in a row, the POSIX time the pause ends, 0 for none).
typedef struct {
    unsigned tries, minutes;
} GatePauseRule;
#define GATE_PAUSE_TRIES   5     // without a rule line
#define GATE_PAUSE_MINUTES 15
GatePauseRule gate_pause_rule(const char *text, size_t len);
// `nro`'s line: false when it has none (0 refusals, no pause).
bool gate_pause_find(const char *text, size_t len, const char *nro, unsigned *streak, uint64_t *until);
// The file after a try of `nro` at `now` (POSIX): refused, one more in a row,
// and the pause from `now` once they reach the rule's; opened, its line gone;
// anything else (paused, closed, an error), as it was.
// With `rule` NULL, the rule line as it was. Length written, 0 when it does
// not fit in `size`.
size_t gate_pause_update(const char *text, size_t len, const char *nro, GateResult r, uint64_t now, char *out,
                         size_t size);
// As gate_pause_update, with `rule` in place of the file's (a forwarder
// that carries its own, GateRules); NULL: the file's.
size_t gate_pause_update_with(const char *text, size_t len, const char *nro, GateResult r, uint64_t now,
                              const GatePauseRule *rule, char *out, size_t size);
// The file with `rule` as its rule line, the forwarders' lines kept; or
// without `nro`'s line (`rule` NULL, a pause lifted).
size_t gate_pause_edit(const char *text, size_t len, const GatePauseRule *rule, const char *nro, char *out, size_t size);

// A time of the console's steady clock (time's StandardSteadyClock): seconds
// that go on whatever the console clock is set to, from a source that
// changes only when the clock itself was reset (its battery ran out). A
// pause also timed by it ends when it should, the time set forward or not.
// Its line, after the forwarder's: "steady\t<source, 32 hex>\t<until>\t<nro>\n"
// (an older gate drops it: its pause then ends by the time alone).
typedef struct {
    uint8_t  source[16];
    uint64_t seconds;
} GateSteady;
// When `nro`'s pause ends by the steady clock; false when it has no such line.
bool gate_pause_steady_find(const char *text, size_t len, const char *nro, GateSteady *until);
// As gate_pause_update_with, and a pause that starts also timed from
// `steady` (NULL: the steady clock not read, by the time alone). An opened
// forwarder's steady line goes with its line.
size_t gate_pause_update_steady(const char *text, size_t len, const char *nro, GateResult r, uint64_t now,
                                const GatePauseRule *rule, const GateSteady *steady, char *out, size_t size);
// Whether a pause holds at `now` (POSIX, the clock the gate goes by): until
// `until` by that clock (0: none) or, with its steady end and the steady
// clock now from the same source, until that end, whichever is later. A
// steady time of another source (or none) cannot be compared: the time alone
// decides then. *left (may be NULL): the seconds it still holds.
bool gate_pause_holds(uint64_t until, uint64_t now, const GateSteady *steady_until, const GateSteady *steady_now,
                      uint64_t *left);

// How many lines of the log's `text` say `r` for `nro` on `day` ("2026-10-20",
// the first ten characters of their time): the gate tells the tries of the day.
int gate_log_count(const char *text, size_t len, const char *nro, const char *day, GateResult r);

// "Sat–Sun 09:00–20:00": the days of `h` by the names in `days` (Sunday
// first, 7 of them by commas: GateText_Days), then the span, as Console ›
// Forwarders writes it (forwarders_logic::hours_text). Length, 0 when it
// does not fit or `h` has no day.
size_t gate_hours_text(const GateHours *h, const char *days, char *buf, size_t size);
// Each of `spans` so, joined by ", ". Length, 0 when none fits.
size_t gate_spans_text(const GateHours *spans, unsigned n, const char *days, char *buf, size_t size);

// When the span of `spans` that holds `wday` and `minute` ends, as a minute
// of the day (0..1439: past midnight, the next morning's); -1 when none does.
int gate_spans_until(const GateHours *spans, unsigned n, int wday, int minute);
// "45 min", "1 h 05 min": `minutes` by `min_fmt` (printf: an int) under an
// hour, else by `hm_fmt` (two ints, the hours and the minutes). Length, 0
// when it does not fit.
size_t gate_minutes_text(uint64_t minutes, const char *min_fmt, const char *hm_fmt, char *buf, size_t size);
// "2054-0012": a Result as the console's error screens write it (2000 + its
// module, then its description). Length, 0 when it does not fit.
size_t gate_error_code(uint32_t rc, char *buf, size_t size);

// ---- the homebrew's .nro, read by the gate before the PIN is asked (icon and
// name on its screen). Pure: the gate reads the bytes, these decide where in the
// file they are, so a hostile .nro (offsets near 2^64, sizes past its end) cannot
// make it seek or read out of it.
#define GATE_NRO_HEAD    0x80      // the first bytes: "NRO0" at 0x10, the asset section's offset at 0x18
#define GATE_NRO_ASET    0x38      // "ASET", then the icon's and the NACP's offset and size
#define GATE_NRO_ICON_MAX 0x40000
#define GATE_NRO_NACP    0x3000    // the 16 names, 0x300 bytes apart

typedef struct {
    uint64_t icon_at, icon_n;   // the icon in the file (absolute offset); icon_n 0: none or refused
    uint64_t nacp_at, nacp_n;   // the NACP's names (GATE_NRO_NACP bytes); nacp_n 0: none or refused
} GateNroAssets;

// Where the asset section starts, from the file's first `head_n` bytes
// (GATE_NRO_HEAD at least) and its size; 0 when it is no .nro or the section
// does not fit in the file.
uint64_t gate_nro_base(const unsigned char *head, size_t head_n, uint64_t file_size);
// The icon and the names in the asset section `aset` (GATE_NRO_ASET bytes read
// at `base`), each kept only if wholly inside the file: false when it is not an
// asset section.
bool gate_nro_assets(uint64_t base, const unsigned char *aset, size_t aset_n, uint64_t file_size, GateNroAssets *out);

#ifdef __cplusplus
}
#endif
