// ntp_client: the address lookup cannot hold the timeout, the stop or the
// exit (getaddrinfo blocks); util/lingering keeps the thread of a lookup that
// did not answer, and joins it once it has.
#include <netdb.h>
#include <sys/socket.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <thread>

#include "check.h"
#include "core/platform.h"
#include "util/lingering.hpp"
#include "util/ntp_client.hpp"

using namespace std::chrono;

extern "C" bool platform_random(void* buf, size_t size)
{
    std::memset(buf, 7, size);
    return true;
}

extern "C" uint64_t bl_now_ms(void)
{
    return (uint64_t)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

namespace {

std::atomic<int> g_calls{ 0 };
std::atomic<bool> g_release{ false };

int loopback(const char*, addrinfo** out)
{
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    return ::getaddrinfo("127.0.0.1", "9", &hints, out);
}

// A lookup that stays blocked until the test lets it go.
int blocked(const char* host, addrinfo** out)
{
    g_calls++;
    while (!g_release.load()) std::this_thread::sleep_for(milliseconds(10));
    return loopback(host, out);
}

int failing(const char*, addrinfo**)
{
    g_calls++;
    return EAI_NONAME;
}

long long ms_since(steady_clock::time_point t)
{
    return duration_cast<milliseconds>(steady_clock::now() - t).count();
}

std::atomic<bool> g_stop{ false };
bool stop_now() { return g_stop.load(); }

void test_timeout_is_kept()
{
    g_release = false;
    ntp::set_resolver(&blocked);
    const auto t = steady_clock::now();
    const ntp::Reply r = ntp::fetch("slow.example.org", 300, 2, nullptr);
    const long long took = ms_since(t);
    CHECK(!r.ok);
    CHECK(r.kind == ntp::Error::Timeout);
    CHECK(took >= 250 && took < 900);
    CHECK(r.error.find("lookup") != std::string::npos);
    CHECK(lingering::pending() == 1);
    // Still blocked: nothing to join, and drain says so without waiting long.
    CHECK(lingering::reap() == 1);
    CHECK(lingering::drain(milliseconds(60)) == 1);
    g_release = true;
    CHECK(lingering::drain(milliseconds(2000)) == 0);
    CHECK(lingering::pending() == 0);
}

void test_stop_cuts_the_lookup()
{
    g_release = false;
    g_stop = false;
    ntp::set_resolver(&blocked);
    std::thread later([]() { std::this_thread::sleep_for(milliseconds(150)); g_stop = true; });
    const auto t = steady_clock::now();
    const ntp::Reply r = ntp::fetch("slow.example.org", 5000, 2, &stop_now);
    const long long took = ms_since(t);
    later.join();
    CHECK(!r.ok);
    CHECK(r.kind == ntp::Error::Timeout);
    CHECK(took >= 100 && took < 600);
    CHECK(r.error.find("quitting") != std::string::npos);
    g_release = true;
    CHECK(lingering::drain(milliseconds(2000)) == 0);
    g_stop = false;
}

void test_lookup_error_and_no_server()
{
    ntp::set_resolver(&failing);
    const ntp::Reply r = ntp::fetch("nowhere.example.org", 500, 2, nullptr);
    CHECK(!r.ok && r.kind == ntp::Error::Lookup);
    CHECK(r.error.find("lookup failed") != std::string::npos);
    CHECK(lingering::pending() == 0);

    // A lookup that answers: the exchange itself fails (nobody listens on the
    // discard port), not the lookup.
    ntp::set_resolver(&loopback);
    const ntp::Reply n = ntp::fetch("local.example.org", 300, 1, nullptr);
    CHECK(!n.ok && n.kind != ntp::Error::Lookup && n.kind != ntp::Error::BadHost);
    CHECK(lingering::pending() == 0);

    CHECK(ntp::fetch("", 300, 1, nullptr).kind == ntp::Error::BadHost);
    ntp::set_resolver(nullptr);
}

void test_lingering()
{
    CHECK(lingering::pending() == 0);
    std::atomic<bool> end{ false }, ended{ false };
    lingering::keep(std::thread([&]() {
                        while (!end.load()) std::this_thread::sleep_for(milliseconds(5));
                        ended = true;
                    }),
                    [&]() { return ended.load(); }, "test thread");
    CHECK(lingering::pending() == 1);
    CHECK(lingering::reap() == 1);
    end = true;
    CHECK(lingering::drain(milliseconds(2000)) == 0);
    CHECK(ended.load());
    // A thread that is not joinable is not kept.
    lingering::keep(std::thread(), []() { return true; }, "empty");
    CHECK(lingering::pending() == 0);
}

}   // namespace

int main()
{
    test_lingering();
    test_timeout_is_kept();
    test_stop_cuts_the_lookup();
    test_lookup_error_and_no_server();
    return CHECK_DONE("ntp_client tests passed");
}
