/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include "dom/measure.h"
#include "dom/note.h"
#include "dom/repeatlist.h"
#include "dom/tie.h"
#include "dom/tiejumppointlist.h"

#include "playback/renderingcontext.h"

namespace mu::engraving {
struct PartiallyTiedNoteInfo {
    const RepeatSegment* repeat = nullptr;
    const Note* note = nullptr;

    bool isValid() const { return repeat && note; }
};

//! Whether the tie from the outgoing note continues across the jump to the incoming note. When the incoming note also has
//! its own full incoming tie, eg. a note after a segno which is tied from the note before the segno, the tie across
//! the jump can be broken on its own, which only the outgoing note's jump point knows (see TieJumpPoint::isShared)
inline bool tieAcrossJumpIsActive(const Note* outgoingNote, const Note* incomingNote)
{
    const Tie* incomingTie = incomingNote->tieBack();

    if ((!incomingTie)
        || (incomingTie->isPartialTie())
        || (incomingTie->startNote() == outgoingNote)) {
        return true;
    }

    for (const TieJumpPoint* jumpPoint : *outgoingNote->tieJumpPoints()) {
        if (!jumpPoint->followingNote() && (jumpPoint->note() == incomingNote)) {
            return jumpPoint->active();
        }
    }

    return true;
}

inline PartiallyTiedNoteInfo findOutgoingNoteInPreviousRepeat(const Note* incomingNote, const RenderingContext& ctx)
{
    const RepeatList& repeats = ctx.score->repeatList();
    auto currRepeatIt = repeats.findRepeatSegmentFromUTick(ctx.nominalPositionStartTick + ctx.positionTickOffset);
    if (currRepeatIt == repeats.cbegin() || currRepeatIt == repeats.cend()) {
        return PartiallyTiedNoteInfo();
    }

    if (ctx.nominalPositionStartTick + ctx.positionTickOffset != (*currRepeatIt)->utick) {
        return PartiallyTiedNoteInfo(); // the incoming note is not the first note in this repeat
    }

    auto prevRepeatIt = std::prev(currRepeatIt);
    const RepeatSegment* prevRepeat = (*prevRepeatIt);
    const Measure* lastMeasure = prevRepeat->lastMeasure();
    if (!lastMeasure) {
        return PartiallyTiedNoteInfo();
    }

    const ChordRest* lastChordRest = lastMeasure->lastChordRest(incomingNote->track());
    if (!lastChordRest || !lastChordRest->isChord()) {
        return PartiallyTiedNoteInfo();
    }

    const Note* outgoingNote = toChord(lastChordRest)->findNote(incomingNote->pitch());
    const Tie* tie = outgoingNote ? outgoingNote->tieFor() : nullptr;
    if (tie && tie->playSpanner() && tieAcrossJumpIsActive(outgoingNote, incomingNote)) {
        return { prevRepeat, outgoingNote };
    }

    return PartiallyTiedNoteInfo();
}

inline PartiallyTiedNoteInfo findIncomingNoteInNextRepeat(const Note* outgoingNote, const RenderingContext& ctx)
{
    const RepeatList& repeats = ctx.score->repeatList();
    auto currRepeatIt = repeats.findRepeatSegmentFromUTick(ctx.nominalPositionStartTick + ctx.positionTickOffset);
    if (currRepeatIt == repeats.cend()) {
        return PartiallyTiedNoteInfo();
    }

    const RepeatSegment* currRepeat = (*currRepeatIt);
    const int currRepeatLastTick = currRepeat->utick + currRepeat->len();
    if (ctx.nominalPositionStartTick + ctx.positionTickOffset != currRepeatLastTick - ctx.nominalDurationTicks) {
        return PartiallyTiedNoteInfo(); // the outgoing note is not the last note in this repeat
    }

    auto nextRepeatIt = std::next(currRepeatIt);
    if (nextRepeatIt == repeats.cend()) {
        return PartiallyTiedNoteInfo();
    }

    const RepeatSegment* nextRepeat = (*nextRepeatIt);
    const Measure* firstMeasure = nextRepeat->firstMeasure();
    if (!firstMeasure) {
        return PartiallyTiedNoteInfo();
    }

    const ChordRest* firstChordRest = firstMeasure->firstChordRest(outgoingNote->track());
    if (!firstChordRest || !firstChordRest->isChord()) {
        return PartiallyTiedNoteInfo();
    }

    const Note* incomingNote = toChord(firstChordRest)->findNote(outgoingNote->pitch());
    const Tie* tie = incomingNote ? incomingNote->tieBack() : nullptr;
    if (tie && tie->playSpanner() && tieAcrossJumpIsActive(outgoingNote, incomingNote)) {
        return { nextRepeat, incomingNote };
    }

    return PartiallyTiedNoteInfo();
}

inline bool notesInSameRepeat(const Score* score, const Note* note1, const Note* note2, const int tickPositionOffset)
{
    const RepeatList& repeats = score->repeatList();
    if (repeats.size() == 1) {
        return true;
    }

    const int firstNoteTick = note1->tick().ticks();
    auto repeatIt = repeats.findRepeatSegmentFromUTick(firstNoteTick + tickPositionOffset);
    if (repeatIt == repeats.end()) {
        return true;
    }

    const RepeatSegment* repeat = (*repeatIt);
    const int secondNoteTick = note2->tick().ticks();

    if (repeat->tick > secondNoteTick || repeat->endTick() <= secondNoteTick) {
        return false;
    }

    return true;
}
}
