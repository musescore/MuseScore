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

#include "notationautomationaccessibility.h"

#include "translation.h"

#include "engraving/dom/measure.h"
#include "engraving/dom/part.h"
#include "engraving/dom/score.h"
#include "engraving/dom/sig.h"
#include "engraving/dom/staff.h"

#include "notationautomationdisplaymapping.h"

using namespace mu::notation;
using namespace mu::engraving;

String NotationAutomationAccessibility::laneTitle(AutomationLane lane)
{
    switch (lane) {
    case AutomationLane::Dynamics: return muse::mtrc("notation/automation", "Dynamics");
    case AutomationLane::Tempo: return muse::mtrc("notation/automation", "Tempo");
    case AutomationLane::Volume: return muse::mtrc("notation/automation", "Volume");
    case AutomationLane::Pan: return muse::mtrc("notation/automation", "Pan");
    case AutomationLane::MasterVolume: return muse::mtrc("notation/automation", "Master volume");
    case AutomationLane::MasterPan: return muse::mtrc("notation/automation", "Master pan");
    }

    return String();
}

String NotationAutomationAccessibility::scopeText(const PointInfo& info)
{
    if (info.curveKey.isGlobal() || !info.staff) {
        return String();
    }

    String partName;
    if (const Part* part = info.staff->part()) {
        partName = part->longName(Fraction::fromTicks(info.tick));
        if (partName.isEmpty()) {
            partName = part->partName();
        }
    }

    if (info.curveKey.trackId()) {
        return partName;
    }

    const String staff = muse::mtrc("engraving", "Staff %1").arg(info.staff->idx() + 1);
    return partName.isEmpty() ? staff : String(u"%1 (%2)").arg(staff, partName);
}

String NotationAutomationAccessibility::barsAndBeatsText(const Score* score, int tick)
{
    const TimeSigMap* sigmap = score->sigmap();

    int bar = 0;
    int beat = 0;
    int ticks = 0;
    sigmap->tickValues(tick, &bar, &beat, &ticks);

    const int ticksPerBeat = ticks_beat(sigmap->timesig(tick).timesig().denominator());
    const double beatNumber = beat + 1 + ticks / static_cast<double>(ticksPerBeat);

    const Measure* measure = score->tick2measure(Fraction::fromTicks(tick));
    const int displayedBar = measure ? measure->measureNumber() + 1 : bar + 1;

    StringList parts;
    //: %1 will be replaced by the measure number.
    parts << muse::mtrc("notation/automation", "Measure %1").arg(bar + 1);
    if (displayedBar != bar + 1) {
        //: %1 will be replaced by the measure number as displayed in the score (e.g. when the numbering is offset).
        parts << muse::mtrc("notation/automation", "Displayed measure %1").arg(displayedBar);
    }
    //: %1 will be replaced by the beat number within the measure, which can be fractional (e.g. 2.5).
    parts << muse::mtrc("notation/automation", "Beat %1").arg(String::number(beatNumber, 2));

    return parts.join(u", ");
}

String NotationAutomationAccessibility::pointDescription(const PointInfo& info, bool includeScope)
{
    StringList parts;

    if (includeScope) {
        const String scope = scopeText(info);
        if (!scope.isEmpty()) {
            parts << scope;
        }
    }

    //: %1 will be replaced by the name of an automation type (e.g. "Dynamics", "Tempo", "Volume").
    parts << muse::mtrc("notation/automation", "%1 node").arg(laneTitle(info.lane));

    const String value = valueDescription(info);
    if (!value.isEmpty()) {
        parts << value;
    }

    if (info.staff && info.staff->score()) {
        parts << barsAndBeatsText(info.staff->score(), info.tick);
    }

    return parts.join(u", ");
}

String NotationAutomationAccessibility::valueDescription(const PointInfo& info)
{
    if (!info.value) {
        return String();
    }

    const String value = NotationAutomationDisplayMapping::valueText(automationTypeOf(info.lane), *info.value);
    switch (info.pointType) {
    case PointData::PointType::IN:
        //: The value of the incoming side of an automation node. %1 will be replaced by the value (e.g. "50%", "-6 dB").
        return muse::mtrc("notation/automation", "Incoming %1").arg(value);
    case PointData::PointType::OUT:
        //: The value of the outgoing side of an automation node. %1 will be replaced by the value (e.g. "50%", "-6 dB").
        return muse::mtrc("notation/automation", "Outgoing %1").arg(value);
    case PointData::PointType::BOTH:
    case PointData::PointType::UNKNOWN:
        break;
    }

    return value;
}

String NotationAutomationAccessibility::positionDescription(const PointInfo& info)
{
    if (!info.staff || !info.staff->score()) {
        return String();
    }

    return barsAndBeatsText(info.staff->score(), info.tick);
}

String NotationAutomationAccessibility::noSelectionDescription()
{
    return muse::mtrc("notation/automation", "No node selected");
}

String NotationAutomationAccessibility::cannotMoveDescription()
{
    return muse::mtrc("notation/automation", "Can’t move node");
}

String NotationAutomationAccessibility::deletedDescription()
{
    return muse::mtrc("notation/automation", "Node deleted");
}

String NotationAutomationAccessibility::cannotDeleteDescription()
{
    return muse::mtrc("notation/automation", "Can’t delete node");
}

String NotationAutomationAccessibility::noTargetDescription(MoveDirection direction, bool hadSelection)
{
    if (!hadSelection) {
        return muse::mtrc("notation/automation", "No nodes");
    }

    switch (direction) {
    case MoveDirection::Left: return muse::mtrc("notation/automation", "No previous node");
    case MoveDirection::Right: return muse::mtrc("notation/automation", "No next node");
    case MoveDirection::Up: return muse::mtrc("notation/automation", "No node above");
    case MoveDirection::Down: return muse::mtrc("notation/automation", "No node below");
    case MoveDirection::Undefined: break;
    }

    return String();
}
