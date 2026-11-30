// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/rules_store.hpp"

#include "util/paths.hpp"

namespace rules_store
{

std::string file()
{
    return paths::nand_dir() + "/rules.json";
}

rules_file::Rules load()
{
    std::string text;
    if (!paths::read_file(file(), text)) return {};
    return rules_file::parse(text);
}

bool save(const rules_file::Rules& r, std::string* error)
{
    const std::string text = rules_file::format(r);
    if (text.empty()) {
        if (error) *error = "rules.json was written by a newer version";
        return false;
    }
    if (!paths::ensure_dir(paths::nand_dir())) {
        if (error) *error = "cannot create " + paths::nand_dir();
        return false;
    }
    return paths::atomic_write(file(), text, error);
}

}   // namespace rules_store
