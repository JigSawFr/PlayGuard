// Host tests for Console › Forwarders' UI-free parts: util/nro.cpp (an .nro's
// icon and NACP, a JPEG's size, the .nro files of /switch), util/
// forwarders.cpp (what PlayGuard remembers making: saved, replaced,
// forgotten, a damaged file), util/forwarder_icon.cpp (any icon made the
// HOME menu's 256 x 256 JPEG) and action/forwarders_logic.cpp (the rows from
// the HOME menu and the file, a new forwarder's name, whether the console
// can start one), util/forwarder_gate.cpp (the argv of a forwarder that
// asks for the PIN).
#include "check.h"
#include "fs.hpp"
#include "temp_dir.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "action/forwarders_logic.hpp"
#include "util/forwarder_gate.hpp"
#include "util/forwarder_icon.hpp"
#include "util/forwarder_library.hpp"
#include "util/forwarders.hpp"
#include "util/nro.hpp"

#include <stb_image.h>
#include <stb_image_write.h>
#include "util/paths.hpp"

namespace
{

void put32(std::vector<uint8_t>& b, size_t at, uint32_t v)
{
    for (int i = 0; i < 4; i++) b[at + i] = (uint8_t)(v >> (8 * i));
}

void put64(std::vector<uint8_t>& b, size_t at, uint64_t v)
{
    for (int i = 0; i < 8; i++) b[at + i] = (uint8_t)(v >> (8 * i));
}

// The start of a JPEG: SOI, an APP0, a frame header of `w` x `h`, the start
// of its image data.
std::vector<uint8_t> jpeg(int w, int h, uint8_t sof = 0xC0)
{
    std::vector<uint8_t> j = { 0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 'J', 'F', 'I', 'F', 0, 1, 1, 0, 0, 1, 0, 1, 0, 0,
                               0xFF, sof, 0x00, 0x11, 0x08, (uint8_t)(h >> 8), (uint8_t)h, (uint8_t)(w >> 8), (uint8_t)w, 3 };
    j.resize(j.size() + 9, 0x11);
    j.insert(j.end(), { 0xFF, 0xDA, 0x00, 0x02, 0x00, 0xFF, 0xD9 });
    return j;
}

// `j` with an APP1 (EXIF) segment after its SOI.
std::vector<uint8_t> with_exif(std::vector<uint8_t> j)
{
    j.insert(j.begin() + 2, { 0xFF, 0xE1, 0x00, 0x08, 'E', 'x', 'i', 'f', 0, 0 });
    return j;
}

// An .nro as elf2nro writes one: 0x80 bytes of program (its header at 0x10),
// then the asset section with `icon` and a NACP naming `name` (none when
// empty), then a RomFS.
std::vector<uint8_t> make_nro(const std::vector<uint8_t>& icon, const std::string& name, const std::string& author = "",
                              const std::string& version = "")
{
    const size_t program = 0x100;
    std::vector<uint8_t> b(program, 0);
    std::memcpy(b.data() + 0x10, "NRO0", 4);
    put32(b, 0x18, (uint32_t)program);
    std::vector<uint8_t> nacp;
    if (!name.empty()) {
        nacp.assign(nro::NACP_SIZE, 0);
        std::memcpy(nacp.data() + 2 * 0x300, name.data(), name.size());   // a later language only
        std::memcpy(nacp.data() + 2 * 0x300 + 0x200, author.data(), author.size());
        std::memcpy(nacp.data() + 0x3060, version.data(), version.size());
    }
    std::vector<uint8_t> asset(0x38, 0);
    std::memcpy(asset.data(), "ASET", 4);
    put64(asset, 8, 0x38);
    put64(asset, 0x10, icon.size());
    put64(asset, 0x18, 0x38 + icon.size());
    put64(asset, 0x20, nacp.size());
    put64(asset, 0x28, 0x38 + icon.size() + nacp.size());
    put64(asset, 0x30, 0x1000);
    b.insert(b.end(), asset.begin(), asset.end());
    b.insert(b.end(), icon.begin(), icon.end());
    b.insert(b.end(), nacp.begin(), nacp.end());
    b.resize(b.size() + 0x1000, 0xEE);   // the RomFS
    return b;
}

void write_bytes(const std::string& path, const std::vector<uint8_t>& data)
{
    fs::write(path, std::string(data.begin(), data.end()));
}

}   // namespace

static void test_jpeg()
{
    int w = 0, h = 0;
    CHECK(nro::jpeg_size(jpeg(256, 256), w, h) && w == 256 && h == 256);
    CHECK(nro::jpeg_size(jpeg(320, 200, 0xC2), w, h) && w == 320 && h == 200);   // progressive
    CHECK(!nro::jpeg_size({ 0x89, 'P', 'N', 'G' }, w, h));
    CHECK(!nro::jpeg_size({ 0xFF, 0xD8, 0xFF, 0xDA, 0x00, 0x02 }, w, h));        // image data, no frame
    std::vector<uint8_t> cut = jpeg(256, 256);
    cut.resize(24);
    CHECK(!nro::jpeg_size(cut, w, h));
    CHECK(nro::icon_usable(jpeg(256, 256)));
    CHECK(!nro::icon_usable(jpeg(128, 128)));
    CHECK(!nro::icon_usable({}));
    std::vector<uint8_t> big = jpeg(256, 256);
    big.resize(nro::ICON_MAX + 1, 0);
    CHECK(!nro::icon_usable(big));

    // Only what the HOME menu decodes: no EXIF, no progressive coding.
    CHECK(nro::jpeg_plain(jpeg(256, 256)) && nro::jpeg_plain(jpeg(256, 256, 0xC1)));
    CHECK(!nro::jpeg_plain(jpeg(256, 256, 0xC2)) && !nro::icon_usable(jpeg(256, 256, 0xC2)));
    CHECK(!nro::jpeg_plain(with_exif(jpeg(256, 256))) && !nro::icon_usable(with_exif(jpeg(256, 256))));
    std::vector<uint8_t> comment = jpeg(256, 256);
    comment.insert(comment.begin() + 2, { 0xFF, 0xFE, 0x00, 0x04, 'h', 'i' });
    CHECK(nro::jpeg_plain(comment));
    std::vector<uint8_t> no_data = jpeg(256, 256);
    no_data.resize(no_data.size() - 7);
    CHECK(!nro::jpeg_plain(no_data));                                            // no image data
    CHECK(!nro::jpeg_plain({ 0xFF, 0xD8, 0xFF, 0xDA, 0x00, 0x02 }));            // image data, no frame
}

static void test_parse()
{
    nro::Info info;
    const std::vector<uint8_t> icon = jpeg(256, 256);
    CHECK(nro::parse(make_nro(icon, "ftpd pro", "mtheall", "3.2.0"), info));
    CHECK(info.icon == icon && info.nacp.size() == nro::NACP_SIZE);
    CHECK(info.name == "ftpd pro" && info.author == "mtheall" && info.version == "3.2.0");

    CHECK(nro::parse(make_nro(icon, ""), info));   // no NACP
    CHECK(info.icon == icon && info.nacp.empty() && info.name.empty());

    std::vector<uint8_t> no_assets = make_nro(icon, "x");
    no_assets.resize(0x100);   // the program only
    CHECK(nro::parse(no_assets, info) && info.icon.empty() && info.nacp.empty());

    std::vector<uint8_t> bad = make_nro(icon, "x");
    std::memcpy(bad.data() + 0x10, "NSO0", 4);
    CHECK(!nro::parse(bad, info));
    bad = make_nro(icon, "x");
    put32(bad, 0x18, 0x7FFFFFFF);   // a size beyond the file
    CHECK(!nro::parse(bad, info));
    CHECK(!nro::parse({}, info));

    // A name that is no UTF-8 is not shown.
    CHECK(nro::parse(make_nro(icon, "\xFF\xFE", "a"), info) && info.name.empty());
}

