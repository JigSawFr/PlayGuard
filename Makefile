# Thin shim over CMake — the real build is in CMakeLists.txt.
#
#   make              -> ./playguard.nro            (needs devkitPro, DEVKITPRO set)
#   make dist         -> ./playguard.zip            (unzip onto the SD card root)
#   make rescue       -> sysmodule/out/playguard-rescue.nsp (the recovery sysmodule; needs devkitPro)
#   make dist-rescue  -> ./playguard-rescue.zip     (the recovery sysmodule, SD card layout)
#   make desktop      -> ./build-desktop/playguard  (UI with a simulated backend; SDL3, built with it)
#   make web          -> ./build-web/simulator/          (the same in a browser; needs Emscripten's emcmake)
#   make web-serve    -> serves it at http://localhost:8000 (with the headers its threads need)
#   make test         -> host unit tests (plain gcc/g++, ASan + UBSan + libstdc++'s assertions; parallel, all suites)
#   make check        -> make test, then the resource checks and compat.json
#   make fuzz         -> libFuzzer runs of the parsers (clang; FUZZ_SECONDS=30 each, parallel)
#   make gate-preview -> build/gate-preview/*.png    (the PIN gate's screen, one per state; GATE_LANG=n, GATE_THEME=light)
#   make nxlink       -> push to a Switch running hbmenu (press Y there first)
#
# GL=1 builds the Switch .nro with OpenGL (mesa) instead of deko3d.
# JOBS=n sets the parallel build (and host test) jobs (default: every core).
# SAN= turns the sanitizers of the host tests off (e.g. a compiler without
# them). COV=--coverage builds them for gcov (CI: with gcc and SAN=, summarised
# by gcovr).
# SOURCE_DATE_EPOCH (default: the last commit's time) dates every file of the
# release zips, so the same commit gives the same zip.
# CMAKE_C_COMPILER_LAUNCHER / CMAKE_CXX_COMPILER_LAUNCHER=ccache in the
# environment are picked up by CMake (CI uses them). CMAKE_ARGS=... is passed
# to the configure step of `make` (so `make dist`) and `make desktop` (CI
# builds both with CMAKE_ARGS=-DPLAYGUARD_WERROR=ON, warnings as errors).

TARGET  := playguard
BUILD   := build
# The kit (library/boreale-kit, a submodule): its sources are built by the suites that need them; its own suites run in its repository.
KIT     := library/boreale-kit/source
# PlayGuard's module of the shared agent (library/boreale-link, a submodule): the C service layer, the remote link and the play log, shared by the app, the agent and the recovery module.
PG      := library/boreale-link/modules/playguard
DESKTOP := build-desktop
WEB     := build-web
CC      ?= gcc
CXX     ?= g++
TESTOUT := $(BUILD)/host-tests
JOBS    ?= $(shell nproc 2>/dev/null || echo 4)
SAN     ?= -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined
COV     ?=
# -Wshadow as the app is built (CMakeLists.txt); -Itests: tests/check.h, the
# CHECK() every suite uses. _GLIBCXX_ASSERTIONS: libstdc++ checks what the
# sanitizers cannot see, an index within a vector's capacity but past its
# size, front() of an empty container, a string_view cut past its end
# (the fuzz targets below take it too).
CWARN   := -Wall -Wextra -Wshadow -Werror -D_GLIBCXX_ASSERTIONS $(SAN) $(COV) -Itests
SOURCE_DATE_EPOCH ?= $(shell git log -1 --format=%ct 2>/dev/null || echo 0)
# A zip that depends only on the files: one date for all, entries in a fixed
# order, no extra file attributes (-X), and TZ=UTC as a zip keeps local times.
# Run inside the tree, the zip file last.
ZIP_TREE = find . -exec touch -h -d @$(SOURCE_DATE_EPOCH) {} + && find . -mindepth 1 | LC_ALL=C sort | TZ=UTC zip -X -@
CMAKE_ARGS ?=
JSON_HPP := library/aurore/library/include/aurore/extern/nlohmann/json.hpp
# The remote link's console-free C (library/boreale-link/source/: the
# transport; $(PG)/sync/: PlayGuard's documents and orders), shared by its
# host tests.
SYNC_PURE := library/boreale-link/source/bl_json.c library/boreale-link/source/mqtt_packet.c library/boreale-link/source/bl_kv.c library/boreale-link/source/bl_link_conf.c $(PG)/sync/sync_conf.c $(PG)/sync/sync_apply.c \
             $(PG)/sync/sync_records.c $(PG)/sync/sync_entities.c $(PG)/sync/sync_discovery.c $(PG)/sync/sync_state.c \
             $(PG)/sync/sync_system.c $(PG)/sync/sync_games.c $(PG)/sync/sync_watch.c $(PG)/sync/sync_icons.c $(PG)/sync/sync_titles.c \
             $(PG)/sync/sync_notices.c library/boreale-link/source/bl_jread.c library/boreale-link/source/bl_app.c library/boreale-link/source/bl_notices.c \
             $(PG)/core/console_info_pure.c

.PHONY: all clean dist nxlink desktop web web-serve test fuzz check rescue dist-rescue agent dist-agent gate-preview FORCE

RENDERER := $(if $(GL),-DAURORE_GRAPHICS=GL3,-DAURORE_GRAPHICS=DEKO3D)

# The optional sysmodules first: the .nro carries them in its romfs, so
# Console › Optional modules can install them (CMakeLists.txt, cmake/bundle_sysmodules.cmake).
all: rescue agent
	@cmake -B $(BUILD) -S . -DAURORE_PLATFORM=SWITCH $(RENDERER) $(CMAKE_ARGS)
	@cmake --build $(BUILD) --target $(TARGET).nro -j $(JOBS)
	@cp $(BUILD)/$(TARGET).nro  $(TARGET).nro
	@cp $(BUILD)/$(TARGET).nacp $(TARGET).nacp

# Layout on the SD card: one folder per app (hbmenu / hb-appstore / sphaira
# convention) + the sphaira GitHub-updater entry. The GPL text travels with
# the binary.
dist: all
	@echo making dist ...
	@rm -rf out/ $(TARGET).zip
	@mkdir -p out/switch/$(TARGET) out/config/sphaira/github
	@cp $(BUILD)/$(TARGET).nro out/switch/$(TARGET)/
	@cp LICENSE out/switch/$(TARGET)/LICENSE.txt
	@cp packaging/sphaira/$(TARGET).json out/config/sphaira/github/
	@cd out && $(ZIP_TREE) ../$(TARGET).zip

