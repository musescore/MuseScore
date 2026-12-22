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

#include "appshellmodule.h"

#include <QQmlEngine>
#include <QCoreApplication>
#include <QFileOpenEvent>
#include <string>

#include "modularity/ioc.h"
#include "iapplicationeventcontroller.h"

#include "interactive/iinteractiveuriregister.h"
#include "rcommand/icommandsregister.h"
#include "rcommand/icommandsstate.h"

#include "internal/appshellcommandscontroller.h"
#include "internal/appshellconfiguration.h"
#include "internal/appshellstate.h"
#include "internal/startupscenario.h"
#include "internal/sessionsmanager.h"
#include "internal/appshellcommandsregister.h"
#include "internal/appshellcommandsstate.h"
#include "internal/extensioncontextresolver.h"
#include "internal/appshortcutsscopes.h"

#ifdef Q_OS_MAC
#include "internal/platform/macos/macosappmenumodelhook.h"
#else
#include "internal/iappmenumodelhook.h"

#include "log.h"
#endif

using namespace mu::appshell;
using namespace muse;
using namespace muse::modularity;
using namespace muse::dock;
using namespace muse::shortcuts;
using namespace muse::extensions;

//! TODO [FILEOPEN-DEBUG] temporary diagnostics, do not merge
namespace {
class FileOpenDebugLogger : public QObject
{
public:
    using QObject::QObject;

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == qApp && event->type() == QEvent::FileOpen) {
            const QFileOpenEvent* e = static_cast<const QFileOpenEvent*>(event);
            LOGI() << "[FILEOPEN-DEBUG] QEvent::FileOpen received by qApp, url: " << e->url().toString()
                   << ", file: " << e->file();
        }
        return false;
    }
};
}

static const std::string mname("appshell");

std::string AppShellModule::moduleName() const
{
    return mname;
}

void AppShellModule::registerExports()
{
    m_appShellConfiguration = std::make_shared<AppShellConfiguration>(globalCtx());

    globalIoc()->registerExport<IAppShellConfiguration>(moduleName(), m_appShellConfiguration);
}

void AppShellModule::resolveImports()
{
    auto ir = globalIoc()->resolve<muse::interactive::IInteractiveUriRegister>(mname);
    if (ir) {
        ir->registerPageUri(Uri("musescore://home"));
        ir->registerPageUri(Uri("musescore://notation"));
        ir->registerPageUri(Uri("musescore://notation/review"));
        ir->registerPageUri(Uri("musescore://sequencer"));
        ir->registerPageUri(Uri("musescore://publish"));
        ir->registerPageUri(Uri("musescore://devtools"));

        ir->registerQmlUri(Uri("musescore://about/musescore"), "MuseScore.AppShell", "AboutDialog");
        ir->registerQmlUri(Uri("musescore://about/musicxml"), "MuseScore.AppShell", "AboutMusicXMLDialog");
        ir->registerQmlUri(Uri("musescore://welcomedialog"), "MuseScore.AppShell", "WelcomeDialog");
        ir->registerQmlUri(Uri("musescore://firstLaunchSetup"), "MuseScore.AppShell", "FirstLaunchSetupDialog");
    }

    auto cr = globalIoc()->resolve<muse::rcommand::ICommandsRegister>(mname);
    if (cr) {
        cr->reg(std::make_shared<AppshellCommandsRegister>());
    }
}

void AppShellModule::onPreInit(const IApplication::RunMode& mode)
{
    if (mode != IApplication::RunMode::GuiApp) {
        return;
    }

    //! NOTE On macOS files and urls (e.g. from a browser) are opened with QEvent::FileOpen.
    //! It may come before the context is set up, so keep it until the context can handle it
    auto eventController = globalIoc()->resolve<IApplicationEventController>(mname);
    if (eventController) {
        eventController->setPendingEventTypes({ QEvent::FileOpen });
    }

    qApp->installEventFilter(new FileOpenDebugLogger(qApp));
    LOGI() << "[FILEOPEN-DEBUG] AppShellModule::onPreInit: pending FileOpen enabled, eventController: " << (eventController ? "yes" : "NO");
}

void AppShellModule::onInit(const IApplication::RunMode&)
{
    m_appShellConfiguration->init();
}

// Context
muse::modularity::IContextSetup* AppShellModule::newContext(const muse::modularity::ContextPtr& ctx) const
{
    return new AppShellContext(ctx);
}

void AppShellContext::registerExports()
{
    m_appshellState = std::make_shared<AppShellState>(iocContext());
    m_commandsController = std::make_shared<AppshellCommandsController>(iocContext());
    m_sessionsManager = std::make_shared<SessionsManager>(iocContext());
    m_extensionContextResolver = std::make_shared<ExtensionContextResolver>(iocContext());
    m_shortcutsScopes = std::make_shared<AppShortcutsScopes>(iocContext());

    ioc()->registerExport<IAppShellState>(mname, m_appshellState);
    ioc()->registerExport<IStartupScenario>(mname, new StartupScenario(iocContext()));
    ioc()->registerExport<ISessionsManager>(mname, m_sessionsManager);
    ioc()->registerExport<IAppshellCommandsController>(mname, m_commandsController);
    ioc()->registerExport<IExtensionContextResolver>(mname, m_extensionContextResolver);

#ifdef Q_OS_MAC
    ioc()->registerExport<IAppMenuModelHook>(mname, std::make_shared<MacOSAppMenuModelHook>());
#else
    ioc()->registerExport<IAppMenuModelHook>(mname, std::make_shared<AppMenuModelHookStub>());
#endif
}

void AppShellContext::resolveImports()
{
    auto cs = ioc()->resolve<muse::rcommand::ICommandsState>(mname);
    if (cs) {
        cs->reg(std::make_shared<AppshellCommandsState>(iocContext()));
    }
}

void AppShellContext::onPreInit(const muse::IApplication::RunMode&)
{
    m_commandsController->preInit();
}

void AppShellContext::onInit(const muse::IApplication::RunMode& mode)
{
    m_sessionsManager->init();

    if (mode != IApplication::RunMode::GuiApp) {
        return;
    }

    m_commandsController->init();
    m_extensionContextResolver->init();
    m_shortcutsScopes->init();
}

void AppShellContext::onAllInited(const muse::IApplication::RunMode& mode)
{
    if (mode != IApplication::RunMode::GuiApp) {
        return;
    }

    LOGI() << "[FILEOPEN-DEBUG] AppShellContext::onAllInited: taking pending events";
    m_commandsController->processPendingEvents();
}

void AppShellContext::onDeinit()
{
    m_sessionsManager->deinit();
}
