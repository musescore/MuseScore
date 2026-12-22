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

#include "startupscenario.h"

#include <QCoreApplication>

#include "appshelltypes.h"
#include "translation.h"
#include "types/version.h"

#include "project/projectcommands.h"

#include "muse_framework_config.h"

#include "log.h"

using namespace mu::appshell;
using namespace muse;

static const muse::UriQuery FIRST_LAUNCH_SETUP_URI("musescore://firstLaunchSetup?floating=true");
static const muse::UriQuery WELCOME_DIALOG_URI("musescore://welcomedialog");

static StartupModeType modeTypeTromString(const std::string& str)
{
    if ("start-empty" == str) {
        return StartupModeType::StartEmpty;
    }

    if ("continue-last" == str) {
        return StartupModeType::ContinueLastSession;
    }

    if ("start-with-new" == str) {
        return StartupModeType::StartWithNewScore;
    }

    if ("start-with-file" == str) {
        return StartupModeType::StartWithScore;
    }

    return StartupModeType::StartEmpty;
}

static const Uri& startupPageUri(StartupModeType modeType)
{
    switch (modeType) {
    case StartupModeType::StartEmpty:
    case StartupModeType::StartWithNewScore:
    case StartupModeType::Recovery:
        return HOME_URI;
    case StartupModeType::StartWithScore:
    case StartupModeType::ContinueLastSession:
        return NOTATION_URI;
    }

    return HOME_URI;
}

void StartupScenario::setStartupType(const std::optional<std::string>& type)
{
    m_startupTypeStr = type ? type.value() : "";
}

bool StartupScenario::isStartWithNewFileAsSecondaryInstance() const
{
    if (m_startupScoreFile.isValid()) {
        return false;
    }

    if (!m_startupTypeStr.empty()) {
        return modeTypeTromString(m_startupTypeStr) == StartupModeType::StartWithNewScore;
    }

    return false;
}

const mu::project::ProjectFile& StartupScenario::startupScoreFile() const
{
    return m_startupScoreFile;
}

void StartupScenario::setStartupScoreFile(const std::optional<project::ProjectFile>& file)
{
    m_startupScoreFile = file ? file.value() : project::ProjectFile();
}

void StartupScenario::runOnSplashScreen()
{
    TRACEFUNC;

    if (!multiwindowsProvider()->isFirstWindow()) {
        registerAudioPlugins();
        return;
    }

    if (appUpdateScenario() && appUpdateScenario()->needCheckForUpdate()) {
        appUpdateScenario()->checkForUpdate(/*manual*/ false);
    }

    if (museSoundsUpdateScenario() && museSoundsUpdateScenario()->needCheckForUpdate()) {
        museSoundsUpdateScenario()->checkForUpdate(/*manual*/ false);
    }

    registerAudioPlugins();
}

void StartupScenario::registerAudioPlugins()
{
    if (!registerAudioPluginsScenario()) {
        return;
    }

    //! NOTE Registering plugins shows a window (dialog) before the main window is shown.
    //! After closing it, the application may in a state where there are no open windows,
    //! which leads to automatic exit from the application.
    //! (Thanks to the splashscreen, but this is not an obvious detail)
    qApp->setQuitLockEnabled(false);
    registerAudioPluginsScenario()->updatePluginsRegistry();
    qApp->setQuitLockEnabled(true);
}

muse::async::Promise<muse::Ret> StartupScenario::runAfterSplashScreen()
{
    TRACEFUNC;

    LOGI() << "[FILEOPEN-DEBUG] runAfterSplashScreen: startupCompleted: " << m_startupCompleted
           << ", startupScoreFile: " << m_startupScoreFile.url.toString();

    if (m_startupCompleted) {
        return async::make_promise<Ret>([](auto resolve, auto) {
            return resolve(muse::make_ok());
        });
    }

    m_startupCompleted = true;

    StartupModeType modeType = StartupModeType::StartEmpty;
    if (multiwindowsProvider()->isFirstWindow() && sessionsManager()->hasProjectsForRestore()) {
        modeType = StartupModeType::Recovery;
    } else {
        modeType = resolveStartupModeType();
    }

    const Uri startupUri = startupPageUri(modeType);
    LOGI() << "[FILEOPEN-DEBUG] runAfterSplashScreen: modeType: " << static_cast<int>(modeType)
           << ", opening startup page: " << startupUri.toString();
    return async::make_promise<Ret>([this, modeType, startupUri](auto resolve, auto) {
        interactive()->open(startupUri).onResolve(this, [this, modeType, resolve](const Val&) mutable {
            m_startupPageOpened.notify();
            onStartupPageOpened(modeType);
            (void)resolve(muse::make_ok());
        });
        return async::Promise<Ret>::dummy_result();
    }, async::PromiseType::AsyncByBody);
}

bool StartupScenario::startupCompleted() const
{
    return m_startupCompleted;
}

muse::async::Notification StartupScenario::startupPageOpened() const
{
    return m_startupPageOpened;
}

StartupModeType StartupScenario::resolveStartupModeType() const
{
    if (m_startupScoreFile.isValid()) {
        return StartupModeType::StartWithScore;
    }

    if (!m_startupTypeStr.empty()) {
        return modeTypeTromString(m_startupTypeStr);
    }

    return configuration()->startupModeType();
}

