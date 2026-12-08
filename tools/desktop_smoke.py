#!/usr/bin/env python3
"""Headless UI smoke test of the desktop build (simulated backend).

Starts build-desktop/playguard on an X display (Xvfb), opens every tab, the
per-day editor (a day's picker and the stepper of an
exact duration), the time-up choice, a bedtime alarm change, the settings
backup and the change history (filtered, then not), and fails if the app
dies on the way (Aurore throws on unknown XML attributes, missing views,
…). Screenshots of each screen are written to the output folder.

The "games" scenario is the rest of that tour, in a run of its own so CI can
run both halves side by side: a report sent online (GitHub sign-in first),
Console › Check the installed games (a check game by game, then every fix,
check and removal), then Activity › All games (covers, then the list), a
game's screen from it and the PDF export, which must be there.

The "gate" scenario starts on a firmware newer than the checked one, with a
simulated release that supports it: the firmware screen, read-only mode,
seven presses of Y on About › Version for the developer mode, its report, a play-timer
block reference, deleting the log files and clearing the cache (what goes and
what stays checked on disk), the firmware screen again and the hand-over of
the update to sphaira (simulated hbloader).

The "devbuild" scenario turns the developer mode on, signs in to a simulated
GitHub (PLAYGUARD_SIM_GITHUB_LOGIN) from the build list, then installs a pull
request's build out of its artifact zip (PLAYGUARD_SIM_DEV_BUILDS): the file
must replace the simulated playguard.nro and be handed to hbloader. On the
way, the list must be kept (opened again at once) and X fetch it again.

The "update" scenario starts with Check for updates every day on and a
simulated release 1.1.0 (PLAYGUARD_SIM_LATEST, its notes and playguard.nro
in PLAYGUARD_SIM_DEV_BUILDS): its screen must come up at start-up; Later ›
1 week must postpone it; About › Check for updates must show it again;
Update must ask how to update (none chosen yet), then, in PlayGuard, put
the release in place of the simulated playguard.nro and hand it to hbloader.

The "errors" scenario starts with today's limit reached, the temporary unlock
failing and "Synchronise clock via Internet" off (PLAYGUARD_SIM_FAIL & co.):
a limit change must end in the "could not unlock" dialog, with the app alive,
and the network clock screen must say why the network clock cannot be set. With no time
server answering (PLAYGUARD_SIM_NTP) and a network clock 1411 s ahead, the
tab must then offer the console clock instead, and set it once confirmed.

The "outside" scenario starts with a watch.json from an earlier run that the
console no longer matches (more time played, another clock offset, other
limits, one of the two accounts unknown) and a time left that does not go
down (PLAYGUARD_SIM_NOT_COUNTING): Today must say what changed
outside PlayGuard, record it in the change history, then, after 30 s on
screen (PLAYGUARD_SIM_STALL_S), that the console is not counting; the
notice must go when dismissed, and the Activity tab flag the new account.

The "alarm" scenario starts with "When the time is up" on a warning only and
today's limit passed (PLAYGUARD_SIM_ALARM_ONLY, PLAYGUARD_SIM_RESTRICTED):
Today and the Play timer tab must show the time over the limit, and the
child screen that the time is up. A read of the
play data ends as each tab opens, Today not freed yet (PLAYGUARD_SIM_TAB_RACE):
the header's pill must still be the Play timer's.

The "agentlatest" scenario puts a fresh latest.conf (the agent's checks) on the
SD card and cuts the simulated network: Console must show the newer versions
it names, and PlayGuard must not check for updates itself.

The "sysnotes" scenario checks for updates at start-up against a simulated
GitHub and switchbrew (PLAYGUARD_SIM_SYS_LATEST, PLAYGUARD_SIM_SYS_NOTES),
hekate 6.5.3 on the SD card: Console must say how far behind each
one is and that the newest firmware needs a newer hekate, then show the
release notes of the firmware (the closest newer version, then the
installed one), of Atmosphère, of hekate, of sys-patch and, from About, of PlayGuard
itself, and keep them in the cache.

The "cadran" scenario tours the boards on top of the tabs: every tab, then
the child screen and back with the PIN, a day of the week edited with the
stick and saved, a restriction level's confirmation and the one a preset's
setting changed asks (the level becoming Custom), the text size, the
network clock's screen, a game's screen from its card and the notification
bell's list. The "cadranstates" one shows Cadran's Today and
Play timer in the states "alarm" and "outside" set up, together: the time
over the limit (a warning only) and the changes made outside PlayGuard. The
"cadranunlocked" one shows them while parental controls are temporarily
unlocked: "Turn back on" first on Today, the header's pill saying so. The
"cadranlarge" one shows Today, the Play timer, Activity, Console,
Preferences, About, Help and the child screen with Preferences › Text size ›
Larger (as on a TV): Today on one screen, the lists' tiles and cards laid out
again, the child screen keeping its own sizes.

The "bedtime" scenario starts at 20:00 with 90 minutes left
(PLAYGUARD_SIM_NOW, PLAYGUARD_SIM_LEFT_MIN): the bedtime, at 21:00, comes
before the time is up, so the child screen's ring counts down the hour to
the bedtime ("until bedtime"), not the time left.

The "forwarders" scenario opens Console › Forwarders: the forwarder another
app made (its details), PlayGuard itself put on the HOME menu in one press,
a homebrew of the simulated /switch folder picked from the list and protected
with the PIN, then both deleted; forwarders.json and the change history must
follow each step.

The "hbmenu" scenario locks the homebrew menu (with signature patches on the
simulated SD card), the rescue sysmodule's report of a lift at boot taken at
start-up: refused first (no way back yet), then PlayGuard's own
forwarder and sphaira's, protected with the PIN, made; refused again until
sphaira is seen working through its gate (its log); locked with A held on
the checklist, the rescue sheet after it; deleting sphaira refused while
locked; then unlocked: override_config.ini, the state file and the change
history must follow; the check then says first that it is not locked, and
which PlayGuard the outdated rescue module came with.

The "homebrew" scenario starts with Console › Forwarders in use
(PLAYGUARD_SIM_FORWARDERS) and sphaira paused by its gate: the pause lifted,
hours sphaira never opens, the pause's rule, Star Atlas's icon from the
album, from PlayGuard's library and from a picture of the SD card's icons folder, the rescue sheet's page to print; the gate's files, forwarders.json
and the change history must follow.

The "loading" scenario stops the start-up on the loading screen
(PLAYGUARD_SIM_HOLD_LOADING), at its last step, for its screenshot. Every
other scenario waits for the first screen after it, at least 2 s later (the
intro), but "lock" and "startchild", which turn the intro off in config.json.

The "sync" scenario starts a local Mosquitto (needs mosquitto and
mosquitto-clients) and sets the remote link up in an earlier version's
sync.conf (schema 1) and the broker's settings in config/boreale/link.conf:
PlayGuard must come online on Boréale's tree, publish
the capabilities, clear what the earlier version left retained under
playguard/<id> and its discovery, save sync.conf as schema 3, publish the
Home Assistant discovery, the state, today's
activity and the names, carry out a limit order (event, retained order
cleared, new state, change history), refuse one out of range, publish the
discovery again when Home Assistant says it restarted, publish the system
document (the simulated console; the serial number only in sync-311, which
sets publish_serial and leaves the network unpublished; sync turns it off,
it is on by default) and the games
document, describe the device as Nintendo's OLED model, show the link online
in Console › Remote access with the Home Assistant integration's QR
codes, keep the integration's version once it says it (integration.json),
find its newer release (PLAYGUARD_SIM_HA_LATEST, its changelog) and show
what changed, stop publishing the games once turned off (their document
cleared, their entities removed), and leave "offline" behind at exit. It
connects in MQTT 5.0 ("auto"); "sync-311" runs the same with
mqtt_version=3.1.1 (Mosquitto's log says which version the client spoke).
The broker runs from a copy of its binary (Ubuntu's AppArmor profile for
/usr/sbin/mosquitto only lets it read /etc/mosquitto) and must listen
within 10 s.

The "agent" scenario runs with a simulated agent sysmodule
(PLAYGUARD_SIM_AGENT=running, no broker): PlayGuard must hand the link to it
(no session of its own), import the change the agent logged while PlayGuard
was closed into the history with the agent's time, push the state, today's
activity and the names, carry out the order the agent hands it
(PLAYGUARD_SIM_AGENT_ORDER) and answer it, show "through the agent" in
Console › Remote access, and close its session at exit.

The "agent-update" and "agent-rollback" scenarios start with an old agent
on the simulated SD card (it speaks another protocol) and a new one carried
by PlayGuard: the offer to update it must come at start-up; accepted, the
new agent must be in place and answering ("agent-update"), or, when the new
one never answers, the old one back after 10 s and running again
("agent-rollback"), each in the history.

The "modules" scenario carries a made-up recovery module
(PLAYGUARD_SIM_BUNDLED): from Security › Locked out?, it must be installed on
the simulated SD card (exefs.nsp, boot2.flag, toolbox.json, version.txt), its
start at boot turned off, then removed, each change in the history; then
the screen's Overview tab, from which Ⓐ opens a module's tab.

Usage: tools/desktop_smoke.py <out-dir> [games|gate|errors|rescue|forged|lock|devbuild|update|library|rollback|outside|loading|alarm|sysnotes|agentlatest|latestkept|week_budget|cadran|cadranstates|cadranunlocked|cadranlarge|bedtime|forwarders|hbmenu|homebrew|
       sync|sync-311|agent|agent-update|agent-rollback|modules]   (needs DISPLAY, xdotool, ImageMagick)
Environment knobs of the simulated backend (PLAYGUARD_SIM_*) are passed through;
the console time is fixed (PLAYGUARD_SIM_NOW, TZ), the focus glow still
(PLAYGUARD_SIM_STILL_FOCUS) and the header's version badge on one development
build (PLAYGUARD_SIM_VERSION) unless set.
"""
import atexit
import ctypes
import ctypes.util
import glob
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = os.path.join(ROOT, "build-desktop", "playguard")
OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "smoke")
SCENARIO = sys.argv[2] if len(sys.argv) > 2 else ""
GATE = SCENARIO == "gate"
ERRORS = SCENARIO == "errors"
RESCUE = SCENARIO == "rescue"
FORGED = SCENARIO == "forged"
LOCK = SCENARIO == "lock"
STARTCHILD = SCENARIO in ("startchild", "startchildunlocked")
STARTCHILD_UNLOCKED = SCENARIO == "startchildunlocked"   # parental controls unlocked temporarily at start
DEVBUILD = SCENARIO == "devbuild"
UPDATE = SCENARIO == "update"
LIBRARY = SCENARIO == "library"
OUTSIDE = SCENARIO == "outside"
MOVED = SCENARIO == "moved"
LOADING = SCENARIO == "loading"
ALARM = SCENARIO == "alarm"
SYSNOTES = SCENARIO == "sysnotes"
AGENTLATEST = SCENARIO == "agentlatest"
LATESTKEPT = SCENARIO == "latestkept"
ACTIVITY_IMPORT = SCENARIO == "activity_import"
ACTIVITY_HISTORY = SCENARIO == "activity_history"
WEEK_BUDGET = SCENARIO == "week_budget"
ROLLBACK = SCENARIO == "rollback"
GAMES = SCENARIO == "games"
CADRAN = SCENARIO == "cadran"
CADRANSTATES = SCENARIO == "cadranstates"
CADRANUNLOCKED = SCENARIO == "cadranunlocked"
CADRANLARGE = SCENARIO == "cadranlarge"
BEDTIME = SCENARIO == "bedtime"
BREAKS = SCENARIO == "breaks"
FORWARDERS = SCENARIO == "forwarders"
HBMENU = SCENARIO == "hbmenu"
HOMEBREW = SCENARIO == "homebrew"
SYNC = SCENARIO in ("sync", "sync-311")
MQTT311 = SCENARIO == "sync-311"
MODULES = SCENARIO == "modules"
AGENT = SCENARIO == "agent"
AGENT_UPDATE = SCENARIO in ("agent-update", "agent-rollback")
AGENT_ROLLBACK = SCENARIO == "agent-rollback"
os.makedirs(OUT, exist_ok=True)
run_dir = os.path.join(OUT, "run")
os.makedirs(run_dir, exist_ok=True)
config_file = os.path.join(run_dir, "playguard_data", "config.json")
# What belongs to the simulated system (a sysMMC: util/nand.hpp): its history,
# watch.json, backups and play-data cache.
nand_dir = os.path.join(run_dir, "playguard_data", "nand", "sysmmc")
games_cache = os.path.join(nand_dir, "cache", "games.bin")
if os.path.exists(games_cache):
    os.remove(games_cache)   # Installed games: the first check is this run's
if (GATE or ERRORS or DEVBUILD or UPDATE or SYNC or AGENT or AGENT_UPDATE or MODULES) and os.path.exists(config_file):
    os.remove(config_file)   # no remembered choice, developer mode off
if GATE:
    # The way to update not chosen yet (a new install updates in PlayGuard): Update asks how.
    os.makedirs(os.path.dirname(config_file), exist_ok=True)
    json.dump({"schema": 1, "update_via": ""}, open(config_file, "w"))
if DEVBUILD:
    # The pull requests by number (Y on the builds' screen; the keyboard has no Y).
    os.makedirs(os.path.dirname(config_file), exist_ok=True)
    json.dump({"schema": 1, "dev_builds_order": "number"}, open(config_file, "w"))
if not SCENARIO or GAMES:
    # Console › Check the installed games opens on covers by default; this run drives its list.
    os.makedirs(os.path.dirname(config_file), exist_ok=True)
    list_config = json.load(open(config_file)) if os.path.exists(config_file) else {"schema": 1}
    list_config["check_grid"] = False
    json.dump(list_config, open(config_file, "w"))
block_ref = os.path.join(run_dir, "playguard_data", "logs", "play_timer", "block.json")
if GATE and os.path.exists(block_ref):
    os.remove(block_ref)     # the developer tool must write a new one
# What the developer tools' cleanup must remove, and what it must keep.
logs_dir = os.path.join(run_dir, "playguard_data", "logs")
cache_dir = os.path.join(run_dir, "playguard_data", "cache")
old_logs = [os.path.join(logs_dir, n) for n in ("crashes/crash_20261008_120000.txt", "reports/report_20261008_120000.txt")]
uploads = os.path.join(logs_dir, "uploads", "upload_20261008_120000.url")
stale_cache = os.path.join(cache_dir, "stale.bin")
if GATE:
    for path in old_logs + [uploads, stale_cache]:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as f:
            f.write("smoke test\n")

env = dict(os.environ, LIBGL_ALWAYS_SOFTWARE="1")
# The start-up network clock check asks a real time server, whose time is not the
# simulated date: no network in a smoke run, so the bell is the same on every host.
env.setdefault("PLAYGUARD_SIM_NTP", "offline")
# ImageMagick 7 keeps the version 6 commands (import, convert, montage) as
# aliases of `magick` that warn on every call; version 6 has no `magick`.
IM = ["magick"] if shutil.which("magick") else []
# One console time and time zone for every run, so the screenshots can be
# compared with the reference ones (tools/visual_check.py): Thursday
# 8 October 2026, 16:00 UTC (20:00 for "bedtime"). Only the footer clock follows the host.
env.setdefault("PLAYGUARD_SIM_NOW", "1791489600" if BEDTIME else "1791475200")
env.setdefault("TZ", "UTC")
# And the focus highlight without its moving glow (ui/cadran_frame.cpp).
env.setdefault("PLAYGUARD_SIM_STILL_FOCUS", "1")
# And no Christmas decor, whatever the date of the run.
env.setdefault("PLAYGUARD_SIM_NO_FESTIVE", "1")
env["PLAYGUARD_SIM_FOCUS_LOG"] = "1"     # each line focused, by its words (go_to())
# Aurore writes there, on every loop, its number and whether the screen has
# settled (AURORE_SETTLE_FILE, a build with AURORE_DEV_TOOLS): pause() waits
# for that instead of a fixed time.
SETTLE = os.path.join(OUT, "settle.txt")
env["AURORE_SETTLE_FILE"] = SETTLE
# And one made-up development build, not this build's version and commit
# (app.cpp): the header's version badge, and the update offers (1.1.0 below)
# stay the same once this build is 1.1.0 or later.
env.setdefault("PLAYGUARD_SIM_VERSION", "1.0.0:1a2b3c4")
# The installed games are checked at start-up for the notification bell:
# at once in every scenario but the default one and "games", which watches a
# check go game by game (150 ms each) and waits for the start-up one first.
if SCENARIO and not GAMES:
    env.setdefault("PLAYGUARD_SIM_CHECK_MS", "0")
if GATE:
    env.setdefault("PLAYGUARD_SIM_FW", "24.0.0")
    env.setdefault("PLAYGUARD_SIM_LATEST", "1.1.0:24.0.0")
    # Started through hbloader, with sphaira on the SD card: the update can be
    # handed over to it.
    env.setdefault("PLAYGUARD_SIM_HBLOADER", "1")
    # A simulated GitHub with nothing in it: without one the program asks the real
    # GitHub at start-up and caches its answer under cache/http/ (~58 KB) when the
    # host reaches it. The cleanup dialog (06e, 06f) counts the cache's files:
    # "4 files (71 KB)" or "3 files (13 KB)" depending on the network.
    env.setdefault("PLAYGUARD_SIM_DEV_BUILDS", os.path.join(run_dir, "sim_github_empty"))
    sphaira = os.path.join(run_dir, "playguard_data", "sd", "switch", "sphaira", "sphaira.nro")
    os.makedirs(os.path.dirname(sphaira), exist_ok=True)
    open(sphaira, "w").write("NRO0")
