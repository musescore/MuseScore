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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include <gmock/gmock.h>

#include "notation/view/inotationscenecommandcontroller.h"

namespace mu::notation {
class NotationSceneCommandControllerMock : public INotationSceneCommandController
{
public:
    MOCK_METHOD(void, setSceneController, (std::shared_ptr<INotationSceneController>), (override));
    MOCK_METHOD(std::shared_ptr<INotationSceneController>, sceneController, (), (const, override));
    MOCK_METHOD(bool, elementHasEditPopup, (const engraving::EngravingItem*), (const, override));
    MOCK_METHOD(void, togglePopupForItemIfSupports, (const engraving::EngravingItem*), (override));
};
}
