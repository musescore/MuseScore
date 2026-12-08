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

#include "notationmidiinput.h"

#ifndef NO_QT_SUPPORT
#include <QGuiApplication>
#endif

#include "containers.h"
#include "defer.h"

#include "midi/miditypes.h"

#include "engraving/dom/factory.h"
#include "engraving/dom/note.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/editing/noteinput.h"
#include "engraving/editing/transaction/transaction.h"

#include "notation/inotationnoteinput.h"
#include "notation/inotationselection.h" // IWYU pragma: keep

#include "playback/playbackcommands.h"
#include "notation/notationcommands.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTimer>
#include <cmath>
#include "project/inotationproject.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/repeatlist.h"
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"
#include "audio/engine/internal/iaudioengine.h"
#include "audio/main/iaudioconfiguration.h"

#include "log.h"

using namespace mu::notation;
using namespace mu::engraving;

static constexpr int PROCESS_INTERVAL = 20;

static mu::playback::IPlaybackController::PlayParams makeNoteOnParams(bool infiniteDuration)
{
    mu::playback::IPlaybackController::PlayParams params;
    params.flushSound = !infiniteDuration;

    if (infiniteDuration) {
        params.duration = muse::mpe::INFINITE_DURATION; // play note on only
    }

    return params;
}

static mu::playback::IPlaybackController::PlayParams makeNoteOffParams()
{
    mu::playback::IPlaybackController::PlayParams params;
    params.flushSound = false;
    params.duration = 0; // note off only

    return params;
}

NotationMidiInput::NotationMidiInput(IGetScore* getScore, INotationInteractionPtr notationInteraction,
                                     INotationUndoStackPtr undoStack, const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx), m_getScore(getScore),
    m_notationInteraction(notationInteraction), m_undoStack(undoStack)
{
}

void NotationMidiInput::startTimer(TimerPtr& timer, int intervalMs, std::function<void()> callback, bool singleShot)
{
    //! NOTE Each timer always has the same callback, so it is subscribed once.
    //!      It must not be replaced on restart, because the timer can be restarted from its own callback.
    if (!timer) {
        timer = std::make_unique<muse::Timer>(std::chrono::milliseconds(intervalMs));
        timer->onTimeout(this, std::move(callback));
    }

    timer->stop();
    timer->setInterval(std::chrono::milliseconds(intervalMs));
    timer->setSingleShot(singleShot);
    timer->start();
}

void NotationMidiInput::onMidiEventReceived(const muse::midi::Event& event)
{
    if (m_recordState != RecordingModeState::Inactive) {
        Score* sc = score();
        if (sc) {
            const auto opcode = event.opcode();
            const bool isNoteOn = (opcode == muse::midi::Event::Opcode::NoteOn && event.velocity7() > 0);
            const bool isNoteOff = (opcode == muse::midi::Event::Opcode::NoteOff
                                    || (opcode == muse::midi::Event::Opcode::NoteOn && event.velocity7() == 0));

            if (m_recordState == RecordingModeState::Armed && isNoteOn) {
                m_recordState = RecordingModeState::Recording;
                m_recordingStateChanged.notify();
                m_lastPlaybackTick = m_recordingStartTick;
                m_recordElapsedTimer.start();
            }

            if (m_recordState == RecordingModeState::Recording) {
                double elapsedSecs = m_recordBasePlaybackSecs
                                     + (m_recordElapsedTimer.isValid() ? (m_recordElapsedTimer.elapsed() / 1000.0) : 0.0);
                double beatsPerSec = sc->tempo(Fraction::fromTicks(m_recordingStartTick)).val;
                int totalTicks = static_cast<int>(std::round(elapsedSecs * beatsPerSec * Constants::DIVISION));
                int currentTick = m_recordingStartTick + std::max(0, totalTicks);

                if (isNoteOn) {
                    m_recordingActiveNotes[event.note()] = { event.velocity7(), currentTick };
                } else if (isNoteOff) {
                    auto it = m_recordingActiveNotes.find(event.note());
                    if (it != m_recordingActiveNotes.end()) {
                        int sTick = it->second.startTick;
                        int dTick = std::max(1, currentTick - sTick);
                        m_recordedNotes.push_back({ event.note(), it->second.velocity, sTick, dTick });
                        m_recordingActiveNotes.erase(it);
                    }
                }
            }
        }
    }

    if (event.isChannelVoice20()) {
        auto events = event.toMIDI10();
        for (auto& midi10event : events) {
            onMidiEventReceived(midi10event);
        }

        return;
    }

    const static std::unordered_set<muse::midi::Event::Opcode> ACCEPTED_OPCODES {
        muse::midi::Event::Opcode::NoteOn,
        muse::midi::Event::Opcode::NoteOff,
        muse::midi::Event::Opcode::ControlChange,
        muse::midi::Event::Opcode::PitchBend,
    };

    if (muse::contains(ACCEPTED_OPCODES, event.opcode())) {
        m_eventsQueue.push_back(event);

        if (!m_processTimer || !m_processTimer->isActive()) {
            startTimer(m_processTimer, PROCESS_INTERVAL, [this]() { doProcessEvents(); }, false);
        }
    }
}

