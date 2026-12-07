// Host tests for util/game_cache.hpp: the cached check of the installed
// games (round trip, another layout or a cut file refused, strings cut at
// their size) and what to check again (nothing while fresh and unchanged; a
// new game, a changed entry; every game once a day old, on another firmware,
// with the clock gone back or no full check yet; games gone dropped, the
// rest in the console's order); put() in place or added; what the integrity
// check found, kept while the same version is installed.
#include "check.h"
#include <cstdio>
#include <cstring>

#include "util/game_cache.hpp"

namespace
{
const uint32_t HOS = MAKEHOSVERSION(22, 1, 0);
const int64_t  NOW = 1791471600;

GameFacts game(uint64_t id, uint64_t updated, uint8_t event = 3)
{
    GameFacts g;
    std::memset(&g, 0, sizeof g);
    g.app_id = id;
    g.record_updated = updated;
    g.record_event = event;
    std::snprintf(g.name, sizeof g.name, "Game %llx", (unsigned long long)id);
    return g;
}

GameRecord record(uint64_t id, uint64_t updated, uint8_t event = 3)
{
    GameRecord r;
    std::memset(&r, 0, sizeof r);
    r.app_id = id;
    r.updated = updated;
    r.event = event;
    return r;
}

std::vector<uint64_t> ids(const std::vector<GameRecord>& v)
{
    std::vector<uint64_t> out;
    for (const GameRecord& r : v) out.push_back(r.app_id);
    return out;
}

std::vector<uint64_t> ids(const std::vector<GameFacts>& v)
{
    std::vector<uint64_t> out;
    for (const GameFacts& g : v) out.push_back(g.app_id);
    return out;
}

game_cache::Cache fresh_cache()
{
    game_cache::Cache c;
    c.checked_at = NOW - 3600;
    c.hos = HOS;
    c.games = { game(1, 100), game(2, 200), game(3, 300) };
    return c;
}

void test_file()
{
    game_cache::Cache c = fresh_cache();
    c.truncated = true;
    c.games[1].files_missing = true;
    std::strcpy(c.games[1].display_version, "1.4.0");
    const std::string bytes = game_cache::encode(c);

    game_cache::Cache back;
    CHECK(game_cache::decode(bytes, &back));
    CHECK(back.checked_at == c.checked_at && back.hos == HOS && back.truncated);
    CHECK(back.games.size() == 3 && back.games[1].files_missing && std::strcmp(back.games[1].display_version, "1.4.0") == 0);
    CHECK(std::memcmp(back.games.data(), c.games.data(), 3 * sizeof(GameFacts)) == 0);

    // Empty: fine.
    game_cache::Cache empty;
    CHECK(game_cache::decode(game_cache::encode(empty), &back) && back.games.empty() && back.checked_at == 0);

    // Cut, lengthened, another magic, version or layout: refused, `out` untouched.
    back = fresh_cache();
    back.checked_at = 42;
    CHECK(!game_cache::decode(bytes.substr(0, bytes.size() - 1), &back));
    CHECK(!game_cache::decode(bytes + "x", &back));
    CHECK(!game_cache::decode("", &back));
    CHECK(!game_cache::decode(bytes.substr(0, 8), &back));
    std::string other = bytes;
    other[0] = 'X';
    CHECK(!game_cache::decode(other, &back));
    other = bytes;
    other[4] = 9;   // version
    CHECK(!game_cache::decode(other, &back));
    other = bytes;
    other[8] ^= 1;   // sizeof(GameFacts)
    CHECK(!game_cache::decode(other, &back));
    CHECK(back.checked_at == 42);

    // Strings without their end: cut at their size; a content count too big: bounded.
    game_cache::Cache bad = fresh_cache();
    std::memset(bad.games[0].name, 'A', sizeof bad.games[0].name);
    std::memset(bad.games[0].display_version, 'B', sizeof bad.games[0].display_version);
    bad.games[0].content_count = 999;
    CHECK(game_cache::decode(game_cache::encode(bad), &back));
    CHECK(std::strlen(back.games[0].name) == sizeof back.games[0].name - 1);
    CHECK(std::strlen(back.games[0].display_version) == sizeof back.games[0].display_version - 1);
    CHECK(back.games[0].content_count == GAMECHECK_MAX_CONTENTS);
}

void test_expired()
{
    game_cache::Cache c = fresh_cache();
    CHECK(!game_cache::expired(c, NOW, HOS));
    CHECK(game_cache::expired(c, NOW, MAKEHOSVERSION(23, 0, 0)));            // another firmware
    CHECK(game_cache::expired(c, c.checked_at + game_cache::MAX_AGE_S, HOS)); // a day old
    CHECK(!game_cache::expired(c, c.checked_at + game_cache::MAX_AGE_S - 1, HOS));
    CHECK(game_cache::expired(c, c.checked_at - 1, HOS));                     // the clock went back
    c.checked_at = 0;
    CHECK(game_cache::expired(c, NOW, HOS));                                  // never fully checked
}

void test_to_check()
{
    // Fresh, nothing changed: nothing to check, everything kept.
    game_cache::Cache c = fresh_cache();
    auto check = game_cache::to_check(&c, { record(1, 100), record(2, 200), record(3, 300) }, NOW, HOS);
    CHECK(check.empty());
    CHECK((ids(c.games) == std::vector<uint64_t>{ 1, 2, 3 }));

    // A new game, an entry updated, another archived, one gone, a new order.
    c = fresh_cache();
    check = game_cache::to_check(&c, { record(3, 300), record(4, 400), record(2, 250), record(1, 100, 11) }, NOW, HOS);
    CHECK((ids(check) == std::vector<uint64_t>{ 4, 2, 1 }));
    CHECK((ids(c.games) == std::vector<uint64_t>{ 3, 2, 1 }));   // kept meanwhile, in the new order; 4 not yet
    CHECK(check[1].updated == 250 && check[2].event == 11);

    c = fresh_cache();
    check = game_cache::to_check(&c, { record(1, 100) }, NOW, HOS);
    CHECK(check.empty() && (ids(c.games) == std::vector<uint64_t>{ 1 }));   // 2 and 3 removed

    // Expired: every game, the cached ones still kept meanwhile.
    c = fresh_cache();
    check = game_cache::to_check(&c, { record(1, 100), record(2, 200), record(3, 300) }, NOW, MAKEHOSVERSION(23, 0, 0));
    CHECK((ids(check) == std::vector<uint64_t>{ 1, 2, 3 }) && c.games.size() == 3);

    // No cache: every game.
    game_cache::Cache none;
    check = game_cache::to_check(&none, { record(1, 100), record(2, 200) }, NOW, HOS);
    CHECK(check.size() == 2 && none.games.empty());
}

void test_put()
{
    game_cache::Cache c = fresh_cache();
    GameFacts g = game(2, 999);
    g.ticket_missing = true;
    game_cache::put(&c, g);
    CHECK(c.games.size() == 3 && c.games[1].record_updated == 999 && c.games[1].ticket_missing);
    game_cache::put(&c, game(9, 1));
    CHECK((ids(c.games) == std::vector<uint64_t>{ 1, 2, 3, 9 }));
}

void test_verified()
{
    game_cache::Cache c = fresh_cache();
    c.games[1].has_base = true;
    c.games[1].base_version = 0x10000;
    CHECK(!game_cache::set_verified(&c, 42, GC_VERIFIED_CORRUPT, NOW, 0x4C010));
    CHECK(game_cache::set_verified(&c, 2, GC_VERIFIED_CORRUPT, NOW, 0x4C010));
    CHECK(c.games[1].verified == GC_VERIFIED_CORRUPT && c.games[1].verified_version == 0x10000 &&
          c.games[1].verified_at == (uint64_t)NOW && c.games[1].verified_code == 0x4C010);

    // Checked again, the same version: what was found stays, and the file keeps it.
    GameFacts again = game(2, 201);
    again.has_base = true;
    again.base_version = 0x10000;
    game_cache::put(&c, again);
    CHECK(c.games[1].verified == GC_VERIFIED_CORRUPT && c.games[1].record_updated == 201);
    game_cache::Cache read;
    CHECK(game_cache::decode(game_cache::encode(c), &read) && read.games[1].verified == GC_VERIFIED_CORRUPT &&
          read.games[1].verified_code == 0x4C010);

    // Another version installed (an update, the game installed again): dropped.
    GameFacts updated = again;
    updated.has_patch = true;
    updated.patch_version = 0x20000;
    game_cache::put(&c, updated);
    CHECK(c.games[1].verified == GC_VERIFIED_NONE);

    // Intact: no code kept; a game checked since keeps its own.
    CHECK(game_cache::set_verified(&c, 2, GC_VERIFIED_INTACT, NOW, 0x4C010));
    CHECK(c.games[1].verified == GC_VERIFIED_INTACT && c.games[1].verified_code == 0);
    GameFacts own = updated;
    own.verified = GC_VERIFIED_CORRUPT;
    own.verified_version = 0x20000;
    game_cache::carry_verified(c, &own);
    CHECK(own.verified == GC_VERIFIED_CORRUPT);
}

// The facts an unchanged entry lets a check keep: aligned with the records,
// empty for a changed or new entry, all empty on another firmware.
void test_prior()
{
    game_cache::Cache c = fresh_cache();
    GameFacts g = game(2, 200);
    g.rights_count = 1;
    g.rights[0].key_generation = 0x11;
    game_cache::put(&c, g);
    const std::vector<GameRecord> records = { record(1, 100), record(2, 200), record(3, 300), record(2, 201) };
    auto prior = game_cache::prior_for(c, records, HOS);
    CHECK(prior.size() == 4);
    CHECK(prior[0].app_id == 1 && prior[1].app_id == 2 && prior[1].rights[0].key_generation == 0x11);
    CHECK(prior[2].app_id == 3 && prior[3].app_id == 0);   // the entry of game 2 changed in the last record
    prior = game_cache::prior_for(c, records, HOS + 1);
    for (const GameFacts& p : prior) CHECK(p.app_id == 0);
}

// A cache of another version is not read (the keys and the name's language
// came with version 3), a damaged key count is cut.
void test_rights_count()
{
    game_cache::Cache c = fresh_cache();
    GameFacts g = game(1, 100);
    g.rights_count = 0x7FFFFFFF;
    c.games = { g };
    game_cache::Cache back;
    CHECK(game_cache::decode(game_cache::encode(c), &back));
    CHECK(back.games[0].rights_count == GAMECHECK_MAX_RIGHTS);
    std::string bytes = game_cache::encode(c);
    bytes[4] = 2;   // version 2
    CHECK(!game_cache::decode(bytes, &back));
}

// An outcome of the integrity check this version does not know is "not checked".
void test_verified_unknown()
{
    game_cache::Cache c = fresh_cache();
    GameFacts g = game(1, 100);
    g.verified = 77;
    c.games = { g };
    game_cache::Cache back;
    CHECK(game_cache::decode(game_cache::encode(c), &back));
    CHECK(back.games[0].verified == GC_VERIFIED_NONE);
}
}   // namespace

int main()
{
    test_verified_unknown();
    test_file();
    test_expired();
    test_to_check();
    test_put();
    test_verified();
    test_prior();
    test_rights_count();
    return CHECK_DONE("game cache assertions passed");
}