static void test_files()
{
    TempDir tmp("forwarders_nro");
    const std::string root = tmp.path();
    const std::vector<uint8_t> icon = jpeg(256, 256);
    write_bytes(root + "/switch/ftpd/ftpd.nro", make_nro(icon, "ftpd", "mtheall"));
    write_bytes(root + "/switch/Alpha.NRO", make_nro(icon, "Alpha"));
    write_bytes(root + "/switch/.overlays/ovl.nro", make_nro(icon, "o"));
    write_bytes(root + "/switch/deep/deeper/x.nro", make_nro(icon, "x"));
    write_bytes(root + "/switch/notes.txt", { 'a' });
    write_bytes(root + "/top.nro", make_nro(icon, "t"));
    const auto found = nro::find(root);
    CHECK(found.size() == 2);
    if (found.size() == 2) CHECK(found[0] == "/switch/Alpha.NRO" && found[1] == "/switch/ftpd/ftpd.nro");
    CHECK(nro::find(root + "/nothing").empty());

    nro::Info info;
    CHECK(nro::read(root + "/switch/ftpd/ftpd.nro", info) && info.name == "ftpd" && info.icon == icon);
    CHECK(!nro::read(root + "/switch/notes.txt", info));
    CHECK(!nro::read(root + "/missing.nro", info));

    CHECK(nro::sdmc_path("/switch/x.nro") == "sdmc:/switch/x.nro");
    CHECK(nro::sdmc_path("switch/x.nro").empty());
    CHECK(nro::sd_path("sdmc:/switch/x.nro") == "/switch/x.nro");
    CHECK(nro::sd_path("/switch/x.nro").empty());
}

// "schema": none is read as 1; what a newer version added (a key of the file,
// of an entry) survives a save; a newer version's file reads as none and is
// left as it is.
static void test_schema()
{
    TempDir tmp("forwarders_schema", TempDir::Enter);
    CHECK(paths::ensure_dir(paths::nand_dir()));
    const std::string file = paths::nand_dir() + "/forwarders.json";
    CHECK(paths::atomic_write(file, R"({"later": [1], "forwarders": [
        {"id": "0500000000AB1000", "nro": "sdmc:/switch/starfield_racer.nro", "name": "Starfield Racer",
         "pin": true, "gate": "sdmc:/config/playguard/gate.nro", "theme": "night"}]})"));
    auto all = forwarders::list();
    CHECK(all.size() == 1 && all[0].pin && all[0].name == "Starfield Racer");
    all[0].pin = false;
    all[0].gate.clear();
    CHECK(forwarders::save(all[0]));
    std::string text;
    CHECK(paths::read_file(file, text));
    CHECK(text.find("\"schema\": 1") != std::string::npos && text.find("\"later\"") != std::string::npos);
    CHECK(text.find("\"theme\": \"night\"") != std::string::npos && text.find("\"pin\"") == std::string::npos);
    CHECK(forwarders::list().size() == 1 && !forwarders::list()[0].pin);

    const std::string newer = R"({"schema": 2, "forwarders": [{"id": "0500000000AB1000", "nro": "sdmc:/x.nro"}]})";
    CHECK(!forwarders::written_by_newer());
    CHECK(paths::atomic_write(file, newer));
    CHECK(forwarders::written_by_newer());
    CHECK(forwarders::list().empty());
    std::string error;
    CHECK(!forwarders::save(all[0], &error) && !error.empty());
    CHECK(forwarders::forget(all[0].id));
    CHECK(paths::read_file(file, text) && text == newer);
}

