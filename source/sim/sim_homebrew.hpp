// sim_homebrew — the made-up homebrew of the desktop and web simulators, as
// .nro files on the simulated SD card (paths::sd_root()), so Console ›
// Forwarders has something to make a forwarder for. sim_forwarder.cpp.
// Never compiled for the Switch.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

namespace sim_homebrew
{

// Writes those of them that are not there yet under `sd_root`/switch.
void seed(const std::string& sd_root);
// The album's screenshots of PLAYGUARD_SIM_FORWARDERS (sim_album.cpp), those
// not there yet, under `sd_root`/Nintendo/Album.
void seed_album(const std::string& sd_root);
// The SD card's icons folder (config/playguard/icons) with a few pictures to choose from.
void seed_icons(const std::string& sd_root);

}   // namespace sim_homebrew