muse::async::Channel<std::vector<const Note*> > NotationMidiInput::notesReceived() const
{
    return m_notesReceivedChannel;
}

void NotationMidiInput::onRealtimeAdvance()
{
    if (!isNoteInputMode()) {
        return;
    }

    if (isRealtimeManual()) {
        m_allowRealtimeRests = true;
        enableMetronome();
        doRealtimeAdvance();
    } else if (isRealtimeAuto()) {
        if (isRealtimeTimerActive()) {
            stopRealtime();
            disableMetronome();
        } else {
            m_allowRealtimeRests = true;
            enableMetronome();
            runRealtime();
        }
    }
}

Score* NotationMidiInput::score() const
{
    IF_ASSERT_FAILED(m_getScore) {
        return nullptr;
    }

    return m_getScore->score();
}

void NotationMidiInput::doProcessEvents()
{
    DEFER {
        m_eventsQueue.clear();
        if (m_processTimer) {
            m_processTimer->stop();
        }
    };

    if (m_eventsQueue.empty()) {
        return;
    }

    const Score* sc = score();
    if (!sc || sc->noStaves()) {
        return;
    }

    std::vector<const Note*> notesOn;
    std::vector<int> notesOff;
    ControllerEventMap controllers;

    bool isRecordingNow = (m_recordState != RecordingModeState::Inactive);
    if (!isRecordingNow) {
        startNoteInputIfNeed();
    }
    bool isNoteInput = !isRecordingNow && isNoteInputMode();
    bool isSoundPreview = !isNoteInput;

    if (isNoteInput && isInputByDuration()) {
        addNoteEventsToInputState();
        return;
    }

    const bool useDurationAndVelocity = isSoundPreview || configuration()->useMidiVelocityAndDurationDuringNoteInput();

    for (size_t i = 0; i < m_eventsQueue.size(); ++i) {
        const muse::midi::Event& event = m_eventsQueue.at(i);
        const muse::midi::Event::Opcode opcode = event.opcode();

        if (opcode == muse::midi::Event::Opcode::ControlChange || opcode == muse::midi::Event::Opcode::PitchBend) {
            controllers[opcode] = event; // keep only last received to prevent spam
            continue;
        }

        Note* note = isNoteInput ? addNoteToScore(event) : makePreviewNote(event);
        if (note && isRecordingNow && note->chord()) {
            note->chord()->setTicks(Fraction(16, 1));
        }
        if (isNoteInput) {
            // e.g. a waiting tuplet that doesn't fit; the next event's transaction would clear the error
            m_notationInteraction->checkAndShowError();
        }
        if (note) {
            if (useDurationAndVelocity) {
                note->setUserVelocity(event.velocity7());
                m_playingNotes[note->pitch()] = { isSoundPreview, note };
            }
            notesOn.push_back(note);
        }

        const bool chord = i != 0;
        const bool noteOn = opcode == muse::midi::Event::Opcode::NoteOn;
        if (!chord && noteOn && !isRealtimeTimerActive() && isRealtimeAuto()) {
            startTimer(m_extendNoteTimer, configuration()->delayBetweenNotesInRealTimeModeMilliseconds(),
                       [this]() { doExtendCurrentNote(); }, true);
            enableMetronome();
            doRealtimeAdvance();
        }

        const bool noteOff = opcode == muse::midi::Event::Opcode::NoteOff || event.velocity7() == 0;
        if (useDurationAndVelocity && noteOff) {
            notesOff.push_back(event.note());
        }
    }

    if (!controllers.empty()) {
        triggerControllers(controllers);
    }

    if (!notesOn.empty()) {
        if (isNoteInput) {
            playbackController()->seekElement(notesOn.front(), !useDurationAndVelocity /*flushSound*/);
        }

        const std::vector<const EngravingItem*> elements(notesOn.begin(), notesOn.end());
        auto playParams = makeNoteOnParams(!isRecordingNow && useDurationAndVelocity);
        if (isRecordingNow) {
            playParams.flushSound = false;
        }
        playbackController()->playElements(elements, playParams, true);
        m_notesReceivedChannel.send(notesOn);
    }

    if (!notesOff.empty()) {
        releasePlayingNotes(notesOff);
    }
}

void NotationMidiInput::startNoteInputIfNeed()
{
    if (isNoteInputMode()) {
        return;
    }

    const auto containsNoteOn = [this]() -> bool {
        return std::any_of(m_eventsQueue.begin(), m_eventsQueue.end(), [](const muse::midi::Event& e) {
            return e.opcode() == muse::midi::Event::Opcode::NoteOn;
        });
    };

    if (configuration()->startNoteInputAtSelectedNoteRestWhenPressingMidiKey()) {
        if (m_notationInteraction->selection()->elementsSelected(NOTE_REST_TYPES) && containsNoteOn()) {
            commandsDispatcher()->dispatch(ToggleNoteInputDefaultCommand {});
        }
    }
}

