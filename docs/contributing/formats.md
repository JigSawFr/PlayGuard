# File and message formats

Part of the [contributor's guide](../../CONTRIBUTING.md).

Every format one version of PlayGuard (or the agent, the gate, the recovery
sysmodule, the Home Assistant integration) writes and another reads carries a
version: a rollback, a development build, the simulator or an agent left
behind all meet files from another version. The rule:

1. **A `schema` integer**, one named constant per format (`schema` in a JSON
   document, `schema=N` in a `key=value` file, magic + version + size in a
   binary, the protocol number of the IPC with the size of each structure
   checked at build time). Never a repeated literal.
2. **Adding a field keeps the schema; a field that changes meaning bumps it.**
3. **A reader skips what it does not know**: an unknown field is ignored, a
   newer `schema` is read as absent (defaults, the previous copy), never as an
   error. A missing `schema` counts as 1 for the files that existed before it.
   JSON readers use `json_util::newer_schema`.
4. **A file of a newer `schema` is never written over**: the app works in
   memory, or leaves the change unsaved.
5. **A rewrite keeps the keys it does not know**, so a rollback loses nothing.
6. **A document served to installed versions keeps its old schema
   published** next to the new one (`compat.json` and `compat-<N>.json`).
7. **Each reader is tested** with `schema` missing, newer (ignored, the file
   left as it is) and an unknown field (kept on rewrite).

## The formats

| Format | Written by → read by | Version | Newer | Unknown fields | Tests |
|---|---|---|---|---|---|
| `config.json` | `util/config.cpp` → itself; `core/gate.c` (language and theme only), the web simulator | `config::SCHEMA` 1 (the gate's copy: `GATE_CONFIG_SCHEMA`) | defaults in memory, never written; the gate reads it as absent | kept on save | `tests/config/`, `tests/gate/` |
| `nand/<system>/state.json` | `util/config.cpp` | `config::SCHEMA` 1 | defaults in memory, never written | kept on save | `tests/config/` |
| `nand/<system>/history.json` | `util/history.cpp` | `history::SCHEMA` 1 | read as empty, not put aside, never written (changes not recorded) | an entry's skipped | `tests/history/` |
| `nand/<system>/watch.json` | `action/outside_change_logic.cpp` | `outside_change_logic::SCHEMA` 1 | a fresh record, never saved | kept on save | `tests/outside_change_logic/` |
| `activity-daily` (a play-time history to exchange: a file to import, the *Journal par jour* export, the archive `nand/<system>/activity/<year>.json`) | `util/activity_log.cpp` → itself, a spreadsheet, another tool | `activity_log::SCHEMA` 1 (JSON; none before: 1; a CSV has none) | read as absent (`Status::Newer`, no row, the reason shown), never written over | skipped on read, kept on rewrite (the file's and each row's) | `tests/activity_log/` |
| `nand/<system>/forwarders.json` | `util/forwarders.cpp` | `forwarders::SCHEMA` 1 (none before: 1) | read as none, never written | kept on save (the file's and each entry's) | `tests/forwarders/` |
| web simulator's kept folder (IndexedDB, `keep=1`), file `web_schema` | `web/simulator.js` | `SimLogic.KEPT_SCHEMA` 1 (none before: 1) | read as empty, nothing saved | the files inside keep their own schema | `tests/web_page/` |
| `github_token` | `util/github_auth.cpp` | the `v1:` prefix of `util/secret_box` | another console's box, or one this version cannot open: signed out, the file left as it is | a plain token (an older version's) sealed where it lies | `tests/secret_box/` |
| `migrations.json` | `util/migrations.cpp` | `migrations::SCHEMA` 1 + `level` | a higher `level` brought back, nothing runs | skipped | `tests/migrations/` |
| `nand/<system>/backups/*.json` | `util/backup.cpp` | `backup::SCHEMA` 1 (`schema`; a file from before it has `"format": 1`, read as schema 1) | read as absent | skipped (a snapshot is never rewritten) | `tests/backup/` |
| `config/playguard/profiles/*.json` | `util/profiles.cpp` | `profiles::SCHEMA` 1 (none before: 1) | skipped in the list, never written over (saving it is refused) | kept on save | `tests/profiles/` |
| `nand/<system>/gate_tally.json` | `action/forwarder_rules.cpp` → `util/gate_tally.cpp` | `gate_tally::SCHEMA` 1 (none before: 1) | read as empty, never written | kept on save (the file's and each forwarder's entry) | `tests/gate_tally/` |
| `play_timer/block.json` (the reference block of *Developer*) | `util/pt_block.cpp` | `pt_block::SCHEMA` 1 (none before: 1; `format` names the file's kind) | read as absent, never written over | kept on save | `tests/pt_block/` |
| `cache/sys_notes.json` (release notes) | `util/sys_notes.cpp` | `sys_notes::CACHE_SCHEMA` 1 (none before: 1) | read as absent, fetched again | — | `tests/sys_notes/` |
| table exports (`.json`) | `util/table_export_json.cpp` → a spreadsheet, another tool | `table_export::detail::JSON_SCHEMA` 1 | — (an export is not read back) | — | `tests/table_export/` |
| `compat.json`, `compat-<N>.json` (release assets) | `tools/gen_compat.py` → `util/update.cpp` | `update::COMPAT_SCHEMA` 1; `compat.json` stays 1 forever | `compat-<COMPAT_SCHEMA>.json` fetched first, `compat.json` when missing or unreadable | skipped | `tests/update/` |
| `sync.conf` | `sync/sync_conf.c` (PlayGuard and the agent) | `SYNC_CONF_SCHEMA` 3 (none in the file: the current one, not 1) | read for the keys known (not the broker's: `link.conf`'s alone, a broker key left here is ignored and dropped by PlayGuard's next save), never written over (by either) | kept by `bl_kv` (up to `SYNC_EXTRA_MAX`; beyond that, or with a line too long to read, the file is not written) | `tests/sync_core/`, `tests/sync_files/` |
| `nand/<system>/sync/agent_events.log` | agent `main.c` → `util/sync_files.cpp` | the number of fields (10 or 11) | a line with more fields read for the known ones | an unreadable line kept in `agent_events.log.rejected` | `tests/sync_files/` |
| `nand/<system>/sync/titles.txt` | `util/titles.cpp` → `sync/sync_titles.c` (the agent) | none (one word per title) | an unknown kind read as `homebrew`: never published by its ID | — | `tests/sync_core/`, `tests/titles/` |
| `nand/<system>/sync/integration.json` | the agent or PlayGuard, as the integration sent it → `util/sync_files.cpp` | `sync_files::INTEGRATION_SCHEMA` 1 | kept, not read | skipped | `tests/sync_files/` |
| `nand/<system>/rules.json` (`breaks`: `{"interval":30,"pause":5}`, minutes; the agent rewrites it on an order from Home Assistant, so PlayGuard reads it again before each write, `action/breaks_flow`; `week_budget_min` and `week_first_day`, 0 = Sunday, absent = Monday for the agent, written by `action/week_budget_flow`, which reads it again before each write too) | `util/rules_file.cpp`, `util/rules_store.cpp` → the agent (`library/boreale-link`, `sync_rules`) | `rules_file::SCHEMA` 1 | read as no rules, never written over | kept on rewrite | `tests/rules_file/` |
| `nand/<system>/sync/week_ledger.txt` | the agent → `action/week_budget_logic.cpp` | `week_budget_logic::LEDGER_SCHEMA` 1 (`schema=1`) | read as empty, never written over | kept on rewrite | `tests/week_budget_logic/` |
| `nand/<system>/sync/nro_state.txt`, `agent_state.txt` | `sync/sync_records.c` | none | a missing `read_only` writes nothing | skipped | `tests/sync_files/`, `tests/agent/` |
| IPC `pg:agent` | `sync/agent_ipc.h` (PlayGuard ↔ agent) | `AGENT_PROTOCOL` 3; each structure's size checked at build time (`AGENT_SIZE_*`) | `AgentHello` / `AgentHelloReply` never change: the reply says the protocol, no session | — | `tests/agent/` |
| MQTT documents (`state`, `system`, `games`, `activity`, `names`, `week`, `event`) | `library/boreale-link/modules/playguard/sync/` → the Home Assistant integration | `SYNC_SCHEMA` 1 | the integration's repair issue | skipped | `tests/sync_core/`, `tools/check_sync_json.py` |
| MQTT orders (`<entity>/set`) | the integration → `sync/sync_engine.c` | `state`'s `schema` (the console announces what it accepts) | an unknown entity refused (`unknown_entity`), the order cleared | — | `tests/sync_engine/` |
| `gate_log.txt` | the gate (`core/gate_nx.c`) → `action/forwarder_rules_logic.cpp` | none | an unknown result kept as `other` (history: *Other change*) | — | `tests/gate/`, `tests/forwarder_rules_logic/` |
| Game and play-time caches (`cache/*.bin`) | `util/game_cache.cpp`, `util/play_cache.cpp` | magic + `VERSION` + structure size; the values the screens index with or add up are bounded on read | made again (a value out of range counts as damaged) | — | `tests/game_cache/`, `tests/play_cache/` |
| `play_timer/log.csv` | `util/pt_log.cpp` | its header | rotated | — | `tests/pt_log/` |
| Recovery reports and proof | `sysmodule/rescue` → `core/rescue.c` | label `playguard-rescue/2` | an older proof read as none | — | `tests/rescue/` |
| boreale.dev's `versions.json` (the site's menu of Boréale's sites) | `boreale-labs/boreale` → boreale-site's `read_versions()` (`library/boreale-site`) | `VERSIONS_SCHEMA` (1) | another schema or shape: no versions in the menu | — | boreale-site's `tests/` |

A format that changes meaning: bump its constant, keep reading the previous
schema where installed versions still write it, and update this table and the
format's own page ([`config.md`](../config.md),
[`sync-protocol.md`](../sync-protocol.md)).
