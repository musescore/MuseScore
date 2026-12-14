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

#include <QMimeData>

#include "engraving/internal/qmimedataadapter.h"

#include "engraving/dom/chord.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/durationtype.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/slur.h"

#include "engraving/editing/paste.h"
#include "engraving/editing/transaction/transaction.h"

#include "io/path.h"
#include "utils/scorerw.h"
#include "utils/scorecomp.h"
#include "utils/testutils.h"

using namespace mu::engraving;

static const muse::io::path_t COPYPASTE_DATA_DIR("copypaste_data/");

class Engraving_CopyPasteTests : public ::testing::Test
{
public:
    void copypaste(const muse::io::path_t& filename);
    void copypastestaff(const muse::io::path_t& filename);
    void copypastevoice(const muse::io::path_t& filename, int);
    void copypastetuplet(const muse::io::path_t& filename);
    void copypastenote(const muse::io::path_t& filename, Fraction = Fraction(1, 1));
};

//---------------------------------------------------------
//    copy measure 2, paste into measure 4
//---------------------------------------------------------

void Engraving_CopyPasteTests::copypaste(const muse::io::path_t& filename)
{
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + filename + ".mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();      // src
    ASSERT_TRUE(m2);
    Measure* m3 = m2->nextMeasure();
    ASSERT_TRUE(m3);
    Measure* m4 = m3->nextMeasure();      // dst
    ASSERT_TRUE(m4);

    score->select(m2);
    if (score->nstaves() > 1) {
        score->select(m2, SelectType::RANGE, score->nstaves() - 1);
    }
    EXPECT_TRUE(score->selection().canCopy());
    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    QByteArray ba = score->selection().mimeData().toQByteArray();
    mimeData->setData(mimeType, ba);

    ASSERT_TRUE(m4->first()->element(0));
    score->select(m4->first()->element(0));

    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, filename + ".mscx", COPYPASTE_DATA_DIR + filename + "-ref.mscx"));
    delete score;
}

TEST_F(Engraving_CopyPasteTests, copypaste01)
{
    copypaste("copypaste01");    // start slur
}

TEST_F(Engraving_CopyPasteTests, copypaste02)
{
    copypaste("copypaste02");    // end slur
}

TEST_F(Engraving_CopyPasteTests, copypaste03)
{
    copypaste("copypaste03");    // slur
}

TEST_F(Engraving_CopyPasteTests, copypaste04)
{
    copypaste("copypaste04");    // start tie
}

TEST_F(Engraving_CopyPasteTests, copypaste05)
{
    copypaste("copypaste05");    // end tie
}

TEST_F(Engraving_CopyPasteTests, copypaste06)
{
    copypaste("copypaste06");    // tie
}

TEST_F(Engraving_CopyPasteTests, copypaste07)
{
    copypaste("copypaste07");    // start ottava
}

TEST_F(Engraving_CopyPasteTests, copypaste08)
{
    copypaste("copypaste08");    // end ottava
}

TEST_F(Engraving_CopyPasteTests, copypaste09)
{
    copypaste("copypaste09");    // ottava
}

TEST_F(Engraving_CopyPasteTests, copypaste10)
{
    copypaste("copypaste10");    // two slurs
}

TEST_F(Engraving_CopyPasteTests, copypaste11)
{
    copypaste("copypaste11");    // grace notes
}

TEST_F(Engraving_CopyPasteTests, copypaste12)
{
    copypaste("copypaste12");    // voices
}

TEST_F(Engraving_CopyPasteTests, copypaste19)
{
    copypaste("copypaste19");    // chord symbols
}

TEST_F(Engraving_CopyPasteTests, copypaste22)
{
    copypaste("copypaste22");    // cross-staff slur
}

TEST_F(Engraving_CopyPasteTests, copypaste23)
{
    copypaste("copypaste23");    // full measure tuplet 10/8
}

TEST_F(Engraving_CopyPasteTests, copypaste24)
{
    copypaste("copypaste24");    // more complex non reduced tuplet
}

