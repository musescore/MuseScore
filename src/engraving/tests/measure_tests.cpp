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

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/breath.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/engravingitem.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/measurenumber.h"
#include "engraving/dom/mmrest.h"
#include "engraving/dom/mmrestrange.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/spacer.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/timesig.h"
#include "engraving/editing/edittimesig.h"
#include "engraving/editing/splitjoinmeasure.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"
#include "utils/testutils.h"

using namespace mu::engraving;

static const muse::io::path_t MEASURE_DATA_DIR("measure_data/");

class Engraving_MeasureTests : public ::testing::Test
{
};

TEST_F(Engraving_MeasureTests, insertMeasureMiddle)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-1.mscx");
    ASSERT_TRUE(score);

    Measure* m = score->firstMeasure()->nextMeasure();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->insertMeasure(tx, m);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-1.mscx", MEASURE_DATA_DIR + "measure-1-ref.mscx"));
    delete score;
}

TEST_F(Engraving_MeasureTests, insertMeasureBegin)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-1.mscx");
    ASSERT_TRUE(score);

    Measure* m = score->firstMeasure();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->insertMeasure(tx, m);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-2.mscx", MEASURE_DATA_DIR + "measure-2-ref.mscx"));
    delete score;
}

TEST_F(Engraving_MeasureTests, insertMeasureEnd)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-1.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->insertMeasure(tx, 0);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-3.mscx", MEASURE_DATA_DIR + "measure-3-ref.mscx"));
    delete score;
}

TEST_F(Engraving_MeasureTests, insertAtBeginning)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-insert_beginning.mscx");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->insertMeasure(tx, m);
    });
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-insert_beginning.mscx",
                                            MEASURE_DATA_DIR + "measure-insert_beginning-ref.mscx"));
    delete score;
}

TEST_F(Engraving_MeasureTests, insertBfClefChange)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-insert_bf_clef.mscx");
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "measure-insert_bf_clef-before.mscx"));

    // 4th measure
    Measure* m = score->firstMeasure()->nextMeasure();
    m = m->nextMeasure()->nextMeasure();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->insertMeasure(tx, m);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-insert_bf_clef.mscx", MEASURE_DATA_DIR + "measure-insert_bf_clef-ref.mscx"));

    score->undoRedo(true, 0);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-insert_bf_clef_undo.mscx", "measure-insert_bf_clef-before.mscx",
                                            /*compareWithSavedFile*/ true));

    m = score->firstMeasure()->nextMeasure()->nextMeasure()->nextMeasure()->nextMeasure()->nextMeasure();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->insertMeasure(tx, m);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-insert_bf_clef-2.mscx",
                                            MEASURE_DATA_DIR + "measure-insert_bf_clef-2-ref.mscx"));

    score->undoRedo(true, 0);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-insert_bf_clef_undo.mscx", "measure-insert_bf_clef-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

TEST_F(Engraving_MeasureTests, insertBfKeyChange)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-insert_bf_key.mscx");
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "measure-insert_bf_key-before.mscx"));

    // 4th measure
    Measure* m = score->firstMeasure()->nextMeasure();
    m = m->nextMeasure()->nextMeasure();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->insertMeasure(tx, m);
    });

    EXPECT_TRUE(score->checkKeys());
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-insert_bf_key.mscx", MEASURE_DATA_DIR + "measure-insert_bf_key-ref.mscx"));

    score->undoRedo(true, 0);

    EXPECT_TRUE(score->checkKeys());
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-insert_bf_key_undo.mscx", "measure-insert_bf_key-before.mscx",
                                            /*compareWithSavedFile*/ true));

    m = score->firstMeasure()->nextMeasure()->nextMeasure()->nextMeasure()->nextMeasure()->nextMeasure();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->insertMeasure(tx, m);
    });
    EXPECT_TRUE(score->checkKeys());
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-insert_bf_key-2.mscx",
                                            MEASURE_DATA_DIR + "measure-insert_bf_key-2-ref.mscx"));

    score->undoRedo(true, 0);

    EXPECT_TRUE(score->checkKeys());
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-insert_bf_key_undo.mscx", "measure-insert_bf_key-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
///   spanner_a
//
//  +----spanner--------+
//    +---add---
//
//---------------------------------------------------------

TEST_F(Engraving_MeasureTests, spanner_a)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-3.mscx");
    ASSERT_TRUE(score);

    Measure* m = score->firstMeasure()->nextMeasure();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->insertMeasure(tx, m);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-4.mscx", MEASURE_DATA_DIR + "measure-4-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///   spanner_b
//
//       +----spanner--------
//  +---add---
//
//---------------------------------------------------------

TEST_F(Engraving_MeasureTests, spanner_b)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-4.mscx");
    ASSERT_TRUE(score);

    Measure* m = score->firstMeasure();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->insertMeasure(tx, m);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-5.mscx", MEASURE_DATA_DIR + "measure-5-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///   spanner_A
//
//  +----remove---+ +---spanner---+
//
//---------------------------------------------------------

TEST_F(Engraving_MeasureTests, spanner_A)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-6.mscx");
    ASSERT_TRUE(score);

    score->select(score->firstMeasure());
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->cmdTimeDelete(tx);
    });
    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-6.mscx", MEASURE_DATA_DIR + "measure-6-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///   spanner_B
//
//  +----spanner--------+
//    +---remove---+
//
//---------------------------------------------------------

