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
#include "notation/inotation.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"

#include "../playbackcommands.h"
#include "../playbackret.h"

using namespace muse;
using namespace muse::rcommand;
using namespace muse::audio;
using namespace mu::notation;
using namespace mu::playback;

void PlaybackCommandsController::init()
{
    registerCommand<TogglePlayCommand>(&IPlaybackController::togglePlay);
    registerCommand<PlayCommand>(&PlaybackCommandsController::play);
    registerCommand<PauseCommand>(&PlaybackCommandsController::pause);
    registerCommand<ScrubCommand>(&IPlaybackController::startScrub);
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

    projectSession()->projectChanged().onNotify(this, [this]() {
        m_isPlayAllowedChanged.notify();
    });

    playbackController()->isPlayAllowedChanged().onReceive(this, [this](const muse::RetCode&) {
        m_isPlayAllowedChanged.notify();
    });

    playbackController()->isPlayingChanged().onReceive(this, [this](bool) {
        m_isPlayingChanged.notify();
    });

    playbackController()->loopEnabledChanged().onReceive(this, [this](bool) {
        m_loopEnabledChanged.notify();
    });

    notationConfiguration()->midiUseWrittenPitch().ch.onReceive(this, [this](bool) {
        m_midiUseWrittenPitchChanged.notify();
    });

    projectSession()->currentNotationChanged().onNotify(this, [this]() {
        const INotationPtr currNotation = projectSession()->currentNotation();
        if (!currNotation) {
            return;
        }

        const INotationInteractionPtr interaction = currNotation->interaction();
        interaction->selectionChanged().onNotify(this, [this]() {
            m_isPlaySelectionAllowedChanged.notify();
        }, Asyncable::Mode::SetReplace);

        interaction->isEditingElementChanged().onNotify(this, [this]() {
            m_isPlaySelectionAllowedChanged.notify();
        }, Asyncable::Mode::SetReplace);
    });
}

muse::Ret PlaybackCommandsController::isPlayAllowed() const
{
    if (!projectSession()->project()) {
        return Ret(NotProjectOpenedCode, "Project is not opened");
    }

    const muse::RetCode code = playbackController()->isPlayAllowed();
    if (code == NotInitedCode) {
        return Ret(code, "Not initialized, try again later");
    }

    if (code == NotProjectOpenedCode) {
        return Ret(code, "Project is not opened");
    }

    if (code == ProjectIsEmptyCode) {
        return Ret(code, "Project is empty");
    }

    if (code == ProjectIsNotLoadedCode) {
        return Ret(code, "Project is not loaded, try again later");
    }

    return code;
}

muse::async::Notification PlaybackCommandsController::isPlayAllowedChanged() const
{
    return m_isPlayAllowedChanged;
}

muse::Ret PlaybackCommandsController::isPlaySelectionAllowed() const
{
    const INotationPtr currNotation = projectSession()->currentNotation();
    const INotationInteractionPtr interaction = currNotation ? currNotation->interaction() : nullptr;
    if (!interaction) {
        return Ret(NotProjectOpenedCode, "Project is not opened");
    }

    if (interaction->isEditingElement()) {
        return Ret(EditingElementCode, "Finish editing the element first");
    }

    const INotationSelectionPtr selection = interaction->selection();
    if (!selection || selection->isNone()) {
        return Ret(NoSelectionCode, "Nothing is selected");
    }

    return muse::OkCode;
}

muse::async::Notification PlaybackCommandsController::isPlaySelectionAllowedChanged() const
{
    return m_isPlaySelectionAllowedChanged;
}

bool PlaybackCommandsController::isPlaying() const
{
    return playbackController()->isPlaying();
}

muse::async::Notification PlaybackCommandsController::isPlayingChanged() const
{
    return m_isPlayingChanged;
}

bool PlaybackCommandsController::isLoopEnabled() const
{
    return playbackController()->isLoopEnabled();
}

