// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/prodinfo.hpp"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <set>

#include "core/sysinfo.h"
#include "util/klog.hpp"
#include "util/number.hpp"
#include "util/paths.hpp"

namespace prodinfo
{

namespace
{
constexpr size_t kSerialOffset  = 0x250;
constexpr size_t kSerialSize    = 0x18;
constexpr size_t kEccCertOffset = 0x480;
constexpr size_t kRsaCertOffset = 0x3FC0;
constexpr size_t kDeviceIdInCert = 0xC6;   // 16 hex digits in the certificate
constexpr uint64_t kDeviceIdMask = 0x00FFFFFFFFFFFFFFull;

bool is_cal0(const std::string& data)
{
    return data.size() >= kSerialOffset + kSerialSize && data.starts_with("CAL0");
}

bool device_id_at(const std::string& data, size_t cert, uint64_t* out)
{
    const size_t at = cert + kDeviceIdInCert;
    if (data.size() < at + 16) return false;
    char hex[17] = {};
    std::memcpy(hex, data.data() + at, 16);
    for (int i = 0; i < 16; i++)
        if (!std::isxdigit((unsigned char)hex[i])) return false;
    *out = *number::parse<uint64_t>(std::string_view(hex, 16), 16) & kDeviceIdMask;   // hex digits, checked above
    return true;
}
}   // namespace

std::string serial_of(const std::string& cal0)
{
    if (!is_cal0(cal0)) {
        klog::verbose("prodinfo", "not a CAL0 dump ({} bytes)", cal0.size());
        return "";
    }
    std::string s(cal0.data() + kSerialOffset, kSerialSize);
    s = s.substr(0, s.find('\0'));
    if (s.empty() || s == SYSINFO_BLANK_SERIAL) {
        klog::verbose("prodinfo", "CAL0 dump has a blank serial");
        return "";
    }
    for (char c : s)
        if (!std::isalnum((unsigned char)c)) {
            klog::verbose("prodinfo", "CAL0 dump has a serial with a character that is not alphanumeric");
            return "";
        }
    return s;
}

bool device_id_of(const std::string& cal0, uint64_t* out)
{
    if (!is_cal0(cal0)) return false;
    // Newer consoles may leave the ECC certificate empty (Atmosphère's
    // ContainsCorrectDeviceId): then the RSA one.
    return device_id_at(cal0, kEccCertOffset, out) || device_id_at(cal0, kRsaCertOffset, out);
}

Found find(const std::string& root, bool device_id_valid, uint64_t device_id)
{
    const std::string rel = "atmosphere/automatic_backups";
    Found found;
    std::set<std::string> serials;
    std::string single_file;
    bool any = false;
    for (const std::string& name : paths::list_files(root + "/" + rel, ".bin")) {
        if (!name.contains("PRODINFO")) continue;
        std::string data;
        if (!paths::read_file(root + "/" + rel + "/" + name, data)) {
            klog::warn("prodinfo", "{}/{} could not be read", rel, name);
            continue;
        }
        klog::verbose("prodinfo", "{}/{} read ({} bytes)", rel, name, data.size());
        const std::string serial = serial_of(data);
        if (serial.empty()) continue;   // BLANK_ / INVALID_ backups
        any = true;
        uint64_t id = 0;
        if (device_id_valid) {
            if (device_id_of(data, &id) && id == (device_id & kDeviceIdMask)) {
                found.source = Source::Matched;
                found.serial = serial;
                found.file   = rel + "/" + name;
                klog::debug("prodinfo", "serial matched this console's device id in {}", found.file);
                return found;
            }
            continue;
        }
        if (serials.insert(serial).second) single_file = rel + "/" + name;
    }
    if (!any) {
        klog::debug("prodinfo", "no PRODINFO backup with a serial in {}", rel);
        return found;
    }
    if (device_id_valid) {
        klog::debug("prodinfo", "{} PRODINFO backup(s) found, none matches this console", rel);
        found.source = Source::Others;
    } else if (serials.size() == 1) {
        klog::debug("prodinfo", "one PRODINFO serial among the backups: {}", single_file);
        found.source = Source::Single;
        found.serial = *serials.begin();
        found.file   = single_file;
    } else {
        klog::debug("prodinfo", "{} different serials among the PRODINFO backups, none chosen", serials.size());
        found.source = Source::Ambiguous;
    }
    return found;
}

}   // namespace prodinfo
