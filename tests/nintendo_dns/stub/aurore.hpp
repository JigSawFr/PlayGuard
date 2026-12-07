// A stand-in for <aurore.hpp> in the nintendo_dns suite: the file under test
// takes nothing of Aurore but its logger, and the whole header drags in the
// graphics stack. The lines are discarded, but their format strings are
// still checked at compile time.
#pragma once

#include <format>

namespace aurore
{
struct Logger
{
    template <class... A> static void error(std::format_string<A...>, A&&...) {}
    template <class... A> static void warning(std::format_string<A...>, A&&...) {}
    template <class... A> static void info(std::format_string<A...>, A&&...) {}
    template <class... A> static void debug(std::format_string<A...>, A&&...) {}
    template <class... A> static void verbose(std::format_string<A...>, A&&...) {}
};
}   // namespace aurore
