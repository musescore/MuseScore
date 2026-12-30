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

#include <map>

#include "audio/common/audiotypes.h"
#include "notation/inotation.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"

#include "../playbackcommands.h"
#include "../playbackret.h"

#include "log.h"

using namespace muse;
using namespace muse::rcommand;
using namespace muse::audio;
using namespace mu::notation;
using namespace mu::playback;

static Ret retFromCode(const RetCode& code)
{
    //! NOTE These are texts for an API/MCP and should not be translated.
    //! If any text needs to be displayed in the GUI,
    //! it must be created within the GUI layers based on the code.

    static const std::map<RetCode, std::string> RET_API_TEXTS = {
        { NotInitedCode, "Not initialized, try again later" },
        { NotProjectOpenedCode, "No project is open; open a project first" },
        { ProjectIsEmptyCode, "The project is empty; add some notes first" },
        { ProjectIsNotLoadedCode, "The project is loading; try again later." },
        { EditingElementCode, "Finish editing the element first" },
        { NoSelectionCode, "Nothing is selected" },
        { NotSupportedCode, "Not supported; try something else" },
        { InternalErrorCode, "Internal error" },
        { BadArgsCode, "Invalid arguments; check the arguments and try again" },
    };

    if (code) {
        return make_ok();
    }

    auto it = RET_API_TEXTS.find(code);
    if (it != RET_API_TEXTS.end()) {
        return Ret(code, it->second);
    }

    LOGW() << "Unknown error code: " << code;
    return Ret(code, "An unexpected error occurred");
}

void PlaybackCommandsController::init()
{
    using Controller = PlaybackCommandsController;

    registerCommand<TogglePlayCommand>(&Controller::togglePlay);
    registerCommand<PlayCommand>(&Controller::play);
    registerCommand<PauseCommand>(&Controller::pause);
    registerCommand<StopCommand>(&Controller::stop);
    registerCommand<RewindCommand>(&Controller::rewind);
    registerCommand<ToggleLoopCommand>(&Controller::toggleLoopPlayback);
    registerCommand<AddLoopCommand>(&Controller::addLoop);
    registerCommand<ToggleMetronomeCommand>(&Controller::toggleMetronome);
    registerCommand<ToggleMidiCommand>(&Controller::toggleMidiInput);
    registerCommand<SetMidiInputPitchCommand>(&Controller::setMidiInputPitch);
    registerCommand<ToggleRepeatsCommand>(&Controller::togglePlayRepeats);
    registerCommand<ToggleChordSymbolsCommand>(&Controller::togglePlayChordSymbols);
    registerCommand<ToggleHearPlaybackWhenEditingCommand>(&Controller::toggleHearPlaybackWhenEditing);
    registerCommand<TogglePanCommand>(&Controller::toggleAutomaticallyPan);
    registerCommand<ToggleCountInCommand>(&Controller::toggleCountIn);
    registerCommand<OpenPlaybackSetupCommand>(&Controller::showPlaybackSetup);
    registerCommand<ReloadPlaybackCacheCommand>(&Controller::reloadPlaybackCache);

    registerCommand<ToggleMixerSectionCommand>(&Controller::toggleMixerSection);
    registerCommand<ToggleAuxSendCommand>(&Controller::toggleAuxSend);
    registerCommand<ToggleAuxChannelCommand>(&Controller::toggleAuxChannel);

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
        return retFromCode(NotProjectOpenedCode);
    }

    return retFromCode(playbackController()->isPlayAllowed());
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
        return retFromCode(NotProjectOpenedCode);
    }

    if (interaction->isEditingElement()) {
        return retFromCode(EditingElementCode);
    }

    const INotationSelectionPtr selection = interaction->selection();
    if (!selection || selection->isNone()) {
        return retFromCode(NoSelectionCode);
    }

    return retFromCode(SuccessCode);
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

muse::Ret PlaybackCommandsController::togglePlay()
{
    return retFromCode(playbackController()->togglePlay());
}

muse::Ret PlaybackCommandsController::play(const PlayCommand& command)
{
    if (command.selection) {
        muse::Ret ret = isPlaySelectionAllowed();
        if (!ret) {
            return ret;
        }

        return retFromCode(playbackController()->playFromSelection(false));
    }

    return retFromCode(playbackController()->play(false));
}