# The optional recovery sysmodule (sysmodule/rescue/), as its own asset so it
# is a deliberate install, never part of the default one. The zip drops into
# the SD-card root: Atmosphère runs 4200000000505247 at boot (the boot2.flag).
RESCUE_TID := 4200000000505247
# playguard-rescue.txt next to the module: the PlayGuard version it comes
# with and its revision (tools/rescue_rev.cmake), which the app compares with
# its own to tell a module out of date (action/rescue.hpp).
RESCUE_VERSION := $(shell sed -n 's/^set(VERSION_[A-Z]* "\([0-9]*\)").*/\1/p' CMakeLists.txt | paste -sd.)
rescue:
	@$(MAKE) --no-print-directory -C sysmodule/rescue

# The PIN gate's screen as PNG files, one per state (tools/gate_preview.c).
gate-preview:
	@mkdir -p build/gate-preview
	@$(CC) -std=gnu11 -O2 -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT) -Iextern/stb -isystem library/aurore/library/include tools/gate_preview.c source/core/gate.c \
		source/core/gate_screen.c source/core/gate_text.c extern/stb/pg_stb.c extern/stb/stb_image_write.c -lm \
		-o build/gate-preview/gate_preview
	@build/gate-preview/gate_preview build/gate-preview $(or $(GATE_LANG),1) $(or $(GATE_THEME),dark)

dist-rescue: rescue
	@echo making rescue dist ...
	@rm -rf out-rescue/ playguard-rescue.zip
	@mkdir -p out-rescue/atmosphere/contents/$(RESCUE_TID)/flags
	@cp sysmodule/rescue/out/playguard-rescue.nsp out-rescue/atmosphere/contents/$(RESCUE_TID)/exefs.nsp
	@touch out-rescue/atmosphere/contents/$(RESCUE_TID)/flags/boot2.flag
	@printf '{\n  "name": "PlayGuard rescue",\n  "tid": "%s",\n  "requires_reboot": true\n}\n' $(RESCUE_TID) \
		> out-rescue/atmosphere/contents/$(RESCUE_TID)/toolbox.json
	@cp LICENSE out-rescue/atmosphere/contents/$(RESCUE_TID)/LICENSE.txt
	@printf '%s %s\n' '$(RESCUE_VERSION)' "$$(cmake -DROOT=$(CURDIR) -P tools/rescue_rev.cmake)" > out-rescue/atmosphere/contents/$(RESCUE_TID)/playguard-rescue.txt
	@cd out-rescue && $(ZIP_TREE) ../playguard-rescue.zip

# The optional remote-link agent (library/boreale-link/agent/, shared with the
# other Boréale homebrews and built from here, where the kit is its sibling):
# its own asset too. It starts at boot (boot2.flag) and can be started or
# stopped without a reboot. Its version is PlayGuard's.
AGENT_TID := 4200000000504741
AGENT_DIR := library/boreale-link/agent
AGENT_VERSION ?= $(shell sed -n 's/^set(VERSION_\(MAJOR\|MINOR\|ALTER\) "\([0-9]*\)").*/\2/p' CMakeLists.txt | paste -sd.)
# The agent's full build, what tells two builds of one version apart (the
# agent publishes it as versions.agent_build): the app's own, with the same
# rules as its version badge. A release: "1.4.0+<commit>"; any other build:
# "<the release it leads to>-dev[.<pull request>]+<commit>". The environment is
# CI's (PLAYGUARD_COMMIT, _PR, _RELEASE, _NEXT_VERSION: build.yml); without it,
# the checkout's commit and the version of CMakeLists.txt.
AGENT_COMMIT := $(shell c='$(PLAYGUARD_COMMIT)'; [ -n "$$c" ] || c=$$(git rev-parse HEAD 2>/dev/null); printf %s "$$c" | cut -c1-7)
AGENT_LEADS_TO := $(if $(PLAYGUARD_NEXT_VERSION),$(PLAYGUARD_NEXT_VERSION),$(AGENT_VERSION))
ifeq ($(PLAYGUARD_RELEASE),1)
AGENT_BUILD ?= $(AGENT_VERSION)$(if $(AGENT_COMMIT),+$(AGENT_COMMIT))
else
AGENT_BUILD ?= $(AGENT_LEADS_TO)-dev$(if $(PLAYGUARD_PR),.$(PLAYGUARD_PR))$(if $(AGENT_COMMIT),+$(AGENT_COMMIT))
endif
agent:
	@$(MAKE) --no-print-directory -C $(AGENT_DIR) AGENT_VERSION=$(AGENT_VERSION) AGENT_BUILD=$(AGENT_BUILD)

dist-agent: agent
	@echo making agent dist ...
	@rm -rf out-agent/ boreale-link.zip
	@mkdir -p out-agent/atmosphere/contents/$(AGENT_TID)/flags
	@cp $(AGENT_DIR)/out/boreale-link.nsp out-agent/atmosphere/contents/$(AGENT_TID)/exefs.nsp
	@touch out-agent/atmosphere/contents/$(AGENT_TID)/flags/boot2.flag
	@printf '{\n  "name": "Boreale Link",\n  "tid": "%s",\n  "requires_reboot": false\n}\n' $(AGENT_TID) \
		> out-agent/atmosphere/contents/$(AGENT_TID)/toolbox.json
	@cp LICENSE out-agent/atmosphere/contents/$(AGENT_TID)/LICENSE.txt
	@cd out-agent && $(ZIP_TREE) ../boreale-link.zip

desktop:
	@cmake -B $(DESKTOP) -S . -DAURORE_PLATFORM=DESKTOP -DCMAKE_BUILD_TYPE=Release $(CMAKE_ARGS)
	@cmake --build $(DESKTOP) -j $(JOBS)

# The web simulator (web/README.md). cmake found by the shell: emsdk_env.sh
# puts Emscripten's folder on the PATH, whose cmake/ folder make would run.
web:
	@emcmake cmake -B $(WEB) -S . -DCMAKE_BUILD_TYPE=Release $(CMAKE_ARGS)
	@"$$(command -v cmake)" --build $(WEB) -j $(JOBS)

web-serve: web
	@python3 web/serve.py $(WEB)/simulator 8000

