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

#include <optional>

#include "global/types/ret.h"

#include "chord.h"
#include "durationtype.h"
#include "mscore.h"
#include "pitchspelling.h"
#include "rangesnapshot.h"
#include "../types/types.h"

#include "selectionfilter.h"

namespace mu::engraving {
class Score;
struct ScoreChanges;
class Page;
class System;
class ChordRest;
class EngravingItem;
class Segment;
class Note;
class Measure;
class MeasureBase;
class Chord;
class Tuplet;
class GuitarBend;
class Box;

//---------------------------------------------------------
//   ElementPattern
//---------------------------------------------------------

struct ElementPattern {
    std::vector<EngravingItem*> el;
    int type = 0;
    int subtype = 0;
    staff_idx_t staffStart = 0;
    staff_idx_t staffEnd = 0;   // exclusive
    voice_idx_t voice = 0;
    bool subtypeValid = false;
    Fraction durationTicks { -1, 1 };
    Fraction beat { 0, 0 };
    const Measure* measure = nullptr;
    const System* system = nullptr;
};

//---------------------------------------------------------
//   NotePattern
//---------------------------------------------------------

struct NotePattern : ElementPattern {
    std::vector<Note*> el;
    int pitch = -1;
    int string = INVALID_STRING_INDEX;
    int tpc = Tpc::TPC_INVALID;
    NoteHeadGroup notehead = NoteHeadGroup::HEAD_INVALID;
    TDuration durationType = TDuration();
    NoteType type = NoteType::INVALID;
};

//---------------------------------------------------------
//   SelState
//---------------------------------------------------------

enum class SelState : char {
    NONE,     // nothing is selected
    LIST,     // disjoint selection
    RANGE,    // adjacent selection, a range in one or more staves
    // is selected
};

//---------------------------------------------------------
//   SelectedSymbol
//---------------------------------------------------------

struct SelectedSymbol {
    track_idx_t track = muse::nidx;
    int tickOffset = 0;
    int segDelta = 0;
    EngravingItem* element = nullptr;
};

//-------------------------------------------------------------------
//   Selection
//    For SelState::LIST state only visible elements can be selected
//    (no Chord element etc.).
//-------------------------------------------------------------------

class Selection
{
public:
    Selection() { m_score = 0; m_state = SelState::NONE; }
    Selection(Score*);
    Score* score() const { return m_score; }
    SelState state() const { return m_state; }
    bool isNone() const { return m_state == SelState::NONE; }
    bool isRange() const { return m_state == SelState::RANGE; }
    bool isList() const { return m_state == SelState::LIST; }
    void setState(SelState s);

    //! NOTE If locked, the selected items should not be changed.
    void lock(const String& reason) { m_lockReason = reason; }
    void unlock(const String& /*reason*/) { m_lockReason.clear(); }    // reason for clarity
    bool isLocked() const { return !m_lockReason.isEmpty(); }
    const String& lockReason() const { return m_lockReason; }

    const std::vector<EngravingItem*>& elements() const { return m_el; }
    std::vector<EngravingItem*> elements(ElementType type) const;
    std::vector<Note*> noteList(track_idx_t track = muse::nidx) const;

    const std::list<EngravingItem*> uniqueElements() const;
    std::vector<Note*> uniqueNotes(track_idx_t track = muse::nidx, bool tied = true) const;

    bool isSingle() const { return (m_state == SelState::LIST) && (m_el.size() == 1); }
    bool elementsSelected(const ElementTypeSet& types) const;
    bool isOnSharedStave() const;

    void add(EngravingItem*);
    void deselectAll();
    void remove(EngravingItem*);
    void clear();
    EngravingItem* element() const;
    ChordRest* cr() const;
    ChordRest* firstChordRest(track_idx_t track = muse::nidx) const;
    ChordRest* lastChordRest(track_idx_t track = muse::nidx) const;
    Measure* findMeasure() const;
    MeasureBase* startMeasureBase() const;
    MeasureBase* endMeasureBase() const;
    std::vector<MeasureBase*> measureBasesInSelection() const;
    std::vector<System*> selectedSystems() const;
    std::vector<Page*> pagesContainingSelection() const;
    void update();
    void updateState();
    void dump();
    String mimeType() const;
    muse::ByteArray mimeData() const;

    Segment* startSegment() const { return m_startSegment; }
    Segment* endSegment() const { return m_endSegment; }
    void setStartSegment(Segment* s);
    void setEndSegment(Segment* s);

    Box* startBox() const { return m_startBox; }
    Box* endBox() const { return m_endBox; }

    void setRange(Segment* startSegment, Segment* endSegment, staff_idx_t staffStart, staff_idx_t staffEnd, Box* startBox = nullptr,
                  Box* endBox = nullptr);
    void setRangeTicks(const Fraction& tick1, const Fraction& tick2, staff_idx_t staffStart, staff_idx_t staffEnd, Box* startBox = nullptr,
                       Box* endBox = nullptr);

