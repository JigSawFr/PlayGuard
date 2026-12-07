// Host tests for source/util/ntp_client.cpp, the paths that need no server
// (the port is always 123): a host that is empty or holds a NUL is refused;
// `stop` ends the query before any lookup, and while waiting for an answer;
// a numeric address with nobody listening ends in a failed reply with a
// reason, never a success; PLAYGUARD_SIM_NTP=offline is a lookup failure.
#include "check.h"

#include <chrono>
#include <cstdlib>
#include <string>

#include "core/platform.h"
#include "util/ntp_client.hpp"

// The console's random source (core/platform.c needs libnx): bytes from the
// C library are enough for a request cookie.
extern "C" bool platform_random(void* buf, size_t size)
{
    unsigned char* p = static_cast<unsigned char*>(buf);
    for (size_t i = 0; i < size; i++) p[i] = (unsigned char)(rand() & 0xFF);
    return true;
}

static bool stop_now() { return true; }
static int s_calls;
static bool stop_after_a_while() { return ++s_calls > 3; }

static void test_bad_host()
{
    ntp::Reply r = ntp::fetch("");
    CHECK(!r.ok && r.kind == ntp::Error::BadHost && !r.error.empty());
    r = ntp::fetch(std::string("pool.\0example", 13));
    CHECK(!r.ok && r.kind == ntp::Error::BadHost);
}

static void test_stop_before_lookup()
{
    const auto t0 = std::chrono::steady_clock::now();
    const ntp::Reply r = ntp::fetch("pool.example.invalid", 2500, 2, stop_now);
    CHECK(!r.ok && r.kind == ntp::Error::Timeout);
    CHECK(r.error.find("quitting") != std::string::npos);
    CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(500));
}

static void test_no_server()
{
    // Nothing answers on the loopback's port 123: refused or silent, but a
    // failure with a reason, within the timeout and not forever.
    const auto t0 = std::chrono::steady_clock::now();
    const ntp::Reply r = ntp::fetch("127.0.0.1", 300, 1);
    CHECK(!r.ok);
    CHECK(r.kind != ntp::Error::None && !r.error.empty());
    CHECK(r.unix_seconds == 0);
    CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(5));
}

static void test_stop_while_waiting()
{
    // A silent address ("discard"-like: 192.0.2.1, TEST-NET-1, may be
    // unroutable here): stop_after_a_while() ends the wait well before 10 s.
    s_calls = 0;
    const auto t0 = std::chrono::steady_clock::now();
    const ntp::Reply r = ntp::fetch("192.0.2.1", 10000, 1, stop_after_a_while);
    CHECK(!r.ok);
    CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(5));
}

static void test_simulated_offline()
{
    setenv("PLAYGUARD_SIM_NTP", "offline", 1);
    const ntp::Reply r = ntp::fetch("pool.ntp.org");
    CHECK(!r.ok && r.kind == ntp::Error::Lookup && !r.error.empty());
    unsetenv("PLAYGUARD_SIM_NTP");
}

int main()
{
    test_bad_host();
    test_stop_before_lookup();
    test_no_server();
    test_stop_while_waiting();
    test_simulated_offline();
    CHECK_DONE("ntp_client");
}
