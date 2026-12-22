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

#include "../inotationviewcontroller.h"
#include "../inotationscene.h"
#include "../inotationview.h"
#include "../elementpopuptypes.h"

#include "engraving/dom/engravingitem.h"

#include "log.h"

using namespace mu::notation;

NotationSceneController::NotationSceneController(INotationScene* scene,
                                                 const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx), m_scene(scene)
{
}

void NotationSceneController::init()
{
    sceneCommandController()->setSceneController(shared_from_this());
}

void NotationSceneController::deinit()
{
    if (sceneCommandController()->sceneController().get() == this) {
        sceneCommandController()->setSceneController(nullptr);
    }
}

std::shared_ptr<INotationViewController> NotationSceneController::viewController() const
{
    return m_scene->view()->controller();
}

void NotationSceneController::openContextMenuOfSelection()
{
    IF_ASSERT_FAILED(m_scene) {
        return;
    }

    auto vc = viewController();
    IF_ASSERT_FAILED(vc) {
        return;
    }

    m_scene->showElementContextMenu(vc->selectionType(), vc->selectionElementViewPos());
}

bool NotationSceneController::elementHasEditPopup(const engraving::EngravingItem* item) const
{
    return hasElementEditPopup(item);
}

void NotationSceneController::togglePopupForItemIfSupports(const engraving::EngravingItem* item)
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
