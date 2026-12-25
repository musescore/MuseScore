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

#include <gtest/gtest.h>

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/layoutbreak.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t SELRANGE_DATA_DIR("selectionrange_data/");

class Engraving_SelectionRangeTests : public ::testing::Test
{
public:
    void verifyDelete(MasterScore* score, size_t spanners);
    void verifyNoDelete(MasterScore* score, size_t spanners);
    void deleteVoice(int voice, const muse::io::path_t& filename);

    MasterScore* createScoreWithFramesBeforeSectionBreak();
    MasterScore* createScoreEndingWithFrame();
    void selectSectionFromMeasure(Score* score, int measureIdx);
};

void Engraving_SelectionRangeTests::verifyDelete(MasterScore* score, size_t spanners)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection range delete tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
    });

    EXPECT_EQ(score->spanner().size(), spanners - 1);
    score->undoRedo(true, 0);
    EXPECT_EQ(score->spanner().size(), spanners);
}

void Engraving_SelectionRangeTests::verifyNoDelete(MasterScore* score, size_t spanners)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection range delete tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
    });

    EXPECT_EQ(score->spanner().size(), spanners);
    score->undoRedo(true, 0);
    EXPECT_EQ(score->spanner().size(), spanners);
}

// One staff of 16 empty 4/4 measures, with two frames after measure 8, the second holding a section break
MasterScore* Engraving_SelectionRangeTests::createScoreWithFramesBeforeSectionBreak()
{
    MasterScore* score = compat::ScoreAccess::createMasterScoreWithBaseStyle(nullptr);
    Part* part = new Part(score);
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection range tests"), [&](Transaction& tx) {
        score->appendMeasures(16);
        score->insertBox(tx, ElementType::VBOX, score->crMeasure(8));
        MeasureBase* frame = score->insertBox(tx, ElementType::VBOX, score->crMeasure(8));

        LayoutBreak* sectionBreak = Factory::createLayoutBreak(frame);
        sectionBreak->setLayoutBreakType(LayoutBreakType::SECTION);
        sectionBreak->setTrack(0);
        score->undoAddElement(sectionBreak);
    });

    return score;
}

// One staff of 16 empty 4/4 measures, with a section break on measure 8 and a frame at the end
MasterScore* Engraving_SelectionRangeTests::createScoreEndingWithFrame()
{
    MasterScore* score = compat::ScoreAccess::createMasterScoreWithBaseStyle(nullptr);
    Part* part = new Part(score);
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));
    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection range tests"), [&](Transaction& tx) {
        score->appendMeasures(16);
        score->insertBox(tx, ElementType::VBOX);

        LayoutBreak* sectionBreak = Factory::createLayoutBreak(score->crMeasure(7));
        sectionBreak->setLayoutBreakType(LayoutBreakType::SECTION);
        sectionBreak->setTrack(0);
        score->undoAddElement(sectionBreak);
    });

    return score;
}

void Engraving_SelectionRangeTests::selectSectionFromMeasure(Score* score, int measureIdx)
{
    score->select(score->crMeasure(measureIdx)->first(SegmentType::ChordRest)->element(0), SelectType::RANGE);
    score->cmdSelectSection();
}

static EngravingItem* chordRestAtBeat(Score* score, int beat, int half = 0)
{
    int division = Constants::DIVISION;
    int tick = beat * division + half * division / 2;
    return score->tick2segment(Fraction::fromTicks(tick), false, SegmentType::ChordRest, false)->element(0);
}

/**
 * @brief Engraving_SelectionRangeTests_selRangeAndSpanners
 * @details Each measure in this test consists of two notes with "non-normal" noteheads, and a spanner. This test goes through each measure
 *          and makes a range selection from the first non-normal notehead to the second. If the notehead types for the given measure are
 *          both "plus", then we expect the corresponding spanner to be included in the range selection. If the noteheads are "crossed", we
 *          expect the spanner not to be included in the range selection...
 */
