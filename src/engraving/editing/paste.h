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

#include "../types/fraction.h"
#include "../types/types.h"

namespace muse {
class ByteArray;
}

namespace mu::engraving {
class ChordRest;
class IMimeData;
class MuseScoreView;
class Score;
class Segment;
class Transaction;
class XmlReader;

class Paste
{
public:
    static void paste(Transaction& tx, Score* score, const IMimeData* ms, MuseScoreView* view, Fraction scale = Fraction(1, 1));

    static void pasteSymbol(Transaction& tx, Score* score, muse::ByteArray& data, MuseScoreView* view, Fraction scale = Fraction(1, 1));
    static void pasteStaffList(Transaction& tx, Score* score, muse::ByteArray& data, Fraction scale = Fraction(1, 1));
    static void pasteSymbolList(Transaction& tx, Score* score, muse::ByteArray& data);

    static void pasteStaff(Transaction& tx, Score* score, XmlReader& e, Segment* dst, staff_idx_t staffIdx, Fraction scale = Fraction(1,
                                                                                                                                      1));
    static void pasteSymbols(Transaction& tx, XmlReader& e, ChordRest* dst);

    static void pasteChordRest(Transaction& tx, Score* score, ChordRest* cr, const Fraction& tick);

    static void repeatListSelection(Transaction& tx, Score* score);
};
}