# Host tests: one program per suite, built straight from its sources (no
# object files, so gcov's .gcno/.gcda sit next to the program in
# build/host-tests/). A suite is three variables: <name>_SRC (its sources,
# the test last), <name>_FLAGS (the standard, defines, include paths; a C++
# suite without one gets TEST_CXXFLAGS) and an optional <name>_LIBS; the test
# source's suffix picks the compiler. One more when needed: <name>_ARGS (what
# the program is run with).
# `make test` builds and runs every suite in parallel (JOBS) and keeps going
# when one fails, so a run reports every failing suite, not the first: each
# suite's output is in build/host-tests/<name>.log, and <name>.ok marks a
# passed one (CI reads both for the job summary).

# C: the service layer (source/core) against the fake <switch.h> of each
# suite (-DNX_HOST_TEST), and the C helpers of source/util.
pctl_SRC   := $(PG)/core/pctl_ops.c $(PG)/core/pctl_dump.c $(PG)/core/pure.c $(PG)/core/rescue.c $(KIT)/core/write_guard.c library/boreale-link/source/bl_trace.c tests/pctl_session/test.c
pctl_FLAGS := -std=gnu11 -DNX_HOST_TEST -Itests/pctl_session -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT) -Ilibrary/boreale-link/source
time_SRC   := $(PG)/core/time_ops.c $(KIT)/core/local_time.c $(KIT)/core/calendar.c $(KIT)/core/write_guard.c library/boreale-link/source/bl_trace.c tests/time_ops/test.c
time_FLAGS := -std=gnu11 -DNX_HOST_TEST -Itests/time_ops -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT) -Ilibrary/boreale-link/source
sysinfo_SRC   := $(KIT)/core/sysinfo.c $(PG)/core/pure.c tests/sysinfo/test.c
sysinfo_FLAGS := -std=gnu11 -DNX_HOST_TEST -Itests/sysinfo -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
gamecheck_SRC   := source/core/gamecheck.c source/core/gamecheck_rules.c $(KIT)/core/nacp.c $(KIT)/core/nacp_read.c $(KIT)/core/write_guard.c tests/gamecheck/test.c
gamecheck_FLAGS := -std=gnu11 -DNX_HOST_TEST -Itests/gamecheck -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
gamecheck_LIBS  := -lz
console_info_SRC   := $(PG)/core/console_info_pure.c tests/console_info/test.c
console_info_FLAGS := -std=gnu11 -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT) -Ilibrary/boreale-link/source
rescue_SRC   := $(PG)/core/rescue.c tests/rescue/test.c
rescue_FLAGS := -std=c11 -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
gate_screen_SRC   := source/core/gate_screen.c source/core/gate_text.c extern/stb/pg_stb.c tests/gate_screen/test.c
gate_screen_FLAGS := -std=gnu11 -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT) -Iextern/stb -isystem library/aurore/library/include
gate_screen_LIBS  := -lm
rescue_page_SRC   := source/util/rescue_page.cpp extern/qrcodegen/qrcodegen.cpp tests/rescue_page/test.cpp
rescue_page_FLAGS := $(TEST_CXXFLAGS) -Isource -isystem extern/qrcodegen
gate_SRC   := source/core/gate.c tests/gate/test.c
gate_FLAGS := -std=gnu11 -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
core_log_SRC   := tests/core_log/test.c
core_log_FLAGS := -std=gnu11 -Isource/core
atomic_file_SRC   := tests/atomic_file/test.c
atomic_file_FLAGS := -std=gnu11 -D_DEFAULT_SOURCE -Isource/core
hbl_lock_SRC   := source/core/hbl_lock.c tests/hbl_lock/test.c
hbl_lock_FLAGS := -std=gnu11 -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
forwarder_pack_SRC   := source/core/forwarder_pack.c tests/forwarder_pack/test.c
forwarder_pack_FLAGS := -std=c11 -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
playlog_SRC   := $(PG)/util/playlog.c tests/playlog/test.c
playlog_FLAGS := -std=c11 -I$(PG)/util -I$(KIT)/util -I$(KIT)
playstats_SRC   := $(PG)/core/playstats_logic.c $(KIT)/core/nacp.c tests/playstats/test.c
playstats_FLAGS := -std=gnu11 -DNX_HOST_TEST -Itests/playstats -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
playstats_LIBS  := -lz

