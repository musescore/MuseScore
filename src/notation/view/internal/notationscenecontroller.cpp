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

#include "notationscenecontroller.h"

#include "notationviewcontroller.h"
#include "../elementpopuptypes.h"

using namespace mu::notation;

NotationSceneController::NotationSceneController(INotationScene* scene,
                                                 NotationViewController* viewController,
                                                 const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx), m_scene(scene), m_viewController(viewController)
{
}

void NotationSceneController::init()
{
    IF_ASSERT_FAILED(m_viewController) {
        return;
    }

    if (!m_viewController->readonly()) {
        commandsController()->setSceneController(this);
    }
}

void NotationSceneController::deinit()
{
    if (commandsController()->sceneController() == this) {
        commandsController()->setSceneController(nullptr);
    }
}

INotationViewController* NotationSceneController::viewController() const
{
    return m_viewController;
}

void NotationSceneController::openContextMenuOfSelection()
{
    IF_ASSERT_FAILED(m_scene) {
        return;
    }

    IF_ASSERT_FAILED(m_viewController) {
        return;
    }

    m_scene->showContextMenu(m_viewController->selectionType(), m_viewController->selectionElementViewPos());
}

bool NotationSceneController::elementHasEditPopup(const EngravingItem* item) const
{
    return hasElementEditPopup(item);
}

void NotationSceneController::togglePopupForItemIfSupports(const EngravingItem* item)
{
    if (!item) {
        return;
    }

    IF_ASSERT_FAILED(m_scene) {
        return;
    }

    if (elementHasEditPopup(item)) {
        m_scene->toggleElementPopup(item->type());
    }
}

void NotationSceneController::showSearch()
{
    IF_ASSERT_FAILED(m_scene) {
        return;
    }

    m_scene->showSearch();
}
