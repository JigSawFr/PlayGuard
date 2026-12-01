// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/sys_updates.hpp"

#include <aurore/extern/nlohmann/json.hpp>

#include "bl_latest.h"
#include "core/console_info.h"
#include "util/json_util.hpp"

namespace sys_updates
{

// The parsing of tags, release URLs and switchbrew's table is boreale-link's
// (bl_latest.h), the same code the agent runs: one copy.
std::string version_of_tag(const std::string& tag)
{
    char v[BL_LATEST_VER_MAX];
    return bl_version_of_tag(tag.c_str(), v, sizeof v) ? v : "";
}

std::string tag_of_url(const std::string& url)
{
    char t[64];
    return bl_tag_of_url(url.c_str(), t, sizeof t) ? t : "";
}

std::string firmware_of_versions(const std::string& wikitext)
{
    BlFirmwareScan scan;
    bl_firmware_scan_init(&scan);
    bl_firmware_scan_feed(&scan, wikitext.data(), wikitext.size());
    return bl_firmware_scan_end(&scan);
}

std::string hekate_version(const std::string& bytes)
{
    char v[16];
    return console_hekate_version((const uint8_t*)bytes.data(), bytes.size(), v) ? v : "";
}

std::string syspatch_version(const std::string& logged)
{
    // Cut at a suffix: "v1.6.3.0-b962f75" (its commit) -> "v1.6.3.0".
    return version_of_tag(logged.substr(0, logged.find_first_of("-+ ")));
}

std::string encode_latest(const Latest& latest, int64_t at)
{
    nlohmann::json j = { { "schema", 1 },
                         { "checked", at },
                         { "atmosphere", latest.atmosphere },
                         { "hekate", latest.hekate },
                         { "firmware", latest.firmware },
                         { "syspatch", latest.syspatch } };
    return j.dump(1);
}

bool decode_latest(const std::string& text, Latest* out, int64_t* at)
{
    Latest l;
    int64_t when = 0;
    const bool ok = json_util::parse_with(text, [&](const nlohmann::json& j) {
        if (!j.is_object() || json_util::newer_schema(j, 1)) return false;
        // Each one through version_of_tag: what is not a version is not known.
        l.atmosphere = version_of_tag(json_util::string_at(j, "atmosphere"));
        l.hekate     = version_of_tag(json_util::string_at(j, "hekate"));
        l.firmware   = version_of_tag(json_util::string_at(j, "firmware"));
        l.syspatch   = version_of_tag(json_util::string_at(j, "syspatch"));
        when         = json_util::integer_or(j, "checked", 0);
        return true;
    });
    if (!ok) return false;
    *out = l;
    *at  = when;
    return true;
}

}   // namespace sys_updates