# C++: the UI-free helpers and flow logic (source/util, source/action), by
# default with TEST_CXXFLAGS (a <name>_FLAGS only where a suite differs).
# Aurore's headers (nlohmann/json) as system headers: their warnings are not
# PlayGuard's (clang 22 deprecates json.hpp's literal operators, under -Werror).
# util/date stands on core/calendar.c: a suite that links it builds that C
# file too (its <name>_CSRC, without having to say so).
TEST_CXXFLAGS   := -std=c++23 -Isource -I$(PG) -I$(PG)/core -I$(KIT) -Ilibrary/boreale-link/source -isystem library/aurore/library/include
CALENDAR_C      := $(KIT)/core/calendar.c
# Aurore's Cadran (library/aurore): the look's helpers PlayGuard tests here.
C := library/aurore/library/lib/cadran
CALENDAR_CFLAGS := -std=gnu11 -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
# The header-only helpers: utf8, emoji, text, json_util.
prodinfo_SRC   := $(KIT)/util/paths.cpp source/util/prodinfo.cpp tests/prodinfo/test.cpp
pt_logic_SRC   := source/action/pt_logic.cpp source/util/week_start.cpp $(KIT)/util/date.cpp tests/pt_logic/test.cpp
pin_lock_logic_SRC   := source/action/pin_lock_logic.cpp tests/pin_lock_logic/test.cpp
session_pause_logic_SRC   := source/action/session_pause_logic.cpp tests/session_pause_logic/test.cpp
break_logic_SRC   := source/action/break_logic.cpp source/util/rules_file.cpp tests/break_logic/test.cpp
screen_name_logic_SRC   := source/action/screen_name_logic.cpp tests/screen_name_logic/test.cpp
console_lock_logic_SRC   := source/action/console_lock_logic.cpp tests/console_lock_logic/test.cpp
history_logic_SRC   := $(KIT)/util/date.cpp source/action/history_logic.cpp tests/history_logic/test.cpp
self_test_logic_SRC   := source/action/self_test_logic.cpp tests/self_test_logic/test.cpp
gate_tally_SRC   := $(KIT)/util/date.cpp source/util/gate_tally.cpp tests/gate_tally/test.cpp
timer_health_logic_SRC   := source/action/timer_health_logic.cpp tests/timer_health_logic/test.cpp
notice_logic_SRC   := $(KIT)/util/date.cpp source/action/notice_logic.cpp tests/notice_logic/test.cpp
week_start_SRC   := source/util/week_start.cpp tests/week_start/test.cpp
week_budget_logic_SRC   := $(KIT)/util/date.cpp source/util/week_start.cpp source/action/week_budget_logic.cpp source/util/rules_file.cpp tests/week_budget_logic/test.cpp
rules_file_SRC   := source/util/rules_file.cpp tests/rules_file/test.cpp
sys_updates_SRC   := source/util/sys_updates.cpp tests/sys_updates/test.cpp
sys_updates_FLAGS := $(TEST_CXXFLAGS) -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
sys_updates_CSRC  := $(PG)/core/console_info_pure.c library/boreale-link/source/bl_latest.c library/boreale-link/source/bl_kv.c
sys_updates_CFLAGS := -std=gnu11 -Ilibrary/boreale-link/source -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
# The network half twice from one test: -D__SWITCH__ for the console's path
# (a fake http::redirect in the test), without it for the desktop's simulation.
sys_updates_net_SRC   := source/util/sys_updates.cpp source/util/sys_updates_net.cpp tests/sys_updates_net/test.cpp
sys_updates_net_FLAGS := -std=c++23 -Isource -I$(PG) -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT) -Itests/sysinfo -isystem library/aurore/library/include -D__SWITCH__ -Ilibrary/boreale-link/source
sys_updates_net_CSRC  := $(PG)/core/console_info_pure.c library/boreale-link/source/bl_latest.c library/boreale-link/source/bl_kv.c
sys_updates_net_CFLAGS := -std=gnu11 -Ilibrary/boreale-link/source -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
sys_updates_sim_SRC   := source/util/sys_updates.cpp source/util/sys_updates_net.cpp $(KIT)/sim/sim_net.cpp $(KIT)/sim/sim_env.cpp $(KIT)/util/paths.cpp tests/sys_updates_net/test.cpp
sys_updates_sim_FLAGS := $(TEST_CXXFLAGS) -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
sys_updates_sim_CSRC  := $(PG)/core/console_info_pure.c library/boreale-link/source/bl_latest.c library/boreale-link/source/bl_kv.c
sys_updates_sim_CFLAGS := -std=gnu11 -Ilibrary/boreale-link/source -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
agent_latest_SRC   := $(KIT)/util/paths.cpp source/util/agent_latest.cpp tests/agent_latest/test.cpp
agent_latest_CSRC  := library/boreale-link/source/bl_latest.c library/boreale-link/source/bl_kv.c
agent_latest_CFLAGS := -std=gnu11 -Ilibrary/boreale-link/source
dns_hosts_SRC   := source/util/dns_hosts.cpp tests/dns_hosts/test.cpp
ntp_lookup_SRC   := source/util/ntp_client.cpp source/util/lingering.cpp $(KIT)/sim/sim_net.cpp $(KIT)/sim/sim_env.cpp $(KIT)/util/paths.cpp tests/ntp_lookup/test.cpp
ntp_lookup_FLAGS := $(TEST_CXXFLAGS) -Isource/core -I$(KIT)/core -pthread
ntp_lookup_CSRC  := library/boreale-link/source/bl_ntp.c library/boreale-link/source/bl_trace.c
ntp_lookup_CFLAGS := -std=gnu11 -Ilibrary/boreale-link/source
doc_buffer_SRC   := tests/doc_buffer/test.cpp
refresh_gate_SRC   := tests/refresh_gate/test.cpp
file_limit_SRC   := $(KIT)/util/paths.cpp source/util/file_limit.cpp tests/file_limit/test.cpp
app_build_SRC   := source/util/app_build.cpp tests/app_build/test.cpp
sys_notes_SRC   := $(KIT)/util/date.cpp $(C)/util/safe_text.cpp $(C)/util/markdown.cpp $(KIT)/util/update.cpp source/util/sys_updates.cpp source/util/sys_notes.cpp tests/sys_notes/test.cpp
sys_notes_FLAGS := $(TEST_CXXFLAGS) -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
sys_notes_CSRC  := $(CALENDAR_C) $(PG)/core/console_info_pure.c library/boreale-link/source/bl_latest.c library/boreale-link/source/bl_kv.c
sys_notes_CFLAGS := $(CALENDAR_CFLAGS) -Ilibrary/boreale-link/source
rules_store_SRC   := $(KIT)/util/paths.cpp source/util/rules_file.cpp source/util/rules_store.cpp tests/rules_store/test.cpp
nintendo_dns_SRC   := $(KIT)/util/paths.cpp source/util/dns_hosts.cpp source/action/nintendo_dns.cpp tests/nintendo_dns/test.cpp
nintendo_dns_FLAGS := -Itests/nintendo_dns/stub $(TEST_CXXFLAGS)
ntp_client_SRC   := source/util/ntp_client.cpp source/util/lingering.cpp $(KIT)/sim/sim_net.cpp $(KIT)/sim/sim_env.cpp $(KIT)/util/paths.cpp tests/ntp_client/test.cpp
ntp_client_CSRC  := library/boreale-link/source/bl_ntp.c library/boreale-link/source/bl_trace.c library/boreale-link/source/bl_net.c
sys_notes_net_SRC   := $(KIT)/util/date.cpp $(C)/util/safe_text.cpp $(C)/util/markdown.cpp $(KIT)/util/update.cpp source/util/sys_updates.cpp source/util/sys_notes.cpp source/util/sys_notes_net.cpp tests/sys_notes_net/test.cpp
sys_notes_net_FLAGS := $(TEST_CXXFLAGS) -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT) -Itests/sysinfo -D__SWITCH__
sys_notes_net_CSRC  := $(CALENDAR_C) $(PG)/core/console_info_pure.c library/boreale-link/source/bl_latest.c library/boreale-link/source/bl_kv.c
sys_notes_net_CFLAGS := $(CALENDAR_CFLAGS) -Ilibrary/boreale-link/source -Itests/sysinfo
sys_notes_sim_SRC   := $(KIT)/util/date.cpp $(C)/util/safe_text.cpp $(C)/util/markdown.cpp $(KIT)/util/update.cpp source/util/sys_updates.cpp source/util/sys_notes.cpp source/util/sys_notes_net.cpp $(KIT)/sim/sim_net.cpp $(KIT)/sim/sim_env.cpp $(KIT)/util/paths.cpp tests/sys_notes_net/test.cpp
sys_notes_sim_FLAGS := $(TEST_CXXFLAGS) -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
sys_notes_sim_CSRC  := $(sys_notes_net_CSRC)
sys_notes_sim_CFLAGS := $(sys_notes_net_CFLAGS)
offline_clock_logic_SRC   := source/action/offline_clock_logic.cpp tests/offline_clock_logic/test.cpp
clock_logic_SRC   := source/action/clock_logic.cpp tests/clock_logic/test.cpp
icon_logic_SRC   := source/action/icon_logic.cpp tests/icon_logic/test.cpp
games_logic_SRC   := source/action/games_logic.cpp tests/games_logic/test.cpp
system_titles_SRC   := source/util/system_titles.cpp tests/system_titles/test.cpp
titles_SRC   := source/util/titles.cpp tests/titles/test.cpp
titles_CSRC  := $(PG)/sync/sync_titles.c
titles_CFLAGS := -std=gnu11 -I$(PG)/sync -I$(PG) -I$(KIT) -I$(KIT)/core -Isource/core -I$(PG)/core -Ilibrary/boreale-link/source
sync_icons_logic_SRC   := source/action/sync_icons_logic.cpp tests/sync_icons_logic/test.cpp
sync_icons_logic_CSRC  := $(PG)/sync/sync_icons.c
sync_icons_logic_CFLAGS := -std=gnu11 -I$(PG)/sync -I$(PG) -Ilibrary/boreale-link/source
outside_change_logic_SRC   := $(KIT)/util/date.cpp source/action/outside_change_logic.cpp tests/outside_change_logic/test.cpp
backup_SRC   := $(KIT)/util/paths.cpp source/util/app_paths.cpp source/util/backup.cpp source/util/forwarders.cpp tests/backup/test.cpp
backup_logic_SRC   := $(KIT)/util/paths.cpp source/util/app_paths.cpp source/util/backup.cpp source/util/forwarders.cpp source/util/pt_block.cpp source/action/backup_logic.cpp tests/backup_logic/test.cpp
table_export_SRC   := $(KIT)/util/paths.cpp $(KIT)/util/zip_write.cpp source/util/table_export.cpp source/util/table_export_csv.cpp source/util/table_export_json.cpp source/util/table_export_xlsx.cpp source/util/table_export_pdf.cpp tests/table_export/test.cpp
table_export_LIBS  := -lz
config_SRC   := $(KIT)/util/paths.cpp source/util/app_paths.cpp $(KIT)/util/date.cpp source/util/config.cpp tests/config/test.cpp
profiles_SRC   := $(KIT)/util/paths.cpp source/util/app_paths.cpp source/util/profiles.cpp tests/profiles/test.cpp
forwarders_SRC    := $(KIT)/util/paths.cpp source/util/nro.cpp source/util/forwarders.cpp source/util/forwarder_icon.cpp source/util/forwarder_library.cpp source/util/forwarder_gate.cpp $(KIT)/util/patches.cpp source/action/forwarders_logic.cpp tests/forwarders/test.cpp
forwarders_FLAGS  := $(TEST_CXXFLAGS) -isystem library/aurore/library/include/aurore/extern/nanovg -isystem extern/stb
forwarders_CSRC   := tests/forwarders/stb.c extern/stb/stb_image_write.c source/core/gate.c $(KIT)/core/calendar.c
forwarders_CFLAGS := -std=gnu11 -w -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT) -isystem library/aurore/library/include/aurore/extern/nanovg -isystem extern/stb
forwarders_LIBS   := -lm
forwarder_rules_logic_SRC   := $(KIT)/util/paths.cpp source/util/forwarders.cpp $(KIT)/util/patches.cpp $(KIT)/util/date.cpp source/util/gate_tally.cpp source/action/forwarders_logic.cpp source/action/forwarder_rules_logic.cpp tests/forwarder_rules_logic/test.cpp
forwarder_rules_logic_CSRC   := source/core/gate.c $(KIT)/core/calendar.c
forwarder_rules_logic_CFLAGS := -std=gnu11 -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
pt_block_SRC   := $(KIT)/util/paths.cpp source/util/app_paths.cpp source/util/pt_block.cpp tests/pt_block/test.cpp
history_SRC   := $(KIT)/util/paths.cpp source/util/history.cpp tests/history/test.cpp
log_upload_SRC   := $(KIT)/util/paths.cpp source/util/app_paths.cpp source/util/pt_log.cpp source/util/pt_block.cpp $(KIT)/util/log_files.cpp $(KIT)/util/log_upload.cpp source/util/pt_upload.cpp tests/log_upload/test.cpp
# A secret sealed for this console: AES and HMAC, and the console's key
# (the desktop build's random one: sim/sim_device_key.cpp).
SECRET_BOX := $(KIT)/util/secret_box.cpp $(KIT)/util/aes.cpp $(KIT)/sim/sim_device_key.cpp
# The download and its resume: without PLAYGUARD_SIM_DEV_BUILDS the desktop
# build takes the console's path, here against a fake http::download and
# http::redirect in the test (-D__SWITCH__ would reach date.cpp's switch.h).
play_cache_SRC   := source/util/play_cache.cpp tests/play_cache/test.cpp
game_cache_SRC   := source/util/game_cache.cpp tests/game_cache/test.cpp
game_cache_CSRC   := source/core/gamecheck_rules.c
game_cache_CFLAGS := -std=gnu11 -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
activity_summary_SRC   := $(KIT)/util/date.cpp source/util/activity_history.cpp source/util/activity_summary.cpp tests/activity_summary/test.cpp
activity_history_SRC   := $(KIT)/util/date.cpp source/util/activity_history.cpp tests/activity_history/test.cpp
activity_archive_SRC   := $(KIT)/util/date.cpp $(KIT)/util/paths.cpp source/util/activity_log.cpp source/util/activity_archive.cpp tests/activity_archive/test.cpp
activity_log_SRC   := $(KIT)/util/date.cpp source/util/activity_log.cpp tests/activity_log/test.cpp
# PlayGuard's text helpers that only translate, over
# Cadran's ui/tr.hpp stand-in for Aurore's getStr (the
# catalogs read by the test).
format_text_SRC   := source/ui/play_text.cpp $(C)/ui/format_text.cpp tests/format_text/test.cpp
format_text_FLAGS := $(TEST_CXXFLAGS) -DAURORE_CADRAN_HOST_I18N
contrast_SRC      := tests/contrast/test.cpp
forwarders_text_SRC   := $(KIT)/util/paths.cpp source/util/forwarders.cpp $(KIT)/util/patches.cpp source/action/forwarders_logic.cpp source/action/forwarders_text.cpp tests/forwarders_text/test.cpp
forwarders_text_FLAGS := $(format_text_FLAGS)
forwarders_text_CSRC   := $(KIT)/core/calendar.c
forwarders_text_CFLAGS := -std=gnu11 -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
# Aurore's own string tables (core/i18n.cpp), read from other threads while
# the language changes: built from the submodule as it is.
i18n_threads_SRC   := library/aurore/library/lib/core/i18n.cpp library/aurore/library/lib/core/util.cpp \
                      library/aurore/library/lib/core/hooks.cpp library/aurore/library/lib/core/logger.cpp \
                      tests/i18n_threads/test.cpp
