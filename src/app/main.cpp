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

#include <csignal>

#include <QApplication>
#include <QStyleHints>
#include <QQuickWindow>
#include <QSslSocket>
#include <QDateTime>
#include <QFileOpenEvent>

#include "appfactory.h"
#include "internal/commandlineparser.h"
#include "global/iapplication.h"

#include "muse_framework_config.h"
#include "app_config.h"

#include "log.h"

// C++20 check
// #include <concepts>
// #include <type_traits>
// consteval int square(int n) { return n * n; }
// static_assert(square(5) == 25);
// ========================

#ifndef MUSE_MODULE_DIAGNOSTICS_CRASHPAD_CLIENT
//! TODO [FILEOPEN-DEBUG] temporary diagnostics, do not merge
//! The logger is configured only in app->setup(), so the entries made before it
//! are kept in memory with their time and written to the log right after setup()
namespace {
class EarlyFileOpenLogger : public QObject
{
public:
    using QObject::QObject;

    void record(const QString& msg)
    {
        if (m_loggerReady) {
            LOGI() << "[FILEOPEN-DEBUG] main.cpp: " << msg;
        } else {
            m_buffered << QDateTime::currentDateTime().toString(Qt::ISODateWithMs) + " | " + msg;
        }
    }

    void flush()
    {
        m_loggerReady = true;
        LOGI() << "[FILEOPEN-DEBUG] main.cpp: logger is ready, entries recorded before it: " << m_buffered.size();
        for (const QString& m : m_buffered) {
            LOGI() << "[FILEOPEN-DEBUG] main.cpp (early) " << m;
        }
        m_buffered.clear();
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == qApp && event->type() == QEvent::FileOpen) {
            const QFileOpenEvent* e = static_cast<const QFileOpenEvent*>(event);
            record("QEvent::FileOpen received by qApp, url: " + e->url().toString());
        }
        return false;
    }

private:
    bool m_loggerReady = false;
    QStringList m_buffered;
};
}

static void crashCallback(int signum)
{
    const char* signame = "UNKNOWN SIGNAME";
    const char* sigdescript = "";
    switch (signum) {
    case SIGILL:
        signame = "SIGILL";
        sigdescript = "Illegal Instruction";
        break;
    case SIGSEGV:
        signame = "SIGSEGV";
        sigdescript =  "Invalid memory reference";
        break;
    }
    LOGE() << "Oops! Application crashed with signal: [" << signum << "] " << signame << "-" << sigdescript;
    exit(EXIT_FAILURE);
}

#endif

static void app_init_qrc()
{
    Q_INIT_RESOURCE(app);

#ifdef Q_OS_WIN
    Q_INIT_RESOURCE(app_win);
#endif
}

