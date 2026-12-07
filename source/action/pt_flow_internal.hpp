// pt_flow_internal — what the pt_flow*.cpp files share and nothing else
// uses: the record of an unlock, which every unlock writes first (config
// relock_pending, pt_flow_unlock.cpp), and the records of extra time and of a
// planned bonus (config extra_*, bonus_*, pt_flow_extra.cpp), which
// pt_flow_restore.cpp reads and clears.
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include "action/pt_logic.hpp"

namespace pt_flow
{

// False when the record could not be saved to the SD card. Setting it waits
// for the write: it must be on the card before the unlock it is for.
bool set_relock_pending(bool on);

// After an unlock attempt that failed: drop the record only when the console
// reads back as locked (the unlock may have gone through and its lock failed).
void settle_failed_unlock();

// The records of extra time today and of extra time planned for a later day,
// as config holds them; clearing one saves config.
pt_logic::ExtraRecord extra_record();
void                  clear_extra_record();
pt_logic::BonusRecord bonus_record();
void                  clear_bonus_record();

}   // namespace pt_flow