TEST_F(Engraving_SelectionRangeTests, selRangeAndSpanners)
{
    MasterScore* score = ScoreRW::readScore(SELRANGE_DATA_DIR + "selrangeandspanners.mscx");
    ASSERT_TRUE(score);

    score->doLayout();

    const SpannerMap& spannerMap = score->spannerMap();

    for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
        score->deselectAll();

        Note* startNote = nullptr;
        Note* endNote = nullptr;

        // Setup: Find all the spanners in this measure...
        std::unordered_set<const Spanner*> spannersInMeasure;
        auto spanners = spannerMap.findContained(measure->tick().ticks(), measure->endTick().ticks());
        for (auto i : spanners) {
            const Spanner* sp = i.value;
            spannersInMeasure.emplace(sp);
        }

        // Setup: Find start/end notes to make our range selection...
        for (Segment* segment = measure->first(SegmentType::ChordRest); segment; segment = segment->next(SegmentType::ChordRest)) {
            mu::engraving::EngravingItem* element = segment->element(0);
            if (!element || !element->isChord()) {
                continue;
            }

            Chord* chord = toChord(element);
            if (chord->notes().empty()) {
                continue;
            }

            for (Note* note : chord->notes()) {
                if (const Spanner* tie = note->tieFor()) {
                    //! NOTE: Ties are not present in score->spannerMap(), add them now...
                    spannersInMeasure.emplace(tie);
                }
                if (note->headGroup() == NoteHeadGroup::HEAD_NORMAL) {
                    continue;
                }

                // Found a non-normal notehead - set start/endNote...
                if (!startNote) {
                    startNote = note;
                } else {
                    endNote = note;
                }
            }
        }

        //! [GIVEN] Start/end notes for our range selection, and spanner(s) in the same measure...
        IF_ASSERT_FAILED(startNote && endNote && !spannersInMeasure.empty() && spannersInMeasure.size() < 3) {
            delete score;
            return;
        }

        //! [WHEN] A range selection is made from the start note to the end note...
        score->select(startNote);
        score->select(endNote, SelectType::RANGE);

        //! [EXPECT] The selection status of each spanner matches our expectation...
        const bool shouldBeSelected = startNote->headGroup() == NoteHeadGroup::HEAD_PLUS;
        for (const Spanner* spanner : spannersInMeasure) {
            EXPECT_EQ(spanner->selected(), shouldBeSelected);
            if (spanner->selected() != shouldBeSelected) {
                LOGD() << "INCORRECT SPANNER SELECTION STATE IN MEASURE " << measure->measureNumber() + 1;
            }
        }
    }

    delete score;
}

TEST_F(Engraving_SelectionRangeTests, deleteSegmentWithSlur)
{
    /*
     *  Score looks like this:
     *  ss - start slur, es - end slur, q - quarter note, e - eighth note
     *
     *  ss es ss   es
     *  q  q  q  e e
     */
    MasterScore* score = ScoreRW::readScore(SELRANGE_DATA_DIR + "selectionrangedelete01.mscx");
    ASSERT_TRUE(score);

    score->doLayout();
    size_t spanners = score->spanner().size();

    score->select(chordRestAtBeat(score, 0), SelectType::RANGE);
    verifyDelete(score, spanners);
    score->deselectAll();

    score->select(chordRestAtBeat(score, 1), SelectType::RANGE);
    verifyDelete(score, spanners);
    score->deselectAll();

    score->select(chordRestAtBeat(score, 2), SelectType::RANGE);
    verifyDelete(score, spanners);
    score->deselectAll();

    score->select(chordRestAtBeat(score, 3), SelectType::RANGE);
    verifyNoDelete(score, spanners);
    score->deselectAll();

    score->select(chordRestAtBeat(score, 3, 1), SelectType::RANGE);
    verifyDelete(score, spanners);
    score->deselectAll();

    delete score;
}