void NotationMidiInput::addNoteEventsToInputState()
{
    INotationNoteInputPtr noteInput = m_notationInteraction->noteInput();
    const NoteInputState& state = noteInput->state();
    const staff_idx_t staffIdx = state.staffIdx();
    const bool useWrittenPitch = configuration()->midiUseWrittenPitch().val;
    const bool playPreviewNotes = configuration()->isPlayPreviewNotesInInputByDuration();
    const bool useVelocityAndDuration = playPreviewNotes && configuration()->useMidiVelocityAndDurationDuringNoteInput();

    NoteValList notesOn;
    NoteValList notesOff;

    if (m_holdingNotesInInputByDuration) {
        notesOn = state.notes();
    }

    ControllerEventMap controllers;

    for (const muse::midi::Event& event : m_eventsQueue) {
        const muse::midi::Event::Opcode opcode = event.opcode();

        if (opcode == muse::midi::Event::Opcode::NoteOn) {
            NoteVal nval = NoteInput::noteVal(score(), event.note(), staffIdx, useWrittenPitch);
            nval.velocityOverride = event.velocity7();
            notesOn.push_back(nval);
            m_holdingNotesInInputByDuration = true;
        } else if (opcode == muse::midi::Event::Opcode::NoteOff) {
            if (useVelocityAndDuration) {
                notesOff.push_back(NoteInput::noteVal(score(), event.note(), staffIdx, useWrittenPitch));
            }
            m_holdingNotesInInputByDuration = false;
        } else if (opcode == muse::midi::Event::Opcode::ControlChange || opcode == muse::midi::Event::Opcode::PitchBend) {
            if (playPreviewNotes) {
                controllers[opcode] = event; // keep only last received to prevent spam
            }
        }
    }

    if (!controllers.empty()) {
        triggerControllers(controllers);
    }

    if (!notesOff.empty()) {
        playbackController()->playNotes(notesOff, staffIdx, state.segment(), makeNoteOffParams());
    }

    if (!notesOn.empty() && notesOn != state.notes()) {
        noteInput->setRestMode(false);
        noteInput->setInputNotes(notesOn);

        if (playPreviewNotes) {
            playbackController()->playNotes(notesOn, staffIdx, state.segment(), makeNoteOnParams(useVelocityAndDuration));
        }
    }
}

Note* NotationMidiInput::addNoteToScore(const muse::midi::Event& e)
{
    Score* sc = score();

    const int pitch = e.note();

    muse::remove(m_activeMidiPitches, pitch);

    const InputState& is = sc->inputState();
    if (!is.noteEntryMode()) {
        return nullptr;
    }

    if (!is.isValid()) {
        return nullptr;
    }

    DEFER {
        m_undoStack->commitChanges();
    };

    m_undoStack->prepareChanges(muse::TranslatableString("undoableAction", "Enter note"));

    if (e.opcode() == muse::midi::Event::Opcode::NoteOff) {
        if (isRealtime()) {
            if (!is.cr()) {
                return nullptr;
            }

            const Chord* chord = is.cr()->isChord() ? engraving::toChord(is.cr()) : nullptr;
            if (chord) {
                Note* n = chord->findNote(pitch);
                if (n) {
                    sc->deleteItem(n->tieBack());
                    sc->deleteItem(n);
                }
            }
        }

        return nullptr;
    }

    bool addToChord = !m_activeMidiPitches.empty();

    // holding shift while inputting midi will add the new pitch to the prior existing chord
#ifndef NO_QT_SUPPORT
    if (QGuiApplication::queryKeyboardModifiers() & Qt::ShiftModifier) {
        EngravingItem* cr = is.lastSegment()->element(is.track());
        if (cr && cr->isChord()) {
            addToChord = true;
        }
    }
#else
    //! TODO Get the Shift state from the host (without Qt), see S2.3 in the plan
#endif

    Note* note = NoteInput::addMidiPitch(sc->transactionManager()->currentOrDummyTransaction(), sc, pitch,
                                         addToChord, configuration()->midiUseWrittenPitch().val);

    if (note) {
        m_activeMidiPitches.push_back(pitch);
    }

    if (is.cr()) {
        m_notationInteraction->showItem(is.cr());
    }

    return note;
}

