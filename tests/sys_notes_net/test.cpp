// Host tests for source/util/sys_notes_net.cpp, built twice from this file:
// - sys_notes_net (-D__SWITCH__, the console's path): fetch() asks GitHub's
//   release list for a product (a fake http_cache::get below), switchbrew's
//   System_Versions table for the firmware, then each tab's page when asked;
//   a failed read or an answer that is not a list is an error naming the
//   source; a firmware page that fails leaves its notes empty and reports the
//   first failure without failing the list; the body limits are passed on.
// - sys_notes_sim (the desktop build): PLAYGUARD_SIM_SYS_NOTES, a folder
//   whose <key>.json, System_Versions.wiki and <version>.wiki files answer,
//   or "offline", or unset (offline too).
#include "check.h"
#include "temp_dir.hpp"

#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "util/github_auth.hpp"
#include "util/http.hpp"
#include "util/http_cache.hpp"
#include "util/paths.hpp"
#include "util/sys_notes.hpp"

using namespace sys_notes;

// The fake network: the body of each URL served, or absent ("not served").
static std::map<std::string, std::string> s_pages;
static std::vector<std::string>          s_asked;
static std::vector<size_t>               s_limits;

namespace github_auth
{
std::string token() { return "ghp_faketoken"; }
std::string api_url(const std::string& path) { return "https://api.github.com/" + path; }
std::vector<std::string> api_headers(const std::string& t) { return { "Authorization: Bearer " + t }; }
}   // namespace github_auth

namespace http_cache
{
http::Result<http::Reply> get(const std::string& url, size_t max_bytes, long, const http::Headers&, bool*)
{
    s_asked.push_back(url);
    s_limits.push_back(max_bytes);
    const auto it = s_pages.find(url);
    if (it == s_pages.end()) return std::unexpected(http::Failure{ "not served" });
    return http::Reply{ it->second, 200, "" };
}
}   // namespace http_cache

static const char* RELEASES =
    "[{\"tag_name\":\"1.12.1\",\"html_url\":\"https://github.com/o/r/releases/tag/1.12.1\",\"draft\":false,"
    "\"prerelease\":false,\"published_at\":\"2026-10-16T10:00:00Z\",\"body\":\"Support was added for 23.0.0.\"},"
    "{\"tag_name\":\"1.12.0\",\"html_url\":\"https://github.com/o/r/releases/tag/1.12.0\",\"draft\":false,"
    "\"prerelease\":false,\"published_at\":\"2026-09-27T10:00:00Z\",\"body\":\"Older.\"}]";

static const char* VERSIONS =
    "{| class=\"wikitable\"\n|-\n! System version \n! Release date\n! Package1 build date\n|-\n"
    "| [[22.5.0]]\n| June 16, 2026 (UTC)\n| \n|-\n"
    "| [[23.0.0]]\n| September 10, 2026 (UTC)\n| \n|-\n"
    "| [[23.0.1]]\n| October 1, 2026 (UTC)\n| \n|}\n";

static const std::string REL_URL = "https://api.github.com/repos/Atmosphere-NX/Atmosphere/releases?per_page=20";
static const std::string VER_URL = "https://switchbrew.org/w/index.php?title=System_Versions&action=raw";

#ifdef __SWITCH__
static void reset()
{
    s_pages.clear();
    s_asked.clear();
    s_limits.clear();
}

static void test_github()
{
    reset();
    CHECK(std::string(repo(Which::Atmosphere)) == "Atmosphere-NX/Atmosphere");
    s_pages[REL_URL] = RELEASES;
    List list;
    std::string err;
    CHECK(fetch(Which::Atmosphere, "1.12.0", false, &list, &err));
    CHECK(err.empty());
    if (!CHECK(list.releases.size() == 2)) return;
    CHECK(list.releases[0].version == "1.12.1" && list.releases[0].date == "2026-10-16");
    CHECK(s_asked.size() == 1 && s_limits[0] == 2 * 1024 * 1024);
    // A new fetch replaces the list, it does not add to it.
    CHECK(fetch(Which::Atmosphere, "1.12.0", false, &list, &err));
    CHECK(list.releases.size() == 2);
}

