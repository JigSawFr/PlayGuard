// PlayGuard — what a game's facts mean (see gamecheck.h). No console calls:
// compiled for the Switch, the desktop simulator and the host tests.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "gamecheck.h"

#include <string.h>

u32 gamecheck_sysver_to_hos(u32 v)
{
    if (!v) return 0;
    return MAKEHOSVERSION((v >> 26) & 0x3F, (v >> 20) & 0x3F, (v >> 16) & 0xF);
}

// Each key generation and the first firmware with it (switchbrew, NCA:
// KeyGeneration). A new firmware with new keys adds a line.
static const struct { u8 key_generation; u8 major, minor, micro; } KEY_GENERATIONS[] = {
    { 0x00, 1, 0, 0 },  { 0x01, 1, 0, 0 },  { 0x02, 3, 0, 0 },  { 0x03, 3, 0, 1 },  { 0x04, 4, 0, 0 },  { 0x05, 5, 0, 0 },
    { 0x06, 6, 0, 0 },  { 0x07, 6, 2, 0 },  { 0x08, 7, 0, 0 },  { 0x09, 8, 1, 0 },  { 0x0A, 9, 0, 0 },
    { 0x0B, 9, 1, 0 },  { 0x0C, 12, 1, 0 }, { 0x0D, 13, 0, 0 }, { 0x0E, 14, 0, 0 }, { 0x0F, 15, 0, 0 },
    { 0x10, 16, 0, 0 }, { 0x11, 17, 0, 0 }, { 0x12, 18, 0, 0 }, { 0x13, 19, 0, 0 }, { 0x14, 20, 0, 0 },
    { 0x15, 21, 0, 0 }, { 0x16, 22, 0, 0 }, { 0x17, 23, 0, 0 },
};
#define KEY_GENERATION_COUNT (sizeof(KEY_GENERATIONS) / sizeof(KEY_GENERATIONS[0]))
// The last firmware the table is known to be complete for: on a newer one, a
// higher key generation may be fine.
#define KEY_TABLE_LAST_HOS MAKEHOSVERSION(23, 0, 1)

u8 gamecheck_max_key_generation(u32 hos)
{
    if (!hos || hos > KEY_TABLE_LAST_HOS) return 0;
    u8 max = 0;
    for (size_t i = 0; i < KEY_GENERATION_COUNT; i++) {
        const u32 first = MAKEHOSVERSION(KEY_GENERATIONS[i].major, KEY_GENERATIONS[i].minor, KEY_GENERATIONS[i].micro);
        if (first <= hos) max = KEY_GENERATIONS[i].key_generation;
    }
    return max;
}

u32 gamecheck_installed_version(const GameFacts *g)
{
    u32 v = g->has_base ? g->base_version : 0;
    if (g->has_patch && g->patch_version > v) v = g->patch_version;
    return v;
}

// The console wants a newer version than the one installed, and refuses to
// start the game for it (a version it only knows of is no problem).
static bool launch_version_stale(const GameFacts *g)
{
    return g->launch_checked && g->has_base && R_FAILED(g->launch_rc) &&
           g->launch_required > gamecheck_installed_version(g);
}

GameIssue gamecheck_classify(const GameFacts *g, u32 current_hos)
{
    // The list of contents itself failed: "nothing installed" is not known.
    if (g->check_failed && (g->meta_count == 0 || !g->has_base)) return GC_UNKNOWN;
    if (g->meta_count == 0) return GC_ARCHIVED;
    if (g->card_only) return GC_OK;   // the card is not inserted, or reads fine
    if (g->storage_unavailable) return GC_STORAGE_UNAVAILABLE;
    if (!g->has_base) return GC_NO_BASE;
    if (g->meta_missing || g->files_missing) return GC_FILES_MISSING;
    if (g->verified == GC_VERIFIED_CORRUPT) return GC_CORRUPT;
    // Checked intact since: the console's flag alone says no more.
    if (g->view_ok && (g->view_flags & GC_VIEW_NEEDS_VERIFY) && g->verified != GC_VERIFIED_INTACT) return GC_NEEDS_VERIFY;
    const u8 max_key = gamecheck_max_key_generation(current_hos);
    if (g->key_generation && max_key && g->key_generation > max_key) return GC_KEY_TOO_NEW;
    const u32 required = g->patch_required_hos > g->base_required_hos ? g->patch_required_hos : g->base_required_hos;
    if (required && current_hos && required > current_hos) return GC_FIRMWARE_TOO_OLD;
    if (g->ticket_missing) return GC_TICKET_MISSING;
    if (launch_version_stale(g)) return GC_LAUNCH_VERSION;
    if (R_FAILED(g->launch_rc)) return GC_LAUNCH_REFUSED;
    if (!g->control_ok) return GC_NO_CONTROL;
    // Last: a problem found is shown over a check that could not finish.
    if (g->check_failed) return GC_UNKNOWN;
    return GC_OK;
}

