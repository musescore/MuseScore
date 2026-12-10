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

#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"

#include "engraving/editing/paste.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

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
    MeasureBase* rangeStart = score->measureBaseAtIdx(0);
    MeasureBase* rangeEnd = score->measureBaseAtIdx(4);
    MeasureBase* auxMeasure = score->measureBaseAtIdx(25);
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
    rangeStart = score->measureBaseAtIdx(5);
    rangeEnd = score->measureBaseAtIdx(9);
    auxMeasure = score->measureBaseAtIdx(30);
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
    rangeStart = score->measureBaseAtIdx(10);
    rangeEnd = score->measureBaseAtIdx(14);
    auxMeasure = score->measureBaseAtIdx(35);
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
    rangeStart = score->measureBaseAtIdx(15);
    rangeEnd = score->measureBaseAtIdx(19);
    auxMeasure = score->measureBaseAtIdx(40);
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
    rangeStart = score->measureBaseAtIdx(20);
    rangeEnd = score->measureBaseAtIdx(24);
    auxMeasure = score->measureBaseAtIdx(45);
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
    MeasureBase* currentMeasure = score->measureBaseAtIdx(0);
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

    currentMeasure = score->measureBaseAtIdx(1);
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

    currentMeasure = score->measureBaseAtIdx(2);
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

    currentMeasure = score->measureBaseAtIdx(3);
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