Note* NotationMidiInput::makePreviewNote(const muse::midi::Event& e)
{
    if (e.opcode() == muse::midi::Event::Opcode::NoteOff || e.velocity7() == 0) {
        return nullptr;
    }

    Score* score = this->score();
    if (!score || score->noStaves()) {
        return nullptr;
    }

    const InputState& inputState = score->inputState();
    const engraving::DummyParentOr<Segment> seg = engraving::parentOrDummy(
        (m_recordState != RecordingModeState::Inactive) ? score->firstSegment(SegmentType::ChordRest) : inputState.lastSegment(),
        score->dummy());

    Chord* chord = engraving::Factory::createChord(seg);

    const ChordRest* cr = inputState.cr();
    staff_idx_t staffIdx = cr ? engraving::track2staff(cr->track()) : 0;
    if (m_recordState != RecordingModeState::Inactive && m_recordingStaffIdx < score->nstaves()) {
        staffIdx = m_recordingStaffIdx;
    }
    chord->setStaffIdx(staffIdx);
    chord->setTrack(engraving::staff2track(staffIdx));

    Note* note = engraving::Factory::createNote(chord);
    note->setStaffIdx(staffIdx);
    note->setTrack(engraving::staff2track(staffIdx));

    engraving::NoteVal nval = NoteInput::noteVal(score, e.note(), staffIdx, configuration()->midiUseWrittenPitch().val);
    note->setNval(nval);

    return note;
}

void NotationMidiInput::triggerControllers(const ControllerEventMap& events)
{
    muse::mpe::ControllerChangeEventList controllers;

    static const std::unordered_map<int, muse::mpe::ControllerChangeEvent::Type> MIDI_CC_TO_EVENT_TYPE {
        { muse::midi::MODWHEEL_CONTROLLER, muse::mpe::ControllerChangeEvent::Modulation },
        { muse::midi::SUSTAIN_PEDAL_CONTROLLER, muse::mpe::ControllerChangeEvent::SustainPedalOnOff },
    };

    const InputState& is = score()->inputState();

    for (const auto& pair : events) {
        const muse::midi::Event& e = pair.second;
        muse::mpe::ControllerChangeEvent cc;

        if (pair.first == muse::midi::Event::Opcode::PitchBend) {
            cc.type = muse::mpe::ControllerChangeEvent::PitchBend;
            cc.val = static_cast<float>(e.pitchBend14()) / 16383.f;
        } else {
            cc.type = muse::value(MIDI_CC_TO_EVENT_TYPE, e.index(), muse::mpe::ControllerChangeEvent::Undefined);
            cc.val = static_cast<float>(e.data()) / 127.f;
        }

        if (cc.type != muse::mpe::ControllerChangeEvent::Undefined) {
            cc.layerIdx = static_cast<muse::mpe::layer_idx_t>(is.track());
            controllers.push_back(cc);
        }
    }

    playbackController()->triggerControllers(controllers, is.staffIdx(), is.tick().ticks());
}

void NotationMidiInput::releasePlayingNotes(const std::vector<int>& pitches)
{
    std::vector<const EngravingItem*> notesOff;
    std::vector<Note*> notesToDelete;

    const staff_idx_t staffIdx = score()->inputState().staffIdx();
    const bool useWrittenPitch = configuration()->midiUseWrittenPitch().val;

    for (int pitch : pitches) {
        const NoteVal nval = NoteInput::noteVal(score(), pitch, staffIdx, useWrittenPitch);

        auto it = m_playingNotes.find(nval.pitch);
        if (it == m_playingNotes.end()) {
            continue;
        }

        Note* note = it->second.note;
        note->setUserVelocity(0);

        notesOff.push_back(note);

        if (it->second.isPreview) {
            notesToDelete.push_back(note);
        }

        m_playingNotes.erase(it);
    }

    playbackController()->playElements(notesOff, makeNoteOffParams(), true /*isMidi*/);
    muse::DeleteAll(notesToDelete);
}

void NotationMidiInput::enableMetronome()
{
    bool metronomeEnabled = configuration()->isMetronomeEnabled();
    if (metronomeEnabled) {
        return;
    }

    commandsDispatcher()->dispatch(mu::playback::ToggleMetronomeCommand {});
    m_shouldDisableMetronome = true;
}

void NotationMidiInput::disableMetronome()
{
    if (!m_shouldDisableMetronome) {
        return;
    }

    commandsDispatcher()->dispatch(mu::playback::ToggleMetronomeCommand {});

    m_shouldDisableMetronome = false;
}

bool NotationMidiInput::isRealtimeTimerActive() const
{
    return m_realtimeTimer && m_realtimeTimer->isActive();
}

void NotationMidiInput::runRealtime()
{
    startTimer(m_realtimeTimer, configuration()->delayBetweenNotesInRealTimeModeMilliseconds(),
               [this]() { doRealtimeAdvance(); }, false);
}

void NotationMidiInput::stopRealtime()
{
    if (m_realtimeTimer) {
        m_realtimeTimer->stop();
    }
}

void NotationMidiInput::doRealtimeAdvance()
{
    if (!isRealtime() || !isNoteInputMode() || (!m_allowRealtimeRests && m_activeMidiPitches.empty())) {
        if (isRealtimeTimerActive()) {
            stopRealtime();
        }

        disableMetronome();

        m_allowRealtimeRests = true;
        return;
    }

    const InputState& is = m_getScore->score()->inputState();
    playbackController()->playMetronome(is.tick().ticks());

    startTimer(m_realtimeAdvanceTimer, 100, [this]() {
        m_undoStack->transaction(muse::TranslatableString("undoableAction", "Realtime advance"), [this](Transaction& tx) {
            NoteInput::realtimeAdvance(tx, score(), configuration()->midiUseWrittenPitch().val, m_activeMidiPitches);
        });
    }, true);

    if (isRealtimeManual()) {
        int metronomeDuration = 500;
        startTimer(m_disableMetronomeTimer, metronomeDuration, [this]() {
            disableMetronome();
        }, true);
    }
}