static void test_registry()
{
    TempDir tmp("forwarders_reg", TempDir::Enter);
    CHECK(forwarders::list().empty());
    forwarders::Made a;
    a.id = 0x050537E2542E2000ull;
    a.nro = a.argv = "sdmc:/switch/playguard/playguard.nro";
    a.name = "PlayGuard";
    a.author = "JigSawFr";
    CHECK(forwarders::save(a));
    forwarders::Made b = a;
    b.id = 0x0512345678ABC000ull;
    b.nro = b.argv = "sdmc:/switch/ftpd.nro";
    b.name = "ftpd é";
    CHECK(forwarders::save(b));
    auto all = forwarders::list();
    CHECK(all.size() == 2 && all[0].name == "PlayGuard" && all[1].name == "ftpd é");

    a.name = "Parental";   // edited: replaced in place
    CHECK(forwarders::save(a));
    all = forwarders::list();
    CHECK(all.size() == 2 && all[0].name == "Parental");
    forwarders::Made found;
    CHECK(forwarders::find(b.id, &found) && found.nro == b.nro);
    CHECK(!forwarders::find(1, &found));

    // Protected with the PIN: its gate kept; a flag without a gate is none.
    b.pin = true;
    b.gate = "sdmc:/switch/playguard/playguard.nro";
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && found.pin && found.gate == b.gate);
    CHECK(forwarders::find(a.id, &found) && !found.pin && found.gate.empty());
    b.pin = false;
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && !found.pin && found.gate.empty());
    // Free hours: kept while protected, as the gate reads them; a broken span is none.
    b.pin = true;
    b.gate = "sdmc:/config/playguard/gate.nro";
    b.free_days = 0x41;
    b.free_from = 540;
    b.free_to = 1200;
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && found.free_days == 0x41 && found.free_from == 540 && found.free_to == 1200);
    // A second span (the weekend's), the day's limit, the rules carried: kept.
    b.free_days = 0x3E, b.free_from = 960, b.free_to = 1140;
    b.free2_days = 0x41, b.free2_from = 540, b.free2_to = 1200;
    b.limit = b.carried = true;
    b.loader = "0123456789abcdef";
    b.badge = "fedcba9876543210";
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && found.loader == "0123456789abcdef");   // the loader it was built with
    CHECK(forwarders::find(b.id, &found) && found.badge == "fedcba9876543210");   // and the badge it carries
    CHECK(forwarders::find(b.id, &found) && found.free_days == 0x3E && found.free2_days == 0x41 &&
          found.free2_from == 540 && found.free2_to == 1200 && found.limit && found.carried);
    b.free_days = 0x41, b.free_from = 540, b.free_to = 1200;
    b.free2_days = 0;
    b.limit = b.carried = false;
    b.free_to = 540;
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && found.free_days == 0 && found.free2_days == 0 && !found.limit);
    b.pin = false;
    b.gate.clear();
    b.free_days = 0;
    CHECK(forwarders::save(b));

    // Hours it never opens: kept while protected; an icon from the album kept.
    b.pin = true;
    b.gate = "sdmc:/config/playguard/gate.nro";
    b.closed_days = 0x7F;
    b.closed_from = 1260;
    b.closed_to = 420;
    b.icon = "sdmc:/Nintendo/Album/2026/10/20/2026102018300000-0.jpg";
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && found.closed_days == 0x7F && found.closed_from == 1260 &&
          found.closed_to == 420 && found.icon == b.icon && found.icon_x == forwarders::ICON_X_MIDDLE);
    // Its square elsewhere along the screenshot: kept; out of range, the middle's.
    b.icon_x = 75;
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && found.icon_x == 75);
    {
        auto list = forwarders::list();
        std::string text = forwarders::list_text(list);
        const size_t key = text.find("\"icon_x\"");
        REQUIRE(key != std::string::npos);
        const size_t at = text.find("75", key);
        REQUIRE(at != std::string::npos && at < key + 12);
        text.replace(at, 2, "175");
        bool middle = false;
        for (const auto& m : forwarders::parse_list(text)) middle = middle || (m.id == b.id && m.icon_x == forwarders::ICON_X_MIDDLE);
        CHECK(middle);
    }
    CHECK(forwarders::parse_list(forwarders::list_text(forwarders::list())).size() == forwarders::list().size());
    CHECK(forwarders::parse_list("{not json").empty() && forwarders::parse_list("{}").empty());
    b.closed_days = 0;
    b.icon.clear();
    b.pin = false;
    b.gate.clear();
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && found.closed_days == 0 && found.icon.empty() &&
          found.icon_x == forwarders::ICON_X_MIDDLE);   // no icon from the album: nowhere along one

    // Its launch options: the defaults when not written (made before they
    // were kept), each kept; only those off the defaults in the file.
    CHECK(forwarders::find(b.id, &found) && !found.ask_user && found.screenshots && found.video);
    CHECK(forwarders::list_text(forwarders::list()).find("ask_user") == std::string::npos);
    b.ask_user = true;
    b.screenshots = false;
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && found.ask_user && !found.screenshots && found.video);
    {
        const std::string text = forwarders::list_text(forwarders::list());
        CHECK(text.find("\"ask_user\":true") != std::string::npos && text.find("\"screenshots\":false") != std::string::npos &&
              text.find("\"video\"") == std::string::npos);
        bool kept = false;
        for (const auto& m : forwarders::parse_list(text)) kept = kept || (m.id == b.id && m.ask_user && !m.screenshots && m.video);
        CHECK(kept);
    }
    b.ask_user = false;
    b.screenshots = true;
    b.video = false;
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && !found.ask_user && found.screenshots && !found.video);
    b.video = true;
    CHECK(forwarders::save(b));

    // Its displayed version: none (the .nro's own) when not written, kept
    // when set, written only then; an entry written with a bad one reads clean.
    CHECK(forwarders::find(b.id, &found) && found.version.empty());
    CHECK(forwarders::list_text(forwarders::list()).find("\"version\"") == std::string::npos);
    b.version = "2.5-rc1";
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && found.version == "2.5-rc1");
    CHECK(forwarders::list_text(forwarders::list()).find("\"version\":\"2.5-rc1\"") != std::string::npos);
    {
        std::string text = forwarders::list_text(forwarders::list());
        const size_t at = text.find("2.5-rc1");
        text.replace(at, 7, "9\\u00e9.0 and far too long");
        bool clean = false;
        for (const auto& m : forwarders::parse_list(text)) clean = clean || (m.id == b.id && m.version == "9.0 and far too");
        CHECK(clean);
    }
    b.version.clear();
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && found.version.empty());

    // Seen working through the gate: kept while protected.
    b.pin = true;
    b.gate = "sdmc:/config/playguard/gate.nro";
    b.verified = true;
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && found.verified);
    b.pin = false;
    b.gate.clear();
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && !found.verified);
    b.verified = false;

    // Told gone once: kept, and dropped once it is false again.
    b.gone = true;
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && found.gone);
    b.gone = false;
    CHECK(forwarders::save(b));
    CHECK(forwarders::find(b.id, &found) && !found.gone);

    CHECK(forwarders::forget(a.id));
    all = forwarders::list();
    CHECK(all.size() == 1 && all[0].id == b.id);
    CHECK(forwarders::forget(0x0599999999999000ull));   // none: nothing to do
    CHECK(forwarders::list().size() == 1);

    // A damaged file reads as none; a broken entry is skipped, a missing
    // argv is the .nro's path.
    const std::string file = paths::nand_dir() + "/forwarders.json";
    fs::write(file, "{ not json");
    CHECK(forwarders::list().empty());
    fs::write(file, R"({"forwarders": [{"id": "zz", "nro": "sdmc:/a.nro"}, {"id": "0512345678abc000"},
                       {"id": "0512345678abc000", "nro": "sdmc:/b.nro", "name": "  B\u0001  b  "}, 7,
                       {"id": "0512345678abc000", "nro": "sdmc:/dup.nro"},
                       {"id": "0512345678abd000", "nro": "sdmc:/c.nro", "pin": true}]})");
    all = forwarders::list();
    CHECK(all.size() == 2);
    if (all.size() == 2) CHECK(all[0].argv == "sdmc:/b.nro" && all[0].name == "B b" && !all[1].pin);

    // Saving over what could not be read: the entries it could not read are
    // kept, as the file had them.
    CHECK(forwarders::save(a));
    std::string text;
    CHECK(paths::read_file(file, text));
    CHECK(text.contains("\"zz\"") && text.contains("sdmc:/dup.nro") == false);
    CHECK(text.contains("sdmc:/a.nro"));

    // A damaged file is put aside as .bad before a save writes the list, never
    // written over.
    fs::write(file, "{ not json");
    CHECK(forwarders::save(a));
    CHECK(forwarders::list().size() == 1);
    CHECK(paths::read_file(file + ".bad", text) && text == "{ not json");
    // Unreadable (a card error): not read as none and written over, put aside too.
    std::remove((file + ".bad").c_str());
    if (fs::write_unreadable(file, "{\"forwarders\": []}")) {
        CHECK(forwarders::save(b));
        chmod((file + ".bad").c_str(), 0644);
        CHECK(paths::read_file(file + ".bad", text) && text == "{\"forwarders\": []}");
    }
}

static void test_text()
{
    using forwarders::clean_text;
    CHECK(clean_text("  My   game  ", 64) == "My game");
    CHECK(clean_text("a\tb\nc", 64) == "abc");
    CHECK(clean_text("\xFF" "ok", 64) == "ok");
    CHECK(clean_text("Pokémon", 4) == "Poké");
    // A displayed version: printable ASCII, trimmed, at most 15 bytes.
    using forwarders::clean_version;
    CHECK(clean_version("  1.2.3  ") == "1.2.3");
    CHECK(clean_version("v2\tbeta\n") == "v2beta");
    CHECK(clean_version("1.0-\xC3\xA9" "x") == "1.0-x");
    CHECK(clean_version("0123456789ABCDEFGH") == "0123456789ABCDE");
    CHECK(clean_version("   ").empty());
    CHECK(clean_text("a/b", 64) == "a/b");
    CHECK(forwarders::hex_id(0x050537E2542E2000ull) == "050537e2542e2000");
    uint64_t id = 0;
    CHECK(forwarders::parse_id("050537E2542E2000", &id) && id == 0x050537E2542E2000ull);
    CHECK(!forwarders::parse_id("050537e2542e200", &id));
    CHECK(!forwarders::parse_id("050537e2542e200g", &id));
    CHECK(!forwarders::parse_id("0000000000000000", &id));
}

