// WaitingImage — a game's icon slot: while its icon is being read it breathes
// (its alpha swells and fades, slowly), then the icon fades in. Without motion
// (Effects › Motion off) the wait is still and the icon appears at once. A game
// that has no icon to wait for is not "waiting": the slot stays still.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>
#include <cstdint>

class WaitingImage : public aurore::Image
{
  public:
    // The game whose icon this slot shows (0: none, the slot rests): it
    // breathes while that icon is not read yet (action/game_icons known()).
    void set_game(uint64_t app_id) { this->game = app_id; }
    bool waiting() const { return this->pulsing; }

    // The icon's texture: as Image::innerSetImage + setFreeTexture(owned),
    // fading in when it replaces a wait.
    void arrive(int texture, bool owned);

    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
              aurore::FrameContext* ctx) override;

    // The breathing's alpha at `phase_us` into its period (µs): 0.45 to 1.
    static float pulse_alpha(aurore::Time phase_us);

  private:
    uint64_t     game = 0;
    bool         pulsing = false;   // as of the last frame
    aurore::Time arrived_at = 0;   // the icon came then (µs): it fades in; 0 at rest
};