void NotationMidiInput::doExtendCurrentNote()
{
    if (!isNoteInputMode() || isRealtimeTimerActive()) {
        return;
    }

    m_allowRealtimeRests = false;
    runRealtime();
    doRealtimeAdvance();
}

NoteInputMethod NotationMidiInput::noteInputMethod() const
{
    return m_notationInteraction->noteInput()->state().noteEntryMethod();
}

bool NotationMidiInput::isRealtime() const
{
    return isRealtimeAuto() || isRealtimeManual();
}

bool NotationMidiInput::isRealtimeAuto() const
{
    return noteInputMethod() == NoteInputMethod::REALTIME_AUTO;
}

bool NotationMidiInput::isRealtimeManual() const
{
    return noteInputMethod() == NoteInputMethod::REALTIME_MANUAL;
}

bool NotationMidiInput::isInputByDuration() const
{
    return noteInputMethod() == NoteInputMethod::BY_DURATION;
}

bool NotationMidiInput::isNoteInputMode() const
{
    return m_notationInteraction->noteInput()->isNoteInputMode();
}

void NotationMidiInput::armRecording()
{
    if (m_recordState != RecordingModeState::Inactive) {
        return;
    }
    m_recordedNotes.clear();
    m_recordingActiveNotes.clear();
    m_playingNotes.clear();
    m_eventsQueue.clear();

    if (!configuration()->isMetronomeEnabled()) {
        enableMetronome();
    }
    if (!configuration()->isCountInEnabled()) {
        commandsDispatcher()->dispatch(mu::playback::ToggleCountInCommand::id);
        m_shouldDisableCountIn = true;
    } else {
        m_shouldDisableCountIn = false;
    }

    Score* sc = score();
    int startTick = 0;
    staff_idx_t recStaff = 0;
    if (sc) {
        if (sc->inputState().staffIdx() != muse::nidx && sc->inputState().staffIdx() < sc->nstaves()) {
            recStaff = sc->inputState().staffIdx();
        } else if (sc->selection().element()) {
            recStaff = sc->selection().element()->staffIdx();
        }
        if (recStaff == muse::nidx || recStaff >= sc->nstaves()) {
            recStaff = 0;
        }

        if (sc->inputState().tick().ticks() >= 0) {
            startTick = sc->inputState().tick().ticks();
        } else if (sc->selection().activeSegment()) {
            startTick = sc->selection().activeSegment()->tick().ticks();
        }

        Measure* m = sc->tick2measure(Fraction::fromTicks(std::max(0, startTick)));
        if (m) {
            startTick = m->tick().ticks();
            int globalMeasureIdx = 0;
            for (Measure* curM = sc->firstMeasure(); curM && curM != m; curM = curM->nextMeasure()) {
                ++globalMeasureIdx;
            }
            playbackController()->seekBeat(globalMeasureIdx, 0, false);
        }
        if (m_notationInteraction) {
            m_notationInteraction->clearSelection();
        }
    }
    m_recordingStaffIdx = recStaff;
    m_recordingStartTick = std::max(0, startTick);
    m_recordState = RecordingModeState::Armed;
    m_recordingStateChanged.notify();
    m_lastPlaybackTick = m_recordingStartTick;
    m_lastPlaybackSecs = sc ? static_cast<double>(sc->utick2utime(m_recordingStartTick)) : 0.0;
    m_recordElapsedTimer.start();
    double startSecsAtRecord = sc ? static_cast<double>(sc->utick2utime(m_recordingStartTick)) : 0.0;
    playbackController()->playbackPositionChanged().onReceive(this, [this, startSecsAtRecord](muse::audio::secs_t secs) {
        double curSecs = static_cast<double>(secs);
        if (m_recordState == RecordingModeState::Armed) {
            // Once count-in finishes, playback clock passes the recording start tick (curSecs > startSecsAtRecord + 0.005)
            if (curSecs > startSecsAtRecord + 0.005 && curSecs < startSecsAtRecord + 0.5) {
                m_recordState = RecordingModeState::Recording;
                m_lastPlaybackTick = m_recordingStartTick;
                m_recordElapsedTimer.start();
                // Account for the exact sub-beat fraction already elapsed since the start of the measure
                double initialOffsetMs = (curSecs - startSecsAtRecord) * 1000.0;
                if (initialOffsetMs > 0.0 && initialOffsetMs < 500.0) {
                    m_recordBasePlaybackSecs = initialOffsetMs / 1000.0;
                }
                // Re-trigger any held first note(s) that started just before count-in ended
                // so the playback engine transition does not cut off the first note's audio preview!
                if (!m_playingNotes.empty()) {
                    std::vector<const EngravingItem*> heldElems;
                    for (const auto& [pitch, pInfo] : m_playingNotes) {
                        if (pInfo.note) {
                            heldElems.push_back(pInfo.note);
                        }
                    }
                    if (!heldElems.empty()) {
                        auto playParams = makeNoteOnParams(true);
                        playParams.flushSound = false;
                        playbackController()->playElements(heldElems, playParams, true);
                    }
                }
            }
        }

        if (m_recordState == RecordingModeState::Recording) {
            if (Score* curSc = score()) {
                double totalSecs = static_cast<double>(curSc->utick2utime(curSc->repeatList().ticks()));
                if (totalSecs > 0.0 && curSecs >= totalSecs - 0.02) {
                    QTimer::singleShot(0, [this]() {
                        if (m_recordState != RecordingModeState::Inactive) {
                            stopRecording();
                        }
                    });
                }
            }
        }
        m_lastPlaybackSecs = curSecs;
    }, Asyncable::Mode::SetReplace);

    if (!playbackController()->isPlaying()) {
        commandsDispatcher()->dispatch(mu::playback::TogglePlayCommand::id);
    }

    playbackController()->isPlayingChanged().onReceive(this, [this](bool) {
        if (!playbackController()->isPlaying() && m_recordState != RecordingModeState::Inactive) {
            QTimer::singleShot(0, [this]() {
                if (m_recordState != RecordingModeState::Inactive) {
                    stopRecording();
                }
            });
        }
    }, Asyncable::Mode::SetReplace);
}

