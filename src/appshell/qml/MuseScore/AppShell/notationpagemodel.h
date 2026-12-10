/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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

#include <qqmlintegration.h>

#include "async/asyncable.h"

#include "modularity/ioc.h"
#include "rcommand/icommanddispatcher.h"
#include "dockwindow/idockwindowprovider.h"
#include "extensions/iextensionsprovider.h"
#include "project/iprojectsession.h"
#include "notationscene/inotationsceneconfiguration.h"
#include "braille/ibrailleconfiguration.h"
#include "iappshellstate.h"
#include "internal/iappshellcommandscontroller.h"

namespace mu::appshell {
class NotationPageModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    Q_PROPERTY(bool isNavigatorVisible READ isNavigatorVisible NOTIFY isNavigatorVisibleChanged)
    Q_PROPERTY(bool isBraillePanelVisible READ isBraillePanelVisible NOTIFY isBraillePanelVisibleChanged)
    Q_PROPERTY(bool isCurrentPage READ isCurrentPage WRITE setIsCurrentPage NOTIFY isCurrentPageChanged)

    QML_ELEMENT

    muse::GlobalInject<notation::INotationSceneConfiguration> notationSceneConfiguration;
    muse::GlobalInject<braille::IBrailleConfiguration> brailleConfiguration;
    muse::ContextInject<muse::extensions::IExtensionsProvider> extensionsProvider = { this };
    muse::ContextInject<IAppShellState> appShellState = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::ContextInject<muse::dock::IDockWindowProvider> dockWindowProvider = { this };
    muse::ContextInject<project::IProjectSession> projectSession = { this };
    muse::ContextInject<IAppshellCommandsController> commandsController = { this };
public:
    explicit NotationPageModel(QObject* parent = nullptr);

    bool isNavigatorVisible() const;
    bool isBraillePanelVisible() const;
    bool isCurrentPage() const;
    void setIsCurrentPage(bool isCurrentPage);

    Q_INVOKABLE void init();

    Q_INVOKABLE QString notationToolBarName() const;
    Q_INVOKABLE QString playbackToolBarName() const;
    Q_INVOKABLE QString undoRedoToolBarName() const;
    Q_INVOKABLE QString noteInputBarName() const;
    Q_INVOKABLE QString extensionsToolBarName() const;
    Q_INVOKABLE QString practiceNotationToolBarName() const;
    Q_INVOKABLE QString practicePlaybackToolBarName() const;
    Q_INVOKABLE QString practiceUndoRedoToolBarName() const;
    Q_INVOKABLE QString practiceToolBarName() const;
    Q_INVOKABLE QString practiceExtensionsToolBarName() const;

    Q_INVOKABLE QString palettesPanelName() const;
    Q_INVOKABLE QString layoutPanelName() const;
    Q_INVOKABLE QString propertiesPanelName() const;
    Q_INVOKABLE QString selectionFiltersPanelName() const;
    Q_INVOKABLE QString undoHistoryPanelName() const;

    Q_INVOKABLE QString mixerPanelName() const;
    Q_INVOKABLE QString practiceMixerPanelName() const;
    Q_INVOKABLE QString pianoKeyboardPanelName() const;
    Q_INVOKABLE QString practicePianoKeyboardPanelName() const;
    Q_INVOKABLE QString timelinePanelName() const;
    Q_INVOKABLE QString practiceTimelinePanelName() const;
    Q_INVOKABLE QString percussionPanelName() const;

    Q_INVOKABLE QString statusBarName() const;
    Q_INVOKABLE QString practiceStatusBarName() const;

signals:
    void isNavigatorVisibleChanged();
    void isBraillePanelVisibleChanged();
    void isCurrentPageChanged();

private:
    void onNotationChanged();

    void toggleDock(const QString& name);

    void scheduleUpdatePercussionPanelVisibility();
    void doUpdatePercussionPanelVisibility();

    void scheduleUpdateExtensionsToolBarVisibility();
    void doUpdateExtensionsToolBarVisibility();

    bool m_inited = false;
    bool m_isCurrentPage = false;
    bool m_updatePercussionPanelVisibilityScheduled = false;
    bool m_updateExtensionsToolBarVisibilityScheduled = false;
};
}