muse::Ret PlaybackCommandsController::pause(const PauseCommand& command)
{
    return retFromCode(playbackController()->pause(command.select));
}

muse::Ret PlaybackCommandsController::stop()
{
    return retFromCode(playbackController()->stop());
}

muse::Ret PlaybackCommandsController::rewind(const RewindCommand& command)
{
    return retFromCode(playbackController()->rewind(secs_t(command.position)));
}

muse::Ret PlaybackCommandsController::toggleLoopPlayback()
{
    return retFromCode(playbackController()->toggleLoopPlayback());
}

muse::Ret PlaybackCommandsController::addLoop(const AddLoopCommand& command)
{
    if (command.type == LoopBoundaryType::Unknown) {
        return retFromCode(BadArgsCode);
    }

    return retFromCode(playbackController()->addLoopBoundary(command.type));
}

muse::Ret PlaybackCommandsController::toggleMetronome()
{
    return retFromCode(playbackController()->toggleMetronome());
}

muse::Ret PlaybackCommandsController::toggleMidiInput()
{
    return retFromCode(playbackController()->toggleMidiInput());
}

muse::Ret PlaybackCommandsController::setMidiInputPitch(const SetMidiInputPitchCommand& command)
{
    bool useWrittenPitch = command.pitch == MidiInputPitch::Written;
    return retFromCode(playbackController()->setMidiUseWrittenPitch(useWrittenPitch));
}

muse::Ret PlaybackCommandsController::togglePlayRepeats()
{
    return retFromCode(playbackController()->togglePlayRepeats());
}

muse::Ret PlaybackCommandsController::togglePlayChordSymbols()
{
    return retFromCode(playbackController()->togglePlayChordSymbols());
}

muse::Ret PlaybackCommandsController::toggleHearPlaybackWhenEditing()
{
    return retFromCode(playbackController()->toggleHearPlaybackWhenEditing());
}

muse::Ret PlaybackCommandsController::toggleAutomaticallyPan()
{
    return retFromCode(playbackController()->toggleAutomaticallyPan());
}

muse::Ret PlaybackCommandsController::toggleCountIn()
{
    return retFromCode(playbackController()->toggleCountIn());
}

muse::Ret PlaybackCommandsController::showPlaybackSetup()
{
    interactive()->open("musescore://playback/soundprofiles");
    return retFromCode(SuccessCode);
}

muse::Ret PlaybackCommandsController::reloadPlaybackCache()
{
    return retFromCode(playbackController()->reloadPlaybackCache());
}

muse::Ret PlaybackCommandsController::toggleMixerSection(const ToggleMixerSectionCommand& command)
{
    if (command.section == MixerSectionType::Unknown) {
        return retFromCode(BadArgsCode);
    }

    bool visible = configuration()->isMixerSectionVisible(command.section);
    configuration()->setMixerSectionVisible(command.section, !visible);
    return retFromCode(SuccessCode);
}

muse::Ret PlaybackCommandsController::toggleAuxSend(const ToggleAuxSendCommand& command)
{
    aux_channel_idx_t auxSendIndex = static_cast<aux_channel_idx_t>(command.auxSendIndex);
    bool visible = configuration()->isAuxSendVisible(auxSendIndex);
    configuration()->setAuxSendVisible(auxSendIndex, !visible);
    return retFromCode(SuccessCode);
}

muse::Ret PlaybackCommandsController::toggleAuxChannel(const ToggleAuxChannelCommand& command)
{
    aux_channel_idx_t auxChannelIndex = static_cast<aux_channel_idx_t>(command.auxChannelIndex);
    bool visible = configuration()->isAuxChannelVisible(auxChannelIndex);
    configuration()->setAuxChannelVisible(auxChannelIndex, !visible);
    return retFromCode(SuccessCode);
}

template<muse::rcommand::TypedCommand C>
void PlaybackCommandsController::registerCommand(muse::Ret (PlaybackCommandsController::* handler)())
{
    dispatcher()->onRequest<C>(this, [this, handler]() {
        return (this->*handler)();
    });
}

template<muse::rcommand::TypedCommand C>
void PlaybackCommandsController::registerCommand(muse::Ret (PlaybackCommandsController::* handler)(const C&))
{
    dispatcher()->onRequest<C>(this, [this, handler](const C& command) {
        return (this->*handler)(command);
    });
}
