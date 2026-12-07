// Host tests for source/action/nintendo_dns.cpp: which of Nintendo's servers
// the SD card's DNS.mitm setup sends elsewhere. The answer is read once a
// run (Atmosphère reads it once), so each scenario runs in a child process
// with its own SD card folder: no hosts file, a hosts file blocking the
// parental-control server, one blocking the time server only, DNS.mitm turned
// off in system_settings.ini, the emuMMC's own file by its id, and the report.
#include "check.h"
#include "temp_dir.hpp"

#include <cstdlib>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

#include "action/nintendo_dns.hpp"
#include "util/dns_hosts.hpp"
#include "util/paths.hpp"

static void put(const std::string& relative, const std::string& text)
{
    const std::string path = paths::sd_root() + "/" + relative;
    const size_t slash = path.rfind('/');
    // ensure_dir makes one level: walk the parts.
    for (size_t at = path.find('/', 2); at != std::string::npos && at <= slash; at = path.find('/', at + 1))
        paths::ensure_dir(path.substr(0, at));
    REQUIRE(paths::atomic_write(path, text, nullptr));
}

static void scenario_none()
{
    paths::set_nand("sysmmc");
    CHECK(!nintendo_dns::pctl_blocked());
    CHECK(!nintendo_dns::time_blocked());
    CHECK(!nintendo_dns::redirected("example.org"));
    const std::string r = nintendo_dns::report();
    CHECK(!r.empty());
    nintendo_dns::at_start();
}

static void scenario_pctl()
{
    paths::set_nand("sysmmc");
    put("atmosphere/hosts/sysmmc.txt", "# block\n127.0.0.1 api-%.pctl.srv.nintendo.net\n");
    CHECK(nintendo_dns::pctl_blocked());
    CHECK(!nintendo_dns::time_blocked());
    CHECK(!nintendo_dns::redirected("example.org"));
    CHECK(nintendo_dns::redirected(dns_hosts::PCTL_HOST));
}

static void scenario_time_only()
{
    paths::set_nand("sysmmc");
    put("atmosphere/hosts/sysmmc.txt", "127.0.0.1 ctest.cdn.nintendo.net\n127.0.0.1 aauth-%.ndas.srv.nintendo.net\n");
    CHECK(nintendo_dns::time_blocked());
    CHECK(!nintendo_dns::pctl_blocked());
}

static void scenario_mitm_off()
{
    paths::set_nand("sysmmc");
    put("atmosphere/hosts/sysmmc.txt", "127.0.0.1 *nintendo*\n");
    put("atmosphere/config/system_settings.ini", "[atmosphere]\nenable_dns_mitm = u8!0x0\n");
    CHECK(!nintendo_dns::pctl_blocked());
    CHECK(!nintendo_dns::time_blocked());
}

static void scenario_emummc_id()
{
    paths::set_nand("emummc");
    put("emuMMC/emummc.ini", "[emummc]\nenabled = 1\nid = 0x0002\n");
    put("atmosphere/hosts/emummc_0002.txt", "127.0.0.1 *nintendo*\n");
    // The sysMMC's file is not the one read here.
    put("atmosphere/hosts/emummc.txt", "# nothing\n");
    CHECK(nintendo_dns::pctl_blocked());
    CHECK(nintendo_dns::time_blocked());
}

static void scenario_report_with_log()
{
    paths::set_nand("sysmmc");
    put("atmosphere/hosts/sysmmc.txt", "127.0.0.1 api-%.pctl.srv.nintendo.net\n");
    put("atmosphere/logs/dns_mitm_startup.log", "line one\nredirecting api-%.pctl.srv.nintendo.net\n");
    const std::string r = nintendo_dns::report();
    CHECK(r.find("redirecting api-") != std::string::npos);
}

static void scenario_unknown_nand()
{
    // Neither SysMMC nor emuMMC (no Atmosphère seen): no hosts file is tried.
    paths::set_nand("other");
    put("atmosphere/hosts/sysmmc.txt", "127.0.0.1 *nintendo*\n");
    CHECK(!nintendo_dns::pctl_blocked());
}

// Runs `scenario` in a child, in a fresh folder: the cached read is per process.
static void run(const char* name, void (*scenario)())
{
    fflush(stdout);
    fflush(stderr);
    const pid_t pid = fork();
    REQUIRE(pid >= 0);
    if (pid == 0) {
        TempDir tmp(name, TempDir::Enter);
        scenario();
        _exit(*check_failures_() == 0 ? 0 : 1);
    }
    int status = 0;
    REQUIRE(waitpid(pid, &status, 0) == pid);
    if (!CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0)) fprintf(stderr, "  in scenario %s\n", name);
}

int main()
{
    run("none", scenario_none);
    run("pctl", scenario_pctl);
    run("time", scenario_time_only);
    run("mitm_off", scenario_mitm_off);
    run("emummc", scenario_emummc_id);
    run("report", scenario_report_with_log);
    run("other", scenario_unknown_nand);
    CHECK_DONE("nintendo_dns");
}