if DEVBUILD:
    # About › Developer › Install another build, against a simulated GitHub: the
    # releases (one a pre-release), then (once signed in, simulated device flow) two commits
    # of main and an open pull request whose artifact is a local zip holding
    # playguard.nro.
    import hashlib
    import zipfile
    env.setdefault("PLAYGUARD_SIM_HBLOADER", "1")
    env.setdefault("PLAYGUARD_SIM_GITHUB_LOGIN", "ok")
    # Each simulated answer takes a moment, so the list's bar can be seen.
    env.setdefault("PLAYGUARD_SIM_DEV_BUILDS_DELAY", "600")
    sim = os.path.join(run_dir, "sim_github")
    os.makedirs(sim, exist_ok=True)
    token_file = os.path.join(run_dir, "playguard_data", "github_token")
    if os.path.exists(token_file):
        os.remove(token_file)   # starts signed out
    kept_list = os.path.join(run_dir, "playguard_data", "cache", "dev_builds.json")
    if os.path.exists(kept_list):
        os.remove(kept_list)    # and with no list kept from an earlier run
    pr_content = b"\0" * 16 + b"NRO0" + b"pull request build" * 100
    pr_zip = os.path.join(sim, "pr.zip")
    with zipfile.ZipFile(pr_zip, "w", zipfile.ZIP_DEFLATED) as z:
        # Dated, so the zip and its SHA-256 (on the build's page) are the
        # same in every run, as its reference screenshot needs.
        def entry(name):
            info = zipfile.ZipInfo(name, date_time=(2026, 10, 8, 9, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            return info
        z.writestr(entry("playguard.nro"), pr_content)
        z.writestr(entry("build-info.txt"), "commit: ccccccc\n")
    zip_bytes = open(pr_zip, "rb").read()
    def artifact(branch, sha, date, path, size, digest=None, head_repo=1, run=1):
        # Named as the build workflow names the artifact holding playguard.nro.
        a = {"name": f"playguard-1.0.0-{'main' if branch == 'main' else 'pr38'}-{sha[:7]}-nro",
             "size_in_bytes": size, "expired": False, "created_at": date,
             "expires_at": "2027-01-07T12:00:00Z",
             "archive_download_url": "https://" + path,
             "workflow_run": {"id": run, "repository_id": 1, "head_repository_id": head_repo,
                              "head_branch": branch, "head_sha": sha}}
        if digest:
            a["digest"] = "sha256:" + digest
        return a
    def release(tag, date, prerelease=False):
        return {"tag_name": tag, "prerelease": prerelease, "draft": False,
                "body": f"## [{tag[1:]}](https://github.com/o/r/compare) ({date[:10]})\n\n"
                        "### Features\n\n* **list:** the releases of the repository\n",
                "assets": [{"name": "playguard.nro", "size": 10, "updated_at": date,
                            "browser_download_url": "https:///missing"}]}
    json.dump(release("v1.0.0", "2026-10-01T00:00:00Z"), open(os.path.join(sim, "latest.json"), "w"))
    json.dump([release("v1.1.0-rc.1", "2026-10-05T00:00:00Z", True), release("v1.0.0", "2026-10-01T00:00:00Z")],
              open(os.path.join(sim, "releases.json"), "w"))
    json.dump({"artifacts": [
        artifact("main", "a" * 40, "2026-10-08T12:00:00Z", "/missing", 10, run=1),
        artifact("main", "b" * 40, "2026-10-07T12:00:00Z", "/missing", 10, run=2),
        artifact("feat/report", "c" * 40, "2026-10-08T09:00:00Z", pr_zip, len(zip_bytes),
                 hashlib.sha256(zip_bytes).hexdigest(), run=3),
    ]}, open(os.path.join(sim, "artifacts.json"), "w"))
    json.dump([{"number": 38, "title": "feat: send a report online\u202e\u0000",
                # GitHub's Markdown, and text that must stay text: HTML, a
                # right-to-left override in the title, control characters.
                "body": "Stacked on #37: merge **that one** first.\n\n"
                        "## What this changes, and why\n\n"
                        "- a report can be sent online, as a [gist](https://gist.github.com)\n"
                        "  - from *Tools \u203a Diagnostics*\n"
                        "1. sign in\n2. send\n\n"
                        "> [!WARNING]\n> Not run on a console.\n\n"
                        "```sh\nmake check\n```\n\n"
                        "| Check | Result |\n|---|---|\n| host tests | pass |\n| smoke | pass |\n\n"
                        "## Checklist\n\n- [x] `make test` passes\n- [ ] tried on a console\n\n"
                        "<img src=x onerror=alert(1)> <script>alert(1)</script>\u0007\u202e\n",
                "head": {"ref": "feat/report", "sha": "c" * 40, "repo": {"id": 1}},
                "base": {"ref": "main", "repo": {"id": 1}}}],
              open(os.path.join(sim, "pulls.json"), "w"))
    # How the runs ended: main's newest failed, the pull request's passed.
    json.dump({"workflow_runs": [
        {"id": 1, "head_sha": "a" * 40, "status": "completed", "conclusion": "failure",
         "display_title": "feat(play-timer)!: show the time played over the limit (#140)",
         "head_commit": {"message": "feat(play-timer)!: show the time played over the limit (#140)\n\n"
                                    "* the gauge goes past its end, in red"}},
        {"id": 2, "head_sha": "b" * 40, "status": "completed", "conclusion": "success",
         "display_title": "docs: a 30-second video tour, at the top of the README (#142)"},
        {"id": 3, "head_sha": "c" * 40, "status": "completed", "conclusion": "success"},
    ]}, open(os.path.join(sim, "runs.json"), "w"))
    env.setdefault("PLAYGUARD_SIM_DEV_BUILDS", sim)
    installed_nro = os.path.join(run_dir, "playguard_data", "sd", "switch", "playguard", "playguard.nro")
    os.makedirs(os.path.dirname(installed_nro), exist_ok=True)
    open(installed_nro, "wb").write(b"the build before")
if UPDATE:
    # A newer release than the simulated 1.0.0, found by the daily check at
    # start-up; its file is a local one (PLAYGUARD_SIM_DEV_BUILDS).
    import hashlib
    env.setdefault("PLAYGUARD_SIM_LATEST", "1.1.0:24.0.0")
    env.setdefault("PLAYGUARD_SIM_HBLOADER", "1")
    sim = os.path.join(run_dir, "sim_github")
    os.makedirs(sim, exist_ok=True)
    release_content = b"\0" * 16 + b"NRO0" + b"release 1.1.0" * 100
    release_nro = os.path.join(sim, "playguard.nro")
    open(release_nro, "wb").write(release_content)
    json.dump({"tag_name": "v1.1.0", "prerelease": False, "draft": False,
               "body": "## [1.1.0](https://github.com/o/r/compare/v1.0.0...v1.1.0) (2026-10-07)\n\n"
                       "### Features\n\n* **update:** update in place from the update screen\n"
                       "* **about:** a screen at start-up for a new version\n\n"
                       "### Bug Fixes\n\n* **ui:** a long link no longer crashes the app\n",
               "assets": [{"name": "playguard.nro", "size": len(release_content),
                           "updated_at": "2026-10-07T10:00:00Z", "browser_download_url": "https://" + release_nro,
                           "digest": "sha256:" + hashlib.sha256(release_content).hexdigest()}]},
              open(os.path.join(sim, "latest.json"), "w"))
    env.setdefault("PLAYGUARD_SIM_DEV_BUILDS", sim)
    installed_nro = os.path.join(run_dir, "playguard_data", "sd", "switch", "playguard", "playguard.nro")
    os.makedirs(os.path.dirname(installed_nro), exist_ok=True)
    open(installed_nro, "wb").write(b"the version before")
    os.makedirs(os.path.dirname(config_file), exist_ok=True)
    json.dump({"schema": 1, "update_daily": True, "update_via": ""}, open(config_file, "w"))
sync_conf = os.path.join(run_dir, "playguard_data", "sync.conf")
if os.path.exists(sync_conf):
    os.remove(sync_conf)   # the link is off but in the "sync" scenario
# The broker's settings every Boréale homebrew shares: the scenarios that
# need the link write them here (sync.conf holds PlayGuard's own keys only).
link_conf = os.path.join(run_dir, "playguard_data", "sd", "config", "boreale", "link.conf")
if os.path.exists(link_conf):
    os.remove(link_conf)


def write_link_conf(text):
    os.makedirs(os.path.dirname(link_conf), exist_ok=True)
    open(link_conf, "w").write("schema=1\n" + text)


# PlayGuard in the Boréale homebrews' registry, written at each start.
app_conf = os.path.join(run_dir, "playguard_data", "sd", "config", "boreale", "apps", "playguard.conf")
if os.path.exists(app_conf):
    os.remove(app_conf)
# Its bell as the other Boréale homebrews read it, written when it changes.
bell_file = os.path.join(run_dir, "playguard_data", "sd", "config", "boreale", "notices", "playguard.json")
if os.path.exists(bell_file):
    os.remove(bell_file)
# Another Boréale homebrew's notices, for the bell's list (cadran): a
# fictional one, its .nro, its registry file and its bell.
other_dir = os.path.join(run_dir, "playguard_data", "sd")
for rel in ("switch/Lantern/Lantern.nro", "config/boreale/apps/lantern.conf", "config/boreale/notices/lantern.json",
            "config/boreale/updates.conf"):
    if os.path.exists(os.path.join(other_dir, rel)):
        os.remove(os.path.join(other_dir, rel))
if CADRAN:
    for rel, text in (
        ("switch/Lantern/Lantern.nro", "NRO0"),
        ("config/boreale/apps/lantern.conf", "schema=1\nname=Lantern\nversion=0.3.0\n"),
        # The update check made for all found a newer Lantern: the bell says so.
        ("config/boreale/updates.conf", "schema=1\nchecked=1\nlatest.lantern=0.4.0\n"),
        ("config/boreale/notices/lantern.json", json.dumps({
            "schema": 1, "module": "lantern", "nro": "switch/Lantern/Lantern.nro", "notices": [
                {"id": "dl", "level": "progress", "title": "Downloading Star Kart Racers", "detail": "2 of 3 files",
                 "lang": "en-US", "progress": 40, "updated": 0, "expires": 0, "route": "downloads"},
                {"id": "fail", "level": "error", "title": "Moonlit Garden could not be installed",
                 "detail": "Not enough space on the SD card.", "lang": "en-US", "updated": 0, "expires": 0,
                 "route": "downloads/queue"}]})),
    ):
        os.makedirs(os.path.dirname(os.path.join(other_dir, rel)), exist_ok=True)
        open(os.path.join(other_dir, rel), "w").write(text)
SYNC_ID = "5a0c3e11"
mqtt_port = 0
mqtt_broker = None
if SYNC:
    # A broker of its own, on a free port, anonymous (on 127.0.0.1 only).
    import atexit
    import socket
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    mqtt_port = s.getsockname()[1]
    s.close()
    broker_conf = os.path.join(OUT, "mosquitto.conf")
    broker_log = os.path.join(OUT, "mosquitto.log")
    open(broker_conf, "w").write(f"listener {mqtt_port} 127.0.0.1\nallow_anonymous true\npersistence false\n")
    # A copy of the binary, not /usr/sbin/mosquitto itself: Ubuntu's AppArmor
    # profile for that path only lets it read /etc/mosquitto, so it would
    # stop at once on this config (the runners enforce it, a container not).
    found = shutil.which("mosquitto") or "/usr/sbin/mosquitto"
    broker_bin = os.path.join(OUT, "bin", "mosquitto")
    os.makedirs(os.path.dirname(broker_bin), exist_ok=True)
    shutil.copy2(found, broker_bin)
    mqtt_broker = subprocess.Popen([broker_bin, "-c", broker_conf], stdout=open(broker_log, "w"), stderr=subprocess.STDOUT)
    atexit.register(mqtt_broker.terminate)
    # Listening within 10 s, else why not.
    for _ in range(40):
        if mqtt_broker.poll() is not None:
            break
        try:
            socket.create_connection(("127.0.0.1", mqtt_port), timeout=1).close()
            break
        except OSError:
            time.sleep(0.25)
    else:
        mqtt_broker.terminate()
    if mqtt_broker.poll() is not None:
        tail = open(broker_log, errors="replace").read()[-2000:]
        print(f"SMOKE FAILED: mosquitto ({found}) did not start (exit {mqtt_broker.returncode}):\n{tail}")
        sys.exit(1)
    # What an earlier version (the playguard/<id> tree) left retained.
    OLD_TREE = (f"playguard/{SYNC_ID}/state", f"playguard/{SYNC_ID}/availability", f"playguard/{SYNC_ID}/system",
                f"playguard/{SYNC_ID}/limit_mon/set", f"homeassistant/device/playguard_{SYNC_ID}/config")
    for topic in OLD_TREE:
        subprocess.run(["mosquitto_pub", "-h", "127.0.0.1", "-p", str(mqtt_port), "-t", topic, "-m", "{}", "-r"],
                       check=True)
    # The Home Assistant integration's newer release and its changelog (the
    # daily check runs once the integration says which version it is).
    ha_changelog = os.path.join(OUT, "ha_changelog.md")
    open(ha_changelog, "w").write(
        "# Changelog\n\n"
        "## [0.2.0](https://github.com/boreale-labs/boreale-ha/compare/v0.1.0...v0.2.0) (2026-10-20)\n\n\n"
        "### \U0001F680 Features\n\n"
        "* **coordinator:** tell the console which version runs ([#4](https://github.com/x/y/issues/4))\n\n"
        "### \U0001F41B Bug Fixes\n\n"
        "* **statistics:** a day imported twice is replaced\n\n"
        "## 0.1.0 (2026-10-16)\n\n"
        "### \U0001F680 Features\n\n"
        "* **integration:** the PlayGuard integration\n")
    env.setdefault("PLAYGUARD_SIM_HA_LATEST", "0.2.0")
    env.setdefault("PLAYGUARD_SIM_HA_CHANGELOG", ha_changelog)
    env.setdefault("PLAYGUARD_SIM_LATEST", "offline")   # PlayGuard's own daily check: nothing found
    env.setdefault("PLAYGUARD_SIM_HOMEBREW", "1")        # two homebrews played: none may reach the broker
    os.makedirs(os.path.dirname(config_file), exist_ok=True)
    json.dump({"schema": 1, "update_daily": True}, open(config_file, "w"))
    integration_json = os.path.join(nand_dir, "sync", "integration.json")
    if os.path.exists(integration_json):
        os.remove(integration_json)
    icons_txt = os.path.join(nand_dir, "sync", "icons.txt")
    if os.path.exists(icons_txt):
        os.remove(icons_txt)   # a new broker: every icon sent to it
    os.makedirs(os.path.dirname(sync_conf), exist_ok=True)
    # An earlier version's file (schema 1, the old default prefix): the
    # link moves to Boréale's tree and clears the old one.
    write_link_conf(
        "enabled=1\nhost=127.0.0.1\n"
        f"port={mqtt_port}\nallow_anonymous=1\nconsole_id={SYNC_ID}\nconsole_name=Smoke\n"
        f"mqtt_version={'3.1.1' if MQTT311 else 'auto'}\n")
    open(sync_conf, "w").write(
        "schema=1\n"
        f"publish_serial={1 if MQTT311 else 0}\n"
        f"publish_network={0 if MQTT311 else 1}\n"
        "policy=auto\nremote_timer_writes=1\npoll_s=10\n")
    history = os.path.join(nand_dir, "history.json")
    if os.path.exists(history):
        os.remove(history)   # the remote change must be the only entry
AGENT_DIR = os.path.join(run_dir, "playguard_data", "sd", "atmosphere", "contents", "4200000000504741")
if AGENT or AGENT_UPDATE:
    import shutil
    shutil.rmtree(AGENT_DIR, ignore_errors=True)
if AGENT:
    # The simulated agent holds the link (it says it is online, no broker),
    # and hands PlayGuard one order once it said Hello.
    env.setdefault("PLAYGUARD_SIM_AGENT", "running")
    env.setdefault("PLAYGUARD_SIM_MODULES", "agent:running")
    env.setdefault("PLAYGUARD_SIM_AGENT_ORDER", "limit_uniform=90")
    os.makedirs(os.path.dirname(sync_conf), exist_ok=True)
    write_link_conf(f"enabled=1\nhost=127.0.0.1\nport=1\nallow_anonymous=1\nconsole_id={SYNC_ID}\nconsole_name=Smoke\n")
    open(sync_conf, "w").write("policy=auto\nremote_timer_writes=1\npoll_s=10\n")
    history = os.path.join(nand_dir, "history.json")
    if os.path.exists(history):
        os.remove(history)
    # What the agent did while PlayGuard was closed: Monday's limit at noon
    # (UTC) on 8 October 2026.
    agent_events = os.path.join(nand_dir, "sync", "agent_events.log")
    os.makedirs(os.path.dirname(agent_events), exist_ok=True)
    open(agent_events, "w").write("1791460800\tlimit_mon\t45\t1\tnone\t1\t7\tremote\t"
                                  "60,60,60,60,60,60,60\t60,45,60,60,60,60,60\t-1\n")
if AGENT_UPDATE:
    import hashlib
    # An old agent runs (another protocol); PlayGuard carries a new one, or one
    # that never answers.
    env.setdefault("PLAYGUARD_SIM_AGENT", "running")
    env.setdefault("PLAYGUARD_SIM_MODULES", "agent:running")
    os.makedirs(os.path.join(AGENT_DIR, "flags"), exist_ok=True)
    OLD_NSP = b"PFS0 old agent build"
    open(os.path.join(AGENT_DIR, "exefs.nsp"), "wb").write(OLD_NSP)
    open(os.path.join(AGENT_DIR, "flags", "boot2.flag"), "w").close()
    open(os.path.join(AGENT_DIR, "version.txt"), "w").write("version=0.9.0\n")
    NEW_NSP = b"PFS0 broken agent build" if AGENT_ROLLBACK else b"PFS0 new agent build"
    bundle = os.path.join(OUT, "bundle")
    os.makedirs(os.path.join(bundle, "agent"), exist_ok=True)
    open(os.path.join(bundle, "agent", "exefs.nsp"), "wb").write(NEW_NSP)
    open(os.path.join(bundle, "agent", "version.txt"), "w").write(
        f"version=9.9.9\ncommit=smoke00\nsha256={hashlib.sha256(NEW_NSP).hexdigest()}\n")
    env.setdefault("PLAYGUARD_SIM_BUNDLED", bundle)
    os.makedirs(os.path.dirname(sync_conf), exist_ok=True)
    write_link_conf(f"enabled=1\nhost=127.0.0.1\nport=1\nallow_anonymous=1\nconsole_id={SYNC_ID}\nconsole_name=Smoke\n")
    open(sync_conf, "w").write("policy=auto\npoll_s=10\n")
    history = os.path.join(nand_dir, "history.json")
    if os.path.exists(history):
        os.remove(history)
RESCUE_DIR = os.path.join(run_dir, "playguard_data", "sd", "atmosphere", "contents", "4200000000505247")
if MODULES:
    import hashlib
    import shutil
    # What a Switch build carries in its romfs (cmake/bundle_sysmodules.cmake).
    bundle = os.path.join(OUT, "bundle")
    nsp = b"PFS0" + b"made-up recovery module" * 64
    os.makedirs(os.path.join(bundle, "rescue"), exist_ok=True)
    open(os.path.join(bundle, "rescue", "exefs.nsp"), "wb").write(nsp)
    open(os.path.join(bundle, "rescue", "version.txt"), "w").write(
        f"version=9.8.7\ncommit=smoke00\nsha256={hashlib.sha256(nsp).hexdigest()}\n")
    env.setdefault("PLAYGUARD_SIM_BUNDLED", bundle)
    shutil.rmtree(RESCUE_DIR, ignore_errors=True)
    history = os.path.join(nand_dir, "history.json")
    if os.path.exists(history):
        os.remove(history)
if not GATE and not ERRORS and not DEVBUILD and not UPDATE and not SYNC and not AGENT and not AGENT_UPDATE and not MODULES:
    env.setdefault("PLAYGUARD_SIM_PASTE", "https://gist.github.com/smoke/ab12")   # what GitHub answers
    github_token = os.path.join(run_dir, "playguard_data", "github_token")
    if os.path.exists(github_token):
        os.remove(github_token)   # signed out: Send a report online offers to sign in first
if ALARM or CADRANSTATES:
    # "When the time is up" on a warning only, today's limit passed: the
    # console does not restrict, and its time left reads below 0.
    env.setdefault("PLAYGUARD_SIM_ALARM_ONLY", "1")
    env.setdefault("PLAYGUARD_SIM_RESTRICTED", "1")
if ALARM:
    env.setdefault("PLAYGUARD_SIM_TAB_RACE", "1")
if ERRORS:
    env.setdefault("PLAYGUARD_SIM_FAIL", "unlock")
    env.setdefault("PLAYGUARD_SIM_RESTRICTED", "1")
    env.setdefault("PLAYGUARD_SIM_AUTOSYNC_OFF", "1")
    env.setdefault("PLAYGUARD_SIM_NTP", "offline")
    env.setdefault("PLAYGUARD_SIM_NETWORK_OFFSET", "1411")
if RESCUE:
    # The playguard-rescue sysmodule left a report: PlayGuard must show the
    # recovery screen at start-up and open the app when it is dismissed.
    # The console confirms it: the sysmodule is installed, its unlock is
    # still on, and the report carries its proof (core/rescue.h): the
    # challenge PlayGuard left, and an HMAC-SHA256 keyed with the simulated
    # PIN (1234) and console secret (rescue_proof_mac, source/sim/sim_pctl.c).
    # A report the console does not confirm only shows, without the actions.
    import hashlib
    import hmac
    env.setdefault("PLAYGUARD_SIM_UNLOCKED", "1")
    sysmodule = os.path.join(run_dir, "playguard_data", "sd", "atmosphere", "contents", "4200000000505247", "exefs.nsp")
    os.makedirs(os.path.dirname(sysmodule), exist_ok=True)
    open(sysmodule, "w").write("NSP0")
    report = os.path.join(run_dir, "playguard_data", "rescue_report.txt")
    os.makedirs(os.path.dirname(report), exist_ok=True)
    nonce = os.urandom(16).hex()
    open(os.path.join(run_dir, "playguard_data", "rescue_nonce"), "w").write(nonce + "\n")
    body = "mode=unlock\nresult=ok\nrc=0x00000000\nunlocks=1\nrequest=removed\n"
    key = hmac.new(b"PlayGuard sim id", b"playguard-rescue-key/2\n1234", hashlib.sha256).digest()
    mac = hmac.new(key, f"playguard-rescue/2\nnonce={nonce}\n{body}".encode(), hashlib.sha256).hexdigest()
    open(report, "w").write(f"{body}nonce={nonce}\nmac={mac}\n")
    history = os.path.join(nand_dir, "history.json")
    if os.path.exists(history):
        os.remove(history)   # a clean history: the rescue entry must be the only one
if FORGED:
    # A rescue report written by hand while PlayGuard asks for the PIN to
    # open, on a console a parent left temporarily unlocked but without the
    # sysmodule: the console's state agrees with it, but it has no proof
    # (core/rescue.h). The recovery screen shows it with no action, and
    # "Open PlayGuard" goes through the lock screen.
    env.setdefault("PLAYGUARD_SIM_UNLOCKED", "1")
    sysmodule = os.path.join(run_dir, "playguard_data", "sd", "atmosphere", "contents", "4200000000505247")
    if os.path.exists(sysmodule):
        import shutil
        shutil.rmtree(sysmodule)
    report = os.path.join(run_dir, "playguard_data", "rescue_report.txt")
    os.makedirs(os.path.dirname(report), exist_ok=True)
    open(report, "w").write("mode=unlock\nresult=ok\nrc=0x00000000\nunlocks=1\n")
    json.dump({"schema": 1, "pin_lock": "open"}, open(config_file, "w"))
if CADRANUNLOCKED:
    # A parent unlocked parental controls for now (1453 answers false). In
    # the light theme: every other scenario draws the default, dark one.
    env.setdefault("PLAYGUARD_SIM_UNLOCKED", "1")
    os.makedirs(os.path.dirname(config_file), exist_ok=True)
    json.dump({"schema": 1, "pin_lock": "open", "theme": "light"}, open(config_file, "w"))
if CADRAN or OUTSIDE:
    # The PIN entered (cadran: on the way back from the child screen;
    # outside: the weak PIN ignored) pauses parental controls (Security ›
    # Pause parental controls while I'm in PlayGuard, on by default, kept on here): the rest
    # of the file as an earlier run left it.
    os.makedirs(os.path.dirname(config_file), exist_ok=True)
    cadran_config = json.load(open(config_file)) if os.path.exists(config_file) else {"schema": 1}
    cadran_config["pin_pauses"] = True
    json.dump(cadran_config, open(config_file, "w"))
if CADRANLARGE:
    # The text 25 % bigger, as the console docked draws it by default.
    os.makedirs(os.path.dirname(config_file), exist_ok=True)
    json.dump({"schema": 1, "text_size": "large"}, open(config_file, "w"))
if BREAKS:
    # The timer only warns at the limit (the pauses need it), no rules.json yet
    # and no agent on the card: the screen says so until the agent is there.
    env.setdefault("PLAYGUARD_SIM_ALARM_ONLY", "1")
    shutil.rmtree(AGENT_DIR, ignore_errors=True)
    if os.path.exists(os.path.join(nand_dir, "rules.json")):
        os.remove(os.path.join(nand_dir, "rules.json"))
if BEDTIME:
    # 20:00 (above), an hour before the simulated bedtime (21:00 every day),
    # with 90 minutes left: the bedtime stops play first.
    env.setdefault("PLAYGUARD_SIM_LEFT_MIN", "90")
if FORWARDERS or HBMENU or HOMEBREW:
    # Nothing made in an earlier local run: the simulated HOME menu starts
    # with the one another app made (PLAYGUARD_SIM_KEEP is off), PlayGuard's
    # file with none, the made-up .nro files written again.
    for f in (os.path.join(nand_dir, "forwarders.json"), os.path.join(nand_dir, "history.json")):
        if os.path.exists(f):
            os.remove(f)
    shutil.rmtree(os.path.join(run_dir, "playguard_data", "sd", "switch"), ignore_errors=True)
sd_override = os.path.join(run_dir, "playguard_data", "sd", "atmosphere", "config", "override_config.ini")
hbmenu_state = os.path.join(run_dir, "playguard_data", "hbmenu_lock.txt")
if HBMENU:
    # The homebrew menu never locked in an earlier run; the signature patches
    # forwarders need (sigpatch files for fs and the loader).
    for f in (sd_override, hbmenu_state, os.path.join(run_dir, "playguard_data", "gate_rules.txt")):
        if os.path.exists(f):
            os.remove(f)
    # What the rescue sysmodule leaves after lifting it at boot (Atmosphère
    # updated since): told and recorded at start-up, then removed.
    os.makedirs(os.path.join(run_dir, "playguard_data"), exist_ok=True)
    open(os.path.join(run_dir, "playguard_data", "hbmenu_lock_report.txt"), "w").write(
        "reason=atmosphere\nresult=ok\nfrom=1.9.4\nto=1.9.5\n")
    # The gate's log of three tries the same evening (refused: the bell
    # tells it), and the lock PlayGuard held taken away from the file
    # outside it: both told and recorded at start-up.
    open(os.path.join(run_dir, "playguard_data", "gate_log.txt"), "w").write(
        "".join("2026-10-07 21:0%d\trefused\tsdmc:/switch/sphaira/sphaira.nro\n" % m for m in (3, 4, 5)))
    open(hbmenu_state, "w").write("ams=1.9.4\n")
    # The rescue module of an older PlayGuard: the check says which, and how
    # to replace it.
    module = os.path.join(run_dir, "playguard_data", "sd", "atmosphere", "contents", "4200000000505247")
    os.makedirs(module, exist_ok=True)
    open(os.path.join(module, "exefs.nsp"), "w").write("NSP0")
    open(os.path.join(module, "playguard-rescue.txt"), "w").write("1.2.0 000000000000\n")
    for kind in ("fs_patches", "loader_patches"):
        d = os.path.join(run_dir, "playguard_data", "sd", "atmosphere", "kip_patches", kind)
        os.makedirs(d, exist_ok=True)
        open(os.path.join(d, "0000000000000000.ips"), "wb").write(b"PATCHEOF")
data_dir = os.path.join(run_dir, "playguard_data")
if HOMEBREW:
    # Console › Forwarders in use (PLAYGUARD_SIM_FORWARDERS: PlayGuard's,
    # sphaira protected, Star Atlas without the PIN, two screenshots), the
    # gate's files from no earlier run, sphaira paused for an hour by its gate.
    env["PLAYGUARD_SIM_FORWARDERS"] = "1"
    for f in ("gate_rules.txt", "gate_closed.txt", "rescue.html", "hbmenu_lock.txt"):
        if os.path.exists(os.path.join(data_dir, f)):
            os.remove(os.path.join(data_dir, f))
    if os.path.exists(sd_override):
        os.remove(sd_override)
    os.makedirs(data_dir, exist_ok=True)
    open(os.path.join(data_dir, "gate_pause.txt"), "w").write(
        "0\t%d\tsdmc:/switch/sphaira/sphaira.nro\n" % (int(time.time()) + 3600))
if LIBRARY:
    # A large library: All games builds its first covers, then the rest on
    # "Show every game".
    env.setdefault("PLAYGUARD_SIM_GAMES", "120")
if OUTSIDE or CADRANSTATES:
    # What PlayGuard saw last time (outside_change_logic): 100 min played
    # today (the console says 80), a clock 15 min off the steady one (the
    # simulated steady clock's source is 16 bytes of 0x53), 1 h 30 on
    # Saturday (the console has 3 h), and only Alice of the two accounts
    # (Léo is new).
    env.setdefault("PLAYGUARD_SIM_NOT_COUNTING", "1")
    if OUTSIDE:
        # "Not counting" after 30 s on screen rather than 90: the same
        # screens, a minute sooner (01_outside is taken well before).
        env.setdefault("PLAYGUARD_SIM_STALL_S", "30")
    watch_file = os.path.join(nand_dir, "watch.json")
    os.makedirs(os.path.dirname(watch_file), exist_ok=True)
    json.dump({"schema": 1, "date": "2026-10-08", "spent_s": 6000, "offset_s": 900, "steady_id": "53" * 16,
               "limits": [180, 120, 120, 120, 120, 120, 90],
               "accounts": [{"id": "%016X%016X" % (1, 1), "since": "2026-09-01"}]}, open(watch_file, "w"))
    history_file = os.path.join(nand_dir, "history.json")
    if os.path.exists(history_file):
        os.remove(history_file)   # the outside_* entries must be this run's
if SYSNOTES or AGENTLATEST or LATESTKEPT:
    # A simulated GitHub and switchbrew (util/sys_notes.hpp), shaped like
    # theirs: Atmosphère 1.12.0 runs (1.12.1 is out), hekate 6.5.3 is on the
    # SD card (6.5.4 is out, the first to support 23.0.1), the console runs
    # 22.5.0 (23.0.0 and 23.0.1 are out).
    sim_notes = os.path.join(run_dir, "sys_notes_sim")
    os.makedirs(sim_notes, exist_ok=True)
    # The update homebrews on the SD card: their buttons show on a newer version.
    for nro in ("aio-switch-updater/aio-switch-updater.nro", "daybreak.nro"):
        path = os.path.join(run_dir, "playguard_data", "sd", "switch", nro)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        open(path, "wb").write(b"NRO0")
    def release(repo, tag, date, body):
        return {"tag_name": tag, "html_url": f"https://github.com/{repo}/releases/tag/{tag}", "draft": False,
                "prerelease": False, "published_at": date, "body": body.replace("\n", "\r\n")}
    ams = "Atmosphere-NX/Atmosphere"
    json.dump([release(ams, "1.12.1", "2026-10-06T00:05:51Z",
                       "**1.12.1** is Atmosphère's ninety-fourth official release.\n\n"
                       "The following was changed since the last release:\n"
                       "* Support was added for the new \"BatchRead\" storage in `fs.mitm`.\n"
                       "  * Firmware 23.0.0 introduced a new type of filesystem storage.\n"
                       "* General system stability improvements to enhance the user's experience.\n\n"
                       "And the following was changed in 1.12.0:\n* Support was added for 23.0.0."),
               release(ams, "1.12.0", "2026-09-27T23:21:53Z",
                       "**1.12.0** is Atmosphère's ninety-third official release.\n\n"
                       "The following was changed since the last release:\n\n* Support was added for 23.0.0.\n"
                       "    * `mesosphère` was updated to reflect the latest official kernel behavior.\n"
                       "* General system stability improvements to enhance the user's experience."),
               release(ams, "1.11.2", "2026-06-16T22:01:02Z", "* Basic support was added for 22.5.0.")],
              open(os.path.join(sim_notes, "atmosphere.json"), "w"))
    def hekate_notes(v, fw):
        return ("![hekate-nyx-banner](https://example.invalid/banner.png)\n\n"
                "**Supports booting ALL current CFWs, Android, Linux and payload tools.**\n\n"
                f"### Latest HOS supported: {fw}\n\n\nhekate v{v} changes\n-------------\n- **HOS {fw} support**\n\n\n"
                "FAQ\n-------------\n\n- **Which Linux/Android distributions are supported?**\n Many.\n\n"
                "# How to update:\n- Drag n drop `bootloader` folder into sd card root.\n\n\n# Download:")
    json.dump([release("CTCaer/hekate", "v6.5.4", "2026-09-28T00:06:10Z", hekate_notes("6.5.4", "23.0.1")),
               release("CTCaer/hekate", "v6.5.3", "2026-06-16T22:14:44Z", hekate_notes("6.5.3", "22.5.0"))],
              open(os.path.join(sim_notes, "hekate.json"), "w"))
    sp = "impeeza/sys-patch"
    json.dump([release(sp, "v1.6.3.0", "2026-10-19T05:33:00Z",
                       "Thanks to @borntohonk for adding the am hbxfix for firmware 22.0.0"),
               release(sp, "v1.6.2.3", "2026-06-17T08:03:00Z",
                       "Merge pull request #38 from borntohonk/master\n\nerpt fix - latest ams only")],
              open(os.path.join(sim_notes, "syspatch.json"), "w"))
    # PlayGuard's own releases, as its release workflow writes their pages:
    # 1.0.0 runs (the simulated version), 1.1.0 is out.
    def playguard_notes(v, highlight, change):
        return (f"## [{v}](https://github.com/boreale-labs/PlayGuard/compare/v1.0.0...v{v}) \u00b7 2026-10-14\n\n"
                f"<p>\u2b07\ufe0f <a href=\"https://github.com/boreale-labs/PlayGuard/releases/download/v{v}/playguard.zip\">"
                "<b>Download playguard.zip</b></a> (2.4 MB)</p>\n\n<hr>\n\n### \U0001f31f Highlights\n\n"
                f"* \u23f0 **{highlight}**:  \n  Choose what the console does when the play-time limit is reached.\n\n"
                "<!-- console:hide -->\n> [!IMPORTANT]\n> Summary written automatically.\n<!-- /console -->\n"
                "<!-- console: Summary written automatically. -->\n\n<hr>\n\n"
                f"<details>\n<summary><b>Every change in {v}</b> (1 change)</summary>\n\n### \U0001f680 Features\n\n"
                f"* **play-timer:** {change} ([#134](https://github.com/boreale-labs/PlayGuard/issues/134)) "
                "([cc4b958](https://github.com/boreale-labs/PlayGuard/commit/cc4b958acba7017bb8b178c192d99a1448f66063))\n\n"
                "</details>\n\n## \U0001f4e6 Install\n\n1. **New install**: download `playguard.zip`.\n")
    pg = "boreale-labs/PlayGuard"
    json.dump([release(pg, "v1.1.0", "2026-10-14T22:31:37Z",
                       playguard_notes("1.1.0", "When time is up", "choose what the console does when the time is up")),
               release(pg, "v1.0.0", "2026-10-12T20:17:06Z",
                       playguard_notes("1.0.0", "Play-time limit", "the same every day or one per day"))],
              open(os.path.join(sim_notes, "playguard.json"), "w"))
    rows = [("22.0.0", "March 3, 2026"), ("22.1.0", "May 5, 2026"), ("22.5.0", "June 16, 2026"),
            ("23.0.0", "September 10, 2026"), ("23.0.1", "October 1, 2026")]
    open(os.path.join(sim_notes, "System_Versions.wiki"), "w").write(
        "{| class=\"wikitable\"\n|-\n! System version\n! Release date\n" +
        "".join(f"|-\n| [[{v}]]\n| {d} (UTC)\n" for v, d in rows) + "|}\n")
    pages = {
        "22.5.0": ("June 16, 2026", "no", "* General system stability improvements to enhance the user's experience.", "sdb"),
        "23.0.0": ("September 10, 2026", "yes",
                   "* Added \u201cSettings\u201d to Virtual Game Cards from the HOME Menu.\n"
                   "** You can review and edit which of your systems can use virtual game cards.\n"
                   "* General system stability improvements to enhance the user's experience.", "usb, pctl, ns"),
        "23.0.1": ("October 1, 2026", "<fill this in manually>",
                   "* Fixed an issue from system version 23.0.0 where software occasionally took a long time to start.", "sdb"),
    }
    for v, (d, flaws, log_text, sysmodules) in pages.items():
        open(os.path.join(sim_notes, v + ".wiki"), "w").write(
            f"The Switch {v} system update was released on {d} (UTC).\n\nSecurity flaws fixed: {flaws}.\n\n"
            "==Change-log==\n[https://en-americas-support.nintendo.com/ Official] ALL change-log:\n"
            f"{log_text}\n\n==System Titles==\n* The following titles were updated:\n** Sysmodules: {sysmodules}.\n")
    env.setdefault("PLAYGUARD_SIM_SYS_NOTES", sim_notes)
    env.setdefault("PLAYGUARD_SIM_SYS_LATEST", "1.12.1:6.5.4:23.0.1:1.6.3.0")
    # No PlayGuard update offered over the Console tab by the same check.
    env.setdefault("PLAYGUARD_SIM_LATEST", "offline")
    env.setdefault("PLAYGUARD_SIM_FW", "22.5.0")   # behind 23.0.0 and 23.0.1
    update_bin = os.path.join(run_dir, "playguard_data", "sd", "bootloader", "update.bin")
    os.makedirs(os.path.dirname(update_bin), exist_ok=True)
    open(update_bin, "wb").write(b"\0" * 0x40 + b"ICTC" + bytes([ord("0") + 6, ord("0") + 5, ord("0") + 3, 0]))
    # sys-patch 1.6.2.3 installed, its log.ini naming it (1.6.3.0 is out).
    sd = os.path.join(run_dir, "playguard_data", "sd")
    os.makedirs(os.path.join(sd, "atmosphere", "contents", "420000000000000B", "flags"), exist_ok=True)
    open(os.path.join(sd, "atmosphere", "contents", "420000000000000B", "exefs.nsp"), "wb").write(b"PFS0")
    open(os.path.join(sd, "atmosphere", "contents", "420000000000000B", "flags", "boot2.flag"), "wb").close()
    os.makedirs(os.path.join(sd, "config", "sys-patch"), exist_ok=True)
    open(os.path.join(sd, "config", "sys-patch", "log.ini"), "w").write(
        "[stats]\nversion=v1.6.2.3\nfw_version=22.5.0\nis_emummc=1\n")
    notes_cache = os.path.join(run_dir, "playguard_data", "cache", "sys_notes.json")
    if os.path.exists(notes_cache):
        os.remove(notes_cache)   # fetched in this run
    # Checking for updates at start-up (the daily check), not done yet today.
    os.makedirs(os.path.dirname(config_file), exist_ok=True)
    json.dump({"schema": 1, "update_daily": True}, open(config_file, "w"))
if AGENTLATEST:
    # The agent made the checks (check_versions=1) a moment ago: latest.conf
    # names newer ones than the simulated network would (which is cut off).
    # PlayGuard must show them and not check for itself.
    env["PLAYGUARD_SIM_SYS_LATEST"] = "offline"
    agent_dir = os.path.join(run_dir, "playguard_data", "sd", "config", "boreale")
    os.makedirs(agent_dir, exist_ok=True)
    open(os.path.join(agent_dir, "latest.conf"), "w").write(
        f"schema=1\nchecked={int(time.time())}\natmosphere=1.12.2\nhekate=6.5.5\nfirmware=23.0.1\nsyspatch=1.6.3.0\n"
        "integration=0.9.0\nclock_checked=0\nclock_network=0\nclock_user=0\nclock_server=\n")
if LATESTKEPT:
    # The last check's versions kept on the SD card a moment ago (cache/
    # sys_latest.json), the network cut: Console must show
    # them at once, with no press of Update, and PlayGuard must not check.
    env["PLAYGUARD_SIM_SYS_LATEST"] = "offline"
    kept_dir = os.path.join(run_dir, "playguard_data", "cache")
    os.makedirs(kept_dir, exist_ok=True)
    json.dump({"schema": 1, "checked": int(time.time()), "atmosphere": "1.12.2", "hekate": "6.5.5",
               "firmware": "23.5.0", "syspatch": "1.6.3.0"}, open(os.path.join(kept_dir, "sys_latest.json"), "w"))
if LOCK:
    # PIN › Protect PlayGuard with the PIN › To open PlayGuard: the lock screen comes
    # first, and the right PIN (the simulated PIN screen accepts) opens the
    # app in its place. And without the intro (Preferences): no intro hold.
    os.makedirs(os.path.dirname(config_file), exist_ok=True)
    json.dump({"schema": 1, "pin_lock": "open", "intro": False}, open(config_file, "w"))
if STARTCHILD_UNLOCKED:
    env.setdefault("PLAYGUARD_SIM_UNLOCKED", "1")
if STARTCHILD:
    # Preferences › Start on the child screen, with the PIN on to open
    # PlayGuard: the child screen comes first, in place of the lock screen.
    os.makedirs(os.path.dirname(config_file), exist_ok=True)
    json.dump({"schema": 1, "pin_lock": "open", "start_child": True, "intro": False}, open(config_file, "w"))
if LOADING:
    env["PLAYGUARD_SIM_HOLD_LOADING"] = "1"
if ROLLBACK:
    # A build installed in place whose last start never reached its first
    # screen, the build before it kept: the start-up screen offers it before
    # anything else, A asks for the PIN (refused first: nothing swapped),
    # takes it back and hbloader starts it. Then a start that is not after a
    # crash: nothing offered (see the end of the run).
    env.setdefault("PLAYGUARD_SIM_HBLOADER", "1")
    env["PLAYGUARD_SIM_BOOT_CHOICE"] = "a"
    sd_nro = os.path.join(run_dir, "playguard_data", "sd", "switch", "playguard", "playguard.nro")
    os.makedirs(os.path.dirname(sd_nro), exist_ok=True)
    open(sd_nro, "w").write("the build that crashes")
    open(sd_nro + ".previous", "w").write("the build before")
    data = os.path.join(run_dir, "playguard_data")
    json.dump({"label": "1.0.0 (0abc123)"}, open(os.path.join(data, "previous_build.json"), "w"))
    json.dump({"label": "PR #38", "starts": 1}, open(os.path.join(data, "boot_check.json"), "w"))
# Check for updates every day is on by default now; the scenarios keep the checks
# to the ones they ask for (a config file that says update_daily still wins).
env.setdefault("PLAYGUARD_SIM_NO_DAILY", "1")
log = open(os.path.join(OUT, "app.log"), "w")
def have(tool):
    return subprocess.run(["which", tool], capture_output=True).returncode == 0


# Line-buffered output, so app.log is complete at any moment (messages()).
cmd = (["stdbuf", "-oL", "-eL"] if have("stdbuf") else []) + [APP]
if have("dbus-run-session"):
    cmd = ["dbus-run-session", "--"] + cmd
if ROLLBACK:
    # First the PIN screen left with B: A on the start-up screen does not
    # go back, the build installed starts (its window), the two builds as
    # they are; its start counts again, so the run below is offered too.
    refused_log_file = os.path.join(OUT, "app-pin-refused.log")
    refused_env = dict(env, PLAYGUARD_SIM_FAIL="pin_entry")
    with open(refused_log_file, "w") as refused_log:
        # Its own process group, all of it ended (dbus-run-session's child
        # too), before the run below reads the same files.
        p = subprocess.Popen(cmd, cwd=run_dir, env=refused_env, stdout=refused_log, stderr=subprocess.STDOUT,
                             start_new_session=True)
        for _ in range(40):
            if p.poll() is not None or "start-up: loading screen drawn" in open(refused_log_file, errors="replace").read():
                break
            time.sleep(0.2)
        try:
            os.killpg(p.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        p.wait()
    text = open(refused_log_file, errors="replace").read()
    refused = None
    if "rollback: offered" not in text or "rollback: not gone back, the PIN not entered" not in text:
        refused = "the start-up screen did not ask for the PIN before going back"
    elif "next load: sdmc:" in text or open(sd_nro).read() != "the build that crashes":
        refused = "the two builds were swapped without the PIN"
    elif "start-up: loading screen drawn" not in text:
        refused = "the build installed did not start once the PIN was not entered"
    elif json.load(open(os.path.join(data, "boot_check.json"))).get("starts") != 2:
        refused = "the start after the PIN was not entered was not counted"
    if refused:
        print("SMOKE FAILED:", refused)
        print(text[-3000:])
        sys.exit(1)
# Today's "Settings have moved" card is for a config.json from before the
# key: the scenarios that seed one tell it already seen (their screenshots
# stay as they were), "moved" seeds one that did not, and a language to read it in.
if MOVED:
    os.makedirs(os.path.dirname(config_file), exist_ok=True)
    json.dump({"schema": 1, "language": os.environ.get("PLAYGUARD_SMOKE_LANGUAGE", "en-US")}, open(config_file, "w"))
elif os.path.exists(config_file):
    try:
        seeded = json.load(open(config_file))
        if isinstance(seeded, dict) and "screens_seen" not in seeded:
            seeded["screens_seen"] = 1
            json.dump(seeded, open(config_file, "w"))
    except ValueError:
        pass   # a damaged file on purpose: left as it is
# A session of its own: finish() stops the app with its wrappers (stopping
# only dbus-run-session would leave PlayGuard running).
proc = subprocess.Popen(cmd, cwd=run_dir, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)


def alive():
    return proc.poll() is None


# The pauses around a press (the longest: pause() ends them as soon as the
# screen has settled) and before a screenshot (all of it, shot()). Aurore's longest animation (a
# toast coming in) takes 300 ms, and a label starts scrolling after 1.5 s
# focused: a screenshot comes 0.9 s after the last press at most, every
# animation over, no label moving yet.
KEY_BEFORE = 0.35
KEY_AFTER = 0.1
SHOT_WAIT = 0.45


class _Keys:
    """Key presses through XTest (libXtst, which xdotool uses too): the press
    and its release go together, the release with XTest's delay, which the X
    server itself waits. Sent by xdotool with a sleep between them, a release
    could come late on a busy machine, and a key the app sees held 250 ms is
    repeated (Aurore's BUTTOM_REPEAT_TRIGGER): one Right moved the focus two
    tiles on."""

    def __init__(self):
        self.x11 = ctypes.CDLL(ctypes.util.find_library("X11") or "libX11.so.6")
        self.xtst = ctypes.CDLL(ctypes.util.find_library("Xtst") or "libXtst.so.6")
        self.x11.XOpenDisplay.restype = ctypes.c_void_p
        self.x11.XOpenDisplay.argtypes = [ctypes.c_char_p]
        self.x11.XStringToKeysym.restype = ctypes.c_ulong
        self.x11.XStringToKeysym.argtypes = [ctypes.c_char_p]
        self.x11.XKeysymToKeycode.restype = ctypes.c_ubyte
        self.x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
        self.x11.XSync.argtypes = [ctypes.c_void_p, ctypes.c_int]
        self.xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
        self.x11.XCloseDisplay.argtypes = [ctypes.c_void_p]
        self.display = self.x11.XOpenDisplay(env["DISPLAY"].encode())
        if not self.display:
            fail("cannot open the display " + env["DISPLAY"])
        # Closed before the script ends: a client still connected kept
        # xvfb-run's Xvfb alive for seconds, its display taken from the next
        # scenario's.
        atexit.register(self.close)

    def close(self):
        if self.display:
            self.x11.XCloseDisplay(self.display)
            self.display = None

    def press(self, name, hold):
        code = self.x11.XKeysymToKeycode(self.display, self.x11.XStringToKeysym(name.encode()))
        if not code:
            fail(f"no key {name!r}")
        self.xtst.XTestFakeKeyEvent(self.display, code, 1, 0)
        self.xtst.XTestFakeKeyEvent(self.display, code, 0, round(hold * 1000))
        self.x11.XSync(self.display, 0)   # back once the server has released it


_keys = None


def _settle():
    """The app's loop number and whether its screen has settled, or None (no
    file yet, a build without AURORE_DEV_TOOLS)."""
    try:
        with open(SETTLE) as f:
            loop, ok = f.read().split()
        return int(loop), ok == "1"
    except (OSError, ValueError):
        return None


def pause(most):
    """Waits for the screen to settle: a loop of the app's, begun after this
    call, with no animation, no task, the input free and nothing to redraw
    (Aurore's Application::isSettled()), `most` seconds at most, the fixed
    pause this used to be. A screen that never settles (a label scrolling
    after 1.5 s focused) gets that pause, no more; one that settles at once
    no longer waits it out."""
    end = time.time() + most
    first = _settle()
    if first is None:
        time.sleep(most)
        return
    while time.time() < end:
        now = _settle()
        if now and now[0] > first[0] + 1 and now[1]:
            return
        time.sleep(0.01)


def key(name, n=1, hold=0.02):
    """Presses `name` n times, each exactly once. A held Down / Up repeats
    (ScrollView scrolls a long text, then moves the focus again); with frames
    as slow as under software GL, even an 80 ms press could. So each press
    waits for the screen to settle (pause(), KEY_BEFORE at most: Aurore's
    animations last 300 ms at most, timed by the clock, not by the frames)
    and is released `hold` seconds later (20 ms by default), timed by the X
    server (_Keys) so a busy machine cannot hold it longer; then for the
    press to be taken in (pause(), KEY_AFTER at most)."""
    global _keys
    if _keys is None:
        _keys = _Keys()
    for _ in range(n):
        pause(KEY_BEFORE)
        _keys.press(name, hold)
        pause(KEY_AFTER)


def focused():
    """The words of the line that has the focus now (PLAYGUARD_SIM_FOCUS_LOG:
    Aurore's cadran/ui/focus_log.cpp), or None."""
    log.flush()
    last = None
    for l in open(os.path.join(OUT, "app.log"), errors="replace"):
        at = l.find("focus: ")
        if at >= 0:
            last = l[at + len("focus: "):].rstrip("\n")
    # A no-break space ("1\u00a0h") as a plain one, as the test writes it.
    return last.replace("\u00a0", " ") if last is not None else None


def go_to(label, direction="Down", most=25):
    """Presses `direction` until the line `label` has the focus (its words, in
    English), `most` times at most: a list or a sheet whose lines move keeps
    its tests right."""
    pause(KEY_BEFORE)          # the sheet just opened has its focus
    for _ in range(most):
        if focused() == label:
            return
        key(direction)
    if focused() != label:
        fail(f"no line {label!r} reached with {direction} (the focus on {focused()!r})")


def tap(x, y):
    """A touch at (x, y): the desktop build reads the left mouse button as one."""
    pause(KEY_BEFORE)
    subprocess.run(["xdotool", "mousemove", str(x), str(y), "mousedown", "1", "sleep", "0.05", "mouseup", "1"], env=env)
    pause(KEY_AFTER)


def screen(name):
    """A screenshot of the screen without the footer (its clock follows the
    host), as <out-dir>/name.png."""
    path = os.path.join(OUT, name + ".png")
    subprocess.run(IM + ["import", "-window", "root", "-crop", "1280x650+0+0", "+repage", path], env=env)
    return path


def key_to_end(name, most=50, hold=0.02):
    """Presses `name` until the screen stops changing (the end of the list:
    the focus and the scroll stay put), `most` times at most. A pixel counts
    as changed past 10 % (the focused tile's shade wavers by a few), as in
    tools/visual_check.py; a screen that never settles gets all `most`
    presses, as key() would."""
    before = screen("_before")
    for _ in range(most):
        key(name, hold=hold)
        now = screen("_now")
        changed = subprocess.run(IM + ["compare", "-fuzz", "10%", "-metric", "AE", before, now, "null:"],
                                 capture_output=True, text=True).stderr.split()
        os.replace(now, before)
        if changed[:1] == ["0"]:   # ImageMagick 7 adds " (0)"
            break
    os.remove(before)


def button_x():
    """Ⓧ: the desktop build reads it from the middle mouse button (the
    keyboard has none), clicked over the title, where nothing takes the focus."""
    pause(KEY_BEFORE)
    subprocess.run(["xdotool", "mousemove", "640", "40", "mousedown", "2", "sleep", "0.05", "mouseup", "2"], env=env)
    pause(KEY_AFTER)


def shot(name):
    # The old fixed pause before a screenshot, whatever pause() says: a view
    # drawing itself on the clock without asking for a frame (a fade in a
    # section's title) is out of Aurore's sight. The presses before it are
    # where the time is won.
    time.sleep(KEY_AFTER + SHOT_WAIT)
    subprocess.run(IM + ["import", "-window", "root", os.path.join(OUT, name + ".png")], env=env)
    if not alive():
        fail(f"app exited while showing {name}")


def messages():
    """What the app told the user so far: every toast (ui::notify) and every
    error dialog (ui::error), both logged."""
    log.flush()
    out = []
    for l in open(os.path.join(OUT, "app.log"), errors="replace"):
        for tag in ("toast: ", "error: "):
            if tag in l:
                out.append(l.split(tag, 1)[1].strip())
    return out


def removal_done(count):
    """A removal's dialog said every game went ("N games removed", its last
    state before it closes by itself, in place of a toast)."""
    log.flush()
    return any("removal: %d games removed" % count in l for l in open(os.path.join(OUT, "app.log"), errors="replace"))


def fail(msg):
    log.flush()
    print("SMOKE FAILED:", msg)
    print(open(os.path.join(OUT, "app.log")).read()[-3000:])
    sys.exit(1)


if ROLLBACK:
    # No window: PlayGuard ends at once, the previous build in place.
    try:
        proc.wait(20)
    except subprocess.TimeoutExpired:
        proc.kill()
        fail("still running: the previous build was not offered at start-up")
    log.flush()
    text = open(os.path.join(OUT, "app.log"), errors="replace").read()
    if "Its last start did not finish" not in text or "Go back to 1.0.0 (0abc123)" not in text:
        fail("the start-up screen did not offer the previous build")
    if "next load: sdmc:/switch/playguard/playguard.nro" not in text:
        fail("the previous build was not set as the next homebrew")
    if open(sd_nro).read() != "the build before" or open(sd_nro + ".previous").read() != "the build that crashes":
        fail("the two builds were not swapped")
    if os.path.exists(os.path.join(data, "boot_check.json")):
        fail("the start check was left behind")
    if json.load(open(os.path.join(data, "previous_build.json"))).get("label") != "1.0.0 (1a2b3c4)":
        fail("the build gone back from is not named as the previous one")

    # The next start (no start check left): nothing offered, it goes on to
    # its window, the two builds as they are.
    run_log_file = os.path.join(OUT, "app-again.log")
    with open(run_log_file, "w") as run_log:
        p = subprocess.Popen(cmd, cwd=run_dir, env=env, stdout=run_log, stderr=subprocess.STDOUT)
        for _ in range(40):
            if p.poll() is not None or "start-up: loading screen drawn" in open(run_log_file, errors="replace").read():
                break
            time.sleep(0.5)
        if p.poll() is None:
            p.kill()
        p.wait()
    text = open(run_log_file, errors="replace").read()
    if "start-up: loading screen drawn" not in text:
        fail("the start after going back did not reach its loading screen")
    if "rollback: offered" in text or "next load: sdmc:" in text:
        fail("the previous build was offered at a start that was not after a crash")
    if open(sd_nro).read() != "the build before" or open(sd_nro + ".previous").read() != "the build that crashes":
        fail("a start that was not after a crash swapped the two builds")
    print("desktop smoke test passed:", OUT)
    sys.exit(0)


for _ in range(60):
    if subprocess.run(["xdotool", "search", "--name", "PlayGuard"], env=env, capture_output=True).returncode == 0:
        break
    if not alive():
        fail("app exited during start-up")
    time.sleep(0.5)
else:
    fail("no window after 30 s")
# The window exists before its first frame: wait until the screen is drawn
# (not all black), else the first screenshot can catch an empty window on a
# slow runner. Then a moment more for the first screen to settle.
probe = os.path.join(OUT, "_first_frame.png")
for _ in range(40):
    subprocess.run(IM + ["import", "-window", "root", probe], env=env)
    mean = subprocess.run(IM + ["convert", probe, "-format", "%[fx:mean]", "info:"], capture_output=True, text=True).stdout
    if mean and float(mean) > 0.05:
        break
    if not alive():
        fail("app exited during start-up")
    time.sleep(0.5)
else:
    fail("the window stayed black for 20 s")
os.remove(probe)


def logged(text):
    log.flush()
    return any(text in l for l in open(os.path.join(OUT, "app.log"), errors="replace"))


def wait_until(what, check, timeout=10):
    """Waits for check() to be true, `timeout` seconds at most: for what an
    action does after its screen closed (a dialog's button runs when the
    dialog's closing animation ends)."""
    end = time.time() + timeout
    while time.time() < end:
        if check():
            return
        if not alive():
            fail(f"app exited while waiting for {what}")
        time.sleep(0.05)
    fail(f"no {what} after {timeout} s")


# What is drawn first is the loading screen: wait for the screen after it
# (or, holding it, for its last step).
started = "start-up: held on the loading screen" if LOADING else "start-up: first screen ready"
for _ in range(60):
    if logged(started):
        break
    if not alive():
        fail("app exited during start-up")
    time.sleep(0.5)
else:
    fail("no first screen after the loading screen in 30 s")
time.sleep(2)
if not SCENARIO or GAMES:
    # The start-up check of the installed games: the bell counts them.
    for _ in range(40):
        if logged("games: start-up check done"):
            break
        time.sleep(0.25)
    else:
        fail("the installed games were not checked at start-up")
# The intro (Preferences, on by default): the loading screen stays INTRO_US. The
# app logs its length ("start-up: intro, N ms at least"); the checks read it
# there, so the duration lives in one place (LoadingActivity::INTRO_US).
def log_lines():
    log.flush()
    return list(open(os.path.join(OUT, "app.log"), errors="replace"))


def intro_ms():
    """The intro's length the app logged, in ms, or None when it logged none."""
    for l in log_lines():
        m = re.search(r"start-up: intro, (\d+) ms at least", l)
        if m:
            return int(m.group(1))
    return None


intro = intro_ms()
if (LOCK or STARTCHILD) and intro is not None:
    fail("the intro was shown with \"intro\": false in config.json")
if not (LOCK or STARTCHILD) and intro is None:
    fail("no intro at start-up")
if not LOADING and not LOCK and not STARTCHILD:
    ready = [l for l in log_lines() if "start-up: first screen ready after" in l]
    m = re.search(r"after (\d+) ms", ready[0]) if ready else None
    if not m or int(m.group(1)) < intro:
        fail("the first screen came before the end of the intro: " + (ready[0].strip() if ready else "no line"))

tabs = ["dashboard", "play_timer", "activity", "restrictions", "security", "history", "console", "boreale", "preferences", "about"]


def steps(a, b):
    """Sidebar presses from tab `a` down to tab `b` (negative: up)."""
    return tabs.index(b) - tabs.index(a)


def finish(check=None):
    """Stops the app, then runs `check` (on its complete log)."""
    import signal
    try:
        os.killpg(proc.pid, signal.SIGTERM)
        proc.wait(5)
    except subprocess.TimeoutExpired:
        os.killpg(proc.pid, signal.SIGKILL)
    except ProcessLookupError:
        pass
    if check:
        check()
    contact_sheet()
    print("desktop smoke test passed:", OUT)
    sys.exit(0)


def contact_sheet():
    """Every screen of the run on one image, contact-sheet.png, each under its
    name: a whole scenario can be looked over at a glance (CI keeps it with
    the screenshots). Not a screen: tools/visual_check.py only reads the
    names of the references."""
    shots = sorted(p for p in glob.glob(os.path.join(OUT, "*.png")) if not p.endswith("contact-sheet.png"))
    if not shots:
        return
    subprocess.run(IM + ["montage", "-label", "%t", "-background", "#1f1f1f", "-fill", "white",
                         "-tile", "4x", "-geometry", "320x180+6+6"] + shots + [os.path.join(OUT, "contact-sheet.png")],
                   env=env, capture_output=True)


if GATE:
    shot("01_gate")            # a release supports the firmware: its cell has the focus
    key("Down")                # Continue in read-only mode
    key("Return")
    shot("02_read_only")       # title "PlayGuard" and the read-only icon
    key("Down")                # Play timer: the read-only note, no limit editors
    key("Right")
    shot("03_play_timer_read_only")
    key("Left")
    # About: seven presses of Y on Version (its first cell) turn the developer mode on.
    key("Down", steps("play_timer", "about"))
    key("Right")
    key("y", 7)
    shot("04_dev_enabled")
    # The developer tools have their own entry in About, Developer:
    # press like a hand.
    key("Left")
    key("Right")
    key_to_end("Down", hold=0.15) # its last line: the funding QR codes
    key("Up", 2)               # past Credits: Developer
    shot("04b_about_help_dev")  # Help, then Developer (only with developer mode)
    key("Return")
    shot("05_dev_top")         # the modes, the system, the reports
    key_to_end("Down", hold=0.15) # down to its last cell
    shot("05_dev_tools")
    # Run the migrations again (its last cell), two of the four chosen: a
    # diagnostic report saved in the logs/ layout before its subfolders, left
    # there while PlayGuard runs, goes to logs/reports/ (then away: the
    # cleanup below counts its files).
    old_report = os.path.join(logs_dir, "20261009_141203.txt")
    with open(old_report, "w") as f:
        f.write("smoke test\n")
    key("Return")
    shot("05b_migrations")     # a line per migration, all checked, then "Run the 4 chosen"
    key("Return")              # the data folder unchecked: the list again, on it
    shot("05c_migrations_two") # "Run the 3 chosen"
    key("Down", 2)             # the system's folder unchecked too
    key("Return")
    key("Down")                # the shared icons too
    key("Return")
    key("Up", 3)               # the data folder checked again
    key("Return")
    key("Down", 4)             # Run the 2 chosen (the data folder and the logs' subfolders)
    key("Return")
    shot("05d_migrations_confirm")   # the migrations chosen, Run
    key("Right")               # Run
    key("Return")
    shot("05e_migrations_done")
    key("Return")              # OK
    moved_report = os.path.join(logs_dir, "reports", "report_20261009_141203.txt")
    if os.path.exists(old_report) or not os.path.exists(moved_report):
        fail("Run the migrations again did not move " + old_report)
    os.remove(moved_report)
    log.flush()
    if "dev tools: migrations run again: 2 step(s), 1 entries moved" not in open(os.path.join(OUT, "app.log"), errors="replace").read():
        fail("no migrations line in the log; messages: " + repr(messages()))
    # Turning a developer switch off asks first; B keeps it on (the end of
    # the scenario checks developer mode was saved on).
    key("Up", 14)              # past the firmware cells, the measures, the cleanup cells, the reports' ones and Install another build: Read-only mode
    key("Return")
    shot("06a_read_only_off")  # untested firmware: the "own risk" warning
    key("Escape")
    key("Up")                  # Developer mode
    key("Return")
    shot("06b_dev_mode_off")
    key("Escape")
    key("Down", 2)             # Read-only: Show the diagnostic report
    key("Return")
    shot("06_dev_report")
    key("Escape")
    time.sleep(0.6)            # the Developer screen back, its focus restored
    key("Down", 9)             # the two cleanup cells, the measures (five), Install another build, Console self-test
    key("Return")
    time.sleep(1)
    shot("06_self_test")       # the console, the forwarders, the homebrew menu: each checked; the report written
    self_test = os.path.join(run_dir, "playguard_data", "self-test.md")
    if not os.path.exists(self_test) or not open(self_test).read().startswith("## PlayGuard console self-test"):
        fail("the self-test's report was not written in " + self_test)
    key("Return")              # OK
    key("Down")                # Compare the play-timer block: none saved yet
    key("Return")
    shot("06_dev_block")
    key("Right")               # Save the reference (read-only mode only writes to the SD card)
    key("Return")
    # A dialog's button runs once the dialog has gone (Aurore's Dialog::dismiss
    # calls it when its closing animation ends), which the press's pause()
    # does not wait for: under slow frames the file was not there yet. Wait for
    # the reference itself, not for a fixed time.
    wait_until("the play-timer block reference", lambda: os.path.exists(block_ref), 10)
    time.sleep(4.5)            # its toast gone: the next screens are references
    # The cleanup tools, just above the report (read-only mode allows them:
    # nothing on the console changes): a confirmation, then a result screen.
    # The log files go but the upload links and the block reference just saved;
    # the cache's files go, its folder stays.
    key("Up", 8)               # the self-test, the build, the measures (five; boreale-kit's order): Delete the log files
    key("Return")
    shot("06c_clear_logs")     # how many files, what goes, what stays; Delete in red
    key("Right")               # Delete
    key("Return")
    shot("06d_clear_logs_done")
    key("Return")              # OK
    if any(os.path.exists(p) for p in old_logs):
        fail("Delete the log files left " + repr([p for p in old_logs if os.path.exists(p)]))
    if not os.path.exists(uploads) or not os.path.exists(block_ref):
        fail("Delete the log files removed an upload link or the block reference")
    key("Up")                  # Clear the cache
    key("Return")
    shot("06e_clear_cache")
    key("Right")               # Delete
    key("Return")
    shot("06f_clear_cache_done")
    key("Return")              # OK
    if os.path.exists(stale_cache) or not os.path.isdir(cache_dir):
        fail("Clear the cache left " + stale_cache + " or removed the folder")
    log.flush()
    app_log = open(os.path.join(OUT, "app.log"), errors="replace").read()
    if "cleanup (clear cache)" not in app_log or "cleanup (clear logs)" not in app_log:
        fail("no cleanup line in the log; messages: " + repr(messages()))
    key("Down", 11)            # the log files, the measures, Install another build, the self-test, the block, the firmware screen: Forget the firmware choice
    key("Return")
    shot("06g_forget")
    key("Right")               # Forget
    key("Return")
    if not any("firmware choice will be asked again" in m for m in messages()):
        fail("Forget the firmware choice did not say so; messages: " + repr(messages()))
    key("Up")                  # Show the firmware screen again
    key("Return")
    shot("07_gate_again")
    key("Return")              # Update (it has the focus): how? (none chosen yet)
    shot("07b_update_method")  # In PlayGuard first, recommended
    key("Down")                # Automatic (sphaira, else the App Store)
    key("Return")
    shot("08_open_store")      # open sphaira?
    key("Right")               # Open sphaira: PlayGuard hands over to hbloader and quits
    key("Return")
    for _ in range(20):
        if not alive():
            break
        time.sleep(0.5)
    else:
        fail("still running after handing over to sphaira")
    log.flush()
    if "next load: sdmc:/switch/sphaira/sphaira.nro" not in open(os.path.join(OUT, "app.log"), errors="replace").read():
        fail("sphaira was not set as the next homebrew")
    try:
        cfg = json.load(open(config_file))
    except (OSError, ValueError) as e:
        fail(f"no config saved: {e}")
    if cfg.get("dev_mode") is not True:
        fail("developer mode was not saved")
    if cfg.get("fw_gate_choice"):
        fail("a firmware choice was remembered without the box ticked")
    finish()
if DEVBUILD:
    # About: seven presses of Y on Version turn the developer mode on.
    key("Down", steps("dashboard", "about"))
    key("Right")
    key("y", 7)
    key("Left")
    key("Right")
    key_to_end("Down", hold=0.15) # its last line: the funding QR codes
    key("Up", 2)               # past Credits: Developer
    key("Return")
    key_to_end("Down", hold=0.15) # down to its last cell (Run the migrations again)
    key("Up", 4)               # the firmware cells (Forget, the block comparison, the self-test), up to Install another build
    key("Return")              # signed out, the releases and "Sign in"
    time.sleep(1)              # once fetched (the simulated GitHub takes 0.6 s an answer)
    shot("01_dev_builds_signed_out")
    key("Down", 2)             # past the two releases, to Sign in to GitHub
    key("Return")
    shot("02_github_code")     # the code and its QR code (the simulated GitHub approves at once)
    time.sleep(4)
    if not os.path.exists(token_file):
        fail("no GitHub token saved in " + token_file)
    shot("03_dev_builds")      # the same screen filled: the tabs, the release, how old the list is
    key("Up")                  # the tabs
    key("Right")               # main
    key("Return")
    shot("03a_dev_builds_main")   # main's commits: their subjects, kind of change, scope, pull request, checks
    key("Up")
    key("Left")                # back to the releases' tab, as the rest of the run expects
    key("Return")
    cache_file = os.path.join(run_dir, "playguard_data", "cache", "dev_builds.json")
    if not os.path.exists(cache_file) or len(json.load(open(cache_file))["builds"]) != 5:
        fail("the list was not kept in " + cache_file)
    def fetches():
        log.flush()
        return open(os.path.join(OUT, "app.log"), errors="replace").read().count("dev builds: fetching the list")
    fetched = fetches()
    key("Escape")              # closed, then opened again: the list kept is shown at once
    key("Return")              # on the release's tab, its build focused
    key("Up")                  # the tabs
    key("Right", 2)            # Pull requests (the keyboard has no L / R)
    key("Return")
    shot("03b_dev_builds_kept")  # the pull requests' tab, by number
    key("Return")              # A on that tab, shown: the other order
    key("Return")              # and back
    if messages()[-2:] != ["newest build first", "by number"]:
        fail("A on the pull requests' tab did not sort them: %s" % messages()[-2:])
    if fetches() != fetched:
        fail("a list fetched a moment ago was fetched again")
    key("Down")                # the pull request
    button_x()                 # Refresh
    shot("03c_dev_builds_loading")   # the bar over the list kept, while it is fetched again (2.4 s)
    time.sleep(3)
    if fetches() != fetched + 1:
        fail("X did not fetch the list again")
    key("Down")                # back to the controller after the mouse (nothing below the pull request)
    key("Return")              # the pull request, still focused (the screen updated in place)
    shot("04_dev_build_details")   # its date, checks, size, description, and Install
    key("Down", 3)             # below the buttons: the description, half a screen a press
    shot("04b_dev_build_description")   # GitHub's Markdown: headings, lists, tasks, an alert, code, a table
    key("Up", 3)               # back up to the buttons
    key("Left")                # Install
    key("Return")              # Install (focused)
    time.sleep(0.7)
    shot("05_dev_build_downloading")   # the progress bar and Cancel (the simulated download takes 4 s)
    key("Escape")              # B: cancelled; the download stops, nothing is replaced
    time.sleep(2.5)
    if not alive():
        fail("cancelling the download ended the app")
    if "Download cancelled." not in messages():
        fail("no word that the download was cancelled")
    if open(installed_nro, "rb").read() != b"the build before":
        fail("a cancelled download replaced " + installed_nro)
    key("Return")              # Install again (still focused on the build's page)
    for _ in range(20):
        if not alive():
            break
        time.sleep(0.5)
    else:
        fail("still running after installing the build")
    log.flush()
    if "next load: sdmc:" not in open(os.path.join(OUT, "app.log"), errors="replace").read():
        fail("the new build was not set as the next homebrew")
    if open(installed_nro, "rb").read() != pr_content:
        fail("the pull request's build did not replace " + installed_nro)
    # The build replaced is kept, its start checked (action/rollback_flow).
    if not os.path.exists(installed_nro + ".previous") or open(installed_nro + ".previous", "rb").read() != b"the build before":
        fail("the build replaced was not kept as " + installed_nro + ".previous")
    check = os.path.join(run_dir, "playguard_data", "boot_check.json")
    if not os.path.exists(check) or json.load(open(check)).get("starts") != 0:
        fail("the next start of the build installed is not checked")
    for leftover in (".old", ".new", ".new.zip", ".new.zip.part", ".new.zip.part.json"):
        if os.path.exists(installed_nro + leftover):
            fail("a %s file was left next to %s" % (leftover, installed_nro))
    finish()
if UPDATE:
    for _ in range(20):
        if logged("update: offering 1.1.0"):
            break
        time.sleep(0.5)
    else:
        fail("no update screen at start-up")
    shot("01_update_offer")    # 1.1.0, its date and notes; Update focused
    key("Down", 2)             # Later
    key("Return")
    shot("02_update_later")    # 1 day, 1 week, 30 days
    go_to("1 week")
    key("Return")
    time.sleep(1)
    cfg = json.load(open(config_file))
    # The simulated console date is 2026-10-08.
    if cfg.get("update_snooze_version") != "1.1.0" or cfg.get("update_snooze_until") != "2026-10-15":
        fail("Later › 1 week was not saved: " + repr({k: v for k, v in cfg.items() if k.startswith("update")}))
    # About › Check for updates shows it again, postponed or not.
    key("Down", steps("dashboard", "about"))
    key("Right")
    key("Down")                # Check for updates
    key("Return")
    time.sleep(2)
    if sum("update: offering 1.1.0" in l for l in open(os.path.join(OUT, "app.log"), errors="replace")) < 2:
        fail("Check for updates did not show the update screen")
    key("Return")              # Update: how? (none chosen yet)
    shot("03_update_method")   # In PlayGuard (recommended) first
    key("Return")              # In PlayGuard
    shot("04_update_confirm")  # downloads, checks, replaces, restarts
    key("Right")               # Update
    key("Return")
    for _ in range(20):
        if not alive():
            break
        time.sleep(0.5)
    else:
        fail("still running after updating in place")
    log.flush()
    if "next load: sdmc:/switch/playguard/playguard.nro" not in open(os.path.join(OUT, "app.log"), errors="replace").read():
        fail("the new version was not set as the next homebrew")
    if open(installed_nro, "rb").read() != release_content:
        fail("the release did not replace " + installed_nro)
    if json.load(open(config_file)).get("update_via") != "inplace":
        fail("the way to update was not saved")
    finish()
if ERRORS:
    shot("01_limit_reached")   # Today: today's limit reached
    key("Down")                # Play timer: the state line says the limit is reached
    key("Right")               # the line marked to do (Network clock)
    key("Up", 12)              # to the top: the profile chip
    key("Right")               # Same limit every day
    key("Return")
    shot("02_picker")          # the days differ: "Custom…" is selected
    key("Up")                  # No play (0 min)
    key("Return")
    shot("03_gate")            # the change needs the temporary unlock
    key("Right")               # Unlock and apply
    key("Return")
    shot("04_unlock_failed")   # a dialog, not a toast
    key("Return")              # OK
    key("Left", 2)             # the profile chip, then the sidebar
    key("Right")               # back into Play timer, on the profile chip
    go_to("Network clock", most=40)   # Play timer › Reliability
    key("Return")              # its own screen
    shot("05_clock_autosync_off")
    # No time server answers: measuring offers the console clock instead,
    # behind the same confirmation as a measured time.
    history_file = os.path.join(nand_dir, "history.json")
    def clock_entries():
        try:
            return [e for e in json.load(open(history_file)).get("entries", []) if e.get("kind") == "clock"]
        except (OSError, ValueError):
            return []
    clock_before = len(clock_entries())
    key("Down", 4)             # past Region, Server, Enter a server name: Measure
    key("Return")
    time.sleep(1)
    shot("06_clock_offline")   # the result's dialog: "No server answered", the console clock offered
    key("Right")               # Use the console clock
    key("Return")
    shot("07_clock_copy_confirm")
    key("Right")               # Set the clock
    key("Return")
    shot("08_clock_copied")
    key("Return")              # OK

    def told_unlock_failed():
        if not any(t.startswith("Could not unlock parental controls") for t in messages()):
            fail("no 'could not unlock' dialog; messages: " + repr(messages()))
        if len(clock_entries()) != clock_before + 1:
            fail("the network clock was not set to the console clock (no history entry)")
    finish(told_unlock_failed)
if SYNC:
    BASE = f"boreale/{SYNC_ID}"
    MOD = f"{BASE}/playguard"   # PlayGuard's module; the device's topics are under BASE

    def mqtt_get(topic, timeout=3):
        """The retained message on `topic`, or None."""
        r = subprocess.run(["mosquitto_sub", "-h", "127.0.0.1", "-p", str(mqtt_port), "-t", topic, "-C", "1",
                            "-W", str(timeout)], capture_output=True, text=True)
        return r.stdout.rstrip("\n") if r.returncode == 0 and r.stdout.strip() else None

    def mqtt_pub(topic, payload, retain=True):
        subprocess.run(["mosquitto_pub", "-h", "127.0.0.1", "-p", str(mqtt_port), "-t", topic, "-m", payload]
                       + (["-r"] if retain else []), check=True)

    def wait_for(what, check, timeout=30, running=True):
        end = time.time() + timeout
        while time.time() < end:
            value = check()
            if value:
                return value
            if running and not alive():
                fail(f"app exited while waiting for {what}")
            time.sleep(0.5)
        fail(f"no {what} after {timeout} s")

    def watch(topic, name):
        """Every message on `topic` from now on, one per line, in OUT/<name>."""
        path = os.path.join(OUT, name)
        p = subprocess.Popen(["mosquitto_sub", "-h", "127.0.0.1", "-p", str(mqtt_port), "-v", "-t", topic],
                             stdout=open(path, "w"), stderr=subprocess.STDOUT)
        atexit.register(p.terminate)
        time.sleep(0.5)
        return lambda: [l for l in open(path, errors="replace").read().splitlines() if l.strip()]

    def doc(topic):
        text = mqtt_get(topic)
        try:
            return json.loads(text) if text else None
        except ValueError:
            fail(f"{topic} is not JSON: {text[:200]}")

    wait_for("availability online", lambda: mqtt_get(f"{BASE}/availability") == "online")
    caps = wait_for("the capabilities", lambda: doc(f"{BASE}/capabilities"))
    # Every homebrew's shared bell, PlayGuard's own in it (written at start-up).
    shared = wait_for("the shared bell on the broker",
                      lambda: (d := doc(f"{BASE}/notices")) and any(h.get("module") == "playguard" for h in d.get("homebrews", [])) and d)
    if shared.get("schema") != 1 or "todo" not in shared or "error" not in shared:
        fail(f"the shared bell's document: {shared}")
    if caps.get("platform") != "switch" or caps.get("modules", {}).get("playguard", {}).get("schema") != 1:
        fail(f"capabilities: {caps}")
    # The tree an earlier version left (seeded before PlayGuard started), cleared.
    for topic in OLD_TREE:
        wait_for(f"{topic} cleared", lambda topic=topic: mqtt_get(topic, 1) is None, 20)
    # Then written again as schema 3, without legacy_prefix: nothing of the
    # old left in sync.conf.
    wait_for("sync.conf written as schema 3, without legacy_prefix",
             lambda: "schema=3\n" in open(sync_conf).read() and "legacy_prefix" not in open(sync_conf).read()
             and "\nhost=" not in open(sync_conf).read(), 10)
    if f"\nport={mqtt_port}\n" not in open(link_conf).read():
        fail("link.conf does not hold the broker's settings")
    wait_for("PlayGuard in the Boréale homebrews' registry",
             lambda: os.path.exists(app_conf) and "name=PlayGuard\n" in open(app_conf).read(), 10)
    bell = wait_for("PlayGuard's bell for the other Boréale homebrews",
                    lambda: os.path.exists(bell_file) and json.load(open(bell_file)), 10)
    if bell.get("schema") != 1 or bell.get("module") != "playguard" or not isinstance(bell.get("notices"), list):
        fail(f"the shared bell's file: {bell}")
    # The version the client spoke, as Mosquitto logs it: "as pg-<id>-app (p5, …"
    # (its own numbering: p2 is 3.1.1, p5 is 5.0).
    level = "p2" if MQTT311 else "p5"
    broker_log = open(os.path.join(OUT, "mosquitto.log"), errors="replace").read()
    if f"as pg-{SYNC_ID}-app ({level}," not in broker_log:
        fail(f"the client did not connect with {level}: {broker_log[-600:]}")
    discovery = wait_for("discovery", lambda: doc(f"homeassistant/device/boreale_{SYNC_ID}/config"))
    if "playguard_limit_mon" not in discovery.get("cmps", {}) or discovery["dev"]["name"] != "Smoke":
        fail("the discovery lacks the timer entities or the console's name")
    # The device is the console as Nintendo names it (the simulated OLED).
    dev = discovery["dev"]
    if dev.get("mf") != "Nintendo" or dev.get("mdl_id") != "HEG-001" or "OLED" not in dev.get("mdl", ""):
        fail(f"unexpected device: {dev}")
    state = wait_for("state", lambda: doc(f"{MOD}/state"))
    # PlayGuard publishing: it is what the console is doing.
    if state.get("activity_today", {}).get("now") != "playguard":
        fail(f"the state's now: {state.get('activity_today')}")
    if state.get("source") != "app" or state.get("local_date") != "2026-10-08":
        fail(f"unexpected state: {json.dumps(state)[:300]}")
    wait_for("today's activity", lambda: doc(f"{MOD}/activity"))
    wait_for("names", lambda: doc(f"{MOD}/names"))
    # The console itself (the simulated OLED on Wi-Fi), its entities in the
    # discovery; the serial number only with publish_serial (sync-311).
    system = wait_for("the system document", lambda: doc(f"{BASE}/system"))
    hw, power = system.get("hardware", {}), system.get("power", {})
    # sync-311 leaves the network unpublished: null, its entities removed.
    want_ssid = None if MQTT311 else "Maison"
    if MQTT311 and discovery["cmps"].get("playguard_ip_address") != {"p": "sensor"}:
        fail(f"the network's entities are still offered: {discovery['cmps'].get('playguard_ip_address')}")
    if state.get("link", {}).get("publishes", {}).get("network") is not (not MQTT311):
        fail(f"the state does not say what is published: {state.get('link')}")
    if hw.get("model") != "oled" or power.get("battery_pct") != 87 or system.get("network", {}).get("ssid") != want_ssid \
            or (system.get("storage", {}).get("sd") or {}).get("free_mb") is None \
            or not system.get("versions", {}).get("firmware") or not system.get("boot_ts"):
        fail(f"unexpected system document: {json.dumps(system)[:400]}")
    want_serial = "XAW10000000001" if MQTT311 else None
    if hw.get("serial") != want_serial:
        fail(f"the serial number is {hw.get('serial')!r}, not {want_serial!r}")
    if "/system" not in discovery["cmps"].get("playguard_battery", {}).get("stat_t", ""):
        fail("the discovery lacks the console's own entities")
    games = wait_for("the games document", lambda: doc(f"{MOD}/games"))
    if not games.get("games") or games.get("total_min") is None:
        fail(f"unexpected games document: {json.dumps(games)[:400]}")

    def icons():
        """The retained icons: topic -> bytes (a cleared one is not there)."""
        r = subprocess.run(["mosquitto_sub", "-h", "127.0.0.1", "-p", str(mqtt_port), "-t", f"{BASE}/icon/+",
                            "-F", "%t %l", "-W", "2"], capture_output=True, text=True)
        return {t: int(n) for t, n in (l.split() for l in r.stdout.splitlines() if l.strip())}

    # Every game installed or played: its icon, the control data's JPEG,
    # retained, over a connection of their own; icons.txt says what was sent.
    shown = wait_for("the games' icons", icons, 30)
    first = sorted(shown)[0]
    icon = subprocess.run(["mosquitto_sub", "-h", "127.0.0.1", "-p", str(mqtt_port), "-t", first, "-C", "1", "-N",
                           "-W", "3"], capture_output=True).stdout
    # (the control data's JPEG on a console; the simulator's made-up games have PNG ones)
    if not icon.startswith((b"\xff\xd8", b"\x89PNG")) or len(shown) > 512 or first.rsplit("/", 1)[1] != first.rsplit("/", 1)[1].upper():
        fail(f"unexpected icons: {shown}, {first}: {icon[:8]!r}")
    if f"as pg-{SYNC_ID}-icons" not in open(os.path.join(OUT, "mosquitto.log"), errors="replace").read():
        fail("the icons did not come over their own connection")
    # Only games go to the broker: the homebrews played this week
    # (PLAYGUARD_SIM_HOMEBREW) by neither their ID nor their name, their time
    # as one total (homebrew_min), which the totals still count.
    homebrew_ids = ("050537E2542E2000", "052EB87E6426D000")
    week = wait_for("the week", lambda: doc(f"{MOD}/week"))
    if week.get("homebrew_min") != [0, 0, 0, 0, 20, 10, 0]:
        fail(f"the week's homebrew time: {week.get('homebrew_min')}")
    days = {}
    for d in week.get("days", [])[:-1]:
        days[d] = wait_for(f"the finished day {d}", lambda d=d: doc(f"{MOD}/activity/{d}"))
    two_days_ago = days[week["days"][4]]
    if two_days_ago.get("homebrew_min") != 20 or \
            two_days_ago.get("total_s") != sum(a["s"] for a in two_days_ago["per_app"]) + two_days_ago.get("homebrew_s", -1):
        fail(f"a finished day's homebrew time: {json.dumps(two_days_ago)[:300]}")
    games_doc = doc(f"{MOD}/games")
    if games_doc.get("homebrew_min") != 340 or "forwarders" not in games_doc or not isinstance(games_doc.get("homebrews"), int):
        fail(f"the games document's homebrews: {json.dumps(games_doc)[:300]}")
    for topic in ("names", "games", "week", "activity", "state") + tuple(f"activity/{d}" for d in days):
        text = mqtt_get(f"{MOD}/{topic}") or ""
        if any(h in text.upper() for h in homebrew_ids) or "sphaira" in text:
            fail(f"a homebrew on {topic}: {text[:300]}")
    # Sky Kingdom: installed, never played.
    wait_for("an installed game's icon", lambda: f"{BASE}/icon/0100A1B2C3D4A000" in icons(), 30)
    if any(t.endswith(h) for t in icons() for h in homebrew_ids):
        fail("a homebrew's icon on the broker")
    wait_for("icons.txt", lambda: os.path.exists(icons_txt) and first.rsplit("/", 1)[1] in open(icons_txt).read(), 10)

    events = watch(f"{MOD}/event", "events.txt")
    discoveries = watch(f"homeassistant/device/boreale_{SYNC_ID}/config", "discoveries.txt")

    # A limit order: applied, answered, cleared, and the state follows.
    mqtt_pub(f"{MOD}/limit_uniform/set", "90")
    wait_for("the order's event", lambda: any('"command_applied"' in e and '"limit_uniform"' in e for e in events()))
    wait_for("the order cleared", lambda: mqtt_get(f"{MOD}/limit_uniform/set", 1) is None)
    wait_for("the new limits in the state",
             lambda: (doc(f"{MOD}/state") or {}).get("timer", {}).get("limits_min") == [90] * 7)
    # Out of range: refused with the reason, cleared too.
    mqtt_pub(f"{MOD}/limit_mon/set", "5000")
    wait_for("the refusal", lambda: any('"command_rejected"' in e and '"out_of_range"' in e for e in events()))
    wait_for("the refused order cleared", lambda: mqtt_get(f"{MOD}/limit_mon/set", 1) is None)
    # Home Assistant restarted: the discovery again.
    before = len(discoveries())
    mqtt_pub("homeassistant/status", "online", retain=False)
    wait_for("the discovery again", lambda: len(discoveries()) > before)

    shot("01_overview")        # Today after the remote change (1 h 30 every day)
    key("Down", steps("dashboard", "boreale"))
    key("Right")               # Remote access, the Boréale tab's first line
    shot("02_boreale_tab")
    key("Return")
    shot("03_remote_access")   # the link online
    # The broker's settings are boreale-kit's screen (link.conf): the same host and port
    # the link runs on, and back to Remote access.
    go_to("Broker settings")
    key("Return")
    pause(KEY_BEFORE)          # the kit's screen opened: its first row has the focus
    if focused() != "Connect to the broker":
        fail(f"the broker's settings did not open (the focus on {focused()!r})")
    shot("03_broker")
    key("Escape")
    # Home Assistant › Connect to Home Assistant: the two QR codes (Marketplace, add the console).
    go_to("Connect to Home Assistant")
    key("Return")
    wait_for("the Home Assistant links", lambda: logged("sync: Home Assistant integration links shown"), 10)
    shot("04_ha_links")
    key("Escape")
    # Boréale agent: both checks on without agent.conf; the clock check turned
    # off is saved (the time server with it), then on again. The section sits above Home Assistant's.
    agent_conf = os.path.join(run_dir, "playguard_data", "sd", "config", "boreale", "agent.conf")

    def agent_conf_text():
        return open(agent_conf).read() if os.path.exists(agent_conf) else ""
    go_to("Compare the clock with a time server once a day", "Up")
    shot("04_agent_checks")
    key("Return")
    wait_for("agent.conf: the clock check off", lambda: "check_clock=0\n" in agent_conf_text()
             and "check_versions=1\n" in agent_conf_text() and "ntp_server=pool.ntp.org\n" in agent_conf_text(), 10)
    shot("04_agent_clock_off")
    key("Return")
    wait_for("agent.conf: the clock check on again", lambda: "check_clock=1\n" in agent_conf_text(), 10)
    go_to("Time server", "Down")
    shot("04_agent_time_server")   # the server and the note under the section
    # The same picker as the Clock tab (region, then server); the choice is PlayGuard's
    # own setting (config.json) and the agent's copy follows it.
    key("Return")
    pause(KEY_BEFORE)
    shot("04_agent_server_region")
    go_to("Europe", "Down")
    key("Return")
    pause(KEY_BEFORE)
    shot("04_agent_server_list")
    go_to("fr.pool.ntp.org", "Down")
    key("Return")
    wait_for("agent.conf: the server PlayGuard uses", lambda: "ntp_server=fr.pool.ntp.org\n" in agent_conf_text(), 10)
    go_to("Time server", "Down")
    shot("04_agent_server_chosen")
    go_to("Connect to Home Assistant", "Down")
    # The integration says which version runs (retained): kept on the SD card,
    # its newer release found, and the same cell opens what changed since.
    mqtt_pub(f"{BASE}/integration", json.dumps({"schema": 1, "version": "0.1.0", "homeassistant": "2026.10.1"}))
    wait_for("the integration's newer release", lambda: logged("ha integration: 0.1.0 installed, 0.2.0 available"), 20)
    wait_for("the integration's document kept", lambda: os.path.exists(integration_json), 10)
    time.sleep(1.5)            # the cell's refresh (every second): "0.1.0 · 0.2.0 available"
    shot("05_ha_cell")
    key("Return")
    wait_for("the integration's update screen", lambda: logged("ha integration: update screen ("), 10)
    if logged("ha integration: update screen (0 lines"):
        fail("the update screen has no changes")
    shot("06_ha_update")
    key("Escape")
    # Journal: its own screen (not a dialog), the lines of the link's log. Its
    # times are the clock's, so the screen is not one of the references.
    go_to("Log", "Up")
    key("Return")
    wait_for("the journal screen", lambda: logged("journal: "), 10)
    if logged("journal: 0 of 0 lines"):
        fail("the journal has no line")
    time.sleep(0.5)
    shot("08_journal")
    key("Escape")
    # The integration removed: the document cleared, so is the file.
    mqtt_pub(f"{BASE}/integration", "")
    wait_for("the integration's document removed", lambda: not os.path.exists(integration_json), 10)
    # What is published: the games turned off, their document goes from the
    # broker and their entities from the discovery.
    # (its own screen, "Published data", opened from Remote access's line)
    go_to("Published data")
    shot("07_published_line")   # the line and its count on Remote access
    key("Return")
    pause(KEY_BEFORE)
    shot("07_published")
    go_to("Publish the games (the list, each one's play time)")
    key("Return")
    wait_for("publish_games saved off", lambda: "publish_games=0" in open(sync_conf).read(), 10)
    wait_for("the games document cleared", lambda: mqtt_get(f"{MOD}/games", 1) is None, 20)
    wait_for("the games' entities removed", lambda: (doc(f"homeassistant/device/boreale_{SYNC_ID}/config") or {})
             .get("cmps", {}).get("playguard_games_installed") == {"p": "sensor"}, 20)
    # The icons turned off: each one cleared from the broker.
    go_to("Publish the games' icons (installed and played)")
    key("Return")
    wait_for("publish_icons saved off", lambda: "publish_icons=0" in open(sync_conf).read(), 10)
    wait_for("the icons cleared", lambda: not icons(), 20)
    key("Escape")

    def checked():
        try:
            entries = json.load(open(os.path.join(nand_dir, "history.json"))).get("entries", [])
        except (OSError, ValueError) as e:
            fail(f"no history written: {e}")
        if not any(e.get("kind") == "limits" and e.get("source") == "remote" for e in entries):
            fail("the remote change is not in the change history")
        if not any(m.startswith("Remote order done:") for m in messages()):
            fail("no toast for the remote order; messages: " + repr(messages()))
        wait_for("availability offline at exit", lambda: mqtt_get(f"{BASE}/availability") == "offline", 15, False)
    finish(checked)
def wait_log(what, text, timeout=30):
    end = time.time() + timeout
    while time.time() < end:
        if logged(text):
            return
        if not alive():
            fail(f"app exited while waiting for {what}")
        time.sleep(0.5)
    fail(f"no {what} after {timeout} s (no '{text}' in the log)")


if AGENT_UPDATE:
    wait_log("the old agent's refusal", "sim agent: Hello -> refused (old agent)")
    time.sleep(3)              # the offer comes 2.5 s after the main screen
    shot("01_offer")           # the agent on the SD card is not the one PlayGuard carries
    key("Right")               # Update (Later has the focus)
    key("Return")
    end_step = "rolled_back" if AGENT_ROLLBACK else "done"
    wait_log("the end of the update", f"agent update: {end_step}", 40)
    shot("02_after")
    nsp = open(os.path.join(AGENT_DIR, "exefs.nsp"), "rb").read()
    if nsp != (OLD_NSP if AGENT_ROLLBACK else NEW_NSP):
        fail(f"unexpected agent on the SD card after the update: {nsp!r}")
    if os.path.exists(os.path.join(AGENT_DIR, "exefs.nsp.bak")):
        fail("the backup was left behind")
    if AGENT_ROLLBACK:
        wait_log("the old agent running again", "agent update: restart ok")
        if not any("did not start" in m for m in messages()):
            fail("no dialog for the update undone; messages: " + repr(messages()))
    else:
        if "version=9.9.9" not in open(os.path.join(AGENT_DIR, "version.txt")).read():
            fail("version.txt is not the new agent's")
        wait_log("the new agent's session", "sim agent: Hello -> accepted")

    def recorded():
        try:
            entries = json.load(open(os.path.join(nand_dir, "history.json"))).get("entries", [])
        except (OSError, ValueError) as e:
            fail(f"no history written: {e}")
        details = [e.get("detail", "") for e in entries if e.get("kind") == "module"]
        want = "update undone" if AGENT_ROLLBACK else "updated"
        if not any(want in d for d in details):
            fail(f"no '{want}' module entry in the history: {details}")
    finish(recorded)
if AGENT:
    wait_log("the agent's session", "sim agent: Hello -> accepted")
    wait_log("the state pushed", "sim agent: push 2 (")
    wait_log("today's activity pushed", "sim agent: push 3 (")
    wait_log("the names pushed", "sim agent: push 4 (")
    wait_log("the order answered", "sim agent: order 1 -> applied")
    if logged("sync: remote link started"):
        fail("PlayGuard started a session of its own next to the agent")
    if os.path.exists(agent_events):
        fail("the agent's events were not taken: " + agent_events)

    shot("01_overview")        # Today after the order (1 h 30 every day)
    key("Down", steps("dashboard", "boreale"))
    key("Right")               # Remote access, the Boréale tab's first line
    key("Return")
    shot("02_remote_access")   # online, through the agent
    # Quit the way a user does (B twice on the sidebar): the session must end.
    key("Escape")
    key("Left")
    key("Escape", 2)
    for _ in range(20):
        if not alive():
            break
        time.sleep(0.5)
    else:
        fail("still running after B twice on the sidebar")

    def checked():
        try:
            entries = json.load(open(os.path.join(nand_dir, "history.json"))).get("entries", [])
        except (OSError, ValueError) as e:
            fail(f"no history written: {e}")
        if not any(e.get("kind") == "limits" and e.get("when") == "2026-10-08 12:00" and e.get("after", [0, 0])[1] == 45
                   for e in entries):
            fail(f"the agent's change is not in the history with its time: {entries}")
        if not any(e.get("kind") == "limits" and e.get("source") == "remote" and e.get("after") == [90] * 7
                   for e in entries):
            fail(f"the order handed over by the agent is not in the history: {entries}")
        if not logged("sim agent: session closed"):
            fail("the session on the agent was not closed at exit")
    finish(checked)
if MODULES:
    key("Down", steps("dashboard", "security"))
    key("Right")
    go_to("Recovery module", most=40)   # Locked out?, the tab's last line
    shot("01_security_end")
    key("Return")                # opens the recovery module's screen, State focused
    shot("02_modules")           # not installed; Install has the focus next
    key("Down")                  # Install
    key("Return")
    shot("03_install")
    key("Right")                 # Install (Cancel has the focus)
    key("Return")
    time.sleep(1)
    shot("04_installed")
    for f in ("exefs.nsp", "flags/boot2.flag", "toolbox.json", "version.txt"):
        if not os.path.exists(os.path.join(RESCUE_DIR, f)):
            fail("not installed: no " + f)
    if "version=9.8.7" not in open(os.path.join(RESCUE_DIR, "version.txt")).read():
        fail("version.txt is not the bundle's")
    key("Up")                    # State
    key("Down")                  # Start at boot (Install is gone)
    key("Return")
    time.sleep(1)
    if os.path.exists(os.path.join(RESCUE_DIR, "flags", "boot2.flag")):
        fail("boot2.flag still there after turning Start at boot off")
    key("Down")                  # Remove
    key("Return")
    shot("05_remove")
    key("Right")                 # Remove (Cancel has the focus)
    key("Return")
    time.sleep(1)
    shot("06_removed")
    if os.path.exists(RESCUE_DIR):
        fail("the module's folder is still there after Remove")
    key("Escape")                # back on Security's tab
    key("Left")                  # the sidebar
    key("Down", steps("security", "boreale"))
    key("Right")                 # Remote access
    key("Down")                  # the recovery module, first of the Optional modules
    time.sleep(0.5)
    shot("07_overview")          # each module's state, on the Boréale tab
    key("Right")                 # the agent, the tile beside it
    key("Return")                # Ⓐ opens boreale-kit's screen for it
    time.sleep(0.5)
    shot("08_agent")             # its state, Install (the app carries no copy here: the screen says so)
    key("Escape")                # back on the Boréale tab, the agent's tile
    key("Left")                  # the recovery module
    key("Return")                # Ⓐ opens that module's screen
    time.sleep(0.5)
    shot("09_rescue_screen")

    def recorded():
        try:
            entries = json.load(open(os.path.join(nand_dir, "history.json"))).get("entries", [])
        except (OSError, ValueError) as e:
            fail(f"no history written: {e}")
        kinds = [e.get("kind") for e in entries]
        if kinds.count("module") != 3:
            fail(f"expected 3 module entries in the history, got {kinds}")
    finish(recorded)
def main_opened():
    log.flush()
    return any("main screen opened" in l for l in open(os.path.join(OUT, "app.log"), errors="replace"))


if FORWARDERS:
    # Console › Forwarders: the one another app made (its details), PlayGuard
    # itself put on the HOME menu in one press, a homebrew of /switch from the
    # list (named as its .nro names itself) and protected with the PIN, then
    # both deleted; each change in
    # forwarders.json (PlayGuard's own) and in the change history.
    made_file = os.path.join(nand_dir, "forwarders.json")
    history_file = os.path.join(nand_dir, "history.json")
    def made():
        try:
            return [(e.get("id"), e.get("name")) for e in json.load(open(made_file)).get("forwarders", [])]
        except (OSError, ValueError):
            return []
    def protected():
        try:
            return [(e.get("name"), e.get("gate")) for e in json.load(open(made_file)).get("forwarders", []) if e.get("pin")]
        except (OSError, ValueError):
            return []
    def recorded(kind):
        try:
            return [e.get("detail", "") for e in json.load(open(history_file)).get("entries", []) if e.get("kind") == kind]
        except (OSError, ValueError):
            return []
    self_id = "050537e2542e2000"   # forwarder_id() of sdmc:/switch/playguard/playguard.nro
    key("Down", steps("dashboard", "security"))
    key("Right")
    go_to("Forwarders", most=40)   # Security › Forwarders, after the homebrew menu's lock
    shot("00_security")
    key("Return")
    shot("01_forwarders")      # Save Keeper (another app's), PlayGuard to add, no signature patches
    key("Return")              # Save Keeper: Details or Delete
    shot("02_actions_elsewhere")
    key("Return")              # Details
    shot("03_details_elsewhere")
    tap(640, 160)              # above the sheet: a touch outside it closes it
    key("Right")               # after a touch, a first press only shows the focus again
    if focused() != "Save Keeper":
        fail("a touch outside the details did not close them: the focus on " + repr(focused()))
    key("Down")                # PlayGuard, to add
    key("Return")
    shot("04_patches_first")   # no signature patches here: it would not start yet; Add it anyway, Cancel
    key("Return")              # Add it anyway
    shot("04_add_self")        # the confirmation, with its .nro
    key("Right")               # Add
    key("Return")
    time.sleep(3)              # the toast gone
    if made() != [(self_id, "PlayGuard")]:
        fail("PlayGuard's forwarder was not remembered: " + repr(made()))
    if recorded("add_forwarder") != ["PlayGuard (" + self_id + ")"]:
        fail("the forwarder added is not in the change history: " + repr(recorded("add_forwarder")))
    shot("05_self_added")      # PlayGuard on the HOME menu with its icon, the focus on it
    key("Down", 3)             # Save Keeper, PlayGuard's line, Another homebrew
    key("Return")
    shot("06_pick")            # the made-up homebrew of /switch, PlayGuard's own among them
    key("Down", 5)             # Star Atlas, after sphaira
    key("Return")
    key("Return")              # Add it anyway (no signature patches here, as for PlayGuard's)
    shot("07_name")            # its name from its .nro, to change or keep
    key("Return")              # kept
    shot("08_confirm")         # what the HOME menu will show: its icon, name and publisher
    key("Right")               # Add
    key("Return")
    time.sleep(3)
    if [n for _, n in made()] != ["PlayGuard", "Star Atlas"]:
        fail("Star Atlas's forwarder was not remembered: " + repr(made()))
    shot("09_two")             # by group: PlayGuard, Star Atlas (without the PIN), Save Keeper (another app's)
    key("Down")                # Star Atlas
    key("Return")
    shot("10_actions")         # the sheet: its icon; Details, Rename, Change the publisher, Change the icon; Ask for the PIN (off); Install again, Delete
    def version_of_made(name):
        try:
            return [e.get("version", "") for e in json.load(open(made_file)).get("forwarders", []) if e.get("name") == name]
        except (OSError, ValueError):
            return []
    go_to("Change the version")
    key("Return")
    shot("10a_version")        # the prompt, with the version its .nro gives
    key("BackSpace", 16)
    key("9")
    key("period")
    key("9")
    key("Return")
    time.sleep(3)
    if version_of_made("Star Atlas") != ["9.9"]:
        fail("Star Atlas's own version was not remembered: " + repr(version_of_made("Star Atlas")))
    key("Return")
    key("Return")              # Details
    shot("10b_version_set")    # its details say 9.9
    key("Escape")
    key("Return")
    go_to("Use the .nro's own name, publisher and version")
    key("Return")
    time.sleep(3)
    if version_of_made("Star Atlas") != [""]:
        fail("Star Atlas's own version was not given back: " + repr(version_of_made("Star Atlas")))
    shot("10c_own_texts")      # back to what its .nro says
    key("Return")
    go_to("Ask for the PIN")   # its switch, off
    key("Return")
    shot("11_pin_confirm")     # what it asks, and the homebrew menu still starting it
    key("Right")               # Protect with the PIN
    key("Return")
    time.sleep(3)
    if protected() != [("Star Atlas", "sdmc:/switch/playguard/playguard.nro")]:
        fail("Star Atlas was not protected with the PIN: " + repr(protected()))
    if len(recorded("protect_forwarder")) != 1 or [n for _, n in made()] != ["PlayGuard", "Star Atlas"]:
        fail("the protection is not in the change history: " + repr(recorded("protect_forwarder")))
    shot("12_protected")       # Star Atlas: On the HOME menu · PIN, the focus on it
    key("Return")
    go_to("Delete")
    key("Return")
    key("Right")               # Delete, in the confirmation
    key("Return")
    time.sleep(3)
    if [n for _, n in made()] != ["PlayGuard"] or len(recorded("remove_forwarder")) != 1:
        fail("Star Atlas's forwarder was not deleted: " + repr(made()) + " " + repr(recorded("remove_forwarder")))
    key("Down")                # Save Keeper
    key("Return")
    go_to("Delete")
    key("Return")
    key("Right")
    key("Return")
    time.sleep(3)
    if len(recorded("remove_forwarder")) != 2 or made() != [(self_id, "PlayGuard")]:
        fail("the other app's forwarder was not deleted: " + repr(recorded("remove_forwarder")))
    shot("13_left")            # PlayGuard alone
    finish()
if HBMENU:
    # Console › Forwarders › Lock the homebrew menu: refused with no way back,
    # then PlayGuard's forwarder and sphaira's (protected with the PIN, free
    # hours on the weekend) made, Star Atlas left unprotected and protected
    # on the way to the lock, the check, unlocked.
    made_file = os.path.join(nand_dir, "forwarders.json")
    history_file = os.path.join(nand_dir, "history.json")
    rules_file = os.path.join(run_dir, "playguard_data", "gate_rules.txt")
    def recorded(kind):
        try:
            return [e for e in json.load(open(history_file)).get("entries", []) if e.get("kind") == kind]
        except (OSError, ValueError):
            return []
    def override():
        try:
            return open(sd_override).read()
        except OSError:
            return ""
    def pinned(flag="pin"):
        return [e.get("name") for e in json.load(open(made_file)).get("forwarders", []) if e.get(flag)]
    restored = recorded("hbmenu_restored")
    if len(restored) != 1 or restored[0].get("detail") != "Atmosphère 1.9.4 → 1.9.5" or \
            os.path.exists(os.path.join(run_dir, "playguard_data", "hbmenu_lock_report.txt")):
        fail("the sysmodule's report was not taken: " + repr(restored))
    refused = recorded("gate_refused")   # the evening's three in one entry
    if len(refused) != 1 or refused[0].get("detail") != "sphaira · 3 times (21:03, 21:04, 21:05)" or \
            refused[0].get("when") != "2026-10-07 21:03":
        fail("the gate's log was not taken: " + repr(refused))
    if len(recorded("hbmenu_lock_removed")) != 1 or os.path.exists(hbmenu_state):
        fail("the lock taken away outside PlayGuard was not told")
    key("Down", steps("dashboard", "security"))
    key("Right")
    go_to("Forwarders", most=40)   # Security › Forwarders, after the homebrew menu's lock
    key("Return")
    key("Down", 4)             # PlayGuard's line, Another homebrew, Install them all again, Lock the homebrew menu
    key("Return")
    shot("01_not_ready")       # the steps: PlayGuard's forwarder next, then a protected menu, then started once
    if override():
        fail("the homebrew menu was locked without a way back: " + repr(override()))
    key("Return")              # Next step: PlayGuard on the HOME menu
    key("Right")               # Add
    key("Return")
    time.sleep(3)              # the steps again, a protected menu next
    key("Return")              # Next step: sphaira, found in /switch, made protected
    key("Return")              # its name kept
    shot("01_preview")         # sphaira as the HOME menu will show it, the PIN it asks
    key("Right")               # Add
    key("Return")
    time.sleep(3)
    if pinned() != ["sphaira"]:
        fail("sphaira was not made protected with the PIN: " + repr(pinned()))
    shot("01_steps")           # the steps again: sphaira to start once from the HOME menu
    key("Escape")              # later
    key("Up", 5)               # Install them all again, Another homebrew, PlayGuard's line, Save Keeper, sphaira
    key("Return")              # sphaira's actions
    go_to("Hours without the PIN")
    key("Return")
    go_to("Saturday and Sunday")
    key("Return")
    key("Return")              # from 09:00
    key("Return")              # until 20:00
    time.sleep(3)
    # In the forwarder, made again (its gate's argv): the SD card's rules file is gone.
    sphaira = [e for e in json.load(open(made_file)).get("forwarders", []) if e.get("name") == "sphaira"]
    if not sphaira or sphaira[0].get("free") != {"days": 65, "from": 540, "to": 1200} or \
            not sphaira[0].get("carried") or os.path.exists(rules_file) or len(recorded("gate_hours")) != 1:
        fail("sphaira's free hours were not set: " + repr(sphaira))
    shot("02_hours")           # sphaira: On the HOME menu · PIN, not asked Sat–Sun 09:00–20:00
    key("Down", 5)             # Save Keeper, PlayGuard's line, Another homebrew, Install them all again, Lock
    key("Return")              # the steps: sphaira never started from the HOME menu
    if override():
        fail("the homebrew menu was locked before sphaira was seen working: " + repr(override()))
    key("Return")              # Next step: how
    key("Return")              # OK
    # sphaira started from the HOME menu, the PIN entered at its gate: the
    # gate's log, read on the way to the lock.
    open(os.path.join(run_dir, "playguard_data", "gate_log.txt"), "w").write(
        "2026-10-07 18:00\tpin\tsdmc:/switch/sphaira/sphaira.nro\n")
    key("Up", 2)               # Install them all again, Another homebrew
    key("Return")
    key("Down", 5)             # Star Atlas, after sphaira
    key("Return")
    key("Return")
    key("Right")
    key("Return")
    time.sleep(3)
    key("Down", 7)             # sphaira, Star Atlas, Save Keeper, PlayGuard's line, Another homebrew, Install them all again, Lock
    key("Return")
    shot("03_unprotected")     # Star Atlas not protected: protect them all first, or lock as it is
    key("Return")              # Protect them all, then lock
    key("Right")               # Protect, in its confirmation
    key("Return")
    time.sleep(3)
    time.sleep(3)              # the toast of the protection gone
    shot("04_confirm")         # the checks, Save Keeper still open, the way back from a computer
    key("Right")               # Lock
    key("Return")              # a press is not enough
    time.sleep(1)
    if override():
        fail("the homebrew menu was locked without A held: " + repr(override()))
    key("Return", hold=2.6)    # held 2 s
    time.sleep(3)
    shot("04_rescue")          # the rescue sheet: a computer, the rescue module, the help's QR code
    key("Return")              # OK
    if "<svg" not in open(os.path.join(run_dir, "playguard_data", "rescue.html")).read():
        fail("the rescue sheet's page to print was not written")
    if sorted(pinned()) != ["Star Atlas", "sphaira"]:
        fail("Star Atlas was not protected on the way to the lock: " + repr(pinned()))
    if pinned("verified") != ["sphaira"]:
        fail("sphaira was not seen working through its gate: " + repr(pinned("verified")))
    text = override()
    if "; >>> PlayGuard: the homebrew menu is locked" not in text or "override_any_app=false" not in text:
        fail("override_config.ini is not locked: " + repr(text))
    if not os.path.exists(hbmenu_state) or len(recorded("lock_hbmenu")) != 1:
        fail("the lock's state file or its history entry is missing")
    key("Down", 5)             # Protect every forwarder, Pause after refused PINs, Opening screen, Tries this week, Check the homebrew menu
    key("Return")
    shot("05_check")           # the album and R closed, the ways back, the module
    key("Return")              # OK
    key("Up")                  # Tries this week
    key("Return")
    shot("08_week")            # sphaira: refused 3 times on the 7th, opened once
    key("Return")              # OK
    key("Up", 10)              # Opening screen, Pause after refused PINs, Protect every forwarder, Lock, Install them all again, Another homebrew, PlayGuard's line, Save Keeper, Star Atlas, sphaira
    key("Return")
    go_to("Delete")
    key("Return")              # refused: the last way back through a menu
    shot("06_guard")
    key("Return")              # OK
    if "sphaira" not in pinned():
        fail("sphaira, the last way back, was deleted while locked: " + repr(pinned()))
    key("Down", 6)             # Star Atlas, Save Keeper, PlayGuard's line, Another homebrew, Install them all again, Lock
    key("Return")              # unlocked at once (the PIN asked)
    time.sleep(3)
    text = override()
    if "the homebrew menu is locked" in text or "override_any_app=true" not in text or "010000000000100D" not in text:
        fail("override_config.ini is not unlocked: " + repr(text))
    if os.path.exists(hbmenu_state) or len(recorded("unlock_hbmenu")) != 1:
        fail("the state file stayed, or the unlock is not in the history")
    shot("07_unlocked")
    key("Down", 5)             # Protect every forwarder, Pause after refused PINs, Opening screen, Tries this week, Check the homebrew menu
    key("Return")
    shot("09_check_open")      # not locked, said first; the album and R open; Lock offered; the module of PlayGuard 1.2.0
    finish()
if HOMEBREW:
    # A pause lifted, hours it never opens, the pause's rule, an icon from the
    # album, the rescue sheet's page to print: each in the gate's files,
    # forwarders.json and the change history.
    made_file = os.path.join(nand_dir, "forwarders.json")
    history_file = os.path.join(nand_dir, "history.json")
    def recorded(kind):
        try:
            return [e for e in json.load(open(history_file)).get("entries", []) if e.get("kind") == kind]
        except (OSError, ValueError):
            return []
    def data(name):
        try:
            return open(os.path.join(data_dir, name)).read()
        except OSError:
            return ""
    key("Down", steps("dashboard", "security"))
    key("Right")
    go_to("Forwarders", most=40)   # Security › Forwarders, after the homebrew menu's lock
    key("Return")
    shot("01_in_use")          # the card, the groups, the badges, sphaira paused
    key("Down")                # sphaira
    key("Return")
    shot("02_actions")         # the sheet: this forwarder, its protection (Lift the pause until …, the hours set), Install and delete
    go_to("Lift the pause")
    key("Return")
    time.sleep(3)
    if "sphaira" in data("gate_pause.txt") or len(recorded("gate_pause_lifted")) != 1:
        fail("sphaira's pause was not lifted: " + repr(data("gate_pause.txt")))
    key("Return")              # sphaira's actions again
    go_to("Hours it never opens")
    key("Return")
    go_to("Every day")
    key("Return")
    key("Return")              # from 21:00
    key("Return")              # until 07:00
    time.sleep(3)
    def made(name):
        found = [e for e in json.load(open(made_file)).get("forwarders", []) if e.get("name") == name]
        return found[0] if found else {}
    # In the forwarder (it carries its rules): not in the SD card's file.
    if made("sphaira").get("closed") != {"days": 127, "from": 1260, "to": 420} or data("gate_closed.txt") or \
            len(recorded("gate_closed_hours")) != 1:
        fail("sphaira's closed hours were not set: " + repr(made("sphaira")))
    key("Return")              # sphaira's actions again
    go_to("Hours without the PIN")
    key("Return")
    go_to("Monday to Friday, and the weekend apart")
    key("Return")
    key("Return")              # Monday to Friday: from 16:00
    key("Return")              # until 19:00
    key("Return")              # the weekend: from 09:00
    key("Return")              # until 20:00
    time.sleep(3)
    if made("sphaira").get("free") != {"days": 62, "from": 960, "to": 1140} or \
            made("sphaira").get("free2") != {"days": 65, "from": 540, "to": 1200}:
        fail("sphaira's two spans were not set: " + repr(made("sphaira")))
    key("Return")              # sphaira's actions again
    go_to("Closed once today's play time is used up")   # its switch, off
    key("Return")
    time.sleep(3)
    if not made("sphaira").get("limit") or len(recorded("gate_limit_set")) != 1:
        fail("sphaira's limit was not set: " + repr(made("sphaira")))
    time.sleep(3)              # the toast gone
    shot("05_rules")           # sphaira: its rules as icons: the PIN (key), hours without it (open lock), closed hours (stop), the day's time (timer)
    key("Down", 8)             # Star Atlas, Save Keeper, PlayGuard's line, Another homebrew, Install them all again, Lock, Protect every forwarder, Pause after refused PINs
    key("Return")
    shot("03_pause")           # never, 3 tries, 5 tries (the default), 5 tries for an hour, 10 tries
    go_to("5 refused in a row: a pause of 1 h")
    key("Return")
    time.sleep(3)
    if not data("gate_pause.txt").startswith("rule\t5\t60\n") or len(recorded("gate_pause")) != 1:
        fail("the pause's rule was not written: " + repr(data("gate_pause.txt")))
    key("Down")                # Opening screen: 2 s, the default, without its file
    key("Return")
    shot("03_wait")            # off, 1 s, 2 s (the default, checked), 3 s, 5 s
    go_to("3 s")
    key("Return")
    time.sleep(1)
    if data("gate_wait.txt") != "3000\n":
        fail("the opening screen's time was not written: " + repr(data("gate_wait.txt")))
    key("Up", 8)               # Pause after refused PINs, Protect every forwarder, Lock, Install them all again, Another homebrew, PlayGuard's line, Save Keeper, Star Atlas
    key("Return")
    go_to("Change the icon")
    key("Return")
    time.sleep(2)              # the screenshots read and drawn
    shot("04_icon")            # a grid: its .nro's own (checked, in focus), PlayGuard's icons, then the album's screenshots newest first; now and after
    key("x")                   # the keyboard's X: to the album's newest screenshot
    key("Right")               # today 09:12:00, Star Kart Racers (another the same minute: its seconds)
    time.sleep(1)
    key("e")                   # the keyboard's R: its square a quarter to the right
    time.sleep(1)
    shot("04_icon_moved")      # the cell and the "after" moved along the screenshot
    key("Return")
    time.sleep(3)
    made = [e for e in json.load(open(made_file)).get("forwarders", []) if e.get("name") == "Star Atlas"]
    today = time.strftime("%Y/%m/%d/%Y%m%d", time.gmtime(int(env["PLAYGUARD_SIM_NOW"])))
    if [(e.get("icon"), e.get("icon_x")) for e in made] != [
            ("sdmc:/Nintendo/Album/" + today + "09120000-57B4628D2267231D57E0FC1078C0596D.jpg", 75)]:
        fail("Star Atlas's icon from the album was not kept, its square moved: " + repr(made))
    key("Return")              # Star Atlas's sheet again
    go_to("Change the icon")
    key("Return")
    time.sleep(2)
    shot("04_icon_in_use")     # the screenshot in use checked, in focus, its square where it was left
    key("y")                   # the keyboard's Y: its .nro's own again
    time.sleep(3)
    made = [e for e in json.load(open(made_file)).get("forwarders", []) if e.get("name") == "Star Atlas"]
    if [e.get("icon") for e in made] != [None]:
        fail("Star Atlas's own icon was not put back: " + repr(made))
    key("Return")              # Star Atlas's sheet again
    go_to("Change the icon")
    key("Return")
    time.sleep(2)
    key("Right")               # PlayGuard's first icon (its name suggests none: Emulators)
    key("Return")
    time.sleep(3)
    made = [e for e in json.load(open(made_file)).get("forwarders", []) if e.get("name") == "Star Atlas"]
    if [(e.get("icon"), e.get("icon_x")) for e in made] != [("lib:emulation", None)]:
        fail("Star Atlas's icon from PlayGuard's library was not kept: " + repr(made))
    key("Return")              # Star Atlas's sheet again
    go_to("Change the icon")
    key("Return")
    time.sleep(2)
    key("y")                   # its .nro's own again, for the rest
    time.sleep(3)
    made = [e for e in json.load(open(made_file)).get("forwarders", []) if e.get("name") == "Star Atlas"]
    if [e.get("icon") for e in made] != [None]:
        fail("Star Atlas's own icon was not put back after PlayGuard's: " + repr(made))
    key("Return")              # Star Atlas's sheet again
    go_to("Change the icon")
    key("Return")
    time.sleep(2)
    key("x", 2)                # the keyboard's X: to the album, then to the SD card's pictures
    time.sleep(2)              # the pictures read and drawn
    shot("04_icon_files")      # the third part: the two pictures of config/playguard/icons, two files left out said; the "after" cropped from the middle
    key("e")                   # its square a quarter to the right
    time.sleep(1)
    key("Return")              # "Dawn over the hills", the first by name
    time.sleep(3)
    made = [e for e in json.load(open(made_file)).get("forwarders", []) if e.get("name") == "Star Atlas"]
    if [(e.get("icon"), e.get("icon_x")) for e in made] != [("sdmc:/config/playguard/icons/Dawn over the hills.jpg", 75)]:
        fail("Star Atlas's icon from the SD card's pictures was not kept: " + repr(made))
    key("Return")              # Star Atlas's sheet again
    go_to("Change the icon")
    key("Return")
    time.sleep(2)
    shot("04_icon_files_in_use")   # the picture in use checked, in focus, its square where it was left
    key("y")                   # its .nro's own again, for the rest
    time.sleep(3)
    made = [e for e in json.load(open(made_file)).get("forwarders", []) if e.get("name") == "Star Atlas"]
    if [e.get("icon") for e in made] != [None]:
        fail("Star Atlas's own icon was not put back after the SD card's picture: " + repr(made))
    key("Down", 10)            # Save Keeper, PlayGuard's line, Another homebrew, Install them all again, Lock, Protect every forwarder, Pause after refused PINs, Opening screen, Tries this week, Check
    key("Return")
    key("Left")                # Rescue sheet
    key("Return")
    time.sleep(2)
    shot("05_rescue")          # the sheet, its page to print on the SD card
    page = data("rescue.html")
    if "<svg" not in page or "override_config.ini" not in page:
        fail("the rescue sheet's page was not written: " + repr(page[:200]))
    key("Return")              # OK
    finish()
if LIBRARY:
    def listed():
        log.flush()
        return [l.split("games list: ", 1)[1].strip()
                for l in open(os.path.join(OUT, "app.log"), errors="replace") if "games list: " in l]
    key("Down", steps("dashboard", "activity"))
    key("Right")               # Every account, the first chip
    go_to("All games")
    key("Return")
    shot("01_games")           # the covers, the first one's figures on top
    if not listed() or not listed()[-1].startswith("50 of ") or not listed()[-1].endswith("(grid)"):
        fail("All games did not open on its first 50 games as covers: " + repr(listed()))
    key("Down", 8)             # the ninth row: the 49th and 50th covers, then "Show every game"
    key("Right", 2)
    shot("02_show_every_game")
    key("Return")
    shot("03_every_game")      # the first cover added, selected
    total = listed()[-1].split(" of ")[1].split()[0]
    if listed()[-1] != f"{total} of {total} games (grid)":
        fail("\"Show every game\" did not list them all: " + repr(listed()))
    key("y")                   # the list instead, on the same game
    shot("04_list")
    if listed()[-1] != f"{total} of {total} games (list)":
        fail("Y did not switch to the list: " + repr(listed()))
    finish()
if MOVED:
    shot("01_moved")           # the teal card above the ring: the four settings, where they are now
    key("Right")               # out of the sidebar, onto the card, the first line to focus
    shot("01b_moved_focused")
    key("Return")              # Ⓐ on the card: dismissed for good
    shot("02_dismissed")
    try:
        seen = json.load(open(config_file)).get("screens_seen")
    except (OSError, ValueError) as e:
        fail(f"no config.json written: {e}")
    if seen != 1:
        fail(f"screens_seen is {seen!r} after the card was dismissed, not 1")
    finish()
if OUTSIDE:
    def log_text():
        log.flush()
        return open(os.path.join(OUT, "app.log"), errors="replace").read()
    shot("01_outside")         # the amber notice: play time started over, clock, limits
    try:
        kinds = [e.get("kind") for e in json.load(open(history_file)).get("entries", [])]
    except (OSError, ValueError) as e:
        fail(f"no history written: {e}")
    for kind in ("outside_reset", "outside_clock", "outside_limits", "new_account"):
        if kinds.count(kind) != 1:
            fail(f"{kind} recorded {kinds.count(kind)} times in the history: {kinds!r}")
    # The time left stays the same: after 30 s on screen
    # (PLAYGUARD_SIM_STALL_S, above), Today says the console is not counting.
    for _ in range(150):
        if "timer health: not counting" in log_text():
            break
        if not alive():
            fail("app exited while waiting for the timer health check")
        time.sleep(1)
    else:
        fail("Today never said the console is not counting")
    time.sleep(6)              # the next refresh shows it
    shot("02_not_counting")
    # The Play timer says it too: before the PIN below, which pauses
    # parental controls while PlayGuard is open (the time then stays still
    # on purpose, nothing said).
    key("Left")
    key("Down")
    key("Right")
    shot("04_play_timer_not_counting")
    key("y")                   # the notification bell's list (the keyboard's Y): both, the
    # simulated network clock (not accurate) and PIN (1234) to do; the broken
    # games under Console, on one line.
    if not logged("notices: 4 to do") or not logged("1 about the console to do"):
        fail("the notification bell does not hold four notices to do and one about the console")
    shot("03_notices")
    key("Down", 3)             # the weak PIN, the last to do: X ignores it, once confirmed
    button_x()
    # Right twice: after the mouse's Ⓧ, Aurore takes the first key press
    # only to show the focus again.
    key("Right", 2)            # Ignore
    key("Return")
    if not logged("notices: pin_weak ignored"):
        fail("the weak PIN was not ignored from the notification bell's list")
    time.sleep(1)              # written in the background
    if "pin_weak:4:" not in open(config_file).read():
        fail("the weak PIN ignored is not in config.json (notices_acked)")
    # The rebuilt list has the focus on its first entry, but after the mouse's
    # Ⓧ Aurore does not scroll to it: the list stays where it was, clamped
    # to its end on whichever frame the new layout landed, a fraction of a
    # pixel apart from one run to the next. Down to the end (past the last
    # entry, a press does nothing) scrolls it from the settled layout.
    key("Down", 10)
    shot("03_notices_ignored")  # under "Ignored", last
    key("Escape")              # back on the Play timer
    key("Down")                # off the week chart (←/→ pick a day there)
    key("Left")
    key("Up")                  # back to Today, on the notice's Dismiss line
    key("Right")
    key("Return")
    shot("05_dismissed")
    try:
        watch = json.load(open(watch_file))
    except (OSError, ValueError) as e:
        fail(f"watch.json unreadable: {e}")
    if watch.get("notice"):
        fail("the notice was not dismissed in " + watch_file)
    if [a.get("new", False) for a in watch.get("accounts", [])] != [False, True]:
        fail("Léo was not kept as a new account in " + watch_file)
    key("Left")                # the sidebar, then Activity: Léo flagged under the account filter
    key("Down", steps("dashboard", "activity"))
    key("Right")
    shot("06_new_account")
    finish()
if CADRAN:
    shot("01_today")
    for i, tab in enumerate(tabs[1:], start=2):
        key("Down")
        key("Right")
        shot(f"{i:02d}_{tab}")
        key("Down", 12)        # scroll through the whole tab
        shot(f"{i:02d}_{tab}_end")
        key("Left")            # back to the sidebar

    # Boréale tab › the Boréale homebrews, listed: PlayGuard, then the made-up Lantern.
    key("Up", steps("boreale", "about"))   # the sidebar, from About up to Boréale
    key("Right")               # its first line, Remote access
    key("Down", 2)             # past the two optional modules (side by side): Lantern
    time.sleep(0.6)
    shot("10_homebrews")
    key("Left")                # the sidebar
    key("Down", steps("boreale", "about"))  # back on About, as the lines below expect

    # The child screen, then back to the parent's with the PIN (the simulated
    # PIN screen accepts at once), which pauses parental controls while
    # PlayGuard is open (action/session_pause).
    key("Up", steps("dashboard", tabs[-1]))
    key("Right")               # Extra time, the hero's first action
    key("Down")                # Stop for today
    key("Right")               # Show the child
    key("Return")
    time.sleep(1)              # the screen's own entrance over
    shot("11_child")
    key("Return")              # A: back to the parent, the PIN first
    time.sleep(1)
    if not alive() or not logged("pctl_ask_pin returned"):
        fail("the child screen did not ask for the PIN to go back")
    if not logged("session pause: parental controls paused"):
        fail("the PIN entered did not pause parental controls")
    shot("12_today_again")

    # The week edited with the stick: Monday +30 min, saved at once: paused,
    # the timer needs no unlock (the "smoke" scenario has that dialog).
    key("Left", 3)             # the sidebar (Escape there would ask to quit)
    key("Down", steps("dashboard", "play_timer"))
    key("Right")               # the line marked to do (Network clock)
    key("Up", 12)              # to the top: the profile chip
    key("Down")                # the week, on Monday
    key("Return")              # A: edit the day
    key("Up", 2)               # +30 min
    shot("13_week_edit")
    key("Return")              # A: done
    key("Down")                # Discard, then Save
    key("Right")
    key("Return")
    time.sleep(1)
    written = json.load(open(os.path.join(ROOT, "resources", "i18n", "en-US", "playguard.json")))["play_timer"]["written_days"]
    if not any(m.startswith(written) for m in messages()):
        fail("the week's change was not saved: " + repr(messages()[-3:]))
    time.sleep(3.5)            # the toast gone: the next screen is a reference
    shot("15_week_saved")

    # A restriction level from its tile: the confirmation, cancelled. B to
    # the sidebar: saved with no dialog, the focus stays where Save was.
    key("Escape")
    key("Down", steps("play_timer", "restrictions"))
    key("Right")               # Young child, the first tile
    key("Right", 2)            # Teen
    key("Return")
    shot("16_level_confirm")
    key("Escape")
    # A setting of the preset in force changed: the level would become
    # Custom from it, asked first; cancelled, the switch back as it was.
    go_to("Restrict posting to social media")
    key("Return")
    shot("16_to_custom")
    key("Escape")

    # Preferences › Text size: its three choices.
    key("Left", 3)
    key("Down", steps("restrictions", "preferences"))
    key("Right")               # Language, the first tile
    key("Right", 3)            # Text size, after Theme and Palette
    key("Return")
    shot("17_text_size")
    key("Escape")
    # Preferences › Logs: the level recorded, then this run's journal as a
    # terminal (its lines are the clock's, so it is not a reference).
    go_to("Level recorded", most=40)
    key("Return")
    shot("17a_log_level")      # Error, Warning, Info (Debug and Verbose only in developer mode)
    key("Escape")
    go_to("Open the app's journal", "Up")
    key("Return")
    wait_log("the app's journal", "journal: ", 10)
    if logged("journal: 0 of 0 lines"):
        fail("the app's journal has no line")
    time.sleep(0.5)
    shot("17b_journal_app")
    key("Down", 2)             # into the lines
    time.sleep(0.5)
    shot("17c_journal_lines")
    key("Up", 3)
    time.sleep(0.5)
    shot("17d_journal_up")
    key("Escape")
    # Start on: the tabs as a grid of tiles; down keeps the column. Its line
    # sits above the intro's, below the shared look's.
    go_to("Start on", "Up", most=40)
    key("Return")
    key("Down")                # PIN, under Today
    key("Right", 2)            # Preferences
    shot("17_start_on")
    key("Escape")
    key("Left")                # the sidebar

    # Console › Network clock: both clocks large.
    key("Left", 3)
    key("Up", steps("play_timer", "preferences"))
    key("Right")
    go_to("Network clock", most=40)   # Play timer › Reliability
    key("Return")
    time.sleep(1)              # the screen's own entrance over
    shot("18_clock")
    key("Escape")

    # Activity: a game's own screen from its card.
    key("Left")
    key("Down", steps("play_timer", "activity"))
    key("Right")               # Every account, the first chip
    key("Down")                # the first game's card
    key("Return")
    time.sleep(1)              # the screen's own entrance over
    shot("19_game")
    key("Escape")

    # The notification bell's list (Y, the keyboard's y), its entries in cards;
    # at its end, another Boréale homebrew's, under its name.
    key("y")
    time.sleep(1)              # the screen's own entrance over
    shot("20_notices")
    if not logged("1 other homebrews"):
        fail("the bell's list does not read the other homebrew's notices")
    key("Down", 20)
    time.sleep(1)
    shot("20_notices_others")
    key("Escape")

    # Preferences › Theme and Language, applied at once: every screen made
    # again in the light theme, then in French, on Preferences, the focus on
    # the line it was on, no restart.
    key("Left")
    key("Down", steps("activity", "preferences"))
    key("Right")               # Language, the first tile
    key("Right")               # Theme
    key("Return")
    key("Up")                  # Light, above Dark
    key("Return")
    time.sleep(1)
    shot("21_live_theme")      # the focus back on Theme
    # Preferences › Palette, applied at once too: the presets listed, then
    # Amethyst (it styles both variants: still light), then PlayGuard's own
    # colours again.
    key("Right")               # Palette, after Theme
    key("Return")
    time.sleep(1)
    shot("21a_palettes")       # Default, then Aurore's presets
    go_to("Amethyst")
    key("Return")
    time.sleep(1)
    shot("21b_live_palette")   # the focus back on Palette
    if json.load(open(config_file)).get("theme_file") != "builtin:amethyst":
        fail("the palette was not set to Amethyst")
    key("Return")
    go_to("Default", "Up")
    key("Return")
    time.sleep(1)
    go_to("Language", "Left", most=4)
    key("Return")
    go_to("Français (France)")
    key("Return")
    time.sleep(1)
    shot("22_live_language")
    # To Chinese, with its own font on the console, still without a restart
    # (no screenshot: the desktop's font has no simplified han).
    key("Return")
    go_to("简体中文")
    key("Return")
    time.sleep(1)
    if json.load(open(config_file)).get("language") != "zh-Hans":
        fail("the language was not set to Chinese")
    finish()
if CADRANSTATES:
    # Today and the Play timer in the states "alarm" and "outside" set up:
    # the time over the limit (a warning only) and the changes made outside
    # PlayGuard.
    shot("01_today")
    key("Down")
    key("Right")
    shot("02_play_timer")
    finish()
if CADRANUNLOCKED:
    # Parental controls temporarily unlocked: Today offers to turn them back
    # on first, the pill says so on every tab.
    key("Right")               # Today's first action: Turn back on
    shot("01_today")
    key("Left")
    key("Down")
    key("Right")
    shot("02_play_timer")
    finish()
if CADRANLARGE:
    # Larger text: Today still on one screen, the other tabs' tops laid out
    # again, the child screen at its own sizes.
    shot("01_today")
    key("Down")                # Play timer
    key("Right")
    shot("02_play_timer")
    key("Left")
    key("Down")                # Activity
    key("Right")
    shot("03_activity")
    key("Left")
    # The list screens' tiles, cards and notes, and a screen of its own.
    key("Down", steps("activity", "console"))
    key("Right")
    shot("05_console")
    key("Left")
    key("Down", steps("console", "preferences"))
    key("Right")
    shot("06_preferences")
    key("Left")
    key("Down", steps("preferences", "about"))
    key("Right")
    shot("07_about")
    key_to_end("Down", hold=0.15) # its last line: the funding QR codes
    key("Up", 2)               # past Credits: Help & diagnostics
    key("Return")
    time.sleep(0.6)
    shot("08_help")            # its title after where it opened from
    key("Escape")
    key("Left")
    key("Up", steps("dashboard", "about"))   # Today
    key("Right")               # Extra time, the hero's first action
    key("Down")                # Stop for today
    key("Right")               # Show the child
    key("Return")
    time.sleep(1)              # the screen's own entrance over
    shot("04_child")
    finish()
if BEDTIME:
    shot("01_today")
    key("Right")               # Extra time, the hero's first action
    key("Down")                # Stop for today
    key("Right")               # Show the child
    key("Return")
    time.sleep(1)              # the screen's own entrance over
    shot("02_child")           # the ring: 1 h until bedtime
    finish()
if BREAKS:
    rules_file = os.path.join(nand_dir, "rules.json")
    def rules():
        try:
            return json.load(open(rules_file))
        except (OSError, ValueError):
            return None
    key("Down", steps("dashboard", "play_timer"))
    key("Right")
    go_to("Eye-care pauses", most=40)
    shot("01_timer_line")       # Play timer, the line for the pauses: off
    key("Return")
    shot("02_off")              # the screen: off, the length greyed
    key("Return")               # Remind me after
    shot("03_picker")           # Off, 30, 45, 60, 90, Other…
    key("Down", 2)              # 45 min
    key("Return")
    time.sleep(1)
    r = rules()
    if not r or r.get("breaks") != {"interval": 45, "pause": 5} or len(r.get("nominal", [])) != 7 or r.get("active") is not True:
        fail("rules.json is not the console's week with the pauses every 45 min: %r" % (r,))
    shot("04_on_no_agent")      # on: 45 min, a 5 min pause; says the agent is not installed
    key("Down")                 # A pause lasts at least
    key("Return")
    key("Down")                 # 10 min
    key("Return")
    time.sleep(1)
    if rules()["breaks"] != {"interval": 45, "pause": 10}:
        fail("the pause is not 10 min in rules.json: %r" % (rules(),))
    # The agent rewrites the key on an order from Home Assistant, and is installed.
    os.makedirs(os.path.join(AGENT_DIR, "flags"), exist_ok=True)
    open(os.path.join(AGENT_DIR, "exefs.nsp"), "wb").write(b"PFS0" + b"made-up agent" * 64)
    open(os.path.join(AGENT_DIR, "version.txt"), "w").write("version=9.9.9\n")
    r = rules()
    r["breaks"] = {"interval": 60, "pause": 15}
    json.dump(r, open(rules_file, "w"))
    key("Escape")               # the screen is read again when it opens
    key("Return")
    time.sleep(1)
    shot("05_adopted")          # 1 h and 15 min: the file's, not a copy kept
    key("Return")               # Remind me after: Off, which turns the pauses off
    key("Up", 3)
    key("Return")
    time.sleep(1)
    if "breaks" in rules():
        fail("the pauses are off but rules.json still has them: %r" % (rules(),))
    if rules().get("nominal") != r["nominal"]:
        fail("the week the parent set changed")
    shot("06_off_again")
    finish()
if ALARM:
    shot("01_overview_over")   # Today: the time over the limit, not a time left
    key("Down")                # Play timer: the state line and the banner say so; its pill, not Today's
    shot("02_play_timer_over")
    key("Up")                  # Today again
    key("Right")               # Extra time, the hero's first action
    key("Down")                # Stop for today
    key("Right")               # Show the child
    key("Return")
    time.sleep(1)              # the screen's own entrance over
    shot("03_child_over")      # its ring: time up, not the whole limit left
    finish()
if SYSNOTES:
    def wait_logged(text, what):
        for _ in range(60):
            if logged(text):
                return
            if not alive():
                fail(f"app exited while waiting for {what}")
            time.sleep(0.5)
        fail(f"no {what} in 30 s")
    wait_logged("release notes: lists kept", "release lists from the start-up check")
    key("Down", steps("dashboard", "console"))
    key("Right")               # Network clock
    shot("01_tools_console")   # the tiles: 2 versions behind, and 23.0.1 needs hekate 6.5.4 first
    go_to("Firmware", direction="Up")   # the first of the system's tiles, above the tools
    key("Return")
    wait_logged("release notes: firmware fetched", "firmware notes")
    shot("02_firmware_next")   # the closest newer one, 23.0.0: security fixes, parental controls changed
    key("Right")               # 23.0.1, the newest: what it needs first, AIO Switch Updater and Daybreak
    key("Return")
    shot("02b_firmware_newest")
    key("Left", 2)             # the installed one's tab: no advice, no update buttons
    key("Return")
    shot("03_firmware_installed")
    key("Escape")
    key("Right")               # Atmosphère
    key("Return")
    # Its list came with the start-up check, today: shown, not fetched again.
    wait_logged("release notes: atmosphere opened", "Atmosphère notes")
    shot("04_atmosphere")
    key("Escape")
    key("Right")               # hekate
    key("Return")
    wait_logged("release notes: hekate opened", "hekate notes")
    shot("05_hekate")
    key("Escape")
    key("Right")               # sys-patch
    key("Return")
    wait_logged("release notes: syspatch opened", "sys-patch notes")
    shot("05_syspatch")        # 1.6.3.0, newer than the installed 1.6.2.3
    # PlayGuard's own, from About › Version (its first line): the closest
    # newer one first.
    key("Escape")
    key("Down")                # off the tiles' row
    key("Left")
    key("Down", steps("console", "about"))
    key("Right")
    key("Return")
    wait_logged("release notes: playguard fetched", "PlayGuard notes")
    shot("06_playguard_next")  # 1.1.0, newer: its highlights and changes, not its download or install lines
    key("Left")                # the installed one's tab
    key("Return")
    shot("07_playguard_installed")

    def check_cache():
        if logged("release notes: atmosphere fetched") or logged("release notes: hekate fetched") or \
                logged("release notes: syspatch fetched"):
            fail("Atmosphère's, hekate's or sys-patch's notes fetched again on the day of the start-up check")
        try:
            kept = json.load(open(notes_cache))
        except (OSError, ValueError) as e:
            fail(f"the release notes were not kept: {e}")
        ams_kept = {r["version"]: r for r in kept["atmosphere"]["releases"]}
        if ams_kept.get("1.12.1", {}).get("supports") != "23.0.0" or "And the following" in ams_kept["1.12.1"]["notes"]:
            fail("Atmosphère 1.12.1 kept wrong: " + repr(ams_kept.get("1.12.1")))
        hek = {r["version"]: r for r in kept["hekate"]["releases"]}
        if hek.get("6.5.4", {}).get("supports") != "23.0.1" or "FAQ" in hek["6.5.4"]["notes"]:
            fail("hekate 6.5.4 kept wrong: " + repr(hek.get("6.5.4")))
        fw = {r["version"]: r for r in kept["firmware"]["releases"]}
        for v in ("22.5.0", "23.0.0", "23.0.1"):
            if not fw.get(v, {}).get("notes"):
                fail(f"no notes kept for firmware {v}")
        if not fw["23.0.0"].get("security") or not fw["23.0.0"].get("pctl") or fw["23.0.1"].get("security"):
            fail("firmware 23.0.0 / 23.0.1 flags kept wrong")
        sp = {r["version"]: r for r in kept.get("syspatch", {}).get("releases", [])}
        if "1.6.3.0" not in sp or "1.6.2.3" not in sp:
            fail("sys-patch releases kept wrong: " + repr(sorted(sp)))
        pg_kept = {r["version"]: r for r in kept.get("playguard", {}).get("releases", [])}
        pg_notes = pg_kept.get("1.1.0", {}).get("notes", "")
        if "When time is up" not in pg_notes or "Download" in pg_notes or "Install" in pg_notes or "#134" in pg_notes:
            fail("PlayGuard 1.1.0 kept wrong: " + repr(pg_kept.get("1.1.0")))
    finish(check_cache)
if AGENTLATEST:
    time.sleep(3)
    key("Down", steps("dashboard", "console"))
    key("Right")               # Network clock
    shot("01_tools_console")   # the tiles, from latest.conf: Atmosphère 1.12.2, hekate 6.5.5, firmware 23.0.1
    if logged("system update check"):
        fail("PlayGuard checked for updates itself with the agent's reading less than a day old")
    finish()
if LATESTKEPT:
    time.sleep(3)
    key("Down", steps("dashboard", "console"))
    key("Right")
    shot("01_console_kept")    # the tiles from the cache: Atmosphère 1.12.2, firmware 23.5.0 in amber
    if logged("system update check"):
        fail("PlayGuard checked for updates itself with its own check less than a day old")
    finish()
if ACTIVITY_IMPORT:
    # Activity › Import: the made-up spreadsheet in the import folder (old-console.csv), the
    # preview, the batch it makes, then the batch taken out again.
    time.sleep(3)
    nand_activity = os.path.join(run_dir, "playguard_data", "nand")
    def batch_rows():
        found = []
        for root, _, names in os.walk(nand_activity):
            if os.path.basename(root) != "activity":
                continue
            for n in names:
                if n.endswith(".json"):
                    with open(os.path.join(root, n), encoding="utf-8") as f:
                        found += [r for r in json.load(f).get("rows", []) if r.get("source", "").startswith("import:")]
        return found
    key("Down", steps("dashboard", "activity"))
    key("Right")               # Every account, the first chip
    key_to_end("Right")        # the row's last chip: Export
    key("Left")                # Import
    key("Return")              # the files of the folder, then Imports made
    shot("01_activity_import_files")
    key("Return")              # old-console.csv
    shot("02_activity_import_preview")
    key("Right")               # Import (Cancel has the focus)
    key("Return")
    time.sleep(2)
    shot("03_activity_imported")
    rows = batch_rows()
    if len(rows) < 10:
        fail("the import did not land in the archive: %d rows" % len(rows))
    key_to_end("Right")
    key("Left")
    key("Return")
    key("Down")                # Imports made (the file stays listed above it)
    key("Return")
    shot("04_activity_batches")
    key("Return")              # the batch
    shot("05_activity_batch_remove")
    key("Right")               # Remove
    key("Return")
    time.sleep(2)
    shot("06_activity_batch_removed")
    if batch_rows():
        fail("the batch was not taken out of the archive")
    finish()
if ACTIVITY_HISTORY:
    # Activity › This year and Whole history, from the made-up archive and the spreadsheet
    # imported (old-console.csv): the periods, the total with "including … imported", and a
    # game's months.
    time.sleep(3)
    key("Down", steps("dashboard", "activity"))
    key("Right")               # Every account, the first chip
    key("Return")              # the imported rows have no account: they belong to every account
    time.sleep(1)
    key_to_end("Right")        # the row's last chip: Export
    key("Left")                # Import
    key("Return")              # the files of the folder
    key("Return")              # old-console.csv
    key("Right")               # Import (Cancel has the focus)
    key("Return")
    time.sleep(2)
    shot("01_activity_all_time")     # the total tile with its imported part
    key_to_end("Right")
    key("Left", 2)             # the period
    key("Return")
    shot("02_activity_periods")
    key("Up", 6)               # the picker keeps the last choice: back to Today
    key("Down", 3)             # This year
    key("Return")
    time.sleep(1)
    shot("03_activity_year")
    key("Return")
    key("Up", 6)
    key("Down", 5)             # Whole history
    key("Return")
    time.sleep(1)
    shot("04_activity_history")
    key("Down")                # the first card: Star Kart Racers
    key("Return")
    time.sleep(1)
    shot("05_activity_game")
    key("Down", 12)
    shot("06_activity_game_months")
    finish()
if WEEK_BUDGET:
    # Play timer › Weekly limit: the screen with no budget, the picker, 10 h chosen (rules.json
    # holds the budget, the week the parent set and the first day), then the week on Play timer
    # (the nominal one, not the week the budget lowered), then the budget switched off again.
    time.sleep(3)
    def rules_json():
        for root, _, names in os.walk(os.path.join(run_dir, "playguard_data", "nand")):
            if "rules.json" in names:
                with open(os.path.join(root, "rules.json"), encoding="utf-8") as f:
                    return json.load(f)
        return None
    key("Down", steps("dashboard", "play_timer"))
    key("Right")               # the first line marked to do, else the profile chip
    key("Up", 12)              # to the top: the profile chip
    key("Down", 3)             # the week, the bedtime chip: Weekdays and weekend
    key("Down")                # Weekly limit
    shot("01_play_timer_line")
    key("Return")
    time.sleep(1)
    shot("02_week_budget_off")
    key("Return")              # the picker: Off, 3 h, 5 h, 7 h, 10 h, Enter a duration
    shot("03_week_budget_pick")
    key("Down", 4)             # 10 h: 2 h 43 are left, Saturday is lowered
    key("Return")
    time.sleep(2)
    shot("04_week_budget_confirm")   # the days that change, the unlock the console needs
    key("Right")               # Unlock and apply
    key("Return")
    time.sleep(3)
    shot("05_week_budget_10h")
    rules = rules_json()
    if not rules or rules.get("week_budget_min") != 600 or not rules.get("active") or "week_first_day" not in rules \
            or len(rules.get("nominal", [])) != 7:
        fail("rules.json does not hold the 10 h budget: " + repr(rules))
    key("Escape")              # back to Play timer
    time.sleep(1)
    shot("06_play_timer_week")
    key("Return")              # Weekly limit again
    key("Return")              # the picker
    key("Up", 4)               # Off
    key("Return")
    time.sleep(2)
    shot("07_week_budget_remove_confirm")   # the nominal week put back
    key("Right")
    key("Return")
    time.sleep(3)
    shot("08_week_budget_removed")
    rules = rules_json()
    if rules and (rules.get("week_budget_min") or rules.get("active")):
        fail("rules.json still holds the budget: " + repr(rules))
    finish()
if LOADING:
    shot("01_loading")         # the icon, the wordmark, the bar at its last step
    finish()
if LOCK:
    shot("01_unlocked")        # the PIN screen answered at once: Today
    if not main_opened():
        fail("the right PIN left the lock screen up; messages: " + repr(messages()))
    finish()
if STARTCHILD:
    time.sleep(1)
    shot("01_child_first")     # the child screen, the PIN not asked
    if STARTCHILD_UNLOCKED:
        # Still unlocked: the offer to lock again comes with the screen, once
        # (not as the child quits); Turn back on, then the screen is clear.
        if not logged("child screen while unlocked: asking to lock again"):
            fail("the child screen did not offer to lock again while unlocked")
        key("Return")          # Turn back on when I quit
        time.sleep(1)
        shot("01b_child_after_offer")
    elif logged("child screen while unlocked"):
        fail("the lock was offered with parental controls locked")
    if logged("pctl_ask_pin"):
        fail("the PIN was asked before the parent came in")
    key("Return")              # A: open PlayGuard, the PIN first
    time.sleep(1)
    shot("02_parent_in")       # Today
    if not logged("pctl_ask_pin returned"):
        fail("the child screen did not ask for the PIN to open PlayGuard")
    finish()
if FORGED:
    shot("01_recovery_unconfirmed")   # what the file says, no action offered
    def log_text():
        log.flush()
        return open(os.path.join(OUT, "app.log"), errors="replace").read()
    if "rescue report not confirmed" not in log_text():
        fail("a hand-written rescue report was trusted")
    if "pctl_ask_pin" in log_text():
        fail("the PIN was asked before leaving the recovery screen")
    key("Return")              # Open PlayGuard, the only thing left
    shot("02_opened")
    if "pctl_ask_pin returned" not in log_text():
        fail("an unconfirmed rescue report skipped the lock screen")
    if not main_opened():
        fail("the app did not open after the lock screen")
    finish()
if RESCUE:
    shot("01_recovery")        # the recovery screen, in place of the usual first screen
    key("Down", 2)             # past Set a new PIN / Delete: Open PlayGuard
    key("Return")              # proceed to the app
    shot("02_opened")          # Today: the app opened after the rescue
    if not alive():
        fail("app exited instead of opening after recovery")
    if not main_opened():
        fail("the app did not open after recovery")
    report_path = os.path.join(run_dir, "playguard_data", "rescue_report.txt")
    if os.path.exists(report_path):
        fail("the rescue report was not removed after it was read")
    if "rescue report confirmed by the console (proof valid" not in open(os.path.join(OUT, "app.log"), errors="replace").read():
        fail("the sysmodule's proof was not checked")
    try:
        if open(os.path.join(run_dir, "playguard_data", "rescue_nonce")).read().strip() == nonce:
            fail("the challenge was not replaced once the report was read")
    except OSError:
        fail("no new challenge after the report was read")

    def recorded():
        history = os.path.join(nand_dir, "history.json")
        try:
            entries = json.load(open(history)).get("entries", [])
        except (OSError, ValueError) as e:
            fail(f"no history written: {e}")
        if not any(e.get("kind") == "rescue" for e in entries):
            fail("recovery was not recorded in the change history")
        if not any(e.get("kind") == "relock" for e in entries):
            fail("\"Turn back on and quit\" did not lock again")

    # Still unlocked (the sysmodule's unlock): quitting asks to lock again.
    def asked_to_relock():
        log.flush()
        return "asking to lock again" in open(os.path.join(OUT, "app.log"), errors="replace").read()
    for _ in range(4):         # back to the sidebar first, then B twice
        if asked_to_relock():
            break
        key("Escape")
        time.sleep(0.3)
    time.sleep(4.5)            # the "Press B again" toast gone: the dialog is a reference
    shot("03_quit_unlocked")
    if not alive() or not asked_to_relock():
        fail("quitting while unlocked did not ask to lock again")
    key("Return")              # Turn back on and quit, the first button: focused
    for _ in range(50):
        if not alive():
            break
        time.sleep(0.1)
    if alive():
        fail("\"Turn back on and quit\" did not quit")
    if "exit to HOME" not in open(os.path.join(OUT, "app.log"), errors="replace").read():
        fail("\"Turn back on and quit\" went back to hbmenu, not to the HOME menu")
    finish(recorded)

if not GAMES:
    shot("01_dashboard")
    # Left (not Escape) goes back to the sidebar: Escape there asks to quit, so a
    # step that went wrong could close the app.
    for i, tab in enumerate(tabs[1:], start=2):
        key("Down")
        key("Right")
        shot(f"{i:02d}_{tab}")
        key("Down", 12)   # scroll through the whole tab
        shot(f"{i:02d}_{tab}_end")
        key("Left")       # back to the sidebar

    # Play timer: the per-day editor from Weekdays and weekend (its
    # Monday–Friday picker first), a day's picker there and an exact
    # duration with the stepper, discarded. (Extra time is Today's.)
    key("Up", steps("play_timer", tabs[-1]))   # from the last tab back to Play timer
    key("Right")               # the first line marked to do (Network clock), else the profile chip
    key("Up", 12)              # to the top: the profile chip
    key("Down", 3)             # the week, the bedtime chip: Weekdays and weekend
    key("Return")
    shot("21_split")           # the editor, Monday–Friday picker open
    key("Escape")              # no value: no weekend picker either
    shot("21_per_day")         # the editor, on Monday
    button_x()                 # Ⓧ: Monday's picker
    shot("19_day_picker")
    key("Down", 15)            # to the end of the list (No limit) …
    key("Up")                  # … then Enter a duration…: the stepper
    key("Return")
    shot("22_stepper")
    key("Up", 2)               # 2 h → 2 h 30
    key("Return")              # OK
    shot("22_staged")          # Monday: 2 h 30, drawn as unsaved; "+ Save (1)" in the footer
    key("Escape")              # unsaved: asks before leaving
    shot("23_discard")
    key("Right")               # Discard
    key("Return")
    shot("23_back")            # the tab, on Weekdays and weekend again

    # When the time is up: its two choices (on "Suspend the software"), and the
    # confirmation of the other one, cancelled.
    key("Up")                  # the bedtime chip
    key("Right")               # When the time is up
    key("Return")
    shot("23_time_up_picker")
    go_to("Warning only")      # a long confirmation, with the unlock
    key("Return")
    shot("23_time_up_confirm") # the text wraps inside the dialog (ui::dialog measures it)
    key("Escape")              # cancelled: nothing written

    # Bedtime: the alarm set with the stick (from 21:00), 21:30, confirmed with
    # the unlock the running timer needs; the tab must then show it.
    key("Left")                # the bedtime chip
    key("Return")
    shot("23_bedtime_picker")
    key("Up", 2)               # 21:30
    key("Return")              # OK
    shot("23_bedtime_confirm")
    key("Right")               # Unlock and apply
    key("Return")
    shot("23_bedtime_done")
    if not any(m.startswith("Bedtime alarm changed.") for m in messages()):
        fail("the bedtime alarm was not changed: " + repr(messages()[-3:]))

    # By day (Y in the bedtime dialog): the weekend alone at 22:30; the
    # weekdays keep 21:30, and the tab says the days differ.
    key("Return")
    key("y")                   # By day
    shot("23_bedtime_by_day")  # each set of days with its time
    key("Down")                # Saturday and Sunday
    key("Return")
    key("Up", 4)               # 21:30 → 22:30
    key("Return")              # OK
    key("Right")               # Unlock and apply
    key("Return")
    # The write and its toast come after the unlock, off the UI thread: a
    # slow runner may not have logged it yet.
    for _ in range(20):
        if sum(m.startswith("Bedtime alarm changed.") for m in messages()) >= 2:
            break
        time.sleep(0.5)
    else:
        fail("the weekend's bedtime alarm was not changed: " + repr(messages()[-3:]))
    time.sleep(4.5)            # its toast gone: the next screens are references

    # Play timer › Advanced: its own screen, the switch next to the actions it
    # shows; turned on, then off again (backups restore the alarm only with it on).
    go_to("Advanced")          # past the week's lines, Allowed again at, the extra-time amounts and switch
    key("Return")
    shot("23_advanced")
    def advanced_saved(on):
        # The config is written off the UI thread (ui::save_config).
        for _ in range(25):
            try:
                if bool(json.load(open(config_file)).get("advanced")) == on:
                    return True
            except (OSError, ValueError):
                pass
            time.sleep(0.2)
        return False
    key("Return")              # Show advanced play-timer actions: on
    shot("23_advanced_on")     # the "Time's up" alarm, pause and resume below it
    if not advanced_saved(True):
        fail("the advanced actions switch was not saved on")
    key("Return")              # and off again
    if not advanced_saved(False):
        fail("the advanced actions switch was not saved off")
    key("Escape")              # back to the Play timer tab

    # Settings backup (History): save one, open the list and the restore summary (cancelled).
    key("Left")                # back to the sidebar
    key("Down", steps("play_timer", "history"))
    key("Right")               # Changes made with PlayGuard, under the tiles
    go_to("Back up the settings")
    backups = os.path.join(nand_dir, "backups")
    before = len(os.listdir(backups)) if os.path.isdir(backups) else 0
    key("Return")              # Back up the settings
    shot("24_backup_saved")
    if (len(os.listdir(backups)) if os.path.isdir(backups) else 0) != before + 1:
        fail("Return on 'Back up the settings' saved no backup (wrong cell focused?)")
    # Made to differ from the console (the restriction level and the VR mode), so that the restore lists items to choose from.
    newest = sorted(os.listdir(backups))[-1]
    with open(os.path.join(backups, newest), encoding="utf-8") as f:
        saved = json.load(f)
    rest = saved.setdefault("restrictions", {})
    rest["level"] = (rest.get("level", 0) + 1) % 5
    rest["vr_restricted"] = not rest.get("vr_restricted", False)
    with open(os.path.join(backups, newest), "w", encoding="utf-8") as f:
        json.dump(saved, f)
    key("Down")                # Restore a backup…
    key("Return")
    shot("25_backup_list")
    key("Return")              # the backup: the items it would write, all chosen
    shot("26_backup_restore")
    key("Return")              # untick the first item
    shot("26_backup_restore_untick")
    key("Escape")              # nothing written: back
    shot("27_back")

    # The change history (the bedtime alarm changed twice above): every change,
    # then only the refused ones (none: the line hidden), then every change
    # again (the same line shown again).
    def history_listed(text, times=1):
        """Whether the list was built `times` times showing `text` (logged)."""
        for _ in range(20):
            log.flush()
            if sum(("history list: " + text) in l for l in open(os.path.join(OUT, "app.log"), errors="replace")) >= times:
                return True
            time.sleep(0.25)
        return False
    go_to("Changes", "Up")
    key("Return")
    shot("27_history")
    if not history_listed("2 of 2 changes"):
        fail("the change history did not list the bedtime alarm changes")
    key("Return")              # Show: the kinds of change
    key("Down", 5)             # Refused by the console
    key("Return")
    shot("27_history_refused")
    if not history_listed("0 of 2 changes"):
        fail("the change history did not filter the refused changes")
    key("Return")
    key("Up", 5)               # Everything
    key("Return")
    if not history_listed("2 of 2 changes", times=2):
        fail("the change history did not list every change again")
    shot("27_history_again")
    key("Escape")
    finish()

# The "games" scenario, from the sidebar on Today.
# Send a report online: signing in to GitHub first, the confirmation, then the link and its QR codes.
uploads = os.path.join(run_dir, "playguard_data", "logs", "uploads")
def upload_count():
    # One file per link (logs/uploads/upload_<date>.url, an Internet shortcut); a run pruned by the
    # default limit (the 20 newest) counts the same.
    if not os.path.isdir(uploads):
        return 0
    return sum(1 for f in os.listdir(uploads) if f.startswith("upload_") and f.endswith(".url")
               and "https://" in open(os.path.join(uploads, f)).read())
uploads_before = upload_count()
reports = os.path.join(run_dir, "playguard_data", "logs", "reports")
def saved_reports():
    return [f for f in (os.listdir(reports) if os.path.isdir(reports) else []) if f.startswith("report_") and f.endswith(".txt")]
saved = saved_reports()
key("Down", steps("dashboard", "about"))
key("Right")
key_to_end("Down", hold=0.15) # its last line: the funding QR codes
key("Up", 2)               # past Credits: Help & diagnostics
key("Return")
# Send a report online is Help & diagnostics' first line (boreale-kit's order; First steps follows it)
key("Return")
if saved:                  # reports saved by an earlier local run: this report is the first choice
    key("Return")
shot("27_upload_sign_in")  # signed out of GitHub: signing in comes first
key("Escape")              # not now
if upload_count() != uploads_before:
    fail("a report was sent while signed out of GitHub")
# Signed in: what goes to the secret gist, then its link and QR codes.
open(github_token, "w").write("ghu_smoke")
key("Return")              # Send a report online (still focused)
if saved_reports():
    key("Return")          # this report, the first choice
shot("27_upload_confirm")
key("Right")               # Send
key("Return")
shot("27_upload_link")
if upload_count() != uploads_before + 1:
    fail("the gist link was not recorded in " + uploads)
key("Return")              # OK
os.remove(github_token)

# Installed games: the simulated console's broken games in four sections
# (fixed here, to check, to reinstall, firmware or SD card), the fixes of the
# first, the data of the second checked one game and then both at once (the
# section picked, the corrupt game kept as such), a removal of the games
# picked and one of a single game (recorded in the change history), the
# third all at once, the fourth.
key("Escape")              # back to About
key("Left")                # back to the sidebar
key("Up", steps("console", "about"))
key("Right")               # Network clock, the first tool
key("Right")               # Check the installed games, the tile beside it
os.remove(games_cache)     # made by the start-up check: this screen's first check, game by game
key("Return")
time.sleep(0.8)
shot("27_games_checking")  # the games shown as they are checked, with the count
time.sleep(3)              # 15 games, 150 ms each
shot("27_games")           # Fix here: Robot Factory, Moon Racer; To check: Forest Tales, an unnamed game; Reinstall; …
if not os.path.exists(games_cache):
    fail("the installed games check was not cached in " + games_cache)
# Opened again: the cache at once, nothing to check again.
key("Escape")
key("Return")
time.sleep(0.6)
shot("27_games_cached")
# The same games as covers, then back to the list (Ⓡ: the R key), the
# focus kept on the first game.
key("r")
time.sleep(0.6)
shot("27_games_grid")      # covers with their problem, by section
key("r")
time.sleep(0.6)
# Robot Factory (the first game): only its update needs a newer firmware;
# removing the update (the fix, the first button) makes it work again.
key("Return")
shot("27_games_update")    # Remove the update (version 2.1.0)
key("Return")              # the fix
key("Right")               # Remove
key("Return")
time.sleep(1.5)            # the toast follows the games read again
shot("27_games_update_removed")
if not any(m.endswith("works again.") and m.startswith("Robot Factory") for m in messages()):
    fail("the update removal did not fix the game: " + repr(messages()[-3:]))
# Moon Racer: the console asks for a removed update; accepting the installed
# version again (the fix, no question) makes it work again.
key("Up", 7)               # the first game, at the top
key("Return")
shot("27_games_launch")
key("Return")              # Accept the installed version again
time.sleep(1.5)            # the toast follows the games read again
if not any(m.endswith("works again.") and m.startswith("Moon Racer") for m in messages()):
    fail("the launch version reset did not fix the game: " + repr(messages()[-3:]))
# Forest Tales: the console found corrupt data; its check runs in a dialog
# with its progress and Cancel, here cancelled.
key("Up", 7)               # Check these 2 games, at the top
key("Down")                # the first game of To check
key("Return")              # icon, why, what to do
shot("27_games_details")   # Check the data (the fix, focused), Other actions
key("Return")              # Check the data (the fix)
key("Escape")              # B: cancel, well before its 4 s end
time.sleep(1)
if not any(m == "Check cancelled." for m in messages()):
    fail("the check was not cancelled: " + repr(messages()[-3:]))
# Both games of To check picked (Ⓨ: the Y key), then their data checked
# one after the other: Forest Tales corrupt, the unnamed game intact; both
# kept as such, out of To check.
key("Up", 7)               # Check these 2 games, at the top
key("Down")                # Forest Tales
key("y")
key("Down")                # the unnamed game
key("y")
shot("27_games_selected")  # 2 games selected, their check marks, the line above the sections
key("Up", 7)               # 2 games selected, at the top
key("Return")
shot("27_games_selection_menu")   # Check their data (2), Remove these games (2), …
key("Return")              # Check their data
time.sleep(2.6)            # past the first seconds: the time left shows
shot("27_games_verifying_batch")  # game 1 of 2
time.sleep(8)
shot("27_games_verified_batch")   # 2 of 2 checked: 1 corrupt (Forest Tales), 1 intact
key("Return")              # Cancel: the corrupt game stays, as such
time.sleep(1.5)            # both read again
shot("27_games_after_verify")     # Forest Tales "Corrupt (checked)" in Reinstall, still picked
with open(games_cache, "rb") as f:
    if f.read(8)[4:8] != (4).to_bytes(4, "little"):
        fail("the games cache is not the version that keeps what the check found")
# The two games picked, removed at once (their list saved first).
key("Up", 7)               # 2 games selected, at the top
key("Return")
key("Down")                # Remove these games (2)
key("Return")
shot("27_games_remove_selected")
key("Right")               # Remove
key("Return")
time.sleep(1.4)
shot("27_games_removed_selected")   # its last state: a check, 2 games removed, what that freed
time.sleep(2)              # it closes by itself
if not removal_done(2):
    fail("the games picked were not removed: " + repr(messages()[-3:]))
# To reinstall: Garden Defenders (an update without its game), removed.
key("Up", 7)               # Reinstall's buttons, at the top
key("Down", 2)             # Hedgehog Rush
shot("27_games_reinstall")
key("Return")
shot("27_games_actions")   # Remove the game (the fix), Other actions
key("Return")              # Remove the game from the console
key("Right")               # Remove
key("Return")
time.sleep(1.5)
shot("27_games_removed")
if not any(m.endswith("removed") for m in messages()):
    fail("the broken game was not removed: " + repr(messages()[-3:]))
# The rest of Reinstall: their list saved, then all of them removed at once
# (the list saved again first), each in the change history.
exports_dir = os.path.join(run_dir, "playguard_data", "exports")
key("Up", 2)               # past Hedgehog Rush: Save the list of these games, above the games
shot("27_games_reinstall_actions")
key("Return")
time.sleep(0.5)
# The newest: the games picked and removed above left one of their own.
lists = sorted(glob.glob(os.path.join(exports_dir, "games_to_reinstall_*.json")), key=os.path.getmtime)
if not lists or not os.path.exists(lists[-1][:-4] + "txt"):
    fail("the list of the games to reinstall was not saved in " + exports_dir)
with open(lists[-1], encoding="utf-8") as f:
    if "Ocean Explorer" not in f.read():
        fail("the saved list does not name Ocean Explorer: " + lists[-1])
# The same list to a secret gist (signed in): its link and QR code.
open(github_token, "w").write("ghu_smoke")
uploads_before = upload_count()
key("Right")               # Send the list online, next to it
key("Return")
shot("27_games_send_confirm")
key("Right")               # Send
key("Return")
shot("27_games_send_link")
if upload_count() != uploads_before + 1:
    fail("the gist link of the list was not recorded in " + uploads)
key("Return")              # OK
os.remove(github_token)
key("Right")               # Remove these 3 games, last
key("Return")
shot("27_games_remove_all")
key("Right")               # Remove
key("Return")
time.sleep(4.5)            # a step a game, the dialog's last state, then it closes by itself
shot("27_games_removed_all")
if not removal_done(3):
    fail("the games to reinstall were not all removed: " + repr(messages()[-3:]))
# Firmware or SD card: Star Pilots, the last game.
key("Down", 4)
shot("27_games_system")
key("Escape")

# Activity: All games, one game's screen, then a PDF export to the (simulated) SD card.
exports = os.path.join(run_dir, "playguard_data", "exports")
def pdfs():
    return {f for f in (os.listdir(exports) if os.path.isdir(exports) else []) if f.endswith(".pdf")}
pdfs_before = pdfs()   # the run folder is kept between local runs
key("Left", 2)             # past Network clock, the tile left of the games': back to the sidebar
key("Up", steps("activity", "console"))
key("Right")               # Every account, the first chip
go_to("All games")
key("Return")              # the covers, on the first game
shot("28_activity_games")
key("Return")
shot("28_activity_game")   # its own screen: icon, seven days, figures, accounts
key("Down", 8)             # scrolled to the accounts: Alice, Léo, and the time on no account
shot("28b_activity_game_accounts")
key("Escape")
key("y")                   # All games as a list
shot("28c_activity_games_list")
key("y")                   # covers again (the config keeps the choice)
key("Escape")
key_to_end("Up", hold=0.15)   # the top: the accounts' chips
key_to_end("Right")        # the row's last chip: Export
key("Return")              # what to export: the figures shown
shot("29a_activity_export_what")
key("Return")              # the formats
go_to("PDF")
key("Return")
shot("29_activity_export")
if not pdfs() - pdfs_before:
    fail("no new PDF export in " + exports)

# The day-by-day log: the made-up months of the archive, as the exchange format.
def journals():
    return {f for f in (os.listdir(exports) if os.path.isdir(exports) else []) if f.startswith("journal_daily_") and f.endswith(".json")}
journals_before = journals()
key_to_end("Right")        # the row's last chip: Export
key("Return")
go_to("The day-by-day log")
key("Return")
go_to("JSON", "Up")   # the formats open on the last one chosen (PDF)
key("Return")
shot("29b_activity_export_journal")
fresh = sorted(journals() - journals_before)
if not fresh:
    fail("no day-by-day log export in " + exports)
with open(os.path.join(exports, fresh[-1]), encoding="utf-8") as f:
    log = json.load(f)
days = {r["date"] for r in log.get("rows", [])}
if log.get("schema") != 1 or len(days) < 90 or not any(r.get("account") == "Alice" for r in log["rows"]):
    fail("the day-by-day log is not the made-up history: schema %r, %d days" % (log.get("schema"), len(days)))

finish()
