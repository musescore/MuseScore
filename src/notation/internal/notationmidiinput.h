/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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

#include <memory>
#include <vector>
#include <unordered_map>
#include <QElapsedTimer>

#include "midi/midievent.h"

#include "async/asyncable.h"
#include "engraving/editing/midirecorder.h"
#include "global/timer.h"

#include "modularity/ioc.h"
#include "playback/iplaybackcontroller.h"
#include "inotationconfiguration.h"
#include "rcommand/icommanddispatcher.h"
#include "audio/engine/internal/iaudioengine.h"

#include "../inotationmidiinput.h"
#include "igetscore.h"
#include "inotationinteraction.h"
#include "inotationundostack.h"

namespace mu::engraving {
class Note;
class Score;
}

namespace mu::notation {
class NotationMidiInput : public INotationMidiInput, public muse::Contextable, public muse::async::Asyncable
{
    muse::GlobalInject<INotationConfiguration> configuration;
    muse::ContextInject<playback::IPlaybackController> playbackController = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandsDispatcher = { this };
    muse::GlobalInject<muse::audio::engine::IAudioEngine> audioEngine;
public:
    NotationMidiInput(IGetScore* getScore, INotationInteractionPtr notationInteraction, INotationUndoStackPtr undoStack,
                      const muse::modularity::ContextPtr& iocCtx);

    void onMidiEventReceived(const muse::midi::Event& event) override;
    muse::async::Channel<std::vector<const Note*> > notesReceived() const override;

    void onRealtimeAdvance() override;

    muse::async::Channel<MidiQuantizeDialogRequest> quantizeDialogRequested() const override { return m_quantizeDialogChannel; }
    void applyQuantizationResult(const QString& jsonOptions) override;
    void cancelQuantization() override;

    void armRecording() override;
    void stopRecording() override;
    bool isRecording() const override { return m_recordState == RecordingModeState::Recording; }
    bool isRecordingArmed() const override { return m_recordState == RecordingModeState::Armed; }

private:
    mu::engraving::Score* score() const;

    void doProcessEvents();

    void startNoteInputIfNeed();

    void addNoteEventsToInputState();
    Note* addNoteToScore(const muse::midi::Event& e);
    Note* makePreviewNote(const muse::midi::Event& e);

    using ControllerEventMap = std::map<muse::midi::Event::Opcode, muse::midi::Event>;
    void triggerControllers(const ControllerEventMap& events);
    void releasePlayingNotes(const std::vector<int>& pitches);

    void enableMetronome();
    void disableMetronome();

    using TimerPtr = std::unique_ptr<muse::Timer>;
    void startTimer(TimerPtr& timer, int intervalMs, std::function<void()> callback, bool singleShot);

    bool isRealtimeTimerActive() const;
    void runRealtime();
    void stopRealtime();

    void doRealtimeAdvance();
    void doExtendCurrentNote();

    NoteInputMethod noteInputMethod() const;
    bool isRealtime() const;
    bool isRealtimeAuto() const;
    bool isRealtimeManual() const;
    bool isInputByDuration() const;

    bool isNoteInputMode() const;

    IGetScore* m_getScore = nullptr;
    INotationInteractionPtr m_notationInteraction;
    INotationUndoStackPtr m_undoStack;
    muse::async::Channel<std::vector<const Note*> > m_notesReceivedChannel;
    muse::async::Channel<MidiQuantizeDialogRequest> m_quantizeDialogChannel;

    std::unique_ptr<muse::Timer> m_processTimer;
    std::vector<muse::midi::Event> m_eventsQueue;

    std::vector<int> m_activeMidiPitches; // pitches of MIDI keys currently being held down

    std::unique_ptr<muse::Timer> m_realtimeTimer;
    std::unique_ptr<muse::Timer> m_extendNoteTimer; // single shot
    std::unique_ptr<muse::Timer> m_realtimeAdvanceTimer; // single shot
    std::unique_ptr<muse::Timer> m_disableMetronomeTimer; // single shot
    bool m_allowRealtimeRests = false;

    bool m_shouldDisableMetronome = false;
    bool m_holdingNotesInInputByDuration = false;

    struct PlayingNote {
        bool isPreview = false;
        Note* note = nullptr;
    };

    std::map<int, PlayingNote> m_playingNotes;

    int m_pendingMeasureTicks = 1920;
    bool m_shouldDisableCountIn = false;

    enum class RecordingModeState {
        Inactive, Armed, Recording
    };
    RecordingModeState m_recordState = RecordingModeState::Inactive;
    std::vector<mu::engraving::RecordedNote> m_recordedNotes;
    struct ActiveMidiRecordNote {
        int velocity = 80;
        int startTick = 0;
    };
    std::unordered_map<int, ActiveMidiRecordNote> m_recordingActiveNotes;
    int m_recordingStartTick = 0;
    int m_lastPlaybackTick = 0;
    mu::engraving::staff_idx_t m_recordingStaffIdx = 0;
    double m_lastPlaybackSecs = 0.0;
    double m_recordBasePlaybackSecs = 0.0;
    QElapsedTimer m_recordElapsedTimer;

    muse::async::Notification m_recordingStateChanged;
    muse::async::Channel<QVariantMap> m_quantizeRequested;
};
}
