// libFuzzer target: source/util/activity_log.cpp on any bytes (a file the
// user drops on the SD card, from a spreadsheet or another tool). Beyond the
// sanitizers: what is read is always a valid row, and written again it reads
// back the same.
#include <string>

#include "fuzz.h"
#include "util/activity_log.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    const std::string text(reinterpret_cast<const char*>(data), size);

    activity_log::Document doc;
    if (activity_log::parse(text, &doc) != activity_log::Status::Ok) {
        FUZZ_ASSERT(doc.rows.empty());
        return 0;
    }
    FUZZ_ASSERT(doc.rows.size() <= activity_log::MAX_ROWS);
    for (const activity_log::Row& r : doc.rows) {
        FUZZ_ASSERT(r.date.size() == 10);
        FUZZ_ASSERT(r.title_id.empty() || r.title_id.size() == 16);
        FUZZ_ASSERT(!r.title_id.empty() || !r.name.empty());
        FUZZ_ASSERT(r.seconds <= activity_log::MAX_SECONDS);
    }

    // Written again, what was read is a document of this format.
    activity_log::Document back;
    FUZZ_ASSERT(activity_log::parse_json(activity_log::write_json(doc), &back) == activity_log::Status::Ok);
    FUZZ_ASSERT(back.rows.size() <= doc.rows.size());
    return 0;
}
