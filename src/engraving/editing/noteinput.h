/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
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

#include <optional>
#include <set>
#include <vector>
#include <utility>

#include "global/types/ret.h"
#include "draw/types/geometry.h"

#include "../types/types.h"

namespace mu::engraving {
class Chord;
class ChordRest;
class Fraction;
class InputState;
class Note;
class Score;
class Segment;
class TDuration;
class Transaction;
class Tuplet;

struct NoteVal;
struct PendingTuplet;
struct Position;

enum class AccidentalType : unsigned char;
enum class TupletNumberType : unsigned char;
enum class SymId;

struct NoteInputParams {
    int step = 0;
    int drumPitch = -1;
};

// the tuplet waiting at the input position
struct TupletPreview {
    struct Level {
        Fraction ratio;
        TupletNumberType numberType {};
        // in score time
        Fraction ticks;
    };

    Fraction tick;
    // from the outermost to the innermost
    std::vector<Level> levels;
    // for the outermost: the time to the barline or the end of the enclosing tuplet
    Fraction space;
    bool fits = true;
    // sized when asked for (By note name), so its length is known
    bool sized = false;
};

class NoteInput
{
public:
    //! NOTE: Methods related to entering notes/rests into the score.

    static bool resolveNoteInputParams(const Score* score, int note, bool addFlag, NoteInputParams& out);

    static NoteVal noteVal(const Score* score, int pitch, staff_idx_t staffIdx, bool allowTransposition);
    static NoteVal noteValForPosition(const Score* score, Position pos, AccidentalType at, bool& error);

    static Note* addNote(Transaction& tx, Score* score, Chord* chord, const NoteVal& noteVal, bool forceAccidental = false,
                         const std::set<SymId>& articulationIds = {}, InputState* externalInputState = nullptr);
    static Note* addNoteToTiedChord(Transaction& tx, Score* score, Chord* chord, const NoteVal& noteVal, bool forceAccidental = false,
                                    const std::set<SymId>& articulationIds = {});

    static Note* addPitch(Transaction& tx, Score* score, NoteVal& nval, bool addFlag, InputState* externalInputState = nullptr);
    static Note* addPitchToChord(Transaction& tx, Score* score, NoteVal& nval, Chord* chord, InputState* externalInputState = nullptr,
                                 bool forceAccidental = false);

    static Note* addMidiPitch(Transaction& tx, Score* score, int pitch, bool addFlag, bool allowTransposition);
    static void repeatChord(Transaction& tx, Score* score, const Chord* chord);
    static Note* addTiedMidiPitch(Transaction& tx, Score* score, int pitch, bool addFlag, Chord* prevChord, bool allowTransposition);

    static std::pair<Note*, Note*> repitchReplaceNote(Transaction& tx, Score* score, Chord* chord, const NoteVal& nval,
                                                      bool forceAccidental = false);

    static muse::Ret putNote(Transaction& tx, Score* score, const muse::PointF& pos, bool replace, bool insert);
    static muse::Ret putNote(Transaction& tx, Score* score, const Position& pos, bool replace);
    static muse::Ret repitchNote(Transaction& tx, Score* score, const Position& pos, bool replace);
    static muse::Ret insertChordByInsertingTime(Transaction& tx, Score* score, const Position& pos);
    static Segment* insertTime(Transaction& tx, Score* score, Segment* seg, const Fraction& len);

    static void truncateChordRest(Transaction& tx, Score* score, ChordRest* cr, const Fraction& tick, bool fillWithRest);

    static void nextInputPos(Transaction& tx, Score* score, const ChordRest* cr, bool doSelect);

    // Command entry points
    static void addPitch(Transaction& tx, Score* score, const NoteInputParams& params, bool addFlag, bool insert);
    static void addPitch(Transaction& tx, Score* score, int step, bool addFlag, bool insert);
    static void addFret(Transaction& tx, Score* score, int fret);

    static bool putNoteRemovesMeasureRepeat(Score* score, const muse::PointF& pos);
    static bool addPitchRemovesMeasureRepeat(Score* score, bool addFlag);
    static bool addFretRemovesMeasureRepeat(Score* score);
    static bool insertTupletRemovesMeasureRepeat(Score* score);

    static void setDuration(Transaction& tx, Score* score, DurationType duration);
    static muse::Ret setPendingTuplet(Score* score, PendingTuplet pending);
    static void cancelPendingTuplet(Score* score, bool allLevels = false);
    static bool pendingTupletFitsHere(const Score* score);
    static bool addPendingTupletForNote(Transaction& tx, Score* score, int pitch);
    static Tuplet* insertTuplet(Transaction& tx, Score* score, const PendingTuplet& tuplet);
    static std::optional<TupletPreview> tupletPreview(const Score* score);
    static void useSelectedNoteForRhythm(Score* score);
    static void toggleRest(Transaction& tx, Score* score);
    static void toggleDots(Transaction& tx, Score* score, int dots, bool toggleForSelectionOnly = false);
    static void increaseDuration(Transaction& tx, Score* score);
    static void decreaseDuration(Transaction& tx, Score* score);

    static void realtimeAdvance(Transaction& tx, Score* score, bool allowTransposition, const std::vector<int>& activeMidiPitches);

private:
    //! NOTE: Shared prologue/epilogue for the setDuration/toggleRest/toggleDots commands above.
    static bool noteValueChangeAllowed(const Score* score);
    static void applyToSelection(Score* score, const TDuration& oldDuration, bool oldRest, AccidentalType oldAccidentalType,
                                 bool toggleForSelectionOnly, bool restToggle);
};
}
