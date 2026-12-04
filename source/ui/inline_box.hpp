// inline_box — takes a layout box out of a screen's column, its lines left
// in its place. cadran::List::apply dresses only the direct children of the
// screen's column (cards, icons, section headers): lines left in a box of the
// screen's XML stay flat, without a card or an icon.
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <vector>

#include <aurore.hpp>

namespace ui
{

// Call it after the lines are added and before cadran::List::apply. The box is
// deleted: its pointer is not to be used afterwards.
inline void inline_box(aurore::Box* box)
{
    if (!box)
        return;
    aurore::Box* parent = box->getParent();
    if (!parent)
        return;
    const auto& siblings = parent->getChildren();
    int at               = 0;
    while (at < (int)siblings.size() && siblings[at] != box)
        at++;
    const std::vector<aurore::View*> lines = box->getChildren();
    for (aurore::View* line : lines) {
        box->removeView(line, false);
        parent->addView(line, at++);
    }
    parent->removeView(box, true);
}

}   // namespace ui