static void test_merge()
{
    using namespace forwarders_logic;
    forwarders::Made own, gone, moved;
    own.id = 3;
    own.nro = own.argv = "sdmc:/switch/playguard/playguard.nro";
    own.name = "PlayGuard (made)";
    gone.id = 4;
    gone.nro = gone.argv = "sdmc:/switch/gone.nro";
    gone.name = "zeta";
    gone.ask_user = true;     // its launch options, on its row even off the HOME menu
    gone.video = false;
    own.screenshots = false;
    moved.id = 5;
    moved.nro = moved.argv = "sdmc:/switch/moved/moved.nro";
    std::vector<Installed> on;
    on.push_back({ 3, "PlayGuard", "JigSawFr", "1.4.0" });
    on.push_back({ 9, "", "", "" });              // another tool's, no name read
    on.push_back({ 5, "", "", "" });
    on.push_back({ 7, "checkpoint", "BG", "3.10" });
    on.push_back({ 7, "dup", "", "" });
    const auto exists = [](const std::string& p) { return p != "sdmc:/switch/moved/moved.nro"; };
    const auto rows = merge({ own, gone, moved }, on, exists, "sdmc:/switch/playguard/playguard.nro");
    if (!CHECK(rows.size() == 5)) return;
    // By name, ignoring case: 0000000000000009 < checkpoint < moved < PlayGuard < zeta.
    CHECK(rows[0].id == 9 && rows[0].state == State::Elsewhere && rows[0].name == "0000000000000009" && rows[0].nro.empty());
    CHECK(rows[1].id == 7 && rows[1].name == "checkpoint" && rows[1].state == State::Elsewhere);
    CHECK(rows[2].id == 5 && rows[2].name == "moved" && rows[2].state == State::NroMissing);
    CHECK(rows[3].id == 3 && rows[3].name == "PlayGuard" && rows[3].state == State::Ready && rows[3].self);
    CHECK(rows[3].version == "1.4.0" && rows[3].author == "JigSawFr");
    CHECK(rows[4].id == 4 && rows[4].state == State::NotInstalled && rows[4].name == "zeta" && !rows[4].self);
    CHECK(!rows[3].pin && !rows[2].pin);
    CHECK(rows[4].ask_user && rows[4].screenshots && !rows[4].video);
    CHECK(!rows[3].ask_user && !rows[3].screenshots && rows[3].video);
    CHECK(!rows[2].ask_user && rows[2].screenshots && rows[2].video && rows[0].screenshots && rows[0].video);
    // Protected with the PIN: its gate gone, it would not start either.
    forwarders::Made locked = gone;
    locked.pin = true;
    locked.gate = "sdmc:/switch/moved/moved.nro";
    std::vector<Installed> one = { { 4, "zeta", "", "" } };
    auto pinned = merge({ locked }, one, exists, "");
    CHECK(pinned.size() == 1 && pinned[0].pin && pinned[0].state == State::GateMissing);
    locked.gate = "sdmc:/switch/playguard/playguard.nro";
    pinned = merge({ locked }, one, exists, "");
    CHECK(pinned.size() == 1 && pinned[0].pin && pinned[0].state == State::Ready);
    pinned = merge({ locked }, {}, exists, "");
    CHECK(pinned.size() == 1 && pinned[0].pin && pinned[0].state == State::NotInstalled && !pinned[0].gone_seen);
    locked.gone = true;
    pinned = merge({ locked }, {}, exists, "");
    CHECK(pinned.size() == 1 && pinned[0].gone_seen);
    const Row* self = self_row(rows);
    CHECK(self && self->id == 3);
    CHECK(!self_row(merge({}, on, exists, "")));

    CHECK(file_title("sdmc:/switch/ftpd/ftpd.nro") == "ftpd");
    CHECK(file_title("x.NRO") == "x");
    CHECK(file_title("sdmc:/a/b.txt") == "b.txt");
    CHECK(folder_of("/switch/Checkpoint/Checkpoint.nro") == "/switch/Checkpoint");
    CHECK(folder_of("/switch/haze.nro") == "/switch");
    CHECK(folder_of("/hbmenu.nro") == "/");
    CHECK(pick_detail("Bob", "1.2", "/switch/x/x.nro", "") == "Bob \u00b7 v1.2 \u00b7 /switch/x");
    CHECK(pick_detail("", "v3", "/switch/x.nro", "Done") == "v3 \u00b7 /switch \u00b7 Done");
    CHECK(pick_detail("", "", "/switch/x.nro", "") == "/switch");
    CHECK(default_name("  Goldleaf ", "sdmc:/switch/Goldleaf.nro") == "Goldleaf");
    CHECK(default_name("", "sdmc:/switch/hb/hb-menu.nro") == "hb-menu");
    CHECK(default_name(std::string(100, 'n'), "x").size() == forwarders::MAX_NAME);
}

static void test_lock_check()
{
    using namespace forwarders_logic;
    CHECK(is_menu("sdmc:/hbmenu.nro") && is_menu("sdmc:/switch/sphaira/sphaira.nro") && is_menu("sdmc:/x/HBMENU.NRO"));
    CHECK(!is_menu("sdmc:/switch/cyberfoil.nro") && !is_menu("") && !is_menu("sdmc:/switch/sphaira/old_sphaira.nro"));

    Row self;
    self.id = 1;
    self.name = "PlayGuard";
    self.nro = "sdmc:/switch/playguard/playguard.nro";
    self.self = true;
    Row menu;
    menu.id = 2;
    menu.name = "sphaira";
    menu.nro = "sdmc:/switch/sphaira/sphaira.nro";
    menu.pin = true;
    menu.verified = true;
    Row game;
    game.id = 3;
    game.name = "Cyberfoil";
    game.nro = "sdmc:/switch/cyberfoil.nro";
    LockCheck c = lock_check({ self, menu, game }, true, Patches::Ready);
    CHECK(c.ready() && c.routes() && c.menus == std::vector<std::string>{ "sphaira" } && c.open_doors.empty());
    CHECK(c.verified == std::vector<std::string>{ "sphaira" });
    // Protected, never started through the gate: a way back made, not seen working.
    Row untried = menu;
    untried.verified = false;
    c = lock_check({ self, untried }, true, Patches::Ready);
    CHECK(!c.ready() && c.routes() && c.menus.size() == 1 && c.verified.empty());
    // Each missing piece refuses it.
    CHECK(!lock_check({ self, menu }, false, Patches::Ready).ready());
    CHECK(!lock_check({ self, menu }, true, Patches::Missing).ready());
    CHECK(lock_check({ self, menu }, true, Patches::Unknown).ready());   // sys-patch there, its log silent
    CHECK(!lock_check({ self, menu }, true, Patches::Incomplete).ready());   // the menus would not start
    c = lock_check({ menu, game }, true, Patches::Ready);
    CHECK(!c.ready() && !c.self && !c.routes());
    c = lock_check({ self, game }, true, Patches::Ready);
    CHECK(!c.ready() && c.menus.empty());
    // A menu not protected, or not there: no way back, and an open door.
    Row open_menu = menu;
    open_menu.pin = false;
    c = lock_check({ self, open_menu }, true, Patches::Ready);
    CHECK(c.menus.empty() && c.open_doors == std::vector<std::string>{ "sphaira" });
    Row gone_menu = menu;
    gone_menu.state = State::NroMissing;
    CHECK(lock_check({ self, gone_menu }, true, Patches::Ready).menus.empty());
    gone_menu.state = State::NotInstalled;
    c = lock_check({ self, gone_menu }, true, Patches::Ready);
    CHECK(c.menus.empty() && c.open_doors.empty());
    Row self_broken = self;
    self_broken.state = State::GateMissing;
    CHECK(!lock_check({ self_broken, menu }, true, Patches::Ready).self);
    // Another app's forwarder: what it starts is unknown, it is told.
    Row other;
    other.id = 4;
    other.name = "Save Keeper";
    other.state = State::Elsewhere;
    c = lock_check({ self, menu, other }, true, Patches::Ready);
    CHECK(c.ready() && c.open_doors == std::vector<std::string>{ "Save Keeper" });

    // Made here and not protected: told, and those that write to the SD card apart.
    Row installer;
    installer.id = 5;
    installer.name = "CyberFoil";
    installer.nro = "sdmc:/switch/CyberFoil/CyberFoil.nro";
    c = lock_check({ self, menu, game, installer }, true, Patches::Ready);
    CHECK(c.ready() && (c.unprotected == std::vector<std::string>{ "Cyberfoil", "CyberFoil" }));
    CHECK((c.sd_writers == std::vector<std::string>{ "Cyberfoil", "CyberFoil" }));   // both are Cyberfoil
    installer.pin = true;
    c = lock_check({ self, menu, installer }, true, Patches::Ready);
    CHECK(c.unprotected.empty() && c.sd_writers.empty());
    CHECK(writes_sd("sdmc:/switch/Goldleaf.nro") && writes_sd("sdmc:/switch/NX-Shell/NX-Shell.nro"));
    CHECK(!writes_sd("sdmc:/switch/StarAtlas.nro") && !writes_sd(""));

    // The hours as the rows say them.
    const std::vector<std::string> days = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    CHECK(hours_text(0x41, 540, 1200, days) == "Sat–Sun 09:00–20:00");
    CHECK(hours_text(0x3E, 0, 1440, days) == "Mon–Fri 00:00–24:00");
    CHECK(hours_text(0x7F, 1320, 120, days) == "Mon–Sun 22:00–02:00");
    CHECK(hours_text(0x0A, 600, 660, days) == "Mon, Wed 10:00–11:00");
}