TEST_F(Engraving_MeasureTests, spanner_B)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-7.mscx");
    ASSERT_TRUE(score);

    Measure* m = score->firstMeasure()->nextMeasure();
    score->select(m);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->cmdTimeDelete(tx);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-7.mscx", MEASURE_DATA_DIR + "measure-7-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///   spanner_C
//
//    +---spanner---+
//  +----remove--------+
//
//---------------------------------------------------------

TEST_F(Engraving_MeasureTests, spanner_C)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-8.mscx");
    ASSERT_TRUE(score);

    Measure* m = score->firstMeasure()->nextMeasure();
    score->select(m);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->cmdTimeDelete(tx);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-8.mscx", MEASURE_DATA_DIR + "measure-8-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///   spanner_D
//
//       +----spanner--------+
//  +---remove---+
//
//---------------------------------------------------------

TEST_F(Engraving_MeasureTests, spanner_D)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-9.mscx");
    ASSERT_TRUE(score);

    Measure* m = score->firstMeasure()->nextMeasure();
    score->select(m);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->cmdTimeDelete(tx);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-9.mscx", MEASURE_DATA_DIR + "measure-9-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
//    deleteLast
//---------------------------------------------------------

TEST_F(Engraving_MeasureTests, deleteLast)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-10.mscx");
    ASSERT_TRUE(score);

    Measure* m = score->lastMeasure();
    score->select(m);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->cmdTimeDelete(tx);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measure-10.mscx", MEASURE_DATA_DIR + "measure-10-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
//    delete rests and check reorganization of lengths
//---------------------------------------------------------

TEST_F(Engraving_MeasureTests, gap)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "gaps.mscx");
    ASSERT_TRUE(score);

    EngravingItem* tst = 0;

    //Select and delete third quarter rest in first Measure (voice 2)
    Measure* m = score->firstMeasure();
    Segment* s = nullptr;
    EngravingItem* el = nullptr;
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        s = m->undoGetSegment(SegmentType::ChordRest, Fraction::fromTicks(960));
        el = s->element(1);
        score->select(el);
        score->cmdDeleteSelection(tx);
    });

    tst = s->element(1);
    ASSERT_TRUE(tst);

    EXPECT_TRUE(tst->isRest());
    EXPECT_TRUE(toRest(tst)->isGap());
    /*&& toRest(tst)->durationType() == DurationType::V_QUARTER*/

    //Select and delete second quarter rest in third Measure (voice 4)
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        m  = m->nextMeasure()->nextMeasure();
        s  = m->undoGetSegment(SegmentType::ChordRest, Fraction::fromTicks(4320));
        el = s->element(3);
        score->select(el);
        score->cmdDeleteSelection(tx);
    });

    tst = s->element(3);
    ASSERT_TRUE(tst);

    EXPECT_TRUE(tst->isRest());
    EXPECT_TRUE(toRest(tst)->isGap());
    /*&& toRest(tst)->durationType() == DurationType::V_QUARTER*/

    //Select and delete first quarter rest in third Measure (voice 4)
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        s  = m->undoGetSegment(SegmentType::ChordRest, Fraction::fromTicks(3840));
        el = s->element(3);
        score->select(el);
        score->cmdDeleteSelection(tx);
    });

    tst = s->element(3);
    ASSERT_TRUE(tst);

    EXPECT_TRUE(tst->isRest());
    EXPECT_TRUE(toRest(tst)->isGap());
    EXPECT_EQ(toRest(tst)->actualTicks(), Fraction::fromTicks(960));
    /*&& toRest(tst)->durationType() == DurationType::V_HALF*/

    delete score;
}

//---------------------------------------------------------
///   checkMeasure
//
//    import a Score with gaps in excerpt and
//
//---------------------------------------------------------

TEST_F(Engraving_MeasureTests, checkMeasure)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "checkMeasure.mscx");
    ASSERT_TRUE(score);

    EngravingItem* tst = 0;
    Measure* m = score->firstMeasure()->nextMeasure();

    Segment* s = m->undoGetSegment(SegmentType::ChordRest, Fraction::fromTicks(2880));
    tst = s->element(1);
    ASSERT_TRUE(tst);

    EXPECT_TRUE(tst->isRest());
    EXPECT_TRUE(toRest(tst)->isGap());
    EXPECT_EQ(toRest(tst)->actualTicks(), Fraction::fromTicks(480));
    /*&& toRest(tst)->durationType() == DurationType::V_HALF*/

    m = m->nextMeasure();
//      s = m->undoGetSegment(SegmentType::ChordRest, Fraction::fromTicks(3840));
//      tst = s->element(2);
//      assert(tst);

//      QVERIFY(tst->isRest() && toRest(tst)->isGap() && toRest(tst)->actualTicks() == 480/*&& toRest(tst)->durationType() == DurationType::V_HALF*/);

    m = m->nextMeasure();
    s = m->undoGetSegment(SegmentType::ChordRest, Fraction::fromTicks(6240));
    tst = s->element(1);
    ASSERT_TRUE(tst);

    EXPECT_TRUE(tst->isRest());
    EXPECT_TRUE(toRest(tst)->isGap());
    EXPECT_EQ(toRest(tst)->actualTicks(), Fraction::fromTicks(120));
    /*&& toRest(tst)->durationType() == DurationType::V_HALF*/

    s = m->undoGetSegment(SegmentType::ChordRest, Fraction::fromTicks(6480));
    tst = s->element(1);
    ASSERT_TRUE(tst);

    EXPECT_TRUE(tst->isRest());
    EXPECT_TRUE(toRest(tst)->isGap());
    EXPECT_EQ(toRest(tst)->actualTicks(), Fraction::fromTicks(120));
    /*&& toRest(tst)->durationType() == DurationType::V_HALF*/

    delete score;
}

