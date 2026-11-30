// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "ui/play_ui.hpp"

#include <aurore/cadran/ui/live_prefs.hpp>

#include "util/config.hpp"
#include "util/week_start.hpp"

namespace ui
{

int week_first()
{
    return week_start::first(config::get().week_start, live_prefs::locale());
}

}   // namespace ui
