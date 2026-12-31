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

#include "notation/view/inotationscene.h"

namespace mu::notation {
class NotationSceneMock : public INotationScene
{
public:
    MOCK_METHOD(INotationSceneController*, sceneController, (), (const, override));
    MOCK_METHOD(INotationView*, view, (), (const, override));

    MOCK_METHOD(void, setSceneSize, (const muse::SizeF&), (override));
    MOCK_METHOD(muse::SizeF, sceneSize, (), (const, override));

    MOCK_METHOD(void, setViewCursor, (ViewCursor), (override));
    MOCK_METHOD(muse::PointF, pointerPosition, (), (const, override));
    MOCK_METHOD(void, setHoverTrackingEnabled, (bool), (override));

    MOCK_METHOD(void, startOutgoingDrag, (const OutgoingDrag&, const muse::PointF&), (override));
    MOCK_METHOD(bool, isOutgoingDragStarted, (), (const, override));
    MOCK_METHOD(void, endOutgoingDrag, (), (override));

    MOCK_METHOD(void, showElementContextMenu, (engraving::ElementType, const std::optional<muse::PointF>&), (override));
    MOCK_METHOD(bool, selectAutomationPointAt, (const muse::PointF&), (override));
    MOCK_METHOD(void, showAutomationPointContextMenu, (const muse::PointF&), (override));
    MOCK_METHOD(void, hideContextMenu, (), (override));

    MOCK_METHOD(void, showSearch, (), (override));

    MOCK_METHOD(void, showElementPopup, (engraving::ElementType), (override));
    MOCK_METHOD(void, hideElementPopup, (ElementPopupType), (override));
    MOCK_METHOD(void, toggleElementPopup, (engraving::ElementType), (override));
    MOCK_METHOD(bool, isElementPopupOpen, (ElementPopupType), (const, override));
};
}
