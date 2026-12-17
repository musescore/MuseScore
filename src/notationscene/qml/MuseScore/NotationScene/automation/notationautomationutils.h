/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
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

#include "draw/types/geometry.h"
#include "engraving/types/types.h"
#include "translation.h"
#include "notation/types/automationlane.h"

namespace mu::engraving {
class Measure;
class System;
}

namespace mu::notation {
struct PolylineKey;
struct PolylineData;

class NotationAutomationUtils
{
public:
    static muse::TranslatableString laneTitle(AutomationLane lane);

    static muse::RectF regionCanvasRect(const mu::engraving::System* system, mu::engraving::staff_idx_t staffIdx,
                                        const mu::engraving::Measure* startMeasure, const mu::engraving::Measure* endMeasure);
    static int regionLastTick(const mu::engraving::Measure* endMeasure);
    static int tickFromXInPolyline(const PolylineKey& key, const PolylineData& data, double x);
};
}
