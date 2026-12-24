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
#include "appshellcommandscontroller.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileOpenEvent>
#include <QWindow>
#include <QMimeData>

#include "global/async/async.h"
#include "global/types/ret.h"
#include "global/translation.h"
#include "audio/common/soundfonttypes.h"

#include "../appshellcommands.h"
#include "project/projectcommands.h"
#include "playback/playbackcommands.h"

#include "log.h"

using namespace muse;
using namespace mu::appshell;
using namespace mu::playback;

void AppshellCommandsController::preInit()
{
    qApp->installEventFilter(this);
}

void AppshellCommandsController::init()
{
    auto cd = commandDispatcher();
    cd->onRequest<QuitCommand>(this, [this](const QuitCommand& command) {
        return quit(command.allInstances, command.installerPath);
    });

    cd->onRequest<RestartCommand>(this, [this]() { return restart(); });
    cd->onRequest<FullScreenCommand>(this, [this]() { return toggleFullScreen(); });

    cd->onRequest<AboutMuseScoreCommand>(this, [this]() { return openAboutDialog(); });
    cd->onRequest<AboutQtCommand>(this, [this]() { return openAboutQtDialog(); });
    cd->onRequest<AboutMusicXmlCommand>(this, [this]() { return openAboutMusicXMLDialog(); });
    cd->onRequest<OnlineHandbookCommand>(this, [this]() { return openOnlineHandbookPage(); });
    cd->onRequest<AskHelpCommand>(this, [this]() { return openAskForHelpPage(); });
    cd->onRequest<AccessibilityStatementCommand>(this, [this]() { return openAccessibilityStatementPage(); });
    cd->onRequest<PreferencesCommand>(this, [this]() { return openPreferencesDialog(); });
    cd->onRequest<RevertToFactoryCommand>(this, [this]() { return revertToFactorySettings(); });
    cd->onRequest<ExtensionsCommand>(this, [this]() { return openExtensions(); });

    cd->onRequest<ToggleDockCommand>(this, [this](const ToggleDockCommand& command) {
        return toggleDock(command);
    });
}

bool AppshellCommandsController::eventFilter(QObject* watched, QEvent* event)
{
    if ((event->type() == QEvent::Close && watched == qWindow())
        || event->type() == QEvent::Quit) {
        event->setAccepted(false);

        quit(false);

        return true;
    }

    if (watched == qApp && event->type() == QEvent::FileOpen) {
        if (handleFileOpenEvent(static_cast<const QFileOpenEvent*>(event))) {
            return true;
        }
    }

    if (watched == qWindow()) {
        if (event->type() == QEvent::DragEnter) {
            if (onDragEnterEvent(static_cast<QDragEnterEvent*>(event))) {
                return true;
            }
        } else if (event->type() == QEvent::DragMove) {
            if (onDragMoveEvent(static_cast<QDragMoveEvent*>(event))) {
                return true;
            }
        } else if (event->type() == QEvent::Drop) {
            if (onDropEvent(static_cast<QDropEvent*>(event))) {
                return true;
            }
        }
    }

    return QObject::eventFilter(watched, event);
}

void AppshellCommandsController::processPendingEvents()
{
    std::vector<std::unique_ptr<QEvent> > pendingEvents = applicationEventController()->takePendingEvents();
    LOGI() << "[FILEOPEN-DEBUG] processPendingEvents: " << pendingEvents.size() << " pending event(s)";
    for (const std::unique_ptr<QEvent>& event : pendingEvents) {
        if (event->type() == QEvent::FileOpen) {
            handleFileOpenEvent(static_cast<const QFileOpenEvent*>(event.get()));
        }
    }
}

bool AppshellCommandsController::handleFileOpenEvent(const QFileOpenEvent* event)
{
    const QUrl url = event->url();
    LOGI() << "[FILEOPEN-DEBUG] handleFileOpenEvent: url: " << url.toString()
           << ", supported: " << openProjectScenario()->isUrlSupported(url)
           << ", startupCompleted: " << startupScenario()->startupCompleted();

    if (!openProjectScenario()->isUrlSupported(url)) {
        return false;
    }

    if (startupScenario()->startupCompleted()) {
        commandDispatcher()->dispatch(project::OpenCommand { url.toString().toStdString(), {} });
    } else {
        startupScenario()->setStartupScoreFile(project::ProjectFile { url });
    }

    return true;
}

muse::async::Channel<DockName> AppshellCommandsController::dockToggleRequested() const
{
    return m_dockToggleRequested;
}

QWindow* AppshellCommandsController::qWindow() const
{
    return mainWindow() ? mainWindow()->qWindow() : nullptr;
}

AppshellCommandsController::DragTarget AppshellCommandsController::dragTarget(const QUrl& url) const
{
    if (openProjectScenario()->isUrlSupported(url)) {
        return DragTarget::ProjectFile;
    } else if (url.isLocalFile()) {
        muse::io::path_t filePath = url.toLocalFile();
        if (muse::audio::synth::isSoundFont(filePath)) {
            return DragTarget::SoundFont;
        } else if (extensionInstaller()->isFileSupported(filePath)) {
            return DragTarget::Extension;
        } else {
            bool scorePageWithProjectOpen = interactive()->currentUri().val == NOTATION_URI
                                            && projectSession()->project() != nullptr;
            if (!scorePageWithProjectOpen && convertFileToScoreScenario()->isFileSupported(filePath)) {
                return DragTarget::ConvertibleFile;
            }
        }
    }
    return DragTarget::Unknown;
}

