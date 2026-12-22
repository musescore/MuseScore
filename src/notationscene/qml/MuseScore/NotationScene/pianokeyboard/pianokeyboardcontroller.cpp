/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2022 MuseScore Limited and others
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
#include "pianokeyboardcontroller.h"

#include "midi/midievent.h"

#include "notation/imasternotation.h"
#include "notation/inotation.h"
#include "notation/inotationinteraction.h" // IWYU pragma: keep
#include "notation/inotationmidiinput.h"
#include "notation/inotationnoteinput.h" // IWYU pragma: keep
#include "notation/inotationplayback.h"
#include "notation/inotationselection.h" // IWYU pragma: keep

using namespace mu::notation;
using namespace muse::midi;

PianoKeyboardController::PianoKeyboardController(const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx)
{
}

void PianoKeyboardController::init()
{
    onNotationChanged();

    context()->currentNotationChanged().onNotify(this, [this]() {
        onNotationChanged();
    });

    context()->masterNotationChanged().onNotify(this, [this]() {
        refreshPlaybackKeys();
    });

    playbackController()->isPlayingChanged().onReceive(this, [this](bool isPlaying) {
        onIsPlayingChanged(isPlaying);
    });

    playbackController()->playbackPositionChanged().onReceive(this, [this](muse::audio::secs_t position) {
        onPlaybackPositionChanged(position);
    });

    playbackController()->audibleInstrumentTrackIdsChanged().onNotify(this, [this]() {
        refreshPlaybackKeys();
    });

    onIsPlayingChanged(playbackController()->isPlaying());
}

void PianoKeyboardController::setPlaybackTrackingEnabled(bool enabled)
{
    if (m_isPlaybackTrackingEnabled == enabled) {
        return;
    }

    m_isPlaybackTrackingEnabled = enabled;

    if (!enabled) {
        m_playbackKeys.reset();
        return;
    }

    refreshPlaybackKeys();
}

KeyState PianoKeyboardController::keyState(piano_key_t key) const
{
    if (m_pressedKey == key || (key <= engraving::MAX_PITCH && m_playbackKeys.test(key))) {
        return KeyState::Played;
    }

    if (m_keys.find(key) != m_keys.cend()) {
        return KeyState::Selected;
    }

    if (m_otherNotesInChord.find(key) != m_otherNotesInChord.cend()) {
        return KeyState::OtherInSelectedChord;
    }

    return KeyState::None;
}

muse::async::Notification PianoKeyboardController::keyStatesChanged() const
{
    return m_keyStatesChanged;
}

bool PianoKeyboardController::isFromMidi() const
{
    return m_isFromMidi;
}

std::optional<piano_key_t> PianoKeyboardController::pressedKey() const
{
    return m_pressedKey;
}

void PianoKeyboardController::setPressedKey(std::optional<piano_key_t> key)
{
    if (m_pressedKey == key) {
        return;
    }

    if (m_pressedKey.has_value()) {
        sendNoteOff(m_pressedKey.value());
    }

    if (key.has_value()) {
        sendNoteOn(key.value());
    }

    m_pressedKey = key;
    m_keyStatesChanged.notify();
}

void PianoKeyboardController::setHoveredKey(std::optional<piano_key_t> key)
{
    if (m_hoveredKey == key) {
        return;
    }

    auto notation = currentNotation();
    if (notation && notation->interaction()->noteInput()->isNoteInputMode()) {
        if (key.has_value()) {
            notation->interaction()->showShadowNoteForMidiPitch(key.value());
        } else {
            notation->interaction()->hideShadowNote();
        }
    }

    m_hoveredKey = key;
}

void PianoKeyboardController::onNotationChanged()
{
    updateNotesKeys({}, false);

    INotationPtr notation = currentNotation();
    if (!notation) {
        return;
    }

    notation->interaction()->selectionChanged().onNotify(this, [this]() {
        INotationPtr notation = currentNotation();
        if (!notation) {
            return;
        }

        INotationSelectionPtr selection = notation->interaction()->selection();
        if (selection->isNone()) {
            updateNotesKeys({}, false);
            return;
        }

        const std::vector<mu::engraving::Note*> selectedNotes = selection->notes();
        std::vector<const Note*> notes;
        notes.reserve(selectedNotes.size());
        for (const mu::engraving::Note* note : selectedNotes) {
            notes.push_back(note);
        }

        updateNotesKeys(notes, false);
    }, Asyncable::Mode::SetReplace);

    notation->midiInput()->notesReceived().onReceive(this, [this](const std::vector<const Note*>& notes) {
        updateNotesKeys(notes, true);
    }, Asyncable::Mode::SetReplace);
}