int main(int argc, char** argv)
{
#ifndef MUSE_MODULE_DIAGNOSTICS_CRASHPAD_CLIENT
    signal(SIGSEGV, crashCallback);
    signal(SIGILL, crashCallback);
    signal(SIGFPE, crashCallback);
#endif

    // ====================================================
    // Setup global Qt application variables
    // ====================================================

    app_init_qrc();

    qputenv("QT_STYLE_OVERRIDE", "Fusion");
    qputenv("QML_DISABLE_DISK_CACHE", "true");

    // HACK: Workaround for crash #28840. This disables the incremental GC
    if (!qEnvironmentVariableIsSet("MU_QV4_GC_TIMELIMIT")) {
        qputenv("QV4_GC_TIMELIMIT", "0");
    }

    if (!qEnvironmentVariableIsSet("QT_QUICK_FLICKABLE_WHEEL_DECELERATION")) {
        qputenv("QT_QUICK_FLICKABLE_WHEEL_DECELERATION", "5000");
    }

#ifdef Q_OS_LINUX
    if (qEnvironmentVariable("MU_QT_QPA_PLATFORM") != "offscreen") {
        qputenv("QT_QPA_PLATFORMTHEME", "gtk3");
    }

    //! NOTE Forced X11, with Wayland there are a number of problems now
    if (qEnvironmentVariable("MU_QT_QPA_PLATFORM") == "") {
        qputenv("QT_QPA_PLATFORM", "xcb");
    }
#endif

#ifdef Q_OS_WIN
    // NOTE: There are some problems with rendering the application window on some integrated graphics processors
    //       see https://github.com/musescore/MuseScore/issues/8270
    if (!qEnvironmentVariableIsSet("QT_OPENGL_BUGLIST")) {
        qputenv("QT_OPENGL_BUGLIST", ":/resources/win_opengl_buglist.json");
    }
#endif

    QGuiApplication::styleHints()->setMousePressAndHoldInterval(250);

#ifdef MUSE_APP_UNSTABLE
    QCoreApplication::setApplicationName(MUSE_APP_NAME_MACHINE_READABLE MUSE_APP_VERSION_MAJOR "Development");
#else
    QCoreApplication::setApplicationName(MUSE_APP_NAME_MACHINE_READABLE MUSE_APP_VERSION_MAJOR);
#endif
    QCoreApplication::setOrganizationName("MuseScore");
    QCoreApplication::setOrganizationDomain("musescore.org");
    QCoreApplication::setApplicationVersion(MUSE_APP_VERSION);

#if !defined(Q_OS_WIN) && !defined(Q_OS_DARWIN) && !defined(Q_OS_WASM)
    // Any OS that uses Freedesktop.org Desktop Entry Specification (e.g. Linux, BSD)
#ifndef MUSE_APP_INSTALL_SUFFIX
#define MUSE_APP_INSTALL_SUFFIX ""
#endif
    QGuiApplication::setDesktopFileName("org.musescore.MuseScore" MUSE_APP_INSTALL_SUFFIX);
#endif

    using namespace muse;
    using namespace mu::app;

    auto fixSslBackend = []() {
#ifdef Q_OS_WIN
        // NOTE: Force schannel backend. Qt prefers OpenSSL when qopensslbackend.dll
        //       is present, which can crash on ABI mismatch with bundled OpenSSL.
        //       see https://github.com/musescore/MuseScore/issues/33401
        QSslSocket::setActiveBackend("schannel");
#endif
    };

    // ====================================================
    // Parse command line options
    // ====================================================
#ifdef MUE_ENABLE_CONSOLEAPP
    CommandLineParser commandLineParser;
    commandLineParser.init();
    commandLineParser.parse(argc, argv);

    IApplication::RunMode runMode = commandLineParser.runMode();
    QCoreApplication* qapp = nullptr;

    if (runMode == IApplication::RunMode::AudioPluginRegistration) {
        qapp = new QCoreApplication(argc, argv);
    } else {
        qapp = new QApplication(argc, argv);
    }

    fixSslBackend();

    commandLineParser.processBuiltinArgs(*qapp);
    std::shared_ptr<MuseScoreCmdOptions> opt = commandLineParser.options();

#else
    QCoreApplication* qapp = new QApplication(argc, argv);

    fixSslBackend();

    std::shared_ptr<MuseScoreCmdOptions> opt = std::make_shared<MuseScoreCmdOptions>();
    opt->runMode = IApplication::RunMode::GuiApp;
#endif

    // ====================================================
    // Setup application
    // ====================================================

    //! NOTE: We immediately launch the application's event loop
    // to be able to show a splash screen (on Linux, splash screen won't show without event loop).
    // All subsequent initialization steps will be executed as events in the event loop.

    EarlyFileOpenLogger* earlyFileOpenLogger = new EarlyFileOpenLogger(qapp);
    qapp->installEventFilter(earlyFileOpenLogger);
    earlyFileOpenLogger->record("early filter installed (before exec)");

    std::shared_ptr<muse::IApplication> app;
    QMetaObject::invokeMethod(qapp, [qapp, &app, &opt, earlyFileOpenLogger]() {
        earlyFileOpenLogger->record("first queued call (inside exec), before newApp and showSplash");
        AppFactory f;
        app = f.newApp(opt);
        IF_ASSERT_FAILED(app) {
            return;
        }
        app->showSplash();
        QMetaObject::invokeMethod(qapp, [qapp, &app, earlyFileOpenLogger]() {
            earlyFileOpenLogger->record("before app->setup()");
            app->setup();
            earlyFileOpenLogger->flush();
            QMetaObject::invokeMethod(qapp, [&app]() {
                app->setupNewContext();

#ifndef QT_NO_SSL
                LOGI() << QString("SSL Info: supported: %1, build: %2, runtime: %3, active backend: %4, available backends: %5")
                    .arg(QSslSocket::supportsSsl())
                    .arg(QSslSocket::sslLibraryBuildVersionString())
                    .arg(QSslSocket::sslLibraryVersionString())
                    .arg(QSslSocket::activeBackend())
                    .arg(QSslSocket::availableBackends().join(", "));
#endif
            }, Qt::QueuedConnection);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);

    // ====================================================
    // Run main loop
    // ====================================================
    earlyFileOpenLogger->record("calling qapp->exec()");
    int code = qapp->exec();

    // ====================================================
    // Quit
    // ====================================================

    if (app) {
        app->finish();
    }

    delete qapp;

    LOGI() << "Goodbye!! code: " << code;
    return code;
}