bool AppshellCommandsController::onDragEnterEvent(QDragEnterEvent* event)
{
    return onDragMoveEvent(event);
}

bool AppshellCommandsController::onDragMoveEvent(QDragMoveEvent* event)
{
    const QMimeData* mime = event->mimeData();
    QList<QUrl> urls = mime->urls();
    if (urls.count() > 0) {
        const QUrl& url = urls.front();
        DragTarget target = dragTarget(url);
        if (target != DragTarget::Unknown) {
            event->setDropAction(Qt::LinkAction);
            event->acceptProposedAction();
            return true;
        }
    }

    return false;
}

bool AppshellCommandsController::onDropEvent(QDropEvent* event)
{
    const QMimeData* mime = event->mimeData();
    QList<QUrl> urls = mime->urls();
    if (urls.count() > 0) {
        const QUrl& url = urls.front();

        bool shouldBeHandled = true;
        DragTarget target = dragTarget(url);
        switch (target) {
        case DragTarget::ProjectFile: {
            async::Async::call(this, [this, url]() {
                    openProjectScenario()->openProject(url)
                    .onResolve(this, [](const Ret& ret) {
                        if (!ret) {
                            LOGE() << ret.toString();
                        }
                    });
                });
        } break;
        case DragTarget::SoundFont: {
            muse::io::path_t filePath = url.toLocalFile();
            async::Async::call(this, [this, filePath]() {
                    soundFontInstallScenario()->installSoundFont(Uri::fromLocalFile(filePath));
                });
        } break;
        case DragTarget::Extension: {
            muse::io::path_t filePath = url.toLocalFile();
            async::Async::call(this, [this, filePath]() {
                    extensionInstaller()->installExtension(filePath);
                });
        } break;
        case DragTarget::ConvertibleFile: {
            muse::io::paths_t paths;
            for (const QUrl& u : urls) {
                if (u.isLocalFile()) {
                    paths.push_back(muse::io::path_t(u.toLocalFile()));
                }
            }
            async::Async::call(this, [this, paths]() {
                    convertFileToScoreScenario()->convertFiles(paths);
                });
        } break;
        case DragTarget::Unknown:
            shouldBeHandled = false;
            break;
        }

        if (shouldBeHandled) {
            event->accept();
        } else {
            event->ignore();
        }

        return shouldBeHandled;
    }

    return false;
}

muse::async::Promise<muse::Ret> AppshellCommandsController::quit(bool isAllInstances, const muse::io::path_t& installerPath)
{
    if (m_quiting) {
        return resolvedPromise(muse::make_ret(Ret::Code::Busy));
    }

    m_quiting = true;

    return muse::async::make_promise<Ret>([this, isAllInstances, installerPath](auto resolve) {
        closeProjectScenario()->closeOpenedProject(false)
        .onResolve(this, [this, isAllInstances, installerPath, resolve](const Ret& ret) {
            if (!ret) {
                LOGD() << "quit cancelled: " << ret.toString();
                m_quiting = false;
                (void)resolve(ret);
                return;
            }

            //! NOTE `doQuit` destroys this window, so let's answer before it
            (void)resolve(muse::make_ok());

            doQuit(isAllInstances, installerPath);
        });

        return muse::async::Promise<Ret>::dummy_result();
    });
}

muse::async::Promise<muse::Ret> AppshellCommandsController::resolvedPromise(const muse::Ret& ret)
{
    return muse::async::make_promise<Ret>([ret](auto resolve) {
        return resolve(ret);
    });
}

void AppshellCommandsController::doQuit(bool isAllInstances, const muse::io::path_t& installerPath)
{
    if (multiwindowsProvider()->isFirstWindow() && !installerPath.empty()) {
        //! NOTE: All windows are quitting to complete the update, apply it
        //! in-place, falling back to handing the package to the user.
        bool applied = false;
        if (appUpdateService()->canAutoInstall()) {
            applied = bool(appUpdateService()->installUpdate());
        }

        if (!applied) {
#if defined(Q_OS_LINUX)
            platformInteractive()->revealInFileBrowser(installerPath);
#else
            platformInteractive()->openUrl(QUrl::fromLocalFile(installerPath.toQString()));
#endif
        }
    }

    if (!multiwindowsProvider()->isFirstWindow()) {
        multiwindowsProvider()->notifyAboutWindowWasQuited();
    }

    //! NOTE the following destroys the IoC context and `this` with it,
    //! so don't access `this` after this point!
    if (isAllInstances) {
        multiwindowsProvider()->quitForAll(iocContext());
    } else {
        multiwindowsProvider()->quitWindow(iocContext());
    }
}