u32 gamecheck_actions(const GameFacts *g, GameIssue issue)
{
    if (issue == GC_OK || issue == GC_STORAGE_UNAVAILABLE || issue >= GC_ISSUE_COUNT) return 0;
    // Nothing is known of it: a check again, never a removal.
    if (issue == GC_UNKNOWN) return g->has_base ? GA_VERIFY : 0;
    u32 actions = GA_REMOVE;
    if (g->has_base) {   // without the game, removing it all is the cleaning
        for (u32 i = 0; i < g->content_count; i++) {
            const GameContent *c = &g->contents[i];
            if (c->storage != GC_STORAGE_NAND && c->storage != GC_STORAGE_SD) continue;
            if (c->type == GC_META_PATCH) actions |= GA_REMOVE_UPDATE;
            if (c->type == GC_META_ADDON) actions |= GA_REMOVE_ADDON;
        }
    }
    if (launch_version_stale(g)) actions |= GA_RESET_LAUNCH;
    if (g->has_base && issue != GC_ARCHIVED && issue != GC_NO_BASE) actions |= GA_VERIFY;
    return actions;
}

u32 gamecheck_recommended(const GameFacts *g, GameIssue issue, u32 current_hos)
{
    const u32 actions = gamecheck_actions(g, issue);
    u32 pick = 0;
    switch (issue) {
        case GC_LAUNCH_VERSION:
            pick = GA_RESET_LAUNCH;
            break;
        case GC_FIRMWARE_TOO_OLD:   // only the update needs it: the game runs without it
            if (current_hos && g->patch_required_hos > current_hos && g->base_required_hos <= current_hos)
                pick = GA_REMOVE_UPDATE;
            break;
        case GC_NEEDS_VERIFY:
            pick = GA_VERIFY;
            break;
        case GC_NO_CONTROL:   // checked intact: nothing to read again
            if (g->verified != GC_VERIFIED_INTACT) pick = GA_VERIFY;
            break;
        case GC_CORRUPT:
        case GC_ARCHIVED:
        case GC_NO_BASE:
        case GC_FILES_MISSING:
            pick = GA_REMOVE;
            break;
        default:
            break;
    }
    return actions & pick;
}

bool gamecheck_is_corruption(Result rc)
{
    const u32 module = rc & 0x1FF, desc = (rc >> 9) & 0x1FFF;
    if (module == 16) return desc == 601 || desc == 602;   // ns
    if (module == 2) return desc >= 4000 && desc <= 4999;  // fs: DataCorrupted
    return false;
}

GameCategory gamecheck_category(const GameFacts *g, GameIssue issue, u32 current_hos)
{
    const u32 fix = gamecheck_recommended(g, issue, current_hos);
    if (fix & GA_VERIFY) return GC_CAT_VERIFY;
    if (fix & (GA_RESET_LAUNCH | GA_REMOVE_UPDATE)) return GC_CAT_FIX;
    if (issue == GC_STORAGE_UNAVAILABLE || issue == GC_UNKNOWN || issue == GC_KEY_TOO_NEW || issue == GC_FIRMWARE_TOO_OLD) return GC_CAT_SYSTEM;
    return GC_CAT_REINSTALL;
}

bool gamecheck_prior_usable(const GameFacts *prior, const GameRecord *record)
{
    return prior && record && prior->app_id && !prior->check_failed && prior->app_id == record->app_id &&
           prior->record_updated == record->updated && prior->record_event == record->event;
}

const GameRights *gamecheck_prior_rights(const GameFacts *prior, const u8 content_id[16])
{
    if (!prior) return NULL;
    const u32 n = prior->rights_count < GAMECHECK_MAX_RIGHTS ? prior->rights_count : GAMECHECK_MAX_RIGHTS;
    for (u32 i = 0; i < n; i++)
        if (memcmp(prior->rights[i].content_id, content_id, 16) == 0) return &prior->rights[i];
    return NULL;
}
