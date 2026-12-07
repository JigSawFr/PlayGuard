#include "check.h"
#include "util/refresh_gate.hpp"

using namespace std::chrono;

int main()
{
    RefreshGate g;
    const RefreshGate::Clock::time_point t0{};
    const auto three = milliseconds(3000);
    CHECK(g.due(t0 + seconds(100), three));              // the first call
    CHECK(!g.due(t0 + seconds(100) + milliseconds(1000), three));
    CHECK(!g.due(t0 + seconds(100) + milliseconds(2999), three));
    CHECK(g.due(t0 + seconds(103), three));              // exactly the interval
    CHECK(!g.due(t0 + seconds(104), three));             // counted from the last yes
    g.invalidate();
    CHECK(g.due(t0 + seconds(104), three));              // asked for
    CHECK(g.due(t0 + seconds(50), three));               // the clock went back: not stuck
    CHECK(!g.due(t0 + seconds(51), three));
    return CHECK_DONE("refresh_gate tests passed");
}
