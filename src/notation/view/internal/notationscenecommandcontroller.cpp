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
#include "notationscenecommandcontroller.h"

#include "log.h"

#include "../../notationcommands.h"

using namespace mu::notation;
using namespace muse;
using namespace muse::rcommand;

using ViewController = INotationViewController;
using SceneController = INotationSceneController;

void NotationSceneCommandController::init()
{
    // view commands
    registerViewCommand(ZOOM_IN_COMMAND, &ViewController::zoomIn);
    registerViewCommand(ZOOM_OUT_COMMAND, &ViewController::zoomOut);
    registerViewCommand(ZOOM_TO_PAGE_WIDTH_COMMAND, &ViewController::zoomToPageWidth);
    registerViewCommand(ZOOM_TO_WHOLE_PAGE_COMMAND, &ViewController::zoomToWholePage);
    registerViewCommand(ZOOM_TO_TWO_PAGES_COMMAND, &ViewController::zoomToTwoPages);
    registerViewCommand(ZOOM_TO_100_COMMAND, &ViewController::setZoom, 100);
    registerCommandWithParams(ZOOM_TO_PERCENT_COMMAND, &NotationSceneCommandController::zoomToPercent);

    registerViewCommand(VIEW_MODE_PAGE_COMMAND, &ViewController::setViewMode, ViewMode::PAGE);
    registerViewCommand(VIEW_MODE_FLOAT_COMMAND, &ViewController::setViewMode, ViewMode::FLOAT);
    registerViewCommand(VIEW_MODE_CONTINUOUS_COMMAND, &ViewController::setViewMode, ViewMode::LINE);
    registerViewCommand(VIEW_MODE_SINGLE_COMMAND, &ViewController::setViewMode, ViewMode::SYSTEM);

    registerViewCommand(NEXT_SCREEN_COMMAND, &ViewController::nextScreen);
    registerViewCommand(PREV_SCREEN_COMMAND, &ViewController::previousScreen);
    registerViewCommand(NEXT_PAGE_COMMAND, &ViewController::nextPage);
    registerViewCommand(PREV_PAGE_COMMAND, &ViewController::previousPage);
    registerViewCommand(TOP_OF_FIRST_PAGE_COMMAND, &ViewController::startOfScore);
    registerViewCommand(BOTTOM_OF_LAST_PAGE_COMMAND, &ViewController::endOfScore);

    registerSceneCommand(CONTEXT_MENU_OF_SELECTION_COMMAND, &SceneController::openContextMenuOfSelection);

    registerSceneCommand(SHOW_SEARCH_COMMAND, &SceneController::showSearch);

    // diagnostic commands
    registerViewCommand(DIAGNOSTIC_VIEW_REDRAW_COMMAND, &ViewController::redrawView);
}

void NotationSceneCommandController::setSceneController(std::shared_ptr<INotationSceneController> controller)
{
    m_sceneController = controller;
    LOGD() << "scene controller changed";
}

std::shared_ptr<INotationSceneController> NotationSceneCommandController::sceneController() const
{
    return m_sceneController;
}

bool NotationSceneCommandController::elementHasEditPopup(const engraving::EngravingItem* item) const
{
    if (!m_sceneController) {
        return false;
    }

    return m_sceneController->elementHasEditPopup(item);
}

void NotationSceneCommandController::togglePopupForItemIfSupports(const engraving::EngravingItem* item)
{
    if (!m_sceneController) {
        return;
    }

    m_sceneController->togglePopupForItemIfSupports(item);
}

void NotationSceneCommandController::registerViewCommand(const muse::rcommand::Command& command,
                                                          void (INotationViewController::* handler)())
{
    commandDispatcher()->onRequest(this, command, [this, command, handler]() {
        if (!commandsState()->commandState(command).enabled) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        if (!m_sceneController) {
            LOGE() << "command: " << command.isValid() << " NotSupported, sceneController is null";
            return muse::make_ret(Ret::Code::NotSupported);
        }

        (m_sceneController->viewController().get()->*handler)();
        return muse::make_ok();
    });
}

template<typename P1>
void NotationSceneCommandController::registerViewCommand(const muse::rcommand::Command& command,
                                                          void (INotationViewController::* handler)(P1),
                                                          P1 p1)
{
    commandDispatcher()->onRequest(this, command, [this, command, handler, p1]() {
        if (!commandsState()->commandState(command).enabled) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        if (!m_sceneController) {
            LOGE() << "command: " << command.isValid() << " NotSupported, sceneController is null";
            return muse::make_ret(Ret::Code::NotSupported);
        }

        (m_sceneController->viewController().get()->*handler)(p1);
        return muse::make_ok();
    });
}

void NotationSceneCommandController::registerSceneCommand(const muse::rcommand::Command& command,
                                                           void (INotationSceneController::* handler)())
{
    commandDispatcher()->onRequest(this, command, [this, command, handler]() {
        if (!commandsState()->commandState(command).enabled) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        if (!m_sceneController) {
            LOGE() << "command: " << command.isValid() << " NotSupported, sceneController is null";
            return muse::make_ret(Ret::Code::NotSupported);
        }

        (m_sceneController.get()->*handler)();
        return muse::make_ok();
    });
}

void NotationSceneCommandController::registerCommandWithParams(const muse::rcommand::Command& command,
                                                                muse::Ret (NotationSceneCommandController::* handler)(
                                                                    const muse::rcommand::Params&))
{
    commandDispatcher()->onRequest(this, command, [this, command, handler](const rcommand::Request& request) {
        if (!commandsState()->commandState(command).enabled) {
            return rcommand::make_response(request, muse::make_ret(Ret::Code::NotSupported));
        }

        muse::Ret ret = (this->*handler)(request.params);
        return rcommand::make_response(request, ret);
    });
}

muse::Ret NotationSceneCommandController::zoomToPercent(const muse::rcommand::Params& params)
{
    if (!params.contains("percent")) {
        return muse::make_ret(Ret::Code::BadArgs);
    }

    if (!m_sceneController) {
        LOGE() << "command: " << ZOOM_TO_PERCENT_COMMAND.toString() << " NotSupported, sceneController is null";
        return muse::make_ret(Ret::Code::NotSupported);
    }

    int zoomPercentage = params.at("percent").toInt();
    m_sceneController->viewController()->setZoom(zoomPercentage);
    return muse::make_ok();
}