TEST_F(Engraving_CopyPasteTests, copypaste25)
{
    copypaste("copypaste25");    // copy full measure rest
}

TEST_F(Engraving_CopyPasteTests, copypaste26)
{
    copypaste("copypaste26");    // Copy chords (#298541)
}

TEST_F(Engraving_CopyPasteTests, copypaste27)
{
    copypaste("copypaste27");    // Paste after local time signature (#18940)
}

//! Copy the first measure with a slur between its two voices, paste it into the second one.
//! Returns the number of slurs added by pasting
static size_t pasteCrossVoiceSlur(track_idx_t startTrack, std::optional<VoicesSelectionFilterTypes> filteredVoice)
{
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + "copypaste18.mscx");
    score->doLayout();
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1->nextMeasure();

    Segment* first = m1->first(SegmentType::ChordRest);
    Segment* third = m1->findSegment(SegmentType::ChordRest, Fraction(2, 4));
    score->startCmd(TranslatableString::untranslatable("Copy/paste tests - add slur"));
    score->addSlur(toChordRest(first->element(startTrack)), toChordRest(third->element(1 - startTrack)), nullptr);
    score->endCmd();
    score->doLayout();
    const size_t spannerCount = score->spanner().size();

    score->select(m1, SelectType::RANGE, 0);
    if (filteredVoice) {
        score->selectionFilter().setFiltered(*filteredVoice, false);
    }

    QMimeData mimeData;
    mimeData.setData(score->selection().mimeType(), score->selection().mimeData().toQByteArray());

    score->deselectAll();
    if (filteredVoice) {
        score->selectionFilter().setFiltered(*filteredVoice, true);
    }
    score->select(m2, SelectType::RANGE);

    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(&mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();
    score->doLayout();

    const size_t added = score->spanner().size() - spannerCount;
    delete score;
    return added;
}

TEST_F(Engraving_CopyPasteTests, copypasteCrossVoiceSlur)
{
    for (track_idx_t startTrack : { 0, 1 }) {
        //! [EXPECT] The slur is pasted together with both of its chords
        EXPECT_EQ(pasteCrossVoiceSlur(startTrack, std::nullopt), 1u) << "start track " << startTrack;

        //! [EXPECT] No slur is pasted if the chord at one of its ends is not copied
        EXPECT_EQ(pasteCrossVoiceSlur(startTrack, VoicesSelectionFilterTypes::FIRST_VOICE), 0u) << "start track " << startTrack;
        EXPECT_EQ(pasteCrossVoiceSlur(startTrack, VoicesSelectionFilterTypes::SECOND_VOICE), 0u) << "start track " << startTrack;
    }
}

//---------------------------------------------------------
//    copy measure 2 from first staff, paste into staff 2
//---------------------------------------------------------

void Engraving_CopyPasteTests::copypastevoice(const muse::io::path_t& filename, int voice)
{
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + filename + ".mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);

    // create a range selection on 2 and 3 beat of first measure
    SegmentType segTypeCR = SegmentType::ChordRest;
    Segment* s = m1->first(segTypeCR)->next1(segTypeCR);
    score->select(toChord(s->element(voice))->notes().at(0));
    s = s->next(SegmentType::ChordRest);
    score->select(s->element(voice), SelectType::RANGE);

    EXPECT_TRUE(score->selection().canCopy());
    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeType, score->selection().mimeData().toQByteArray());

    //paste to second measure
    score->select(m2->first()->element(0));

    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, filename + ".mscx", COPYPASTE_DATA_DIR + filename + "-ref.mscx"));
    delete score;
}

TEST_F(Engraving_CopyPasteTests, copypaste2Voice)
{
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + "copypaste13.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);

    // select 2 chord rests at the start of the first measure
    Segment* s = m1->first(SegmentType::ChordRest);
    score->select(toChord(s->element(0))->notes().at(0));
    s = s->next(SegmentType::ChordRest);
    score->select(s->element(0), SelectType::RANGE);

    EXPECT_TRUE(score->selection().canCopy());
    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeType, score->selection().mimeData().toQByteArray());

    // paste into the second CR of second measure
    Segment* secondCRSeg = m2->first()->next1(SegmentType::ChordRest);
    score->select(secondCRSeg->element(0));

    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copypaste13.mscx", COPYPASTE_DATA_DIR + "copypaste13-ref.mscx"));
    delete score;
}

