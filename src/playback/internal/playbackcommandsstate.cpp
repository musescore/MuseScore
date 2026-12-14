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

#include "notation/inotation.h"
#include "notation/inotationinteraction.h"

#include "../playbackcommands.h"

using namespace muse;
using namespace muse::rcommand;
using namespace mu::playback;
using namespace mu::notation;

static const muse::Uri PROJECT_PAGE_URI("musescore://notation");

std::string PlaybackCommandsState::moduleName() const
{
    return "playback";
}

void PlaybackCommandsState::init()
{
    projectSession()->projectChanged().onNotify(this, [this]() {
        updateCommandStates();
    });

    projectSession()->currentNotationChanged().onNotify(this, [this]() {
        const INotationPtr currNotation = projectSession()->currentNotation();
        if (!currNotation) {
            return;
        }

        const INotationInteractionPtr interaction = currNotation->interaction();
        interaction->selectionChanged().onNotify(this, [this]() {
            updateCommandStates({ PlaySelectionCommand::id });
        }, Asyncable::Mode::SetReplace);

        interaction->isEditingElementChanged().onNotify(this, [this]() {
            updateCommandStates({ PlaySelectionCommand::id });
        }, Asyncable::Mode::SetReplace);
    });

    if (interactive()) {
        interactive()->opened().onReceive(this, [this](const muse::Uri&) {
            updateCommandStates();
        });
    }

    playbackController()->isPlayAllowedChanged().onReceive(this, [this](bool) {
        updateCommandStates();
    });

    playbackController()->isPlayingChanged().onReceive(this, [this](bool) {
        updateCommandStates();
    });

    playbackController()->loopEnabledChanged().onReceive(this, [this](bool) {
        updateCommandStates({ ToggleLoopCommand::id });
    });

    playbackController()->onlineSoundsChanged().onNotify(this, [this]() {
        updateCommandStates({ ClearOnlineSoundsCacheCommand::id });
    });

    notationConfiguration()->isMetronomeEnabledChanged().onNotify(this, [this]() {
        updateCommandStates({ ToggleMetronomeCommand::id });
    });

    notationConfiguration()->isMidiInputEnabledChanged().onNotify(this, [this]() {
        updateCommandStates({ ToggleMidiCommand::id });
    });

    notationConfiguration()->midiUseWrittenPitch().ch.onReceive(this, [this](bool) {
        updateCommandStates({ MidiInputWrittenPitchCommand::id, MidiInputSoundingPitchCommand::id });
    });

    notationConfiguration()->isPlayRepeatsChanged().onNotify(this, [this]() {
        updateCommandStates({ ToggleRepeatsCommand::id });
    });

    notationConfiguration()->isPlayChordSymbolsChanged().onNotify(this, [this]() {
        updateCommandStates({ ToggleChordSymbolsCommand::id });
    });

    notationConfiguration()->isAutomaticallyPanEnabledChanged().onNotify(this, [this]() {
        updateCommandStates({ TogglePanCommand::id });
    });

    notationConfiguration()->isCountInEnabledChanged().onNotify(this, [this]() {
        updateCommandStates({ ToggleCountInCommand::id });
    });

    playbackConfiguration()->playNotesWhenEditingChanged().onNotify(this, [this]() {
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
    projectSession()->projectChanged().disconnect(this);
    projectSession()->currentNotationChanged().disconnect(this);
    if (interactive()) {
        interactive()->opened().disconnect(this);
    }
    playbackController()->isPlayAllowedChanged().disconnect(this);
    playbackController()->isPlayingChanged().disconnect(this);
    playbackController()->loopEnabledChanged().disconnect(this);
    playbackController()->onlineSoundsChanged().disconnect(this);
    playbackConfiguration()->playNotesWhenEditingChanged().disconnect(this);
    notationConfiguration()->isMetronomeEnabledChanged().disconnect(this);
    notationConfiguration()->isMidiInputEnabledChanged().disconnect(this);
    notationConfiguration()->midiUseWrittenPitch().ch.disconnect(this);
    notationConfiguration()->isPlayRepeatsChanged().disconnect(this);
    notationConfiguration()->isPlayChordSymbolsChanged().disconnect(this);
    notationConfiguration()->isAutomaticallyPanEnabledChanged().disconnect(this);
    notationConfiguration()->isCountInEnabledChanged().disconnect(this);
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
    if (!isProjectOpened()) {
        return CommandState(false, false);
    }

    if (!playbackController()->isPlayAllowed()) {
        return CommandState(false, false);
    }

    if (command == PlayCommand::id) {
        return CommandState(true, playbackController()->isPlaying());
    } else if (command == PlaySelectionCommand::id) {
        const INotationPtr currNotation = projectSession()->currentNotation();
        const INotationInteractionPtr interaction = currNotation ? currNotation->interaction() : nullptr;
        bool enabled = interaction && !interaction->isEditingElement();
        return CommandState(enabled, false);
    } else if (command == ToggleLoopCommand::id) {
        return CommandState(true, playbackController()->isLoopEnabled());
    } else if (command == ToggleMetronomeCommand::id) {
        return CommandState(true, notationConfiguration()->isMetronomeEnabled());
    } else if (command == ToggleMidiCommand::id) {
        return CommandState(true, notationConfiguration()->isMidiInputEnabled());
    } else if (command == MidiInputWrittenPitchCommand::id) {
        return CommandState(true, notationConfiguration()->midiUseWrittenPitch().val);
    } else if (command == MidiInputSoundingPitchCommand::id) {
        return CommandState(true, !notationConfiguration()->midiUseWrittenPitch().val);
    } else if (command == ToggleRepeatsCommand::id) {
        return CommandState(true, notationConfiguration()->isPlayRepeatsEnabled());
    } else if (command == ToggleChordSymbolsCommand::id) {
        return CommandState(true, notationConfiguration()->isPlayChordSymbolsEnabled());
    } else if (command == ToggleHearPlaybackWhenEditingCommand::id) {
        return CommandState(true, playbackConfiguration()->playNotesWhenEditing());
    } else if (command == TogglePanCommand::id) {
        return CommandState(true, notationConfiguration()->isAutomaticallyPanEnabled());
    } else if (command == ToggleCountInCommand::id) {
        return CommandState(true, notationConfiguration()->isCountInEnabled());
    } else if (command == ClearOnlineSoundsCacheCommand::id) {
        return CommandState(true, !playbackController()->onlineSounds().empty());
    }

    return CommandState(true, false);
}

async::Channel<Command, CommandState> PlaybackCommandsState::commandStateChanged() const
{
    return m_commandStateChanged;
}

bool PlaybackCommandsState::isProjectOpened() const
{
    if (!projectSession()->project()) {
        return false;
    }

    return true;
}
