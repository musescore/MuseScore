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
#include "playbackcommandenums.h" // IWYU pragma: export

namespace mu::playback {
using muse::MnemonicString;
using muse::TranslatableString;
using muse::rcommand::Command;
using muse::rcommand::FieldsScheme;
using muse::rcommand::Field;
using muse::rcommand::Presence;
using muse::rcommand::Availability;
using muse::rcommand::Checkable;
using muse::rcommand::Decoration;

struct TogglePlayCommand {
    cprop_decl id = Command("command://playback/toggle-play");
    cprop_decl title = MnemonicString("playback", "Play");
    cprop_decl description = TranslatableString("playback", "Play");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::PLAY);
    cprop_decl availabilities = Availability::All;
};

struct PlayCommand {
    cprop_decl id = Command("command://playback/play");
    cprop_decl title = MnemonicString("playback", "Play");
    cprop_decl description = TranslatableString("playback", "Play the current score");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::PLAY);
    cprop_decl availabilities = Availability::All;

    bool selection = false;

    cprop_decl input = FieldsScheme {
        Field{ "selection", &PlayCommand::selection, "Play from selection", Presence::Optional },
    };
};

// alias for play command
struct PlaySelectionCommand {
    cprop_decl id = Command("command://playback/play/selection");
    cprop_decl title = MnemonicString("playback", "Play from selection");
    cprop_decl description = TranslatableString("playback", "Play from selection");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::PLAY);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = PlayCommand(true);
};

struct PauseCommand {
    cprop_decl id = Command("command://playback/pause");
    cprop_decl title = MnemonicString("playback", "Pause");
    cprop_decl description = TranslatableString("playback", "Pause playback");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::PAUSE);
    cprop_decl availabilities = Availability::All;

    bool select = false;

    cprop_decl input = FieldsScheme {
        Field{ "select", &PauseCommand::select, "Select playback position", Presence::Optional },
    };
};

// alias for pause command
struct PauseAndSelectCommand {
    cprop_decl id = Command("command://playback/pause/select");
    cprop_decl title = MnemonicString("playback", "Pause and select");
    cprop_decl description = TranslatableString("playback", "Pause and select playback position");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::PAUSE);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = PauseCommand(true);
};

//! While its shortcut is held, the score under the mouse pointer is played
struct ScrubCommand {
    cprop_decl id = Command("command://playback/scrub");
    cprop_decl title = MnemonicString("playback", "Scrub");
    cprop_decl description = TranslatableString("playback", "Scrub: while the shortcut is held, hear the score under the mouse pointer");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::PLAY);
    cprop_decl availabilities = Availability::UI;
};

struct StopCommand {
    cprop_decl id = Command("command://playback/stop");
    cprop_decl title = MnemonicString("playback", "Stop");
    cprop_decl description = TranslatableString("playback", "Stop playback");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::STOP);
    cprop_decl availabilities = Availability::All;
};

struct RewindCommand {
    cprop_decl id = Command("command://playback/rewind");
    cprop_decl title = MnemonicString("playback", "Rewind");
    cprop_decl description = TranslatableString("playback", "Rewind");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::REWIND);
    cprop_decl availabilities = Availability::All;

    double position = 0.0;

    cprop_decl input = FieldsScheme {
        Field{ "position", &RewindCommand::position, "Playback position in seconds", Presence::Optional },
    };
};

struct ToggleLoopCommand {
    cprop_decl id = Command("command://playback/toggle-loop");
    cprop_decl title = MnemonicString("playback", "Loop playback");
    cprop_decl description = TranslatableString("playback", "Toggle ‘Loop playback’");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::LOOP, Checkable::Yes);
    cprop_decl availabilities = Availability::All;
};

struct AddLoopCommand {
    cprop_decl id = Command("command://playback/set-loop");
    cprop_decl title = MnemonicString("playback", "Set loop boundary");
    cprop_decl description = TranslatableString("playback", "Set loop boundary");
    cprop_decl availabilities = Availability::API;