void PianoKeyboardController::updateNotesKeys(const std::vector<const Note*>& receivedNotes, bool isFromMidi)
{
    std::unordered_set<piano_key_t> newKeys;
    std::unordered_set<piano_key_t> newOtherNotesInChord;

    const bool useWrittenPitch = notationConfiguration()->midiUseWrittenPitch().val;

    for (const mu::engraving::Note* note : receivedNotes) {
        newKeys.insert(static_cast<piano_key_t>(useWrittenPitch ? note->epitch() : note->ppitch()));
        for (const mu::engraving::Note* otherNote : note->chord()->notes()) {
            newOtherNotesInChord.insert(static_cast<piano_key_t>(useWrittenPitch ? otherNote->epitch() : otherNote->ppitch()));
        }
    }

    if (newKeys == m_keys
        && newOtherNotesInChord == m_otherNotesInChord
        && isFromMidi == m_isFromMidi) {
        return;
    }

    m_keys = std::move(newKeys);
    m_otherNotesInChord = std::move(newOtherNotesInChord);
    m_isFromMidi = isFromMidi;
    m_keyStatesChanged.notify();
}

void PianoKeyboardController::onIsPlayingChanged(bool isPlaying)
{
    if (m_isPlaying == isPlaying) {
        return;
    }

    m_isPlaying = isPlaying;
    m_lastPlaybackPosition.reset();

    if (!isPlaying) {
        m_isWaitingForCountIn = false;
        m_countInStartPosition.reset();
        setPlaybackKeys({});
        return;
    }

    m_isWaitingForCountIn = notationConfiguration()->isCountInEnabled();
    if (m_isWaitingForCountIn) {
        m_countInStartPosition = playbackController()->playbackPosition();
    }

    refreshPlaybackKeys();
}

void PianoKeyboardController::onPlaybackPositionChanged(muse::audio::secs_t position)
{
    if (!m_isPlaying) {
        return;
    }

    if (m_isWaitingForCountIn) {
        if (m_countInStartPosition == position) {
            return;
        }

        m_isWaitingForCountIn = false;
        m_countInStartPosition.reset();
    }

    updatePlaybackKeys(position);
}

void PianoKeyboardController::refreshPlaybackKeys()
{
    if (!m_isPlaybackTrackingEnabled || !m_isPlaying || m_isWaitingForCountIn) {
        return;
    }

    updatePlaybackKeys(playbackController()->playbackPosition(), true);
}

void PianoKeyboardController::updatePlaybackKeys(muse::audio::secs_t position, bool force)
{
    if (!m_isPlaybackTrackingEnabled || (!force && m_lastPlaybackPosition == position)) {
        return;
    }

    m_lastPlaybackPosition = position;

    IMasterNotationPtr masterNotation = context()->masterNotation();
    PitchSet playbackKeys;
    if (masterNotation) {
        playbackKeys = masterNotation->playback()->soundingPitches(position, playbackController()->audibleInstrumentTrackIds());
    }

    setPlaybackKeys(playbackKeys);
}

void PianoKeyboardController::setPlaybackKeys(const PitchSet& keys)
{
    if (m_playbackKeys == keys) {
        return;
    }

    m_playbackKeys = keys;
    m_keyStatesChanged.notify();
}

void PianoKeyboardController::sendNoteOn(piano_key_t key)
{
    auto notation = currentNotation();
    if (!notation) {
        return;
    }

    muse::midi::Event ev;
    ev.setMessageType(muse::midi::Event::MessageType::ChannelVoice10);
    ev.setOpcode(muse::midi::Event::Opcode::NoteOn);
    ev.setNote(key);
    ev.setVelocity7(80);

    notation->midiInput()->onMidiEventReceived(ev);
}

void PianoKeyboardController::sendNoteOff(piano_key_t key)
{
    auto notation = currentNotation();
    if (!notation) {
        return;
    }

    muse::midi::Event ev;
    ev.setMessageType(muse::midi::Event::MessageType::ChannelVoice10);
    ev.setOpcode(muse::midi::Event::Opcode::NoteOff);
    ev.setNote(key);

    notation->midiInput()->onMidiEventReceived(ev);
}

INotationPtr PianoKeyboardController::currentNotation() const
{
    return context()->currentNotation();
}