i18n_threads_FLAGS := -std=c++23 -isystem library/aurore/library/include \
                      $(addprefix -isystem library/aurore/library/,include/aurore/extern include/aurore/extern/nanovg \
                        include/aurore/extern/tinyxml2 lib/extern/tweeny/include lib/extern/yoga) \
                      -DAURORE_RESOURCES='"./"'
i18n_threads_LIBS  := -pthread
game_check_text_SRC   := source/action/game_check_text.cpp tests/game_check_text/test.cpp
game_check_text_CSRC   := source/core/gamecheck_rules.c
game_check_text_CFLAGS := -std=gnu11 -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
rating_logic_SRC   := source/action/rating_logic.cpp tests/rating_logic/test.cpp
schedule_logic_SRC   := source/action/schedule_logic.cpp $(KIT)/util/date.cpp tests/schedule_logic/test.cpp
agent_finals_logic_SRC   := source/action/agent_finals_logic.cpp tests/agent_finals_logic/test.cpp
pt_log_SRC   := $(KIT)/util/paths.cpp source/util/app_paths.cpp source/util/pt_log.cpp tests/pt_log/test.cpp
# A C source a C++ suite links (clang++ refuses to build a .c as C++).
# The desktop and web simulators' console (source/sim/*.c, sim_state.h) and
# their PLAYGUARD_SIM_* variables (core/sim_env.h), with the console-free
# parts of the service layer they share with the console.
sim_backend_SRC    := source/sim/sim_hmac.cpp $(KIT)/sim/sim_env.cpp $(KIT)/sim/sim_platform.cpp source/sim/sim_forwarder.cpp source/sim/sim_album.cpp source/util/forwarder_icon.cpp source/util/forwarders.cpp $(KIT)/util/paths.cpp $(KIT)/util/sha256.cpp source/util/nro.cpp tests/sim_backend/test.cpp
sim_backend_CSRC   := $(KIT)/sim/sim_sysinfo.c $(KIT)/sim/sim_local_time.c $(addprefix source/sim/,sim_state.c sim_games.c sim_pctl.c sim_time.c sim_playstats.c sim_gamecheck.c) \
                      $(PG)/core/pure.c source/core/forwarder_pack.c $(PG)/core/rescue.c $(KIT)/core/calendar.c $(KIT)/core/write_guard.c $(PG)/util/playlog.c \
                      tests/forwarders/stb.c extern/stb/stb_image_write.c
