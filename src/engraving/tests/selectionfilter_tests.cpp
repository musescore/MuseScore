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

#include <gtest/gtest.h>
#include <iostream>

#include "engraving/dom/barline.h"
#include "engraving/dom/beam.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/fret.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/jump.h"
#include "engraving/dom/laissezvib.h"
#include "engraving/dom/linkedobjects.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/timesig.h"
#include "engraving/dom/ottava.h"
#include "engraving/dom/parenthesis.h"
#include "engraving/dom/rehearsalmark.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/stem.h"
#include "engraving/dom/tempotext.h"
#include "engraving/dom/tremolotwochord.h"
#include "engraving/dom/tuplet.h"

#include "engraving/editing/editchord.h"
#include "engraving/editing/editdata.h"
#include "engraving/editing/editduration.h"
#include "engraving/editing/editnote.h"
#include "engraving/editing/editspanner.h"
#include "engraving/editing/editvisibility.h"
#include "engraving/editing/edittie.h"
#include "engraving/editing/edittimesig.h"
#include "engraving/editing/exchangevoices.h"
#include "engraving/editing/noteinput.h"
#include "engraving/editing/edittuplet.h"
#include "engraving/editing/paste.h"
#include "engraving/editing/regroup.h"
#include "engraving/editing/textedit.h"
#include "engraving/editing/splitjoinmeasure.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"
#include "engraving/rw/xmlreader.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"
#include "utils/testutils.h"

using namespace mu::engraving;

static const muse::io::path_t SELECTIONFILTER_DATA_DIR("selectionfilter_data/");

class Engraving_SelectionFilterTests : public ::testing::Test
{
public:
    void testFilter(const muse::io::path_t& filename, const SelectionFilterTypesVariant& type);
    void testFilterSpanner(const muse::io::path_t& filename, const SelectionFilterTypesVariant& type);
    void testNotesInChordsAction(void (*action)(Score*, MeasureBase*), const muse::io::path_t& reference);
};

void Engraving_SelectionFilterTests::testFilter(const muse::io::path_t& filename, const SelectionFilterTypesVariant& type)
{
    Score* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + filename + ".mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);

    score->select(m1);

    EXPECT_TRUE(score->selection().canCopy());
    EXPECT_EQ(score->selection().mimeType(), mimeStaffListFormat);

    EXPECT_TRUE(ScoreComp::saveCompareMimeData(score->selection().mimeData(), filename + "-base.xml",
                                               SELECTIONFILTER_DATA_DIR + filename + "-base-ref.xml"));

    score->selectionFilter().setFiltered(type, false);

    EXPECT_TRUE(score->selection().canCopy());
    EXPECT_EQ(score->selection().mimeType(), mimeStaffListFormat);

    EXPECT_TRUE(ScoreComp::saveCompareMimeData(score->selection().mimeData(), filename + ".xml",
                                               SELECTIONFILTER_DATA_DIR + filename + "-ref.xml"));

    delete score;
}

void Engraving_SelectionFilterTests::testFilterSpanner(const muse::io::path_t& filename, const SelectionFilterTypesVariant& type)
{
    Score* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + filename + ".mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    Measure* m1 = score->firstMeasure();
    Measure* m2 = score->firstMeasure()->nextMeasure();

    ASSERT_TRUE(m1);
    ASSERT_TRUE(m2);

    score->select(m1);
    score->select(m2, SelectType::RANGE);

    EXPECT_TRUE(score->selection().canCopy());
    EXPECT_EQ(score->selection().mimeType(), mimeStaffListFormat);

    EXPECT_TRUE(ScoreComp::saveCompareMimeData(score->selection().mimeData(), filename + "-base.xml",
                                               SELECTIONFILTER_DATA_DIR + filename + "-base-ref.xml"));

    score->selectionFilter().setFiltered(type, false);

    EXPECT_TRUE(score->selection().canCopy());
    EXPECT_EQ(score->selection().mimeType(), mimeStaffListFormat);

    EXPECT_TRUE(ScoreComp::saveCompareMimeData(score->selection().mimeData(), filename + ".xml",
                                               SELECTIONFILTER_DATA_DIR + filename + "-ref.xml"));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, filterDynamic)
{
    testFilter("selectionfilter1", ElementsSelectionFilterTypes::DYNAMIC);
}

TEST_F(Engraving_SelectionFilterTests, filterArticulation)
{
    testFilter("selectionfilter2", ElementsSelectionFilterTypes::ARTICULATION);
}

TEST_F(Engraving_SelectionFilterTests, filterLyrics)
{
    testFilter("selectionfilter3", ElementsSelectionFilterTypes::LYRICS);
}

TEST_F(Engraving_SelectionFilterTests, filterFingering)
{
    testFilter("selectionfilter4", ElementsSelectionFilterTypes::FINGERING);
}

TEST_F(Engraving_SelectionFilterTests, filterChordSymbol)
{
    testFilter("selectionfilter5", ElementsSelectionFilterTypes::CHORD_SYMBOL);
}

TEST_F(Engraving_SelectionFilterTests, filterSlur)
{
    testFilter("selectionfilter6", ElementsSelectionFilterTypes::SLUR);
}

TEST_F(Engraving_SelectionFilterTests, filterFiguredBass)
{
    testFilter("selectionfilter7", ElementsSelectionFilterTypes::FIGURED_BASS);
}

TEST_F(Engraving_SelectionFilterTests, filterOttava)
{
    testFilter("selectionfilter8", ElementsSelectionFilterTypes::OTTAVA);
}

TEST_F(Engraving_SelectionFilterTests, filterPedalLine)
{
    testFilter("selectionfilter9", ElementsSelectionFilterTypes::PEDAL_LINE);
}

TEST_F(Engraving_SelectionFilterTests, filterArpeggio)
{
    testFilter("selectionfilter10", ElementsSelectionFilterTypes::ARPEGGIO);
}

TEST_F(Engraving_SelectionFilterTests, filterFretDiagram)
{
    testFilter("selectionfilter11", ElementsSelectionFilterTypes::FRET_DIAGRAM);
}

TEST_F(Engraving_SelectionFilterTests, filterGlissando)
{
    testFilter("selectionfilter12", ElementsSelectionFilterTypes::GLISSANDO);
}

TEST_F(Engraving_SelectionFilterTests, filterBreath)
{
    testFilter("selectionfilter13", ElementsSelectionFilterTypes::BREATH);
}

TEST_F(Engraving_SelectionFilterTests, filterOtherText)
{
    testFilter("selectionfilter14", ElementsSelectionFilterTypes::OTHER_TEXT);
}

TEST_F(Engraving_SelectionFilterTests, filterOtherLine)
{
    testFilterSpanner("selectionfilter15", ElementsSelectionFilterTypes::OTHER_LINE);
}

TEST_F(Engraving_SelectionFilterTests, filterTremolo)
{
    testFilter("selectionfilter16", ElementsSelectionFilterTypes::TREMOLO);
}

TEST_F(Engraving_SelectionFilterTests, filterVoice1)
{
    testFilter("selectionfilter17", VoicesSelectionFilterTypes::FIRST_VOICE);
}

TEST_F(Engraving_SelectionFilterTests, filterVoice2)
{
    testFilter("selectionfilter18", VoicesSelectionFilterTypes::SECOND_VOICE);
}

TEST_F(Engraving_SelectionFilterTests, filterVoice3)
{
    testFilter("selectionfilter19", VoicesSelectionFilterTypes::THIRD_VOICE);
}

TEST_F(Engraving_SelectionFilterTests, filterVoice4)
{
    testFilter("selectionfilter20", VoicesSelectionFilterTypes::FOURTH_VOICE);
}

TEST_F(Engraving_SelectionFilterTests, filterHairpin)
{
    testFilter("selectionfilter22", ElementsSelectionFilterTypes::HAIRPIN);
}

TEST_F(Engraving_SelectionFilterTests, filterOrnament)
{
    testFilter("selectionfilter23", ElementsSelectionFilterTypes::ORNAMENT);
}

/**
 * @brief Engraving_SelectionFilterTests::testNotesInChordsAction
 * @details This method modifies the selection filter, makes a range selection over five measures, then performs a given action. These steps are
 *          repeated every five measures (until measure 25), and the result is compared with the given reference. The "action" method can take
 *          an auxiliary Measure - for copy/pastes this is used as the paste destination...
 */
void Engraving_SelectionFilterTests::testNotesInChordsAction(void (*action)(Score*, MeasureBase* auxMeasure),
                                                             const muse::io::path_t& reference)
{
    //! [GIVEN] A score with a mixture of chords, single notes, and tuplets...
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + "selectionfilter_notesinchords.mscx");
    ASSERT_TRUE(score);

    const auto prepareSelectionRange = [score](MeasureBase* rangeStart, MeasureBase* rangeEnd){
        score->deselectAll();
        score->select(rangeStart, SelectType::SINGLE);
        score->select(rangeEnd, SelectType::RANGE);
    };

    score->selectionFilter().setFiltered(ElementsSelectionFilterTypes::ALL, false);

    // Measures 1 to 5 - deselect bottom notes
    //! [WHEN] Editing the selection filter and making a range selection over the first five measures...
    MeasureBase* rangeStart = score->measure(0);
    MeasureBase* rangeEnd = score->measure(4);
    MeasureBase* auxMeasure = score->measure(25);
    ASSERT_TRUE(rangeStart);
    ASSERT_TRUE(rangeEnd);
    ASSERT_TRUE(auxMeasure);

    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::ALL, true);
    score->selectionFilter().setIncludeSingleNotes(true);
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::BOTTOM_NOTE, false);
    prepareSelectionRange(rangeStart, rangeEnd);

    //! [WHEN] Performing the given action over the selected measures...
    action(score, auxMeasure);

    // Measures 6 to 10 - deselect top notes and thirds
    //! [WHEN] Editing the selection filter and making a range selection over the next five measures...
    rangeStart = score->measure(5);
    rangeEnd = score->measure(9);
    auxMeasure = score->measure(30);
    ASSERT_TRUE(rangeStart);
    ASSERT_TRUE(rangeEnd);
    ASSERT_TRUE(auxMeasure);

    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::ALL, true);
    score->selectionFilter().setIncludeSingleNotes(true);
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::TOP_NOTE, false);
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::THIRD_NOTE, false);
    prepareSelectionRange(rangeStart, rangeEnd);

    //! [WHEN] Performing the given action over the selected measures...
    action(score, auxMeasure);

    // Measures 11 to 15 - deselect single notes
    //! [WHEN] Editing the selection filter and making a range selection over the next five measures...
    rangeStart = score->measure(10);
    rangeEnd = score->measure(14);
    auxMeasure = score->measure(35);
    ASSERT_TRUE(rangeStart);
    ASSERT_TRUE(rangeEnd);
    ASSERT_TRUE(auxMeasure);

    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::ALL, true);
    score->selectionFilter().setIncludeSingleNotes(false);
    prepareSelectionRange(rangeStart, rangeEnd);

    //! [WHEN] Performing the given action over the selected measures...
    action(score, auxMeasure);

    // Measures 16 to 20 - select seconds and sixths
    //! [WHEN] Editing the selection filter and making a range selection over the next five measures...
    rangeStart = score->measure(15);
    rangeEnd = score->measure(19);
    auxMeasure = score->measure(40);
    ASSERT_TRUE(rangeStart);
    ASSERT_TRUE(rangeEnd);
    ASSERT_TRUE(auxMeasure);

    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::NONE, true);
    score->selectionFilter().setIncludeSingleNotes(false);
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::SECOND_NOTE, true);
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::SIXTH_NOTE, true);
    prepareSelectionRange(rangeStart, rangeEnd);

    //! [WHEN] Performing the given action over the selected measures...
    action(score, auxMeasure);

    // Measures 21 to 25 - select bottom notes, thirds, fourths, and top notes
    //! [WHEN] Editing the selection filter and making a range selection over the next five measures...
    rangeStart = score->measure(20);
    rangeEnd = score->measure(24);
    auxMeasure = score->measure(45);
    ASSERT_TRUE(rangeStart);
    ASSERT_TRUE(rangeEnd);
    ASSERT_TRUE(auxMeasure);

    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::NONE, true);
    score->selectionFilter().setIncludeSingleNotes(false);
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::BOTTOM_NOTE, true);
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::THIRD_NOTE, true);
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::FOURTH_NOTE, true);
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::TOP_NOTE, true);
    prepareSelectionRange(rangeStart, rangeEnd);

    //! [WHEN] Performing the given action over the selected measures...
    action(score, auxMeasure);

    //! [EXPECT] The result matches the given reference...
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "selectionfilter_notesinchords.mscx", reference));
}

/**
 * @brief Engraving_SelectionFilterTests_notesInChordsDeleteRange
 * @details See Engraving_SelectionFilterTests::testNotesInChordsAction
 */
TEST_F(Engraving_SelectionFilterTests, notesInChordsDeleteRange)
{
    const auto deleteAction = [](Score* score, MeasureBase*){
        score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter - delete range test"),
                                                 [&](Transaction& tx) {
            score->cmdDeleteSelection(tx);
        });
    };

    testNotesInChordsAction(deleteAction, SELECTIONFILTER_DATA_DIR + "selectionfilter_notesinchords_deleterange-ref.mscx");
}

/**
 * @brief Engraving_SelectionFilterTests_notesInChordsCopyPaste
 * @details See Engraving_SelectionFilterTests::testNotesInChordsAction
 */
TEST_F(Engraving_SelectionFilterTests, notesInChordsCopyPaste)
{
    const auto copyPasteAction = [](Score* score, MeasureBase* auxMeasure) {
        muse::ByteArray mimeData = score->selection().mimeData();
        EXPECT_TRUE(!mimeData.empty());

        score->deselectAll();
        score->select(auxMeasure, SelectType::SINGLE);

        score->startCmd(TranslatableString::untranslatable("Selection filter - copy/paste test"));
        Paste::pasteStaffList(score->transactionManager()->currentOrDummyTransaction(), score, mimeData);
        score->endCmd();
    };

    testNotesInChordsAction(copyPasteAction, SELECTIONFILTER_DATA_DIR + "selectionfilter_notesinchords_copypaste-ref.mscx");
}

/**
 * @brief Engraving_VoiceSwitchingTests_gracesAndSlurs
 * @details Start with a score containing a mixture of grace notes and slurs. Iterate through each measure, modify the selection
 *          filter, and perform a range delete over that measure. Check the result against the reference.
 */