//---------------------------------------------------------
///   undoDelInitialVBox_269919
///    1. Delete first VBox
///    2. Change duration of first chordrest
///    3. Undo to restore first chordrest
///    4. Undo to restore initial VBox results in assert failure crash
//---------------------------------------------------------

TEST_F(Engraving_MeasureTests, undoDelInitialVBox_269919)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "undoDelInitialVBox_269919.mscx");
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "undoDelInitialVBox_269919-before.mscx"));

    // 1. delete initial VBox
    MeasureBase* initialVBox = score->measure(0);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->select(initialVBox);
        score->cmdDeleteSelection(tx);
    });

    // 2. change duration of first chordrest
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    Measure* m = score->firstMeasure();
    ChordRest* cr = m->findChordRest(Fraction(0, 1), 0);
    Fraction quarter(4, 1);
    score->changeCRlen(cr, quarter);
    score->endCmd();

    // 3. Undo to restore first chordrest
    score->undoRedo(true, 0);

    // 4. Undo to restore initial VBox resulted in assert failure crash
    score->undoRedo(true, 0);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "undoDelInitialVBox_269919.mscx",
                                            "undoDelInitialVBox_269919-before.mscx", /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
///   mmrest
///    mmrest creation
//---------------------------------------------------------

TEST_F(Engraving_MeasureTests, mmrest)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "mmrest.mscx");
    ASSERT_TRUE(score);

    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->undoChangeStyleVal(Sid::createMultiMeasureRests, true);
    score->setLayoutAll();
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "mmrest.mscx", MEASURE_DATA_DIR + "mmrest-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///   measureNumbers
///    test measure numbers properties
//---------------------------------------------------------

TEST_F(Engraving_MeasureTests, measureNumbers)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measurenumber.mscx");
    ASSERT_TRUE(score);

    // Place measure numbers below
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->undoChangeStyleVal(Sid::measureNumberVPlacement, PlacementV::BELOW);
    score->setLayoutAll();
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measurenumber-1.mscx", MEASURE_DATA_DIR + "measurenumber-1-ref.mscx"));

    // center measure numbers
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->undoChangeStyleVal(Sid::measureNumberHPlacement, AlignH::HCENTER);
    score->setLayoutAll();
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measurenumber-2.mscx", MEASURE_DATA_DIR + "measurenumber-2-ref.mscx"));

    // show on first system too
    score->undoChangeStyleVal(Sid::showMeasureNumberOne, true);
    score->setLayoutAll();
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measurenumber-3.mscx", MEASURE_DATA_DIR + "measurenumber-3-ref.mscx"));

    // every 5 measures (default interval)
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    // to know whether measure numbers are shown at regular intervals or on every system,
    // musescore simply checks if measure numbers are shown at system or not.
    score->undoChangeStyleVal(Sid::measureNumberSystem, false);
    score->setLayoutAll();
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measurenumber-4.mscx", MEASURE_DATA_DIR + "measurenumber-4-ref.mscx"));

    // do not show first measure number. This should shift all measure numbers,
    // because they are still placed at regular intervals.
    // Instead of being at 1-6-11-16-21, etc. They should be at 5-10-15-20-25, etc.
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->undoChangeStyleVal(Sid::showMeasureNumberOne, false);
    score->setLayoutAll();
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measurenumber-5.mscx", MEASURE_DATA_DIR + "measurenumber-5-ref.mscx"));

    // show at every measure (except fist)
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->undoChangeStyleVal(Sid::measureNumberInterval, 1);
    score->setLayoutAll();
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measurenumber-6.mscx", MEASURE_DATA_DIR + "measurenumber-6-ref.mscx"));

    // Disable measure numbers
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    // to know whether measure numbers are shown at regular intervals or on every system,
    // musescore simply checks if measure numbers are shown at system or not.
    score->undoChangeStyleVal(Sid::showMeasureNumber, false);
    score->setLayoutAll();
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measurenumber-7.mscx", MEASURE_DATA_DIR + "measurenumber-7-ref.mscx"));

    delete score;
}

TEST_F(Engraving_MeasureTests, changeMeasureLen) {
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "changeMeasureLen.mscx");
    ASSERT_TRUE(score);

    Measure* m = score->firstMeasure()->nextMeasure();

    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));

    m->adjustToLen(Fraction(2, 4));

    m->adjustToLen(Fraction(6, 4));

    score->setLayoutAll();
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "changeMeasureLen.mscx", MEASURE_DATA_DIR + "changeMeasureLen-ref.mscx"));
}

TEST_F(Engraving_MeasureTests, measureSplit) {
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measureSplit.mscx");
    ASSERT_TRUE(score);

    TestUtils::createParts(score, 2);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        Measure* m = score->firstMeasure()->nextMeasure();
        ASSERT_TRUE(m);
        ChordRest* cr = m->first(SegmentType::ChordRest)->next()->nextChordRest(0);
        ASSERT_TRUE(cr);

        SplitJoinMeasure::splitMeasure(tx, score->masterScore(), cr->tick());

        score->setLayoutAll();
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "measureSplit.mscx", MEASURE_DATA_DIR + "measureSplit-ref.mscx"));
}

