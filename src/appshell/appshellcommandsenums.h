/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) MuseScore Limited and others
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

//! NOTE Serialization and deserialization of command parameter enums – a command contract

#include "rcommand/enumcontract.h"
#include "appshelltypes.h"

namespace mu::appshell {
template<typename E, std::size_t N>
using EnumTable = muse::rcommand::EnumTable<E, N>;

enum class DockPanel {
    Unknown,
    Playback,
    NoteInput,
    Palettes,
    Instruments,
    Properties,
    SelectionFilter,
    UndoHistory,
    Navigator,
    Braille,
    Timeline,
    Mixer,
    PianoKeyboard,
    ImageCapture,
    Percussion,
    StatusBar,
};

struct DockPanelContract {
    static constexpr EnumTable<DockPanel, 15> table { {
        { "playback", DockPanel::Playback, "playback controls" },
        { "note-input", DockPanel::NoteInput, "note input toolbar" },
        { "palettes", DockPanel::Palettes, "palettes" },
        { "instruments", DockPanel::Instruments, "layout panel" },
        { "properties", DockPanel::Properties, "properties" },
        { "selection-filter", DockPanel::SelectionFilter, "selection filter" },
        { "undo-history", DockPanel::UndoHistory, "undo history" },
        { "navigator", DockPanel::Navigator, "navigator" },
        { "braille", DockPanel::Braille, "braille panel" },
        { "timeline", DockPanel::Timeline, "timeline" },
        { "mixer", DockPanel::Mixer, "mixer" },
        { "piano-keyboard", DockPanel::PianoKeyboard, "piano keyboard" },
        { "image-capture", DockPanel::ImageCapture, "image capture panel" },
        { "percussion", DockPanel::Percussion, "percussion panel" },
        { "status-bar", DockPanel::StatusBar, "status bar" },
    } };
};

inline DockName dockName(DockPanel panel)
{
    switch (panel) {
    case DockPanel::Playback:
        return PLAYBACK_TOOLBAR_NAME;
    case DockPanel::NoteInput:
        return NOTE_INPUT_BAR_NAME;
    case DockPanel::Palettes:
        return PALETTES_PANEL_NAME;
    case DockPanel::Instruments:
        return LAYOUT_PANEL_NAME;
    case DockPanel::Properties:
        return PROPERTIES_PANEL_NAME;
    case DockPanel::SelectionFilter:
        return SELECTION_FILTERS_PANEL_NAME;
    case DockPanel::UndoHistory:
        return UNDO_HISTORY_PANEL_NAME;
    case DockPanel::Navigator:
        return NOTATION_NAVIGATOR_PANEL_NAME;
    case DockPanel::Braille:
        return NOTATION_BRAILLE_PANEL_NAME;
    case DockPanel::Timeline:
        return TIMELINE_PANEL_NAME;
    case DockPanel::Mixer:
        return MIXER_PANEL_NAME;
    case DockPanel::PianoKeyboard:
        return PIANO_KEYBOARD_PANEL_NAME;
    case DockPanel::ImageCapture:
        return IMAGE_CAPTURE_PANEL_NAME;
    case DockPanel::Percussion:
        return PERCUSSION_PANEL_NAME;
    case DockPanel::StatusBar:
        return NOTATION_STATUSBAR_NAME;
    case DockPanel::Unknown:
        break;
    }

    return {};
}
}

namespace muse::rcommand {
DECLARE_ENUM_CONTRACT(mu::appshell::DockPanelContract);
}