TEST_F(Engraving_SelectionFilterTests, gracesAndSlurs)
{
    //! [GIVEN] A score with a grace notes and slurs
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + "selectionfilter_gracesandslurs.mscx");
    ASSERT_TRUE(score);

    // Clear selection filter...
    score->selectionFilter().setFiltered(ElementsSelectionFilterTypes::ALL, false);
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::ALL, false);
    score->selectionFilter().setIncludeSingleNotes(false);

    // Measure 1
    //! [WHEN] Performing a delete with nothing filtered...
    MeasureBase* currentMeasure = score->measure(0);
    ASSERT_TRUE(currentMeasure);
    score->deselectAll();
    score->select(currentMeasure, SelectType::SINGLE);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter - delete range test"),
                                             [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
    });

    // Measure 2
    //! [WHEN] Performing a delete with graces & slurs filtered...
    score->selectionFilter().setFiltered(ElementsSelectionFilterTypes::SLUR, true);
    score->selectionFilter().setFiltered(ElementsSelectionFilterTypes::GRACE_NOTE, true);

    currentMeasure = score->measure(1);
    ASSERT_TRUE(currentMeasure);
    score->deselectAll();
    score->select(currentMeasure, SelectType::SINGLE);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter - delete range test"),
                                             [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
    });

    // Measure 3
    //! [WHEN] Performing a delete with graces only filtered...
    score->selectionFilter().setFiltered(ElementsSelectionFilterTypes::SLUR, false);

    currentMeasure = score->measure(2);
    ASSERT_TRUE(currentMeasure);
    score->deselectAll();
    score->select(currentMeasure, SelectType::SINGLE);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter - delete range test"),
                                             [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
    });

    // Measure 4
    //! [WHEN] Performing a delete with slurs only filtered...
    score->selectionFilter().setFiltered(ElementsSelectionFilterTypes::GRACE_NOTE, false);
    score->selectionFilter().setFiltered(ElementsSelectionFilterTypes::SLUR, true);

    currentMeasure = score->measure(3);
    ASSERT_TRUE(currentMeasure);
    score->deselectAll();
    score->select(currentMeasure, SelectType::SINGLE);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter - delete range test"),
                                             [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
    });

    //! [EXPECT] The result matches the given reference...
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "selectionfilter_gracesandslurs.mscx",
                                            SELECTIONFILTER_DATA_DIR + "selectionfilter_gracesandslurs-ref.mscx"));
}

//! A range over measure 1 that selects only the bottom note of every chord
static MasterScore* readScoreWithBottomNotesRange()
{
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + u"selectionfilter11.mscx");
    if (!score) {
        return nullptr;
    }
    score->doLayout();

    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::NONE, true);
    score->selectionFilter().setIncludeSingleNotes(false);
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::BOTTOM_NOTE, true);

    score->select(score->firstMeasure());
    return score;
}

static std::vector<Note*> selectedNotes(const Score* score)
{
    std::vector<Note*> notes;
    for (EngravingItem* e : score->selection().elements()) {
        if (e->isNote()) {
            notes.push_back(toNote(e));
        }
    }
    return notes;
}

static std::vector<Note*> allNotes(const Measure* first, const Measure* end)
{
    std::vector<Note*> notes;
    for (const Measure* m = first; m != end; m = m->nextMeasure()) {
        for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
            for (EngravingItem* e : s->elist()) {
                if (e && e->isChord()) {
                    notes.insert(notes.end(), toChord(e)->notes().begin(), toChord(e)->notes().end());
                }
            }
        }
    }
    return notes;
}

static void movePitch(Score* score, bool up)
{
    score->startCmd(TranslatableString::untranslatable("Selection filter test - move pitch"));
    EditNote::upDown(score, up, UpDownMode::CHROMATIC);
    score->endCmd();
}

static void expectSelectedFlagOnlyOn(const Score* score, const std::vector<Note*>& expected)
{
    for (Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
            for (EngravingItem* el : s->elist()) {
                if (!el || !el->isChord()) {
                    continue;
                }
                for (Note* note : toChord(el)->notes()) {
                    EXPECT_EQ(note->selected(), muse::contains(expected, note));
                }
            }
        }
    }
}

static void deleteSelection(Score* score)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - delete selection"),
                                             [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
    });
}

TEST_F(Engraving_SelectionFilterTests, pitchChangeTurnsRangeIntoList)
{
    MasterScore* score = readScoreWithBottomNotesRange();
    ASSERT_TRUE(score);
    ASSERT_TRUE(score->selection().isRange());
    EXPECT_FALSE(score->selection().canRevertToRange());

    movePitch(score, true);

    EXPECT_TRUE(score->selection().isList());
    EXPECT_TRUE(score->selection().canRevertToRange());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, listFromRangeKeepsOnlyPreviouslySelectedNotes)
{
    MasterScore* score = readScoreWithBottomNotesRange();
    ASSERT_TRUE(score);

    const std::vector<Note*> before = selectedNotes(score);
    ASSERT_FALSE(before.empty());

    //! [WHEN] The bottom notes move up far enough to stop being the bottom ones
    for (int i = 0; i < 12; ++i) {
        movePitch(score, true);
    }

    //! [EXPECT] The same notes are selected, and no new bottom note is
    ASSERT_TRUE(score->selection().isList());
    const std::vector<Note*> after = selectedNotes(score);
    EXPECT_EQ(after.size(), before.size());
    for (Note* note : before) {
        EXPECT_TRUE(muse::contains(after, note));
    }
    expectSelectedFlagOnlyOn(score, before);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, revertToRangeThenDeselect)
{
    MasterScore* score = readScoreWithBottomNotesRange();
    ASSERT_TRUE(score);

    const Fraction tickStart = score->selection().tickStart();
    const Fraction tickEnd = score->selection().tickEnd();

    movePitch(score, false);
    const std::vector<Note*> notes = selectedNotes(score);

    //! [WHEN] First Esc
    EXPECT_TRUE(score->selection().revertToRange());

    //! [EXPECT] The same range, with the filter applied
    ASSERT_TRUE(score->selection().isRange());
    EXPECT_EQ(score->selection().tickStart(), tickStart);
    EXPECT_EQ(score->selection().tickEnd(), tickEnd);
    EXPECT_EQ(selectedNotes(score), notes);
    EXPECT_FALSE(score->selection().canRevertToRange());

    //! [WHEN] Second Esc
    score->deselectAll();

    //! [EXPECT] Nothing is selected and there is nothing to go back to
    EXPECT_TRUE(score->selection().isNone());
    EXPECT_FALSE(score->selection().canRevertToRange());
    EXPECT_FALSE(score->selection().revertToRange());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, laterEditsKeepRevertRange)
{
    MasterScore* score = readScoreWithBottomNotesRange();
    ASSERT_TRUE(score);

    const Fraction tickEnd = score->selection().tickEnd();

    movePitch(score, true);
    movePitch(score, true);
    EXPECT_TRUE(score->selection().isList());
    EXPECT_TRUE(score->selection().canRevertToRange());

    //! [WHEN] An edit that chooses a new selection itself
    deleteSelection(score);

    //! [EXPECT] The range can still be restored
    EXPECT_TRUE(score->selection().canRevertToRange());
    EXPECT_TRUE(score->selection().revertToRange());
    EXPECT_TRUE(score->selection().isRange());
    EXPECT_EQ(score->selection().tickEnd(), tickEnd);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, undoRedoOfListFromRange)
{
    MasterScore* score = readScoreWithBottomNotesRange();
    ASSERT_TRUE(score);

    const std::vector<Note*> notes = selectedNotes(score);

    movePitch(score, true);
    movePitch(score, true);

    score->undoRedo(true, nullptr);
    EXPECT_TRUE(score->selection().isList());
    EXPECT_TRUE(score->selection().canRevertToRange());
    EXPECT_EQ(selectedNotes(score).size(), notes.size());

    score->undoRedo(true, nullptr);
    EXPECT_TRUE(score->selection().isRange());
    EXPECT_FALSE(score->selection().canRevertToRange());

    score->undoRedo(false, nullptr);
    EXPECT_TRUE(score->selection().isList());
    EXPECT_TRUE(score->selection().canRevertToRange());
    EXPECT_EQ(selectedNotes(score).size(), notes.size());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, emptyCommandKeepsRange)
{
    MasterScore* score = readScoreWithBottomNotesRange();
    ASSERT_TRUE(score);

    //! [WHEN] A command that changes nothing
    score->startCmd(TranslatableString::untranslatable("Selection filter test - nothing"));
    score->endCmd();

    //! [EXPECT] Still the range
    EXPECT_TRUE(score->selection().isRange());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, userSelectionForgetsRange)
{
    MasterScore* score = readScoreWithBottomNotesRange();
    ASSERT_TRUE(score);

    movePitch(score, true);
    ASSERT_TRUE(score->selection().canRevertToRange());

    //! [WHEN] The user selects something else
    score->select(selectedNotes(score).front());

    //! [EXPECT] The old range is forgotten, also after a further edit
    EXPECT_FALSE(score->selection().canRevertToRange());
    movePitch(score, true);
    EXPECT_FALSE(score->selection().canRevertToRange());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, commandThatSelectsAnotherRangeKeepsIt)
{
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + u"selectionfilter11.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    score->select(score->firstMeasure());
    const Fraction tickEnd = score->selection().tickEnd();
    const muse::ByteArray data = score->selection().mimeData();

    //! [WHEN] Repeating the selection, which selects the pasted range
    score->startCmd(TranslatableString::untranslatable("Selection filter test - repeat"));
    XmlReader xml(data);
    Segment* dst = score->firstMeasure()->nextMeasure()->first(SegmentType::ChordRest);
    Paste::pasteStaff(score->transactionManager()->currentOrDummyTransaction(), score, xml, dst, 0);
    score->endCmd();

    //! [EXPECT] It stays a range
    ASSERT_TRUE(score->selection().isRange());
    EXPECT_EQ(score->selection().tickStart(), tickEnd);
    EXPECT_FALSE(score->selection().canRevertToRange());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, pasteOverRangeOfSameSizeKeepsRange)
{
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + u"selectionfilter11.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] The second measure is copied and the first one, which has a fretboard diagram, is selected
    score->select(score->firstMeasure()->nextMeasure());
    const muse::ByteArray data = score->selection().mimeData();
    score->select(score->firstMeasure());
    const Fraction tickEnd = score->selection().tickEnd();

    //! [WHEN] Pasting
    score->startCmd(TranslatableString::untranslatable("Selection filter test - paste"));
    XmlReader xml(data);
    Segment* dst = score->firstMeasure()->first(SegmentType::ChordRest);
    Paste::pasteStaff(score->transactionManager()->currentOrDummyTransaction(), score, xml, dst, 0);
    score->endCmd();

    //! [EXPECT] A range over everything that is now in the measure, not only over what was there before
    ASSERT_TRUE(score->selection().isRange());
    EXPECT_EQ(score->selection().tickStart(), Fraction(0, 1));
    EXPECT_EQ(score->selection().tickEnd(), tickEnd);
    EXPECT_TRUE(muse::contains(score->selection().elements(), score->firstMeasure()->first(SegmentType::ChordRest)->element(0)));
    EXPECT_FALSE(score->selection().canRevertToRange());

    delete score;
}

//! The selection is a list that holds all the notes, and the range can be restored
static void expectListOfAllNotes(const Score* score, const std::vector<Note*>& notes)
{
    ASSERT_FALSE(notes.empty());
    ASSERT_TRUE(score->selection().isList());
    EXPECT_TRUE(score->selection().canRevertToRange());
    for (Note* note : notes) {
        EXPECT_TRUE(muse::contains(score->selection().elements(), static_cast<EngravingItem*>(note)));
    }
}

TEST_F(Engraving_SelectionFilterTests, regroupRhythmsSelectsNewElements)
{
    MasterScore* score = ScoreRW::readScore(String(u"rhythmicGrouping_data/group8ths4-4.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();
    score->cmdSelectAll();

    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - regroup"),
                                             [&](Transaction& tx) {
        Regroup::regroupNotesAndRestsInSelection(tx, score);
    });

    expectListOfAllNotes(score, allNotes(score->firstMeasure(), nullptr));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, tupletsOnRangeKeepRange)
{
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + u"selectionfilter11.mscx");
    ASSERT_TRUE(score);
    score->doLayout();
    score->select(score->firstMeasure());
    const Fraction tickEnd = score->selection().tickEnd();

    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - tuplets"),
                                             [&](Transaction& tx) {
        EditTuplet::addTuplets(tx, score, Fraction(3, 2), TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET, false);
    });
    ASSERT_TRUE(toChordRest(score->firstMeasure()->first(SegmentType::ChordRest)->element(0))->tuplet());

    //! [EXPECT] Still the range, over all the new notes
    ASSERT_TRUE(score->selection().isRange());
    EXPECT_EQ(score->selection().tickEnd(), tickEnd);
    for (Note* note : allNotes(score->firstMeasure(), score->firstMeasure()->nextMeasure())) {
        EXPECT_TRUE(muse::contains(score->selection().elements(), static_cast<EngravingItem*>(note)));
    }

    delete score;
}

static void doubleDuration(Score* score)
{
    score->startCmd(TranslatableString::untranslatable("Selection filter test - double duration"));
    EditDuration::doubleDuration(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
}

//! Range over the first chord -> pitch up -> double duration -> Esc
static void checkEscAfterPitchAndDoubleDuration(const char16_t* file)
{
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + file);
    ASSERT_TRUE(score);
    score->doLayout();

    ChordRest* cr = toChordRest(score->firstMeasure()->first(SegmentType::ChordRest)->element(0));
    score->select(cr, SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());

    movePitch(score, true);
    doubleDuration(score);
    ASSERT_TRUE(score->selection().canRevertToRange());

    EXPECT_TRUE(score->selection().revertToRange());

    //! [EXPECT] A range over the now longer chord, not the rest of the score
    ASSERT_TRUE(score->selection().isRange());
    EXPECT_EQ(score->selection().tickStart(), Fraction(0, 1));
    EXPECT_EQ(score->selection().tickEnd(), Fraction(1, 2));
    EXPECT_FALSE(selectedNotes(score).empty());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, escAfterPitchAndDoubleDurationOfMultiNoteChord)
{
    checkEscAfterPitchAndDoubleDuration(u"selectionfilter11.mscx");
}

TEST_F(Engraving_SelectionFilterTests, escAfterPitchAndDoubleDurationOfSingleNote)
{
    checkEscAfterPitchAndDoubleDuration(u"selectionfilter1.mscx");
}