# Atomic coverage counters: the suite runs the same code from several threads
# at once, and gcov's plain counters then come out wrong (negative ones, that
# gcovr refuses).
sim_backend_FLAGS  := $(TEST_CXXFLAGS) -fprofile-update=atomic -isystem library/aurore/library/include/aurore/extern/nanovg -isystem extern/stb
sim_backend_CFLAGS := -std=gnu11 -Isource -I$(PG) -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT) -fprofile-update=atomic -isystem library/aurore/library/include/aurore/extern/nanovg -isystem extern/stb
sim_backend_LIBS   := -pthread -lm
# A whole text read as a number (header only).
log_files_SRC   := $(KIT)/util/paths.cpp source/util/nand.cpp $(KIT)/util/log_files.cpp source/util/data_move.cpp tests/log_files/test.cpp
modules_SRC   := $(KIT)/util/paths.cpp $(KIT)/util/sha256.cpp $(KIT)/util/sysmodule.cpp source/util/modules.cpp tests/modules/test.cpp
# The remote link's files on the SD card, with its C parts (built by $(CC):
# g++ would build a .c as C++).
sync_files_SRC   := $(KIT)/util/date.cpp $(KIT)/util/paths.cpp source/util/app_paths.cpp source/util/config.cpp source/util/profiles.cpp source/util/sync_files.cpp tests/sync_files/test.cpp
sync_files_CSRC  := $(CALENDAR_C) library/boreale-link/source/bl_log.c library/boreale-link/source/bl_kv.c library/boreale-link/source/bl_link_conf.c library/boreale-link/source/bl_agent_conf.c library/boreale-link/source/bl_app.c $(PG)/sync/sync_conf.c $(PG)/sync/sync_records.c
sync_files_CFLAGS := -std=gnu11 -I$(PG)/sync -I$(PG) -Ilibrary/boreale-link/source -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)