TEST_F(Engraving_CopyPasteTests, copypaste2Voice5)
{
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + "copypaste17.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);

    // create a range selection from 2 eighth note to the end of first measure
    SegmentType segTypeCR = SegmentType::ChordRest;
    Segment* s = m1->first(segTypeCR)->next1(segTypeCR);
    score->select(toChord(s->element(0))->notes().at(0));

    s = m1->last()->prev(SegmentType::ChordRest);
    score->select(s->element(0), SelectType::RANGE);

    EXPECT_TRUE(score->selection().canCopy());
    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeType, score->selection().mimeData().toQByteArray());

    score->cmdDeleteSelection(score->transactionManager()->currentOrDummyTransaction());   //cut

    //paste to quarter rest
    EngravingItem* dest = m1->first()->next(segTypeCR)->next(segTypeCR)->next(segTypeCR)->element(0);
    EXPECT_TRUE(dest->isRest());
    EXPECT_EQ(toChordRest(dest)->durationType(), DurationType::V_QUARTER);
    score->select(dest);

    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copypaste17.mscx", COPYPASTE_DATA_DIR + "copypaste17-ref.mscx"));
    delete score;
}

TEST_F(Engraving_CopyPasteTests, copypaste2Voice6)
{
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + "copypaste20.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);

    // create a range selection from 2nd eighth note to the end of first measure
    SegmentType segTypeCR = SegmentType::ChordRest;
    Segment* s = m1->first(segTypeCR)->next1(segTypeCR);
    score->select(toChord(s->element(0))->notes().at(0));

    s = m1->last()->prev(SegmentType::ChordRest);
    score->select(s->element(1), SelectType::RANGE);

    EXPECT_TRUE(score->selection().canCopy());
    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeType, score->selection().mimeData().toQByteArray());

    //paste to 16th rest
    EngravingItem* dest = m1->first(segTypeCR)->next(segTypeCR)->next(segTypeCR)->next(segTypeCR)->next(segTypeCR)->element(0);

    EXPECT_TRUE(dest->isRest());
    EXPECT_EQ(toChordRest(dest)->durationType(), DurationType::V_16TH);
    score->select(dest);

    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copypaste20.mscx", COPYPASTE_DATA_DIR + "copypaste20-ref.mscx"));
    delete score;
}

TEST_F(Engraving_CopyPasteTests, copypasteOnlySecondVoice)
{
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + "copypaste18.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);

    score->select(m1, SelectType::RANGE, 0);

    score->selectionFilter().setFiltered(VoicesSelectionFilterTypes::FIRST_VOICE, false);

    EXPECT_TRUE(score->selection().canCopy());
    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeType, score->selection().mimeData().toQByteArray());

    //paste to second measure
    score->deselectAll();
    score->selectionFilter().setFiltered(VoicesSelectionFilterTypes::FIRST_VOICE, true);
    score->select(m2, SelectType::RANGE);

    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copypaste18.mscx", COPYPASTE_DATA_DIR + "copypaste18-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
//    copy measure 2 from first staff, paste into staff 2
//---------------------------------------------------------

void Engraving_CopyPasteTests::copypastestaff(const muse::io::path_t& filename)
{
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + filename + ".mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();      // src
    ASSERT_TRUE(m2);

    score->select(m2, SelectType::RANGE, 0);
    EXPECT_TRUE(score->selection().canCopy());
    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeType, score->selection().mimeData().toQByteArray());

    score->deselectAll();

    score->select(m2, SelectType::RANGE, 1);

    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, filename + ".mscx", COPYPASTE_DATA_DIR + filename + "-ref.mscx"));
    delete score;
}

TEST_F(Engraving_CopyPasteTests, copypastestaff50)
{
    copypastestaff("copypaste50");    // staff & slurs
}