TEST_F(Engraving_SelectionFilterTests, escAfterInsertingMeasuresFollowsTheSelection)
{
    MasterScore* score = readScoreWithBottomNotesRange();
    ASSERT_TRUE(score);

    movePitch(score, true);
    const std::vector<Note*> notes = selectedNotes(score);

    //! [WHEN] A measure is inserted before the selected notes, keeping the selection
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - insert measure"),
                                             [&](Transaction& tx) {
        Score::InsertMeasureOptions options;
        options.needDeselectAll = false;
        // MasterScore hides this overload
        static_cast<Score*>(score)->insertMeasure(tx, ElementType::MEASURE, score->firstMeasure(), options);
    });

    ASSERT_TRUE(score->selection().canRevertToRange());
    EXPECT_TRUE(score->selection().revertToRange());

    //! [EXPECT] The range has moved along with the notes
    const Measure* m = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(score->selection().isRange());
    EXPECT_EQ(score->selection().tickStart(), m->tick());
    EXPECT_LE(score->selection().tickEnd(), m->endTick());
    EXPECT_EQ(selectedNotes(score), notes);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, doubleDurationOfRangeKeepsRange)
{
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + u"selectionfilter11.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    score->select(score->firstMeasure());
    const size_t noteCount = selectedNotes(score).size();

    doubleDuration(score);

    //! [EXPECT] The new, longer content is still selected as a range, so that it can be scaled again
    ASSERT_TRUE(score->selection().isRange());
    EXPECT_EQ(selectedNotes(score).size(), noteCount);
    EXPECT_EQ(score->selection().tickStart(), Fraction(0, 1));
    EXPECT_EQ(score->selection().tickEnd(), score->firstMeasure()->nextMeasure()->endTick());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, listFromRangeKeepsAllElements)
{
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + u"selectionfilter11.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    score->select(score->firstMeasure());
    const Chord* chord = toChord(score->firstMeasure()->first(SegmentType::ChordRest)->element(0));
    EngravingItem* stem = chord->stem();
    ASSERT_TRUE(stem);
    ASSERT_TRUE(muse::contains(score->selection().elements(), stem));

    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());
    EXPECT_TRUE(muse::contains(score->selection().elements(), stem));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, undoKeepsListFromRangeWithStems)
{
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + u"selectionfilter11.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    score->select(score->firstMeasure());
    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());

    //! [WHEN] Undoing an edit of a list that holds elements which undo cannot select again
    movePitch(score, true);
    score->undoRedo(true, nullptr);

    //! [EXPECT] The other elements are still selected, and the range can still be restored
    EXPECT_TRUE(score->selection().isList());
    EXPECT_FALSE(selectedNotes(score).empty());
    EXPECT_TRUE(score->selection().canRevertToRange());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, deleteListFromRange)
{
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + u"selectionfilter11.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    score->select(score->firstMeasure());
    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());

    deleteSelection(score);

    //! [EXPECT] The notes are gone from the first measure
    EXPECT_TRUE(score->sanityCheck());
    for (Segment* s = score->firstMeasure()->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        const EngravingItem* e = s->element(0);
        EXPECT_FALSE(e && e->isChord());
    }

    //! [EXPECT] None of the deleted notes is still selected
    EXPECT_TRUE(selectedNotes(score).empty());

    delete score;
}

static size_t tupletCount(const Score* score)
{
    std::set<const Tuplet*> tuplets;
    for (Segment* s = score->firstSegment(SegmentType::ChordRest); s; s = s->next1(SegmentType::ChordRest)) {
        for (const EngravingItem* e : s->elist()) {
            for (const Tuplet* t = e ? toChordRest(e)->tuplet() : nullptr; t; t = t->tuplet()) {
                tuplets.insert(t);
            }
        }
    }
    return tuplets.size();
}

static void checkDeleteListRemovesTuplets(const char16_t* file)
{
    MasterScore* score = ScoreRW::readScore(String(file));
    ASSERT_TRUE(score);
    score->doLayout();
    const size_t tupletsBefore = tupletCount(score);
    ASSERT_GT(tupletsBefore, 0u);

    score->cmdSelectAll();
    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());
    deleteSelection(score);

    //! [EXPECT] No tuplet is left, as after deleting the range itself
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(tupletCount(score), 0u);

    score->undoRedo(true, nullptr);
    EXPECT_EQ(tupletCount(score), tupletsBefore);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, deleteListFromRangeRemovesTuplets)
{
    checkDeleteListRemovesTuplets(u"tuplet_data/save-load.mscx");
}

TEST_F(Engraving_SelectionFilterTests, deleteListFromRangeRemovesNestedTuplets)
{
    checkDeleteListRemovesTuplets(u"tuplet_data/nestedTuplets_lengthen.mscx");
}

TEST_F(Engraving_SelectionFilterTests, deleteListFromRangeRemovesSplitTuplets)
{
    checkDeleteListRemovesTuplets(u"tuplet_data/split4.mscx");
}