# C: the remote link ($(PG)/sync/) and the agent sysmodule's core. sync_core
# writes the documents it builds (_ARGS: where) for tools/check_sync_json.py.
sync_core_SRC   := $(SYNC_PURE) tests/sync_core/test.c
sync_core_FLAGS := -std=gnu11 -I$(PG)/sync -I$(PG) -Ilibrary/boreale-link/source -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
sync_core_ARGS  := $(TESTOUT)/sync
sync_exec_SRC   := $(PG)/core/pctl_ops.c $(PG)/core/pure.c $(PG)/core/rescue.c $(KIT)/core/write_guard.c $(PG)/sync/sync_exec.c $(PG)/sync/sync_records.c $(PG)/sync/sync_apply.c library/boreale-link/source/bl_kv.c library/boreale-link/source/bl_jread.c library/boreale-link/source/bl_link_conf.c $(PG)/sync/sync_conf.c $(PG)/sync/sync_state.c $(PG)/sync/sync_titles.c library/boreale-link/source/bl_json.c tests/sync_exec/test.c library/boreale-link/source/bl_trace.c
sync_exec_FLAGS := -std=gnu11 -DNX_HOST_TEST -Itests/pctl_session -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT) -I$(PG)/sync -I$(PG) -Ilibrary/boreale-link/source
sync_engine_SRC   := $(SYNC_PURE) library/boreale-link/source/mqtt_client.c library/boreale-link/source/bl_session.c library/boreale-link/source/bl_trace.c $(PG)/sync/sync_engine.c tests/sync_engine/test.c
sync_engine_FLAGS := -std=gnu11 -I$(PG)/sync -I$(PG) -Ilibrary/boreale-link/source -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT)
agent_SRC   := library/boreale-link/agent/source/agent_core.c library/boreale-link/source/bl_kv.c library/boreale-link/source/bl_link_conf.c $(PG)/sync/sync_conf.c $(PG)/sync/sync_records.c tests/agent/test.c
agent_FLAGS := -std=gnu11 -I$(PG)/sync -I$(PG) -Ilibrary/boreale-link/source -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT) -Ilibrary/boreale-link/agent/source
agent_relay_SRC   := library/boreale-link/agent/source/agent_relay.c library/boreale-link/source/bl_relay.c library/boreale-link/source/bl_app.c library/boreale-link/source/bl_kv.c tests/agent_relay/test.c
agent_relay_FLAGS := $(agent_FLAGS)
# The agent's link against a real broker (mosquitto; skipped without it, REQUIRE_MOSQUITTO makes that a failure).
agent_e2e_SRC   := $(SYNC_PURE) library/boreale-link/source/mqtt_client.c library/boreale-link/source/bl_session.c library/boreale-link/source/bl_net.c library/boreale-link/source/bl_relay.c library/boreale-link/source/bl_trace.c library/boreale-link/source/bl_log.c $(PG)/sync/sync_engine.c library/boreale-link/agent/source/agent_relay.c tests/agent_e2e/test.c
agent_e2e_FLAGS := $(agent_FLAGS) -D_GNU_SOURCE

