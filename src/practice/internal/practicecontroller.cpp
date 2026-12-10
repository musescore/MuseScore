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
#include "practicecontroller.h"
#include "practice/practicetiming.h"
#include "practice/practiceconfiguration.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <set>

#include <QtGlobal>
#include "engraving/dom/chord.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/part.h"
#include "engraving/dom/repeatlist.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/types/constants.h"
#include "async/notifylist.h"
#include "notation/inotationconfiguration.h"
#include "notation/inotationmidiinput.h"
#include "notation/imasternotation.h"
#include "notation/inotation.h"
#include "notation/inotationparts.h"
#include "notation/inotationundostack.h"
#include "playback/iplaybackcontroller.h"
#include "audio/common/soundfonttypes.h"
#include "log.h"

using namespace mu::practice;

namespace {
using TargetList = std::vector<ExpectedTarget>;
using PitchGroups = std::map<int, std::set<int>>;
std::atomic<uint64_t> s_lastMidiObservationToken { 0 };

int toleranceTicks(double quarterNotes)
{
    return static_cast<int>(std::llround(quarterNotes * mu::engraving::Constants::DIVISION));
}

void updateTargetWindows(TargetList& targets, const mu::notation::INotationPlaybackPtr& playback, double quarterNotes)
{
    if (!playback) {
        return;
    }

    const int ticks = toleranceTicks(quarterNotes);
    for (ExpectedTarget& target : targets) {
        const auto onsetTick = static_cast<muse::midi::tick_t>(target.playbackOnsetTick);
        const auto earlyTick = static_cast<muse::midi::tick_t>(
            std::max<int64_t>(0, static_cast<int64_t>(onsetTick) - ticks));
        const auto lateTick = static_cast<muse::midi::tick_t>(
            std::min<int64_t>(std::numeric_limits<muse::midi::tick_t>::max(),
                              static_cast<int64_t>(onsetTick) + ticks));
        target.earlyWindowStartSeconds = static_cast<double>(playback->playedTickToSec(earlyTick));
        target.lateWindowEndSeconds = static_cast<double>(playback->playedTickToSec(lateTick));
    }
}

std::vector<PracticePlaybackOccurrence> occurrencesAtRawTick(
    const mu::engraving::Score* score, int rawTick, bool withRepeats)
{
    if (!score) {
        return {};
    }

    const mu::engraving::RepeatList& repeatList = score->repeatList(withRepeats, false);
    std::vector<PracticePlaybackOccurrence> occurrences;
    for (size_t segmentIndex = 0; segmentIndex < repeatList.size(); ++segmentIndex) {
        const mu::engraving::RepeatSegment* segment = repeatList.at(segmentIndex);
        if (!segment || rawTick < segment->tick || rawTick >= segment->endTick()) {
            continue;
        }

        PracticePlaybackOccurrence occurrence;
        occurrence.rawTick = rawTick;
        occurrence.playbackTick = segment->utick + (rawTick - segment->tick);
        occurrence.repeatSegmentIndex = static_cast<int>(segmentIndex);
        occurrences.push_back(occurrence);
    }

    const int occurrenceCount = static_cast<int>(occurrences.size());
    for (int occurrenceIndex = 0; occurrenceIndex < occurrenceCount; ++occurrenceIndex) {
        occurrences.at(static_cast<size_t>(occurrenceIndex)).occurrenceIndex = occurrenceIndex;
        occurrences.at(static_cast<size_t>(occurrenceIndex)).occurrenceCount = occurrenceCount;
    }
    return occurrences;
}

muse::RetVal<TargetList> buildTargets(const mu::engraving::Score* score, const mu::engraving::Part* part,
                                      const std::string& partId, const mu::notation::INotationPlaybackPtr& playback,
                                      double toleranceQuarterNotes, bool withRepeats)
{
    using namespace mu::engraving;

    if (!score || !part || !playback) {
        return muse::RetVal<TargetList>::make_ret(
            muse::Ret::Code::Undefined, "The score, part, or playback timeline is unavailable.");
    }

    std::set<track_idx_t> tracks;
    for (const Staff* staff : part->staves()) {
        if (!staff) {
            continue;
        }
        for (int voice = 0; voice < VOICES; ++voice) {
            tracks.insert(staff->idx() * VOICES + voice);
        }
    }
    if (tracks.empty()) {
        return muse::RetVal<TargetList>::make_ret(muse::Ret::Code::BadData, "The selected part has no score staves.");
    }

    PitchGroups pitchesByRawTick;
    std::map<int, std::vector<const Note*>> notesByRawTick;
    for (Segment* segment = score->firstSegment(SegmentType::ChordRest);
         segment;
         segment = segment->next1(SegmentType::ChordRest)) {
        const int rawTick = segment->tick().ticks();
        for (track_idx_t track : tracks) {
            EngravingItem* element = segment->element(track);
            if (!element || !element->isChord()) {
                continue;
            }

            const Chord* chord = toChord(element);
            if (chord->isGrace()) {
                continue;
            }

            for (const Note* note : chord->notes()) {
                if (note && !note->tieBack()) {
                    const int soundingPitch = note->ppitch();
                    pitchesByRawTick[rawTick].insert(soundingPitch);
                    notesByRawTick[rawTick].push_back(note);
                }
            }
        }
    }

    if (pitchesByRawTick.empty()) {
        return muse::RetVal<TargetList>::make_ret(
            muse::Ret::Code::BadData, "The selected part contains no written main-chord notes.");
    }

    TargetList targets;
    targets.reserve(pitchesByRawTick.size());
    const RepeatList& repeatList = score->repeatList(withRepeats, false);
    for (const auto& [rawTick, pitches] : pitchesByRawTick) {
        std::vector<PracticePlaybackOccurrence> occurrences;
        for (size_t segmentIndex = 0; segmentIndex < repeatList.size(); ++segmentIndex) {
            const RepeatSegment* segment = repeatList.at(segmentIndex);
            if (!segment || rawTick < segment->tick || rawTick >= segment->endTick()) {
                continue;
            }

            PracticePlaybackOccurrence occurrence;
            occurrence.rawTick = rawTick;
            occurrence.playbackTick = segment->utick + (rawTick - segment->tick);
            occurrence.repeatSegmentIndex = static_cast<int>(segmentIndex);
            occurrences.push_back(occurrence);
        }

        if (occurrences.empty()) {
            return muse::RetVal<TargetList>::make_ret(muse::Ret::Code::BadData,
                                                     "A written note is outside the expanded playback timeline.");
        }

        const int occurrenceCount = static_cast<int>(occurrences.size());
        for (int occurrenceIndex = 0; occurrenceIndex < occurrenceCount; ++occurrenceIndex) {
            const PracticePlaybackOccurrence& occurrence = occurrences.at(static_cast<size_t>(occurrenceIndex));
            ExpectedTarget target;
            target.partId = partId;
            target.pitches.assign(pitches.begin(), pitches.end());
            target.notes = notesByRawTick[rawTick];
            target.rawOnsetTick = rawTick;
            target.playbackOnsetTick = occurrence.playbackTick;
            target.playbackOccurrence = occurrenceIndex;
            target.playbackOccurrenceCount = occurrenceCount;
            target.onsetSeconds = static_cast<double>(playback->playedTickToSec(occurrence.playbackTick));
            targets.push_back(std::move(target));
        }
    }

    std::sort(targets.begin(), targets.end(), [](const ExpectedTarget& lhs, const ExpectedTarget& rhs) {
        if (lhs.playbackOnsetTick != rhs.playbackOnsetTick) {
            return lhs.playbackOnsetTick < rhs.playbackOnsetTick;
        }
        return lhs.rawOnsetTick < rhs.rawOnsetTick;
    });

    updateTargetWindows(targets, playback, toleranceQuarterNotes);
    return muse::RetVal<TargetList>::make_ok(targets);
}

muse::mpe::pitch_level_t midiPitchToPitchLevel(int midiPitch)
{
    return static_cast<muse::mpe::pitch_level_t>((midiPitch - muse::mpe::ZERO_PITCH_LEVEL_MIDI_EQUIVALENT)
                                               * muse::mpe::PITCH_LEVEL_STEP);
}
}

