/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include "types/color.h"

namespace mu::engraving {
class EngravingItem;
}

namespace mu::engraving::rendering {
struct PaintOptions
{
    bool isPrinting = false;
    bool invertColors = false;

    // Paint items with their literal color, without substituting the user's displayed default color
    bool ignoreDisplayedDefaultColor = false;

    /// Scaling from score units to view units (logical pixels, so regardless of the device pixel ratio),
    /// for things that should have the same size on screen at any zoom level
    double viewScaling = 1.0;

    std::function<muse::Color(const EngravingItem* item, muse::Color defaultColor)> overrideItemColor;
};
}