static void test_guard()
{
    using namespace forwarders_logic;
    Row self;
    self.id = 1;
    self.name = "PlayGuard";
    self.nro = "sdmc:/switch/playguard/playguard.nro";
    self.self = true;
    Row sphaira;
    sphaira.id = 2;
    sphaira.name = "sphaira";
    sphaira.nro = "sdmc:/switch/sphaira/sphaira.nro";
    sphaira.pin = true;
    Row hbmenu = sphaira;
    hbmenu.id = 3;
    hbmenu.name = "hbmenu";
    hbmenu.nro = "sdmc:/hbmenu.nro";
    Row game;
    game.id = 4;
    game.name = "ftpd";
    game.nro = "sdmc:/switch/ftpd.nro";
    game.pin = true;
    // Not locked: anything goes.
    CHECK(way_back_guard({ self, sphaira }, self, false) == Guard::Allowed);
    CHECK(way_back_guard({ self, sphaira }, sphaira, false) == Guard::Allowed);
    // Locked: PlayGuard's own and the last menu refused, one of two confirmed.
    CHECK(way_back_guard({ self, sphaira, game }, self, true) == Guard::Refused);
    CHECK(way_back_guard({ self, sphaira, game }, sphaira, true) == Guard::Refused);
    CHECK(way_back_guard({ self, sphaira, hbmenu }, sphaira, true) == Guard::Confirm);
    CHECK(other_menus({ self, sphaira, hbmenu }, sphaira) == std::vector<std::string>{ "hbmenu" });
    CHECK(way_back_guard({ self, sphaira, game }, game, true) == Guard::Allowed);
    // Another menu not ready is no way back: the last one stays.
    Row broken = hbmenu;
    broken.state = State::NroMissing;
    CHECK(way_back_guard({ self, sphaira, broken }, sphaira, true) == Guard::Refused);
    CHECK(way_back_guard({ self, sphaira, broken }, broken, true) == Guard::Allowed);
    // Not on the HOME menu any more: forgetting it changes nothing.
    Row gone = self;
    gone.state = State::NotInstalled;
    CHECK(way_back_guard({ gone, sphaira }, gone, true) == Guard::Allowed);

    // Refused three times on one day: told, with its worst day.
    const std::vector<std::pair<std::string, std::string>> refused = {
        { "sphaira", "2026-10-19 21:03" }, { "ftpd", "2026-10-19 21:04" }, { "sphaira", "2026-10-19 21:05" },
        { "sphaira", "2026-10-20 08:00" }, { "sphaira", "2026-10-19 22:00" }, { "ftpd", "2026-10-20 10:00" },
        { "ftpd", "?" },
    };
    const auto r = repeated_refusals(refused);
    CHECK(r.size() == 1 && r[0].name == "sphaira" && r[0].day == "2026-10-19" && r[0].count == 3);
    CHECK(repeated_refusals(refused, 2).size() == 1);
    CHECK(repeated_refusals(refused, 1).size() == 2);
    CHECK(repeated_refusals({}).empty());

    // The album: its JPEGs, the newest first, their time from their name.
    const auto shots = newest_shots({ "/a/2026101917050000-X.jpg", "/a/2026102018300000-X.jpg", "/a/2026102018300000-X.mp4",
                                      "/a/notes.txt", "/b/2026102009000000-Y.JPG" }, 2);
    CHECK(shots.size() == 2 && shots[0] == "/a/2026102018300000-X.jpg" && shots[1] == "/b/2026102009000000-Y.JPG");
    CHECK(shot_label("sdmc:/Nintendo/Album/2026/10/20/2026102018300000-57B4.jpg") == "2026-10-20 18:30");
    CHECK(shot_label("sdmc:/x/holiday.jpg").empty());
    ShotTime t;
    CHECK(shot_time("sdmc:/Nintendo/Album/2026/10/20/2026102018304200-57B4.jpg", t) && t.year == 2026 && t.month == 10 &&
          t.day == 20 && t.hour == 18 && t.minute == 30 && t.second == 42);
    CHECK(!shot_time("/a/20261020.jpg", t) && !shot_time("/a/2026132018300000-X.jpg", t) && !shot_time("/a/holiday.jpg", t));
    CHECK(shot_stamp("/a/2026102018304201-57B4.jpg") == "2026102018304201" && shot_stamp("/a/20261020183042-X.jpg").empty());
    // Days before: the same day, yesterday, over a month's end and a year's.
    CHECK(shot_time("/a/2026102018300000-X.jpg", t));
    CHECK(days_before(t, 2026, 10, 20) == 0 && days_before(t, 2026, 10, 21) == 1 && days_before(t, 2026, 11, 2) == 13);
    CHECK(days_before(t, 2026, 10, 19) == -1);
    CHECK(shot_time("/a/2025123123590000-X.jpg", t) && days_before(t, 2026, 1, 1) == 1);
    // The same minute: their seconds tell them apart; other minutes, and
    // names that are no time, do not.
    const std::vector<bool> same = same_minute({ "/a/2026102018300000-X.jpg", "/a/2026102018304200-X.jpg",
                                                 "/a/2026102018310000-X.jpg", "/a/holiday.jpg", "/b/holiday.jpg" });
    CHECK(same == std::vector<bool>({ true, true, false, false, false }));
    CHECK(same_minute({}).empty());
    // The icon's square along its screenshot, by quarters, held at the edges.
    CHECK(icon_x_step(50, -1) == 25 && icon_x_step(25, -1) == 0 && icon_x_step(0, -1) == 0);
    CHECK(icon_x_step(50, 1) == 75 && icon_x_step(75, 1) == 100 && icon_x_step(100, 1) == 100);
    CHECK(icon_x_step(30, -1) == 25 && icon_x_step(30, 1) == 50 && icon_x_step(-20, 1) == 25 && icon_x_step(300, -1) == 75);

    // The icons folder: JPEG and PNG in any case, by name; the rest counted.
    {
        const IconFiles f = usable_icon_files({ { "zeta.png", 100 }, { "Alpha.JPG", 2000 }, { "beta.jpeg", 1 }, { "notes.txt", 10 },
                                                { "pic.webp", 10 }, { "anim.gif", 10 }, { "big.png", ICON_FILE_MAX_BYTES + 1 },
                                                { "empty.jpg", 0 }, { "._Alpha.JPG", 4096 }, { ".DS_Store", 6148 },
                                                { "edge.png", ICON_FILE_MAX_BYTES }, { "png", 10 }, { ".png", 10 } });
        CHECK(f.usable == std::vector<std::string>({ "Alpha.JPG", "beta.jpeg", "edge.png", "zeta.png" }));
        CHECK(f.wrong_kind == 4 && f.too_big == 1 && f.empty == 1 && f.beyond == 0 && f.skipped() == 6);
        std::vector<IconFile> many;
        for (int i = 0; i < (int)ICON_FILES_MAX + 5; i++) many.push_back({ "icon" + std::to_string(100 + i) + ".png", 10 });
        const IconFiles g = usable_icon_files(many);
        CHECK(g.usable.size() == ICON_FILES_MAX && g.beyond == 5 && g.usable.front() == "icon100.png");
        CHECK(usable_icon_files({}).usable.empty() && usable_icon_files({}).skipped() == 0);
        CHECK(icon_file_title("sdmc:/config/playguard/icons/Holiday.PNG") == "Holiday");
        CHECK(icon_file_title("a.b.jpeg") == "a.b" && icon_file_title("/x/noext") == "noext" && icon_file_title("/x/p.jpg.png") == "p.jpg");
    }

    // Why a write failed.
    CHECK(write_hint(ENOSPC, 1u << 30) == WriteHint::Full);
    CHECK(write_hint(0, 1000) == WriteHint::Full);
    CHECK(write_hint(EROFS, 1u << 30) == WriteHint::ReadOnly && write_hint(EACCES, 1u << 30) == WriteHint::ReadOnly);
    CHECK(write_hint(0, 1u << 30) == WriteHint::None && write_hint(EIO, 1u << 30) == WriteHint::None);
}