TEST_F(Engraving_CopyPasteTests, copypastePartial)
{
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + "copypaste_partial_01.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);

    Segment* s = m1->first(SegmentType::ChordRest);
    s = s->next(SegmentType::ChordRest);
    score->select(s->element(0));
    s = s->next(SegmentType::ChordRest);
    score->select(s->element(4), SelectType::RANGE);

    EXPECT_TRUE(score->selection().canCopy());
    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeType, score->selection().mimeData().toQByteArray());

    score->select(m1->first(SegmentType::ChordRest)->element(0));

    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copypaste_partial_01.mscx", COPYPASTE_DATA_DIR + "copypaste_partial_01-ref.mscx"));
    delete score;
}

void Engraving_CopyPasteTests::copypastetuplet(const muse::io::path_t& filename)
{
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + filename + ".mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);

    Segment* s = m1->first(SegmentType::ChordRest);
    score->select(toChord(s->element(0))->notes().at(0));
    s = s->next(SegmentType::ChordRest);
    score->select(s->element(0), SelectType::RANGE);

    EXPECT_TRUE(score->selection().canCopy());
    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeType, score->selection().mimeData().toQByteArray());

    EngravingItem* dest = m2->first(SegmentType::ChordRest)->element(0);
    score->select(dest);
    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, filename + ".mscx", COPYPASTE_DATA_DIR + filename + "-ref.mscx"));
    delete score;
}

TEST_F(Engraving_CopyPasteTests, copypasteTuplet01)
{
    copypastetuplet("copypaste_tuplet_01");
}

TEST_F(Engraving_CopyPasteTests, copypasteTuplet02)
{
    copypastetuplet("copypaste_tuplet_02");
}

void Engraving_CopyPasteTests::copypastenote(const muse::io::path_t& filename, Fraction scale)
{
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + filename + ".mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);

    Segment* s = m2->first(SegmentType::ChordRest);
    score->select(toChord(s->element(0))->notes().at(0));
    QMimeData mimeData;
    mimeData.setData(score->selection().mimeType(), score->selection().mimeData().toQByteArray());
    ChordRest* cr = m1->first(SegmentType::ChordRest)->nextChordRest(0);
    score->select(cr->isChord() ? toChord(cr)->upNote() : static_cast<EngravingItem*>(cr));
    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(&mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0, scale);
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, filename + ".mscx", COPYPASTE_DATA_DIR + filename + "-ref.mscx"));
}

TEST_F(Engraving_CopyPasteTests, copypasteQtrNoteOntoWholeRest)
{
    copypastenote("copypasteNote01");
}

TEST_F(Engraving_CopyPasteTests, copypasteQtrNoteOntoWholeNote)
{
    copypastenote("copypasteNote02");
}

TEST_F(Engraving_CopyPasteTests, copypasteQtrNoteOntoQtrRest)
{
    copypastenote("copypasteNote03");
}

TEST_F(Engraving_CopyPasteTests, copypasteQtrNoteOntoQtrNote)
{
    copypastenote("copypasteNote04");
}

TEST_F(Engraving_CopyPasteTests, copypasteWholeNoteOntoQtrNote)
{
    copypastenote("copypasteNote05");
}

TEST_F(Engraving_CopyPasteTests, copypasteWholeNoteOntoQtrRest)
{
    copypastenote("copypasteNote06");
}

TEST_F(Engraving_CopyPasteTests, copypasteQtrNoteOntoTriplet)
{
    copypastenote("copypasteNote07");
}

TEST_F(Engraving_CopyPasteTests, copypasteWholeNoteOntoTriplet)
{
    copypastenote("copypasteNote08");
}

TEST_F(Engraving_CopyPasteTests, copypasteQtrNoteIntoChord)
{
    copypastenote("copypasteNote09");
}

TEST_F(Engraving_CopyPasteTests, copypasteQtrNoteOntoMMRest)
{
    copypastenote("copypasteNote10");
}

