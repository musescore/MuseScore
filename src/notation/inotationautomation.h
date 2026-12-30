/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include "async/notification.h"
#include "global/types/ret.h"

#include "engraving/automation/automationdata.h"
#include "engraving/automation/automationtypes.h"

#include "notation/notationtypes.h"

namespace mu::engraving {
class Score;
}

namespace mu::notation {
using AutomationType = mu::engraving::AutomationType;
using AutomationCurveKey = mu::engraving::AutomationCurveKey;
using AutomationCurveKeyList = mu::engraving::AutomationCurveKeyList;
using AutomationCurve = mu::engraving::AutomationCurve;
using AutomationCurveMap = mu::engraving::AutomationCurveMap;
using AutomationPointEdit = mu::engraving::AutomationPointEdit;
using AutomationPointEdits = mu::engraving::AutomationPointEdits;
using AutomationPointKey = mu::engraving::AutomationPointKey;
using AutomationChanges = mu::engraving::AutomationChanges;
using AutomationData = mu::engraving::AutomationData;
using AutomationDataPtr = mu::engraving::AutomationDataPtr;
using AutomationDataConstPtr = mu::engraving::AutomationDataConstPtr;

struct AutomationActionResult {
    enum class Action : unsigned char {
        Navigate,
        NudgeValue,
        NudgePosition,
        Delete,
    };

    enum class Status : unsigned char {
        Done,
        NoTarget,
        NoSelection,
        NotAllowed,
    };

    Action action = Action::Navigate;
    Status status = Status::Done;
    MoveDirection direction = MoveDirection::Undefined;
    std::vector<AutomationPointKey> previousSelection;
};

class INotationAutomation
{
public:
    virtual ~INotationAutomation() = default;

    virtual bool isAutomationModeEnabled() const = 0;
    virtual void setAutomationModeEnabled(bool enabled) = 0;
    virtual muse::async::Notification automationModeEnabledChanged() const = 0;

    virtual AutomationDataConstPtr automationData() const = 0;
    virtual void editPoints(const AutomationCurveKey& key, AutomationPointEdits& edits) = 0;

    //! NOTE: For the current lane
    virtual AutomationCurveKeyList staffCurveKeys(const mu::engraving::Score* score) const = 0;

    virtual std::vector<AutomationPointKey> selectedPoints() const = 0;
    virtual void setSelectedPoints(const std::vector<AutomationPointKey>& points) = 0;
    virtual muse::async::Notification selectedPointsChanged() const = 0;

    virtual muse::async::Notification resetEditStateRequested() const = 0;

    virtual muse::Ret navigate(MoveDirection direction, bool toTopBottom) = 0;
    virtual muse::Ret nudge(MoveDirection direction, bool more) = 0;
    virtual muse::Ret deleteSelected(MoveDirection selectDirection) = 0;

    //! NOTE: Sent once an action has finished (after any change to the selection)
    virtual muse::async::Channel<AutomationActionResult> actionFinished() const = 0;
};

using INotationAutomationPtr = std::shared_ptr<INotationAutomation>;
}
