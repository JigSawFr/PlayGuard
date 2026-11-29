// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/game_tile.hpp"

#include <algorithm>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/effects.hpp>
#include <aurore/cadran/ui/motion.hpp>

#include "action/game_icons.hpp"
#include "ui/play_ui.hpp"

namespace
{
constexpr float MARGIN = 8;
constexpr float PADDING = 8;
constexpr float COVER = GameTile::WIDTH - 2 * MARGIN - 2 * PADDING;   // 144
}   // namespace

GameTile::GameTile()
{
    this->setAxis(aurore::Axis::COLUMN);
    this->setAlignItems(aurore::AlignItems::STRETCH);
    this->setWidth(WIDTH - 2 * MARGIN);
    this->setMargins(MARGIN, MARGIN, MARGIN, MARGIN);
    this->setPadding(PADDING, PADDING, PADDING, PADDING);
    this->setCornerRadius(10);
    this->setHighlightCornerRadius(12);
    this->setFocusable(true);

    this->icon = new WaitingImage();
    this->icon->setWidth(COVER);
    this->icon->setHeight(COVER);
    this->icon->setCornerRadius(8);
    this->icon->setThemeColor("backgroundColor", "cadran/well");
    // Until the icon arrives (or for a game without one): the placeholder,
    // its own size in the middle of the cover.
    if (const int waiting = game_icons::placeholder()) {
        this->icon->setScalingType(aurore::ImageScalingType::CENTER);
        this->icon->innerSetImage(waiting);
        this->icon->setFreeTexture(false);
    }
    this->addView(this->icon);

    this->name = new aurore::Label();
    this->name->setFontSize(17);
    this->name->setSingleLine(true);
    this->name->setMarginTop(8);
    this->addView(this->name);

    this->detail = new aurore::Label();
    this->detail->setFontSize(15);
    this->detail->setSingleLine(true);
    this->detail->setThemeColor("textColor", "cadran/text3");
    this->detail->setMarginTop(2);
    this->addView(this->detail);
}

void GameTile::set_name(const std::string& text)
{
    this->name->setText(text);
}

void GameTile::set_detail(const std::string& text)
{
    this->detail->setText(text);
}

void GameTile::set_name_color(const char* key)
{
    this->name->setThemeColor("textColor", key);
}

void GameTile::set_detail_color(const char* key)
{
    this->detail->setThemeColor("textColor", key);
}

void GameTile::set_icon_texture(int texture, bool owned)
{
    if (texture == 0) return;
    // The one shown before is freed only if it was this tile's own: the flag
    // still says so while it is replaced. Arriving in place of the wait, the
    // cover fades in.
    this->icon->setScalingType(aurore::ImageScalingType::FIT);
    this->icon->arrive(texture, owned);
    this->iconed = true;
}

void GameTile::set_icon_game(uint64_t app_id)
{
    this->icon->set_game(app_id);
}

void GameTile::clear_icon()
{
    if (!this->iconed) return;
    this->icon->clear();
    this->icon->setAlpha(1.0f);
    this->iconed = false;
}
