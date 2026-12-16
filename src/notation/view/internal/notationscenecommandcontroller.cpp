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

void NotationSceneCommandController::init()
{
    using CommandController = NotationSceneCommandController;
    using ViewController = INotationViewController;
    using SceneController = INotationSceneController;

    // view commands
    registerViewCommand<ZoomInCommand>(&ViewController::zoomIn);
    registerViewCommand<ZoomOutCommand>(&ViewController::zoomOut);
    registerViewCommand<ZoomToPageWidthCommand>(&ViewController::zoomToPageWidth);
    registerViewCommand<ZoomToWholePageCommand>(&ViewController::zoomToWholePage);
    registerViewCommand<ZoomToTwoPagesCommand>(&ViewController::zoomToTwoPages);
    registerCommand<ZoomToPercentCommand>(&CommandController::setZoom);
    registerCommand<SetViewModeCommand>(&CommandController::setViewMode);

    registerViewCommand<NextScreenCommand>(&ViewController::nextScreen);
    registerViewCommand<PrevScreenCommand>(&ViewController::previousScreen);
    registerViewCommand<NextPageCommand>(&ViewController::nextPage);
    registerViewCommand<PrevPageCommand>(&ViewController::previousPage);
    registerViewCommand<TopOfFirstPageCommand>(&ViewController::startOfScore);
    registerViewCommand<BottomOfLastPageCommand>(&ViewController::endOfScore);

    registerSceneCommand<ContextMenuOfSelectionCommand>(&SceneController::openContextMenuOfSelection);
    registerSceneCommand<ShowSearchCommand>(&SceneController::showSearch);

    // diagnostic commands
    registerViewCommand<DiagnosticViewRedrawCommand>(&ViewController::redrawView);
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

muse::Ret NotationSceneCommandController::setZoom(const ZoomToPercentCommand& command)
{
    if (!m_sceneController) {
        return muse::make_ret(Ret::Code::NotSupported);
    }

    IF_ASSERT_FAILED(m_sceneController->viewController()) {
        return muse::make_ret(Ret::Code::NotSupported);
    }

    m_sceneController->viewController()->setZoom(command.percent);
    return muse::make_ok();
}

muse::Ret NotationSceneCommandController::setViewMode(const SetViewModeCommand& command)
{
    if (!m_sceneController) {
        return muse::make_ret(Ret::Code::NotSupported);
    }

    IF_ASSERT_FAILED(m_sceneController->viewController()) {
        return muse::make_ret(Ret::Code::NotSupported);
    }

    m_sceneController->viewController()->setViewMode(command.viewMode);
    return muse::make_ok();
}

void NotationSceneCommandController::togglePopupForItemIfSupports(const engraving::EngravingItem* item)
{
    if (!m_sceneController) {
        return;
    }

    m_sceneController->togglePopupForItemIfSupports(item);
}

template<muse::rcommand::TypedCommand C>
void NotationSceneCommandController::registerCommand(muse::Ret (NotationSceneCommandController::* handler)(const C&))
{
    commandDispatcher()->onRequest<C>(this, [this, handler](const C& command) {
        if (!commandsState()->commandState(C::id).enabled) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        return (this->*handler)(command);
    });
}

template<muse::rcommand::TypedCommand C>
void NotationSceneCommandController::registerViewCommand(void (INotationViewController::* handler)())
{
    commandDispatcher()->onRequest<C>(this, [this, handler]() {
        if (!m_sceneController) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        IF_ASSERT_FAILED(m_sceneController->viewController()) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        (m_sceneController->viewController().get()->*handler)();
        return muse::make_ok();
    });
}

template<muse::rcommand::TypedCommand C>
void NotationSceneCommandController::registerSceneCommand(void (INotationSceneController::* handler)())
{
    commandDispatcher()->onRequest<C>(this, [this, handler]() {
        if (!m_sceneController) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        (m_sceneController.get()->*handler)();
        return muse::make_ok();
    });
}