PracticeController::PracticeController(const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx)
{
}

void PracticeController::init()
{
    initializePracticeSettings();
    if (const auto session = projectSession()) {
        session->currentNotationChanged().onNotify(this, [this]() {
            onCurrentNotationChanged();
        });
    }
}

PracticeSessionState PracticeController::sessionState() const
{
    return m_sessionState;
}

muse::async::Notification PracticeController::sessionStateChanged() const
{
    return m_sessionStateChanged;
}

muse::midi::tick_t PracticeController::practicePositionTick() const
{
    if (m_playback) {
        return m_playback->secToTick(m_practiceClock.positionSeconds());
    }

    return 0;
}

muse::async::Notification PracticeController::practicePositionChanged() const
{
    return m_practicePositionChanged;
}

void PracticeController::startSession(const std::string& selectedPartId)
{
    if (m_sessionState.isActive) {
        m_feedback = {
            FeedbackKind::Error, "Stop the active practice session before starting another.",
            std::nullopt, std::nullopt
        };
        notifyFeedbackChanged();
        return;
    }
    cleanupPlaybackSession(true);
    m_wrongMarks.clear();
    m_targets.clear();
    m_receivedPitches.clear();
    m_currentTargetIndex = 0;
    m_notation.reset();
    m_playback.reset();
    m_sessionState = {};
    m_sessionState.toleranceQuarterNotes = m_toleranceQuarterNotes;
    m_sessionState.selectedPartId = selectedPartId;

    const auto session = projectSession();
    const mu::notation::INotationPtr notation = session ? session->currentNotation() : nullptr;
    if (!notation) {
        setErrorState("Open a score before starting practice.");
        return;
    }

    const mu::notation::IMasterNotationPtr masterNotation = session ? session->masterNotation() : nullptr;
    if (!masterNotation || !masterNotation->masterScore() || !masterNotation->parts() || selectedPartId.empty()) {
        setErrorState("Select a part in the open master score before starting practice.");
        return;
    }

    const muse::ID partId(selectedPartId);
    const mu::engraving::Part* part = masterNotation->parts()->part(partId);
    if (!part) {
        setErrorState("The selected part is not present in the open master score.");
        return;
    }
    const auto playback = playbackController();
    const auto config = notationConfiguration();
    if (!playback || !config) {
        setErrorState("Playback controls or session settings are unavailable.");
        return;
    }

    m_hasSavedPlaybackSettings = true;
    m_playback = masterNotation->playback();
    m_sessionTempoMultiplier = playback->tempoMultiplier();
    m_sessionAudioAlignmentOffsetSeconds = muse::settings()->value(AUDIO_ALIGNMENT_OFFSET).toDouble() / 1000.0;
    m_sessionAccompanimentLookaheadSeconds = muse::settings()->value(ACCOMPANIMENT_LOOKAHEAD).toDouble() / 1000.0;
    m_sessionConductorIntervalMs = muse::settings()->value(CONDUCTOR_INTERVAL).toInt();
    if (!std::isfinite(m_sessionTempoMultiplier) || m_sessionTempoMultiplier <= 0.0) {
        setErrorState("The playback tempo multiplier is invalid.");
        return;
    }
    const bool withRepeats = config->isPlayRepeatsEnabled();
    m_sessionWithRepeats = withRepeats;
    const muse::RetVal<TargetList> targets = buildTargets(
        masterNotation->masterScore(), part, selectedPartId, m_playback,
        m_sessionState.toleranceQuarterNotes, withRepeats);
    if (!targets.ret) {
        setErrorState(targets.ret.text().empty()
                      ? "Could not build practice targets for the selected part."
                      : targets.ret.text());
        return;
    }

    m_targets = targets.val;
    m_accompanimentEvents.clear();
    m_sessionStartTick = m_startPositionTick;
    if (!selectStartTarget(m_sessionStartTick)) {
        setErrorState("There are no practice targets at or after the selected position.");
        return;
    }

    const auto occurrences = startPositionOccurrences(m_sessionStartTick);
    int selectedOccurrence = m_startOccurrenceIndex;
    if (selectedOccurrence < 0 || selectedOccurrence >= static_cast<int>(occurrences.size())) {
        selectedOccurrence = 0;
    }
    int startPlaybackTick = selectedOccurrence < static_cast<int>(occurrences.size())
                            ? occurrences.at(static_cast<size_t>(selectedOccurrence)).playbackTick
                            : m_sessionStartTick;
    m_sessionStartPlaybackTick = startPlaybackTick;
    m_sessionStartSeconds = static_cast<double>(m_playback->playedTickToSec(startPlaybackTick));
    if (!std::isfinite(m_sessionStartSeconds) || m_sessionStartSeconds < 0.0) {
        setErrorState("The selected practice position is invalid.");
        return;
    }
    if (!buildAccompanimentSchedule(masterNotation->masterScore(), part)) {
        setErrorState("Could not build the timed accompaniment schedule.");
        return;
    }

    const auto& mappedTracks = playback->instrumentTrackIdMap();
    const auto partTrackIds = part->instrumentTrackIdList();
    const bool hasPlaybackTrack = std::any_of(
        partTrackIds.begin(), partTrackIds.end(), [&mappedTracks](const auto& trackId) {
            return mappedTracks.find(trackId) != mappedTracks.end();
        });
    if (!hasPlaybackTrack) {
        setErrorState("The selected part has no available playback tracks.");
        return;
    }

    m_notation = notation;
    if (!m_practiceMode) {
        setErrorState("Enable Practice mode before starting a session.");
        return;
    }
    if (selectedPartId != m_modePartId && !setPracticeModeEnabled(true, selectedPartId)) {
        setErrorState("Could not initialize the local practice audio channels.");
        return;
    }
    if (m_wrongNoteTrackId == muse::audio::INVALID_TRACK_ID) {
        setErrorState("Practice error feedback audio is not ready yet.");
        return;
    }
    // The student's own playing uses the part's normal instrument channel, and never edits the score.
    // The score's own notes for that part are dropped so only the student is heard.
    if (part->nstaves() == 0) {
        setErrorState("The selected part has no available staves.");
        return;
    }
    notation->midiInput()->setPreviewOnlyStaff(part->staff(0)->idx());
    if (!playback->stop()) {
        setErrorState("Could not stop the current playback before practice.");
        return;
    }

    if (!playback->rewind(muse::secs_t(m_sessionStartSeconds))) {
        setErrorState("Could not seek to the selected practice position.");
        return;
    }

    const ExpectedTarget* initialTarget = currentTarget();
    if (!initialTarget) {
        setErrorState("The selected practice target is no longer available.");
        return;
    }

    m_sessionState.state = PracticeState::Running;
    m_sessionState.isActive = true;
    m_sessionState.statusText = "Practice session active";
    m_feedback = { FeedbackKind::Waiting, "Waiting for the first target", std::nullopt, initialTarget->pitches };
    m_sessionAsyncReceiver = std::make_unique<muse::async::Asyncable>();
    if (m_notation->undoStack()) {
        m_notation->undoStack()->changesChannel().onReceive(
            m_sessionAsyncReceiver.get(), [this](const mu::engraving::ScoreChanges&) {
                abortSession("The score changed during practice. Start a new session to refresh its targets.");
            });
    }
    m_notation->openChanged().onNotify(m_sessionAsyncReceiver.get(), [this]() {
        if (m_notation && !m_notation->isOpen() && m_sessionState.isActive) {
            abortSession("The score closed during practice.");
        }
    });
    const int bars = m_countInBars;
    if (bars > 0) {
        const auto playback = playbackController();
        const double countInSeconds = playback
                                      ? static_cast<double>(playback->startPracticeCountIn(bars, m_sessionStartTick))
                                      : 0.0;
        if (countInSeconds > 0.0) {
            m_countInActive = true;
            m_sessionState.state = PracticeState::CountIn;
            m_sessionState.statusText = "Count-in";
            const ExpectedTarget* countInTarget = currentTarget();
            if (!countInTarget) {
                setErrorState("The selected practice target is no longer available.");
                return;
            }
            m_feedback = { FeedbackKind::Waiting, "Count-in", std::nullopt, countInTarget->pitches };

            m_countInDurationSeconds = countInSeconds;
            m_pausedDuringCountIn = false;
            const auto now = std::chrono::steady_clock::now();
            if (!m_practiceClock.start(0.0, now) || !m_practiceClock.setSpeed(1.0, now)) {
                setErrorState("Could not start the count-in practice clock.");
                return;
            }
            m_countInTimer = std::make_unique<muse::Timer>(std::chrono::milliseconds(m_sessionConductorIntervalMs));
            m_countInTimer->onTimeout(this, [this]() {
                onCountInFinished();
            });
            m_countInTimer->start();

            notifySessionStateChanged();
            notifyFeedbackChanged();
            return;
        }
    }

    beginPlayback();
}