static void test_gate()
{
    using forwarder_gate::argv_for;
    using forwarder_gate::parse;
    const std::string self = "sdmc:/switch/playguard/playguard.nro";
    CHECK(argv_for(self, "sdmc:/switch/cyberfoil.nro") ==
          "sdmc:/switch/playguard/playguard.nro --pin-gate sdmc:/switch/cyberfoil.nro");
    CHECK(argv_for("sdmc:/switch/play guard.nro", "\"sdmc:/switch/a b.nro\"") ==
          "\"sdmc:/switch/play guard.nro\" --pin-gate \"sdmc:/switch/a b.nro\"");

    std::string nro, argv;
    CHECK(parse(argv_for(self, "sdmc:/switch/cyberfoil.nro"), nro, argv));
    CHECK(nro == "sdmc:/switch/cyberfoil.nro" && argv == "sdmc:/switch/cyberfoil.nro");
    CHECK(parse(argv_for("sdmc:/switch/play guard.nro", "\"sdmc:/switch/a b.nro\" -x"), nro, argv));
    CHECK(nro == "sdmc:/switch/a b.nro" && argv == "\"sdmc:/switch/a b.nro\" -x");
    CHECK(parse(argv_for(self, "sdmc:/x.nro --flag 2"), nro, argv) && nro == "sdmc:/x.nro" && argv == "sdmc:/x.nro --flag 2");

    // Not a gate: started from a menu, or anything else.
    CHECK(!parse("sdmc:/switch/playguard/playguard.nro", nro, argv) && nro.empty() && argv.empty());
    CHECK(!parse("", nro, argv));
    CHECK(!parse(self + " --other sdmc:/x.nro", nro, argv));
    CHECK(!parse(self + " --pin-gate", nro, argv));
    CHECK(!parse(self + " --pin-gate ", nro, argv));
    CHECK(!parse(self + " --pin-gate /x.nro", nro, argv) && argv.empty());   // not on the SD card
    CHECK(!parse(self + " --pin-gate \"sdmc:/x.nro", nro, argv));           // unclosed quote
    CHECK(!parse("\"sdmc:/play guard.nro --pin-gate sdmc:/x.nro", nro, argv));

    // The rules a forwarder carries: both free spans, the closed hours, the
    // pause, the day's limit; the homebrew's argv still found after them.
    forwarders::Made m;
    m.pin = true;
    m.free_days = 0x3E, m.free_from = 960, m.free_to = 1140;
    m.free2_days = 0x41, m.free2_from = 540, m.free2_to = 1200;
    m.closed_days = 0x7F, m.closed_from = 1260, m.closed_to = 420;
    m.limit = true;
    const GateRules r = forwarder_gate::rules_of(m, GatePauseRule{ 5, 15 });
    CHECK(r.carried && r.free_n == 2 && r.closed_n == 1 && r.limit && r.pause_tries == 5 && r.pause_minutes == 15);
    const std::string carried = argv_for("sdmc:/config/playguard/gate-0123456789abcdef.nro", r, "\"sdmc:/a b.nro\" -x");
    CHECK(carried == "sdmc:/config/playguard/gate-0123456789abcdef.nro --pin-gate --gate-rules --gate-free=3e,960,1140 "
                     "--gate-free=41,540,1200 --gate-closed=7f,1260,420 --gate-pause=5,15 --gate-limit \"sdmc:/a b.nro\" -x");
    CHECK(parse(carried, nro, argv) && nro == "sdmc:/a b.nro" && argv == "\"sdmc:/a b.nro\" -x");
    // A second span without a first is none; a pause of nothing, none.
    m.free_days = 0;
    m.limit = false;
    const GateRules s = forwarder_gate::rules_of(m, GatePauseRule{ 5, 0 });
    CHECK(s.free_n == 0 && !s.limit && s.has_pause && s.pause_tries == 0);
}

static void test_stale_loader()
{
    using forwarders_logic::stale_loader;
    CHECK(!stale_loader("0123456789abcdef", "0123456789abcdef"));
    CHECK(stale_loader("0123456789abcdef", "fedcba9876543210"));
    CHECK(stale_loader("", "fedcba9876543210"));   // made before it was kept
    CHECK(!stale_loader("", "") && !stale_loader("0123456789abcdef", ""));   // unknown here: none
    using forwarders_logic::stale_gate;
    const std::string a = "sdmc:/config/playguard/gate-0123456789abcdef.nro";
    const std::string b = "sdmc:/config/playguard/gate-fedcba9876543210.nro";
    CHECK(stale_gate(true, a, b, true));
    CHECK(!stale_gate(true, b, b, true));
    CHECK(!stale_gate(false, a, b, true));   // not protected: no gate
    CHECK(!stale_gate(true, a, "sdmc:/switch/playguard.nro", false));   // PlayGuard the gate: changes with each update
    CHECK(!stale_gate(true, a, "", true));
    using forwarders_logic::stale_badge;
    CHECK(stale_badge(true, "0123456789abcdef", "fedcba9876543210"));
    CHECK(stale_badge(true, "", "fedcba9876543210"));   // made before it was kept
    CHECK(!stale_badge(true, "fedcba9876543210", "fedcba9876543210"));
    CHECK(!stale_badge(false, "", "fedcba9876543210"));   // not protected: no badge
    CHECK(!stale_badge(true, "0123456789abcdef", ""));   // unknown here: none
}

static void test_patches()
{
    using forwarders_logic::Patches;
    using forwarders_logic::patches_state;
    patches::Report r;
    CHECK(patches_state(r) == Patches::Missing);
    r.files = { "es" };
    CHECK(patches_state(r) == Patches::Missing);
    r.files = { "es", "fs", "loader" };
    CHECK(patches_state(r) == Patches::Ready);
    r.files = { "hekate" };
    CHECK(patches_state(r) == Patches::Ready);

    patches::Report s;
    s.syspatch_installed = true;
    CHECK(patches_state(s) == Patches::Missing);   // not at boot
    s.syspatch_at_boot = true;
    CHECK(patches_state(s) == Patches::Unknown);   // no log
    s.log_present = s.log_current = true;
    s.fs = s.ldr = s.es = patches::Module::SysPatch;
    CHECK(patches_state(s) == Patches::Ready);
    s.es = patches::Module::Failed;   // es does not matter to a forwarder
    CHECK(patches_state(s) == Patches::Ready);
    // sys-patch ran, and left part of what a forwarder needs: incomplete
    // (an update of sys-patch is the fix), with what is missing said.
    s.ldr = patches::Module::Unpatched;
    CHECK(patches_state(s) == Patches::Incomplete);
    CHECK(forwarders_logic::patch_gaps(s) == "ldr");
    s.ldr = patches::Module::SysPatch;
    s.fs = patches::Module::Partial;
    s.gaps = { "fs:nocntchk_19.0.0+=Unpatched", "es:es_22.0.0+=Unpatched" };
    CHECK(patches_state(s) == Patches::Incomplete);
    CHECK(forwarders_logic::patch_gaps(s) == "fs:nocntchk_19.0.0+=Unpatched");   // es left out
    s.gaps.clear();
    s.fs = s.ldr = s.es = patches::Module::Skipped;
    CHECK(patches_state(s) == Patches::Missing);
    CHECK(forwarders_logic::patch_gaps(s) == "fs, ldr");
}

