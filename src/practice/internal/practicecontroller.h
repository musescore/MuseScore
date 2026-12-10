/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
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

#include <chrono>
#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

#include "global/async/asyncable.h"
#include "global/types/id.h"
#include "global/timer.h"
#include "global/modularity/ioc.h"
#include "project/iprojectsession.h"
#include "audio/main/iplayback.h"

#include "practice/ipracticecontroller.h"
#include "practiceclock.h"
#include "practicematcher.h"
#include "accompanimentscheduler.h"
#include "notation/inotation.h"
#include "notation/inotationconfiguration.h"
#include "notation/inotationplayback.h"
#include "playback/iplaybackcontroller.h"

namespace mu::practice {
class PracticeController : public IPracticeController, public muse::Contextable, public muse::async::Asyncable
{
    muse::GlobalInject<mu::notation::INotationConfiguration> notationConfiguration;
    muse::ContextInject<mu::playback::IPlaybackController> playbackController = { this };

public:
    explicit PracticeController(const muse::modularity::ContextPtr& iocCtx);
    void init();

    PracticeSessionState sessionState() const override;
    muse::async::Notification sessionStateChanged() const override;
    muse::midi::tick_t practicePositionTick() const override;
    muse::async::Notification practicePositionChanged() const override;

    void startSession(const std::string& selectedPartId = {}) override;
    void pauseSession() override;
    void resumeSession() override;
    void stopSession() override;
    void abortSession(const std::string& reason) override;

    void setStartPositionTick(int rawTick) override;
    std::vector<PracticePlaybackOccurrence> startPositionOccurrences(int rawTick) const override;
    void setStartPositionOccurrence(int rawTick, int occurrenceIndex) override;
    uint64_t midiObservationSessionToken() const override;
    void addMidiObservationForSession(uint64_t token, const MidiNoteObservation& observation) override;
    bool setTimingTolerance(double quarterNotes) override;

    PracticeFeedback feedback() const override;
    muse::async::Notification feedbackChanged() const override;

    std::vector<muse::audio::TrackId> practiceTrackIds() const override;
    muse::async::Notification practiceTracksChanged() const override;

    bool isPracticeModeEnabled() const override;
    bool setPracticeModeEnabled(bool enabled, const std::string& partId = {}) override;
    muse::async::Notification practiceModeChanged() const override;
    int countInBars() const override;
    void setCountInBars(int bars) override;

private:
    muse::async::Notification m_practiceTracksChanged;
    muse::async::Notification m_practiceModeChanged;
    void notifySessionStateChanged();
    void notifyFeedbackChanged();
    void setErrorState(const std::string& message);
    bool ensurePracticeAudioTracks(const std::string& partId, mu::notation::IMasterNotationPtr masterNotation);
    bool selectStartTarget(int rawTick);
    void beginPlayback();
    bool buildAccompanimentSchedule(const mu::engraving::Score* score, const mu::engraving::Part* practicedPart);
    void startPracticeClock(bool waitAtStart);
    void onPracticeClockTick();
    void addPracticeClockObservation(const MidiNoteObservation& observation);
    void finishPracticeClockTarget(int matchedPitch);
    void stopPracticeClockSession();
    void pausePracticeClockSession();
    void resumePracticeClockSession();
    void addObservedMidiNote(const MidiNoteObservation& observation);
    void resetStoppedSession();
    bool activateMidiObservationSession();
    void onCountInFinished();
    std::vector<WrongNoteMark> m_wrongMarks;
    void addWrongMark(int pitch);
    void endCountIn();
    void queueErrorFeedback();
    void practiceAudioFailed(int generation, const std::string& message);
    void releasePracticeAudioTracks();
    void flushAccompanimentTracks();
    void cleanupPlaybackSession(bool stopPlayback);
    void onCurrentNotationChanged();
    ExpectedTarget* currentTarget();
    const ExpectedTarget* currentTarget() const;

    muse::ContextInject<muse::audio::IPlayback> audioPlayback = { this };
    muse::ContextInject<mu::project::IProjectSession> projectSession = { this };
    mu::notation::INotationPtr m_notation;
    mu::notation::INotationPlaybackPtr m_playback;
    std::unique_ptr<muse::async::Asyncable> m_sessionAsyncReceiver;
    bool m_hasSavedPlaybackSettings = false;
    bool m_sessionWithRepeats = true;
    bool m_isCleaningUp = false;
    PracticeClock m_practiceClock;
    PracticeMatcher m_practiceMatcher;
    AccompanimentScheduler m_accompanimentScheduler;
    struct AccompanimentScheduleEntry {
        double onsetSeconds = 0.0;
        muse::mpe::duration_t duration = 0;
        std::vector<const mu::engraving::EngravingItem*> items;
    };
    std::vector<AccompanimentScheduleEntry> m_accompanimentEvents;
    std::vector<mu::engraving::InstrumentTrackId> m_accompanimentTrackIds;
    std::optional<std::chrono::steady_clock::time_point> m_waitStartedAt;
    double m_waitStartSeconds = 0.0;
    std::unique_ptr<muse::Timer> m_practiceClockTimer;
    std::atomic<uint64_t> m_midiObservationSessionToken { 0 };
    bool m_practiceMode = false;
    mutable std::recursive_mutex m_liveMutex;
    std::string m_modePartId;
    mu::notation::IMasterNotationPtr m_modeMasterNotation;
    int m_tracksGeneration = 0;
    int m_countInBars = 0;
    bool m_countInActive = false;
    std::unique_ptr<muse::Timer> m_countInTimer;
    std::optional<std::chrono::steady_clock::time_point> m_lastErrorFeedback;
    muse::audio::TrackId m_wrongNoteTrackId = muse::audio::INVALID_TRACK_ID;
    muse::mpe::PlaybackData m_wrongNotePlaybackData;
    PracticeSessionState m_sessionState;
    PracticeFeedback m_feedback;
    std::vector<ExpectedTarget> m_targets;
    size_t m_currentTargetIndex = 0;
    int m_startPositionTick = 0;
    int m_startOccurrenceIndex = 0;
    int m_sessionStartTick = 0;
    int m_sessionStartPlaybackTick = 0;
    double m_sessionStartSeconds = 0.0;
    double m_sessionTempoMultiplier = 1.0;
    double m_sessionAudioAlignmentOffsetSeconds = 0.0;
    double m_sessionAccompanimentLookaheadSeconds = 0.050;
    int m_sessionConductorIntervalMs = 5;
    double m_countInDurationSeconds = 0.0;
    bool m_pausedDuringCountIn = false;
    std::vector<int> m_receivedPitches;
    double m_toleranceQuarterNotes = 1.0 / 16.0;
    muse::async::Notification m_sessionStateChanged;
    muse::async::Notification m_practicePositionChanged;
    muse::async::Notification m_feedbackChanged;
};
}
