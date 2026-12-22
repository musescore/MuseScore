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

#include "rcommand/typedcommand.h"
#include "appshellcommandsenums.h" // IWYU pragma: export

namespace mu::appshell {
using muse::MnemonicString;
using muse::TranslatableString;
using muse::rcommand::Command;
using muse::rcommand::FieldsScheme;
using muse::rcommand::Field;
using muse::rcommand::Presence;
using muse::rcommand::Availability;
using muse::rcommand::Decoration;
using muse::rcommand::Checkable;

struct QuitCommand {
    cprop_decl id = Command("command://app/quit");
    cprop_decl title = MnemonicString("action", "Quit");
    cprop_decl description = TranslatableString("action", "Quit");
    cprop_decl availabilities = Availability::UI;

    bool allInstances = true;
    std::string installerPath;

    cprop_decl input = FieldsScheme {
        Field{ "all_instances", &QuitCommand::allInstances, "All instances (optional)", Presence::Optional },
        Field{ "installer_path", &QuitCommand::installerPath, "Installer path (optional)", Presence::Optional },
    };
};

struct RestartCommand {
    cprop_decl id = Command("command://app/restart");
    cprop_decl title = MnemonicString("action", "Restart");
    cprop_decl description = TranslatableString("action", "Restart");
    cprop_decl availabilities = Availability::UI;
};

struct FullScreenCommand {
    cprop_decl id = Command("command://app/fullscreen");
    cprop_decl title = MnemonicString("action", "&Full screen");
    cprop_decl description = TranslatableString("action", "Full screen");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
};

struct AboutMuseScoreCommand {
    cprop_decl id = Command("command://app/about-musescore");
    cprop_decl title = MnemonicString("action", "&About MuseScore Studio…");
    cprop_decl description = TranslatableString("action", "About MuseScore Studio");
    cprop_decl availabilities = Availability::Internal;
};

struct AboutQtCommand {
    cprop_decl id = Command("command://app/about-qt");
    cprop_decl title = MnemonicString("action", "About &Qt…");
    cprop_decl description = TranslatableString("action", "About Qt");
    cprop_decl availabilities = Availability::Internal;
};

struct AboutMusicXmlCommand {
    cprop_decl id = Command("command://app/about-musicxml");
    cprop_decl title = MnemonicString("action", "About &MusicXML…");
    cprop_decl description = TranslatableString("action", "About MusicXML");
    cprop_decl availabilities = Availability::Internal;
};

struct OnlineHandbookCommand {
    cprop_decl id = Command("command://app/online-handbook");
    cprop_decl title = MnemonicString("action", "Online &handbook");
    cprop_decl description = TranslatableString("action", "Open online handbook");
    cprop_decl availabilities = Availability::Internal;
};

struct AskHelpCommand {
    cprop_decl id = Command("command://app/ask-help");
    cprop_decl title = MnemonicString("action", "As&k for help");
    cprop_decl description = TranslatableString("action", "Ask for help");
    cprop_decl availabilities = Availability::Internal;
};

struct AccessibilityStatementCommand {
    cprop_decl id = Command("command://app/accessibility-statement");
    cprop_decl title = MnemonicString("action", "Accessibility &statement");
    cprop_decl description = TranslatableString("action", "Accessibility statement");
    cprop_decl availabilities = Availability::Internal;
};

struct PreferencesCommand {
    cprop_decl id = Command("command://app/preferences");
    cprop_decl title = MnemonicString("action", "&Preferences…");
    cprop_decl description = TranslatableString("action", "Preferences");
    cprop_decl availabilities = Availability::UI;
};

struct RevertToFactoryCommand {
    cprop_decl id = Command("command://app/revert-to-factory");
    cprop_decl title = MnemonicString("action", "Revert to factory settings");
    cprop_decl description = TranslatableString("action", "Revert to factory settings");
    cprop_decl availabilities = Availability::Internal;
};

struct ExtensionsCommand {
    cprop_decl id = Command("command://app/extensions");
    cprop_decl title = MnemonicString("action", "Manage &extensions");
    cprop_decl description = TranslatableString("action", "Manage extensions");
    cprop_decl availabilities = Availability::UI;
};

// dock commands

struct ToggleDockCommand {
    cprop_decl id = Command("command://app/dock/toggle");
    cprop_decl title = MnemonicString("action", "Toggle panel");
    cprop_decl description = TranslatableString("action", "Show or hide a panel");
    cprop_decl availabilities = Availability::API;

