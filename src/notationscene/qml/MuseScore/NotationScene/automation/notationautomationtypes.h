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

#include <map>
#include <vector>

#include "draw/types/geometry.h"
#include "global/containers.h"

#include "engraving/types/types.h"

namespace mu::engraving {
class Measure;
class System;
}

namespace muse::uicomponents {
class PolylinePlot;
}

namespace mu::notation {
// A polyline can be uniquely identified using the system, staff, and startTick...
struct PolylineKey {
    const mu::engraving::System* system = nullptr;
    const mu::engraving::staff_idx_t staffIdx = muse::nidx;
    const int startTick = -1;

    PolylineKey() = default;
    PolylineKey(const mu::engraving::System* system, mu::engraving::staff_idx_t staffIdx, int startTick)
        : system(system), staffIdx(staffIdx), startTick(startTick) {}

    bool isValid() const;
    bool operator==(const PolylineKey& k) const;
    bool operator<(const PolylineKey& k) const;
};

struct PointData {
    enum class PointType : unsigned char {
        UNKNOWN,
        IN,
        OUT,
        BOTH
    };
    int polylinePointIndex = -1;
    int tick = -1;
    muse::PointF pointF;
    PointType pointType = PointType::UNKNOWN;
    bool isPending = false; // true while the user is adding/dragging the point (before committing to the model)

    PointData() = default;
    PointData(int polylinePointIndex, int tick, const muse::PointF& pointF, PointType pointType, bool isPending = false)
        : polylinePointIndex(polylinePointIndex), tick(tick), pointF(pointF), pointType(pointType), isPending(isPending) {}
};

struct PolylineData {
    muse::uicomponents::PolylinePlot* polyline = nullptr;
    std::vector<PointData> pointsData;
    //! NOTE: Horizontal boxes can break up the staves of a system, so a polyline covers a "region" - a run
    //! of measures bounded by horizontal boxes and/or the system itself...
    const mu::engraving::Measure* startMeasure = nullptr;
    const mu::engraving::Measure* endMeasure = nullptr;

    PolylineData() = default;
    PolylineData(muse::uicomponents::PolylinePlot* polyline, const std::vector<PointData>& pointsData,
                 const mu::engraving::Measure* startMeasure, const mu::engraving::Measure* endMeasure)
        : polyline(polyline), pointsData(pointsData), startMeasure(startMeasure), endMeasure(endMeasure) {}
};

using PolylineMap = std::map<PolylineKey, PolylineData>;
}