void StartupScenario::onStartupPageOpened(StartupModeType modeType)
{
    TRACEFUNC;

    LOGI() << "[FILEOPEN-DEBUG] onStartupPageOpened: modeType: " << static_cast<int>(modeType)
           << ", startupScoreFile: " << m_startupScoreFile.url.toString();

    switch (modeType) {
    case StartupModeType::StartEmpty:
        break;
    case StartupModeType::StartWithNewScore:
        commandDispatcher()->dispatch(project::NewCommand {});
        break;
    case StartupModeType::ContinueLastSession:
        commandDispatcher()->dispatch(project::ContinueLastSessionCommand {});
        break;
    case StartupModeType::Recovery:
        restoreLastSession();
        break;
    case StartupModeType::StartWithScore: {
        project::ProjectFile file = m_startupScoreFile.isValid()
                                    ? m_startupScoreFile
                                    : project::ProjectFile(configuration()->startupScorePath());
        openScore(file);
    } break;
    }

    m_activeUpdateCheckCount = 0;

    if (museSoundsUpdateScenario() && museSoundsUpdateScenario()->checkInProgress()) {
        m_activeUpdateCheckCount++;
        museSoundsUpdateScenario()->checkInProgressChanged().onNotify(this, [this, modeType]() {
            museSoundsUpdateScenario()->checkInProgressChanged().disconnect(this);
            m_activeUpdateCheckCount--;
            showStartupDialogsIfNeed(modeType);
        }, Asyncable::Mode::SetReplace);
    }

    showStartupDialogsIfNeed(modeType);
}

void StartupScenario::showStartupDialogsIfNeed(StartupModeType modeType)
{
    TRACEFUNC;

    if (m_activeUpdateCheckCount != 0) {
        return;
    }

    //! NOTE: The welcome dialog should not show if the first launch setup has not been completed, or if we're going
    //! to show a MuseSounds update dialog (see ProjectActionsController::doFinishOpenProject). MuseSampler's update
    //! dialog should be shown after the welcome dialog.
    const auto showWelcomeDialogAndSamplerUpdateIfNeed = [this, modeType]() {
        if (!configuration()->hasCompletedFirstLaunchSetup()) {
            interactive()->open(FIRST_LAUNCH_SETUP_URI);
            return;
        }

        const Version welcomeDialogLastShownVersion(configuration()->welcomeDialogLastShownVersion());
        const Version currentMuseScoreVersion(configuration()->museScoreVersion());
        if (welcomeDialogLastShownVersion < currentMuseScoreVersion) {
            configuration()->setWelcomeDialogShowOnStartup(true); // override user preference
            configuration()->setWelcomeDialogLastShownIndex(-1); // reset
        }

        const bool shouldCheckForMuseSamplerUpdate = modeType == StartupModeType::StartEmpty
                                                     || modeType == StartupModeType::StartWithNewScore;

        if (shouldShowWelcomeDialog(modeType)) {
            interactive()->open(WELCOME_DIALOG_URI).onResolve(this, [this, shouldCheckForMuseSamplerUpdate](const Val&) {
                configuration()->setWelcomeDialogLastShownVersion(configuration()->museScoreVersion());

                if (shouldCheckForMuseSamplerUpdate) {
                    checkAndShowMuseSamplerStatusIfNeed();
                }
            });
        } else if (shouldCheckForMuseSamplerUpdate) {
            checkAndShowMuseSamplerStatusIfNeed();
        }
    };

    showWelcomeDialogAndSamplerUpdateIfNeed();
}

bool StartupScenario::shouldShowWelcomeDialog(StartupModeType modeType) const
{
    if (!configuration()->welcomeDialogShowOnStartup()) {
        return false;
    }

    if (!multiwindowsProvider()->isFirstWindow()) {
        return false;
    }

    if (museSoundsUpdateScenario() && museSoundsUpdateScenario()->hasUpdate()) {
        return false;
    }

    const Uri& startupUri = startupPageUri(modeType);
    return interactive()->currentUri().val == startupUri;
}

void StartupScenario::checkAndShowMuseSamplerStatusIfNeed()
{
    if (museSamplerCheckStatusScenario() && !museSamplerCheckStatusScenario()->alreadyChecked()) {
        museSamplerCheckStatusScenario()->checkAndShowStatusIfNeed();
    }
}

void StartupScenario::openScore(const project::ProjectFile& file)
{
    commandDispatcher()->dispatch(project::OpenCommand {
        file.url.toString().toStdString(),
        file.displayNameOverride.toStdString()
    });
}

void StartupScenario::restoreLastSession()
{
    auto promise = interactive()->question(muse::trc("appshell", "The previous session quit unexpectedly."),
                                           muse::trc("appshell", "Do you want to restore the session?"),
                                           { IInteractive::Button::No, IInteractive::Button::Yes });

    promise.onResolve(this, [this](const IInteractive::Result& res) {
        if (res.isButton(IInteractive::Button::Yes)) {
            sessionsManager()->restore();
        } else {
            removeProjectsUnsavedChanges(configuration()->sessionProjectsPaths());
            sessionsManager()->reset();
            checkAndShowMuseSamplerStatusIfNeed();
        }
    });
}

void StartupScenario::removeProjectsUnsavedChanges(const io::paths_t& projectsPaths)
{
    for (const muse::io::path_t& path : projectsPaths) {
        projectAutoSaver()->removeProjectUnsavedChanges(path);
    }
}
