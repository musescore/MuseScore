/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Local patch (web/android): see embeddedtranslations.h.
 */
#include "embeddedtranslations.h"

#include <QCoreApplication>
#include <QFontDatabase>
#include <QLocale>
#include <QTranslator>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include "log.h"

namespace mu::app {
namespace {
bool g_installed = false;

// The Android shell persists the UI language ("zh" default / "en") and
// viewer.html exposes it as window.__MSCORE_LANG before the wasm engine starts.
bool englishRequestedByPage()
{
#ifdef __EMSCRIPTEN__
    return EM_ASM_INT({
        return (typeof window !== 'undefined' && window.__MSCORE_LANG === 'en') ? 1 : 0;
    }) != 0;
#else
    return false;
#endif
}

bool installOne(QCoreApplication* app, const QString& resourcePath)
{
    QTranslator* translator = new QTranslator(app);
    if (!translator->load(resourcePath)) {
        LOGE() << "failed to load embedded translation: " << resourcePath.toStdString();
        delete translator;
        return false;
    }
    app->installTranslator(translator);
    LOGI() << "installed embedded translation: " << resourcePath.toStdString();
    return true;
}
} // namespace

void installEmbeddedTranslations()
{
    if (g_installed) {
        return;
    }

    QCoreApplication* app = QCoreApplication::instance();
    if (!app) {
        LOGW() << "installEmbeddedTranslations: no QCoreApplication yet";
        return;
    }

    const bool wantChinese = !englishRequestedByPage();
    bool ok = true;

    if (wantChinese) {
        // Order matters only if both catalogs contain the same context;
        // MuseScore keeps UI strings in "musescore_zh_CN" and instrument names
        // in "instruments_zh_CN", so both are installed.
        ok = installOne(app, QStringLiteral(":/i18n/musescore_zh_CN.qm"));
        ok = installOne(app, QStringLiteral(":/i18n/instruments_zh_CN.qm")) || ok;
        QLocale::setDefault(QLocale(QLocale::Chinese, QLocale::China));
        g_installed = ok;
        LOGI() << "embedded UI language: zh_CN";
    } else {
        // English UI: do not install the translations; every string falls back
        // to its source text. Locale is English so number/date formatting
        // matches the rest of the UI.
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        g_installed = true;
        LOGI() << "embedded UI language: en (translations not installed)";
    }

    // Without a system font the wasm build has no glyphs for Chinese text
    // (menus/dialogs would show empty boxes). Register the bundled Noto Sans
    // SC subset (GB2312 + all characters used by the zh_CN catalogs) so Qt's
    // font fallback can render Chinese UI text and Chinese score text. It is
    // registered in English mode too, so Chinese titles/lyrics still render.
    const int fontId = QFontDatabase::addApplicationFont(QStringLiteral(":/i18n/NotoSansSC-Regular.otf"));
    if (fontId != -1) {
        LOGI() << "installed embedded CJK font, families: "
               << QFontDatabase::applicationFontFamilies(fontId).join(", ").toStdString();
    } else {
        LOGE() << "failed to install embedded CJK font";
    }
}

bool embeddedTranslationsInstalled()
{
    return g_installed;
}
} // namespace mu::app
