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

#include "../inotationscenecontroller.h"
#include "../inotationscenecommandcontroller.h"

#include "modularity/ioc.h"

namespace mu::notation {
class INotationScene;
class NotationViewController;
class NotationSceneController : public INotationSceneController, public muse::Contextable,
    public std::enable_shared_from_this<NotationSceneController>
{
    muse::ContextInject<INotationSceneCommandController> sceneCommandController = { this };

public:
    NotationSceneController(INotationScene* scene, const muse::modularity::ContextPtr& iocCtx);

    void init();
    void deinit();

    std::shared_ptr<INotationViewController> viewController() const override;

    void openContextMenuOfSelection() override;

    void togglePopupForItemIfSupports(const engraving::EngravingItem* item) override;
    bool elementHasEditPopup(const engraving::EngravingItem* item) const override;

    void showSearch() override;

private:
    INotationScene* m_scene = nullptr;
};
}