    LoopBoundaryType type = LoopBoundaryType::LoopIn;

    cprop_decl input = FieldsScheme {
        Field{ "type", &AddLoopCommand::type, "Loop boundary type" },
    };
};

// aliases for add loop boundary command
struct LoopInCommand {
    cprop_decl id = Command("command://playback/set-loop/in");
    cprop_decl title = MnemonicString("playback", "Set loop marker left");
    cprop_decl description = TranslatableString("playback", "Set loop marker left");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::LOOP_IN);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = AddLoopCommand(LoopBoundaryType::LoopIn);
};

struct LoopOutCommand {
    cprop_decl id = Command("command://playback/set-loop/out");
    cprop_decl title = MnemonicString("playback", "Set loop marker right");
    cprop_decl description = TranslatableString("playback", "Set loop marker right");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::LOOP_OUT);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = AddLoopCommand(LoopBoundaryType::LoopOut);
};

struct ToggleMetronomeCommand {
    cprop_decl id = Command("command://playback/toggle-metronome");
    cprop_decl title = MnemonicString("playback", "Metronome");
    cprop_decl description = TranslatableString("playback", "Toggle metronome playback");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::METRONOME, Checkable::Yes);
    cprop_decl availabilities = Availability::All;
};

struct OpenPlaybackSetupCommand {
    cprop_decl id = Command("command://playback/open-playback-setup");
    cprop_decl title = MnemonicString("playback", "Playback setup");
    cprop_decl description = TranslatableString("playback", "Show playback setup");
    cprop_decl availabilities = Availability::UI;
};

struct ToggleMidiCommand {
    cprop_decl id = Command("command://playback/toggle-midi");
    cprop_decl title = MnemonicString("playback", "Enable MIDI input");
    cprop_decl description = TranslatableString("playback", "Toggle MIDI input");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::MIDI_INPUT, Checkable::Yes);
    cprop_decl availabilities = Availability::All;
};

struct SetMidiInputPitchCommand {
    cprop_decl id = Command("command://playback/midi-input-pitch");
    cprop_decl title = MnemonicString("playback", "MIDI input pitch");
    cprop_decl description = TranslatableString("playback", "Set MIDI input pitch");
    cprop_decl availabilities = Availability::API;

    MidiInputPitch pitch = MidiInputPitch::Written;

    cprop_decl input = FieldsScheme {
        Field{ "pitch", &SetMidiInputPitchCommand::pitch, "MIDI input pitch" },
    };
};

// aliases for set MIDI input pitch command
struct MidiInputWrittenPitchCommand {
    cprop_decl id = Command("command://playback/midi-input-pitch/written");
    cprop_decl title = MnemonicString("playback", "Written pitch");
    cprop_decl description = TranslatableString("playback", "Input written pitch");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = SetMidiInputPitchCommand(MidiInputPitch::Written);
};

struct MidiInputSoundingPitchCommand {
    cprop_decl id = Command("command://playback/midi-input-pitch/sounding");
    cprop_decl title = MnemonicString("playback", "Sounding pitch");
    cprop_decl description = TranslatableString("playback", "Input sounding pitch");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = SetMidiInputPitchCommand(MidiInputPitch::Sounding);
};

struct ToggleRepeatsCommand {
    cprop_decl id = Command("command://playback/toggle-repeats");
    cprop_decl title = MnemonicString("playback", "Play repeats");
    cprop_decl description = TranslatableString("playback", "Toggle play repeats");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::PLAY_REPEATS, Checkable::Yes);
    cprop_decl availabilities = Availability::All;
};

struct ToggleChordSymbolsCommand {
    cprop_decl id = Command("command://playback/toggle-chordsymbols");
    cprop_decl title = MnemonicString("playback", "Play chord symbols");
    cprop_decl description = TranslatableString("playback", "Toggle play chord symbols");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::CHORD_SYMBOL, Checkable::Yes);
    cprop_decl availabilities = Availability::All;
};

