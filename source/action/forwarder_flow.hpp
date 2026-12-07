// forwarder_flow — Console › Forwarders' changes: a forwarder made for an
// .nro (its icon and NACP read from it, the name asked, confirmed), made
// again with another name or publisher, deleted; each one through
// core/forwarder.h (the PIN asked before it, read-only mode refusing it),
// remembered in util/forwarders.hpp and in the change history. UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "action/forwarders_logic.hpp"
#include "core/gate.h"

namespace forwarder_flow
{

// The forwarders as the screen lists them: the HOME menu's and those
// PlayGuard remembers (forwarders_logic::merge). Reads the console.
std::vector<forwarders_logic::Row> rows();

// Start-up: reads the HOME menu on a task of its own (the console's service
// only, no screen state), then `done` runs on the main thread; rows() uses
// that reading until release_home_menu(). The read takes a second or more
// with many games on a console, which the main thread must not wait for.
void prefetch_home_menu(std::function<void()> done);
void release_home_menu();

// The .nro files a forwarder can be made for (/switch, as "/switch/…").
std::vector<std::string> homebrew();

// PlayGuard's own .nro, as "sdmc:/…" (the running one; on the desktop, where
// a console would keep it).
std::string self_nro();

// This build carries the forwarders' program (romfs:/forwarder/: a Switch
// build from this repository).
bool loader_present();

// The forwarders' loader this build carries (romfs:/forwarder/main and
// main.npdm) and the way it patches them, as 16 hex digits of their
// SHA-256; "" when unknown (the
// desktop build). Kept in each forwarder made (forwarders::Made::loader).
std::string loader_id();

// The badge this build draws over a protected forwarder's icon
// (forwarder_library::BADGE), as 16 hex digits of its SHA-256; "" when it
// cannot be read. Kept in each protected forwarder made (forwarders::Made::badge).
std::string badge_id();

// Forwarders made with another loader than this build's (or before it was
// kept: forwarders_logic::stale_loader), or protected with another gate
// (forwarders_logic::stale_gate) or with another badge
// (forwarders_logic::stale_badge), still on the HOME menu; made again
// (confirmed first, and their patches checked) by refresh.
std::vector<forwarders_logic::Row> to_refresh();
void refresh(std::function<void(bool)> done);

// Why a forwarder would not start on this console now (its signature
// patches: forwarders_logic::patches_state), in the user's language, the
// fix included; "" when they are in place.
std::string patches_problem();

// Asks the name (the .nro's own first), confirms with what the HOME menu
// will show (its icon, name, publisher), installs; `pin`: protected with the
// PIN too (refused without one on the console). `sd_path`: "/switch/…".
// `done(installed)` once it is over, also when cancelled.
void create(const std::string& sd_path, std::function<void(bool)> done, bool pin = false);

// A homebrew menu on the SD card ("/switch/…": sphaira first, else hbmenu);
// "" when there is none.
std::string menu_nro();
// A menu protected with the PIN, for the lock: the PIN on one made here, or
// one made for menu_nro() and protected.
void protect_a_menu(std::function<void(bool)> done);

// What was deleted or forgotten a moment ago put back (an undo): installed
// again (`reinstall`), or only remembered again.
void put_back(const forwarders::Made& m, bool reinstall, std::function<void(bool)> done);

// PlayGuard's own, named "PlayGuard": confirmed, then installed.
void create_self(std::function<void(bool)> done);

// The forwarder `row` made again from its .nro with this name and publisher
// (its own when empty), or as it was (`name` and `author` its own): the same
// program ID, the HOME menu's entry replaced.
void rebuild(const forwarders_logic::Row& row, const std::string& name, const std::string& author,
             std::function<void(bool)> done);

// The forwarder `row` made again showing this version on the HOME menu (an
// empty one: its .nro's own), the same program ID.
void set_version(const forwarders_logic::Row& row, const std::string& version, std::function<void(bool)> done);

// The forwarder `row` made again with its .nro's own name, publisher and
// version (what it had before any rename), the same program ID.
void use_own_texts(const forwarders_logic::Row& row, std::function<void(bool)> done);

// How the HOME menu starts it (forwarders::Made::ask_user, screenshots,
// video): set with the PIN (a user picked at launch decides whose play time
// it is), made again with them, the same program ID, in the change history.
struct Options
{
    bool ask_user = false, screenshots = true, video = true;
};
void set_options(const forwarders_logic::Row& row, const Options& options, std::function<void(bool)> done);
// "A user picked at launch · No screenshots", in the UI's language; ""
// for the defaults.
std::string options_label(const Options& options);

// Protects it with the PIN (`on`, confirmed first; refused without a PIN on
// the console), or no longer: made again, the same program ID, starting
// PlayGuard first, which asks for the PIN (util/forwarder_gate.hpp). Not for
// PlayGuard's own, which has its own lock (pin_lock).
void set_pin(const forwarders_logic::Row& row, bool on, std::function<void(bool)> done);

// The forwarders made here (not PlayGuard's own) not protected yet.
std::vector<forwarders_logic::Row> unprotected();

// Every one of them protected with the PIN (confirmed first). `done(any)`.
void protect_all(std::function<void(bool)> done);

// Every forwarder made here built again (confirmed first): a new .nro's
// icon and version, the gate as PlayGuard carries it now, one no longer on
// the HOME menu put back.
void reinstall_all(std::function<void(bool)> done);

// Hours when a protected forwarder starts without the PIN (core/gate.h):
// `days` (bit 0 Sunday) from `from` to `to` (minutes), and a second span
// (`days2`: the weekend's beside the weekdays'); days 0 for none.
struct Hours
{
    int days = 0, from = 0, to = 0;
    int days2 = 0, from2 = 0, to2 = 0;
};
// Each of these: the PIN asked first (not with `ask` false: put back as it
// was a moment ago), the forwarder made again with its rules in it (the
// gate reads them there, not from the SD card), in the change history.
void set_hours(const forwarders_logic::Row& row, const Hours& hours, std::function<void(bool)> done, bool ask = true);
// Hours when it never opens, the PIN or not.
void set_closed(const forwarders_logic::Row& row, int days, int from, int to, std::function<void(bool)> done,
                bool ask = true);
// Closed once the day's play time is used up (the console's play timer),
// the PIN or not.
void set_limit(const forwarders_logic::Row& row, bool on, std::function<void(bool)> done, bool ask = true);

// The pause after refused PINs (GATE_PAUSE_NAME), for every protected
// forwarder: its rule, set with the PIN (`tries` 0: never); "5 tries in a
// row: 15 min" or "Never"; a forwarder's pause lifted (the PIN first).
GatePauseRule pause_rule();
void set_pause_rule(unsigned tries, unsigned minutes, std::function<void(bool)> done);
std::string pause_label(unsigned tries, unsigned minutes);
// When a pause ends: "21:30" today, else with its day.
std::string until_label(uint64_t posix);
void lift_pause(const forwarders_logic::Row& row, std::function<void(bool)> done);

// The opening screen once a protected forwarder starts (GATE_WAIT_NAME,
// read by the gate at each start): how long, in milliseconds (the gate's
// GATE_WAIT_MS, as the intro, without the file); set; "2 s", "0.8 s", or "Off" for 0.
unsigned launch_wait();
void set_launch_wait(unsigned ms, std::function<void(bool)> done);
std::string wait_label(unsigned ms);

// Its HOME menu icon from a screenshot (`shot`, "sdmc:/Nintendo/Album/…"),
// its square at `x` (0 the left edge, 100 the right one), from PlayGuard's
// library ("lib:<id>", forwarder_library), or its .nro's again (""): made
// again, the same program ID.
void set_icon(const forwarders_logic::Row& row, const std::string& shot, int x, std::function<void(bool)> done);
// Of `made` (a settings backup's), those not on the HOME menu now; and
// those installed again, as they were (protected, their hours, their icon).
std::vector<forwarders::Made> missing_from(const std::vector<forwarders::Made>& made);
void put_back_all(const std::vector<forwarders::Made>& made, std::function<void(bool)> done);

// The album's screenshots, the newest first (30 at most), as "sdmc:/…".
std::vector<std::string> album_shots();
// The pictures of the icons folder (sd:/config/playguard/icons: a JPEG or PNG
// dropped there from a PC or by FTP), by name, as "sdmc:/…"; what was left out
// (another kind, too big, empty) counted in `left_out`. The folder is made
// when missing, so it is there to drop into. A listing and a `stat` each:
// off the UI thread when it can be.
struct IconFilesFound
{
    std::vector<std::string> paths;
    forwarders_logic::IconFiles counted;
};
IconFilesFound icon_files();
// The folder as the person reads it ("config/playguard/icons"), for the
// sheet's empty state.
std::string icon_files_folder();

// One of them as its file holds it; empty when it cannot be read. And the
// icon `row`'s .nro carries, as its forwarder is made with it (a stand-in
// when it has none); empty when the .nro cannot be read. Plain file reads:
// either can run off the UI thread.
std::vector<uint8_t> shot_bytes(const std::string& shot);
std::vector<uint8_t> own_icon(const forwarders_logic::Row& row);

// "Sat–Sun 09:00–20:00", in the UI's language; both spans of `hours`.
std::string hours_label(int days, int from, int to);
std::string hours_label(const Hours& hours);

// The gate's log into the change history (then removed): a protected
// forwarder it opened is marked a way back seen working
// (forwarders::Made::verified). What it refused three times or more on one
// day, for the bell (forwarders_logic::repeated_refusals).
std::vector<forwarders_logic::Refusals> take_log();

// Once per start (hbmenu_lock::at_start): the gate and its rules written
// again while a forwarder is protected, the gates no longer used removed;
// then take_log.
std::vector<forwarders_logic::Refusals> at_start();

// The gate's tries of the last seven days (util/gate_tally.hpp), by
// forwarder: opened, refused (on which days), not opened. has_week: there
// are some. week_climb: the bell's line when the refusals climb (many more
// than the week before), else "".
void        show_week();
bool        has_week();
std::string week_climb();

// Protected forwarders made before they carried their rules and their
// gate's hash: their free hours are not honoured, a gate changed on the SD
// card would start. Made again (confirmed first) by remake.
std::vector<forwarders_logic::Row> to_remake();
void remake(std::function<void(bool)> done);

// Deletes it from the HOME menu (asked first), and from what PlayGuard
// remembers. While the homebrew menu is locked, PlayGuard's own and the last
// protected menu are refused (forwarders_logic::way_back_guard), as is
// set_pin's `on` false for that menu.
void remove(const forwarders_logic::Row& row, std::function<void(bool)> done);

// Forgets one no longer on the HOME menu (nothing on the console changes).
void forget(const forwarders_logic::Row& row, std::function<void(bool)> done);

}   // namespace forwarder_flow
