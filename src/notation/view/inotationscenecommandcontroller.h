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

#include <memory>

#include "modularity/imoduleinterface.h"

namespace mu::engraving {
class EngravingItem;
}

namespace mu::notation {
class INotationSceneController;
class INotationSceneCommandController : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(INotationSceneCommandController)
public:
    virtual ~INotationSceneCommandController() = default;

    //! NOTE We need to set a "current" view controller that will "receive" commands, such as zoom.
    //! Don't forget to reset the current view controller when deleting, but only if it is the current one.
    virtual void setSceneController(std::shared_ptr<INotationSceneController> controller) = 0;
    virtual std::shared_ptr<INotationSceneController> sceneController() const = 0;

    virtual bool elementHasEditPopup(const engraving::EngravingItem* item) const = 0;
    virtual void togglePopupForItemIfSupports(const engraving::EngravingItem* item) = 0;
};
}