TEST_F(Engraving_SelectionFilterTests, deleteListOfTupletAndOneOfItsNotes)
{
    MasterScore* score = ScoreRW::readScore(String(u"tuplet_data/addTuplet.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    Tuplet* tuplet = nullptr;
    Note* note = nullptr;
    for (Segment* s = score->firstSegment(SegmentType::ChordRest); s && !note; s = s->next1(SegmentType::ChordRest)) {
        const EngravingItem* e = s->element(0);
        if (e && e->isChord() && toChord(e)->tuplet()) {
            tuplet = toChord(e)->tuplet();
            note = toChord(e)->upNote();
        }
    }
    ASSERT_TRUE(note);

    score->deselectAll();
    score->select(note, SelectType::ADD);
    score->select(tuplet, SelectType::ADD);
    deleteSelection(score);

    //! [EXPECT] The whole tuplet is removed
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(tupletCount(score), 0u);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, deleteListFromRangeWithNoteParentheses)
{
    MasterScore* score = ScoreRW::readScore(String(u"copypaste_data/copypaste_repeatListSelection.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    score->cmdSelectAll();
    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());
    ASSERT_TRUE(std::any_of(score->selection().elements().begin(), score->selection().elements().end(),
                            [](const EngravingItem* e) { return e->isParenthesis(); }));
    deleteSelection(score);

    //! [EXPECT] Notes and their parentheses are gone
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_TRUE(selectedNotes(score).empty());
    EXPECT_TRUE(allNotes(score->firstMeasure(), nullptr).empty());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, deleteListOfBothNoteParentheses)
{
    MasterScore* score = ScoreRW::readScore(String(u"copypaste_data/copypaste_repeatListSelection.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    score->cmdSelectAll();
    std::vector<EngravingItem*> parentheses;
    for (EngravingItem* e : score->selection().elements()) {
        if (e->isParenthesis()) {
            parentheses.push_back(e);
        }
    }
    ASSERT_FALSE(parentheses.empty());

    score->deselectAll();
    for (EngravingItem* e : parentheses) {
        score->select(e, SelectType::ADD);
    }
    deleteSelection(score);

    EXPECT_TRUE(score->sanityCheck());
    for (const Note* note : allNotes(score->firstMeasure(), nullptr)) {
        EXPECT_FALSE(note->parenthesisInfo());
    }

    delete score;
}

static std::vector<int> durationsOfTrack(const Score* score, track_idx_t track)
{
    std::vector<int> durations;
    for (Segment* s = score->firstSegment(SegmentType::ChordRest); s; s = s->next1(SegmentType::ChordRest)) {
        if (const EngravingItem* e = s->element(track)) {
            durations.push_back(toChordRest(e)->actualTicks().ticks());
        }
    }
    return durations;
}

TEST_F(Engraving_SelectionFilterTests, halveThenDoubleRangeRestoresDurations)
{
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + u"selectionfilter11.mscx");
    ASSERT_TRUE(score);
    score->doLayout();
    const std::vector<int> durations = durationsOfTrack(score, 0);

    score->select(score->firstMeasure());
    score->startCmd(TranslatableString::untranslatable("Selection filter test - halve duration"));
    EditDuration::halfDuration(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    ASSERT_NE(durationsOfTrack(score, 0), durations);
    ASSERT_TRUE(score->selection().isRange());

    doubleDuration(score);

    EXPECT_TRUE(score->selection().isRange());
    EXPECT_EQ(durationsOfTrack(score, 0), durations);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, revertRangeCoversLengthenedElements)
{
    //! [GIVEN] A range over one beat of two voices, of which only the first one is selected
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + u"selectionfilter18.mscx");
    ASSERT_TRUE(score);
    score->doLayout();
    score->selectionFilter().setFiltered(VoicesSelectionFilterTypes::SECOND_VOICE, false);
    //! NOTE: the second beat, where the second voice has a note starting at the end of the range
    ChordRest* cr = toChordRest(score->firstMeasure()->first(SegmentType::ChordRest)->next(SegmentType::ChordRest)->element(0));
    score->select(cr, SelectType::RANGE);
    const Fraction tickEnd = score->selection().tickEnd();

    //! [WHEN] The list made from it is doubled in duration
    movePitch(score, true);
    doubleDuration(score);
    ASSERT_TRUE(score->selection().canRevertToRange());
    ASSERT_TRUE(score->selection().revertToRange());

    //! [EXPECT] The range covers the longer chord
    EXPECT_EQ(score->selection().tickEnd(), tickEnd + (tickEnd - score->selection().tickStart()));

    delete score;
}

//! Two chords of measure 1 of addSlurs.mscx joined by a slur
static MasterScore* readScoreWithSlur()
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    if (!score) {
        return nullptr;
    }
    score->doLayout();

    Segment* first = score->firstMeasure()->first(SegmentType::ChordRest);
    Segment* second = first->next(SegmentType::ChordRest);
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add slur"));
    score->addSlur(toChordRest(first->element(0)), toChordRest(second->element(0)), nullptr);
    score->endCmd();
    return score;
}

static size_t slurCount(const Score* score)
{
    size_t count = 0;
    for (const auto& [tick, spanner] : score->spannerMap().map()) {
        count += spanner->isSlur() ? 1 : 0;
    }
    return count;
}

TEST_F(Engraving_SelectionFilterTests, deleteListFromRangeWithSlur)
{
    MasterScore* score = readScoreWithSlur();
    ASSERT_TRUE(score);
    ASSERT_EQ(slurCount(score), 1u);

    score->select(score->firstMeasure());
    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());
    deleteSelection(score);
    EXPECT_EQ(slurCount(score), 0u);

    //! [EXPECT] The slur was removed once, so that undo brings back only one
    score->undoRedo(true, nullptr);
    EXPECT_EQ(slurCount(score), 1u);
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, deleteListWithReanchoredSlur)
{
    MasterScore* score = readScoreWithSlur();
    ASSERT_TRUE(score);
    ASSERT_EQ(slurCount(score), 1u);

    Segment* second = score->firstMeasure()->first(SegmentType::ChordRest)->next(SegmentType::ChordRest);
    Segment* third = second->next(SegmentType::ChordRest);
    ASSERT_TRUE(third && third->element(0) && third->element(0)->isChord());
    Chord* newStart = toChord(second->element(0));
    Chord* newEnd = toChord(third->element(0));
    Slur* slur = nullptr;
    for (const auto& [tick, spanner] : score->spannerMap().map()) {
        if (spanner->isSlur()) {
            slur = toSlur(spanner);
        }
    }
    ASSERT_TRUE(slur);

    //! [GIVEN] The start of the slur is moved to the next chord, as when editing its anchors
    score->startCmd(TranslatableString::untranslatable("Selection filter test - move slur"));
    slur->undoChangeProperty(Pid::SPANNER_TICK, newStart->tick());
    slur->undoChangeProperty(Pid::SPANNER_TICKS, newEnd->tick() - newStart->tick());
    slur->undoChangeStartEndElements(newStart, newEnd);
    score->endCmd();
    ASSERT_EQ(slur->startElement(), newStart);
    ASSERT_FALSE(slur->spannerSegments().empty());

    //! [WHEN] The slur is deleted together with all notes of its new start chord
    std::vector<EngravingItem*> items { slur->frontSegment() };
    items.insert(items.end(), newStart->notes().begin(), newStart->notes().end());
    score->deselectAll();
    for (EngravingItem* item : items) {
        score->select(item, SelectType::ADD);
    }
    ASSERT_TRUE(score->selection().isList());
    deleteSelection(score);
    EXPECT_EQ(slurCount(score), 0u);

    score->undoRedo(true, nullptr);
    EXPECT_EQ(slurCount(score), 1u);
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, undoOfListWithSlursOnlyRestoresRange)
{
    MasterScore* score = readScoreWithSlur();
    ASSERT_TRUE(score);

    //! [GIVEN] A range where no note position is selected, so that only items which undo cannot select again are listed
    //! NOTE: note positions are only filtered in a range with a chord of several notes
    Chord* chord = toChord(score->firstMeasure()->first(SegmentType::ChordRest)->element(0));
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add note"));
    NoteVal noteVal(chord->upNote()->pitch() + 7);
    NoteInput::addNote(score->transactionManager()->currentOrDummyTransaction(), score, chord, noteVal);
    score->endCmd();
    score->doLayout();
    ASSERT_EQ(chord->notes().size(), 2u);
    score->deselectAll();
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::NONE, true);
    score->selectionFilter().setIncludeSingleNotes(false);
    score->select(score->firstMeasure());
    ASSERT_FALSE(score->selection().elements().empty());
    const Fraction tickEnd = score->selection().tickEnd();

    auto toggleVisible = [score]() {
        score->startCmd(TranslatableString::untranslatable("Selection filter test - toggle visibility"));
        const std::vector<EngravingItem*> elements = score->selection().elements();
        for (EngravingItem* e : elements) {
            e->undoChangeProperty(Pid::VISIBLE, !e->visible());
        }
        score->endCmd();
    };
    toggleVisible();
    toggleVisible();
    ASSERT_TRUE(score->selection().isList());
    ASSERT_TRUE(selectedNotes(score).empty());

    score->undoRedo(true, nullptr);

    ASSERT_TRUE(score->selection().isRange());
    EXPECT_EQ(score->selection().tickEnd(), tickEnd);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, editElsewhereKeepsRangeOfPart)
{
    MasterScore* score = ScoreRW::readScore(String(u"parts_data/part-all.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();
    ASSERT_EQ(score->parts().size(), 2u);

    Excerpt* excerpt = Excerpt::createExcerptsFromParts({ score->parts().front() }, score).front();
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add part score"));
    score->initAndAddExcerpt(excerpt, false);
    score->endCmd();
    Score* partScore = excerpt->excerptScore();
    partScore->doLayout();
    partScore->select(partScore->firstMeasure());
    ASSERT_TRUE(partScore->selection().isRange());

    auto movePitchOfStaff = [score](staff_idx_t staffIdx) {
        score->deselectAll();
        score->select(score->firstMeasure(), SelectType::RANGE, staffIdx);
        movePitch(score, true);
        EXPECT_TRUE(score->selection().isList());
    };

    //! [WHEN] The other part is edited
    movePitchOfStaff(1);

    //! [EXPECT] The range of the part score is kept
    EXPECT_TRUE(partScore->selection().isRange());

    //! [WHEN] The selected passage is edited
    movePitchOfStaff(0);

    //! [EXPECT] The range has turned into a list
    EXPECT_TRUE(partScore->selection().isList());
    EXPECT_TRUE(partScore->selection().canRevertToRange());

    delete score;
}

//! Delete the flattened beam together with the upper note of the first chord, which gets a second note
static void deleteBeamAndUpperNote(MasterScore* score, Chord* chord)
{
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add note"));
    NoteVal noteVal(chord->upNote()->pitch() + 7);
    NoteInput::addNote(score->transactionManager()->currentOrDummyTransaction(), score, chord, noteVal);
    score->endCmd();
    score->doLayout();
    ASSERT_EQ(chord->notes().size(), 2u);
    Beam* beam = chord->beam();
    ASSERT_TRUE(beam);
    score->startCmd(TranslatableString::untranslatable("Selection filter test - flatten beam"));
    beam->undoChangeProperty(Pid::BEAM_NO_SLOPE, true);
    score->endCmd();
    score->doLayout();
    beam = chord->beam();
    ASSERT_TRUE(beam);

    score->deselectAll();
    score->select(chord->upNote(), SelectType::ADD);
    score->select(beam, SelectType::ADD);
    deleteSelection(score);
}

TEST_F(Engraving_SelectionFilterTests, deleteBeamAndOneNoteOfChord)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    Chord* chord = toChord(score->firstMeasure()->first(SegmentType::ChordRest)->element(0));
    deleteBeamAndUpperNote(score, chord);

    //! [EXPECT] The beam is deleted too
    EXPECT_FALSE(chord->beam() && chord->beam()->noSlope());
    EXPECT_EQ(chord->notes().size(), 1u);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, undoDeleteBeamAndOneNoteOfChord)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    Chord* chord = toChord(score->firstMeasure()->first(SegmentType::ChordRest)->element(0));
    deleteBeamAndUpperNote(score, chord);
    Beam* newBeam = chord->beam();
    ASSERT_TRUE(newBeam);

    score->undoRedo(true, nullptr);
    score->doLayout();

    //! [EXPECT] The flat beam is back, and the beam made after the deletion does not keep its chords
    ASSERT_TRUE(chord->beam());
    EXPECT_TRUE(chord->beam()->noSlope());
    EXPECT_NE(chord->beam(), newBeam);
    EXPECT_TRUE(newBeam->elements().empty());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, deleteNoteParenthesesAndOneOfTheirNotes)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    Chord* chord = toChord(score->firstMeasure()->first(SegmentType::ChordRest)->element(0));
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add note with parentheses"));
    NoteVal noteVal(chord->upNote()->pitch() + 7);
    NoteInput::addNote(score->transactionManager()->currentOrDummyTransaction(), score, chord, noteVal);
    EditChord::addChordParentheses(chord, chord->notes());
    score->endCmd();
    score->doLayout();
    ASSERT_EQ(chord->notes().size(), 2u);
    const NoteParenthesisInfo* info = chord->upNote()->parenthesisInfo();
    ASSERT_TRUE(info);
    ASSERT_TRUE(info->leftParen());

    score->deselectAll();
    score->select(chord->downNote(), SelectType::ADD);
    score->select(info->leftParen(), SelectType::ADD);
    deleteSelection(score);

    //! [EXPECT] No parentheses are left on the other note
    ASSERT_EQ(chord->notes().size(), 1u);
    EXPECT_FALSE(chord->upNote()->parenthesisInfo());

    score->undoRedo(true, nullptr);
    ASSERT_EQ(chord->notes().size(), 2u);
    EXPECT_TRUE(chord->upNote()->parenthesisInfo());
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

static size_t countOf(const std::vector<EngravingItem*>& elements, const EngravingItem* item)
{
    return std::count(elements.begin(), elements.end(), item);
}

TEST_F(Engraving_SelectionFilterTests, deleteListFromRangeWithTwoChordTremolo)
{
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + u"selectionfilter16.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] Two chords joined by one tremolo
    Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest)->next(SegmentType::ChordRest)->next(SegmentType::ChordRest);
    ASSERT_TRUE(segment && segment->next(SegmentType::ChordRest));
    ASSERT_TRUE(segment->element(0) && segment->element(0)->isChord());
    const Chord* chord3 = toChord(segment->element(0));
    ASSERT_TRUE(segment->next(SegmentType::ChordRest)->element(0) && segment->next(SegmentType::ChordRest)->element(0)->isChord());
    const Chord* chord4 = toChord(segment->next(SegmentType::ChordRest)->element(0));
    const TremoloTwoChord* tremolo = chord3->tremoloTwoChord();
    ASSERT_TRUE(tremolo);
    ASSERT_EQ(chord4->tremoloTwoChord(), tremolo);

    //! [WHEN] The range becomes a list
    score->select(score->firstMeasure());
    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());

    //! [THEN] The tremolo is listed once, so that deleting it does not remove it twice
    EXPECT_EQ(countOf(score->selection().elements(), tremolo), 1u);

    deleteSelection(score);
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, deleteListFromRangeKeepsNoteParenthesesRemovedWithFilteredChord)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] A chord of two notes with one pair of parentheses around both
    Chord* chord = toChord(score->firstMeasure()->first(SegmentType::ChordRest)->element(0));
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add note with parentheses"));
    NoteVal noteVal(chord->upNote()->pitch() + 7);
    NoteInput::addNote(score->transactionManager()->currentOrDummyTransaction(), score, chord, noteVal);
    EditChord::addChordParentheses(chord, chord->notes());
    score->endCmd();
    score->doLayout();
    ASSERT_EQ(chord->notes().size(), 2u);
    ASSERT_TRUE(chord->upNote()->parenthesisInfo());

    //! [GIVEN] A range which selects the bottom note only, changed into a list
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::NONE, true);
    score->selectionFilter().setIncludeSingleNotes(false);
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::BOTTOM_NOTE, true);
    score->select(score->firstMeasure());
    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());
    ASSERT_TRUE(muse::contains(score->selection().elements(), static_cast<EngravingItem*>(chord->downNote())));
    ASSERT_FALSE(muse::contains(score->selection().elements(), static_cast<EngravingItem*>(chord->upNote())));
    const NoteParenthesisInfo* info = chord->upNote()->parenthesisInfo();
    ASSERT_TRUE(info && info->leftParen() && info->rightParen());

    //! [THEN] Each parenthesis is listed once
    EXPECT_EQ(countOf(score->selection().elements(), info->leftParen()), 1u);
    EXPECT_EQ(countOf(score->selection().elements(), info->rightParen()), 1u);

    //! [WHEN] The list is deleted
    deleteSelection(score);

    //! [THEN] The parentheses are gone with the note, as when the list was made by hand
    ASSERT_EQ(chord->notes().size(), 1u);
    EXPECT_FALSE(chord->upNote()->parenthesisInfo());
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, deleteListWithDiagramOfLinkedStaffDoesNotSelectDeletedDiagram)
{
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + u"selectionfilter11.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] A staff linked to the staff of a fretboard diagram
    Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    FretDiagram* original = nullptr;
    for (EngravingItem* annotation : segment->annotations()) {
        if (annotation->isFretDiagram()) {
            original = toFretDiagram(annotation);
        }
    }
    ASSERT_TRUE(original);
    Staff* oStaff = score->staff(0);
    score->startCmd(TranslatableString::untranslatable("Selection filter test - link staff"));
    Staff* staff = Factory::createStaff(oStaff->part());
    staff->setPart(oStaff->part());
    score->undoInsertStaff(staff, 1, false);
    Excerpt::cloneStaff(oStaff, staff);
    score->endCmd();

    //! [GIVEN] A fretboard diagram with a chord symbol, and its link in the other staff
    original->setHarmony(u"C");
    FretDiagram* d1 = toFretDiagram(original->clone());
    ASSERT_TRUE(d1->harmony());
    d1->setTrack(0);
    FretDiagram* d2 = toFretDiagram(d1->linkedClone());
    ASSERT_TRUE(d2->harmony());
    d2->setScore(score);
    d2->setTrack(VOICES);
    d2->harmony()->setScore(score);
    d2->harmony()->setTrack(VOICES);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - add diagrams"),
                                             [&](Transaction&) {
        score->doUndoAddElement(d1);
        score->doUndoAddElement(d2);
    });
    score->doLayout();
    ASSERT_TRUE(muse::contains(segment->annotations(), static_cast<EngravingItem*>(d1)));
    ASSERT_TRUE(muse::contains(segment->annotations(), static_cast<EngravingItem*>(d2)));
    ASSERT_TRUE(d1->links());
    ASSERT_TRUE(std::find(d1->links()->begin(), d1->links()->end(), d2) != d1->links()->end());
    ASSERT_TRUE(d1->harmony()->links());
    ASSERT_TRUE(std::find(d1->harmony()->links()->begin(), d1->harmony()->links()->end(), d2->harmony()) != d1->harmony()->links()->end());
    Harmony* h1 = d1->harmony();

    //! [WHEN] The chord symbol of one diagram and the other diagram are deleted together
    score->select(h1, SelectType::SINGLE);
    score->select(d2, SelectType::ADD);
    ASSERT_TRUE(score->selection().isList());
    deleteSelection(score);

    //! [THEN] Neither diagram is in the score, and neither is selected
    ASSERT_FALSE(muse::contains(segment->annotations(), static_cast<EngravingItem*>(d1)));
    ASSERT_FALSE(muse::contains(segment->annotations(), static_cast<EngravingItem*>(d2)));
    EXPECT_FALSE(muse::contains(score->selection().elements(), static_cast<EngravingItem*>(d1)));
    EXPECT_FALSE(muse::contains(score->selection().elements(), static_cast<EngravingItem*>(d2)));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, deleteListFromRangeWithFretDiagramAndChordSymbol)
{
    MasterScore* score = ScoreRW::readScore(SELECTIONFILTER_DATA_DIR + u"selectionfilter11.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] A fretboard diagram with a chord symbol
    Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    FretDiagram* diagram = nullptr;
    for (EngravingItem* annotation : segment->annotations()) {
        if (annotation->isFretDiagram()) {
            diagram = toFretDiagram(annotation);
        }
    }
    ASSERT_TRUE(diagram);
    diagram->setHarmony(u"C");
    ASSERT_TRUE(diagram->harmony());
    score->doLayout();

    //! [GIVEN] A range changed into a list, which holds both
    score->select(score->firstMeasure());
    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());
    ASSERT_TRUE(muse::contains(score->selection().elements(), static_cast<EngravingItem*>(diagram)));
    ASSERT_TRUE(muse::contains(score->selection().elements(), static_cast<EngravingItem*>(diagram->harmony())));

    //! [WHEN] The list is deleted
    deleteSelection(score);

    //! [THEN] Nothing that was deleted stays selected
    EXPECT_FALSE(muse::contains(score->selection().elements(), static_cast<EngravingItem*>(diagram)));
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, selectingElsewhereInEditDropsRevertRange)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    score->select(score->firstMeasure());
    ASSERT_TRUE(score->selection().isRange());
    const Measure* second = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(second);
    const Segment* segment = second->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment && segment->element(0) && segment->element(0)->isChord());
    Chord* far = toChord(segment->element(0));

    //! [WHEN] A command selects an element outside the range, as a drop does
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - select elsewhere"),
                                             [&](Transaction&) {
        far->upNote()->undoChangeProperty(Pid::VISIBLE, false);
        score->select(far->upNote(), SelectType::SINGLE);
    });

    //! [THEN] There is no range to go back to, because the user never had it as a list
    ASSERT_FALSE(far->upNote()->visible());
    ASSERT_TRUE(score->selection().isList());
    EXPECT_FALSE(score->selection().canRevertToRange());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, selectingElsewhereInEditOfListWithRangeDropsRevertRange)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] A range changed into a list, which keeps the range
    score->select(score->firstMeasure());
    ASSERT_TRUE(score->selection().isRange());
    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());
    ASSERT_TRUE(score->selection().canRevertToRange());
    const Measure* second = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(second);
    const Segment* segment = second->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment && segment->element(0) && segment->element(0)->isChord());
    Chord* far = toChord(segment->element(0));

    //! [WHEN] A command selects an element outside the range, as a drop does
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - select elsewhere"),
                                             [&](Transaction&) {
        far->upNote()->undoChangeProperty(Pid::VISIBLE, false);
        score->select(far->upNote(), SelectType::SINGLE);
    });

    //! [THEN] There is no range to go back to, because the user never had it as a list
    ASSERT_FALSE(far->upNote()->visible());
    ASSERT_TRUE(score->selection().isList());
    EXPECT_FALSE(score->selection().canRevertToRange());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, selectingElementWithoutPositionInEditDropsRevertRange)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();
    Measure* second = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(second);

    //! [GIVEN] The first measure as a range, then a list
    score->select(score->firstMeasure());
    ASSERT_TRUE(score->selection().isRange());
    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());
    ASSERT_TRUE(score->selection().canRevertToRange());

    //! [WHEN] An edit adds a jump to the second measure and selects it: it is not over any chord or rest
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add jump"));
    Jump* jump = Factory::createJump(second);
    score->undoAddElement(jump);
    score->select(jump, SelectType::SINGLE);
    score->endCmd();
    ASSERT_TRUE(score->selection().isSingle());

    //! [EXPECT] There is no range of the first measure to go back to
    EXPECT_FALSE(score->selection().canRevertToRange());

    delete score;
}

//! Measure 2 of this score is full of notes and rests of the first voice
static MasterScore* readScoreForVoices()
{
    MasterScore* score = ScoreRW::readScore(String(u"exchangevoices_data/exchangevoices-range.mscx"));
    if (score) {
        score->doLayout();
    }
    return score;
}

static void exchangeVoices(Score* score, voice_idx_t voice1, voice_idx_t voice2)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - exchange voices"),
                                             [&](Transaction& tx) {
        ExchangeVoices::exchangeVoicesInSelection(tx, score, voice1, voice2);
    });
}