TEST_F(Engraving_MeasureTests, MMRestEndOfMeasureTS) {
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "mmrEndOfMeasureTimeSig.mscz");
    ASSERT_TRUE(score);

    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m3);
    EXPECT_FALSE(m3->isMMRest());
    Segment* tsSeg = m3->findSegmentR(SegmentType::TimeSig, m3->ticks());
    ASSERT_TRUE(tsSeg);
    EngravingItem* tsItem = tsSeg->element(0);
    ASSERT_TRUE(tsItem);
    EXPECT_TRUE(tsItem->isTimeSig());

    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->undoChangeStyleVal(Sid::createMultiMeasureRests, true);
    score->setLayoutAll();
    score->endCmd();

    Measure* m3MMR = m3->mmRest();
    ASSERT_TRUE(m3MMR);
    EXPECT_TRUE(m3MMR->isMMRest());
    Segment* tsSegMMR = m3MMR->findSegmentR(SegmentType::TimeSig, m3MMR->ticks());
    ASSERT_TRUE(tsSegMMR);
    EXPECT_TRUE(tsSegMMR->endOfMeasureChange());
    EngravingItem* tsItemMMR = tsSegMMR->element(0);
    ASSERT_TRUE(tsItemMMR);
    EXPECT_TRUE(tsItemMMR->isTimeSig());
}

TEST_F(Engraving_MeasureTests, MMRestContinuationCourtesies) {
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "mmrContinuationCourtesies.mscz");
    ASSERT_TRUE(score);

    auto checkSegmentsAndItems = [](Measure* m, bool continuationRepeat) {
        Fraction tick = continuationRepeat ? Fraction(0, 0) : m->ticks();

        SegmentType timeSegType = continuationRepeat ? SegmentType::TimeSigStartRepeatAnnounce : SegmentType::TimeSigRepeatAnnounce;
        Segment* tsSeg = m->findSegmentR(timeSegType, tick);
        ASSERT_TRUE(tsSeg);
        EngravingItem* tsItem = tsSeg->element(0);
        ASSERT_TRUE(tsItem);
        EXPECT_TRUE(tsItem->isTimeSig());

        SegmentType keySegType = continuationRepeat ? SegmentType::KeySigStartRepeatAnnounce : SegmentType::KeySigRepeatAnnounce;
        Segment* ksSeg = m->findSegmentR(keySegType, tick);
        ASSERT_TRUE(ksSeg);
        EngravingItem* ksItem = ksSeg->element(0);
        ASSERT_TRUE(ksItem);
        EXPECT_TRUE(ksItem->isKeySig());

        SegmentType clefSegType = continuationRepeat ? SegmentType::ClefStartRepeatAnnounce : SegmentType::ClefRepeatAnnounce;
        Segment* clefSeg = m->findSegmentR(clefSegType, tick);
        ASSERT_TRUE(clefSeg);
        EngravingItem* clefItem = clefSeg->element(0);
        ASSERT_TRUE(clefItem);
        EXPECT_TRUE(clefItem->isClef());
    };

    // Check end of measure courtesies
    Measure* m2 = score->crMeasure(1);
    ASSERT_TRUE(m2);
    EXPECT_FALSE(m2->isMMRest());
    checkSegmentsAndItems(m2, false);

    // Check continuation courtesies
    Measure* m3 = m2->nextMeasure();
    ASSERT_TRUE(m3);
    EXPECT_FALSE(m3->isMMRest());
    checkSegmentsAndItems(m3, true);

    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->undoChangeStyleVal(Sid::createMultiMeasureRests, true);
    score->setLayoutAll();
    score->endCmd();

    Measure* m2MMR = m2->mmRest();
    ASSERT_TRUE(m2MMR);
    EXPECT_TRUE(m2MMR->isMMRest());
    checkSegmentsAndItems(m2MMR, false);

    Measure* m3MMR = m3->mmRest();
    ASSERT_TRUE(m3MMR);
    EXPECT_TRUE(m3MMR->isMMRest());
    checkSegmentsAndItems(m3MMR, true);
}