struct ToggleHearPlaybackWhenEditingCommand {
    cprop_decl id = Command("command://playback/toggle-hear-playback-when-editing");
    cprop_decl title = MnemonicString("playback", "Hear playback when editing");
    cprop_decl description = TranslatableString("playback", "Toggle hear playback when editing");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::AUDIO, Checkable::Yes);
    cprop_decl availabilities = Availability::All;
};

struct TogglePanCommand {
    cprop_decl id = Command("command://playback/toggle-pan");
    cprop_decl title = MnemonicString("playback", "Pan score automatically");
    cprop_decl description = TranslatableString("playback", "Toggle pan score automatically during playback");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::PAN_SCORE, Checkable::Yes);
    cprop_decl availabilities = Availability::All;
};

struct ToggleCountInCommand {
    cprop_decl id = Command("command://playback/toggle-countin");
    cprop_decl title = MnemonicString("playback", "Enable count-in when playing");
    cprop_decl description = TranslatableString("playback", "Enable count-in when playing");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::COUNT_IN, Checkable::Yes);
    cprop_decl availabilities = Availability::All;
};

struct ClearOnlineSoundsCacheCommand {
    cprop_decl id = Command("command://playback/clear-onlinesounds-cache");
    cprop_decl title = MnemonicString("playback", "Clear online sounds cache for this score");
    cprop_decl description = TranslatableString("playback", "");
    cprop_decl availabilities = Availability::All;
};

struct ProcessOnlineSoundsCommand {
    cprop_decl id = Command("command://playback/process-onlinesounds");
    cprop_decl title = MnemonicString("playback", "Process online sounds");
    cprop_decl description = TranslatableString("playback", "Process online sounds");
    cprop_decl availabilities = Availability::All;
};

struct ReloadPlaybackCacheCommand {
    cprop_decl id = Command("command://playback/reload-playback-cache");
    cprop_decl title = MnemonicString("playback", "Reload playback cache");
    cprop_decl description = TranslatableString("playback", "Reload playback cache");
    cprop_decl availabilities = Availability::All;
};

struct ToggleMixerSectionCommand {
    cprop_decl id = Command("command://playback/toggle-mixer-section");
    cprop_decl title = MnemonicString("playback", "Toggle mixer section");
    cprop_decl description = TranslatableString("playback", "Toggle mixer section");
    cprop_decl availabilities = Availability::All;

    MixerSectionType section = MixerSectionType::Labels;

    cprop_decl input = FieldsScheme {
        Field{ "section", &ToggleMixerSectionCommand::section,
               "Mixer section (labels, sound, audio-fx, balance, volume, fader, mute-and-solo, title)" },
    };
};

struct ToggleAuxSendCommand {
    cprop_decl id = Command("command://playback/toggle-aux-send");
    cprop_decl title = MnemonicString("playback", "Toggle aux send");
    cprop_decl description = TranslatableString("playback", "Toggle aux send");
    cprop_decl availabilities = Availability::All;

    int auxSendIndex = 0;

    cprop_decl input = FieldsScheme {
        Field{ "auxsend-index", &ToggleAuxSendCommand::auxSendIndex, "Aux send index" },
    };
};

struct ToggleAuxChannelCommand {
    cprop_decl id = Command("command://playback/toggle-aux-channel");
    cprop_decl title = MnemonicString("playback", "Toggle aux channel");
    cprop_decl description = TranslatableString("playback", "Toggle aux channel");
    cprop_decl availabilities = Availability::All;

    int auxChannelIndex = 0;

    cprop_decl input = FieldsScheme {
        Field{ "auxchannel-index", &ToggleAuxChannelCommand::auxChannelIndex, "Aux channel index" },
    };
};
}