TEST_F(Engraving_SelectionFilterTests, exchangeVoicesTurnsRangeIntoList)
{
    MasterScore* score = readScoreForVoices();
    ASSERT_TRUE(score);

    //! [GIVEN] The notes are in the second voice, so that exchanging it with the third one adds no rests to the first
    Measure* measure = score->firstMeasure()->nextMeasure();
    score->select(measure);
    exchangeVoices(score, 0, 1);

    //! [GIVEN] A range that starts in the middle of the measure
    Segment* second = measure->first(SegmentType::ChordRest)->next(SegmentType::ChordRest);
    ASSERT_TRUE(second);
    ASSERT_TRUE(second->element(1));
    score->deselectAll();
    score->select(toChordRest(second->element(1)), SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());
    const std::vector<Note*> notes = selectedNotes(score);
    ASSERT_FALSE(notes.empty());

    //! [WHEN] Exchanging the second and third voices
    exchangeVoices(score, 1, 2);

    //! [EXPECT] A list of the moved notes
    ASSERT_TRUE(score->selection().isList());
    EXPECT_TRUE(score->selection().canRevertToRange());
    EXPECT_EQ(selectedNotes(score), notes);
    EXPECT_EQ(notes.front()->voice(), 2u);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, exchangeVoicesOnAnotherStaffKeepsRange)
{
    MasterScore* score = ScoreRW::readScore(String(u"parts_data/part-all.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] A range on the first staff
    score->select(score->firstMeasure(), SelectType::RANGE, 0);
    ASSERT_TRUE(score->selection().isRange());

    auto exchangeVoicesOfStaff = [score](staff_idx_t staffIdx) {
        score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - exchange voices"),
                                                 [&](Transaction&) {
            ExchangeVoices::exchangeVoices(score, score->firstMeasure(), 0, 1, staffIdx, staffIdx + 1);
        });
    };

    //! [WHEN] The voices of the second staff are exchanged
    exchangeVoicesOfStaff(1);

    //! [EXPECT] The range is kept
    EXPECT_TRUE(score->selection().isRange());

    //! [WHEN] The voices of the selected staff are exchanged
    exchangeVoicesOfStaff(0);

    //! [EXPECT] The range has turned into a list
    EXPECT_TRUE(score->selection().isList());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, laissezVibAtRangeStartTurnsRangeIntoList)
{
    MasterScore* score = readScoreForVoices();
    ASSERT_TRUE(score);

    //! [GIVEN] A range with one chord
    Segment* segment = score->firstMeasure()->nextMeasure()->first(SegmentType::ChordRest);
    Chord* chord = toChord(segment->element(0));
    score->select(chord, SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());

    //! [WHEN] Adding a laissez vibrer tie, which has no length
    EditTie::cmdToggleLaissezVib(score);

    //! [EXPECT] A list
    ASSERT_TRUE(chord->upNote()->laissezVib());
    EXPECT_TRUE(score->selection().isList());

    //! [WHEN] Removing it from the range again
    ASSERT_TRUE(score->selection().revertToRange());
    EditTie::cmdToggleLaissezVib(score);

    //! [EXPECT] A list too
    EXPECT_FALSE(chord->upNote()->laissezVib());
    EXPECT_TRUE(score->selection().isList());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, changingSlurStartingBeforeRangeTurnsRangeIntoList)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] A range which starts in the middle of a slur
    Segment* first = score->firstMeasure()->first(SegmentType::ChordRest);
    Segment* second = first->next(SegmentType::ChordRest);
    Segment* third = second->next(SegmentType::ChordRest);
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add slur"));
    Slur* slur = score->addSlur(toChordRest(first->element(0)), toChordRest(third->element(0)), nullptr);
    score->endCmd();
    score->doLayout();
    ASSERT_TRUE(slur);
    ASSERT_FALSE(slur->segmentsEmpty());

    score->select(toChord(second->element(0)), SelectType::RANGE);
    score->select(toChord(third->element(0)), SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());

    //! [WHEN] Hiding the slur, which only records its segment as changed
    score->startCmd(TranslatableString::untranslatable("Selection filter test - hide slur"));
    EngravingItem* slurSegment = slur->frontSegment();
    slurSegment->undoChangeProperty(Pid::VISIBLE, false);
    score->endCmd();

    //! [EXPECT] A list
    EXPECT_TRUE(score->selection().isList());
    EXPECT_TRUE(score->selection().canRevertToRange());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, revertKeepsRangeInsideListedSlur)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] A slur over three chords, and a chord of two notes under its middle
    Segment* first = score->firstMeasure()->first(SegmentType::ChordRest);
    Segment* second = first->next(SegmentType::ChordRest);
    Segment* third = second->next(SegmentType::ChordRest);
    Chord* chord = toChord(second->element(0));
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add slur and note"));
    Slur* slur = score->addSlur(toChordRest(first->element(0)), toChordRest(third->element(0)), nullptr);
    NoteVal noteVal(chord->upNote()->pitch() + 7);
    NoteInput::addNote(score->transactionManager()->currentOrDummyTransaction(), score, chord, noteVal);
    score->endCmd();
    score->doLayout();
    ASSERT_TRUE(slur);
    ASSERT_EQ(chord->notes().size(), 2u);

    //! [GIVEN] A range of that chord only, which selects no note, so that the slur is what gets listed
    score->deselectAll();
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::NONE, true);
    score->selectionFilter().setIncludeSingleNotes(false);
    score->select(chord, SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());

    score->startCmd(TranslatableString::untranslatable("Selection filter test - hide slur"));
    for (EngravingItem* e : std::vector<EngravingItem*>(score->selection().elements())) {
        e->undoChangeProperty(Pid::VISIBLE, false);
    }
    score->endCmd();
    ASSERT_TRUE(score->selection().isList());
    for (const EngravingItem* e : score->selection().elements()) {
        ASSERT_TRUE(e->isSlurSegment());
    }

    //! [WHEN] Reverting
    ASSERT_TRUE(score->selection().revertToRange());

    //! [EXPECT] The range as it was, not the longer one of the slur
    EXPECT_EQ(score->selection().tickStart(), second->tick());
    EXPECT_EQ(score->selection().tickEnd(), third->tick());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, revertKeepsRangeInsideListedSlurWhichGotLonger)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] A slur into the third measure, and a chord of two notes under it
    Segment* first = score->firstMeasure()->first(SegmentType::ChordRest);
    Segment* second = first->next(SegmentType::ChordRest);
    Segment* third = second->next(SegmentType::ChordRest);
    Segment* end = score->firstMeasure()->nextMeasure()->nextMeasure()->first(SegmentType::ChordRest);
    Chord* chord = toChord(second->element(0));
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add slur and note"));
    Slur* slur = score->addSlur(toChordRest(first->element(0)), toChordRest(end->element(0)), nullptr);
    NoteVal noteVal(chord->upNote()->pitch() + 7);
    NoteInput::addNote(score->transactionManager()->currentOrDummyTransaction(), score, chord, noteVal);
    score->endCmd();
    score->doLayout();
    ASSERT_TRUE(slur);
    ASSERT_EQ(chord->notes().size(), 2u);

    //! [GIVEN] A range of that chord only, turned into a list of the slur
    score->deselectAll();
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::NONE, true);
    score->selectionFilter().setIncludeSingleNotes(false);
    score->select(chord, SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());

    score->startCmd(TranslatableString::untranslatable("Selection filter test - hide slur"));
    for (EngravingItem* e : std::vector<EngravingItem*>(score->selection().elements())) {
        e->undoChangeProperty(Pid::VISIBLE, false);
    }
    score->endCmd();
    ASSERT_TRUE(score->selection().isList());

    //! [WHEN] A measure is inserted under the slur, after the range, and then reverting
    const Fraction slurEnd = slur->tick2();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - insert measure"),
                                             [&](Transaction& tx) {
        Score::InsertMeasureOptions options;
        options.needDeselectAll = false;
        // MasterScore hides this overload
        static_cast<Score*>(score)->insertMeasure(tx, ElementType::MEASURE, score->firstMeasure()->nextMeasure(), options);
    });
    ASSERT_GT(slur->tick2(), slurEnd);
    ASSERT_TRUE(score->selection().revertToRange());

    //! [EXPECT] The range as it was
    EXPECT_EQ(score->selection().tickStart(), second->tick());
    EXPECT_EQ(score->selection().tickEnd(), third->tick());

    delete score;
}

//! Turn a range which selects no note into a list of the slurs reaching into it, by hiding them
static void hideListedSlurs(Score* score)
{
    std::vector<const Spanner*> slurs;
    score->startCmd(TranslatableString::untranslatable("Selection filter test - hide slur"));
    for (EngravingItem* e : std::vector<EngravingItem*>(score->selection().elements())) {
        if (e->isSlurSegment()) {
            slurs.push_back(toSlurSegment(e)->spanner());
        }
        e->undoChangeProperty(Pid::VISIBLE, false);
    }
    score->endCmd();

    EXPECT_FALSE(slurs.empty());
    for (const Spanner* slur : slurs) {
        EXPECT_FALSE(slur->visible());
    }
}

static void selectNoNotes(Score* score)
{
    score->deselectAll();
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::NONE, true);
    score->selectionFilter().setIncludeSingleNotes(false);
}

//! selectNoNotes leaves out the notes of chords with several of them only
static void addSecondNote(Score* score, Chord* chord)
{
    const size_t notesBefore = chord->notes().size();
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add note"));
    NoteVal noteVal(chord->upNote()->pitch() + 7);
    NoteInput::addNote(score->transactionManager()->currentOrDummyTransaction(), score, chord, noteVal);
    score->endCmd();
    score->doLayout();
    EXPECT_EQ(chord->notes().size(), notesBefore + 1);
}

static void insertMeasureBefore(Score* score, MeasureBase* before)
{
    const int measuresBefore = score->nmeasures();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - insert measure"),
                                             [&](Transaction& tx) {
        Score::InsertMeasureOptions options;
        options.needDeselectAll = false;
        // MasterScore hides this overload
        score->insertMeasure(tx, ElementType::MEASURE, before, options);
    });
    EXPECT_EQ(score->nmeasures(), measuresBefore + 1);
}

TEST_F(Engraving_SelectionFilterTests, revertKeepsRangeBeforeListedSlurEndWhichMoved)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] A slur into the second measure, ending after its first beat, and the last chord of the first measure
    Segment* first = score->firstMeasure()->first(SegmentType::ChordRest);
    Segment* end = score->firstMeasure()->nextMeasure()->first(SegmentType::ChordRest);
    Segment* last = end->prev1(SegmentType::ChordRest);
    Segment* slurEnd = end->next(SegmentType::ChordRest);
    Chord* chord = toChord(last->element(0));
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add slur"));
    Slur* slur = score->addSlur(toChordRest(first->element(0)), toChordRest(slurEnd->element(0)), nullptr);
    score->endCmd();
    score->doLayout();
    ASSERT_TRUE(slur);
    addSecondNote(score, chord);

    //! [GIVEN] A range of the chord before the end of the slur, turned into a list of the slur
    selectNoNotes(score);
    score->select(chord, SelectType::RANGE);
    hideListedSlurs(score);
    ASSERT_TRUE(score->selection().isList());

    //! [WHEN] A measure is inserted under the slur, after the range, and then reverting
    const Fraction slurEndBefore = slur->tick2();
    insertMeasureBefore(score, score->firstMeasure()->nextMeasure());
    ASSERT_GT(slur->tick2(), slurEndBefore);
    ASSERT_TRUE(score->selection().revertToRange());

    //! [EXPECT] The range as it was, without the new measure
    EXPECT_EQ(score->selection().tickStart(), last->tick());
    EXPECT_EQ(score->selection().tickEnd(), score->firstMeasure()->endTick());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, revertIncludesEndChordOfListedSlurWhichGotLonger)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] A slur over the first two chords, and a range of the first three, turned into a list of the slur
    Segment* first = score->firstMeasure()->first(SegmentType::ChordRest);
    Segment* second = first->next(SegmentType::ChordRest);
    Segment* third = second->next(SegmentType::ChordRest);
    Segment* newEnd = score->firstMeasure()->nextMeasure()->first(SegmentType::ChordRest);
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add slur"));
    Slur* slur = score->addSlur(toChordRest(first->element(0)), toChordRest(second->element(0)), nullptr);
    score->endCmd();
    score->doLayout();
    ASSERT_TRUE(slur);
    for (Segment* segment : { first, second, third }) {
        addSecondNote(score, toChord(segment->element(0)));
    }

    selectNoNotes(score);
    score->select(toChord(first->element(0)), SelectType::RANGE);
    score->select(toChord(third->element(0)), SelectType::RANGE);
    hideListedSlurs(score);
    ASSERT_TRUE(score->selection().isList());

    //! [WHEN] The slur gets an end past the range, and then reverting
    score->startCmd(TranslatableString::untranslatable("Selection filter test - lengthen slur"));
    score->undo(new ChangeSpannerElements(slur, slur->startElement(), newEnd->element(0)));
    slur->undoChangeProperty(Pid::SPANNER_TICKS, newEnd->tick() - slur->tick());
    score->endCmd();
    ASSERT_TRUE(score->selection().revertToRange());

    //! [EXPECT] The range reaches to the end of the new end chord
    EXPECT_EQ(score->selection().tickStart(), first->tick());
    EXPECT_EQ(score->selection().tickEnd(), newEnd->tick() + toChordRest(newEnd->element(0))->actualTicks());

    delete score;
}

//! A slur from the first measure into the fourth one. The chords under it which are to be selected get a second note
static void addSlurOverChords(MasterScore* score, const std::vector<Chord*>& chords)
{
    Segment* first = score->firstMeasure()->first(SegmentType::ChordRest);
    Measure* fourth = score->firstMeasure()->nextMeasure()->nextMeasure()->nextMeasure();
    Segment* end = fourth->first(SegmentType::ChordRest);
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add slur"));
    score->addSlur(toChordRest(first->element(0)), toChordRest(end->element(0)), nullptr);
    score->endCmd();
    score->doLayout();
    for (Chord* chord : chords) {
        addSecondNote(score, chord);
    }
}

//! Beams may be listed too
static const Spanner* listedSpanner(const Score* score)
{
    const Spanner* spanner = nullptr;
    for (const EngravingItem* e : score->selection().elements()) {
        EXPECT_TRUE(e->isSlurSegment() || e->isBeam()) << e->typeName();
        if (e->isSlurSegment()) {
            spanner = toSlurSegment(e)->spanner();
        }
    }
    return spanner;
}

static void expectRangeOverSlur(const Score* score, const Spanner* slur)
{
    EXPECT_EQ(score->selection().tickStart(), slur->tick());
    EXPECT_EQ(score->selection().tickEnd(), slur->tick2() + toChordRest(slur->endElement())->actualTicks());
}

