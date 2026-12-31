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

#include "playbackcommandsregister.h"

#include "../playbackcommands.h"

using namespace muse;
using namespace muse::rcommand;
using namespace mu::playback;

static const std::vector<CommandInfo>& s_commandInfos()
{
    static const std::vector<CommandInfo> infos = {
        makeCommandInfo<TogglePlayCommand>(),
        makeCommandInfo<PlayCommand>(),
        makeCommandInfo<PlaySelectionCommand>(),
        makeCommandInfo<PauseCommand>(),
        makeCommandInfo<PauseAndSelectCommand>(),
        makeCommandInfo<ScrubCommand>(),
        makeCommandInfo<StopCommand>(),
        makeCommandInfo<RewindCommand>(),
        makeCommandInfo<ToggleLoopCommand>(),
        makeCommandInfo<AddLoopCommand>(),
        makeCommandInfo<LoopInCommand>(),
        makeCommandInfo<LoopOutCommand>(),
        makeCommandInfo<ToggleMetronomeCommand>(),
        makeCommandInfo<OpenPlaybackSetupCommand>(),
        makeCommandInfo<ToggleMidiCommand>(),
        makeCommandInfo<SetMidiInputPitchCommand>(),
        makeCommandInfo<MidiInputWrittenPitchCommand>(),
        makeCommandInfo<MidiInputSoundingPitchCommand>(),
        makeCommandInfo<ToggleRepeatsCommand>(),
        makeCommandInfo<ToggleChordSymbolsCommand>(),
        makeCommandInfo<ToggleHearPlaybackWhenEditingCommand>(),
        makeCommandInfo<TogglePanCommand>(),
        makeCommandInfo<ToggleCountInCommand>(),
        makeCommandInfo<ClearOnlineSoundsCacheCommand>(),
        makeCommandInfo<ProcessOnlineSoundsCommand>(),
        makeCommandInfo<ReloadPlaybackCacheCommand>(),
        makeCommandInfo<ToggleMixerSectionCommand>(),
        makeCommandInfo<ToggleAuxSendCommand>(),
        makeCommandInfo<ToggleAuxChannelCommand>(),
    };
    return infos;
}

std::string PlaybackCommandsRegister::moduleName() const
{
    return "playback";
}

const std::vector<muse::rcommand::Command>& PlaybackCommandsRegister::commandList() const
{
    static std::vector<muse::rcommand::Command> commands;
    if (commands.empty()) {
        commands.reserve(s_commandInfos().size());
        for (const auto& info : s_commandInfos()) {
            commands.push_back(info.command);
        }
    }
    return commands;
}

const std::vector<CommandInfo>& PlaybackCommandsRegister::commandInfoList() const
{
    return s_commandInfos();
}
