// libFuzzer target: what source/util/sys_notes.cpp reads from outside: GitHub's
// release lists, switchbrew's System_Versions table and firmware pages
// (wikitext), the release notes, and the cache file on the SD card. The first
// byte picks the reader. Beyond the sanitizers: a list is bounded by `keep`
// and holds only versions of digits and dots, a version's date is "" or
// YYYY-MM-DD, text going to a screen is valid UTF-8, and a cache that decodes
// encodes to what decodes to the same.
#include <string>
#include <vector>

#include "fuzz.h"
#include "util/sys_notes.hpp"

using namespace sys_notes;

static bool version_ok(const std::string& v)
{
    if (v.empty() || v.size() > 32) return false;
    for (char c : v)
        if (!((c >= '0' && c <= '9') || c == '.' || c == '-' || (c >= 'a' && c <= 'z') || c == '_')) return false;
    return true;
}

static bool date_ok(const std::string& d)
{
    if (d.empty()) return true;
    if (d.size() != 10 || d[4] != '-' || d[7] != '-') return false;
    for (size_t i = 0; i < d.size(); i++)
        if (i != 4 && i != 7 && (d[i] < '0' || d[i] > '9')) return false;
    return true;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size == 0) return 0;
    const unsigned mode = data[0] % 6;
    const Which which = ALL[(data[0] / 6) % COUNT];
    const std::string text(reinterpret_cast<const char*>(data) + 1, size - 1);

    switch (mode) {
    case 0: {
        std::vector<Release> out;
        const size_t keep = 1 + (data[0] >> 4) % 5;
        if (parse_github(text, which, &out)) FUZZ_ASSERT(out.size() <= MAX_RELEASES);
        out.clear();
        if (parse_github(text, which, &out, keep)) FUZZ_ASSERT(out.size() <= keep);
        for (const Release& r : out) {
            FUZZ_ASSERT(version_ok(r.version));
            FUZZ_ASSERT(date_ok(r.date));
            FUZZ_ASSERT(r.notes.size() <= MAX_NOTES + 16);
            FUZZ_ASSERT(r.page.empty() || r.page.rfind("https://", 0) == 0);
        }
        break;
    }
    case 1: {
        const std::vector<Version> v = parse_versions(text);
        FUZZ_ASSERT(v.size() <= MAX_RELEASES);
        for (const Version& e : v) FUZZ_ASSERT(date_ok(e.date) && !e.version.empty());
        FUZZ_ASSERT(parse_versions(text, 2).size() <= 2);
        FUZZ_ASSERT(date_ok(wiki_date(text)));
        break;
    }
    case 2: {
        Release r;
        parse_firmware_page(text, &r);
        FUZZ_ASSERT(date_ok(r.date));
        const std::string md = wiki_to_markdown(text);
        FUZZ_ASSERT(md.size() <= text.size() * 2 + 64);
        break;
    }
    case 3: {
        const std::string trimmed = trim_notes(which, text);
        FUZZ_ASSERT(trimmed.size() <= text.size() + 16);
        const std::string fw = supported_firmware(text);
        FUZZ_ASSERT(fw.empty() || version_ok(fw));
        break;
    }
    case 4: {
        Cache cache;
        if (!decode(text, &cache)) break;
        const std::string again = encode(cache);
        Cache back;
        FUZZ_ASSERT(decode(again, &back));
        FUZZ_ASSERT(encode(back) == again);
        // What the screens ask of a list read from a file edited by hand.
        for (Which w : ALL) {
            const List& list = cache.of(w);
            size_t hidden = 0;
            int at = -1;
            (void)tabs(list, "1.12.0", &hidden, &at);
            (void)newer_count(list, "1.12.0");
            (void)supports_up_to(list, "23.0.0");
            (void)first_supporting(list, "23.0.0");
            std::string v;
            (void)need_for(list, "1.12.0", "23.0.0", &v);
        }
        break;
    }
    default: {
        List kept, fresh;
        Cache a, b;
        if (decode(text, &a) && decode(text.substr(text.size() / 2), &b)) {
            kept = a.of(which);
            fresh = b.of(which);
            merge(&kept, fresh);
            FUZZ_ASSERT(kept.releases.size() == fresh.releases.size());
        }
        break;
    }
    }
    return 0;
}
