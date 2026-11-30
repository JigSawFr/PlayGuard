// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/play_hours.hpp"

#include <algorithm>
#include <cmath>

#include <aurore/cadran/ui/cadran_frame.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>

#include "ui/play_ui.hpp"
#include "util/week_start.hpp"

namespace
{
constexpr float ROW_H   = 20.0f;   // a square's height (its width: the room over 24)
constexpr float GAP     = 3.0f;
constexpr float NAME_W  = 58.0f;   // the days' names, before the squares
constexpr float TEXT    = 15.0f;
}   // namespace

PlayHoursView::PlayHoursView()
{
    this->setFocusable(false);
    this->font = aurore::Application::getDefaultFont();
    // The rows, then the hours under them.
    this->setHeight(std::ceil(7 * (ROW_H + GAP) + TEXT * this->scale() * 1.6f));
}

float PlayHoursView::scale() const { return aurore::Label::getFontScale(); }

void PlayHoursView::show(const PlayStats& s)
{
    for (auto& day : this->hour_s) std::fill(std::begin(day), std::end(day), 0u);
    this->top = 0;
    this->today = s.windows_ok ? s.day_wday[0] : -1;
    if (s.windows_ok && s.hours_ok)
        for (int k = 0; k < 7; k++)
            for (int h = 0; h < 24; h++) {
                const uint32_t v = s.hours.hour_s[k][h];
                this->hour_s[s.day_wday[k] % 7][h] = v;
                this->top = std::max(this->top, v);
            }
    this->setHeight(std::ceil(7 * (ROW_H + GAP) + TEXT * this->scale() * 1.6f));
}

void PlayHoursView::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
                         aurore::FrameContext* ctx)
{
    (void)style;
    (void)ctx;
    (void)height;
    const float s = this->scale();
    const NVGcolor ink = cadran::kit::color("cadran/text");
    const NVGcolor fill = aurore::Application::getTheme()["cadran/teal"];
    const float name_w = NAME_W * s;
    const float cell_w = (width - name_w) / 24.0f;
    nvgFontFaceId(vg, this->font);
    nvgFontSize(vg, TEXT * s);
    const int first_day = ui::week_first();   // the week's rows start there
    for (int r = 0; r < 7; r++) {
        const int d = week_start::day_at(r, first_day);
        const float top_y = y + r * (ROW_H + GAP);
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFillColor(vg, this->a(d == this->today ? fill : nvgTransRGBA(ink, 170)));
        nvgText(vg, x, top_y + ROW_H / 2, ui::day_short(d).c_str(), nullptr);
        for (int h = 0; h < 24; h++) {
            const uint32_t v = this->hour_s[d][h];
            // Nothing played: a faint square; else the stronger, the more.
            const NVGcolor c = v && this->top ? nvgTransRGBA(fill, (unsigned char)(60 + 195.0f * (float)v / (float)this->top))
                                              : nvgTransRGBA(ink, 18);
            nvgBeginPath(vg);
            nvgRoundedRect(vg, x + name_w + h * cell_w, top_y, cell_w - GAP, ROW_H, 4);
            nvgFillColor(vg, this->a(c));
            nvgFill(vg);
        }
    }
    // The hours under the squares: midnight, 6, noon, 18, midnight.
    const float hours_y = y + 7 * (ROW_H + GAP) + 2;
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
    nvgFillColor(vg, this->a(nvgTransRGBA(ink, 150)));
    static constexpr const char* HOURS[5] = { "00:00", "06:00", "12:00", "18:00", "24:00" };
    for (int i = 0; i < 5; i++) {
        const int   h  = i * 6;
        const float at = x + name_w + h * cell_w - (h == 24 ? GAP : 0);
        nvgTextAlign(vg, (h == 0 ? NVG_ALIGN_LEFT : h == 24 ? NVG_ALIGN_RIGHT : NVG_ALIGN_CENTER) | NVG_ALIGN_TOP);
        nvgText(vg, at, hours_y, HOURS[i], nullptr);
    }
}

aurore::View* PlayHoursView::create() { return new PlayHoursView(); }