TEST_F(Engraving_MeasureTests, deleteBreathInMMRest)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "mmrest-breath.mscx");
    ASSERT_TRUE(score);

    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->undoChangeStyleVal(Sid::createMultiMeasureRests, true);
    score->setLayoutAll();
    score->endCmd();

    Measure* m2 = score->crMeasure(2);
    ASSERT_TRUE(m2);
    Measure* m2MM = m2->coveringMMRestOrThis();
    Segment* breathSeg2 = m2MM->findSegmentR(SegmentType::Breath, m2MM->ticks());
    ASSERT_TRUE(breathSeg2);
    EngravingItem* breath2 = breathSeg2->element(0);
    ASSERT_TRUE(breath2);
    EXPECT_TRUE(breath2->isBreath());

    score->select(breath2);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
    });

    Measure* m4 = score->crMeasure(4);
    ASSERT_TRUE(m4);
    Measure* m4MM = m4->coveringMMRestOrThis();
    Segment* breathSeg4 = m4MM->findSegmentR(SegmentType::Breath, m4MM->ticks());
    ASSERT_TRUE(breathSeg4);
    EngravingItem* breath4 = breathSeg4->element(0);
    ASSERT_TRUE(breath4);
    EXPECT_TRUE(breath4->isBreath());

    score->undoRedo(true, 0);

    Measure* m2After = score->crMeasure(2);
    ASSERT_TRUE(m2After);
    Measure* m2MMAfter = m2After->coveringMMRestOrThis();
    Segment* breathSeg2After = m2MMAfter->findSegmentR(SegmentType::Breath, m2MMAfter->ticks());
    ASSERT_TRUE(breathSeg2After);
    EngravingItem* breath2After = breathSeg2After->element(0);
    ASSERT_TRUE(breath2After);
    EXPECT_TRUE(breath2After->isBreath());

    Measure* m4After = score->crMeasure(4);
    ASSERT_TRUE(m4After);
    Measure* m4MMAfter = m4After->coveringMMRestOrThis();
    Segment* breathSeg4After = m4MMAfter->findSegmentR(SegmentType::Breath, m4MMAfter->ticks());
    ASSERT_TRUE(breathSeg4After);
    EngravingItem* breath4After = breathSeg4After->element(0);
    ASSERT_TRUE(breath4After);
    EXPECT_TRUE(breath4After->isBreath());

    delete score;
}

TEST_F(Engraving_MeasureTests, breathInPart)
{
    auto findBreath = [](Score* score, int measureIdx) -> Breath* {
        Measure* m = score->crMeasure(measureIdx);
        if (!m) {
            return nullptr;
        }
        Segment* seg = m->findSegmentR(SegmentType::Breath, m->ticks());
        return toBreath(seg ? seg->element(0) : nullptr);
    };

    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "breath-parts.mscx");
    ASSERT_TRUE(score);

    Score* partScore = TestUtils::createPart(score);
    ASSERT_TRUE(partScore);

    // Add a breath to measure 2
    {
        Measure* m = score->crMeasure(2);
        ASSERT_TRUE(m);
        ChordRest* cr = m->findChordRest(m->tick(), 0);
        ASSERT_TRUE(cr);
        Breath* b = Factory::createBreath(score->dummy());
        b->setSymId(SymId::breathMarkComma);
        EditData dd(nullptr);
        dd.dropElement = b;
        score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
            cr->drop(tx, dd);
        });
    }

    // Check breath at measure 2 in score and part
    {
        Breath* scoreBreath = findBreath(score, 2);
        ASSERT_TRUE(scoreBreath);
        EXPECT_EQ(scoreBreath->symId(), SymId::breathMarkComma);

        Breath* partBreath = findBreath(partScore, 2);
        ASSERT_TRUE(partBreath);
        EXPECT_EQ(partBreath->symId(), SymId::breathMarkComma);
    }

    // Add breath with different symbol to measure 4
    {
        Measure* m = score->crMeasure(4);
        ASSERT_TRUE(m);
        ChordRest* cr = m->findChordRest(m->tick(), 0);
        ASSERT_TRUE(cr);
        Breath* b = Factory::createBreath(score->dummy());
        b->setSymId(SymId::breathMarkTick);
        EditData dd(nullptr);
        dd.dropElement = b;
        score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
            cr->drop(tx, dd);
        });
    }

    {
        // Check breath at measure 4 in score and part
        Breath* scoreBreath = findBreath(score, 4);
        ASSERT_TRUE(scoreBreath);
        EXPECT_EQ(scoreBreath->symId(), SymId::breathMarkTick);

        Breath* partBreath = findBreath(partScore, 4);
        ASSERT_TRUE(partBreath);
        EXPECT_EQ(partBreath->symId(), SymId::breathMarkTick);
    }

    // Delete breath at measure 2
    {
        EngravingItem* b = findBreath(score, 2);
        ASSERT_TRUE(b);
        score->select(b);
        score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
            score->cmdDeleteSelection(tx);
        });
    }

    {
        // Check breath at measure 4 still present in both master score and part
        Breath* scoreBreath1 = findBreath(score, 2);
        Breath* scoreBreath2 = findBreath(score, 4);
        EXPECT_FALSE(scoreBreath1);
        ASSERT_TRUE(scoreBreath2);
        EXPECT_EQ(scoreBreath2->symId(), SymId::breathMarkTick);
        Breath* partBreath1 = findBreath(partScore, 2);
        Breath* partBreath2 = findBreath(partScore, 4);
        EXPECT_FALSE(partBreath1);
        ASSERT_TRUE(partBreath2);
        EXPECT_EQ(partBreath2->symId(), SymId::breathMarkTick);
    }

    // Undo deletion
    score->undoRedo(true, 0);

    {
        // Check both breaths present in master score and part
        Breath* scoreBreath1 = findBreath(score, 2);
        Breath* scoreBreath2 = findBreath(score, 4);
        ASSERT_TRUE(scoreBreath1);
        EXPECT_EQ(scoreBreath1->symId(), SymId::breathMarkComma);
        ASSERT_TRUE(scoreBreath2);
        EXPECT_EQ(scoreBreath2->symId(), SymId::breathMarkTick);
        Breath* partBreath1 = findBreath(partScore, 2);
        Breath* partBreath2 = findBreath(partScore, 4);
        ASSERT_TRUE(partBreath1);
        EXPECT_EQ(partBreath1->symId(), SymId::breathMarkComma);
        ASSERT_TRUE(partBreath2);
        EXPECT_EQ(partBreath2->symId(), SymId::breathMarkTick);
    }

    delete score;
}

