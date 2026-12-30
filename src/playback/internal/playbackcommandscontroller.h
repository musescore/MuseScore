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
#include "global/async/asyncable.h"

#include "global/modularity/ioc.h"
#include "rcommand/commandable.h"
#include "rcommand/icommanddispatcher.h"
#include "rcommand/icommandsstate.h"
#include "interactive/iinteractive.h"
#include "project/iprojectsession.h"
#include "notation/inotationconfiguration.h"
#include "../iplaybackcontroller.h"
#include "../iplaybackconfiguration.h"
#include "../playbackcommands.h"

namespace mu::playback {
class PlaybackCommandsController : public IPlaybackCommandsController, public muse::Contextable, public muse::rcommand::Commandable,
    public muse::async::Asyncable
{
    muse::GlobalInject<IPlaybackConfiguration> configuration;
    muse::GlobalInject<notation::INotationConfiguration> notationConfiguration;
    muse::ContextInject<muse::rcommand::ICommandDispatcher> dispatcher = { this };
    muse::ContextInject<muse::rcommand::ICommandsState> commandsState = { this };
    muse::ContextInject<IPlaybackController> playbackController = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::ContextInject<project::IProjectSession> projectSession = { this };
public:
    PlaybackCommandsController(const muse::modularity::ContextPtr& ctx)
        : muse::Contextable(ctx) {}

    void init();

    muse::Ret isPlayAllowed() const override;
    muse::async::Notification isPlayAllowedChanged() const override;

    muse::Ret isPlaySelectionAllowed() const override;
    muse::async::Notification isPlaySelectionAllowedChanged() const override;

    bool isPlaying() const override;
    muse::async::Notification isPlayingChanged() const override;

    bool isLoopEnabled() const override;
    muse::async::Notification loopEnabledChanged() const override;

    bool isMetronomeEnabled() const override;
    muse::async::Notification isMetronomeEnabledChanged() const override;

    bool isMidiInputEnabled() const override;
    muse::async::Notification isMidiInputEnabledChanged() const override;

    bool midiUseWrittenPitch() const override;
    muse::async::Notification midiUseWrittenPitchChanged() const override;

    bool isPlayRepeatsEnabled() const override;
    muse::async::Notification isPlayRepeatsChanged() const override;

    bool isPlayChordSymbolsEnabled() const override;
    muse::async::Notification isPlayChordSymbolsChanged() const override;

    bool playNotesWhenEditing() const override;
    muse::async::Notification playNotesWhenEditingChanged() const override;

    bool isAutomaticallyPanEnabled() const override;
    muse::async::Notification isAutomaticallyPanEnabledChanged() const override;

    bool isCountInEnabled() const override;
    muse::async::Notification isCountInEnabledChanged() const override;

    bool hasOnlineSounds() const override;
    muse::async::Notification onlineSoundsChanged() const override;

private:

    muse::Ret togglePlay();
    muse::Ret play(const PlayCommand& command);
    muse::Ret pause(const PauseCommand& command);
    muse::Ret stop();
    muse::Ret rewind(const RewindCommand& command);
    muse::Ret toggleLoopPlayback();
    muse::Ret addLoop(const AddLoopCommand& command);
    muse::Ret toggleMetronome();
    muse::Ret toggleMidiInput();
    muse::Ret setMidiInputPitch(const SetMidiInputPitchCommand& command);
    muse::Ret togglePlayRepeats();
    muse::Ret togglePlayChordSymbols();
    muse::Ret toggleHearPlaybackWhenEditing();
    muse::Ret toggleAutomaticallyPan();
    muse::Ret toggleCountIn();
    muse::Ret showPlaybackSetup();
    muse::Ret reloadPlaybackCache();

    muse::Ret toggleMixerSection(const ToggleMixerSectionCommand& command);
    muse::Ret toggleAuxSend(const ToggleAuxSendCommand& command);
    muse::Ret toggleAuxChannel(const ToggleAuxChannelCommand& command);

    template<muse::rcommand::TypedCommand C>
    void registerCommand(muse::Ret (PlaybackCommandsController::*)());
    template<muse::rcommand::TypedCommand C>
    void registerCommand(muse::Ret (PlaybackCommandsController::*)(const C&));

    muse::async::Notification m_isPlayAllowedChanged;
    muse::async::Notification m_isPlaySelectionAllowedChanged;
    muse::async::Notification m_isPlayingChanged;
    muse::async::Notification m_loopEnabledChanged;
    muse::async::Notification m_midiUseWrittenPitchChanged;
};
}
