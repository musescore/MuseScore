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

#include "iplaybackcommandscontroller.h"

#include "global/types/ret.h"

#include "global/modularity/ioc.h"
#include "rcommand/commandable.h"
#include "rcommand/icommanddispatcher.h"
#include "rcommand/icommandsstate.h"
#include "interactive/iinteractive.h"
#include "../iplaybackcontroller.h"
#include "../iplaybackconfiguration.h"
#include "../playbackcommands.h"

namespace mu::playback {
class PlaybackCommandsController : public IPlaybackCommandsController, public muse::Contextable, public muse::rcommand::Commandable
{
    muse::GlobalInject<IPlaybackConfiguration> configuration;
    muse::ContextInject<muse::rcommand::ICommandDispatcher> dispatcher = { this };
    muse::ContextInject<muse::rcommand::ICommandsState> commandsState = { this };
    muse::ContextInject<IPlaybackController> playbackController = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };
public:
    PlaybackCommandsController(const muse::modularity::ContextPtr& ctx)
        : muse::Contextable(ctx) {}

    void init();

private:

    muse::Ret play(const PlayCommand& command);
    muse::Ret pause(const PauseCommand& command);
    muse::Ret rewind(const RewindCommand& command);
    muse::Ret addLoop(const AddLoopCommand& command);
    muse::Ret setMidiInputPitch(const SetMidiInputPitchCommand& command);
    muse::Ret showPlaybackSetup();

    muse::Ret toggleMixerSection(const ToggleMixerSectionCommand& command);
    muse::Ret toggleAuxSend(const ToggleAuxSendCommand& command);
    muse::Ret toggleAuxChannel(const ToggleAuxChannelCommand& command);

    template<muse::rcommand::TypedCommand C>
    void registerCommand(muse::Ret (IPlaybackController::*)());

    template<muse::rcommand::TypedCommand C>
    void registerCommand(muse::Ret (PlaybackCommandsController::*)());
    template<muse::rcommand::TypedCommand C>
    void registerCommand(muse::Ret (PlaybackCommandsController::*)(const C&));
};
}
