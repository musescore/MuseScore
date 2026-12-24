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

#include "automationregion.h"

#include <algorithm>

#include "engraving/dom/measure.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/system.h"

#include "global/log.h"

using namespace mu::engraving;

static double regionWidth(const AutomationRegion& region)
{
    return region.endMeasure->canvasX() + region.endMeasure->width() - region.startMeasure->canvasX();
}

bool AutomationRegion::isValid() const
{
    return system && startMeasure && endMeasure;
}

utick_t AutomationRegion::startTick() const
{
    IF_ASSERT_FAILED(isValid()) {
        return -1;
    }

    return startMeasure->tick().ticks();
}

utick_t AutomationRegion::lastTick() const
{
    IF_ASSERT_FAILED(isValid()) {
        return -1;
    }

    const utick_t endTick = endMeasure->endTick().ticks();
    return endMeasure->nextMeasureMM() ? endTick - 1 : endTick;
}

bool AutomationRegion::contains(utick_t tick) const
{
    return isValid() && tick >= startTick() && tick <= lastTick();
}

muse::RectF AutomationRegion::canvasRect(staff_idx_t staffIdx) const
{
    const SysStaff* sysStaff = isValid() ? system->staff(staffIdx) : nullptr;
    if (!sysStaff) {
        return muse::RectF();
    }

    const muse::RectF staffCanvasRect = sysStaff->bbox().translated(system->canvasPos());
    return muse::RectF(startMeasure->canvasX(), staffCanvasRect.y(), regionWidth(*this), staffCanvasRect.height());
}

std::optional<double> AutomationRegion::xAtTick(utick_t tick) const
{
    if (!isValid() || regionWidth(*this) <= 0.0) {
        return std::nullopt;
    }

    const Segment* seg = system->score()->tick2leftSegment(Fraction::fromTicks(tick), /*useMMrest*/ true);
    if (!seg) {
        return std::nullopt;
    }

    // The tick may not exactly match that of a segment. For this reason we can only calculate the x position based on
    // a "tickRatio". This ratio is based on the "tick difference" between the tick and the segment's tick, and the
    // duration of the segment (in ticks)...
    const double tickRatio = static_cast<double>(tick - seg->tick().ticks()) / seg->ticks().ticks();
    return (seg->canvasX() - startMeasure->canvasX() + tickRatio * seg->width()) / regionWidth(*this);
}

std::optional<utick_t> AutomationRegion::tickAtX(double x) const
{
    if (!isValid() || regionWidth(*this) <= 0.0) {
        return std::nullopt;
    }

    const double canvasX = startMeasure->canvasX() + x * regionWidth(*this);
    const SegmentType type = SegmentType::Duration | SegmentType::BarLineTypes;

    const Segment* lastSegInRegion = endMeasure->last(type);
    IF_ASSERT_FAILED(lastSegInRegion) {
        return std::nullopt;
    }

    const Segment* prevSeg = nullptr;
    const Segment* nextSeg = nullptr;
    for (const Segment* seg = startMeasure->first(type); seg; seg = seg->next1(type)) {
        if (seg->canvasX() <= canvasX) {
            prevSeg = seg;
        } else {
            nextSeg = seg;
            break;
        }
        if (seg == lastSegInRegion) {
            break;
        }
    }

    // The end barline's tick (when there's a measure after it) is already in the next region...
    const utick_t last = lastTick();

    if (!prevSeg) {
        // The x is before the first segment, so snap to the next segment's tick (or none)...
        return nextSeg ? std::optional(std::min(nextSeg->tick().ticks(), last)) : std::nullopt;
    }

    // No next segment - use prevSeg's own end as a virtual next point
    const double nextCanvasX = nextSeg ? nextSeg->canvasX() : prevSeg->canvasX() + prevSeg->width();
    const utick_t nextTick = nextSeg ? nextSeg->tick().ticks() : prevSeg->tick().ticks() + prevSeg->ticks().ticks();
    const double canvasSpan = nextCanvasX - prevSeg->canvasX();
    const double ratio = canvasSpan > 0.0 ? (canvasX - prevSeg->canvasX()) / canvasSpan : 0.0;

    // Interpolate between prevSeg's tick and the next tick (but don't go past the last tick that belongs to this region)...
    const utick_t prevTick = prevSeg->tick().ticks();
    const utick_t interpolatedTick = prevTick + static_cast<utick_t>(ratio * (nextTick - prevTick));
    return std::min(interpolatedTick, last);
}

std::optional<std::pair<double, double> > AutomationRegion::pointXRange() const
{
    const Segment* firstSeg = isValid() ? startMeasure->first(SegmentType::Duration) : nullptr;
    const Segment* lastSeg = isValid() ? endMeasure->last(SegmentType::Duration) : nullptr;
    if (!firstSeg || !lastSeg || regionWidth(*this) <= 0.0) {
        return std::nullopt;
    }

    const double left = startMeasure->canvasX();
    const double width = regionWidth(*this);
    return std::make_pair((firstSeg->canvasX() - left) / width, (lastSeg->canvasX() + lastSeg->width() - left) / width);
}

bool AutomationRegion::operator==(const AutomationRegion& r) const
{
    return system == r.system && startMeasure == r.startMeasure && endMeasure == r.endMeasure;
}

std::vector<AutomationRegion> AutomationRegion::regions(const System* system)
{
    std::vector<AutomationRegion> result;
    if (!system) {
        return result;
    }

    AutomationRegion region { system, nullptr, nullptr };
    for (const MeasureBase* mb : system->measures()) {
        if (mb->isMeasure()) {
            if (!region.startMeasure) {
                region.startMeasure = toMeasure(mb);
            }
            region.endMeasure = toMeasure(mb);
        } else if (mb->isHBox() && region.startMeasure) {
            // Horizontal boxes end the current region - anything after them belongs to the next one...
            result.push_back(region);
            region.startMeasure = nullptr;
            region.endMeasure = nullptr;
        }
    }

    if (region.startMeasure) {
        result.push_back(region);
    }

    return result;
}

std::optional<AutomationRegion> AutomationRegion::regionAt(const Score* score, utick_t tick)
{
    if (!score) {
        return std::nullopt;
    }

    for (const System* system : score->systems()) {
        for (const AutomationRegion& region : regions(system)) {
            if (region.contains(tick)) {
                return region;
            }
        }
    }

    return std::nullopt;
}