//---------------------------------------------------------
///   mmrestResize
///    a reused MM-rest that grows or shrinks must resize its MMRest symbols too
//---------------------------------------------------------
TEST_F(Engraving_MeasureTests, mmrestResize)
{
    // one staff, 10 empty 4/4 measures
    std::unique_ptr<MasterScore> score(compat::ScoreAccess::createMasterScoreWithBaseStyle(nullptr));
    Part* part = new Part(score.get());
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->appendMeasures(10);
    score->endCmd();
    ASSERT_EQ(score->nmeasures(), 10u);

    Measure* m1 = score->firstMeasure();
    Measure* m4 = score->crMeasure(3);
    Measure* m5 = score->crMeasure(4);
    ASSERT_TRUE(m1 && m4 && m5);

    auto mmRestSymbol = [m1]() -> MMRest* {
        Measure* mmr = m1->mmRest();
        EXPECT_TRUE(mmr);
        if (!mmr) {
            return nullptr;
        }
        Segment* seg = mmr->findSegmentR(SegmentType::ChordRest, Fraction(0, 1));
        EXPECT_TRUE(seg && seg->element(0) && seg->element(0)->isMMRest());
        return seg && seg->element(0) ? toMMRest(seg->element(0)) : nullptr;
    };

    // 10-bar MM rest
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->undoChangeStyleVal(Sid::createMultiMeasureRests, true);
    score->endCmd();
    EXPECT_EQ(m1->mmRest()->ticks(), Fraction(10, 1));
    EXPECT_EQ(mmRestSymbol()->ticks(), Fraction(10, 1));

    // shrink to 4 bars
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    m5->undoChangeProperty(Pid::BREAK_MMR, true);
    score->endCmd();
    EXPECT_EQ(m1->mmRest()->ticks(), Fraction(4, 1));
    EXPECT_EQ(mmRestSymbol()->ticks(), Fraction(4, 1));

    // grow back to 10 bars
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    m5->undoChangeProperty(Pid::BREAK_MMR, false);
    score->endCmd();
    EXPECT_EQ(m1->mmRest()->ticks(), Fraction(10, 1));
    EXPECT_EQ(mmRestSymbol()->ticks(), Fraction(10, 1));
}

/**
 *  A multimeasure rest ending right before a vertical frame keeps its last measure
 *  while frames are hidden, as in a video export that reflows the score.
 */
TEST_F(Engraving_MeasureTests, mmrestBeforeHiddenFrame)
{
    // [GIVEN] One staff, 16 measures, a frame before measure 9 and a multimeasure rest of measures 1-8
    std::unique_ptr<MasterScore> score(compat::ScoreAccess::createMasterScoreWithBaseStyle(nullptr));
    Part* part = new Part(score.get());
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->appendMeasures(16);
    score->endCmd();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->insertBox(tx, ElementType::VBOX, score->crMeasure(8));
    });
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->crMeasure(8)->undoChangeProperty(Pid::BREAK_MMR, true);
    score->undoChangeStyleVal(Sid::createMultiMeasureRests, true);
    score->endCmd();
    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1->mmRest());
    ASSERT_EQ(m1->mmRest()->mmRestCount(), 8);

    // [WHEN] Frames are hidden and the score is laid out
    score->setShowVBox(false);
    score->doLayout();

    // [THEN] The rest still ends at measure 8
    ASSERT_TRUE(m1->mmRest());
    EXPECT_EQ(m1->mmRest()->mmRestLast(), score->crMeasure(7));
    EXPECT_EQ(m1->mmRest()->mmRestCount(), 8);
}

/**
 *  A time signature change at the start of an MM rest survives save and reload.
 *  See issue #35000
 */
TEST_F(Engraving_MeasureTests, mmrestTimeSigSaveReload)
{
    // [GIVEN] A 4/4 score with two staves, a time sig change to 3/4 at measure 2, followed by some empty measures
    std::unique_ptr<MasterScore> score(compat::ScoreAccess::createMasterScore(nullptr));
    for (int i = 0; i < 2; ++i) {
        Part* part = new Part(score.get());
        score->appendPart(part);
        score->appendStaff(Factory::createStaff(part));
    }
    score->appendMeasures(4);

    TimeSig* ts = Factory::createTimeSig(score->dummy());
    ts->setSig(Fraction(3, 4), TimeSigType::NORMAL);

    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score.get(), score->crMeasure(1), 0, ts, false);
    score->endCmd();

    // [WHEN] MM rests are turned on
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->undoChangeStyleVal(Sid::createMultiMeasureRests, true);
    score->setLayoutAll();
    score->endCmd();

    // [THEN] Layout moves the 3/4 time signatures onto the MM rest starting at measure 2
    Measure* m2 = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(m2->mmRest());
    Segment* tsSeg = m2->mmRest()->findSegmentR(SegmentType::TimeSig, Fraction(0, 1));
    ASSERT_TRUE(tsSeg);
    for (staff_idx_t staffIdx = 0; staffIdx < score->nstaves(); ++staffIdx) {
        EXPECT_TRUE(tsSeg->element(staff2track(staffIdx)));
    }

    // [WHEN] The score is saved and reloaded
    ASSERT_TRUE(ScoreRW::saveScore(score.get(), "mmrest-timesig-test.mscx"));

    std::unique_ptr<MasterScore> reopened(ScoreRW::readScore("mmrest-timesig-test.mscx", true));
    ASSERT_TRUE(reopened);

    // [THEN] The score isn't corrupted
    EXPECT_TRUE(reopened->sanityCheck());

    // [THEN] Measure 2 is still in 3/4
    m2 = reopened->firstMeasure()->nextMeasure();
    EXPECT_EQ(m2->ticks(), Fraction(3, 4));
    EXPECT_EQ(m2->timesig(), Fraction(3, 4));

    // [THEN] The MM rest starting at measure 2 shows the 3/4 time signatures again
    ASSERT_TRUE(m2->mmRest());
    tsSeg = m2->mmRest()->findSegmentR(SegmentType::TimeSig, Fraction(0, 1));
    ASSERT_TRUE(tsSeg);
    for (staff_idx_t staffIdx = 0; staffIdx < reopened->nstaves(); ++staffIdx) {
        EngravingItem* reopenedTs = tsSeg->element(staff2track(staffIdx));
        ASSERT_TRUE(reopenedTs);
        EXPECT_EQ(toTimeSig(reopenedTs)->sig(), Fraction(3, 4));
    }
}

