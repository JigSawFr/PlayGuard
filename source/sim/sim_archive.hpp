// sim_archive — the simulated console's day-by-day history: the archive
// (util/activity_archive) holds, from the first start, four months of made-up
// play (the same fictional games and accounts as the Activity tab) before the
// last week, which each read of the play data adds as the console would. Made
// only when the system's archive folder has no year file yet;
// PLAYGUARD_SIM_NO_ARCHIVE leaves it empty.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

void sim_seed_activity_archive();
