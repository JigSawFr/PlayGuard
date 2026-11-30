// rules_store — nand/<system>/rules.json on the SD card: read and written
// whole through util/rules_file (which keeps the keys it does not know), for
// the screens that set the play timer's local rules (the weekly budget now).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

#include "util/rules_file.hpp"

namespace rules_store
{

std::string file();   // nand_dir()/rules.json

// What the file holds: `valid` false when there is none or it is unusable
// (`newer` says a later version wrote it).
rules_file::Rules load();

// Writes `r` over the file it was read from. False, with `error`, when the SD
// card refused it or a later version wrote the file (never written over).
bool save(const rules_file::Rules& r, std::string* error = nullptr);

}   // namespace rules_store
