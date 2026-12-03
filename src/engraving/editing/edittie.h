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

#include <vector>

#include "global/allocator.h"
#include "global/types/string.h"

#include "transaction/undoablecommand.h"

namespace mu::engraving {
class Note;
class Score;
class Selection;
class Tie;
class TieJumpPointList;

class EditTie
{
public:
    static void cmdAddTie(Score* score, bool addToChord = false);
    static Tie* cmdToggleTie(Score* score);
    static void cmdToggleLaissezVib(Score* score);
    static std::vector<Note*> cmdTieNoteList(const Selection& selection, bool noteEntryMode);

    //! Breaks the ties across a jump (eg. from a D.S. back to a segno) that link \p notes to a note outside of them,
    //! where that note is also tied from elsewhere (see TieJumpPoint::isShared). Call this before changing the pitch
    //! of \p notes, so that undo restores the pitch before restoring the ties.
    static void undoBreakSharedJumpPointTies(const std::vector<Note*>& notes);

    //! Removes \p tie, eg. when it is deleted or untied with the tie command, along with the ties across jumps from its
    //! start note. If it is a full tie that stands in for a tie across a jump to its end note (see
    //! TieJumpPoint::isShared), eg. R -> S for X -> S across a D.S., that tie keeps going with an incoming partial tie.
    //! If it is an incoming partial tie, the tie across the jump is removed with it.
    static void undoRemoveTie(Tie* tie);
};

class ChangeTieJumpPointActive : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, ChangeTieJumpPointActive)

    TieJumpPointList* m_jumpPointList = nullptr;
    muse::String m_id;
    bool m_active = false;

    void flip() override;

public:
    ChangeTieJumpPointActive(TieJumpPointList* jumpPointList, muse::String id, bool active)
        : m_jumpPointList(jumpPointList), m_id(id), m_active(active) {}

    UNDO_TYPE(CommandType::ChangeTieEndPointActive)
    UNDO_NAME("ChangeTieEndPointActive")

    //! The ties at both ends of the jump, so that eg. playback is updated when the tie across the jump is unticked
    //! in the partial tie menu while its end note keeps its own full incoming tie, which adds or removes no tie
    std::vector<EngravingObject*> objectItems() const override;
};
}