muse::Ret AppshellCommandsController::restart()
{
    closeProjectScenario()->closeOpenedProject(false)
    .onResolve(this, [this](const Ret& ret) {
        if (!ret) {
            LOGD() << "restart cancelled: " << ret.toString();
            return;
        }

        if (multiwindowsProvider()->windowCount() == 1) {
            application()->restart();
        } else {
            multiwindowsProvider()->quitAllAndRestartLast();

            QCoreApplication::exit();
        }
    });

    return muse::make_ok();
}

muse::Ret AppshellCommandsController::toggleFullScreen()
{
    mainWindow()->toggleFullScreen();
    return muse::make_ok();
}

muse::Ret AppshellCommandsController::openAboutDialog()
{
    interactive()->open("musescore://about/musescore");
    return muse::make_ok();
}

muse::Ret AppshellCommandsController::openAboutQtDialog()
{
    QApplication::aboutQt();
    return muse::make_ok();
}

muse::Ret AppshellCommandsController::openAboutMusicXMLDialog()
{
    interactive()->open("musescore://about/musicxml");
    return muse::make_ok();
}

muse::Ret AppshellCommandsController::openOnlineHandbookPage()
{
    std::string handbookUrl = configuration()->handbookUrl();
    platformInteractive()->openUrl(handbookUrl);
    return muse::make_ok();
}

muse::Ret AppshellCommandsController::openAskForHelpPage()
{
    std::string askForHelpUrl = configuration()->askForHelpUrl();
    platformInteractive()->openUrl(askForHelpUrl);
    return muse::make_ok();
}

muse::Ret AppshellCommandsController::openAccessibilityStatementPage()
{
    std::string accessibilityStatementUrl = configuration()->accessibilityStatementUrl();
    platformInteractive()->openUrl(accessibilityStatementUrl);
    return muse::make_ok();
}

muse::Ret AppshellCommandsController::openPreferencesDialog()
{
    if (!playbackState()->isPlaying()) {
        doOpenPreferencesDialog();
    } else {
        commandDispatcher()->dispatch(StopCommand {})
        .onResolve(this, [this](const muse::rcommand::Response& ) {
            doOpenPreferencesDialog();
        });
    }

    return muse::make_ok();
}

void AppshellCommandsController::doOpenPreferencesDialog()
{
    if (multiwindowsProvider()->isPreferencesAlreadyOpened()) {
        multiwindowsProvider()->activateWindowWithOpenedPreferences();
        return;
    }

    interactive()->open("muse://preferences");
}

muse::Ret AppshellCommandsController::revertToFactorySettings()
{
    std::string title = muse::trc("appshell", "Are you sure you want to revert to factory settings?");
    std::string question = muse::trc("appshell", "This action will reset all your app preferences and delete all custom palettes and custom shortcuts. "
                                                 "The list of recent scores will also be cleared.\n\n"
                                                 "This action will not delete any of your scores.");

    IInteractive::ButtonData cancelBtn = interactive()->buttonData(IInteractive::Button::Cancel);
    cancelBtn.accent = true;

    int revertBtn = int(IInteractive::Button::Apply);
    auto promise = interactive()->warning(title, question,
                                          { cancelBtn,
                                            IInteractive::ButtonData(revertBtn, muse::trc("appshell", "Revert")) },
                                          cancelBtn.btn, { muse::IInteractive::Option::WithIcon },
                                          muse::trc("appshell", "Revert to factory settings"));

    promise.onResolve(this, [this](const IInteractive::Result& res) {
        if (res.isButton(IInteractive::Button::Cancel)) {
            return;
        }

        static constexpr bool KEEP_DEFAULT_SETTINGS = false;
        static constexpr bool NOTIFY_ABOUT_CHANGES = false;
        static constexpr bool NOTIFY_OTHER_INSTANCES = false;
        configuration()->revertToFactorySettings(KEEP_DEFAULT_SETTINGS, NOTIFY_ABOUT_CHANGES, NOTIFY_OTHER_INSTANCES);

        std::string title = muse::trc("appshell", "Would you like to restart MuseScore Studio now?");
        std::string question = muse::trc("appshell", "MuseScore Studio needs to be restarted for these changes to take effect.");

        int restartBtn = int(IInteractive::Button::Apply);
        auto promise = interactive()->question(title, question,
                                               { interactive()->buttonData(IInteractive::Button::Cancel),
                                                 IInteractive::ButtonData(restartBtn, muse::trc("appshell", "Restart"), true) },
                                               restartBtn);

        promise.onResolve(this, [this](const IInteractive::Result& res) {
            if (!res.isButton(IInteractive::Button::Cancel)) {
                async::Async::call(this, [this]() {
                    restart();
                });
            }
        });
    });

    return muse::make_ok();
}

muse::Ret AppshellCommandsController::openExtensions()
{
    interactive()->open("musescore://home?section=plugins");
    return muse::make_ok();
}

muse::Ret AppshellCommandsController::toggleDock(const ToggleDockCommand& command)
{
    const DockName name = dockName(command.panel);
    if (name.isEmpty()) {
        return make_ret(Ret::Code::BadArgs);
    }

    m_dockToggleRequested.send(name);
    return muse::make_ok();
}
