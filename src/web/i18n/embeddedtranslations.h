/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Local patch (web/android): the wasm build ships no language module and no
 * /files/share/locale on disk, so the original MuseScore interface could only
 * be shown in English. The Simplified Chinese .qm catalogs are compiled into
 * the wasm binary as Qt resources (see i18n.qrc) and installed at startup so
 * the whole UI (menus, dialogs, playback toolbar, tooltips, instrument names)
 * uses the upstream zh_CN translation.
 */
#pragma once

#include <QString>

namespace mu::app {
// Installs the embedded zh_CN QTranslator pair and sets the default locale.
// Safe to call once after QCoreApplication exists and before the UI is built.
void installEmbeddedTranslations();

// True when the embedded Simplified Chinese catalogs were installed.
bool embeddedTranslationsInstalled();
} // namespace mu::app