TEST_F(Engraving_CopyPasteTests, copypasteQtrNoteDoubleDuration)
{
    copypastenote("copypasteNote11", Fraction(2, 1));
}

TEST_F(Engraving_CopyPasteTests, copyPasteNoteDrumStave)
{
    copypastenote("copypasteNote12");
}

TEST_F(Engraving_CopyPasteTests, copypasteSplitNoteOverBar)
{
    // Copy first note m2 to last note m1
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + "copypasteSplit01.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);

    Segment* s = m2->first(SegmentType::ChordRest);
    score->select(toChord(s->element(0))->notes().at(0));
    QMimeData mimeData;
    mimeData.setData(score->selection().mimeType(), score->selection().mimeData().toQByteArray());
    ChordRest* cr = m1->findChordRest(Fraction(7, 8), 0);
    score->select(cr->isChord() ? toChord(cr)->upNote() : static_cast<EngravingItem*>(cr));
    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(&mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copypasteSplit01.mscx", COPYPASTE_DATA_DIR + "copypasteSplit01-ref.mscx"));
}

TEST_F(Engraving_CopyPasteTests, copypasteSplitTiedNoteOverBar)
{
    // Copy range first 2 beats of m2 to 2nd to last note m1
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + "copypasteSplit02.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);

    // create a range selection on 1st to 2nd beat (voice 1) of 2nd measure
    Segment* s = m2->first(SegmentType::ChordRest);
    score->select(toChord(s->element(0))->notes().at(0));
    s = s->next1(SegmentType::ChordRest)->next1(SegmentType::ChordRest);
    score->select(s->element(0), SelectType::RANGE);

    EXPECT_TRUE(score->selection().canCopy());

    QMimeData mimeData;
    mimeData.setData(score->selection().mimeType(), score->selection().mimeData().toQByteArray());
    ChordRest* cr = m1->findChordRest(Fraction(6, 8), 0);
    ASSERT_TRUE(cr);
    score->select(cr->isChord() ? toChord(cr)->upNote() : static_cast<EngravingItem*>(cr));
    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(&mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copypasteSplit02.mscx", COPYPASTE_DATA_DIR + "copypasteSplit02-ref.mscx"));
}

TEST_F(Engraving_CopyPasteTests, copypasteSplitNoteOverManyBars)
{
    // copy first note to last note m2
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + "copypasteSplit03.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);

    Segment* s = m1->first(SegmentType::ChordRest);
    score->select(toChord(s->element(0))->notes().at(0));
    QMimeData mimeData;
    mimeData.setData(score->selection().mimeType(), score->selection().mimeData().toQByteArray());
    ChordRest* cr = m2->findChordRest(Fraction(19, 8), 0);
    ASSERT_TRUE(cr);
    score->select(cr->isChord() ? toChord(cr)->upNote() : static_cast<EngravingItem*>(cr));
    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(&mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copypasteSplit03.mscx", COPYPASTE_DATA_DIR + "copypasteSplit03-ref.mscx"));
}

TEST_F(Engraving_CopyPasteTests, copypasteSplitNoteOverBarDrumStave)
{
    // Copy first note m2 to last note m1
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + "copypasteSplit04.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);

    Segment* s = m2->first(SegmentType::ChordRest);
    score->select(toChord(s->element(0))->notes().at(0));
    QMimeData mimeData;
    mimeData.setData(score->selection().mimeType(), score->selection().mimeData().toQByteArray());
    ChordRest* cr = m1->findChordRest(Fraction(7, 8), 0);
    score->select(cr->isChord() ? toChord(cr)->upNote() : static_cast<EngravingItem*>(cr));
    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(&mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copypasteSplit04.mscx", COPYPASTE_DATA_DIR + "copypasteSplit04-ref.mscx"));
}

//---------------------------------------------------------
//   copy-paste of tremolo between two notes
//---------------------------------------------------------

TEST_F(Engraving_CopyPasteTests, DISABLED_copypastetremolo)
{
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + "copypaste_tremolo.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);
    Measure* m3 = m2->nextMeasure();
    ASSERT_TRUE(m3);

    // create a range selection on 2nd to 3rd beat (voice 1) of first measure
    SegmentType segTypeCR = SegmentType::ChordRest;
    Segment* s = m1->first(segTypeCR)->next1(segTypeCR);
    score->select(toChord(s->element(1))->notes().at(0));
    s = s->next1(segTypeCR);
    score->select(s->element(1), SelectType::RANGE);

    EXPECT_TRUE(score->selection().canCopy());
    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeType, score->selection().mimeData().toQByteArray());

    //paste to second measure
    score->select(m2->first()->element(0));

    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    // create a range selection on 2nd to 4th beat (voice 0) of first measure
    s = m1->first(segTypeCR)->next1(segTypeCR);
    score->select(toChord(s->element(0))->notes().at(0));
    s = s->next1(segTypeCR)->next1(segTypeCR);
    score->select(s->element(0), SelectType::RANGE);

    EXPECT_TRUE(score->selection().canCopy());
    mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    mimeData->setData(mimeType, score->selection().mimeData().toQByteArray());

    //paste to third measure
    score->select(m3->first()->element(0));

    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copypaste_tremolo.mscx", COPYPASTE_DATA_DIR + "copypaste_tremolo-ref.mscx"));
    delete score;
}

TEST_F(Engraving_CopyPasteTests, copypasteparts)
{
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + "copypaste_parts.mscx");
    ASSERT_TRUE(score);
    // create part
    TestUtils::createPart(score);

    // select measures 1-3
    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);
    Measure* m3 = m2->nextMeasure();
    ASSERT_TRUE(m3);
    Measure* m4 = m3->nextMeasure();
    ASSERT_TRUE(m4);

    score->select(m1);
    score->select(m3, SelectType::RANGE);

    EXPECT_TRUE(score->selection().canCopy());

    // copy

    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeType, score->selection().mimeData().toQByteArray());

    // paste measure 4
    score->select(m4);

    score->startCmd(TranslatableString::untranslatable("Copy/paste tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copypaste_parts.mscx", COPYPASTE_DATA_DIR + "copypaste_parts-ref.mscx"));
}