static void test_github_failures()
{
    reset();
    List list;
    list.releases.resize(3);
    std::string err;
    CHECK(!fetch(Which::Atmosphere, "", false, &list, &err));
    CHECK(list.releases.empty());
    CHECK(err == "Atmosphere-NX/Atmosphere: not served");
    // Not a release list (a rate-limit answer).
    s_pages[REL_URL] = "{\"message\":\"API rate limit exceeded\"}";
    err.clear();
    CHECK(!fetch(Which::Atmosphere, "", false, &list, &err));
    CHECK(err == "Atmosphere-NX/Atmosphere: not a release list");
    // No error pointer: still just false.
    CHECK(!fetch(Which::Atmosphere, "", false, &list, nullptr));
}

static void test_firmware()
{
    reset();
    s_pages[VER_URL] = VERSIONS;
    List list;
    std::string err;
    CHECK(fetch(Which::Firmware, "22.5.0", false, &list, &err));
    CHECK(err.empty());
    if (!CHECK(list.releases.size() == 3)) return;
    CHECK(list.releases[0].version == "23.0.1" && list.releases[0].date == "2026-10-01");
    CHECK(list.releases[0].page == "https://switchbrew.org/wiki/23.0.1");
    // The table alone: no page asked.
    CHECK(s_asked.size() == 1 && s_limits[0] == 512 * 1024);
}

static void test_firmware_pages()
{
    reset();
    s_pages[VER_URL] = VERSIONS;
    s_pages["https://switchbrew.org/w/index.php?title=23.0.1&action=raw"] = "== Changes ==\n* Something changed.\n";
    List list;
    std::string err;
    // Some tab's page is not served: the list is still good, the first
    // failure is reported, the pages that came are read.
    CHECK(fetch(Which::Firmware, "22.5.0", true, &list, &err));
    CHECK(s_asked.size() > 1);
    CHECK(err.empty() || err.find("switchbrew ") == 0);
    CHECK(list.releases.size() == 3);
}

static void test_firmware_failures()
{
    reset();
    List list;
    std::string err;
    CHECK(!fetch(Which::Firmware, "", false, &list, &err));
    CHECK(err == "switchbrew: not served");
    s_pages[VER_URL] = "nothing like a table";
    err.clear();
    CHECK(!fetch(Which::Firmware, "", false, &list, &err));
    CHECK(err == "switchbrew: no versions in its table");
}

int main()
{
    test_github();
    test_github_failures();
    test_firmware();
    test_firmware_pages();
    test_firmware_failures();
    CHECK_DONE("sys_notes_net");
}
#else
// The desktop: a folder of files in place of the network.
static void test_sim()
{
    TempDir tmp("sys_notes_sim", TempDir::Enter);
    const std::string dir = tmp.path() + "/answers";
    CHECK(paths::ensure_dir(dir));
    CHECK(paths::atomic_write(dir + "/atmosphere.json", RELEASES, nullptr));
    CHECK(paths::atomic_write(dir + "/System_Versions.wiki", VERSIONS, nullptr));
    setenv("PLAYGUARD_SIM_SYS_NOTES", dir.c_str(), 1);

    List list;
    std::string err;
    CHECK(fetch(Which::Atmosphere, "", false, &list, &err));
    CHECK(list.releases.size() == 2);
    // No hekate.json there: offline, named by its repository.
    CHECK(!fetch(Which::Hekate, "", false, &list, &err));
    CHECK(err.find("simulated: no connection") != std::string::npos);
    CHECK(err.find(repo(Which::Hekate)) == 0);
    CHECK(fetch(Which::Firmware, "22.5.0", true, &list, &err));
    CHECK(list.releases.size() == 3);

    setenv("PLAYGUARD_SIM_SYS_NOTES", "offline", 1);
    CHECK(!fetch(Which::Atmosphere, "", false, &list, &err));
    CHECK(!fetch(Which::Firmware, "", false, &list, &err));
    CHECK(err.find("switchbrew: ") == 0);
    unsetenv("PLAYGUARD_SIM_SYS_NOTES");
    CHECK(!fetch(Which::Atmosphere, "", false, &list, &err));
}

int main()
{
    test_sim();
    CHECK_DONE("sys_notes_sim");
}
#endif