namespace {
int s_lastGridIndex = 2; // 1/16
bool s_lastTriplets = false;
bool s_lastRegroupRhythms = true;
bool s_lastDeSwing = false;
bool s_lastPreserveVelocity = false;
bool s_lastGenerateDynamics = false;
int s_lastLatencyMs = -1; // auto-detected on first open
int s_lastSplitIndex = 0; // No split (active staff only)
int s_lastVoiceModeIndex = 1; // Chords only for pitched staves
int s_lastDrumVoiceModeIndex = 0; // Auto polyphony (2 voices) for drum staves
}

void NotationMidiInput::stopRecording()
{
    if (m_recordState == RecordingModeState::Inactive) {
        return;
    }

    RecordingModeState prevState = m_recordState;
    m_recordState = RecordingModeState::Inactive;
    m_recordingStateChanged.notify();

    Score* sc = score();
    if (prevState == RecordingModeState::Recording && sc) {
        double elapsedSecs = m_recordBasePlaybackSecs + (m_recordElapsedTimer.isValid() ? (m_recordElapsedTimer.elapsed() / 1000.0) : 0.0);
        double beatsPerSec = sc->tempo(Fraction::fromTicks(m_recordingStartTick)).val;
        int totalTicks = static_cast<int>(std::round(elapsedSecs * beatsPerSec * Constants::DIVISION));
        int endTick = m_recordingStartTick + std::max(0, totalTicks);
        for (const auto& [pitch, activeNote] : m_recordingActiveNotes) {
            int dTick = std::max(1, endTick - activeNote.startTick);
            m_recordedNotes.push_back({ pitch, activeNote.velocity, activeNote.startTick, dTick });
        }
        m_recordingActiveNotes.clear();
    }

    if (prevState == RecordingModeState::Recording && sc && !m_recordedNotes.empty()) {
        if (playbackController()->isPlaying()) {
            commandsDispatcher()->dispatch(mu::playback::StopCommand::id);
        }

        int measureTicks = 1920;
        Measure* startMeasure = sc->tick2measure(Fraction::fromTicks(m_recordingStartTick));
        if (startMeasure && startMeasure->ticks().ticks() > 0) {
            measureTicks = startMeasure->ticks().ticks();
        }
        unsigned int bufSize = 0;
        unsigned int smpRate = 0;
        int autoLatencyMs = 20;
        if (auto audioCfg = muse::modularity::globalIoc()->resolve<muse::audio::IAudioConfiguration>("notation")) {
            bufSize = audioCfg->driverBufferSize();
            smpRate = audioCfg->sampleRate();
            if (bufSize > 0 && smpRate > 0) {
                double twoPeriodsMs = (static_cast<double>(bufSize) / static_cast<double>(smpRate)) * 2000.0;
                autoLatencyMs = static_cast<int>(std::round(twoPeriodsMs));
            }
        }
        static unsigned int s_lastBufSize = 0;
        if (s_lastLatencyMs < 0 || s_lastBufSize != bufSize) {
            s_lastLatencyMs = autoLatencyMs;
            s_lastBufSize = bufSize;
        }
        staff_idx_t recStaffCheck = m_recordingStaffIdx;
        if (recStaffCheck == muse::nidx || recStaffCheck >= sc->nstaves()) {
            recStaffCheck = 0;
        }
        Staff* recStaffObj = sc->staff(recStaffCheck);
        Part* recPart = recStaffObj ? recStaffObj->part() : nullptr;
        const bool isPartMultiStaff = (recPart && recPart->nstaves() >= 2);

        m_pendingMeasureTicks = measureTicks;

        MidiQuantizeDialogRequest req;
        req.tsNum = startMeasure ? startMeasure->timesig().numerator() : 4;
        req.tsDenom = startMeasure ? startMeasure->timesig().denominator() : 4;
        req.gridIndex = s_lastGridIndex;
        req.allowTriplets = s_lastTriplets;
        req.regroupRhythms = s_lastRegroupRhythms;
        req.deSwing = s_lastDeSwing;
        req.preserveVelocity = s_lastPreserveVelocity;
        req.generateDynamics = s_lastGenerateDynamics;
        req.latencyMs = s_lastLatencyMs;
        req.bufSize = static_cast<int>(bufSize);
        req.smpRate = static_cast<int>(smpRate);
        req.showSplitOption = isPartMultiStaff;
        req.splitIndex = s_lastSplitIndex;
        const bool isDrumStaffStop = (recStaffObj && recStaffObj->isDrumStaff(Fraction::fromTicks(m_recordingStartTick)));
        req.voiceModeIndex = isDrumStaffStop ? s_lastDrumVoiceModeIndex : s_lastVoiceModeIndex;

        m_quantizeDialogChannel.send(req);
        return;
    }

    if (m_shouldDisableCountIn && configuration()->isCountInEnabled()) {
        commandsDispatcher()->dispatch(mu::playback::ToggleCountInCommand::id);
    }
    m_shouldDisableCountIn = false;
    if (m_shouldDisableMetronome) {
        disableMetronome();
        m_shouldDisableMetronome = false;
    }
}

