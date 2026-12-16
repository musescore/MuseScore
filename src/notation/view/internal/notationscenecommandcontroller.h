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

#include <functional>
#include <memory>

#include "modularity/ioc.h"
#include "rcommand/commandable.h"
#include "rcommand/icommanddispatcher.h"
#include "rcommand/icommandsstate.h"
#include "rcommand/typedcommand.h"
#include "types/ret.h"

#include "../inotationscenecommandcontroller.h"
#include "../inotationscenecontroller.h"
#include "../inotationviewcontroller.h"

namespace mu::notation {
struct SetViewModeCommand;
struct ZoomToPercentCommand;

//! NOTE Receives the commands of the view and the scene and sends them to the current scene.
class NotationSceneCommandController : public INotationSceneCommandController, public muse::rcommand::Commandable, public muse::Contextable
{
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::ContextInject<muse::rcommand::ICommandsState> commandsState = { this };

public:
    NotationSceneCommandController(const muse::modularity::ContextPtr& iocCtx)
        : muse::Contextable(iocCtx) {}

    void init();

    void setSceneController(std::shared_ptr<INotationSceneController> controller) override;
    std::shared_ptr<INotationSceneController> sceneController() const override;

    bool elementHasEditPopup(const engraving::EngravingItem* item) const override;
    void togglePopupForItemIfSupports(const engraving::EngravingItem* item) override;

private:

    muse::Ret setZoom(const ZoomToPercentCommand& command);
    muse::Ret setViewMode(const SetViewModeCommand& command);

    template<muse::rcommand::TypedCommand C>
    void registerCommand(muse::Ret (NotationSceneCommandController::*)(const C&));
    template<muse::rcommand::TypedCommand C>
    void registerViewCommand(void (INotationViewController::*)());
    template<muse::rcommand::TypedCommand C>
    void registerSceneCommand(void (INotationSceneController::*)());

    std::shared_ptr<INotationSceneController> m_sceneController = nullptr;
};
}