void PracticeController::onCountInFinished()
{
    if (!m_sessionState.isActive || m_sessionState.state != PracticeState::CountIn) {
        return;
    }

    if (!playbackController() || playbackController()->tempoMultiplier() != m_sessionTempoMultiplier) {
        setErrorState("Playback speed changed during count-in. Start a new practice session.");
        return;
    }
    if (m_countInTimer) {
        m_countInTimer->stop();
    }
    const double countInPosition = m_practiceClock.advance(std::chrono::steady_clock::now());
    if (countInPosition < m_countInDurationSeconds) {
        m_countInTimer->start();
        return;
    }

    endCountIn();
    m_practiceClock.stop();
    m_sessionState.state = PracticeState::Running;
    beginPlayback();
}

void PracticeController::endCountIn()
{
    if (m_countInTimer) {
        m_countInTimer->stop();
    }
    if (m_countInActive) {
        if (const auto playback = playbackController()) {
            playback->finishPracticeCountIn();
        }
    }
    m_countInDurationSeconds = 0.0;
    m_countInActive = false;
    m_pausedDuringCountIn = false;
}

bool PracticeController::selectStartTarget(int rawTick)
{
    const int selectedPlaybackTick = m_startOccurrenceIndex < static_cast<int>(
                                         startPositionOccurrences(rawTick).size())
                                     ? startPositionOccurrences(rawTick)
                                           .at(static_cast<size_t>(m_startOccurrenceIndex)).playbackTick
                                     : -1;
    const auto target = std::lower_bound(m_targets.begin(), m_targets.end(), selectedPlaybackTick,
                                         [](const ExpectedTarget& candidate, int playbackTick) {
        return candidate.playbackOnsetTick < playbackTick;
    });
    m_currentTargetIndex = static_cast<size_t>(std::distance(m_targets.begin(), target));
    return target != m_targets.end();
}