TESTS := $(sort $(patsubst %_SRC,%,$(filter %_SRC,$(.VARIABLES))))
TEST_PROGRAMS := $(addprefix $(TESTOUT)/,$(TESTS))
TEST_OKS := $(addsuffix .ok,$(TEST_PROGRAMS))
# Every header: a suite is rebuilt when one changes (coarse, but a suite
# compiles in seconds and CI always starts cold).
TEST_HEADERS := $(wildcard tests/*.h tests/*.hpp tests/*/*.h source/*.hpp source/*/*.h source/*/*.hpp sysmodule/*/source/*.h)

$(TESTOUT):
	@mkdir -p $@

# make only compares dates: this file is rewritten when the compiler or the
# flags change (CC=clang, SAN=, COV=--coverage), so the suites are rebuilt.
TEST_FLAGS_FILE := $(TESTOUT)/flags
$(TEST_FLAGS_FILE): FORCE | $(TESTOUT)
	@echo "$(CC) $(CXX) $(CWARN)" | cmp -s - $@ || echo "$(CC) $(CXX) $(CWARN)" > $@
FORCE:

# The suite's program. Second expansion: the pattern's stem names the
# variables above.
.SECONDEXPANSION:
# An optional <name>_CSRC (C files, with <name>_CFLAGS) is built by $(CC)
# into <name>.<file>.o each and linked into a C++ suite; one that links
# util/date.cpp gets CALENDAR_C (with CALENDAR_CFLAGS) when it names none.
test_flags  = $(or $($1_FLAGS),$(if $(filter %.cpp,$($1_SRC)),$(TEST_CXXFLAGS)))
test_csrc   = $(or $($1_CSRC),$(if $(filter $(KIT)/util/date.cpp,$($1_SRC)),$(CALENDAR_C)))
test_cflags = $(if $($1_CSRC),$($1_CFLAGS),$(CALENDAR_CFLAGS))
test_cobj   = $(TESTOUT)/$1.$(basename $(notdir $2)).o
test_cobjs  = $(foreach c,$(call test_csrc,$1),$(call test_cobj,$1,$c))
$(TEST_PROGRAMS): $(TESTOUT)/%: $$($$*_SRC) $$(call test_csrc,$$*) $(TEST_HEADERS) $(TEST_FLAGS_FILE) | $(TESTOUT)
	$(foreach c,$(call test_csrc,$*),$(CC) $(call test_cflags,$*) $(CWARN) -c $c -o $(call test_cobj,$*,$c) &&) true
	$(if $(filter %.cpp,$($*_SRC)),$(CXX),$(CC)) $(call test_flags,$*) $(CWARN) $($*_SRC) $(call test_cobjs,$*) $($*_LIBS) -o $@

$(TESTOUT)/sync:
	@mkdir -p $@
$(TESTOUT)/sync_core.ok: | $(TESTOUT)/sync

# Running it: the output goes to <name>.log and the terminal; <name>.ok only
# when it passed.
$(TEST_OKS): $(TESTOUT)/%.ok: $(TESTOUT)/%
	@rm -f $@
	@$< $($*_ARGS) > $<.log 2>&1; r=$$?; cat $<.log; if [ $$r -eq 0 ]; then touch $@; else echo "$*: exit status $$r" >&2; exit $$r; fi

test:
	@test -f $(JSON_HPP) || { echo "Aurore is missing (nlohmann/json for the tests): run git submodule update --init"; exit 1; }
	@rm -f $(TEST_OKS)
	@$(MAKE) --no-print-directory -k $(if $(findstring -j,$(MAKEFLAGS)),,-j$(JOBS)) -Otarget $(TEST_OKS)

# Fuzzing: one libFuzzer program per parser of outside data (tests/fuzz/,
# see tests/README.md), built by clang with ASan and UBSan, each run for
# FUZZ_SECONDS from the seed corpus in tests/fuzz/<name>/corpus (left as it
# is: what a run finds goes to build/fuzz/<name>.corpus), with the libFuzzer
# dictionary tests/fuzz/<name>/dict when there is one. In parallel like
# `make test`, all of them even when one fails; a crash leaves its input as
# build/fuzz/<name>-crash-* (replay it: build/fuzz/<name> <that file>). A
# target is <name>_FUZZ (its sources, the fuzz target last; a .c one makes
# it a C program), an optional <name>_FUZZ_CSRC (one C source a C++ target
# links), <name>_FUZZ_FLAGS and <name>_FUZZ_LIBS. A parser a suite tests
# takes that suite's sources: $(filter-out tests/%,$(<suite>_SRC)).
FUZZOUT      := $(BUILD)/fuzz
FUZZ_SECONDS ?= 30
FUZZ_CC      ?= clang
FUZZ_CXX     ?= clang++
FUZZ_SAN     := -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer -g -O1
FUZZ_CFLAGS  := -Wall -Wextra -Wshadow -Werror -D_GLIBCXX_ASSERTIONS $(FUZZ_SAN) -Itests/fuzz -Isource -I$(PG) -I$(PG)/core -I$(KIT) -isystem library/aurore/library/include
zip_read_FUZZ      := $(KIT)/util/zip_read.cpp tests/fuzz/zip_read/fuzz.cpp
zip_read_FUZZ_LIBS := -lz
changelog_FUZZ     := $(KIT)/util/date.cpp $(KIT)/util/changelog.cpp $(KIT)/util/update.cpp tests/fuzz/changelog/fuzz.cpp
changelog_FUZZ_CSRC := $(CALENDAR_C)
gate_nro_FUZZ      := source/core/gate.c tests/fuzz/gate_nro/fuzz.c
rescue_FUZZ        := $(filter-out tests/%,$(rescue_SRC)) tests/fuzz/rescue/fuzz.c
config_FUZZ        := $(filter-out tests/%,$(config_SRC)) tests/fuzz/config/fuzz.cpp
config_FUZZ_CSRC   := $(CALENDAR_C)
activity_log_FUZZ  := $(filter-out tests/%,$(activity_log_SRC)) tests/fuzz/activity_log/fuzz.cpp
activity_log_FUZZ_CSRC := $(CALENDAR_C)
game_cache_FUZZ    := $(filter-out tests/%,$(game_cache_SRC)) tests/fuzz/game_cache/fuzz.cpp
game_cache_FUZZ_CSRC := source/core/gamecheck_rules.c
play_cache_FUZZ    := $(filter-out tests/%,$(play_cache_SRC)) tests/fuzz/play_cache/fuzz.cpp
rules_file_FUZZ    := $(filter-out tests/%,$(rules_file_SRC)) tests/fuzz/rules_file/fuzz.cpp
dns_hosts_FUZZ     := $(filter-out tests/%,$(dns_hosts_SRC)) tests/fuzz/dns_hosts/fuzz.cpp
sys_notes_FUZZ     := $(filter-out tests/%,$(sys_notes_SRC)) tests/fuzz/sys_notes/fuzz.cpp
sys_notes_FUZZ_CSRC := tests/fuzz/sys_notes/csrc.c
sys_notes_FUZZ_FLAGS := -Ilibrary/boreale-link/source -I$(KIT) -I$(PG) -Isource/core -I$(PG)/core -I$(KIT)/core
FUZZERS := $(sort $(patsubst %_FUZZ,%,$(filter %_FUZZ,$(.VARIABLES))))
FUZZ_PROGRAMS := $(addprefix $(FUZZOUT)/,$(FUZZERS))
FUZZ_RUNS := $(addsuffix .run,$(FUZZ_PROGRAMS))

$(FUZZOUT):
	@mkdir -p $@

# Rebuilt when the Makefile changes too (the flags above).
$(FUZZ_PROGRAMS): $(FUZZOUT)/%: $$($$*_FUZZ) $$($$*_FUZZ_CSRC) tests/fuzz/fuzz.h $(TEST_HEADERS) Makefile | $(FUZZOUT)
	$(if $($*_FUZZ_CSRC),$(FUZZ_CC) -std=gnu11 $(FUZZ_CFLAGS) $($*_FUZZ_FLAGS) -c $($*_FUZZ_CSRC) -o $@.c.o)
	$(if $(filter %.c,$(lastword $($*_FUZZ))),$(FUZZ_CC) -std=gnu11 -Isource/core -I$(PG)/core -I$(KIT)/core -I$(KIT),$(FUZZ_CXX) -std=c++23) \
		$(FUZZ_CFLAGS) $($*_FUZZ_FLAGS) $($*_FUZZ) $(if $($*_FUZZ_CSRC),$@.c.o) $($*_FUZZ_LIBS) -o $@

# A run: its output in <name>.log, its final figures on the terminal (tagged
# with its name), and on a failure what it found, with the input libFuzzer
# saved. The paths are absolute: the config target works in a folder of its
# own (paths::data_dir() is relative).
$(FUZZ_RUNS): $(FUZZOUT)/%.run: $(FUZZOUT)/%
	@mkdir -p $<.corpus
	@rm -f $<-crash-* $<-leak-* $<-timeout-* $<-oom-*
	@$(abspath $<) -max_total_time=$(FUZZ_SECONDS) -timeout=10 -rss_limit_mb=2048 -print_final_stats=1 \
		$(if $(wildcard tests/fuzz/$*/dict),-dict=$(abspath tests/fuzz/$*/dict)) -artifact_prefix=$(abspath $<)- $(abspath $<.corpus) $(abspath tests/fuzz/$*/corpus) > $<.log 2>&1; r=$$?; \
		if [ $$r -eq 0 ]; then grep -E '^(Done|stat::(number_of_executed_units|new_units_added|peak_rss_mb))' $<.log; \
		else grep -v 'Uses:' $<.log | tail -n 40; fi | sed 's/^/[$*] /'; \
		if [ $$r -ne 0 ]; then echo "$*: the fuzzer stopped with status $$r: $$(ls $<-* 2>/dev/null | head -n 1)" >&2; exit $$r; fi

fuzz:
	@test -f $(JSON_HPP) || { echo "Aurore is missing (nlohmann/json for the config target): run git submodule update --init"; exit 1; }
	@$(MAKE) --no-print-directory -k $(if $(findstring -j,$(MAKEFLAGS)),,-j$(JOBS)) -Otarget $(FUZZ_RUNS)

check: test
	python3 tools/check_resources.py .
	python3 tools/check_sources.py --allow-unreleased-aurore .
	python3 tools/check_sync_json.py $(TESTOUT)/sync
	python3 tools/gen_compat.py . $(BUILD)/compat.json

clean:
	@echo clean ...
	@rm -rf $(BUILD) $(DESKTOP) $(WEB) out out-rescue out-agent $(TARGET).zip playguard-rescue.zip boreale-link.zip $(TARGET).nro $(TARGET).nacp $(TARGET).elf
	@$(MAKE) --no-print-directory -C sysmodule/rescue clean 2>/dev/null || true
	@$(MAKE) --no-print-directory -C $(AGENT_DIR) clean 2>/dev/null || true
	@$(MAKE) --no-print-directory -C forwarder clean 2>/dev/null || true
	@$(MAKE) --no-print-directory -C gate clean 2>/dev/null || true

nxlink: all
	nxlink $(BUILD)/$(TARGET).nro
