/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include "web/appjs/webapi.h"

#include <emscripten.h>

using namespace mu::appjs;

extern "C" {
EMSCRIPTEN_KEEPALIVE
void load(const void* source, unsigned int len) { WebApi::instance()->load(source, len); }

// Local patch (web/android): load a payload together with its display name so
// the project tab / save / export use the real score file name.
EMSCRIPTEN_KEEPALIVE
void loadNamed(const void* source, unsigned int len, const char* name)
{
    WebApi::instance()->load(source, len, name ? std::string(name) : std::string());
}

// Local patch (web/android): name of the current project (see projectName()).
EMSCRIPTEN_KEEPALIVE
const char* projectName() { return WebApi::instance()->projectName(); }

EMSCRIPTEN_KEEPALIVE
void addSoundFont(const char* uri)
{
    WebApi::instance()->addSoundFont(std::string(uri));
}

EMSCRIPTEN_KEEPALIVE
void startAudioProcessing() { WebApi::instance()->startAudioProcessing(); }

EMSCRIPTEN_KEEPALIVE
void saveScore() { WebApi::instance()->saveScore(); }

EMSCRIPTEN_KEEPALIVE
void exportScore(const char* suffix) { WebApi::instance()->exportScore(suffix ? std::string(suffix) : std::string()); }

EMSCRIPTEN_KEEPALIVE
int isProjectModified() { return WebApi::instance()->isProjectModified() ? 1 : 0; }

EMSCRIPTEN_KEEPALIVE
void dispatchAction(const char* code) { WebApi::instance()->dispatchAction(code ? std::string(code) : std::string()); }

EMSCRIPTEN_KEEPALIVE
void markProjectBaseline() { WebApi::instance()->markProjectBaseline(); }

EMSCRIPTEN_KEEPALIVE
int isAudioStarted() { return WebApi::instance()->isAudioStarted() ? 1 : 0; }

EMSCRIPTEN_KEEPALIVE
int isPlaybackActive() { return WebApi::instance()->isPlaybackActive() ? 1 : 0; }

EMSCRIPTEN_KEEPALIVE
int isPlaybackAllowed() { return WebApi::instance()->isPlaybackAllowed() ? 1 : 0; }

// Local patch (web/android): file-safety bridge (see WebApi).
EMSCRIPTEN_KEEPALIVE
void requestCloseCheck() { WebApi::instance()->requestCloseCheck(); }

EMSCRIPTEN_KEEPALIVE
int getUndoInfo() { return WebApi::instance()->getUndoInfo(); }

EMSCRIPTEN_KEEPALIVE
void captureAutosaveDraft() { WebApi::instance()->captureAutosaveDraft(); }

EMSCRIPTEN_KEEPALIVE
void markRecoveredUnsaved() { WebApi::instance()->markRecoveredUnsaved(); }

// Local patch (web/android): clear "unsaved" on an untouched default blank.
EMSCRIPTEN_KEEPALIVE
void markProjectCleanIfUntouched() { WebApi::instance()->markProjectCleanIfUntouched(); }

// Local patch (web/android): Save As (see WebApi::saveScoreAs).
EMSCRIPTEN_KEEPALIVE
void saveScoreAs(const char* name)
{
    WebApi::instance()->saveScoreAs(name ? std::string(name) : std::string());
}

// Local patch (web/android): score text editing bridge (see WebApi).
EMSCRIPTEN_KEEPALIVE
int isTextEditing() { return WebApi::instance()->isTextEditing() ? 1 : 0; }

EMSCRIPTEN_KEEPALIVE
void commitText(const char* text)
{
    WebApi::instance()->commitText(text ? std::string(text) : std::string());
}

EMSCRIPTEN_KEEPALIVE
void textEditKey(int key, int modifiers) { WebApi::instance()->textEditKey(key, modifiers); }

EMSCRIPTEN_KEEPALIVE
void endTextEdit() { WebApi::instance()->endTextEdit(); }

// Local patch (web/android): multi-score tabs - resume the multi-project
// close check after the page finished writing a saved score.
EMSCRIPTEN_KEEPALIVE
void continueCloseCheck(int ok) { WebApi::instance()->continueCloseCheck(ok); }

// Local patch (web/android): TAB fret entry keypad (see WebApi).
EMSCRIPTEN_KEEPALIVE
int tabFretInputInfo() { return WebApi::instance()->tabFretInputInfo(); }

EMSCRIPTEN_KEEPALIVE
int tabFretInputTick() { return WebApi::instance()->tabFretInputTick(); }

EMSCRIPTEN_KEEPALIVE
void setTabFret(int fret) { WebApi::instance()->setTabFret(fret); }
}