static void append(void* ctx, void* data, int size)
{
    auto* out = static_cast<std::vector<uint8_t>*>(ctx);
    out->insert(out->end(), (uint8_t*)data, (uint8_t*)data + size);
}

// The pixel (x, y) of a decoded image, RGB.
static bool colour_near(const std::vector<uint8_t>& jpeg, int x, int y, int r, int g, int b)
{
    int w = 0, h = 0, comp = 0;
    uint8_t* px = stbi_load_from_memory(jpeg.data(), (int)jpeg.size(), &w, &h, &comp, 3);
    if (!px) return false;
    const uint8_t* p = px + ((size_t)y * w + x) * 3;
    const bool near = std::abs(p[0] - r) < 24 && std::abs(p[1] - g) < 24 && std::abs(p[2] - b) < 24;
    stbi_image_free(px);
    return near;
}

static void test_icon()
{
    // A 64 x 64 PNG, its left half red, its right half transparent: a
    // 256 x 256 JPEG, red on the left, white on the right.
    std::vector<uint8_t> rgba(64 * 64 * 4, 0);
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 32; x++) {
            uint8_t* p = &rgba[((size_t)y * 64 + x) * 4];
            p[0] = 220, p[1] = 30, p[2] = 30, p[3] = 255;
        }
    std::vector<uint8_t> png;
    REQUIRE(stbi_write_png_to_func(append, &png, 64, 64, 4, rgba.data(), 64 * 4));
    const std::vector<uint8_t> made = forwarder_icon::normalize(png);
    CHECK(nro::icon_usable(made));
    CHECK(colour_near(made, 40, 128, 220, 30, 30) && colour_near(made, 216, 128, 255, 255, 255));

    // A screenshot (here 160 x 90): its middle square, the sides left out.
    std::vector<uint8_t> shot(160 * 90 * 3);
    for (int y = 0; y < 90; y++)
        for (int x = 0; x < 160; x++) {
            uint8_t* p = &shot[((size_t)y * 160 + x) * 3];
            const bool middle = x >= 35 && x < 125;
            p[0] = middle ? 30 : 220, p[1] = middle ? 180 : 30, p[2] = 30;
        }
    std::vector<uint8_t> shot_jpg;
    REQUIRE(stbi_write_jpg_to_func(append, &shot_jpg, 160, 90, 3, shot.data(), 95));
    const std::vector<uint8_t> cropped = forwarder_icon::from_screenshot(shot_jpg);
    CHECK(nro::icon_usable(cropped));
    CHECK(colour_near(cropped, 8, 128, 30, 180, 30) && colour_near(cropped, 248, 128, 30, 180, 30));
    CHECK(forwarder_icon::from_screenshot({ 1, 2, 3 }).empty());
    // Its square moved along it: at its left edge, then its right one.
    for (int x = 0; x < 160; x++)
        if (x >= 125)
            for (int y = 0; y < 90; y++) {
                uint8_t* p = &shot[((size_t)y * 160 + x) * 3];
                p[0] = 30, p[1] = 30, p[2] = 220;
            }
    shot_jpg.clear();
    REQUIRE(stbi_write_jpg_to_func(append, &shot_jpg, 160, 90, 3, shot.data(), 95));
    const std::vector<uint8_t> left = forwarder_icon::from_screenshot(shot_jpg, 0);
    CHECK(nro::icon_usable(left) && colour_near(left, 8, 128, 220, 30, 30) && colour_near(left, 248, 128, 30, 180, 30));
    const std::vector<uint8_t> right = forwarder_icon::from_screenshot(shot_jpg, 100);
    CHECK(nro::icon_usable(right) && colour_near(right, 8, 128, 30, 180, 30) && colour_near(right, 248, 128, 30, 30, 220));
    CHECK(forwarder_icon::from_screenshot(shot_jpg, 250) == right && forwarder_icon::from_screenshot(shot_jpg, -5) == left);
    // As pixels, at a grid cell's size.
    const std::vector<uint8_t> cell = forwarder_icon::square_of(shot_jpg, 50, 48);
    CHECK(cell.size() == 48u * 48 * 4 && std::abs(cell[(24 * 48 + 24) * 4 + 1] - 180) < 24 && cell[(24 * 48 + 24) * 4 + 3] == 255);
    CHECK(forwarder_icon::square_of(shot_jpg, 50, 0).empty() && forwarder_icon::square_of({ 1, 2 }, 50, 48).empty());

    // The thumbnail of its Exif data, as the console writes it: read back
    // byte for byte; none, or one that does not hold together, is nothing.
    const std::vector<uint8_t> thumb = jpeg(32, 18);
    const std::vector<uint8_t> with = forwarder_icon::with_thumbnail(shot_jpg, thumb);
    CHECK(with.size() > shot_jpg.size() && forwarder_icon::exif_thumbnail(with) == thumb);
    CHECK(forwarder_icon::from_screenshot(with, 0) == left);   // the picture itself unchanged
    CHECK(forwarder_icon::exif_thumbnail(shot_jpg).empty() && forwarder_icon::exif_thumbnail({}).empty());
    CHECK(forwarder_icon::exif_thumbnail(with_exif(jpeg(256, 256))).empty());   // Exif, but no TIFF
    std::vector<uint8_t> broken = with;
    broken[4 + 2 + 6 + 14 + 2 + 8] = 0xF0;   // the thumbnail's place: past the segment
    CHECK(forwarder_icon::exif_thumbnail(broken).empty());
    broken = with;
    broken.resize(40);
    CHECK(forwarder_icon::exif_thumbnail(broken).empty());
    CHECK(forwarder_icon::with_thumbnail(shot_jpg, {}) == shot_jpg);

    // A JPEG of another size, shrunk: 512 x 300 of blue.
    std::vector<uint8_t> blue(512 * 300 * 3);
    for (size_t i = 0; i < blue.size(); i += 3) blue[i] = 20, blue[i + 1] = 60, blue[i + 2] = 200;
    std::vector<uint8_t> big;
    REQUIRE(stbi_write_jpg_to_func(append, &big, 512, 300, 3, blue.data(), 90));
    CHECK(!nro::icon_usable(big));
    const std::vector<uint8_t> shrunk = forwarder_icon::normalize(big);
    CHECK(nro::icon_usable(shrunk) && colour_near(shrunk, 128, 128, 20, 60, 200));

    // A 256 x 256 JPEG already: kept byte for byte.
    CHECK(forwarder_icon::normalize(shrunk) == shrunk);
    // One with EXIF data: made again, without it.
    const std::vector<uint8_t> exif = with_exif(shrunk);
    const std::vector<uint8_t> again = forwarder_icon::normalize(exif);
    CHECK(!nro::icon_usable(exif) && nro::icon_usable(again) && again != exif);
    CHECK(colour_near(again, 128, 128, 20, 60, 200));
    // No image: nothing.
    CHECK(forwarder_icon::normalize({}).empty());
    CHECK(forwarder_icon::normalize({ 1, 2, 3, 4, 5 }).empty());
    CHECK(forwarder_icon::jpeg_from_rgba(nullptr, 1, 1).empty());

    // The stand-in: the PNG in the middle of the pale square.
    const std::vector<uint8_t> stand_in = forwarder_icon::placeholder(png);
    CHECK(nro::icon_usable(stand_in));
    CHECK(colour_near(stand_in, 4, 4, 0xE8, 0xEC, 0xF1) && colour_near(stand_in, 60, 128, 220, 30, 30));
    CHECK(forwarder_icon::placeholder({ 9, 9 }).empty());

    // The badge of a protected one: a PNG transparent but for its bottom
    // right quarter (green), over the blue icon: blue where it is clear,
    // green under it.
    std::vector<uint8_t> mark(64 * 64 * 4, 0);
    for (int y = 32; y < 64; y++)
        for (int x = 32; x < 64; x++) {
            uint8_t* p = &mark[((size_t)y * 64 + x) * 4];
            p[0] = 30, p[1] = 200, p[2] = 160, p[3] = 255;
        }
    std::vector<uint8_t> badge;
    REQUIRE(stbi_write_png_to_func(append, &badge, 64, 64, 4, mark.data(), 64 * 4));
    const std::vector<uint8_t> badged = forwarder_icon::with_badge(shrunk, badge);
    CHECK(nro::icon_usable(badged) && badged != shrunk);
    CHECK(colour_near(badged, 40, 40, 20, 60, 200) && colour_near(badged, 220, 220, 30, 200, 160));
    const std::vector<uint8_t> junk = { 1, 2 };
    CHECK(forwarder_icon::with_badge(shrunk, junk) == shrunk && forwarder_icon::with_badge(junk, badge) == junk);
    // As pixels, for the icon sheet: half covered where the badge is half
    // transparent; a bad size left as it is.
    std::vector<uint8_t> grey(8 * 8 * 4, 100), half(8 * 8 * 4, 0);
    for (size_t i = 0; i < half.size(); i += 4) half[i] = 200, half[i + 3] = 128;
    forwarder_icon::draw_over(grey, 8, half.data(), 8, 8);
    CHECK(std::abs(grey[0] - 150) <= 1 && std::abs(grey[1] - 50) <= 1 && grey[3] > 100);
    std::vector<uint8_t> small(4, 7);
    forwarder_icon::draw_over(small, 8, half.data(), 8, 8);
    CHECK(small == std::vector<uint8_t>(4, 7));
}