TEST_F(Engraving_SelectionRangeTests, deleteSegmentWithSpanner)
{
    /*
     *  Score looks like this:
     *  ss - start spanner, es - end spanner, q - quarter note
     *
     *  ss    es
     *  q  q  q
     */
    MasterScore* score = ScoreRW::readScore(SELRANGE_DATA_DIR + "selectionrangedelete02.mscx");
    ASSERT_TRUE(score);

    score->doLayout();

    size_t spanners = score->spanner().size();

    score->select(chordRestAtBeat(score, 0), SelectType::RANGE);
    verifyNoDelete(score, spanners);
//      verifyDelete(score,spanners);
    score->deselectAll();

    score->select(chordRestAtBeat(score, 1), SelectType::RANGE);
    verifyNoDelete(score, spanners);
    score->deselectAll();

    score->select(chordRestAtBeat(score, 2), SelectType::RANGE);
    verifyNoDelete(score, spanners);
    score->deselectAll();

    score->select(chordRestAtBeat(score, 0), SelectType::RANGE);
    score->select(chordRestAtBeat(score, 2), SelectType::RANGE);
    verifyDelete(score, spanners);
    score->deselectAll();

    delete score;
}

void Engraving_SelectionRangeTests::deleteVoice(int voice, const muse::io::path_t& filename)
{
    MasterScore* score = ScoreRW::readScore(SELRANGE_DATA_DIR + filename + ".mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);

    VoicesSelectionFilterTypes voiceFilterType = VoicesSelectionFilterTypes((int)VoicesSelectionFilterTypes::FIRST_VOICE + voice);
    score->selectionFilter().setFiltered(voiceFilterType, false);
    score->select(m1, SelectType::RANGE);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection range delete tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
    });

    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, filename + ".mscx",
                                            SELRANGE_DATA_DIR + filename + "-ref.mscx"));
    delete score;
}

TEST_F(Engraving_SelectionRangeTests, deleteVoice1)
{
    deleteVoice(0, "selectionrangedelete03");
}

TEST_F(Engraving_SelectionRangeTests, deleteVoice2)
{
    deleteVoice(1, "selectionrangedelete04");
}

TEST_F(Engraving_SelectionRangeTests, deleteSkipAnnotations)
{
    MasterScore* score = ScoreRW::readScore(SELRANGE_DATA_DIR + "selectionrangedelete05.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);

    ElementsSelectionFilterTypes annotationFilterType = ElementsSelectionFilterTypes((int)ElementsSelectionFilterTypes::CHORD_SYMBOL);
    score->selectionFilter().setFiltered(annotationFilterType, false);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection range delete tests"), [&](Transaction& tx) {
        score->cmdSelectAll();
        score->cmdDeleteSelection(tx);
    });

    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "selectionrangedelete05.mscx",
                                            SELRANGE_DATA_DIR + "selectionrangedelete05-ref.mscx"));
    delete score;
}

TEST_F(Engraving_SelectionRangeTests, deletePartialNestedTuplets)
{
    // A score where each measure contains a tuplet with nested tuplets.
    // In each measure, some notes have the 'x' notehead.
    // We make a range selection consisting of those 'x' noteheads, and delete the selection.

    MasterScore* score = ScoreRW::readScore(SELRANGE_DATA_DIR + "selectionrangedelete06_partialnestedtuplets.mscx");
    ASSERT_TRUE(score);

    for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
        SCOPED_TRACE("Measure no " + std::to_string(measure->measureNumber()));

        score->deselectAll();

        for (Segment* segment = measure->first(SegmentType::ChordRest); segment; segment = segment->next(SegmentType::ChordRest)) {
            mu::engraving::EngravingItem* element = segment->element(0);
            if (!element || !element->isChord()) {
                continue;
            }

            Chord* chord = toChord(element);
            if (chord->notes().empty()) {
                continue;
            }

            Note* note = chord->notes().front();
            if (note->headGroup() == NoteHeadGroup::HEAD_CROSS) {
                score->select(note, SelectType::RANGE);
            }
        }

        if (score->selection().isRange()) {
            score->cmdDeleteSelection(score->transactionManager()->currentOrDummyTransaction());

            EXPECT_TRUE(score->sanityCheck());
        }
    }

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "selectionrangedelete06_partialnestedtuplets.mscx",
                                            SELRANGE_DATA_DIR + "selectionrangedelete06_partialnestedtuplets-ref.mscx"));
}

