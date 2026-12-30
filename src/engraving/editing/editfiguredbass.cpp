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

#include "editfiguredbass.h"

#include "../dom/chord.h"
#include "../dom/figuredbass.h"
#include "../dom/note.h"
#include "../dom/score.h"
#include "../dom/segment.h"

#include "editerror.h"
#include "transaction/transaction.h"

using namespace mu::engraving;

FiguredBass* EditFiguredBass::addFiguredBass(Transaction& tx, Score* score)
{
    EngravingItem* el = score->selection().element();
    if (!el || !(el->isNote() || el->isRest() || el->isFiguredBass())) {
        tx.fail(EditError::NO_NOTE_FIGUREDBASS_SELECTED);
        return nullptr;
    }

    FiguredBass* fb = nullptr;
    if (el->isFiguredBass()) {
        fb = toFiguredBass(el);
    } else {
        const ChordRest* cr = el->isNote() ? toNote(el)->chord() : toChordRest(el);
        bool isNew = false;
        fb = FiguredBass::addFiguredBassToSegment(cr->segment(), cr->staffIdx() * VOICES, Fraction(0, 1), &isNew);
        if (isNew) {
            score->undoAddElement(fb);
        }
    }

    score->select(fb, SelectType::SINGLE, 0);
    return fb;
}
