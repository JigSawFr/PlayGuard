// week_start — the first day of the week PlayGuard draws: the user's choice
// (config.json "week_start", 0 Sunday to 6 Saturday) or, until they choose,
// the one CLDR gives for the language's country. Plain C++ over strings and
// integers, so a host suite runs it (tests/week_start). Days are numbered as
// the console numbers them: 0 Sunday, 1 Monday … 6 Saturday.
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

namespace week_start
{

constexpr int FOLLOW_LANGUAGE = -1;   // nothing chosen: the language's first day

// CLDR's firstDay for a language, as the catalogs name it ("fr", "fr-CA",
// "pt-BR", "en-US"…): 0 for en-US, fr-CA, ja, ko, pt, pt-BR, zh-Hans (China)
// and zh-Hant (Taiwan); 1 for de, es, es-419 (the world's value), fr, it, nl,
// ru. A language with no catalog reads English's, as the app's text does.
int default_for(const std::string& language);

// The first day to draw: `chosen` when it is a day, else the language's.
int first(int chosen, const std::string& language);

// A day's place in the week, 0 for the first day to 6 for the last.
int place(int wday, int first_day);

// The day at a place: the inverse of place().
int day_at(int place_in_week, int first_day);

}   // namespace week_start