TEST_F(Engraving_SelectionRangeTests, rangeDeleteBoxes)
{
    MasterScore* score = ScoreRW::readScore(SELRANGE_DATA_DIR + "selectionrangedelete07_boxes.mscx");
    EXPECT_TRUE(score);

    score->doLayout();

    score->startCmd(TranslatableString::untranslatable("Selection range delete tests"));
    score->cmdSelectAll();
    score->endCmd();

    const Selection& sel = score->selection();
    EXPECT_TRUE(sel.isRange());
    LOGD() << sel.startMeasureBase()->typeName();
    EXPECT_TRUE(sel.startMeasureBase() && sel.startMeasureBase()->isVBox());
    EXPECT_TRUE(sel.endMeasureBase() && sel.endMeasureBase()->isHBox());

    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection range delete tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
    });

    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "selectionrangedelete07_boxes.mscx",
                                            SELRANGE_DATA_DIR + "selectionrangedelete07_boxes-ref.mscx"));
    delete score;
}

TEST_F(Engraving_SelectionRangeTests, deleteSelectionListElements)
{
    MasterScore* score = ScoreRW::readScore(SELRANGE_DATA_DIR + "list-delete-crash.mscx");
    ASSERT_TRUE(score);

    std::vector<EngravingItem*> notes;
    std::vector<EngravingItem*> harmonies;
    std::vector<EngravingItem*> rests;

    auto collectAndCheckCount = [&](size_t noteCount, size_t harmonyCount, size_t restCount) {
        notes.clear();
        harmonies.clear();
        rests.clear();

        score->scanElements([&](EngravingItem* item) {
            if (item->isNote()) {
                notes.push_back(item);
            } else if (item->isHarmony()) {
                harmonies.push_back(item);
            } else if (item->isRest()) {
                rests.push_back(item);
            }
        });

        EXPECT_EQ(noteCount, notes.size());
        EXPECT_EQ(harmonyCount, harmonies.size());
        EXPECT_EQ(restCount, rests.size());
    };

    collectAndCheckCount(4, 2, 33);

    score->select(notes.front(), SelectType::SINGLE);
    score->select(notes.back(), SelectType::RANGE);
    score->deselect(harmonies.front());
    score->selection().setState(SelState::LIST);

    EXPECT_EQ(13, score->selection().elements().size());
    EXPECT_EQ(13, score->selection().uniqueElements().size());

    score->transactionManager()->transaction(TranslatableString::untranslatable("Selection range delete tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
    });

    collectAndCheckCount(0, 2, 36);

    score->undoRedo(true, nullptr);

    collectAndCheckCount(4, 2, 33);

    delete score;
}

/**
 *  Select section before frames, the last holding a section break, ends on the measure before the frames.
 */
TEST_F(Engraving_SelectionRangeTests, selectSectionFramesBeforeSectionBreak)
{
    // [GIVEN] Two frames after measure 8, the second with a section break
    std::unique_ptr<MasterScore> score(createScoreWithFramesBeforeSectionBreak());
    MeasureBase* firstFrame = score->crMeasure(7)->next();
    ASSERT_TRUE(firstFrame->isVBox() && !firstFrame->sectionBreak());
    ASSERT_TRUE(firstFrame->next()->isVBox() && firstFrame->next()->sectionBreak());

    // [WHEN] Measure 1 is selected, then its section
    selectSectionFromMeasure(score.get(), 0);

    // [THEN] Measures 1-8 are selected
    EXPECT_EQ(score->selection().tickStart(), score->crMeasure(0)->tick());
    EXPECT_EQ(score->selection().tickEnd(), score->crMeasure(7)->endTick());
}

/**
 *  Select section in the last section of a score ending with a frame selects up to the last measure.
 */
TEST_F(Engraving_SelectionRangeTests, selectSectionScoreEndingWithFrame)
{
    // [GIVEN] A section break on measure 8 and a frame at the end of the score
    std::unique_ptr<MasterScore> score(createScoreEndingWithFrame());
    ASSERT_TRUE(score->last()->isVBox());

    // [WHEN] Measure 12 is selected, then its section
    selectSectionFromMeasure(score.get(), 11);

    // [THEN] Measures 9-16 are selected
    EXPECT_EQ(score->selection().tickStart(), score->crMeasure(8)->tick());
    EXPECT_EQ(score->selection().tickEnd(), score->crMeasure(15)->endTick());
}