TEST_F(Engraving_SelectionFilterTests, revertFallsBackToListedSlurAfterInsertingMeasureBeforeIt)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] A range of the first chord of the second measure, under a slur, turned into a list of the slur.
    //! After inserting a measure, its ticks are still on chord boundaries and under the slur
    Chord* chord = toChord(score->firstMeasure()->nextMeasure()->first(SegmentType::ChordRest)->element(0));
    addSlurOverChords(score, { chord });
    selectNoNotes(score);
    score->select(chord, SelectType::RANGE);
    hideListedSlurs(score);
    ASSERT_TRUE(score->selection().isList());
    const Spanner* slur = listedSpanner(score);
    ASSERT_TRUE(slur);

    //! [WHEN] A measure is inserted at the start, and then reverting
    insertMeasureBefore(score, score->firstMeasure());
    ASSERT_TRUE(score->selection().revertToRange());

    //! [EXPECT] The ticks of the range are not reused: the range is over the whole slur, including its last chord
    expectRangeOverSlur(score, slur);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, revertInPartFallsBackToListedSlurAfterUndoInScore)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();
    std::vector<Chord*> firstBeats;
    Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest);
    for (int i = 0; i < 4; ++i, segment = segment->next(SegmentType::ChordRest)) {
        firstBeats.push_back(toChord(segment->element(0)));
    }
    addSlurOverChords(score, firstBeats);
    Score* part = TestUtils::createPart(score);
    ASSERT_TRUE(part);
    part->doLayout();

    //! [GIVEN] A measure inserted at the start of the score, and then a range over the first four chords after it in the part,
    //! turned into a list of the slur. After the undo, its ticks are on chord boundaries and under the slur too
    insertMeasureBefore(score, score->firstMeasure());
    Segment* first = part->firstMeasure()->nextMeasure()->first(SegmentType::ChordRest);
    Segment* last = first->next(SegmentType::ChordRest)->next(SegmentType::ChordRest)->next(SegmentType::ChordRest);
    selectNoNotes(part);
    part->select(toChord(first->element(0)), SelectType::RANGE);
    part->select(toChord(last->element(0)), SelectType::RANGE);
    hideListedSlurs(part);
    ASSERT_TRUE(part->selection().isList());
    const Spanner* slur = listedSpanner(part);
    ASSERT_TRUE(slur);
    ASSERT_FALSE(slur->visible());
    const Fraction slurTickBefore = slur->tick();

    //! [WHEN] The score undoes the hiding and the insertion, which does not tell the selection of the part anything
    score->undoRedo(true, nullptr);
    ASSERT_TRUE(slur->visible());
    ASSERT_EQ(slur->tick(), slurTickBefore);
    score->undoRedo(true, nullptr);
    ASSERT_LT(slur->tick(), slurTickBefore);
    ASSERT_TRUE(part->selection().revertToRange());

    //! [EXPECT] The range is over the slur, not over the music which moved to the old ticks
    expectRangeOverSlur(part, slur);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, revertFallsBackToChordOfListedGraceSlur)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    //! [GIVEN] A slur from a grace note to its chord, so that it starts where it ends
    Chord* chord = toChord(score->firstMeasure()->nextMeasure()->first(SegmentType::ChordRest)->element(0));
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add grace note"));
    score->setGraceNote(chord, chord->upNote()->pitch(), NoteType::APPOGGIATURA, Constants::DIVISION / 2);
    score->endCmd();
    score->doLayout();
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add slur"));
    Slur* slur = score->addSlur(chord->graceNotes().at(0), chord, nullptr);
    score->endCmd();
    score->doLayout();
    ASSERT_TRUE(slur);
    ASSERT_EQ(slur->tick(), slur->tick2());
    addSecondNote(score, chord);
    addSecondNote(score, chord->graceNotes().at(0));

    //! [GIVEN] A range of the chord, turned into a list of the slur
    selectNoNotes(score);
    score->select(chord, SelectType::RANGE);
    hideListedSlurs(score);
    ASSERT_TRUE(score->selection().isList());
    //! Only the slur, so the range is not found from a listed note
    for (const EngravingItem* e : score->selection().elements()) {
        ASSERT_TRUE(e->isSlurSegment()) << e->typeName();
    }

    //! [WHEN] A measure is inserted at the start, which moves the slur with the chord, and then reverting
    const Fraction chordTickBefore = chord->tick();
    const Fraction slurTickBefore = slur->tick();
    insertMeasureBefore(score, score->firstMeasure());
    ASSERT_GT(chord->tick(), chordTickBefore);
    ASSERT_GT(slur->tick(), slurTickBefore);
    ASSERT_EQ(slur->tick(), chord->tick());
    ASSERT_TRUE(score->selection().revertToRange());

    //! [EXPECT] The range is over the chord
    EXPECT_EQ(score->selection().tickStart(), chord->tick());
    EXPECT_EQ(score->selection().tickEnd(), chord->tick() + chord->actualTicks());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, revertKeepsRangeAfterJoiningMeasuresAfterList)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();
    Segment* first = score->firstMeasure()->first(SegmentType::ChordRest);
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add slur"));
    score->addSlur(toChordRest(first->element(0)), toChordRest(first->next(SegmentType::ChordRest)->element(0)), nullptr);
    score->endCmd();
    score->doLayout();
    Score* part = TestUtils::createPart(score);
    ASSERT_TRUE(part);
    part->setIsOpen(true); // as in the app, the part is laid out after edits of the score
    part->doLayout();

    //! [GIVEN] A range of four measures of the part, turned into a list of the slur in the first one and the tuplet in the third
    Measure* fourth = part->firstMeasure()->nextMeasure()->nextMeasure()->nextMeasure();
    const Fraction rangeEnd = fourth->endTick();
    selectNoNotes(part);
    part->select(toChord(part->firstMeasure()->first(SegmentType::ChordRest)->element(0)), SelectType::RANGE);
    part->select(toChordRest(fourth->last()->prev1(SegmentType::ChordRest)->element(0)), SelectType::RANGE);
    ASSERT_EQ(part->selection().tickEnd(), rangeEnd);
    hideListedSlurs(part);
    ASSERT_TRUE(part->selection().isList());
    const std::vector<EngravingItem*>& listed = part->selection().elements();
    ASSERT_TRUE(std::any_of(listed.begin(), listed.end(), [](const EngravingItem* e) { return e->isSlurSegment(); }));
    ASSERT_TRUE(std::any_of(listed.begin(), listed.end(), [](const EngravingItem* e) { return e->isTuplet(); }));

    //! [WHEN] The third and fourth measures are joined in the score, and then reverting in the part
    const Measure* third = score->firstMeasure()->nextMeasure()->nextMeasure();
    const Fraction thirdTick = third->tick();
    const Fraction fourthTick = third->nextMeasure()->tick();
    const int measuresBefore = part->nmeasures();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - join measures"),
                                             [&](Transaction& tx) {
        SplitJoinMeasure::joinMeasures(tx, score, thirdTick, fourthTick);
    });
    ASSERT_EQ(part->nmeasures(), measuresBefore - 1);
    const Measure* joined = part->firstMeasure()->nextMeasure()->nextMeasure();
    ASSERT_EQ(joined->tick(), thirdTick);
    ASSERT_EQ(joined->endTick(), rangeEnd);
    ASSERT_TRUE(part->selection().revertToRange());

    //! [EXPECT] The range still has the four measures
    EXPECT_EQ(part->selection().tickStart(), Fraction(0, 1));
    EXPECT_EQ(part->selection().tickEnd(), rangeEnd);

    delete score;
}

//! A part with a list of the notes which a regroup of its range made
static Score* createPartWithRegroupedList(MasterScore* score)
{
    score->doLayout();
    Score* part = TestUtils::createPart(score);
    if (!part) {
        return nullptr;
    }
    part->setIsOpen(true);
    part->doLayout();
    part->select(part->firstMeasure());
    part->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - regroup"),
                                            [&](Transaction& tx) {
        Regroup::regroupNotesAndRestsInSelection(tx, part);
    });
    return part;
}

TEST_F(Engraving_SelectionFilterTests, undoWhichDoesNothingInTextEditKeepsListOfPart)
{
    MasterScore* score = ScoreRW::readScore(String(u"rhythmicGrouping_data/group8ths4-4.mscx"));
    ASSERT_TRUE(score);
    Score* part = createPartWithRegroupedList(score);
    ASSERT_TRUE(part);
    ASSERT_TRUE(part->selection().isList());
    const std::vector<Note*> listed = selectedNotes(part);
    ASSERT_FALSE(listed.empty());

    //! [GIVEN] A text which is edited, and nothing was done since the edit began
    Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    StaffText* text = Factory::createStaffText(segment);
    {
        EditData ed;
        ed.element = text;
        auto ted = std::make_shared<TextEditData>(text);
        ted->e = text;
        ted->startUndoIdx = score->undoStack()->currentIndex();
        ed.addData(ted);

        //! [WHEN] The undo is asked for: it does nothing in the score, as the text has no changes to undo
        score->undoRedo(true, &ed);
    }
    delete text;

    //! [THEN] The notes are still in the score, and the part still lists them
    ASSERT_EQ(score->undoStack()->currentIndex(), score->undoStack()->size());
    EXPECT_TRUE(part->selection().isList());
    EXPECT_EQ(selectedNotes(part), listed);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, undoInPartOfListKeepsListWhichStaysInScore)
{
    MasterScore* score = ScoreRW::readScore(String(u"rhythmicGrouping_data/group8ths4-4.mscx"));
    ASSERT_TRUE(score);
    Score* part = createPartWithRegroupedList(score);
    ASSERT_TRUE(part);

    //! [GIVEN] A list in the part, and a later edit in the score which does not touch its notes
    ASSERT_TRUE(part->selection().isList());
    const std::vector<Note*> listed = selectedNotes(part);
    ASSERT_FALSE(listed.empty());
    Measure* last = score->lastMeasure();
    ASSERT_TRUE(last);
    Segment* lastSegment = last->first(SegmentType::ChordRest);
    ASSERT_TRUE(lastSegment && lastSegment->element(0));
    ASSERT_TRUE(last != score->firstMeasure());
    EngravingItem* lastItem = lastSegment->element(0);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - hide"),
                                             [&](Transaction&) {
        lastItem->undoChangeProperty(Pid::VISIBLE, false);
    });
    ASSERT_FALSE(lastItem->visible());
    ASSERT_TRUE(part->selection().isList());
    ASSERT_EQ(selectedNotes(part), listed);

    //! [WHEN] That edit is undone
    score->undoRedo(true, nullptr);

    //! [THEN] The list of the part is left alone
    ASSERT_TRUE(lastItem->visible());
    EXPECT_TRUE(part->selection().isList());
    EXPECT_EQ(selectedNotes(part), listed);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, redoWhichRemovesListedNoteOfPartClearsSelection)
{
    MasterScore* score = ScoreRW::readScore(String(u"rhythmicGrouping_data/group8ths4-4.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();
    Score* part = TestUtils::createPart(score);
    ASSERT_TRUE(part);
    part->setIsOpen(true);
    part->doLayout();

    //! [GIVEN] A note deleted in the score and brought back
    Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment && segment->element(0) && segment->element(0)->isChord());
    score->select(toChord(segment->element(0))->upNote(), SelectType::SINGLE);
    deleteSelection(score);
    ASSERT_FALSE(score->firstMeasure()->first(SegmentType::ChordRest)->element(0)->isChord());
    score->undoRedo(true, nullptr);
    part->doLayout();

    //! [GIVEN] A single note selected in the part: a list without a range
    Segment* partSegment = part->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(partSegment && partSegment->element(0) && partSegment->element(0)->isChord());
    Note* partNote = toChord(partSegment->element(0))->upNote();
    part->select(partNote, SelectType::SINGLE);
    ASSERT_TRUE(part->selection().isList());
    ASSERT_FALSE(part->selection().canRevertToRange());

    //! [WHEN] The deletion is redone
    score->undoRedo(false, nullptr);
    part->doLayout();

    //! [THEN] The part does not select the note which is gone
    EXPECT_TRUE(part->selection().isNone());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, undoOfRewrittenMeasuresDoesNotKeepTheirNotesSelectedInPart)
{
    MasterScore* score = ScoreRW::readScore(String(u"rhythmicGrouping_data/group8ths4-4.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();
    Score* part = TestUtils::createPart(score);
    ASSERT_TRUE(part);
    part->setIsOpen(true);
    part->doLayout();

    //! [GIVEN] The time signature is changed: the measures are written again, with new notes
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - time signature"),
                                             [&](Transaction& tx) {
        TimeSig* ts = Factory::createTimeSig(score->dummy());
        ts->setSig(Fraction(3, 4));
        EditTimeSig::addTimeSig(tx, score, score->firstMeasure(), 0, ts, false);
    });
    score->doLayout();
    part->doLayout();
    Segment* partSegment = part->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(partSegment && partSegment->element(0) && partSegment->element(0)->isChord());
    Note* partNote = toChord(partSegment->element(0))->upNote();
    part->select(partNote, SelectType::SINGLE);
    ASSERT_TRUE(part->selection().isList());

    //! [WHEN] It is undone
    score->undoRedo(true, nullptr);
    part->doLayout();

    //! [THEN] The part does not list a note which is not in the score
    for (Note* note : selectedNotes(part)) {
        EXPECT_TRUE(muse::contains(allNotes(part->firstMeasure(), nullptr), note));
    }

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, undoOfInsertedMeasureDoesNotKeepItsRestSelectedInPart)
{
    MasterScore* score = ScoreRW::readScore(String(u"rhythmicGrouping_data/group8ths4-4.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();
    Score* part = TestUtils::createPart(score);
    ASSERT_TRUE(part);
    part->setIsOpen(true);
    part->doLayout();
    const int measuresBefore = static_cast<int>(part->nmeasures());

    //! [GIVEN] A measure inserted in the part, and its rest selected
    part->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - insert measure"),
                                            [&](Transaction& tx) {
        part->insertMeasure(tx, ElementType::MEASURE, part->firstMeasure());
    });
    part->doLayout();
    ASSERT_EQ(static_cast<int>(part->nmeasures()), measuresBefore + 1);
    Segment* segment = part->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment && segment->element(0) && segment->element(0)->isRest());
    EngravingItem* rest = segment->element(0);
    part->select(rest, SelectType::SINGLE);
    ASSERT_TRUE(part->selection().isList());

    //! [WHEN] The insertion is undone
    score->undoRedo(true, nullptr);
    part->doLayout();

    //! [THEN] The part does not list the rest of a measure which is gone
    ASSERT_EQ(static_cast<int>(part->nmeasures()), measuresBefore);
    for (EngravingItem* e : part->selection().elements()) {
        const Measure* m = e->findMeasure();
        bool inScore = false;
        for (const Measure* x = part->firstMeasure(); x; x = x->nextMeasure()) {
            inScore = inScore || x == m;
        }
        EXPECT_TRUE(inScore);
    }

    delete score;
}

//! The nth chord of the second measure of exchangevoices-range.mscx: a partial tie comes in at the first chord,
//! a laissez vibrer tie and a tie leave the fourth, and a partial tie leaves the fifth
static Chord* voicesChord(const Score* score, size_t n)
{
    Segment* segment = score->firstMeasure()->nextMeasure()->first(SegmentType::ChordRest);
    for (; n > 0 && segment; --n) {
        segment = segment->next(SegmentType::ChordRest);
    }
    return segment && segment->element(0) && segment->element(0)->isChord() ? toChord(segment->element(0)) : nullptr;
}

//! A selection holds a tie itself or one of its segments
static bool isListedTie(const Score* score, const Tie* tie)
{
    for (const EngravingItem* e : score->selection().elements()) {
        if (e == tie || (e->isTieSegment() && static_cast<const SpannerSegment*>(e)->spanner() == tie)) {
            return true;
        }
    }
    return false;
}

TEST_F(Engraving_SelectionFilterTests, undoInPartKeepsListWithLaissezVibWhichStaysInScore)
{
    MasterScore* score = readScoreForVoices();
    ASSERT_TRUE(score);
    Score* part = TestUtils::createPart(score);
    ASSERT_TRUE(part);
    part->setIsOpen(true);
    part->doLayout();

    //! [GIVEN] A list in the part with a laissez vibrer tie, which is a spanner of its own
    Chord* chord = voicesChord(part, 3);
    ASSERT_TRUE(chord);
    ASSERT_TRUE(chord->upNote()->laissezVib());
    part->select(chord, SelectType::RANGE);
    movePitch(part, true);
    ASSERT_TRUE(part->selection().isList());
    ASSERT_TRUE(isListedTie(part, chord->upNote()->laissezVib()));
    const std::vector<EngravingItem*> listed = part->selection().elements();

    //! [GIVEN] A later edit in the score which does not touch the list
    EngravingItem* rest = score->firstMeasure()->first(SegmentType::ChordRest)->element(0);
    ASSERT_TRUE(rest);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - hide"),
                                             [&](Transaction&) {
        rest->undoChangeProperty(Pid::VISIBLE, false);
    });
    ASSERT_FALSE(rest->visible());
    ASSERT_EQ(part->selection().elements(), listed);

    //! [WHEN] That edit is undone
    score->undoRedo(true, nullptr);
    ASSERT_TRUE(rest->visible());

    //! [THEN] Every element of the list is still in the part, so the list stays
    EXPECT_TRUE(part->selection().isList());
    EXPECT_EQ(part->selection().elements(), listed);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, undoInPartOfListFromRangeGivesRangeBack)
{
    MasterScore* score = ScoreRW::readScore(String(u"rhythmicGrouping_data/group8ths4-4.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();
    Score* part = TestUtils::createPart(score);
    ASSERT_TRUE(part);
    part->setIsOpen(true);
    part->doLayout();

    //! [GIVEN] A range in the part, regrouped: the part lists the new notes
    part->select(part->firstMeasure());
    ASSERT_TRUE(part->selection().isRange());
    const Fraction tickEnd = part->selection().tickEnd();
    part->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - regroup"),
                                            [&](Transaction& tx) {
        Regroup::regroupNotesAndRestsInSelection(tx, part);
    });
    ASSERT_TRUE(part->selection().isList());
    ASSERT_TRUE(part->selection().canRevertToRange());
    ASSERT_FALSE(selectedNotes(part).empty());

    //! [WHEN] The edit is undone: it removes the new notes, and only the selection of the score is restored
    score->undoRedo(true, nullptr);
    part->doLayout();

    //! [EXPECT] The part has the range back, and does not list notes which are not in the score
    EXPECT_TRUE(part->selection().isRange());
    EXPECT_EQ(part->selection().tickEnd(), tickEnd);
    const std::vector<Note*> notesAfterUndo = allNotes(part->firstMeasure(), nullptr);
    ASSERT_FALSE(notesAfterUndo.empty());
    for (Note* note : selectedNotes(part)) {
        EXPECT_TRUE(muse::contains(notesAfterUndo, note));
    }

    //! [WHEN] The edit is redone
    score->undoRedo(false, nullptr);
    part->doLayout();

    //! [EXPECT] Nothing in the part is selected that the redo took out of the score
    const std::vector<Note*> notesAfterRedo = allNotes(part->firstMeasure(), nullptr);
    ASSERT_FALSE(notesAfterRedo.empty());
    for (Note* note : selectedNotes(part)) {
        EXPECT_TRUE(muse::contains(notesAfterRedo, note));
    }

    delete score;
}

// An edit turns a range into a list, and what range Delete only shortens or leaves alone is not listed,
// so that Delete on the list removes what is highlighted and nothing else

static bool isListed(const Score* score, const EngravingItem* item)
{
    return muse::contains(score->selection().elements(), const_cast<EngravingItem*>(item));
}

static bool isListedSpanner(const Score* score, const Spanner* spanner)
{
    for (const EngravingItem* e : score->selection().elements()) {
        if (e->isSpannerSegment() && toSpannerSegment(e)->spanner() == spanner) {
            return true;
        }
    }
    return false;
}

static bool hasBarLine(const Score* score)
{
    for (const EngravingItem* e : score->selection().elements()) {
        if (e->isBarLine()) {
            return true;
        }
    }
    return false;
}

//! The nth chord of the first measure of addSlurs.mscx, which holds eight eighths
static Chord* nthChord(const Score* score, size_t n)
{
    Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest);
    for (; n > 0 && segment; --n) {
        segment = segment->next(SegmentType::ChordRest);
    }
    return segment && segment->element(0) && segment->element(0)->isChord() ? toChord(segment->element(0)) : nullptr;
}

static MasterScore* readScoreForUnlisting()
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    if (score) {
        score->doLayout();
    }
    return score;
}