static void test_library()
{
    namespace lib = forwarder_library;
    // Every icon once, its image among the resources (read from the
    // repository root, as `make test` runs), the badge's too.
    const auto ids = lib::ids();
    CHECK(ids.size() >= 30);
    for (size_t i = 0; i < ids.size(); i++) {
        CHECK(std::count(ids.begin(), ids.end(), ids[i]) == 1);
        int w = 0, h = 0, comp = 0;
        const std::string png = "resources/" + lib::asset_of(std::string(ids[i]));
        if (!CHECK(stbi_info(png.c_str(), &w, &h, &comp))) std::printf("  %s\n", png.c_str());
        CHECK(w == 256 && h == 256);
    }
    int w = 0, h = 0, comp = 0;
    CHECK(stbi_info((std::string("resources/") + lib::BADGE).c_str(), &w, &h, &comp) && comp == 4);

    // Named in forwarders.json: "lib:<id>", an id no longer there none.
    CHECK(lib::ref_of("files") == "lib:files" && lib::asset_of("files") == "img/forwarder/files.png");
    CHECK(lib::is_ref("lib:files") && lib::id_of("lib:files") == "files");
    CHECK(lib::is_ref("lib:gone") && lib::id_of("lib:gone").empty());
    CHECK(!lib::is_ref("sdmc:/Nintendo/Album/2026/01/01/x.jpg") && lib::id_of("sdmc:/x.jpg").empty() && !lib::is_ref(""));

    // Suggested from its name or its file's, case aside; the first kind
    // that matches; none for a name that says nothing.
    CHECK(lib::suggest("JKSV", "sdmc:/switch/JKSV.nro") == "saves");
    CHECK(lib::suggest("RetroArch", "/switch/retroarch_switch.nro") == "emulation");
    CHECK(lib::suggest("My homebrew", "sdmc:/switch/retroarch/retroarch_switch.nro") == "emulation");
    CHECK(lib::suggest("Goldleaf", "") == "install" && lib::suggest("ftpd", "") == "network");
    CHECK(lib::suggest("NX-Shell", "") == "files" && lib::suggest("Moonlight", "") == "streaming");
    CHECK(lib::suggest("Hekate Toolbox", "") == "reboot" && lib::suggest("Tesla Menu", "") == "overlays");
    CHECK(lib::suggest("hbmenu", "sdmc:/hbmenu.nro") == "launcher" && lib::suggest("sphaira", "") == "launcher");
    CHECK(lib::suggest("Backup and restore", "") == "" && lib::suggest("", "") == "");
    CHECK(lib::suggest("Something", "sdmc:/switch/folder.with.dots/thing.nro") == "");
    // Every suggestion is an icon of the library.
    for (const char* name : { "jksv", "edizon", "tesla", "mods", "goldleaf", "appstore", "nxdumptool", "lockpick",
                              "updater", "moonlight", "nxmp", "music", "ebook", "nxthemes", "nx-shell", "ftpd", "ldn",
                              "missioncontrol", "sys-clk", "hekate", "hbmenu", "retroarch", "album", "chat", "browser",
                              "download", "nxlink", "paint", "clock", "calc", "learn", "toolbox", "tool", "game" })
        CHECK(std::count(ids.begin(), ids.end(), lib::suggest(name, "")) == 1);
}

// The decoded size is capped by area, not only by side: 4096 x 4096 (64 MB
// of RGBA, twice that with the copy) is refused, a screenshot is not.
static void test_icon_cap()
{
    CHECK(forwarder_icon::dimensions_ok(1280, 720));
    CHECK(forwarder_icon::dimensions_ok(4000, 2000));
    CHECK(forwarder_icon::dimensions_ok(1, 1));
    CHECK(!forwarder_icon::dimensions_ok(4096, 4096));
    CHECK(!forwarder_icon::dimensions_ok(4096, 2049));
    CHECK(!forwarder_icon::dimensions_ok(4097, 1));
    CHECK(!forwarder_icon::dimensions_ok(0, 100));
    CHECK(!forwarder_icon::dimensions_ok(-5, 100));
    CHECK(!forwarder_icon::dimensions_ok(100000, 100000));   // the product must not overflow int
    // A PNG header that claims 4096 x 4096 is refused before any decoding.
    std::vector<uint8_t> png = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 13, 'I', 'H', 'D', 'R',
                                 0, 0, 0x10, 0, 0, 0, 0x10, 0, 8, 6, 0, 0, 0, 0, 0, 0, 0 };
    CHECK(forwarder_icon::normalize(png).empty());
    CHECK(forwarder_icon::square_of(png, 50, 256).empty());
    int w = 1, h = 1;
    CHECK(forwarder_icon::rgba_of(png, w, h).empty() && w == 0 && h == 0);
}

int main()
{
    test_icon_cap();
    test_icon();
    test_library();
    test_jpeg();
    test_parse();
    test_files();
    test_registry();
    test_schema();
    test_text();
    test_merge();
    test_gate();
    test_lock_check();
    test_guard();
    test_patches();
    test_stale_loader();
    return CHECK_DONE("forwarders tests passed");
}
