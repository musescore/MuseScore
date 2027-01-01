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

    startNoteInputIfNeed();
    bool isNoteInput = isNoteInputMode();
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
        playbackController()->playElements(elements, makeNoteOnParams(useDurationAndVelocity), true);

        if (isNoteInput && useDurationAndVelocity) {
            // The MIDI velocity is only needed to render the note-on event above.
            // Don't keep it in the score: otherwise it is copied to new notes
            // when the held note gets tied/regrouped in real-time input (see #35745)
            for (const Note* note : notesOn) {
                const_cast<Note*>(note)->setUserVelocity(0);
            }
        }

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
        if (!playbackController()->isPlaying()
            && m_notationInteraction->selection()->elementsSelected(NOTE_REST_TYPES) && containsNoteOn()) {
            m_notationInteraction->noteInput()->startNoteInput(configuration()->defaultNoteInputMethod());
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
        // e.g. a waiting tuplet that doesn't fit
        m_notationInteraction->showError(m_undoStack->commitChanges());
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
    const InputState& inputState = score->inputState();
    const engraving::DummyParentOr<Segment> seg = engraving::parentOrDummy(inputState.lastSegment(), score->dummy());

    Chord* chord = engraving::Factory::createChord(seg);

    const ChordRest* cr = inputState.cr();
    const staff_idx_t staffIdx = cr ? engraving::track2staff(cr->track()) : 0;

    Note* note = engraving::Factory::createNote(chord);
    note->setStaffIdx(staffIdx);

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
