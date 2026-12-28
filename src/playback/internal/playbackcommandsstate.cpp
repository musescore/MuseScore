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

#include "playbackcommandsstate.h"

#include "../playbackcommands.h"

using namespace muse;
using namespace muse::rcommand;
using namespace mu::playback;

std::string PlaybackCommandsState::moduleName() const
{
    return "playback";
}

void PlaybackCommandsState::init()
{
    commandsController()->isPlaySelectionAllowedChanged().onNotify(this, [this]() {
        updateCommandStates({ PlaySelectionCommand::id });
    });

    commandsController()->isPlayAllowedChanged().onNotify(this, [this]() {
        updateCommandStates();
    });

    commandsController()->isPlayingChanged().onNotify(this, [this]() {
        updateCommandStates();
    });

    commandsController()->loopEnabledChanged().onNotify(this, [this]() {
        updateCommandStates({ ToggleLoopCommand::id });
    });

    commandsController()->onlineSoundsChanged().onNotify(this, [this]() {
        updateCommandStates({ ClearOnlineSoundsCacheCommand::id });
    });

    commandsController()->isMetronomeEnabledChanged().onNotify(this, [this]() {
        updateCommandStates({ ToggleMetronomeCommand::id });
    });

    commandsController()->isMidiInputEnabledChanged().onNotify(this, [this]() {
        updateCommandStates({ ToggleMidiCommand::id });
    });

    commandsController()->midiUseWrittenPitchChanged().onNotify(this, [this]() {
        updateCommandStates({ MidiInputWrittenPitchCommand::id, MidiInputSoundingPitchCommand::id });
    });

    commandsController()->isPlayRepeatsChanged().onNotify(this, [this]() {
        updateCommandStates({ ToggleRepeatsCommand::id });
    });

    commandsController()->isPlayChordSymbolsChanged().onNotify(this, [this]() {
        updateCommandStates({ ToggleChordSymbolsCommand::id });
    });

    commandsController()->isAutomaticallyPanEnabledChanged().onNotify(this, [this]() {
        updateCommandStates({ TogglePanCommand::id });
    });

    commandsController()->isCountInEnabledChanged().onNotify(this, [this]() {
        updateCommandStates({ ToggleCountInCommand::id });
    });

    commandsController()->playNotesWhenEditingChanged().onNotify(this, [this]() {
        updateCommandStates({ ToggleHearPlaybackWhenEditingCommand::id });
    });

    m_moduleRegister = commandsRegister()->moduleRegister(moduleName());
    IF_ASSERT_FAILED(m_moduleRegister) {
        return;
    }

    updateCommandStates();
}

void PlaybackCommandsState::deinit()
{
    commandsController()->isPlaySelectionAllowedChanged().disconnect(this);
    commandsController()->isPlayAllowedChanged().disconnect(this);
    commandsController()->isPlayingChanged().disconnect(this);
    commandsController()->loopEnabledChanged().disconnect(this);
    commandsController()->onlineSoundsChanged().disconnect(this);
    commandsController()->playNotesWhenEditingChanged().disconnect(this);
    commandsController()->isMetronomeEnabledChanged().disconnect(this);
    commandsController()->isMidiInputEnabledChanged().disconnect(this);
    commandsController()->midiUseWrittenPitchChanged().disconnect(this);
    commandsController()->isPlayRepeatsChanged().disconnect(this);
    commandsController()->isPlayChordSymbolsChanged().disconnect(this);
    commandsController()->isAutomaticallyPanEnabledChanged().disconnect(this);
    commandsController()->isCountInEnabledChanged().disconnect(this);
}

void PlaybackCommandsState::updateCommandStates(const std::vector<Command>& commands)
{
    IF_ASSERT_FAILED(m_moduleRegister) {
        return;
    }

    const auto& commandList = commands.empty() ? m_moduleRegister->commandList() : commands;

    for (const auto& command : commandList) {
        CommandState newState = commandState(command);
        if (m_commandStates[command] != newState) {
            m_commandStates[command] = newState;
            m_commandStateChanged.send(command, newState);
        }
    }
}

CommandState PlaybackCommandsState::commandState(const Command& command) const
{
    const muse::Ret isPlayAllowed = commandsController()->isPlayAllowed();
    if (!isPlayAllowed) {
        return CommandState(isPlayAllowed, false);
    }

    if (command == PlayCommand::id) {
        return CommandState(true, commandsController()->isPlaying());
    } else if (command == PlaySelectionCommand::id) {
        return CommandState(commandsController()->isPlaySelectionAllowed(), false);
    } else if (command == ToggleLoopCommand::id) {
        return CommandState(true, commandsController()->isLoopEnabled());
    } else if (command == ToggleMetronomeCommand::id) {
        return CommandState(true, commandsController()->isMetronomeEnabled());
    } else if (command == ToggleMidiCommand::id) {
        return CommandState(true, commandsController()->isMidiInputEnabled());
    } else if (command == MidiInputWrittenPitchCommand::id) {
        return CommandState(true, commandsController()->midiUseWrittenPitch());
    } else if (command == MidiInputSoundingPitchCommand::id) {
        return CommandState(true, !commandsController()->midiUseWrittenPitch());
    } else if (command == ToggleRepeatsCommand::id) {
        return CommandState(true, commandsController()->isPlayRepeatsEnabled());
    } else if (command == ToggleChordSymbolsCommand::id) {
        return CommandState(true, commandsController()->isPlayChordSymbolsEnabled());
    } else if (command == ToggleHearPlaybackWhenEditingCommand::id) {
        return CommandState(true, commandsController()->playNotesWhenEditing());
    } else if (command == TogglePanCommand::id) {
        return CommandState(true, commandsController()->isAutomaticallyPanEnabled());
    } else if (command == ToggleCountInCommand::id) {
        return CommandState(true, commandsController()->isCountInEnabled());
    } else if (command == ClearOnlineSoundsCacheCommand::id) {
        return CommandState(true, commandsController()->hasOnlineSounds());
    }

    return CommandState(true, false);
}

async::Channel<Command, CommandState> PlaybackCommandsState::commandStateChanged() const
{
    return m_commandStateChanged;
}
