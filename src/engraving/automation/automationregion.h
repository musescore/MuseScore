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

#include <optional>
#include <utility>
#include <vector>

#include "draw/types/geometry.h"
#include "engraving/types/types.h"

#include "automationtypes.h"

namespace mu::engraving {
class Measure;
class Score;
class System;

//! NOTE: Horizontal boxes can break up the staves of a system, so automation is laid out in "regions" - runs of measures
//! bounded by horizontal boxes and/or the system itself
struct AutomationRegion {
    const System* system = nullptr;
    const Measure* startMeasure = nullptr;
    const Measure* endMeasure = nullptr;

    bool isValid() const;

    utick_t startTick() const;
    //! NOTE: A point on the region's end tick is at the start of the next measure (so it belongs to whatever follows the
    //! region) unless the region ends the score
    utick_t lastTick() const;
    bool contains(utick_t tick) const;

    muse::RectF canvasRect(staff_idx_t staffIdx) const;

    //! NOTE: x is relative to the region's canvas rect (0..1)
    std::optional<double> xAtTick(utick_t tick) const;
    std::optional<utick_t> tickAtX(double x) const;
    //! NOTE: The x range covered by the region's first and last duration segments
    std::optional<std::pair<double, double> > pointXRange() const;

    bool operator==(const AutomationRegion& r) const;

    static std::vector<AutomationRegion> regions(const System* system);
    static std::optional<AutomationRegion> regionAt(const Score* score, utick_t tick);
};
}