template<class T>
static T* addLine(Score* score, T* line, const Fraction& tick, const Fraction& ticks)
{
    line->setTrack(0);
    line->setTrack2(0);
    line->setTick(tick);
    line->setTicks(ticks);
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add line"));
    score->undoAddElement(line);
    score->endCmd();
    score->doLayout();
    return line;
}

static Ottava* addOttava(Score* score, const Fraction& tick, const Fraction& ticks)
{
    return addLine(score, Factory::createOttava(score->dummy()), tick, ticks);
}

static Hairpin* addHairpin(Score* score, const Fraction& tick, const Fraction& ticks)
{
    return addLine(score, Factory::createHairpin(score->dummy()), tick, ticks);
}

static Spanner* findSpanner(const Score* score, ElementType type)
{
    for (const auto& [tick, spanner] : score->spannerMap().map()) {
        if (spanner->type() == type) {
            return spanner;
        }
    }
    return nullptr;
}

static void toggleVisible(Score* score)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - toggle visible"),
                                             [&](Transaction& tx) {
        EditVisibility::toggleVisible(tx, score);
    });
}

//! The second chord of the first measure as a range, with the spanner reaching over it
static Chord* selectSecondChord(Score* score)
{
    Chord* chord = nthChord(score, 1);
    if (chord) {
        score->select(chord, SelectType::RANGE);
    }
    return chord;
}

TEST_F(Engraving_SelectionFilterTests, listFromRangeDropsEnclosingOttava)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Ottava* ottava = addOttava(score, Fraction(0, 1), Fraction(1, 1));
    ASSERT_TRUE(ottava);
    Chord* chord = selectSecondChord(score);
    ASSERT_TRUE(chord);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_EQ(score->selection().tickStart(), chord->tick());
    ASSERT_EQ(score->selection().tickEnd(), chord->endTick());
    ASSERT_TRUE(isListedSpanner(score, ottava));

    //! [WHEN] The range is edited
    movePitch(score, true);

    //! [EXPECT] The ottava reaches outside of the range, so it is not highlighted anymore
    ASSERT_TRUE(score->selection().isList());
    EXPECT_FALSE(isListedSpanner(score, ottava));
    EXPECT_TRUE(isListed(score, chord->upNote()));
    EXPECT_TRUE(score->selection().canRevertToRange());

    //! [WHEN] Deleting the list
    deleteSelection(score);

    //! [EXPECT] The ottava is untouched
    ASSERT_TRUE(findSpanner(score, ElementType::OTTAVA));
    EXPECT_EQ(findSpanner(score, ElementType::OTTAVA)->tick(), Fraction(0, 1));
    EXPECT_EQ(findSpanner(score, ElementType::OTTAVA)->ticks(), Fraction(1, 1));
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, backToRangeAndUndoRedoOfListWithoutEnclosingOttava)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Ottava* ottava = addOttava(score, Fraction(0, 1), Fraction(1, 1));
    ASSERT_TRUE(ottava);
    Chord* chord = selectSecondChord(score);
    ASSERT_TRUE(chord);
    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());
    ASSERT_FALSE(isListedSpanner(score, ottava));

    //! [WHEN] Going back to the range
    ASSERT_TRUE(score->selection().revertToRange());

    //! [EXPECT] The range is the same, and highlights the ottava again
    EXPECT_TRUE(score->selection().isRange());
    EXPECT_EQ(score->selection().tickStart(), chord->tick());
    EXPECT_EQ(score->selection().tickEnd(), chord->endTick());
    EXPECT_TRUE(isListedSpanner(score, ottava));

    //! [WHEN] Editing again, undoing and redoing
    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());
    score->undoRedo(true, nullptr);
    EXPECT_TRUE(score->selection().isRange());
    EXPECT_TRUE(isListedSpanner(score, ottava));
    score->undoRedo(false, nullptr);

    //! [EXPECT] The redo does not bring the ottava back into the list
    EXPECT_TRUE(score->selection().isList());
    EXPECT_FALSE(isListedSpanner(score, ottava));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, listFromRangeDropsHairpinEndingInsideRange)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Chord* chord = nthChord(score, 1);
    ASSERT_TRUE(chord);
    //! [GIVEN] A hairpin which starts before the range and ends at its end
    Hairpin* hairpin = addHairpin(score, Fraction(0, 1), chord->endTick());
    ASSERT_TRUE(hairpin);
    ASSERT_EQ(hairpin->tick2(), chord->endTick());
    selectSecondChord(score);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_TRUE(isListedSpanner(score, hairpin));

    movePitch(score, true);

    //! [EXPECT] Delete on the range would shorten it, Delete on the list leaves it
    ASSERT_TRUE(score->selection().isList());
    EXPECT_FALSE(isListedSpanner(score, hairpin));
    deleteSelection(score);
    ASSERT_TRUE(findSpanner(score, ElementType::HAIRPIN));
    EXPECT_EQ(findSpanner(score, ElementType::HAIRPIN)->ticks(), chord->endTick());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, listFromRangeKeepsHairpinInsideRange)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Chord* first = nthChord(score, 0);
    Chord* second = nthChord(score, 1);
    ASSERT_TRUE(first && second);
    Hairpin* hairpin = addHairpin(score, first->tick(), second->endTick() - first->tick());
    ASSERT_TRUE(hairpin);
    score->select(first, SelectType::SINGLE);
    score->select(second, SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_EQ(score->selection().tickEnd(), second->endTick());
    ASSERT_TRUE(isListedSpanner(score, hairpin));

    movePitch(score, true);

    //! [EXPECT] Delete on the range removes it, so it stays highlighted and Delete removes it
    ASSERT_TRUE(score->selection().isList());
    EXPECT_TRUE(isListedSpanner(score, hairpin));
    deleteSelection(score);
    EXPECT_FALSE(findSpanner(score, ElementType::HAIRPIN));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, listFromRangeDropsEnclosingSlurAndKeepsSlurEndingInside)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Chord* first = nthChord(score, 0);
    Chord* second = nthChord(score, 1);
    Chord* third = nthChord(score, 2);
    Chord* fourth = nthChord(score, 3);
    ASSERT_TRUE(first && second && third && fourth);
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add slurs"));
    Slur* enclosing = score->addSlur(first, fourth, nullptr);
    Slur* endingInside = score->addSlur(first, third, nullptr);
    score->endCmd();
    score->doLayout();
    ASSERT_TRUE(enclosing && endingInside);
    //! The range of the second and the third chord
    score->select(second, SelectType::SINGLE);
    score->select(third, SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_EQ(score->selection().tickStart(), second->tick());
    ASSERT_EQ(score->selection().tickEnd(), third->endTick());
    ASSERT_TRUE(isListedSpanner(score, enclosing));
    ASSERT_TRUE(isListedSpanner(score, endingInside));

    movePitch(score, true);

    //! [EXPECT] Delete on the range removes a slur with an end inside, but not one which encloses the range
    ASSERT_TRUE(score->selection().isList());
    EXPECT_FALSE(isListedSpanner(score, enclosing));
    EXPECT_TRUE(isListedSpanner(score, endingInside));
    deleteSelection(score);
    EXPECT_EQ(slurCount(score), 1u);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, listFromRangeDropsTempoTextAndRehearsalMark)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    TempoText* tempo = Factory::createTempoText(segment);
    tempo->setTrack(0);
    tempo->setXmlText(u"Allegro");
    RehearsalMark* mark = Factory::createRehearsalMark(segment);
    mark->setTrack(0);
    mark->setXmlText(u"A");
    TempoText* ownTempo = Factory::createTempoText(segment);
    ownTempo->setTrack(0);
    ownTempo->setXmlText(u"Presto");
    ownTempo->setSystemFlag(false);
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add texts"));
    score->undoAddElement(tempo);
    score->undoAddElement(mark);
    score->undoAddElement(ownTempo);
    score->endCmd();
    score->doLayout();
    ASSERT_TRUE(tempo->systemFlag());
    ASSERT_TRUE(mark->systemFlag());
    ASSERT_FALSE(ownTempo->systemFlag());

    score->select(score->firstMeasure());
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_TRUE(isListed(score, tempo));
    ASSERT_TRUE(isListed(score, mark));
    ASSERT_TRUE(isListed(score, ownTempo));

    movePitch(score, true);

    //! [EXPECT] Delete on the range keeps the system text, and removes the text which is not
    ASSERT_TRUE(score->selection().isList());
    EXPECT_FALSE(isListed(score, tempo));
    EXPECT_FALSE(isListed(score, mark));
    EXPECT_TRUE(isListed(score, ownTempo));
    deleteSelection(score);
    EXPECT_TRUE(segment->findAnnotation(ElementType::TEMPO_TEXT, 0, 0) != nullptr);
    EXPECT_TRUE(segment->findAnnotation(ElementType::REHEARSAL_MARK, 0, 0) != nullptr);

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, listFromRangeDropsBarLineInsideRange)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Chord* third = nthChord(score, 2);
    Chord* fourth = nthChord(score, 3);
    ASSERT_TRUE(third && fourth);

    //! [GIVEN] A barline in the middle of the measure
    EditData dropData(0);
    BarLine* barLine = Factory::createBarLine(score->dummy());
    barLine->setBarLineType(BarLineType::NORMAL);
    dropData.dropElement = barLine;
    dropData.track = 0;
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection filter test - add barline"),
                                             [&](Transaction& tx) {
        third->drop(tx, dropData);
    });
    score->doLayout();
    ASSERT_TRUE(score->firstMeasure()->findSegment(SegmentType::BarLine, fourth->tick()));

    score->select(third, SelectType::SINGLE);
    score->select(fourth, SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_TRUE(hasBarLine(score));

    movePitch(score, true);

    //! [EXPECT] Delete on the range keeps the barline
    ASSERT_TRUE(score->selection().isList());
    EXPECT_FALSE(hasBarLine(score));
    deleteSelection(score);
    EXPECT_TRUE(score->firstMeasure()->findSegment(SegmentType::BarLine, fourth->tick()));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, handMadeListKeepsEnclosingOttava)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Ottava* ottava = addOttava(score, Fraction(0, 1), Fraction(1, 1));
    Chord* chord = nthChord(score, 1);
    ASSERT_TRUE(ottava && chord);
    ASSERT_FALSE(ottava->spannerSegments().empty());

    score->select(ottava->spannerSegments().front(), SelectType::SINGLE);
    score->select(chord->upNote(), SelectType::ADD);
    ASSERT_TRUE(score->selection().isList());
    EXPECT_FALSE(score->selection().canRevertToRange());
    movePitch(score, true);

    //! [EXPECT] What the user picked stays picked
    EXPECT_TRUE(isListedSpanner(score, ottava));
    deleteSelection(score);
    EXPECT_FALSE(findSpanner(score, ElementType::OTTAVA));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, listOfOnlyDroppedElementsStaysRange)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Ottava* ottava = addOttava(score, Fraction(0, 1), Fraction(1, 1));
    ASSERT_TRUE(ottava);
    Chord* chord = nthChord(score, 1);
    ASSERT_TRUE(chord);
    //! The range has a chord of two notes, so that the filter can leave out all notes
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add note"));
    NoteVal noteVal(chord->upNote()->pitch() + 7);
    NoteInput::addNote(score->transactionManager()->currentOrDummyTransaction(), score, chord, noteVal);
    score->endCmd();
    score->doLayout();
    ASSERT_EQ(chord->notes().size(), 2u);
    score->selectionFilter().setFiltered(NotesInChordSelectionFilterTypes::NONE, true);
    score->selectionFilter().setIncludeSingleNotes(false);
    score->select(chord, SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_EQ(score->selection().elements().size(), ottava->spannerSegments().size());
    ASSERT_TRUE(isListedSpanner(score, ottava));

    //! [WHEN] The only highlighted element is changed, not hidden
    score->startCmd(TranslatableString::untranslatable("Selection filter test - move below"));
    for (EngravingItem* e : std::vector<EngravingItem*>(score->selection().elements())) {
        ASSERT_TRUE(e->isSpannerSegment());
        toSpannerSegment(e)->spanner()->undoChangeProperty(Pid::PLACEMENT, PlacementV::BELOW);
    }
    score->endCmd();
    ASSERT_EQ(ottava->placement(), PlacementV::BELOW);

    //! [EXPECT] Nothing is left to list, so the range stays
    EXPECT_TRUE(score->selection().isRange());
    EXPECT_FALSE(score->selection().canRevertToRange());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, hideKeepsEnclosingLinesListedAndShowRoundTrips)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Ottava* ottava = addOttava(score, Fraction(0, 1), Fraction(1, 1));
    Hairpin* hairpin = addHairpin(score, Fraction(0, 1), Fraction(2, 1));
    ASSERT_TRUE(ottava && hairpin);
    Chord* chord = selectSecondChord(score);
    ASSERT_TRUE(chord);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_TRUE(isListedSpanner(score, ottava));
    ASSERT_TRUE(isListedSpanner(score, hairpin));

    //! [WHEN] The range is hidden
    toggleVisible(score);
    ASSERT_FALSE(chord->upNote()->visible());
    ASSERT_FALSE(ottava->visible());

    //! [EXPECT] Everything stays highlighted
    ASSERT_TRUE(score->selection().isList());
    EXPECT_TRUE(isListedSpanner(score, ottava));
    EXPECT_TRUE(isListedSpanner(score, hairpin));
    EXPECT_TRUE(score->selection().canRevertToRange());

    //! [WHEN] And shown again
    toggleVisible(score);

    //! [EXPECT] Everything is visible again
    EXPECT_TRUE(chord->upNote()->visible());
    EXPECT_TRUE(ottava->visible());
    EXPECT_TRUE(hairpin->visible());
    EXPECT_TRUE(isListedSpanner(score, ottava));

    //! [WHEN] Hiding, editing something else, deleting
    toggleVisible(score);
    movePitch(score, true);
    ASSERT_TRUE(score->selection().isList());

    //! [EXPECT] The list made by hiding is not ruled again: Delete removes what is highlighted
    EXPECT_TRUE(isListedSpanner(score, ottava));
    deleteSelection(score);
    EXPECT_FALSE(findSpanner(score, ElementType::OTTAVA));
    EXPECT_FALSE(findSpanner(score, ElementType::HAIRPIN));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, hideWholeMeasureWithBeamsAndRestKeepsLinesListed)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();
    Hairpin* hairpin = addHairpin(score, Fraction(0, 1), Fraction(2, 1));
    ASSERT_TRUE(hairpin);
    //! The second measure has a chord and a rest, the first one beamed eighths
    score->select(score->firstMeasure());
    score->select(score->firstMeasure()->nextMeasure(), SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_TRUE(isListedSpanner(score, hairpin));

    toggleVisible(score);

    //! [EXPECT] Whatever layout changes in the transaction, a hide is still a hide
    ASSERT_TRUE(score->selection().isList());
    EXPECT_TRUE(isListedSpanner(score, hairpin));
    EXPECT_FALSE(hairpin->visible());

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, hideWithMultimeasureRestInScoreKeepsLinesListed)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    //! [GIVEN] Empty measures at the end which form a multimeasure rest
    for (int i = 0; i < 3; ++i) {
        insertMeasureBefore(score, nullptr);
    }
    score->startCmd(TranslatableString::untranslatable("Selection filter test - multimeasure rests"));
    score->undoChangeStyleVal(Sid::createMultiMeasureRests, true);
    score->endCmd();
    score->doLayout();
    bool hasMMRest = false;
    for (Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        hasMMRest = hasMMRest || m->mmRest();
    }
    ASSERT_TRUE(hasMMRest);

    Ottava* ottava = addOttava(score, Fraction(0, 1), Fraction(1, 1));
    ASSERT_TRUE(ottava);
    selectSecondChord(score);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_TRUE(isListedSpanner(score, ottava));

    //! [WHEN] Hiding the range, the layout of the edit goes over the multimeasure rest
    toggleVisible(score);

    //! [EXPECT] A hide is still a hide, the line stays selected
    ASSERT_TRUE(score->selection().isList());
    EXPECT_FALSE(ottava->visible());
    EXPECT_TRUE(isListedSpanner(score, ottava));

    //! [WHEN] Showing again
    toggleVisible(score);

    //! [EXPECT] Everything is shown
    EXPECT_TRUE(ottava->visible());
    EXPECT_TRUE(isListedSpanner(score, ottava));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, hideTogetherWithAnotherChangeUnlistsEnclosingOttava)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Ottava* ottava = addOttava(score, Fraction(0, 1), Fraction(1, 1));
    ASSERT_TRUE(ottava);
    Chord* chord = selectSecondChord(score);
    ASSERT_TRUE(chord);
    ASSERT_TRUE(isListedSpanner(score, ottava));

    score->startCmd(TranslatableString::untranslatable("Selection filter test - hide and move below"));
    for (EngravingItem* e : std::vector<EngravingItem*>(score->selection().elements())) {
        e->undoChangeProperty(Pid::VISIBLE, false);
        if (e->isSpannerSegment()) {
            toSpannerSegment(e)->spanner()->undoChangeProperty(Pid::PLACEMENT, PlacementV::BELOW);
        } else {
            e->undoChangeProperty(Pid::PLACEMENT, PlacementV::BELOW);
        }
    }
    score->endCmd();
    ASSERT_FALSE(ottava->visible());

    //! [EXPECT] It is an ordinary edit
    ASSERT_TRUE(score->selection().isList());
    EXPECT_FALSE(isListedSpanner(score, ottava));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, listFromRangeInPartDropsOttavaAndHideKeepsIt)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    ASSERT_TRUE(addOttava(score, Fraction(0, 1), Fraction(1, 1)));
    Score* part = TestUtils::createPart(score);
    ASSERT_TRUE(part);
    part->setIsOpen(true);
    part->doLayout();
    Spanner* partOttava = findSpanner(part, ElementType::OTTAVA);
    ASSERT_TRUE(partOttava);
    Chord* chord = nthChord(part, 1);
    ASSERT_TRUE(chord);
    part->select(chord, SelectType::RANGE);
    ASSERT_TRUE(part->selection().isRange());
    ASSERT_TRUE(isListedSpanner(part, partOttava));

    //! [WHEN] The range of the part is hidden
    toggleVisible(part);
    ASSERT_FALSE(chord->upNote()->visible());

    //! [EXPECT] The ottava stays highlighted
    ASSERT_TRUE(part->selection().isList());
    EXPECT_TRUE(isListedSpanner(part, partOttava));

    //! [WHEN] Another range of the part is edited
    part->deselectAll();
    part->select(chord, SelectType::RANGE);
    ASSERT_TRUE(part->selection().isRange());
    movePitch(part, true);

    //! [EXPECT] The ottava is left out
    ASSERT_TRUE(part->selection().isList());
    EXPECT_FALSE(isListedSpanner(part, partOttava));

    delete score;
}