    Segment* activeSegment() const { return m_activeSegment; }
    void setActiveSegment(Segment* s) { m_activeSegment = s; }
    ChordRest* activeCR() const;
    bool isStartActive() const;
    bool isEndActive() const;
    ChordRest* currentCR() const;
    Fraction tickStart() const;
    Fraction tickEnd() const;
    staff_idx_t staffStart() const { return m_staffStart; }
    staff_idx_t staffEnd() const { return m_staffEnd; }
    track_idx_t activeTrack() const { return m_activeTrack; }
    void setStaffStart(int v) { m_staffStart = v; }
    void setStaffEnd(int v) { m_staffEnd = v; }
    void setActiveTrack(track_idx_t v) { m_activeTrack = v; }
    muse::Ret canCopy() const;
    void updateSelectedElements();
    bool measureBaseRange(MeasureBase** mb1, MeasureBase** mb2) const;
    void extendRangeSelection(ChordRest* cr);
    void extendRangeSelection(Segment* seg, Segment* segAfter, staff_idx_t staffIdx, const Fraction& tick, const Fraction& etick,
                              Box* box = nullptr);
    bool rangeContainsMultiNoteChords() const;

    //! Called around every transaction. An edit turns a range selection into a list of the elements
    //! that were selected, and keeps the range so that the user can select it again
    void beginEdit();
    void endEdit(bool scoreChanged, const ScoreChanges& changes);
    //! Called for the scores which did not make an undo or redo, and so did not select anything: the list of such a score
    //! may hold elements that the undo or redo has taken out of the score
    void endUndoRedoOfAnotherScore(const ScoreChanges& changes);
    //! For edits that rewrite the selected range: the list is made of the new elements
    void setContentRewrittenByEdit();
    //! For edits that put new content into a range and select it, such as paste or tuplets: the range stays
    void keepRangeAfterEdit();

    bool canRevertToRange() const { return m_state == SelState::LIST && m_revertRange.has_value(); }
    bool revertToRange();
    const std::optional<RangeSnapshot>& revertRange() const { return m_revertRange; }
    //! A range without a listStart gets the one of the elements which are listed now
    void setRevertRange(const std::optional<RangeSnapshot>& range);
    //! Selects `snapshot` again when nothing is selected any more, for example when the only listed element,
    //! an empty text, was removed. A range which does not exist in the score any more is not restored
    bool restoreRange(const RangeSnapshot& snapshot);

private:
    struct StateBeforeEdit {
        bool isRange = false;
        bool isContentRewritten = false;
        bool isRangeKept = false;
        Segment* startSegment = nullptr;
        Segment* endSegment = nullptr;
        std::vector<EngravingItem*> elements;
        RangeSnapshot range;
        std::optional<RangeSnapshot> listExtent; // of the elements of a list selection, up to the end of the last one
    };

    RangeSnapshot currentRange() const;
    void turnRangeIntoList(const std::vector<EngravingItem*>& previousElements, const RangeSnapshot& range, bool keepAll);
    void selectRange(const RangeSnapshot& range);

    muse::ByteArray staffMimeData() const;
    muse::ByteArray symbolListMimeData() const;
    SelectionFilter selectionFilter() const;
    bool canSelect(const EngravingItem* e) const { return selectionFilter().canSelect(e); }
    bool canSelectNoteIdx(size_t noteIdx, size_t totalNotesInChord, bool rangeContainsMultiNoteChords) const;
    bool canSelectVoice(track_idx_t track) const { return selectionFilter().canSelectVoice(track); }
    void appendFiltered(EngravingItem* e);
    void appendFiltered(const std::unordered_set<EngravingItem*>& elems);
    void appendChordRest(ChordRest* cr);
    void appendTupletHierarchy(Tuplet* innermostTuplet);
    void appendGuitarBend(GuitarBend* guitarBend);

    ChordRest* firstChordRestInRange(track_idx_t preferredTrack = muse::nidx) const;
    ChordRest* lastChordRestInRange(track_idx_t preferredTrack = muse::nidx) const;

    void validateBoxesAndSegments(); // Checks that the Boxes/segments match (asserts and clears the Box if not)

    bool rangeIsValid() const;

    Score* m_score = nullptr;
    SelState m_state = SelState::NONE;
    std::vector<EngravingItem*> m_el;            // valid in mode SelState::LIST

    staff_idx_t m_staffStart = 0;            // valid if selState is SelState::RANGE
    staff_idx_t m_staffEnd = 0;

    Segment* m_startSegment = nullptr;
    Segment* m_endSegment = nullptr; // next segment after selection

    Box* m_startBox = nullptr;
    Box* m_endBox = nullptr; // the last Box included in the selection

    Fraction m_plannedTick1 { -1, 1 };   // Will be actually selected on updateSelectedElements() call.
    Fraction m_plannedTick2 { -1, 1 };   // Used by setRangeTicks() to restore proper selection after
    // command end in case some changes are expected to segments'
    // structure (e.g. MMRests reconstruction).

    Segment* m_activeSegment = nullptr;
    track_idx_t m_activeTrack = 0;

    Fraction m_currentTick;    // tracks the most recent selection
    track_idx_t m_currentTrack = 0;

    bool m_rangeContainsMultiNoteChords = false; // cached - calculating this isn't free

    String m_lockReason;

    std::optional<RangeSnapshot> m_revertRange; // set if a list selection was made from a range
    std::optional<StateBeforeEdit> m_stateBeforeEdit;
};
} // namespace mu::engraving