/**
 *  Deleting the time of a note at the start of a measure, then undoing it,
 *  restores the measure's segments in their original order.
 */
TEST_F(Engraving_MeasureTests, timeDeleteNoteAtMeasureStartUndo)
{
    // [GIVEN] A 4/4 score of quarter notes on two staves
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(MEASURE_DATA_DIR + "measure-3.mscx"));
    ASSERT_TRUE(score);

    // Layout may replace segments (e.g. end barlines), so compare type and tick rather than pointers
    using SegmentInfo = std::pair<SegmentType, Fraction>;
    auto collectSegments = [&score]() {
        std::vector<SegmentInfo> segments;
        for (Segment* s = score->firstSegment(SegmentType::All); s; s = s->next1()) {
            segments.emplace_back(s->segmentType(), s->tick());
        }
        return segments;
    };

    auto expectTicksInOrder = [](const std::vector<SegmentInfo>& segments) {
        for (size_t i = 1; i < segments.size(); ++i) {
            EXPECT_LE(segments[i - 1].second, segments[i].second);
        }
    };

    const std::vector<SegmentInfo> segmentsBefore = collectSegments();
    expectTicksInOrder(segmentsBefore);

    // [WHEN] The first note of measure 2 is selected and its time is deleted
    Measure* m2 = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(m2);
    ChordRest* cr = m2->findChordRest(m2->tick(), 0);
    ASSERT_TRUE(cr && cr->isChord());
    score->select(toChord(cr)->upNote());

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->cmdTimeDelete(tx);
    });
    score->doLayout();

    // [THEN] Measure 2 is shortened and the segment ticks are still in order
    EXPECT_EQ(m2->ticks(), Fraction(3, 4));
    expectTicksInOrder(collectSegments());

    // [WHEN] The deletion is undone
    score->undoRedo(true, 0);
    score->doLayout();

    // [THEN] The segments are back in their original order, with ticks in order
    EXPECT_EQ(m2->ticks(), Fraction(4, 4));
    const std::vector<SegmentInfo> segmentsAfter = collectSegments();
    EXPECT_EQ(segmentsAfter, segmentsBefore);
    expectTicksInOrder(segmentsAfter);
}

/**
 *  Deleting the time of a note with an annotation at the start of a measure moves the annotation to the
 *  next segment instead of leaving it on an empty segment, and undo restores the original segments.
 */
TEST_F(Engraving_MeasureTests, timeDeleteNoteWithAnnotationUndo)
{
    // [GIVEN] A 4/4 score of quarter notes on two staves, with staff text on the first note of measure 2
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(MEASURE_DATA_DIR + "measure-3.mscx"));
    ASSERT_TRUE(score);

    Measure* m2 = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(m2);
    Segment* firstSeg = m2->findSegment(SegmentType::ChordRest, m2->tick());
    ASSERT_TRUE(firstSeg);

    StaffText* text = Factory::createStaffText(firstSeg);
    text->setTrack(0);
    text->setXmlText(u"Text");
    score->startCmd(TranslatableString::untranslatable("Engraving measure tests"));
    score->undoAddElement(text);
    score->endCmd();

    using SegmentInfo = std::pair<SegmentType, Fraction>;
    auto collectSegments = [m2]() {
        std::vector<SegmentInfo> segments;
        for (Segment* s = m2->first(); s; s = s->next()) {
            segments.emplace_back(s->segmentType(), s->tick());
        }
        return segments;
    };

    auto staffTextTicks = [m2]() {
        std::vector<Fraction> ticks;
        for (Segment* s = m2->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
            for (EngravingItem* a : s->annotations()) {
                if (a->isStaffText()) {
                    ticks.push_back(s->tick());
                }
            }
        }
        return ticks;
    };

    const std::vector<SegmentInfo> segmentsBefore = collectSegments();

    // [WHEN] The time of the first note of measure 2 is deleted
    ChordRest* cr = m2->findChordRest(m2->tick(), 0);
    ASSERT_TRUE(cr && cr->isChord());
    score->select(toChord(cr)->upNote());

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
        score->cmdTimeDelete(tx);
    });
    score->doLayout();

    // [THEN] Measure 2 is shortened, and every ChordRest segment still has ChordRests
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(m2->ticks(), Fraction(3, 4));
    for (Segment* s = m2->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        EXPECT_TRUE(s->hasElements()) << "Tick " << s->tick().toString().toStdString();
    }

    // [THEN] The staff text has moved to the next note, which is now at the start of measure 2
    EXPECT_EQ(staffTextTicks(), std::vector<Fraction>({ m2->tick() }));

    // [WHEN] The deletion is undone
    score->undoRedo(true, 0);
    score->doLayout();

    // [THEN] The segments are back in their original order, with the staff text back on the first note
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(m2->ticks(), Fraction(4, 4));
    EXPECT_EQ(collectSegments(), segmentsBefore);
    EXPECT_EQ(staffTextTicks(), std::vector<Fraction>({ m2->tick() }));
    const Segment* textSeg = m2->findSegment(SegmentType::ChordRest, m2->tick());
    ASSERT_TRUE(textSeg);
    EXPECT_TRUE(textSeg->element(0) && textSeg->element(0)->isChord());
}