// Use "repeat list selection" on the first chord in every measure of this score...
TEST_F(Engraving_CopyPasteTests, repeatListSelection)
{
    //! [GIVEN] A score with a variation of ChordRests at the start of each measure...
    MasterScore* score = ScoreRW::readScore(COPYPASTE_DATA_DIR + "copypaste_repeatListSelection.mscx");
    ASSERT_TRUE(score);

    //! --

    //! 1.0 [GIVEN] A (single note) chord...
    Measure* m = score->firstMeasure();
    ChordRest* cr1 = m ? m->firstChordRest(0) : nullptr;
    ASSERT_TRUE(cr1);
    ASSERT_TRUE(cr1->isChord());

    //! 1.1 [GIVEN] The parenthesized note...
    std::vector<Note*> notes = toChord(cr1)->notes();

    //! 1.2 [WHEN] The note is selected and repeated...
    score->deselectAll();
    score->select({ notes.begin(), notes.end() }, SelectType::ADD); // List selection
    Paste::repeatListSelection(score->transactionManager()->currentOrDummyTransaction(), score);

    //! --

    //! 2.0 [GIVEN] Chords in two staves...
    m = m->next() ? toMeasure(m->next()) : nullptr;
    cr1 = m ? m->firstChordRest(0) : nullptr;
    ChordRest* cr2 = m ? m->firstChordRest(staff2track(1, 0)) : nullptr; // Staff 2, voice 1
    ASSERT_TRUE(cr1);
    ASSERT_TRUE(cr1->isChord());
    ASSERT_TRUE(cr2);
    ASSERT_TRUE(cr2->isChord());

    //! 2.1 [GIVEN] All notes from both chords...
    notes = toChord(cr1)->notes();
    notes.insert(notes.end(), toChord(cr2)->notes().begin(), toChord(cr2)->notes().end());

    //! 2.2 [WHEN] All notes in both chords are selected and repeated...
    score->deselectAll();
    score->select({ notes.begin(), notes.end() }, SelectType::ADD); // List selection
    Paste::repeatListSelection(score->transactionManager()->currentOrDummyTransaction(), score);

    //! --

    //! 3.0 [GIVEN] Chords in two staves...
    m = m->next() ? toMeasure(m->next()) : nullptr;
    cr1 = m ? m->firstChordRest(0) : nullptr;
    ASSERT_TRUE(cr1);
    ASSERT_TRUE(cr1->isChord());

    //! 3.1 [GIVEN] Some (not all) of the notes from one chord...
    notes.clear();
    notes.emplace_back(toChord(cr1)->notes().at(0));
    notes.emplace_back(toChord(cr1)->notes().at(2));

    //! 3.2 [WHEN] The partial selection is repeated...
    score->deselectAll();
    score->select({ notes.begin(), notes.end() }, SelectType::ADD); // List selection
    Paste::repeatListSelection(score->transactionManager()->currentOrDummyTransaction(), score);

    //! --

    //! 4.0 [GIVEN] A chord with a mixture of parentheses...
    m = m->next() ? toMeasure(m->next()) : nullptr;
    cr1 = m ? m->firstChordRest(0) : nullptr;
    ASSERT_TRUE(cr1);
    ASSERT_TRUE(cr1->isChord());

    //! 4.1 [GIVEN] Some (not all) of the notes the chord...
    score->deselectAll();
    notes.emplace_back(toChord(cr1)->notes().at(0));
    notes.emplace_back(toChord(cr1)->notes().at(1));
    notes.emplace_back(toChord(cr1)->notes().at(3));
    notes.emplace_back(toChord(cr1)->notes().at(5));

    //! 4.2 [WHEN] The partial selection is repeated...
    score->deselectAll();
    score->select({ notes.begin(), notes.end() }, SelectType::ADD); // List selection
    Paste::repeatListSelection(score->transactionManager()->currentOrDummyTransaction(), score);

    //! --

    //! 5.0 [GIVEN] Two chords in different voices...
    m = m->next() ? toMeasure(m->next()) : nullptr;
    cr1 = m ? m->firstChordRest(0) : nullptr;
    cr2 = m ? m->firstChordRest(1) : nullptr; // Voice 2
    ASSERT_TRUE(cr1);
    ASSERT_TRUE(cr1->isChord());
    ASSERT_TRUE(cr2);
    ASSERT_TRUE(cr2->isChord());

    //! 5.1 [GIVEN] All notes from both chords...
    notes = toChord(cr1)->notes();
    notes.insert(notes.end(), toChord(cr2)->notes().begin(), toChord(cr2)->notes().end());

    //! 5.2 [WHEN] All notes in both chords are selected and repeated...
    score->deselectAll();
    score->select({ notes.begin(), notes.end() }, SelectType::ADD); // List selection
    Paste::repeatListSelection(score->transactionManager()->currentOrDummyTransaction(), score);

    //! --

    //! 6.0 [GIVEN] A parenthesized note that will require ties when repeating over a barline...
    m = m->next() ? toMeasure(m->next()) : nullptr;

    // Using the second CR in this measure...
    Segment* seg = m ? m->first(SegmentType::ChordRest) : nullptr;
    seg = seg ? seg->next(SegmentType::ChordRest) : nullptr;
    cr1 = seg ? seg->cr(0) : nullptr;
    ASSERT_TRUE(cr1);
    ASSERT_TRUE(cr1->isChord());

    //! 6.1 [GIVEN] The parenthesized note...
    notes = toChord(cr1)->notes();

    //! 6.2 [WHEN] The note is selected and repeated...
    score->deselectAll();
    score->select({ notes.begin(), notes.end() }, SelectType::ADD); // List selection
    Paste::repeatListSelection(score->transactionManager()->currentOrDummyTransaction(), score);

    //! --

    //! [THEN] The result matches our expectations...
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copypaste_repeatListSelection.mscx",
                                            COPYPASTE_DATA_DIR + "copypaste_repeatListSelection-ref.mscx"));

    delete score;
}
