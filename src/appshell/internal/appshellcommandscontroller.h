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
#ifndef MU_APPSHELL_APPLICATIONCONTROLLER_H
#define MU_APPSHELL_APPLICATIONCONTROLLER_H

#include <QObject>

#include "async/asyncable.h"
#include "rcommand/commandable.h"
#include "rcommand/commandtypes.h"

#include "modularity/ioc.h"
#include "rcommand/icommanddispatcher.h"
#include "ui/imainwindow.h"
#include "languages/ilanguagesservice.h"
#include "interactive/iinteractive.h"
#include "interactive/iplatforminteractive.h"
#include "iappshellconfiguration.h"
#include "multiwindows/imultiwindowsprovider.h"
#include "project/iopenprojectscenario.h"
#include "project/icloseprojectscenario.h"
#include "project/iconvertfiletoscorescenario.h"
#include "project/iprojectsession.h"
#include "update/iappupdateservice.h"
#include "audio/main/isoundfontinstallscenario.h"
#include "istartupscenario.h"
#include "iapplication.h"
#include "iapplicationeventcontroller.h"
#include "extensions/iextensioninstaller.h"
#include "playback/iplaybackcontroller.h"

#include "iappshellcommandscontroller.h"

class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QFileOpenEvent;

namespace mu::appshell {
struct ToggleDockCommand;

class AppshellCommandsController : public QObject, public IAppshellCommandsController, public muse::Contextable,
    public muse::async::Asyncable, public muse::rcommand::Commandable
{
    muse::GlobalInject<muse::mi::IMultiWindowsProvider> multiwindowsProvider;
    muse::GlobalInject<IAppShellConfiguration> configuration;
    muse::GlobalInject<muse::languages::ILanguagesService> languagesService;
    muse::GlobalInject<muse::IApplication> application;
    muse::GlobalInject<muse::IPlatformInteractive> platformInteractive;
    muse::GlobalInject<muse::update::IAppUpdateService> appUpdateService;
    muse::GlobalInject<muse::IApplicationEventController> applicationEventController;

    muse::ContextInject<muse::extensions::IExtensionInstaller> extensionInstaller = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::ContextInject<muse::ui::IMainWindow> mainWindow = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::ContextInject<project::IOpenProjectScenario> openProjectScenario = { this };
    muse::ContextInject<project::ICloseProjectScenario> closeProjectScenario = { this };
    muse::ContextInject<project::IConvertFileToScoreScenario> convertFileToScoreScenario = { this };
    muse::ContextInject<muse::audio::ISoundFontInstallScenario> soundFontInstallScenario = { this };
    muse::ContextInject<IStartupScenario> startupScenario = { this };
    muse::ContextInject<project::IProjectSession> projectSession = { this };
    muse::ContextInject<playback::IPlaybackState> playbackState = { this };

public:
    AppshellCommandsController(const muse::modularity::ContextPtr& iocCtx)
        : muse::Contextable(iocCtx)
    {
    }

    void preInit();
    void init();
    void processPendingEvents();

    // IAppshellCommandsController
    muse::async::Channel<DockName> dockToggleRequested() const override;
    // ------------------------------

    muse::ValCh<bool> isFullScreen() const;

private:

    enum DragTarget {
        Unknown = 0,
        ProjectFile,
        SoundFont,
        Extension,
        ConvertibleFile
    };

    bool eventFilter(QObject* watched, QEvent* event) override;

    bool handleFileOpenEvent(const QFileOpenEvent* event);

    QWindow* qWindow() const;

    DragTarget dragTarget(const QUrl& url) const;
    bool onDragEnterEvent(QDragEnterEvent* event);
    bool onDragMoveEvent(QDragMoveEvent* event);
    bool onDropEvent(QDropEvent* event);

    void setupConnections();

    static muse::async::Promise<muse::Ret> resolvedPromise(const muse::Ret& ret);

    muse::async::Promise<muse::Ret> quit(bool isAllInstances, const muse::io::path_t& installerPath = muse::io::path_t());
    void doQuit(bool isAllInstances, const muse::io::path_t& installerPath);
    muse::Ret restart();

    muse::Ret toggleFullScreen();
    muse::Ret openAboutDialog();
    muse::Ret openAboutQtDialog();
    muse::Ret openAboutMusicXMLDialog();

    muse::Ret openOnlineHandbookPage();
    muse::Ret openAskForHelpPage();
    muse::Ret openAccessibilityStatementPage();
    muse::Ret openPreferencesDialog();
    void doOpenPreferencesDialog();
    muse::Ret openExtensions();

    muse::Ret revertToFactorySettings();
    muse::Ret toggleDock(const ToggleDockCommand& command);

    bool m_quiting = false;

    muse::async::Channel<DockName> m_dockToggleRequested;
};
}

#endif // MU_APPSHELL_APPLICATIONCONTROLLER_H
