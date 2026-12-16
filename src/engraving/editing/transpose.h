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

#include <functional>

#include "global/types/ret.h"

#include "../dom/harmony.h"
#include "../dom/interval.h"

namespace mu::engraving {
class Transaction;

class Transpose
{
public:
    /// Fails if a note could not be transposed. Warns with EditError::TRANSPOSE_NO_FRET_DIAGRAM if a fret diagram had to be
    /// cleared, because no diagram exists for its transposed chord; if a note also failed, it fails with that error instead,
    /// so that the warning is not lost.
    static muse::Ret transpose(Transaction& tx, Score* score, TransposeMode mode, TransposeDirection direction, Key trKey,
                               int transposeInterval, bool trKeys, bool transposeChordNames, bool useDoubleSharpsFlats);
    static void transposeKeys(Transaction& tx, Score* score, staff_idx_t staffStart, staff_idx_t staffEnd, const Fraction& ts,
                              const Fraction& tickEnd, bool flip);
    /// See transpose
    static muse::Ret transposeSemitone(Transaction& tx, Score* score, int step);
    /// See transpose
    static muse::Ret transposeDiatonicAlterations(Transaction& tx, Score* score, TransposeDirection direction);
    static void transpositionChanged(Transaction& tx, Score* score, Part* part, Interval oldV, Fraction tickStart= { 0, 1 },
                                     Fraction tickEnd= { -1, 1 });
    static void transpositionChanged(Transaction& tx, Score* score, Part* part, const Fraction& instrumentTick, Interval oldTransposition);
    static void transposeChord(Chord* c, const Fraction& tick);

    static int transposeTpcDiatonicByKey(int tpc, int steps, Key key, bool keepAlteredDegrees, bool useDoubleSharpsFlats);
    static Key transposeKey(Key oldKey, const Interval& interval, PreferSharpFlat prefer = PreferSharpFlat::NONE);
    static int transposeTpc(int tpc, Interval interval, bool useDoubleSharpsFlats);

    static String transposedChordName(Score* score, const String& name, const std::function<int(int tpc)>& transformTpc);
    static void undoTransposeHarmony(Transaction& tx, Harmony* harmony, Interval interval, bool doubleSharpFlat = true);
    static void doUndoTransposeHarmony(Harmony* harmony, Interval interval, bool doubleSharpFlat = true);
    static void doUndoTransposeHarmonyDiatonic(Harmony* harmony, int interval, bool doubleSharpFlat, bool transposeKeys);

private:
    static void undoTransposeHarmonyDiatonic(Transaction& tx, Harmony* harmony, int interval, bool doubleSharpFlat, bool transposeKeys);
    static Interval keydiff2Interval(Key oKey, Key nKey, TransposeDirection dir);

    static bool transposeNote(Note* note, TransposeMode mode, int transposeInterval, bool trKeys, bool useDoubleSharpsFlats,
                              Interval interval);
    static void transposeHarmony(Transaction& tx, Harmony* harmony, Score* score, Interval interval, TransposeMode mode,
                                 int transposeInterval, bool trKeys, bool useDoubleSharpsFlats);
    /// Returns false if the diagram had to be cleared
    static bool transposeFretDiagram(Transaction& tx, FretDiagram* diagram, Score* score, Interval interval, TransposeMode mode,
                                     int transposeInterval, bool trKeys, bool useDoubleSharpsFlats);

    static String findBestEnharmonicFit(const std::vector<String>& notes, Key key, const MStyle& style);
};
}
