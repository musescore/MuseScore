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

#include "async/notification.h"
#include "types/ret.h"

#include "types/noteinputtypes.h"

namespace mu::notation {
class INotationNoteInput
{
public:
    virtual ~INotationNoteInput() = default;

    virtual bool isNoteInputMode() const = 0;

    virtual const NoteInputState& state() const = 0;

    virtual void startNoteInput(NoteInputMethod method = NoteInputMethod::BY_NOTE_NAME, bool focusNotation = true) = 0;
    virtual void endNoteInput(bool resetState = false) = 0;

    virtual muse::async::Channel</*focusNotation*/ bool> noteInputStarted() const = 0;
    virtual muse::async::Notification noteInputEnded() const = 0;

    virtual bool usingNoteInputMethod(NoteInputMethod method) const = 0;
    virtual void setNoteInputMethod(NoteInputMethod method) = 0;

    virtual muse::Ret canAddNote(NoteAddingMode addingMode) const = 0;
    virtual void addNote(const NoteInputParams& params, NoteAddingMode addingMode) = 0;

    virtual void setDuration(engraving::DurationType duration) = 0;
    virtual void toggleRest() = 0;
    virtual void toggleDots(int dots) = 0;

    virtual muse::Ret canPutNote(const muse::PointF& pos) const = 0;
    virtual muse::Ret putNote(const muse::PointF& pos, bool replace, bool insert) = 0;

    virtual void removeNote(const muse::PointF& pos) = 0;

    virtual muse::Ret canAddTuplet() const = 0;
    virtual void addTuplet(const TupletOptions& options) = 0;

    // During note input, a tuplet waits for the next note (By note name) or duration (By duration and Rhythm)
    virtual bool tupletPending() const = 0;
    virtual void setPendingTuplet(const TupletOptions& options) = 0;
    virtual void cancelPendingTuplet() = 0;
    // Escape: the tuplets that waited so far don't come back with undo
    virtual void forgetPendingTuplets() = 0;
    // e.g. "Triplet waiting for a duration", or empty if no tuplet is pending
    virtual muse::String pendingTupletInfo() const = 0;

    virtual void doubleNoteInputDuration() = 0;
    virtual void halveNoteInputDuration() = 0;

    virtual void addSlur(mu::engraving::Slur* slur) = 0;
    virtual void resetSlur() = 0;

    virtual void addTie() = 0;

    virtual void addLaissezVib() = 0;

    // Used in the input-by-duration mode
    virtual void setInputNote(const NoteInputParams& params) = 0;
    virtual void setInputNotes(const engraving::NoteValList& notes) = 0;
    virtual void moveInputNotes(bool up, engraving::UpDownMode mode) = 0;

    virtual void setRestMode(bool rest) = 0;
    virtual void setAccidental(engraving::AccidentalType accidentalType) = 0;
    virtual void setArticulation(engraving::SymId articulationSymbolId) = 0;
    virtual void setDrumNote(int note) = 0;
    virtual void setCurrentVoice(engraving::voice_idx_t voiceIndex) = 0;
    virtual void setCurrentTrack(engraving::track_idx_t trackIndex) = 0;

    virtual muse::RectF cursorRect() const = 0;

    virtual muse::async::Notification noteAdded() const = 0;
    virtual muse::async::Notification stateChanged() const = 0;
};

using INotationNoteInputPtr = std::shared_ptr<INotationNoteInput>;
}
