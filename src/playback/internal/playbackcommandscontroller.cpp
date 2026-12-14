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

#include "playbackcommandscontroller.h"

#include "audio/common/audiotypes.h"

#include "../playbackcommands.h"

using namespace muse;
using namespace muse::rcommand;
using namespace muse::audio;
using namespace mu::playback;

void PlaybackCommandsController::init()
{
    registerCommand<TogglePlayCommand>(&IPlaybackController::togglePlay);
    registerCommand<PlayCommand>(&PlaybackCommandsController::play);
    registerCommand<PauseCommand>(&PlaybackCommandsController::pause);
    registerCommand<StopCommand>(&IPlaybackController::stop);
    registerCommand<RewindCommand>(&PlaybackCommandsController::rewind);
    registerCommand<ToggleLoopCommand>(&IPlaybackController::toggleLoopPlayback);
    registerCommand<AddLoopCommand>(&PlaybackCommandsController::addLoop);
    registerCommand<ToggleMetronomeCommand>(&IPlaybackController::toggleMetronome);
    registerCommand<ToggleMidiCommand>(&IPlaybackController::toggleMidiInput);
    registerCommand<SetMidiInputPitchCommand>(&PlaybackCommandsController::setMidiInputPitch);
    registerCommand<ToggleRepeatsCommand>(&IPlaybackController::togglePlayRepeats);
    registerCommand<ToggleChordSymbolsCommand>(&IPlaybackController::togglePlayChordSymbols);
    registerCommand<ToggleHearPlaybackWhenEditingCommand>(&IPlaybackController::toggleHearPlaybackWhenEditing);
    registerCommand<TogglePanCommand>(&IPlaybackController::toggleAutomaticallyPan);
    registerCommand<ToggleCountInCommand>(&IPlaybackController::toggleCountIn);
    registerCommand<OpenPlaybackSetupCommand>(&PlaybackCommandsController::showPlaybackSetup);
    registerCommand<ReloadPlaybackCacheCommand>(&IPlaybackController::reloadPlaybackCache);

    registerCommand<ToggleMixerSectionCommand>(&PlaybackCommandsController::toggleMixerSection);
    registerCommand<ToggleAuxSendCommand>(&PlaybackCommandsController::toggleAuxSend);
    registerCommand<ToggleAuxChannelCommand>(&PlaybackCommandsController::toggleAuxChannel);
}

muse::Ret PlaybackCommandsController::play(const PlayCommand& command)
{
    if (command.selection) {
        if (!commandsState()->commandState(PlaySelectionCommand::id).enabled) {
            return make_ret(Ret::Code::NotSupported);
        }

        return playbackController()->playFromSelection(false);
    }

    return playbackController()->play(false);
}

muse::Ret PlaybackCommandsController::pause(const PauseCommand& command)
{
    return playbackController()->pause(command.select);
}

muse::Ret PlaybackCommandsController::rewind(const RewindCommand& command)
{
    return playbackController()->rewind(secs_t(command.position));
}

muse::Ret PlaybackCommandsController::addLoop(const AddLoopCommand& command)
{
    if (command.type == LoopBoundaryType::Unknown) {
        return make_ret(Ret::Code::BadArgs);
    }

    return playbackController()->addLoopBoundary(command.type);
}

muse::Ret PlaybackCommandsController::setMidiInputPitch(const SetMidiInputPitchCommand& command)
{
    bool useWrittenPitch = command.pitch == MidiInputPitch::Written;
    return playbackController()->setMidiUseWrittenPitch(useWrittenPitch);
}

muse::Ret PlaybackCommandsController::showPlaybackSetup()
{
    interactive()->open("musescore://playback/soundprofiles");
    return make_ok();
}

muse::Ret PlaybackCommandsController::toggleMixerSection(const ToggleMixerSectionCommand& command)
{
    if (command.section == MixerSectionType::Unknown) {
        return make_ret(Ret::Code::BadArgs);
    }

    bool visible = configuration()->isMixerSectionVisible(command.section);
    configuration()->setMixerSectionVisible(command.section, !visible);
    return make_ok();
}

muse::Ret PlaybackCommandsController::toggleAuxSend(const ToggleAuxSendCommand& command)
{
    aux_channel_idx_t auxSendIndex = static_cast<aux_channel_idx_t>(command.auxSendIndex);
    bool visible = configuration()->isAuxSendVisible(auxSendIndex);
    configuration()->setAuxSendVisible(auxSendIndex, !visible);
    return make_ok();
}

muse::Ret PlaybackCommandsController::toggleAuxChannel(const ToggleAuxChannelCommand& command)
{
    aux_channel_idx_t auxChannelIndex = static_cast<aux_channel_idx_t>(command.auxChannelIndex);
    bool visible = configuration()->isAuxChannelVisible(auxChannelIndex);
    configuration()->setAuxChannelVisible(auxChannelIndex, !visible);
    return make_ok();
}

template<muse::rcommand::TypedCommand C>
void PlaybackCommandsController::registerCommand(muse::Ret (IPlaybackController::* handler)())
{
    dispatcher()->onRequest<C>(this, [this, handler](const C&) {
        if (!commandsState()->commandState(C::id).enabled) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        return (playbackController().get()->*handler)();
    });
}

template<muse::rcommand::TypedCommand C>
void PlaybackCommandsController::registerCommand(muse::Ret (PlaybackCommandsController::* handler)())
{
    dispatcher()->onRequest<C>(this, [this, handler](const C&) {
        if (!commandsState()->commandState(C::id).enabled) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        return (this->*handler)();
    });
}

template<muse::rcommand::TypedCommand C>
void PlaybackCommandsController::registerCommand(muse::Ret (PlaybackCommandsController::* handler)(const C&))
{
    dispatcher()->onRequest<C>(this, [this, handler](const C& command) {
        if (!commandsState()->commandState(C::id).enabled) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        return (this->*handler)(command);
    });
}
