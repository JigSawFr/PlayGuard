// Host tests for source/util/week_start.cpp: the first day CLDR gives each
// catalog's language, the user's choice over it, and the places of the days.
#include "check.h"

#include "util/week_start.hpp"

using namespace week_start;

static void test_defaults()
{
    // Sunday first: en-US, fr-CA, ja, ko, pt, pt-BR, zh-Hans, zh-Hant.
    for (const char* l : { "en-US", "fr-CA", "ja", "ko", "pt", "pt-BR", "zh-Hans", "zh-Hant" })
        CHECK(default_for(l) == 0);
    // Monday first: de, es, es-419, fr, it, nl, ru.
    for (const char* l : { "de", "es", "es-419", "fr", "it", "nl", "ru" })
        CHECK(default_for(l) == 1);
    // Regions of the console's language the catalogs do not name.
    CHECK(default_for("fr-FR") == 1 && default_for("es-MX") == 1 && default_for("de-AT") == 1);
    CHECK(default_for("en-GB") == 0 && default_for("en") == 0);   // English's text is en-US's
    CHECK(default_for("") == 0 && default_for("xx") == 0);        // unknown: English's
    CHECK(default_for("nlx") == 0 && default_for("deu") == 0);    // a prefix is not a language
}

static void test_first()
{
    CHECK(first(FOLLOW_LANGUAGE, "fr") == 1 && first(FOLLOW_LANGUAGE, "en-US") == 0);
    for (int d = 0; d < 7; d++) CHECK(first(d, "fr") == d && first(d, "ja") == d);   // a choice wins
    CHECK(first(7, "fr") == 1 && first(-2, "ja") == 0 && first(100, "de") == 1);     // not a day: the language's
}

static void test_places()
{
    // Monday first: Monday 0 … Sunday 6; Sunday first: Sunday 0 … Saturday 6.
    CHECK(place(1, 1) == 0 && place(0, 1) == 6 && place(6, 1) == 5);
    CHECK(place(0, 0) == 0 && place(6, 0) == 6);
    CHECK(place(0, 6) == 1 && place(6, 6) == 0);   // Saturday first
    for (int f = 0; f < 7; f++)
        for (int p = 0; p < 7; p++) {
            CHECK(place(day_at(p, f), f) == p);
            CHECK(day_at(p, f) >= 0 && day_at(p, f) <= 6);
        }
}

int main()
{
    test_defaults();
    test_first();
    test_places();
    CHECK_DONE("week_start");
}
