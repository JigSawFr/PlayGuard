// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/waiting_image.hpp"

#include <algorithm>
#include <cmath>

#include <aurore/cadran/ui/effects.hpp>
#include <aurore/cadran/ui/motion.hpp>

#include "action/game_icons.hpp"

namespace
{
constexpr aurore::Time PERIOD_US = 1400000;   // one breath
constexpr float        FADE_US = 180000.0f;   // the icon's arrival
constexpr float        LOW = 0.45f;
constexpr float        TWO_PI = 6.2831853f;
}   // namespace

float WaitingImage::pulse_alpha(aurore::Time phase_us)
{
    const float t = (float)(phase_us % PERIOD_US) / (float)PERIOD_US;
    return LOW + (1.0f - LOW) * (0.5f - 0.5f * std::cos(t * TWO_PI));
}

void WaitingImage::arrive(int texture, bool owned)
{
    if (texture == 0) return;
    this->innerSetImage(texture);
    this->setFreeTexture(owned);
    if (this->pulsing && effects::motion()) {
        this->arrived_at = motion::now();
        this->setAlpha(0.02f);
    } else {
        this->setAlpha(1.0f);
    }
    this->pulsing = false;
}

void WaitingImage::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
                        aurore::FrameContext* ctx)
{
    this->pulsing = this->game && game_icons::wanted() && !game_icons::known(this->game);
    if (this->pulsing && effects::motion()) {
        this->setAlpha(pulse_alpha(motion::now()));
    } else if (this->arrived_at) {
        const float t = motion::progress(this->arrived_at, FADE_US);
        this->setAlpha(std::max(0.02f, motion::ease_out(t)));
        if (t >= 1.0f) this->arrived_at = 0;
    }
    aurore::Image::draw(vg, x, y, width, height, style, ctx);
}