void NotationMidiInput::cancelQuantization()
{
    m_recordedNotes.clear();
    m_playingNotes.clear();
    if (m_shouldDisableCountIn && configuration()->isCountInEnabled()) {
        commandsDispatcher()->dispatch(mu::playback::ToggleCountInCommand::id);
    }
    m_shouldDisableCountIn = false;
    if (m_shouldDisableMetronome) {
        disableMetronome();
        m_shouldDisableMetronome = false;
    }
}

void NotationMidiInput::applyQuantizationResult(const QString& jsonResult)
{
    Score* sc = score();
    if (!sc || m_recordedNotes.empty()) {
        cancelQuantization();
        return;
    }

    int gridTicks = 120;
    bool allowTriplets = false;
    bool regroupRhythms = true;
    bool deSwing = false;
    bool preserveVelocity = false;
    bool generateDynamics = false;
    int latencyMs = 20;
    int splitPitch = -1;
    mu::engraving::VoiceSeparationMode voiceMode = mu::engraving::VoiceSeparationMode::AutoPolyphony;

    QJsonDocument doc = QJsonDocument::fromJson(jsonResult.toUtf8());
    if (doc.isObject()) {
        QJsonObject obj = doc.object();
        s_lastGridIndex = obj.value("gridIndex").toInt(s_lastGridIndex);
        gridTicks = obj.value("gridTicks").toInt(120);
        s_lastTriplets = obj.value("allowTriplets").toBool(s_lastTriplets);
        allowTriplets = s_lastTriplets;
        s_lastRegroupRhythms = obj.value("regroupRhythms").toBool(s_lastRegroupRhythms);
        regroupRhythms = s_lastRegroupRhythms;
        s_lastDeSwing = obj.value("deSwing").toBool(s_lastDeSwing);
        deSwing = s_lastDeSwing;
        s_lastPreserveVelocity = obj.value("preserveVelocity").toBool(s_lastPreserveVelocity);
        preserveVelocity = s_lastPreserveVelocity;
        s_lastGenerateDynamics = obj.value("generateDynamics").toBool(s_lastGenerateDynamics);
        generateDynamics = s_lastGenerateDynamics;
        s_lastLatencyMs = obj.value("latencyMs").toInt(s_lastLatencyMs);
        latencyMs = s_lastLatencyMs;
        s_lastSplitIndex = obj.value("splitIndex").toInt(s_lastSplitIndex);
        splitPitch = obj.value("splitPitch").toInt(-1);
        Staff* applyStaffObj = sc->staff((m_recordingStaffIdx == muse::nidx
                                          || m_recordingStaffIdx >= sc->nstaves()) ? 0 : m_recordingStaffIdx);
        const bool isDrumStaffApply = (applyStaffObj && applyStaffObj->isDrumStaff(Fraction::fromTicks(m_recordingStartTick)));
        if (isDrumStaffApply) {
            s_lastDrumVoiceModeIndex = obj.value("voiceModeIndex").toInt(s_lastDrumVoiceModeIndex);
        } else {
            s_lastVoiceModeIndex = obj.value("voiceModeIndex").toInt(s_lastVoiceModeIndex);
        }
        voiceMode = static_cast<mu::engraving::VoiceSeparationMode>(obj.value("voiceMode").toInt(isDrumStaffApply ? 0 : 1));
    }

    int measureTicks = m_pendingMeasureTicks;
    staff_idx_t recStaffCheck = m_recordingStaffIdx;
    if (recStaffCheck == muse::nidx || recStaffCheck >= sc->nstaves()) {
        recStaffCheck = 0;
    }
    Staff* recStaffObj = sc->staff(recStaffCheck);
    Part* recPart = recStaffObj ? recStaffObj->part() : nullptr;
    const bool isPartMultiStaff = (recPart && recPart->nstaves() >= 2);
    {
        double beatsPerSecLat = sc->tempo(Fraction::fromTicks(m_recordingStartTick)).val;
        int latencyTicks = static_cast<int>(std::round((latencyMs / 1000.0) * beatsPerSecLat * Constants::DIVISION));
        std::vector<mu::engraving::RecordedNote> compensatedNotes = m_recordedNotes;
        for (auto& rn : compensatedNotes) {
            rn.startTick = std::max(m_recordingStartTick, rn.startTick - latencyTicks);
        }
        staff_idx_t staffIdx = m_recordingStaffIdx;
        if (staffIdx == muse::nidx || staffIdx >= sc->nstaves()) {
            staffIdx = 0;
        }

        const bool isGrandStaff = isPartMultiStaff;

        sc->startCmd(TranslatableString("undoableAction", "Record MIDI in real time"));

        if (isGrandStaff && recPart && splitPitch >= 0) {
            staff_idx_t upperStaffIdx = recPart->staff(0)->idx();
            staff_idx_t lowerStaffIdx = upperStaffIdx + 1;
            std::vector<mu::engraving::RecordedNote> upperNotes;
            std::vector<mu::engraving::RecordedNote> lowerNotes;

            // Split notes unconditionally between upper and lower staves at the selected splitPitch:
            for (const auto& rn : compensatedNotes) {
                if (rn.pitch >= splitPitch) {
                    upperNotes.push_back(rn);
                } else {
                    lowerNotes.push_back(rn);
                }
            }

            if (!upperNotes.empty()) {
                auto upperChords = mu::engraving::MidiRecorder::analyzeAndQuantize(upperNotes, gridTicks, measureTicks, allowTriplets,
                                                                                   voiceMode, false, deSwing);
                mu::engraving::MidiRecorder::writeToScore(sc, upperStaffIdx, m_recordingStartTick, upperChords, false, preserveVelocity,
                                                          generateDynamics);
            }
            if (!lowerNotes.empty()) {
                auto lowerChords = mu::engraving::MidiRecorder::analyzeAndQuantize(lowerNotes, gridTicks, measureTicks, allowTriplets,
                                                                                   voiceMode, false, deSwing);
                mu::engraving::MidiRecorder::writeToScore(sc, lowerStaffIdx, m_recordingStartTick, lowerChords, false, preserveVelocity,
                                                          false);
            }
        } else {
            const bool isDrumStaff = (recStaffObj && recStaffObj->isDrumStaff(Fraction::fromTicks(m_recordingStartTick)));
            std::vector<mu::engraving::QuantizedChord> chords
                =mu::engraving::MidiRecorder::analyzeAndQuantize(compensatedNotes, gridTicks, measureTicks, allowTriplets, voiceMode,
                                                                 isDrumStaff, deSwing);
            mu::engraving::MidiRecorder::writeToScore(sc, staffIdx, m_recordingStartTick, chords, isDrumStaff, preserveVelocity,
                                                      generateDynamics);
        }
        size_t measuresBefore = sc->nmeasures();
        int maxRecordedEndTick = m_recordingStartTick + measureTicks;
        for (const auto& rn : compensatedNotes) {
            maxRecordedEndTick = std::max(maxRecordedEndTick, rn.startTick + rn.durationTicks);
        }

        sc->deselectAll();
        sc->endCmd();
        if (sc->nmeasures() > measuresBefore) {
            sc->setLayoutAll();
        } else {
            sc->setLayout(Fraction::fromTicks(m_recordingStartTick), Fraction::fromTicks(maxRecordedEndTick), 0,
                          sc->nstaves() > 0 ? sc->nstaves() - 1 : 0);
        }
        sc->update();
        if (m_notationInteraction) {
            m_notationInteraction->selectionChanged().notify();
        }
        sc->setLayoutAll();
        sc->update();
        if (m_notationInteraction) {
            m_notationInteraction->selectionChanged().notify();
        }
    }
    if (playbackController()->isPlaying()) {
        commandsDispatcher()->dispatch(mu::playback::StopCommand::id);
    }

    disableMetronome();

    if (m_shouldDisableCountIn || configuration()->isCountInEnabled()) {
        commandsDispatcher()->dispatch(mu::playback::ToggleCountInCommand::id);
        m_shouldDisableCountIn = false;
    }
}