static void addStaffTextToChord(Score* score, Chord* chord)
{
    StaffText* text = Factory::createStaffText(chord->segment());
    text->setTrack(chord->track());
    score->undoAddElement(text);
}

TEST_F(Engraving_SelectionFilterTests, listFromRangeKeepsTieToNextChord)
{
    MasterScore* score = readScoreForVoices();
    ASSERT_TRUE(score);
    Chord* chord = voicesChord(score, 2);
    ASSERT_TRUE(chord);
    Tie* tie = chord->upNote()->tieFor();
    ASSERT_TRUE(tie);

    //! [GIVEN] A range of the chord whose note is tied to the next one
    score->select(chord, SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_TRUE(isListedTie(score, tie));

    //! [WHEN] The range becomes a list
    movePitch(score, true);

    //! [EXPECT] The tie is listed: it goes with its note
    ASSERT_TRUE(score->selection().isList());
    EXPECT_TRUE(isListedTie(score, tie));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, listFromRangeKeepsLaissezVib)
{
    MasterScore* score = readScoreForVoices();
    ASSERT_TRUE(score);
    Chord* chord = voicesChord(score, 3);
    ASSERT_TRUE(chord);
    LaissezVib* laissezVib = chord->upNote()->laissezVib();
    ASSERT_TRUE(laissezVib);

    //! [GIVEN] A range of the chord whose note has a laissez vibrer tie
    score->select(chord, SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_TRUE(isListedTie(score, laissezVib));

    //! [WHEN] The range becomes a list
    movePitch(score, true);

    //! [EXPECT] The tie is listed
    ASSERT_TRUE(score->selection().isList());
    EXPECT_TRUE(isListedTie(score, laissezVib));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, listFromRangeKeepsPartialTies)
{
    MasterScore* score = readScoreForVoices();
    ASSERT_TRUE(score);
    Chord* first = voicesChord(score, 0);
    Chord* last = voicesChord(score, 4);
    ASSERT_TRUE(first && last);
    Tie* incoming = first->upNote()->tieBack();
    Tie* outgoing = last->upNote()->tieFor();
    ASSERT_TRUE(incoming && outgoing);
    ASSERT_TRUE(incoming->isPartialTie() && outgoing->isPartialTie());

    //! [GIVEN] A range of the chord which a partial tie comes into and the one which a partial tie leaves
    score->select(first, SelectType::SINGLE);
    score->select(last, SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_TRUE(isListedTie(score, incoming));
    ASSERT_TRUE(isListedTie(score, outgoing));

    //! [WHEN] The range becomes a list
    movePitch(score, true);

    //! [EXPECT] The partial ties are listed with their notes
    ASSERT_TRUE(score->selection().isList());
    EXPECT_TRUE(isListedTie(score, incoming));
    EXPECT_TRUE(isListedTie(score, outgoing));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, hideTogetherWithAddedElementUnlistsEnclosingOttava)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Ottava* ottava = addOttava(score, Fraction(0, 1), Fraction(1, 1));
    ASSERT_TRUE(ottava);
    Chord* chord = selectSecondChord(score);
    ASSERT_TRUE(chord);
    ASSERT_TRUE(isListedSpanner(score, ottava));

    //! [WHEN] The edit hides the range and also adds an element
    score->startCmd(TranslatableString::untranslatable("Selection filter test - hide and add text"));
    for (EngravingItem* e : std::vector<EngravingItem*>(score->selection().elements())) {
        e->undoChangeProperty(Pid::VISIBLE, false);
    }
    addStaffTextToChord(score, chord);
    score->endCmd();
    ASSERT_FALSE(ottava->visible());

    //! [EXPECT] It is an ordinary edit
    ASSERT_TRUE(score->selection().isList());
    EXPECT_FALSE(isListedSpanner(score, ottava));

    delete score;
}

//! Four empty measures at the end, with a text on the third: the text splits the multimeasure rest
static Measure* addEmptyMeasuresWithBreakingText(MasterScore* score)
{
    for (int i = 0; i < 4; ++i) {
        insertMeasureBefore(score, nullptr);
    }
    Measure* third = score->lastMeasure()->prevMeasure();
    Segment* segment = third ? third->first(SegmentType::ChordRest) : nullptr;
    if (!segment || !segment->element(0)) {
        return nullptr;
    }
    score->startCmd(TranslatableString::untranslatable("Selection filter test - add text"));
    StaffText* text = Factory::createStaffText(segment);
    text->setTrack(0);
    score->undoAddElement(text);
    score->endCmd();
    return third;
}

static void enableMultimeasureRests(Score* score)
{
    score->startCmd(TranslatableString::untranslatable("Selection filter test - multimeasure rests"));
    score->undoChangeStyleVal(Sid::createMultiMeasureRests, true);
    score->endCmd();
    score->doLayout();
}

static int multimeasureRestLength(const Measure* first)
{
    return first->mmRest() ? first->mmRest()->mmRestCount() : 0;
}

TEST_F(Engraving_SelectionFilterTests, hideWhichRegroupsMultimeasureRestsKeepsLinesListed)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Measure* third = addEmptyMeasuresWithBreakingText(score);
    ASSERT_TRUE(third);
    enableMultimeasureRests(score);
    Measure* firstEmpty = third->prevMeasure()->prevMeasure();
    ASSERT_EQ(multimeasureRestLength(firstEmpty), 2);

    //! [GIVEN] A range from the second chord to the text, which an ottava reaches over
    Ottava* ottava = addOttava(score, Fraction(0, 1), Fraction(1, 1));
    ASSERT_TRUE(ottava);
    Chord* chord = selectSecondChord(score);
    ASSERT_TRUE(chord);
    score->select(third->first(SegmentType::ChordRest)->element(0), SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_TRUE(isListedSpanner(score, ottava));

    //! [WHEN] Hiding the range hides the text, so the multimeasure rests are one
    toggleVisible(score);
    ASSERT_EQ(multimeasureRestLength(firstEmpty), 4);

    //! [EXPECT] A hide is still a hide, the line stays selected
    ASSERT_TRUE(score->selection().isList());
    EXPECT_FALSE(ottava->visible());
    EXPECT_TRUE(isListedSpanner(score, ottava));

    //! [WHEN] Showing again
    toggleVisible(score);

    //! [EXPECT] Everything is shown
    EXPECT_TRUE(ottava->visible());
    EXPECT_TRUE(isListedSpanner(score, ottava));

    delete score;
}

TEST_F(Engraving_SelectionFilterTests, hideWhichRegroupsMultimeasureRestsOfPartKeepsLinesListed)
{
    MasterScore* score = readScoreForUnlisting();
    ASSERT_TRUE(score);
    Measure* third = addEmptyMeasuresWithBreakingText(score);
    ASSERT_TRUE(third);
    Score* part = TestUtils::createPart(score);
    ASSERT_TRUE(part);
    part->setIsOpen(true);
    enableMultimeasureRests(part);
    Measure* partFirstEmpty = part->lastMeasure()->prevMeasure()->prevMeasure()->prevMeasure();
    ASSERT_EQ(multimeasureRestLength(partFirstEmpty), 2);

    //! [GIVEN] A range in the score from the second chord to the text, which an ottava reaches over
    Ottava* ottava = addOttava(score, Fraction(0, 1), Fraction(1, 1));
    ASSERT_TRUE(ottava);
    Chord* chord = selectSecondChord(score);
    ASSERT_TRUE(chord);
    score->select(third->first(SegmentType::ChordRest)->element(0), SelectType::RANGE);
    ASSERT_TRUE(score->selection().isRange());
    ASSERT_TRUE(isListedSpanner(score, ottava));

    //! [WHEN] Hiding the range regroups the multimeasure rests of the part, not those of the score
    toggleVisible(score);
    ASSERT_EQ(multimeasureRestLength(partFirstEmpty), 4);

    //! [EXPECT] The line stays selected
    ASSERT_TRUE(score->selection().isList());
    EXPECT_FALSE(ottava->visible());
    EXPECT_TRUE(isListedSpanner(score, ottava));

    delete score;
}
