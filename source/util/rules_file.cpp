// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/rules_file.hpp"

#include <aurore/extern/nlohmann/json.hpp>

#include "util/json_util.hpp"

namespace rules_file
{

namespace
{
constexpr int NOLIMIT = 1440;
constexpr int BUDGET_MAX = 7 * 24 * 60;

// "breaks": two integers in range, the pause shorter than the interval;
// anything else is off (0, 0) and never spoils the rest of the file.
void breaks_of(const nlohmann::json& j, uint16_t* interval_min, uint16_t* pause_min)
{
    *interval_min = *pause_min = 0;
    if (!j.contains("breaks") || !j["breaks"].is_object()) return;
    int64_t interval = 0, pause = 0;
    if (json_util::integer_at(j["breaks"], "interval", &interval) && json_util::integer_at(j["breaks"], "pause", &pause) &&
        interval >= BREAKS_MIN_INTERVAL && interval <= BREAKS_MAX_INTERVAL && pause >= BREAKS_MIN_PAUSE &&
        pause <= BREAKS_MAX_PAUSE && pause < interval) {
        *interval_min = static_cast<uint16_t>(interval);
        *pause_min = static_cast<uint16_t>(pause);
    }
}
}   // namespace

Rules parse(const std::string& text)
{
    Rules r;
    nlohmann::json j;
    if (!json_util::parse(text, &j) || !j.is_object()) return r;
    r.raw = text;
    if (json_util::newer_schema(j, SCHEMA)) {
        r.newer = true;
        return r;
    }
    if (json_util::integer_or(j, "schema", 1) < 1) return r;
    const nlohmann::json* nominal = json_util::array_at(j, "nominal");
    if (!nominal || nominal->size() != 7) return r;
    for (int d = 0; d < 7; d++) {
        const nlohmann::json& v = (*nominal)[d];
        if (!v.is_number_integer()) return r;
        const int64_t m = v.get<int64_t>();
        if (m < 0 || m > NOLIMIT) return r;
        r.nominal[d] = static_cast<uint16_t>(m);
    }
    if (j.contains("active") && j["active"].is_boolean()) r.active = j["active"].get<bool>();
    int64_t budget = 0;
    if (json_util::integer_at(j, "week_budget_min", &budget) && budget > 0)
        r.week_budget_min = static_cast<uint16_t>(budget > BUDGET_MAX ? BUDGET_MAX : budget);
    int64_t first = 0;
    if (json_util::integer_at(j, "week_first_day", &first) && first >= 0 && first <= 6)
        r.week_first_day = static_cast<int>(first);
    breaks_of(j, &r.breaks_interval_min, &r.breaks_pause_min);
    r.valid = true;
    return r;
}

std::string format(const Rules& r)
{
    if (r.newer) return "";
    nlohmann::json j;
    if (!json_util::parse(r.raw, &j) || !j.is_object()) j = nlohmann::json::object();
    j["schema"] = SCHEMA;
    j["active"] = r.active;
    nlohmann::json nominal = nlohmann::json::array();
    for (int d = 0; d < 7; d++) nominal.push_back(r.nominal[d] > NOLIMIT ? NOLIMIT : r.nominal[d]);
    j["nominal"] = nominal;
    if (r.week_budget_min > 0) j["week_budget_min"] = r.week_budget_min;
    else j.erase("week_budget_min");
    if (r.week_first_day >= 0 && r.week_first_day <= 6) j["week_first_day"] = r.week_first_day;
    else j.erase("week_first_day");
    // The key is touched only when the settings changed from what the file
    // says: an unusable one (a newer version's shape) is otherwise left alone.
    uint16_t was_interval = 0, was_pause = 0;
    breaks_of(j, &was_interval, &was_pause);
    if (r.breaks_interval_min != was_interval || r.breaks_pause_min != was_pause) {
        if (r.breaks_interval_min > 0 && r.breaks_pause_min > 0) {
            nlohmann::json b = nlohmann::json::object();
            const auto old = j.find("breaks");
            if (old != j.end() && old->is_object()) b = *old;   // what a newer version added to it
            b["interval"] = r.breaks_interval_min;
            b["pause"] = r.breaks_pause_min;
            j["breaks"] = b;
        } else {
            j.erase("breaks");
        }
    }
    return j.dump() + "\n";
}

}   // namespace rules_file
