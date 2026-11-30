// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "util/week_start.hpp"

#include <cstring>

namespace week_start
{

namespace
{
bool starts_with(const std::string& s, const char* prefix)
{
    return s.compare(0, std::strlen(prefix), prefix) == 0;
}
}   // namespace

int default_for(const std::string& language)
{
    // Monday: the languages whose CLDR value is Monday (es-419 has none of
    // its own: the world's, 001, Monday). Sunday: the others the app ships.
    for (const char* monday : { "de", "es", "fr", "it", "nl", "ru" }) {
        if (!starts_with(language, monday)) continue;
        const size_t n = std::strlen(monday);
        if (language.size() != n && language[n] != '-' && language[n] != '_') continue;
        return language == "fr-CA" || language == "fr_CA" ? 0 : 1;
    }
    return 0;
}

int first(int chosen, const std::string& language)
{
    return chosen >= 0 && chosen <= 6 ? chosen : default_for(language);
}

int place(int wday, int first_day)
{
    return ((wday - first_day) % 7 + 7) % 7;
}

int day_at(int place_in_week, int first_day)
{
    return ((place_in_week + first_day) % 7 + 7) % 7;
}

}   // namespace week_start
