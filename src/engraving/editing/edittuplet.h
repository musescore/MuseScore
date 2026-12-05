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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <vector>

#include "global/types/ret.h"

#include "../dom/tuplet.h"

namespace mu::engraving {
class ChordRest;
class Fraction;
class Score;
class Segment;
class TDuration;
class Transaction;

class EditTuplet
{
public:
    // Tuplets on the selected chords/rests that use their durations as the subdivision (3:2 on a quarter: 3 quarters
    // in the time of 2). Tuplets that don't fit are left out, and so are measure rests; fails with
    // EditError::NO_SPACE_FOR_TUPLET if none does
    static muse::Ret checkAddTupletsWithSelectedDurations(const Score* score, const Fraction& ratio);

    // Divides each selected chord/rest into a tuplet (3:2 on a quarter: 3 eighths in the time of a quarter). Keeps a range
    // selection, otherwise selects the start of the first tuplet. Returns the tuplets in score order
    // With TupletSelectedDuration::SUBDIVISION, call checkAddTupletsWithSelectedDurations() first, so that a message
    // shows if no tuplet fits
    static std::vector<Tuplet*> addTuplets(Transaction& tx, Score* score, const Fraction& ratio, TupletNumberType numberType,
                                           TupletBracketType bracketType, bool autoBaseLen,
                                           TupletSelectedDuration selectedDurationAs = TupletSelectedDuration::TUPLET_LENGTH);

    // Adds a tuplet at the input position, like addTuplets() does for the selection (in Insert input, inserting its time
    // first: NoteInput::insertTuplet()), and selects where input continues in it. Fails the transaction if it can't
    static Tuplet* addTupletAtInputPosition(Transaction& tx, Score* score, const Fraction& ratio, TupletNumberType numberType,
                                            TupletBracketType bracketType, bool autoBaseLen,
                                            TupletSelectedDuration selectedDurationAs = TupletSelectedDuration::TUPLET_LENGTH);

    // Creates a tuplet of ratio.denominator() * baseLen, starting at destinationChordRest and replacing everything in that
    // time in its track. The tuplet can be longer or shorter than destinationChordRest, but must not cross a barline or
    // the end of a parent tuplet
    static Tuplet* addTuplet(Transaction& tx, Score* score, ChordRest* destinationChordRest, const Fraction& ratio,
                             const TDuration& baseLen, TupletNumberType numberType, TupletBracketType bracketType);
    // The same, with destinationChordRest's duration divided into ratio.denominator() parts as the base length
    static Tuplet* addTuplet(Transaction& tx, Score* score, ChordRest* destinationChordRest, Fraction ratio, TupletNumberType numberType,
                             TupletBracketType bracketType);

    // Whether addTuplet() can create a tuplet with this ratio and base length at chordRest
    static bool canAddTuplet(const ChordRest* chordRest, const Fraction& ratio, const TDuration& baseLen);
    // The same at segment in track, where no chord/rest of the track may start: an empty voice, or inside a longer
    // chord/rest
    static bool canAddTuplet(const Segment* segment, track_idx_t track, const Fraction& ratio, const TDuration& baseLen);
    // Where a tuplet of ratio.denominator() * baseLen that starts at chordRest ends
    static Fraction tupletEndTick(const ChordRest* chordRest, const Fraction& ratio, const TDuration& baseLen);

    // Replaces chordRest with tuplet, which must be set up already, filling it with a copy of chordRest and rests
    static void createTuplet(Transaction& tx, Score* score, ChordRest* chordRest, Tuplet* tuplet);
    // Removes tuplet with everything in it, optionally leaving a rest in its place
    static void deleteTuplet(Transaction& tx, Score* score, Tuplet* tuplet, bool replaceWithRest);
};
}