    DockPanel panel = DockPanel::Unknown;

    cprop_decl input = FieldsScheme {
        Field{ "panel", &ToggleDockCommand::panel, "Dock panel" },
    };
};

// aliases for toggle dock command

struct TogglePlaybackDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-playback");
    cprop_decl title = MnemonicString("action", "&Playback controls");
    cprop_decl description = TranslatableString("action", "Show/hide playback controls");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::Playback);
};

struct ToggleNoteInputDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-noteinput");
    cprop_decl title = MnemonicString("action", "&Note input");
    cprop_decl description = TranslatableString("action", "Show/hide note input toolbar");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::NoteInput);
};

struct TogglePalettesDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-palettes");
    cprop_decl title = MnemonicString("action", "&Palettes");
    cprop_decl description = TranslatableString("action", "Show/hide palettes");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::Palettes);
};

struct ToggleInstrumentsDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-instruments");
    cprop_decl title = MnemonicString("action", "&Layout");
    cprop_decl description = TranslatableString("action", "Show/hide layout panel");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::Instruments);
};

struct TogglePropertiesDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-properties");
    cprop_decl title = MnemonicString("action", "Propert&ies");
    cprop_decl description = TranslatableString("action", "Show/hide properties");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::Properties);
};

struct ToggleSelectionFilterDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-selection-filter");
    cprop_decl title = MnemonicString("action", "S&election filter");
    cprop_decl description = TranslatableString("action", "Show/hide selection filter");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::SelectionFilter);
};

struct ToggleUndoHistoryDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-undo-history");
    cprop_decl title = MnemonicString("action", "&History");
    cprop_decl description = TranslatableString("action", "Show/hide undo history");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::UndoHistory);
};

struct ToggleNavigatorDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-navigator");
    cprop_decl title = MnemonicString("action", "&Navigator");
    cprop_decl description = TranslatableString("action", "Show/hide navigator");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::Navigator);
};

struct ToggleBrailleDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-braille");
    cprop_decl title = MnemonicString("action", "&Braille");
    cprop_decl description = TranslatableString("action", "Show/hide braille panel");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::Braille);
};

struct ToggleTimelineDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-timeline");
    cprop_decl title = MnemonicString("action", "Tim&eline");
    cprop_decl description = TranslatableString("action", "Show/hide timeline");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::Timeline);
};

struct ToggleMixerDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-mixer");
    cprop_decl title = MnemonicString("action", "Mixer");
    cprop_decl description = TranslatableString("action", "Show/hide mixer");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::MIXER, Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::Mixer);
};

struct TogglePianoKeyboardDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-piano-keyboard");
    cprop_decl title = MnemonicString("action", "Piano &keyboard");
    cprop_decl description = TranslatableString("action", "Show/hide piano keyboard");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::PianoKeyboard);
};

struct ToggleImageCaptureDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-image-capture");
    cprop_decl title = MnemonicString("action", "&Image capture");
    cprop_decl description = TranslatableString("action", "Show/hide image capture panel");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::CAMERA, Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::ImageCapture);
};

struct TogglePercussionDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-percussion");
    cprop_decl title = MnemonicString("action", "Percussion");
    cprop_decl description = TranslatableString("action", "Show/hide percussion panel");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::Percussion);
};

struct ToggleStatusBarDockCommand {
    cprop_decl id = Command("command://app/dock/toggle-statusbar");
    cprop_decl title = MnemonicString("action", "&Status bar");
    cprop_decl description = TranslatableString("action", "Show/hide status bar");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = ToggleDockCommand(DockPanel::StatusBar);
};
}
