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

#include "global/types/number.h"
#include "global/types/string.h"

#include "engraving/automation/automationtypes.h"
#include "notation/types/automationlane.h"
#include "notation/types/movedirection.h"

#include "notationautomationtypes.h"

namespace mu::engraving {
class Score;
class Staff;
}

namespace mu::notation {
class NotationAutomationAccessibility
{
public:
    struct PointInfo {
        AutomationLane lane = AutomationLane::Dynamics;
        mu::engraving::AutomationCurveKey curveKey;
        const mu::engraving::Staff* staff = nullptr;
        int tick = 0;
        PointData::PointType pointType = PointData::PointType::BOTH;
        std::optional<muse::real_t> value;
    };

    //! NOTE: As with selected score elements, the staff/instrument is only spoken when asked for (i.e. when it's
    //! different from that of the previous point), so that stepping along a staff doesn't repeat it every time
    static muse::String pointDescription(const PointInfo& info, bool includeScope);
    static muse::String valueDescription(const PointInfo& info);
    static muse::String positionDescription(const PointInfo& info);

    static muse::String noTargetDescription(MoveDirection direction, bool hadSelection);
    static muse::String noSelectionDescription();
    static muse::String cannotMoveDescription();
    static muse::String deletedDescription();
    static muse::String cannotDeleteDescription();

private:
    static muse::String laneTitle(AutomationLane lane);
    static muse::String scopeText(const PointInfo& info);
    static muse::String barsAndBeatsText(const mu::engraving::Score* score, int tick);
};
}