TEST_F(Engraving_MeasureTests, undoReplaceSpacer)
{
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "mmrest-breath.mscx");
    ASSERT_TRUE(score);

    Measure* m = score->firstMeasure();
    ASSERT_TRUE(m);

    auto dropSpacer = [&](SpacerType type) {
        Spacer* spacer = Factory::createSpacer(score->dummy());
        spacer->setSpacerType(type);
        EditData dd(nullptr);
        dd.dropElement = spacer;
        dd.track = 0;
        score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving measure tests"), [&](Transaction& tx) {
            m->drop(tx, dd);
        });
    };

    dropSpacer(SpacerType::DOWN);
    dropSpacer(SpacerType::FIXED);
    ASSERT_TRUE(m->vspacerDown(0));
    EXPECT_EQ(m->vspacerDown(0)->spacerType(), SpacerType::FIXED);

    score->undoRedo(true, nullptr);
    ASSERT_TRUE(m->vspacerDown(0));
    EXPECT_EQ(m->vspacerDown(0)->spacerType(), SpacerType::DOWN);

    score->undoRedo(false, nullptr);
    ASSERT_TRUE(m->vspacerDown(0));
    EXPECT_EQ(m->vspacerDown(0)->spacerType(), SpacerType::FIXED);

    delete score;
}

// Issue #35849
TEST_F(Engraving_MeasureTests, sortStavesMovesMStaffElements)
{
    // [GIVEN] Three staves, with elements stored on the first and last staff
    MasterScore* score = ScoreRW::readScore(MEASURE_DATA_DIR + "measure-1.mscx");
    ASSERT_TRUE(score);
    ASSERT_EQ(score->nstaves(), 3u);

    Measure* m = score->firstMeasure();
    ASSERT_TRUE(m);
    for (staff_idx_t staffIdx = 0; staffIdx < score->nstaves(); ++staffIdx) {
        ASSERT_FALSE(m->vspacerDown(staffIdx));
        ASSERT_FALSE(m->vspacerUp(staffIdx));
        ASSERT_FALSE(m->measureNumber(staffIdx));
        ASSERT_FALSE(m->mmRangeText(staffIdx));
    }

    auto addToStaff = [m](EngravingItem* e, staff_idx_t staffIdx) {
        e->setTrack(staffIdx * VOICES);
        m->add(e);
    };

    Spacer* spacerDown = Factory::createSpacer(m);
    spacerDown->setSpacerType(SpacerType::DOWN);
    addToStaff(spacerDown, 0);
    MeasureNumber* measureNumber = new MeasureNumber(m);
    addToStaff(measureNumber, 0);

    Spacer* spacerUp = Factory::createSpacer(m);
    spacerUp->setSpacerType(SpacerType::UP);
    addToStaff(spacerUp, 2);
    MMRestRange* mmRangeText = new MMRestRange(m);
    addToStaff(mmRangeText, 2);

    // [WHEN] The last staff is moved to the top
    std::vector<staff_idx_t> order { 2, 0, 1 };
    score->sortStaves(order);

    // [THEN] Each element is in its staff's new slot, and its own staff index agrees
    EXPECT_EQ(m->vspacerUp(0), spacerUp);
    EXPECT_EQ(m->mmRangeText(0), mmRangeText);
    EXPECT_EQ(m->vspacerDown(1), spacerDown);
    EXPECT_EQ(m->measureNumber(1), measureNumber);

    EXPECT_EQ(spacerUp->staffIdx(), 0u);
    EXPECT_EQ(mmRangeText->staffIdx(), 0u);
    EXPECT_EQ(spacerDown->staffIdx(), 1u);
    EXPECT_EQ(measureNumber->staffIdx(), 1u);

    // [WHEN] An element is removed from the measure
    m->remove(spacerDown);

    // [THEN] Its slot is cleared (before the fix, the slot of its old staff was cleared instead)
    EXPECT_FALSE(m->vspacerDown(0));
    EXPECT_FALSE(m->vspacerDown(1));

    // (If a staff still holds the spacer, the measure deletes it with the score)
    if (m->vspacerDown(0) != spacerDown && m->vspacerDown(1) != spacerDown) {
        delete spacerDown;
    }
    delete score;
}