muse::async::Notification PlaybackCommandsController::loopEnabledChanged() const
{
    return m_loopEnabledChanged;
}

bool PlaybackCommandsController::isMetronomeEnabled() const
{
    return notationConfiguration()->isMetronomeEnabled();
}

muse::async::Notification PlaybackCommandsController::isMetronomeEnabledChanged() const
{
    return notationConfiguration()->isMetronomeEnabledChanged();
}

bool PlaybackCommandsController::isMidiInputEnabled() const
{
    return notationConfiguration()->isMidiInputEnabled();
}

muse::async::Notification PlaybackCommandsController::isMidiInputEnabledChanged() const
{
    return notationConfiguration()->isMidiInputEnabledChanged();
}

bool PlaybackCommandsController::midiUseWrittenPitch() const
{
    return notationConfiguration()->midiUseWrittenPitch().val;
}

muse::async::Notification PlaybackCommandsController::midiUseWrittenPitchChanged() const
{
    return m_midiUseWrittenPitchChanged;
}

bool PlaybackCommandsController::isPlayRepeatsEnabled() const
{
    return notationConfiguration()->isPlayRepeatsEnabled();
}

muse::async::Notification PlaybackCommandsController::isPlayRepeatsChanged() const
{
    return notationConfiguration()->isPlayRepeatsChanged();
}

bool PlaybackCommandsController::isPlayChordSymbolsEnabled() const
{
    return notationConfiguration()->isPlayChordSymbolsEnabled();
}

muse::async::Notification PlaybackCommandsController::isPlayChordSymbolsChanged() const
{
    return notationConfiguration()->isPlayChordSymbolsChanged();
}

bool PlaybackCommandsController::playNotesWhenEditing() const
{
    return configuration()->playNotesWhenEditing();
}

muse::async::Notification PlaybackCommandsController::playNotesWhenEditingChanged() const
{
    return configuration()->playNotesWhenEditingChanged();
}

bool PlaybackCommandsController::isAutomaticallyPanEnabled() const
{
    return notationConfiguration()->isAutomaticallyPanEnabled();
}

muse::async::Notification PlaybackCommandsController::isAutomaticallyPanEnabledChanged() const
{
    return notationConfiguration()->isAutomaticallyPanEnabledChanged();
}

bool PlaybackCommandsController::isCountInEnabled() const
{
    return notationConfiguration()->isCountInEnabled();
}

muse::async::Notification PlaybackCommandsController::isCountInEnabledChanged() const
{
    return notationConfiguration()->isCountInEnabledChanged();
}

bool PlaybackCommandsController::hasOnlineSounds() const
{
    return !playbackController()->onlineSounds().empty();
}

muse::async::Notification PlaybackCommandsController::onlineSoundsChanged() const
{
    return playbackController()->onlineSoundsChanged();
}

muse::Ret PlaybackCommandsController::play(const PlayCommand& command)
{
    if (command.selection) {
        if (!commandsState()->commandState(PlaySelectionCommand::id).ret) {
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
    dispatcher()->onRequest<C>(this, [this, handler]() {
        if (!commandsState()->commandState(C::id).ret) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        return (playbackController().get()->*handler)();
    });
}

template<muse::rcommand::TypedCommand C>
void PlaybackCommandsController::registerCommand(muse::Ret (PlaybackCommandsController::* handler)())
{
    dispatcher()->onRequest<C>(this, [this, handler]() {
        if (!commandsState()->commandState(C::id).ret) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        return (this->*handler)();
    });
}

template<muse::rcommand::TypedCommand C>
void PlaybackCommandsController::registerCommand(muse::Ret (PlaybackCommandsController::* handler)(const C&))
{
    dispatcher()->onRequest<C>(this, [this, handler](const C& command) {
        if (!commandsState()->commandState(C::id).ret) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        return (this->*handler)(command);
    });
}
