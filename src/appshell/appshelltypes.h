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

#ifndef MU_APPSHELL_APPSHELLTYPES_H
#define MU_APPSHELL_APPSHELLTYPES_H

#include <QString>

#include "global/types/uri.h"

namespace mu::appshell {
using DockName = QString;

inline const muse::Uri HOME_URI("musescore://home");
inline const muse::Uri NOTATION_URI("musescore://notation");

// Panels:
static const DockName PALETTES_PANEL_NAME("palettesPanel");
static const DockName LAYOUT_PANEL_NAME("layoutPanel");
static const DockName PROPERTIES_PANEL_NAME("propertiesPanel");
static const DockName SELECTION_FILTERS_PANEL_NAME("selectionFiltersPanel");
static const DockName UNDO_HISTORY_PANEL_NAME("undoHistoryPanel");

static const DockName NOTATION_NAVIGATOR_PANEL_NAME("notationNavigatorPanel");
static const DockName NOTATION_BRAILLE_PANEL_NAME("notationBraillePanel");

static const DockName MIXER_PANEL_NAME("mixerPanel");
static const DockName PRACTICE_MIXER_PANEL_NAME("practiceMixerPanel");
static const DockName PIANO_KEYBOARD_PANEL_NAME("pianoKeyboardPanel");
static const DockName PRACTICE_PIANO_KEYBOARD_PANEL_NAME("practicePianoKeyboardPanel");
static const DockName TIMELINE_PANEL_NAME("timelinePanel");
static const DockName PERCUSSION_PANEL_NAME("percussionPanel");
static const DockName PRACTICE_TIMELINE_PANEL_NAME("practiceTimelinePanel");
// Toolbars:
static const DockName NOTATION_TOOLBAR_NAME("notationToolBar");
static const DockName UNDO_REDO_TOOLBAR_NAME("undoRedoToolBar");
static const DockName NOTE_INPUT_BAR_NAME("noteInputBar");
static const DockName PLAYBACK_TOOLBAR_NAME("playbackToolBar");
static const DockName EXTENSIONS_TOOLBAR_NAME("extensionsToolBar");
static const DockName PRACTICE_NOTATION_TOOLBAR_NAME("practiceNotationToolBar");
static const DockName PRACTICE_UNDO_REDO_TOOLBAR_NAME("practiceUndoRedoToolBar");
static const DockName PRACTICE_NOTE_INPUT_BAR_NAME("practiceToolBar");
static const DockName PRACTICE_PLAYBACK_TOOLBAR_NAME("practicePlaybackToolBar");
static const DockName PRACTICE_EXTENSIONS_TOOLBAR_NAME("practiceExtensionsToolBar");

// Other:
static const DockName NOTATION_STATUSBAR_NAME("notationStatusBar");
static const DockName PRACTICE_STATUSBAR_NAME("practiceStatusBar");

enum class StartupModeType
{
    StartEmpty,
    ContinueLastSession,
    StartWithNewScore,
    StartWithScore,
    Recovery
};
}

#endif // MU_APPSHELL_APPSHELLTYPES_H
