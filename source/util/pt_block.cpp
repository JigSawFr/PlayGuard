// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/pt_block.hpp"
#include "util/klog.hpp"

#include <aurore/extern/nlohmann/json.hpp>
#include <format>

#include "util/json_util.hpp"
#include "util/klog.hpp"
#include "util/app_paths.hpp"
#include "util/paths.hpp"

namespace pt_block
{

namespace
{
std::string word_hex(uint16_t w)
{
    return std::format("{:04X}", w);
}

int digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
}   // namespace

std::string to_hex(const Block& b)
{
    std::string out;
    out.reserve(WORDS * 4);
    for (uint16_t w : b) out += word_hex(w);
    return out;
}

bool from_hex(const std::string& hex, Block* out)
{
    if (hex.size() != WORDS * 4) return false;
    Block b{};
    for (size_t i = 0; i < WORDS; i++) {
        unsigned w = 0;
        for (size_t k = 0; k < 4; k++) {
            const int d = digit(hex[i * 4 + k]);
            if (d < 0) return false;
            w = (w << 4) | (unsigned)d;
        }
        b[i] = (uint16_t)w;
    }
    if (out) *out = b;
    return true;
}

const std::array<std::string, 7>& english_days()
{
    static const std::array<std::string, 7> days = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    return days;
}

std::string field_name(size_t index, const std::array<std::string, 7>& days)
{
    if (index < 2) return "header [" + std::to_string(index) + "]";
    if (index < 7) return "[" + std::to_string(index) + "] (reserved)";
    if (index >= WORDS) return "[" + std::to_string(index) + "]";
    static const char* const PARTS[4] = { "[+0]", "flag", "minutes", "[+3]" };
    const size_t day = (index - 7) / 4;
    return days[day] + " " + PARTS[(index - 7) % 4];
}

std::vector<Change> diff(const Block& before, const Block& after)
{
    std::vector<Change> out;
    for (size_t i = 0; i < WORDS; i++)
        if (before[i] != after[i]) out.push_back({ i, before[i], after[i] });
    return out;
}

std::string report(const Reference& ref, const Block& now, const std::string& now_at)
{
    std::string text = "PlayGuard - play-timer block (145601 GetPlayTimerSettings, 34 x u16)\n";
    text += "Reference: " + ref.saved_at + (ref.firmware.empty() ? "" : " (firmware " + ref.firmware + ")") + "\n";
    text += "Now:       " + now_at + "\n\n";
    const auto changes = diff(ref.block, now);
    if (changes.empty()) text += "No value changed.\n";
    for (const auto& c : changes) {
        text += std::format("  u16[{:2}] {:<16} {} -> {}  ({} -> {})\n", c.index, field_name(c.index, english_days()),
                            word_hex(c.before), word_hex(c.after), c.before, c.after);
    }
    text += "\nreference " + to_hex(ref.block) + "\nnow       " + to_hex(now) + "\n";
    return text;
}

std::string reference_path()
{
    return paths::play_timer_dir() + "/block.json";
}

bool save_reference(const Reference& ref, std::string* error)
{
    // A newer version's reference is never written over; the keys this
    // version does not know stay.
    nlohmann::json j = nlohmann::json::object();
    {
        std::string old;
        nlohmann::json prev;
        if (paths::read_file(reference_path(), old) && json_util::parse(old, &prev) && prev.is_object()) {
            if (json_util::newer_schema(prev, SCHEMA)) {
                klog::warn("pt_block", "reference is from a newer version (schema {}), not overwritten",
                           json_util::integer_or(prev, "schema", 1));
                if (error) *error = "Saved by a newer version";
                return false;
            }
            j = prev;
        }
    }
    j["format"]   = "playguard-play-timer-block";
    j["schema"]   = SCHEMA;
    j["saved_at"] = ref.saved_at;
    j["firmware"] = ref.firmware;
    j["block"]    = to_hex(ref.block);
    const bool written = paths::atomic_write(reference_path(), j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) + "\n",
                                             error);
    if (written) klog::info("pt", "play-timer reference block saved (firmware {})", ref.firmware);
    else klog::error("pt", "play-timer reference block not written{}", error ? ": " + *error : std::string());
    return written;
}

bool load_reference(Reference* out)
{
    std::string text;
    if (!paths::read_file(reference_path(), text)) {
        klog::debug("pt", "no play-timer reference block saved");
        return false;
    }
    return json_util::parse_with(text, [out](const nlohmann::json& j) {
        if (!j.is_object() || json_util::string_at(j, "format") != "playguard-play-timer-block") return false;
        // A newer version's reference reads as absent (the file stays as it is).
        if (json_util::newer_schema(j, SCHEMA)) {
            klog::info("pt_block", "reference schema {} is newer than {}, read as absent", json_util::integer_or(j, "schema", 1), SCHEMA);
            return false;
        }
        Reference r;
        if (!from_hex(json_util::string_at(j, "block"), &r.block)) return false;
        r.saved_at = json_util::string_at(j, "saved_at");
        r.firmware = json_util::string_at(j, "firmware");
        if (out) *out = r;
        return true;
    });
}

}   // namespace pt_block