bool PracticeController::buildAccompanimentSchedule(const mu::engraving::Score* score,
                                                    const mu::engraving::Part* practicedPart)
{
    using namespace mu::engraving;
    if (!score || !practicedPart || !m_playback) {
        return false;
    }

    std::vector<AccompanimentScheduler::Event> schedulerEvents;
    m_accompanimentTrackIds.clear();
    const auto parts = projectSession() ? projectSession()->masterNotation() : nullptr;
    if (!parts || !parts->parts()) {
        return false;
    }

    for (const Part* part : parts->parts()->partList()) {
        if (!part || part->id() == practicedPart->id()) {
            continue;
        }

        for (const auto& trackId : part->instrumentTrackIdList()) {
            m_accompanimentTrackIds.push_back(trackId);
        }

        std::set<track_idx_t> tracks;
        for (const Staff* staff : part->staves()) {
            if (!staff) {
                continue;
            }
            for (int voice = 0; voice < VOICES; ++voice) {
                tracks.insert(staff->idx() * VOICES + voice);
            }
        }

        for (Segment* segment = score->firstSegment(SegmentType::ChordRest);
             segment;
             segment = segment->next1(SegmentType::ChordRest)) {
            const int rawTick = segment->tick().ticks();

            for (track_idx_t track : tracks) {
                EngravingItem* element = segment->element(track);
                if (!element || !element->isChord()) {
                    continue;
                }

                const Chord* chord = toChord(element);
                if (chord->isGrace() || chord->actualTicks().isZero()) {
                    continue;
                }

                const int endRawTick = rawTick + chord->actualTicks().ticks();
                const RepeatList& repeatList = score->repeatList(m_sessionWithRepeats, false);
                for (const RepeatSegment* repeatSegment : repeatList) {
                    if (!repeatSegment || rawTick < repeatSegment->tick || rawTick >= repeatSegment->endTick()) {
                        continue;
                    }
                    if (repeatSegment->utick + (rawTick - repeatSegment->tick)
                        < m_sessionStartPlaybackTick) {
                        continue;
                    }

                    const int onsetTick = repeatSegment->utick + (rawTick - repeatSegment->tick);
                    int endTick = endRawTick >= repeatSegment->tick
                                  ? repeatSegment->utick + (endRawTick - repeatSegment->tick)
                                  : repeatSegment->utick;
                    if (endTick > repeatSegment->utick + repeatSegment->len()) {
                        endTick = repeatSegment->utick + repeatSegment->len();
                    }
                    const double onsetSeconds = static_cast<double>(m_playback->playedTickToSec(onsetTick));
                    const double endSeconds = static_cast<double>(m_playback->playedTickToSec(endTick));
                    const double durationSeconds = endSeconds - onsetSeconds;
                    if (!std::isfinite(onsetSeconds) || !std::isfinite(durationSeconds) || durationSeconds <= 0.0) {
                        return false;
                    }

                    const size_t eventId = m_accompanimentEvents.size();
                    m_accompanimentEvents.push_back({
                        onsetSeconds,
                        static_cast<muse::mpe::duration_t>(std::llround(durationSeconds * 1000000.0)),
                        { element }
                    });
                    schedulerEvents.push_back({ onsetSeconds, eventId });
                }
            }
        }
    }

    std::sort(m_accompanimentTrackIds.begin(), m_accompanimentTrackIds.end());
    m_accompanimentTrackIds.erase(std::unique(m_accompanimentTrackIds.begin(), m_accompanimentTrackIds.end()),
                                  m_accompanimentTrackIds.end());
    return m_accompanimentScheduler.setEvents(std::move(schedulerEvents));
}

