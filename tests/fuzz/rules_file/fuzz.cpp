// libFuzzer target: nand/<system>/rules.json (source/util/rules_file.cpp),
// written by this app and by the agent and edited by hand. Beyond the
// sanitizers: a valid file has seven limits within 0..1440, a budget and
// pauses within their bounds, a newer schema is never valid and never
// formatted; what format() writes parses back to the same rules, and writing
// that again changes nothing.
#include <string>

#include "fuzz.h"
#include "util/rules_file.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    const std::string text(reinterpret_cast<const char*>(data), size);
    rules_file::Rules r = rules_file::parse(text);
    if (r.newer) {
        FUZZ_ASSERT(!r.valid);
        FUZZ_ASSERT(rules_file::format(r).empty());
        return 0;
    }
    if (!r.valid) return 0;
    for (int i = 0; i < 7; i++) FUZZ_ASSERT(r.nominal[i] <= 1440);
    FUZZ_ASSERT(r.week_budget_min <= 7 * 24 * 60);
    FUZZ_ASSERT(r.week_first_day >= -1 && r.week_first_day <= 6);
    FUZZ_ASSERT((r.breaks_interval_min == 0) == (r.breaks_pause_min == 0));
    if (r.breaks_interval_min) {
        FUZZ_ASSERT(r.breaks_interval_min >= rules_file::BREAKS_MIN_INTERVAL && r.breaks_interval_min <= rules_file::BREAKS_MAX_INTERVAL);
        FUZZ_ASSERT(r.breaks_pause_min >= rules_file::BREAKS_MIN_PAUSE && r.breaks_pause_min <= rules_file::BREAKS_MAX_PAUSE);
    }

    const std::string out = rules_file::format(r);
    FUZZ_ASSERT(!out.empty());
    const rules_file::Rules back = rules_file::parse(out);
    FUZZ_ASSERT(back.valid && !back.newer);
    FUZZ_ASSERT(back.active == r.active);
    for (int i = 0; i < 7; i++) FUZZ_ASSERT(back.nominal[i] == r.nominal[i]);
    FUZZ_ASSERT(back.week_budget_min == r.week_budget_min);
    FUZZ_ASSERT(back.week_first_day == r.week_first_day);
    FUZZ_ASSERT(back.breaks_interval_min == r.breaks_interval_min);
    FUZZ_ASSERT(back.breaks_pause_min == r.breaks_pause_min);
    FUZZ_ASSERT(rules_file::format(back) == out);
    return 0;
}
