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

#include <gmock/gmock.h>

#include "notation/inotationautomation.h"

namespace mu::notation {
class NotationAutomationMock : public INotationAutomation
{
public:
    MOCK_METHOD(bool, isAutomationModeEnabled, (), (const, override));
    MOCK_METHOD(void, setAutomationModeEnabled, (bool enabled), (override));
    MOCK_METHOD(muse::async::Notification, automationModeEnabledChanged, (), (const, override));

    MOCK_METHOD(AutomationDataConstPtr, automationData, (), (const, override));
    MOCK_METHOD(void, editPoints, (const AutomationCurveKey& key, AutomationPointEdits & edits), (override));

    MOCK_METHOD(AutomationCurveKeyList, staffCurveKeys, (const mu::engraving::Score* score), (const, override));

    MOCK_METHOD(std::vector<AutomationPointKey>, selectedPoints, (), (const, override));
    MOCK_METHOD(void, setSelectedPoints, (const std::vector<AutomationPointKey>& points), (override));
    MOCK_METHOD(muse::async::Notification, selectedPointsChanged, (), (const, override));

    MOCK_METHOD(muse::async::Notification, resetEditStateRequested, (), (const, override));

    MOCK_METHOD(muse::Ret, navigate, (MoveDirection direction, bool toTopBottom), (override));
    MOCK_METHOD(muse::Ret, nudge, (MoveDirection direction, bool more), (override));
    MOCK_METHOD(muse::Ret, deleteSelected, (MoveDirection selectDirection), (override));

    MOCK_METHOD(muse::async::Channel<AutomationActionResult>, actionFinished, (), (const, override));
};
}