void PracticeController::startPracticeClock(bool waitAtStart)
{
    if (!m_sessionAsyncReceiver || !currentTarget() || !m_playback) {
        setErrorState("Practice clock or accompaniment schedule is unavailable.");
        return;
    }

    if (!playbackController() || playbackController()->tempoMultiplier() != m_sessionTempoMultiplier) {
        setErrorState("Playback speed changed before practice started. Start a new practice session.");
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (!m_practiceClock.start(m_sessionStartSeconds, now) || !m_practiceClock.setSpeed(1.0, now)) {
        setErrorState("Could not start the practice clock.");
        return;
    }
    if (waitAtStart && !m_practiceClock.holdAt(currentTarget()->onsetSeconds, now)) {
        setErrorState("Could not hold the practice clock at the selected target.");
        return;
    }
    m_waitStartedAt = waitAtStart ? std::optional<PracticeClock::TimePoint>(now) : std::nullopt;
    m_waitStartSeconds = currentTarget()->onsetSeconds;

    const int tolerance = toleranceTicks(m_toleranceQuarterNotes);
    m_practiceMatcher.setTarget(
        currentTarget()->pitches,
        std::max<int64_t>(0, static_cast<int64_t>(currentTarget()->playbackOnsetTick) - tolerance),
        static_cast<int64_t>(currentTarget()->playbackOnsetTick) + tolerance,
                                std::chrono::milliseconds(150));
    m_receivedPitches.clear();
    m_accompanimentScheduler.reset();

    m_sessionState.state = waitAtStart ? PracticeState::Waiting : PracticeState::Running;
    m_sessionState.statusText = waitAtStart ? "Waiting for the selected target" : "Practice session active";
    m_feedback = { FeedbackKind::Waiting, m_sessionState.statusText, std::nullopt, currentTarget()->pitches };
    if (!activateMidiObservationSession()) {
        return;
    }

    m_practiceClockTimer = std::make_unique<muse::Timer>(std::chrono::milliseconds(m_sessionConductorIntervalMs));
    m_practiceClockTimer->onTimeout(this, [this]() {
        onPracticeClockTick();
    });
    m_practiceClockTimer->start();
    notifySessionStateChanged();
    notifyFeedbackChanged();
}

void PracticeController::onPracticeClockTick()
{
    if (!m_sessionState.isActive || !m_playback) {
        return;
    }

    if (!playbackController() || playbackController()->tempoMultiplier() != m_sessionTempoMultiplier) {
        setErrorState("Playback speed changed during practice. Start a new practice session.");
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    const double positionSeconds = m_practiceClock.advance(now);
    const ExpectedTarget* target = currentTarget();
    if (target && positionSeconds >= target->onsetSeconds
        && m_practiceClock.state() == PracticeClock::State::Running) {
        m_practiceClock.holdAt(target->onsetSeconds, now);
        m_waitStartedAt = now;
        m_waitStartSeconds = target->onsetSeconds;
        m_sessionState.state = PracticeState::Waiting;
        m_sessionState.statusText = "Waiting for the expected note or chord";
        m_feedback = { FeedbackKind::Waiting, "Waiting for target", std::nullopt, target->pitches };
        notifySessionStateChanged();
        notifyFeedbackChanged();
    }

    const double currentPosition = m_practiceClock.positionSeconds();
    m_practicePositionChanged.notify();
    const double stopPoint = target ? target->onsetSeconds : static_cast<double>(m_playback->totalPlayTime());
    const double releaseCeiling = std::min(
        currentPosition + m_sessionAccompanimentLookaheadSeconds + std::max(0.0, m_sessionAudioAlignmentOffsetSeconds),
        stopPoint);
    const std::vector<std::size_t> eventIds = m_accompanimentScheduler.releaseBefore(releaseCeiling);
    for (const std::size_t eventId : eventIds) {
        if (eventId >= m_accompanimentEvents.size()) {
            setErrorState("The accompaniment event schedule is invalid.");
            return;
        }
        const AccompanimentScheduleEntry& event = m_accompanimentEvents[eventId];
        const double delaySeconds = std::max(
            0.0, event.onsetSeconds - m_sessionAudioAlignmentOffsetSeconds - currentPosition);
        m_playback->triggerTimedEventsForItems(
            event.items,
            static_cast<muse::mpe::timestamp_t>(std::llround(delaySeconds * 1000000.0)),
            event.duration);
    }

    if (!target && m_accompanimentScheduler.empty() && currentPosition >= m_playback->totalPlayTime()) {
        m_practiceClockTimer->stop();
        m_practiceClock.stop();
        m_midiObservationSessionToken.store(0, std::memory_order_release);
        m_sessionState.state = PracticeState::Complete;
        m_sessionState.isActive = false;
        m_sessionState.statusText = "Practice complete";
        m_feedback = { FeedbackKind::Correct, "Practice complete", std::nullopt, std::nullopt };
        cleanupPlaybackSession(false);
        notifySessionStateChanged();
        notifyFeedbackChanged();
        m_practicePositionChanged.notify();
    }
}

void PracticeController::finishPracticeClockTarget(int matchedPitch)
{
    const ExpectedTarget* completedTarget = currentTarget();
    if (!completedTarget) {
        setErrorState("The practice target schedule is unavailable.");
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    if (!m_practiceClock.advanceTo(completedTarget->onsetSeconds, now)) {
        setErrorState("Could not advance the practice clock to the matched target.");
        return;
    }
    if (m_practiceClock.state() == PracticeClock::State::Waiting) {
        m_practiceClock.release(now);
    }
    m_waitStartedAt.reset();

    m_receivedPitches.clear();
    ++m_sessionState.correctTargets;
    ++m_currentTargetIndex;
    if (m_currentTargetIndex >= m_targets.size()) {
        m_midiObservationSessionToken.store(0, std::memory_order_release);
        m_sessionState.state = PracticeState::Running;
        m_sessionState.statusText = "Finishing accompaniment";
        m_feedback = { FeedbackKind::Correct, "Final target matched", matchedPitch, std::nullopt };
    } else {
        const int tolerance = toleranceTicks(m_toleranceQuarterNotes);
        const ExpectedTarget* nextTarget = currentTarget();
        m_practiceMatcher.setTarget(
            nextTarget->pitches,
            std::max<int64_t>(0, static_cast<int64_t>(nextTarget->playbackOnsetTick) - tolerance),
            static_cast<int64_t>(nextTarget->playbackOnsetTick) + tolerance,
                                    std::chrono::milliseconds(150));
        if (!activateMidiObservationSession()) {
            return;
        }
        m_sessionState.state = PracticeState::Running;
        m_sessionState.statusText = "Correct; continuing";
        m_feedback = { FeedbackKind::Correct, "Target matched", matchedPitch, nextTarget->pitches };
    }

    notifySessionStateChanged();
    notifyFeedbackChanged();
    m_practicePositionChanged.notify();
    onPracticeClockTick();
}

void PracticeController::pausePracticeClockSession()
{
    if (m_practiceClockTimer) {
        m_practiceClockTimer->stop();
    }
    if (!m_practiceClock.pause(std::chrono::steady_clock::now())) {
        setErrorState("Could not pause the practice clock.");
        return;
    }
    m_midiObservationSessionToken.store(0, std::memory_order_release);
    m_sessionState.state = PracticeState::Paused;
    m_sessionState.statusText = "Practice paused";
    notifySessionStateChanged();
    m_practicePositionChanged.notify();
}

void PracticeController::resumePracticeClockSession()
{
    const auto now = std::chrono::steady_clock::now();
    if (!m_practiceClock.resume(now)) {
        setErrorState("Could not resume the practice clock.");
        return;
    }
    const bool waiting = m_practiceClock.state() == PracticeClock::State::Waiting;
    if (waiting) {
        m_waitStartedAt = now;
    }
    m_sessionState.state = waiting ? PracticeState::Waiting : PracticeState::Running;
    m_sessionState.statusText = waiting ? "Waiting for the expected note or chord" : "Practice resumed";
    if (!activateMidiObservationSession()) {
        return;
    }
    m_practiceClockTimer = std::make_unique<muse::Timer>(std::chrono::milliseconds(m_sessionConductorIntervalMs));
    m_practiceClockTimer->onTimeout(this, [this]() {
        onPracticeClockTick();
    });
    m_practiceClockTimer->start();
    notifySessionStateChanged();
    m_practicePositionChanged.notify();
}

void PracticeController::stopPracticeClockSession()
{
    if (m_practiceClockTimer) {
        m_practiceClockTimer->stop();
        m_practiceClockTimer.reset();
    }
    m_practiceClock.stop();
    m_midiObservationSessionToken.store(0, std::memory_order_release);
    cleanupPlaybackSession(false);
    resetStoppedSession();
}

void PracticeController::beginPlayback()
{
    startPracticeClock(currentTarget() && currentTarget()->playbackOnsetTick == m_sessionStartPlaybackTick);
}

void PracticeController::pauseSession()
{
    if (m_sessionState.state == PracticeState::CountIn) {
        if (m_countInTimer) {
            m_countInTimer->stop();
        }
        if (!m_practiceClock.pause(std::chrono::steady_clock::now())) {
            setErrorState("Could not pause the count-in clock.");
            return;
        }
        m_pausedDuringCountIn = true;
        m_sessionState.state = PracticeState::Paused;
        m_sessionState.statusText = "Count-in paused";
        notifySessionStateChanged();
        return;
    }
    if (m_sessionState.state != PracticeState::Running && m_sessionState.state != PracticeState::Waiting) {
        return;
    }
    pausePracticeClockSession();
}

void PracticeController::resumeSession()
{
    if (m_sessionState.state != PracticeState::Paused) {
        return;
    }
    if (m_pausedDuringCountIn) {
        if (!m_practiceClock.resume(std::chrono::steady_clock::now())) {
            setErrorState("Could not resume the count-in clock.");
            return;
        }
        m_pausedDuringCountIn = false;
        m_sessionState.state = PracticeState::CountIn;
        m_sessionState.statusText = "Count-in";
        if (!m_countInTimer) {
            setErrorState("The count-in timer is unavailable.");
            return;
        }
        m_countInTimer->start();
        notifySessionStateChanged();
        return;
    }
    resumePracticeClockSession();
}

void PracticeController::stopSession()
{
    if (m_sessionState.isActive) {
        stopPracticeClockSession();
        return;
    }
    cleanupPlaybackSession(true);
    resetStoppedSession();
}

void PracticeController::resetStoppedSession()
{
    const int correctTargets = m_sessionState.correctTargets;
    const int incorrectNotes = m_sessionState.incorrectNotes;
    m_sessionState = {};
    m_sessionState.correctTargets = correctTargets;
    m_sessionState.incorrectNotes = incorrectNotes;
    m_targets.clear();
    m_receivedPitches.clear();
    m_currentTargetIndex = 0;
    m_notation.reset();
    m_playback.reset();
    m_toleranceQuarterNotes = 1.0 / 16.0;
    m_feedback = { FeedbackKind::Waiting, "No active practice session", std::nullopt, std::nullopt };
    m_wrongMarks.clear();
    notifySessionStateChanged();
    notifyFeedbackChanged();
}

void PracticeController::abortSession(const std::string& reason)
{
    if (m_sessionState.state == PracticeState::Idle || m_sessionState.state == PracticeState::Complete
        || m_sessionState.state == PracticeState::Aborted) {
        return;
    }

    setErrorState(reason.empty() ? "Practice session aborted." : reason);
}

void PracticeController::setStartPositionTick(int rawTick)
{
    if (!m_sessionState.isActive && rawTick >= 0) {
        m_startPositionTick = rawTick;
        m_startOccurrenceIndex = 0;
        const auto occurrences = startPositionOccurrences(rawTick);
        m_sessionState.startPositionTick = rawTick;
        m_sessionState.startOccurrenceIndex = 0;
        m_sessionState.startOccurrenceCount = static_cast<int>(occurrences.size());
        notifySessionStateChanged();
        m_practicePositionChanged.notify();
    }
}

std::vector<PracticePlaybackOccurrence> PracticeController::startPositionOccurrences(int rawTick) const
{
    const auto context = projectSession();
    const auto masterNotation = context ? context->masterNotation() : nullptr;
    if (!masterNotation) {
        return {};
    }
    const auto config = notationConfiguration();
    return occurrencesAtRawTick(masterNotation->masterScore(), rawTick, !config || config->isPlayRepeatsEnabled());
}

void PracticeController::setStartPositionOccurrence(int rawTick, int occurrenceIndex)
{
    if (!m_sessionState.isActive && rawTick >= 0 && occurrenceIndex >= 0) {
        const auto occurrences = startPositionOccurrences(rawTick);
        if (occurrenceIndex < static_cast<int>(occurrences.size())) {
            m_startPositionTick = rawTick;
            m_startOccurrenceIndex = occurrenceIndex;
            m_sessionState.startPositionTick = rawTick;
            m_sessionState.startOccurrenceIndex = occurrenceIndex;
            m_sessionState.startOccurrenceCount = static_cast<int>(occurrences.size());
            notifySessionStateChanged();
            const auto context = projectSession();
            const auto masterNotation = context ? context->masterNotation() : nullptr;
            const auto notationPlayback = masterNotation ? masterNotation->playback() : nullptr;
            if (notationPlayback) {
                const double seconds = static_cast<double>(notationPlayback->playedTickToSec(
                    occurrences.at(static_cast<size_t>(occurrenceIndex)).playbackTick));
                if (const auto playback = playbackController()) {
                    playback->rewind(muse::secs_t(seconds));
                }
            }
            m_practicePositionChanged.notify();
        }
    }
}

bool PracticeController::activateMidiObservationSession()
{
    uint64_t last = s_lastMidiObservationToken.load(std::memory_order_relaxed);
    while (last != std::numeric_limits<uint64_t>::max()) {
        if (s_lastMidiObservationToken.compare_exchange_weak(last, last + 1, std::memory_order_relaxed)) {
            m_midiObservationSessionToken.store(last + 1, std::memory_order_release);
            return true;
        }
    }
    m_midiObservationSessionToken.store(0, std::memory_order_release);
    setErrorState("Practice MIDI session token exhausted.");
    return false;
}

uint64_t PracticeController::midiObservationSessionToken() const
{
    return m_midiObservationSessionToken.load(std::memory_order_acquire);
}

void PracticeController::addMidiObservationForSession(uint64_t token, const MidiNoteObservation& observation)
{
    if (!token || token != m_midiObservationSessionToken.load(std::memory_order_acquire)) {
        return;
    }
    addObservedMidiNote(observation);
}

void PracticeController::addObservedMidiNote(const MidiNoteObservation& observation)
{
    if (m_sessionState.isActive && m_sessionState.state == PracticeState::CountIn) {
        return;
    }
    if (!m_sessionState.isActive
        || (m_sessionState.state != PracticeState::Running && m_sessionState.state != PracticeState::Waiting)) {
        return;
    }
    if (!observation.noteOn) {
        return;
    }
    addPracticeClockObservation(observation);
}

void PracticeController::addPracticeClockObservation(const MidiNoteObservation& observation)
{
    const ExpectedTarget* target = currentTarget();
    if (!target || !m_playback) {
        setErrorState("The practice target schedule is unavailable.");
        return;
    }
    if (observation.pitch < 0 || observation.pitch > 127) {
        m_feedback = { FeedbackKind::Error, "Invalid MIDI pitch; ignoring the input.", std::nullopt, target->pitches };
        notifyFeedbackChanged();
        return;
    }
    const auto arrivalTime = observation.arrivalTime == PracticeClock::TimePoint {}
                             ? std::chrono::steady_clock::now() : observation.arrivalTime;
    // While the clock is held at the target, the score is waiting for the student, so any input is on time.
    // Otherwise use the unrepeated playback tick, which is the same unit as the target windows.
    const muse::midi::tick_t inputTick = m_practiceClock.state() == PracticeClock::State::Waiting
                                         ? static_cast<muse::midi::tick_t>(target->playbackOnsetTick)
                                         : m_playback->secToPlayedTick(m_practiceClock.positionAt(arrivalTime));
    const PracticeMatcher::Result result = m_practiceMatcher.observe(observation.pitch, inputTick, arrivalTime);
    m_receivedPitches = m_practiceMatcher.receivedPitches();
    switch (result) {
    case PracticeMatcher::Result::InvalidTarget:
        setErrorState("The current practice matcher target is invalid.");
        return;
    case PracticeMatcher::Result::UnexpectedPitch:
    case PracticeMatcher::Result::TooEarly:
    case PracticeMatcher::Result::TooLate:
        ++m_sessionState.incorrectNotes;
        queueErrorFeedback();
        addWrongMark(observation.pitch);
        m_feedback = { FeedbackKind::Incorrect,
                       result == PracticeMatcher::Result::TooEarly ? "Note played before the timing window"
                       : result == PracticeMatcher::Result::TooLate ? "Note played after the timing window"
                       : "Unexpected note received",
                       std::nullopt, target->pitches };
        m_sessionState.statusText = m_feedback.message;
        notifySessionStateChanged();
        notifyFeedbackChanged();
        return;
    case PracticeMatcher::Result::DuplicatePitch:
        return;
    case PracticeMatcher::Result::Partial:
        m_feedback = { FeedbackKind::Waiting, "Chord in progress", observation.pitch, target->pitches };
        m_sessionState.statusText = "Chord in progress";
        notifySessionStateChanged();
        notifyFeedbackChanged();
        return;
    case PracticeMatcher::Result::Complete:
        finishPracticeClockTarget(observation.pitch);
        return;
    }
}

bool PracticeController::setTimingTolerance(double quarterNotes)
{
    if (m_sessionState.isActive) {
        m_feedback = {
            FeedbackKind::Error, "Timing tolerance cannot be changed during an active practice session.",
            std::nullopt, std::nullopt
        };
        notifyFeedbackChanged();
        return false;
    }
    const double maxTolerance = static_cast<double>(std::numeric_limits<int>::max())
                                / mu::engraving::Constants::DIVISION;
    if (!std::isfinite(quarterNotes) || quarterNotes < 0.0 || quarterNotes > maxTolerance) {
        return false;
    }

    m_toleranceQuarterNotes = quarterNotes;
    m_sessionState.toleranceQuarterNotes = quarterNotes;
    notifySessionStateChanged();
    return true;
}

PracticeFeedback PracticeController::feedback() const
{
    PracticeFeedback result = m_feedback;
    if (m_sessionState.isActive) {
        if (const ExpectedTarget* target = currentTarget()) {
            result.expectedNotes = target->notes;
            result.matchedPitches = m_receivedPitches;
        }

        const long long nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        for (const WrongNoteMark& mark : m_wrongMarks) {
            if (nowMs - mark.timestampMs < WRONG_NOTE_MARK_DURATION_MS) {
                result.wrongMarks.push_back(mark);
            }
        }
    }
    return result;
}

void PracticeController::addWrongMark(int pitch)
{
    const long long nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    // Wrong notes arriving within the chord window belong to the same gesture and are shown together
    constexpr long long CHORD_WINDOW_MS = 150;
    if (!m_wrongMarks.empty() && nowMs - m_wrongMarks.back().timestampMs > CHORD_WINDOW_MS) {
        m_wrongMarks.clear();
    }
    for (WrongNoteMark& mark : m_wrongMarks) {
        if (mark.pitch == pitch) {
            mark.timestampMs = nowMs;
            return;
        }
    }
    m_wrongMarks.push_back({ pitch, nowMs });
}

muse::async::Notification PracticeController::feedbackChanged() const
{
    return m_feedbackChanged;
}

ExpectedTarget* PracticeController::currentTarget()
{
    if (m_currentTargetIndex >= m_targets.size()) {
        return nullptr;
    }
    return &m_targets[m_currentTargetIndex];
}

const ExpectedTarget* PracticeController::currentTarget() const
{
    if (m_currentTargetIndex >= m_targets.size()) {
        return nullptr;
    }
    return &m_targets[m_currentTargetIndex];
}

bool PracticeController::ensurePracticeAudioTracks(const std::string& partId,
                                                   mu::notation::IMasterNotationPtr masterNotation)
{
    const auto audio = audioPlayback();
    const auto playback = playbackController();
    if (!audio || !playback || partId.empty()) {
        return false;
    }

    if (!masterNotation || !masterNotation->parts()) {
        return false;
    }

    const auto part = masterNotation->parts()->part(muse::ID(partId));
    if (!part || part->instrumentTrackIdList().empty()) {
        return false;
    }

    {
        std::lock_guard<std::recursive_mutex> lock(m_liveMutex);
        m_wrongNotePlaybackData = {};
        m_wrongNotePlaybackData.setupData = { muse::mpe::SoundId::Bell, muse::mpe::SoundCategory::Percussions };
    }

    const int generation = ++m_tracksGeneration;
    audio->availableInputResources().onResolve(this, [this, audio, generation, partId, masterNotation](
                                                       const muse::audio::AudioResourceMetaList& resources) {
        if (generation != m_tracksGeneration) {
            return;
        }
        const auto preset = std::find_if(
            resources.begin(), resources.end(), [](const muse::audio::AudioResourceMeta& resource) {
                return resource.type == muse::audio::FLUID_SOUNDFONT_TYPE_NAME
                       && resource.id == "MS Basic\\0\\112";
            });
        if (preset == resources.end()) {
            practiceAudioFailed(
                generation, "The MS Basic Tinkle Bell preset is unavailable for practice error feedback.");
            return;
        }

        muse::audio::AudioInputParams inputParams;
        inputParams.resourceMeta = *preset;
        muse::audio::TrackParams trackParams;
        trackParams.source = inputParams;
        audio->addTrack("Practice wrong-note feedback", m_wrongNotePlaybackData, trackParams)
        .onResolve(this, [this, audio, generation, partId, masterNotation](
                        const muse::audio::TrackId trackId, const muse::audio::TrackParams&) {
            if (generation != m_tracksGeneration) {
                audio->removeTrack(trackId);
                return;
            }
            {
                std::lock_guard<std::recursive_mutex> lock(m_liveMutex);
                m_wrongNoteTrackId = trackId;
                m_practiceMode = true;
                m_modePartId = partId;
                m_modeMasterNotation = masterNotation;
            }
            m_practiceModeChanged.notify();
            m_practiceTracksChanged.notify();
        })
        .onReject(this, [this, generation](int code, const std::string& message) {
            practiceAudioFailed(generation, "Could not create practice error feedback audio: "
                                + message + " (" + std::to_string(code) + ").");
        });
    }).onReject(this, [this, generation](int code, const std::string& message) {
        practiceAudioFailed(generation, "Could not list audio resources for practice error feedback: "
                            + message + " (" + std::to_string(code) + ").");
    });

    return true;
}

void PracticeController::practiceAudioFailed(int generation, const std::string& message)
{
    if (generation != m_tracksGeneration) {
        return;
    }

    LOGE() << message;
    m_practiceMode = false;
    m_modePartId.clear();
    m_modeMasterNotation.reset();
    if (m_sessionState.isActive) {
        setErrorState(message);
    } else {
        m_feedback = { FeedbackKind::Error, message, std::nullopt, std::nullopt };
        notifyFeedbackChanged();
    }
    releasePracticeAudioTracks();
    m_practiceModeChanged.notify();
}

void PracticeController::queueErrorFeedback()
{
    std::lock_guard<std::recursive_mutex> lock(m_liveMutex);
    if (m_wrongNoteTrackId == muse::audio::INVALID_TRACK_ID || !m_wrongNotePlaybackData.isValid()) {
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    if (m_lastErrorFeedback && now - *m_lastErrorFeedback < std::chrono::milliseconds(150)) {
        return;
    }
    m_lastErrorFeedback = now;

    constexpr int feedbackPitch = 84;
    const muse::mpe::duration_t noteDuration = 250000;
    muse::mpe::PlaybackEventsMap noteEvents;
    noteEvents.insert_or_assign(muse::mpe::timestamp_t(0), muse::mpe::PlaybackEventList {
        muse::mpe::NoteEvent(0,
                            noteDuration,
                            0,
                            0,
                            midiPitchToPitchLevel(feedbackPitch),
                            muse::mpe::dynamicLevelFromType(muse::mpe::DynamicType::f),
                            {},
                            1.0f)
    });

    // Live events go through the off stream; the main stream is bound to the playback timeline
    m_wrongNotePlaybackData.offStream.send(noteEvents, false /*flushSound*/);
}

void PracticeController::releasePracticeAudioTracks()
{
    ++m_tracksGeneration;
    std::lock_guard<std::recursive_mutex> lock(m_liveMutex);
    m_lastErrorFeedback.reset();
    const auto audio = audioPlayback();
    if (!audio) {
        m_wrongNoteTrackId = muse::audio::INVALID_TRACK_ID;
        m_wrongNotePlaybackData = {};
        m_practiceTracksChanged.notify();
        return;
    }

    if (m_wrongNoteTrackId != muse::audio::INVALID_TRACK_ID) {
        audio->removeTrack(m_wrongNoteTrackId);
        m_wrongNoteTrackId = muse::audio::INVALID_TRACK_ID;
    }

    m_wrongNotePlaybackData.mainStream.disconnect(this);
    m_wrongNotePlaybackData.offStream.disconnect(this);
    m_wrongNotePlaybackData.originEvents.clear();
    m_wrongNotePlaybackData = {};
    m_practiceTracksChanged.notify();
}

std::vector<muse::audio::TrackId> PracticeController::practiceTrackIds() const
{
    std::vector<muse::audio::TrackId> ids;
    if (m_wrongNoteTrackId != muse::audio::INVALID_TRACK_ID) {
        ids.push_back(m_wrongNoteTrackId);
    }
    return ids;
}

muse::async::Notification PracticeController::practiceTracksChanged() const
{
    return m_practiceTracksChanged;
}

void PracticeController::cleanupPlaybackSession(bool stopPlayback)
{
    m_midiObservationSessionToken.store(0, std::memory_order_release);
    if (m_practiceClockTimer) {
        m_practiceClockTimer->stop();
        m_practiceClockTimer.reset();
    }
    m_practiceClock.stop();
    endCountIn();
    flushAccompanimentTracks();
    m_accompanimentTrackIds.clear();
    if (!m_hasSavedPlaybackSettings) {
        return;
    }

    m_isCleaningUp = true;
    m_hasSavedPlaybackSettings = false;
    const auto playback = playbackController();
    const auto context = projectSession();
    const bool isCurrentNotation = context && context->currentNotation() == m_notation;
    if (stopPlayback && playback && isCurrentNotation && playback->isPlaying() && !playback->stop()) {
        LOGE() << "Could not stop practice playback during session cleanup.";
    }
    if (m_notation) {
        m_notation->midiInput()->setPreviewOnlyStaff(std::nullopt);
    }
    m_sessionAsyncReceiver.reset();
    m_notation.reset();
    m_playback.reset();
    m_isCleaningUp = false;
}

void PracticeController::flushAccompanimentTracks()
{
    if (!m_playback) {
        return;
    }

    for (const mu::engraving::InstrumentTrackId& trackId : m_accompanimentTrackIds) {
        m_playback->flushTimedOffStream(trackId);
    }
}

void PracticeController::onCurrentNotationChanged()
{
    const auto context = projectSession();
    if (m_sessionState.isActive && context && context->currentNotation() != m_notation) {
        abortSession("The active score changed during practice. Start a new session to refresh its targets.");
    }
}

bool PracticeController::isPracticeModeEnabled() const
{
    return m_practiceMode;
}

muse::async::Notification PracticeController::practiceModeChanged() const
{
    return m_practiceModeChanged;
}

int PracticeController::countInBars() const
{
    return m_countInBars;
}

void PracticeController::setCountInBars(int bars)
{
    if (bars == 0 || bars == 1 || bars == 2 || bars == 4) {
        m_countInBars = bars;
    }
}

bool PracticeController::setPracticeModeEnabled(bool enabled, const std::string& partId)
{
    if (!enabled) {
        if (!m_practiceMode) {
            return true;
        }
        if (m_sessionState.isActive) {
            m_feedback = {
                FeedbackKind::Error, "Stop the active practice session before disabling practice.",
                std::nullopt, std::nullopt
            };
            notifyFeedbackChanged();
            return false;
        }

        m_practiceMode = false;
        if (m_sessionState.state != PracticeState::Idle) {
            stopSession();
        }
        releasePracticeAudioTracks();
        m_modePartId.clear();
        m_modeMasterNotation.reset();
        m_startPositionTick = 0;
        m_practiceModeChanged.notify();
        return true;
    }

    if (partId.empty()) {
        return false;
    }
    if (m_practiceMode && partId == m_modePartId) {
        return true;
    }
    if (m_practiceMode && m_sessionState.isActive) {
        return false;
    }

    const auto context = projectSession();
    const auto masterNotation = context ? context->masterNotation() : nullptr;
    if (!masterNotation) {
        return false;
    }

    if (m_practiceMode || m_wrongNoteTrackId != muse::audio::INVALID_TRACK_ID) {
        releasePracticeAudioTracks();
        m_practiceMode = false;
        m_modePartId.clear();
        m_modeMasterNotation.reset();
    }

    if (!ensurePracticeAudioTracks(partId, masterNotation)) {
        if (m_practiceMode) {
            m_practiceMode = false;
            m_modePartId.clear();
            m_modeMasterNotation.reset();
            m_practiceModeChanged.notify();
        }
        return false;
    }
    return true;
}

void PracticeController::setErrorState(const std::string& message)
{
    cleanupPlaybackSession(true);
    m_sessionState.state = PracticeState::Aborted;
    m_sessionState.isActive = false;
    m_sessionState.statusText = message;
    m_feedback = { FeedbackKind::Error, message, std::nullopt, std::nullopt };
    notifySessionStateChanged();
    notifyFeedbackChanged();
}

void PracticeController::notifySessionStateChanged()
{
    m_sessionStateChanged.notify();
}

void PracticeController::notifyFeedbackChanged()
{
    m_feedbackChanged.notify();
}
