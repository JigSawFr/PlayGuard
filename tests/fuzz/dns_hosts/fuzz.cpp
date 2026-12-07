// libFuzzer target: the files of source/util/dns_hosts.cpp read off the SD
// card: Atmosphère's hosts file, system_settings.ini and emummc.ini. The
// first byte picks the host asked about. Beyond the sanitizers: an emuMMC id
// is -1 or a 16-bit one, the candidate files stay under atmosphere/hosts/
// and never leave the card's tree, the line that redirects a host exists
// exactly when redirects() says so, and the summary and the report always
// come out.
#include <string>

#include "fuzz.h"
#include "util/dns_hosts.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size == 0) return 0;
    const char* const hosts[] = { dns_hosts::PCTL_HOST, dns_hosts::TIME_HOST, "example.org", "" };
    const std::string host = hosts[data[0] % 4];
    const std::string text(reinterpret_cast<const char*>(data) + 1, size - 1);

    const bool hit = dns_hosts::redirects(text, host);
    FUZZ_ASSERT(hit == !dns_hosts::redirecting_line(text, host).empty() || !hit);
    if (!hit) FUZZ_ASSERT(dns_hosts::redirecting_line(text, host).empty());
    dns_hosts::matches(text, host);
    dns_hosts::mitm_disabled(text);

    const int id = dns_hosts::emummc_id(text);
    FUZZ_ASSERT(id >= -1 && id <= 0xFFFF);
    for (const char* nand : { "sysmmc", "emummc", "other", "" })
        for (const std::string& file : dns_hosts::candidates(nand, id)) {
            FUZZ_ASSERT(file.rfind("atmosphere/hosts/", 0) == 0);
            FUZZ_ASSERT(file.find("..") == std::string::npos && file.find('\\') == std::string::npos);
        }

    dns_hosts::Seen seen;
    seen.mitm_off = data[0] & 0x10;
    seen.file = (data[0] & 0x20) ? "atmosphere/hosts/default.txt" : "";
    seen.text = text;
    FUZZ_ASSERT(!dns_hosts::summary(seen).empty());
    FUZZ_ASSERT(!dns_hosts::report(seen, data[0] & 0x40, text).empty());
    return 0;
}
