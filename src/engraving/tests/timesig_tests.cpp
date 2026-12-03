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

#include "engraving/dom/barline.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/timesig.h"
#include "engraving/editing/edittimesig.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const String TIMESIG_DATA_DIR(u"timesig_data/");

class Engraving_TimesigTests : public ::testing::Test
{
};

//---------------------------------------------------------
///   timesig01
///   add a 3/4 time signature in the second measure
//---------------------------------------------------------

TEST_F(Engraving_TimesigTests, timesig01)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + "timesig01.mscx");
    ASSERT_TRUE(score);
    Measure* m  = score->firstMeasure()->nextMeasure();
    TimeSig* ts = Factory::createTimeSig(score->dummy());
    ts->setSig(Fraction(3, 4), TimeSigType::NORMAL);

    score->startCmd(TranslatableString::untranslatable("Engraving time signature tests"));
    int staffIdx = 0;
    bool local   = false;
    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, m, staffIdx, ts, local);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"timesig01.mscx", TIMESIG_DATA_DIR + u"timesig01-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///   timesig02
///   Attempt to change a 4/4 measure containing a triplet of minims to a 3/4 time signature
///   The attempt should fail, the score left unchanged
//---------------------------------------------------------

TEST_F(Engraving_TimesigTests, timesig02)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + "timesig-02.mscx");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    TimeSig* ts = Factory::createTimeSig(score->dummy());
    ts->setSig(Fraction(3, 4), TimeSigType::NORMAL);

    score->startCmd(TranslatableString::untranslatable("Engraving time signature tests"));
    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, m, 0, ts, false);
    score->doLayout();
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"timesig-02.mscx", TIMESIG_DATA_DIR + u"timesig-02-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///   timesig03
///   add a 3/4 time signature in the second measure
///   rewrite notes
///   be sure that annotations and spanners are preserved
///   even annotations in otherwise empty segments
///   also measure repeats and non-default barlines
//---------------------------------------------------------

TEST_F(Engraving_TimesigTests, timesig03)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + u"timesig-03.mscx");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure()->nextMeasure();
    TimeSig* ts = Factory::createTimeSig(score->dummy());
    ts->setSig(Fraction(3, 4), TimeSigType::NORMAL);

    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, m, 0, ts, false);
    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"timesig-03.mscx", TIMESIG_DATA_DIR + u"timesig-03-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///   timesig04
///   add a 6/4 time signature in the second measure
///   which already contains a quarter note
//---------------------------------------------------------

TEST_F(Engraving_TimesigTests, timesig04)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + "timesig-04.mscx");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure()->nextMeasure();
    TimeSig* ts = Factory::createTimeSig(score->dummy());
    ts->setSig(Fraction(6, 4), TimeSigType::NORMAL);

    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, m, 0, ts, false);
    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"timesig-04.mscx", TIMESIG_DATA_DIR + u"timesig-04-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///   timesig05
///   Add a 3/4 time signature to the first measure.
///   Test that spanners are preserved, especially those
///   that span across time signature change border.
///   Inspired by the issue #279593 where such spanners
///   caused crashes.
//---------------------------------------------------------

TEST_F(Engraving_TimesigTests, timesig05)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + "timesig-05.mscx");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    TimeSig* ts = Factory::createTimeSig(score->dummy());
    ts->setSig(Fraction(3, 4), TimeSigType::NORMAL);

    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, m, 0, ts, false);
    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"timesig-05.mscx", TIMESIG_DATA_DIR + u"timesig-05-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
//   timesig06
//    Change timesig with a tremolo that doesn't end up across a barline
//---------------------------------------------------------

TEST_F(Engraving_TimesigTests, timesig06)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + "timesig-06.mscx");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    TimeSig* ts = Factory::createTimeSig(score->dummy());
    ts->setSig(Fraction(5, 4), TimeSigType::NORMAL);

    score->startCmd(TranslatableString::untranslatable("Engraving time signature tests"));
    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, m, 0, ts, false);
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"timesig-06.mscx", TIMESIG_DATA_DIR + u"timesig-06-ref.mscx"));
    score->endCmd();

    // Now undo the change, if it crashes, it will fail
    score->undoStack()->undo(0);
    score->doLayout();
    delete score;
}

//---------------------------------------------------------
//   timesig07
//    Change timesig with a tremolo that _does_ end up across a barline
//    The tremolo should end up removed.
//---------------------------------------------------------

TEST_F(Engraving_TimesigTests, timesig07)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + u"timesig-07.mscx");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    TimeSig* ts = Factory::createTimeSig(score->dummy());
    ts->setSig(Fraction(3, 4), TimeSigType::NORMAL);

    score->startCmd(TranslatableString::untranslatable("Engraving time signature tests"));
    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, m, 0, ts, false);
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"timesig-07.mscx", TIMESIG_DATA_DIR + u"timesig-07-ref.mscx"));
    score->endCmd();

    // Now undo the change, if there is a crash the test will fail
    score->undoStack()->undo(0);
    score->doLayout();
    delete score;
}

//---------------------------------------------------------
//   timesig08
//    Check if a courtesy time signature is created along with
//    a local time signature in the next system, no matter which staff the local time signature is in
//    (in this particular case, stave no.2)
//---------------------------------------------------------

TEST_F(Engraving_TimesigTests, timesig08)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + u"timesig-08.mscx");
    score->doLayout();

    Measure* m1 = score->firstMeasure();
    Segment* seg = m1->findSegment(SegmentType::TimeSigAnnounce, m1->endTick());
    EngravingItem* el = seg->element(staff2track(1));

    ASSERT_TRUE(el) << "Should be a courtesy signature in the second staff at the end of measure 1.";
    delete score;
}

//---------------------------------------------------------
//   timesig09
//    Change timesig with tremolos on notes that end up across barlines
//---------------------------------------------------------

TEST_F(Engraving_TimesigTests, DISABLED_timesig09)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + "timesig-09.mscx");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    TimeSig* ts = Factory::createTimeSig(score->dummy());
    ts->setSig(Fraction(9, 8), TimeSigType::NORMAL);

    score->startCmd(TranslatableString::untranslatable("Engraving time signature tests"));
    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, m, 0, ts, false);
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"timesig-09-1.mscx", TIMESIG_DATA_DIR + u"timesig-09-ref.mscx"));
    score->endCmd();

    // Now undo the change
    score->undoStack()->undo(0);
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"timesig-09-2.mscx", TIMESIG_DATA_DIR + u"timesig-09.mscx"));
    delete score;
}

//---------------------------------------------------------
//   timesig10
//    Check if 4/4 is correctly changed to alla breve when commanded to do so
//    Same for 2/2 to common time
//---------------------------------------------------------

TEST_F(Engraving_TimesigTests, timesig10)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + u"timesig-10.mscx");

    Measure* m1 = score->firstMeasure();
    TimeSig* ts1 = Factory::createTimeSig(score->dummy());
    ts1->setSig(Fraction(2, 2), TimeSigType::ALLA_BREVE);

    score->startCmd(TranslatableString::untranslatable("Engraving time signature tests"));
    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, m1, 0, ts1, false);

    Measure* m2 = m1->nextMeasure();
    TimeSig* ts2 = Factory::createTimeSig(score->dummy());
    ts2->setSig(Fraction(2, 2), TimeSigType::NORMAL);
    TimeSig* ts3 = Factory::createTimeSig(score->dummy());
    ts3->setSig(Fraction(4, 4), TimeSigType::FOUR_FOUR);

    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, m2, 0, ts2, false);
    m2 = score->firstMeasure()->nextMeasure();
    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, m2, 0, ts3, false);

    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"timesig-10.mscx", TIMESIG_DATA_DIR + u"timesig-10-ref.mscx"));
    score->endCmd();
    delete score;
}

//---------------------------------------------------------
//   timesig_78216
//    input score has section breaks on non-measure MeasureBase objects.
//    should not display courtesy timesig at the end of final measure of each section (meas 1, 2, & 3), even if section break occurs on subsequent non-measure frame.
//---------------------------------------------------------

TEST_F(Engraving_TimesigTests, timesig_78216)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + "timesig_78216.mscx");
    score->doLayout();

    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1->nextMeasure();
    Measure* m3 = m2->nextMeasure();

    // verify no timesig exists in segment of final tick of m1, m2, m3
    EXPECT_FALSE(m1->findSegment(SegmentType::TimeSig, m1->endTick())) << "Should be no timesig at the end of measure 1.";
    EXPECT_FALSE(m2->findSegment(SegmentType::TimeSig, m2->endTick())) << "Should be no timesig at the end of measure 2.";
    EXPECT_FALSE(m3->findSegment(SegmentType::TimeSig, m3->endTick())) << "Should be no timesig at the end of measure 3.";
    delete score;
}

TEST_F(Engraving_TimesigTests, timesig_11)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + u"timeSig-11.mscz");
    ASSERT_TRUE(score);
    score->doLayout();

    TimeSig* timeSig1 = Factory::createTimeSig(score->dummy());
    timeSig1->setSig(Fraction(5, 4));

    TimeSig* timeSig2 = Factory::createTimeSig(score->dummy());
    timeSig2->setSig(Fraction(7, 8));

    TimeSig* timeSig3 = Factory::createTimeSig(score->dummy());
    timeSig3->setSig(Fraction(3, 4));

    Measure* secondMeas = score->firstMeasure()->nextMeasure();
    Measure* thirdMeas = secondMeas->nextMeasure();
    staff_idx_t oboeStaff = 1;
    staff_idx_t clarinetStaff = 2;

    // Add local timeSig to Clarinet staff at meas 3
    score->startCmd(TranslatableString::untranslatable("Engraving time signature tests"));
    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, thirdMeas, clarinetStaff, timeSig1, true);
    score->endCmd();
    // Check timeSig exist at meas 3 and is only on Clarinet
    Segment* timeSigSegment = thirdMeas->findSegmentR(SegmentType::TimeSig, Fraction(0, 1));
    ASSERT_TRUE(timeSigSegment);
    for (staff_idx_t stfIdx = 0; stfIdx < score->nstaves(); ++stfIdx) {
        EngravingItem* timeSig = timeSigSegment->element(staff2track(stfIdx));
        if (stfIdx == clarinetStaff) {
            ASSERT_TRUE(timeSig);
        } else {
            EXPECT_FALSE(timeSig);
        }
    }

    // Add local timeSig to Clarinet staff at meas 2
    score->startCmd(TranslatableString::untranslatable("Engraving time signature tests"));
    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, secondMeas, clarinetStaff, timeSig2, true);
    score->endCmd();
    // Check timeSig exist at meas 2 and is only on Clarinet
    Segment* timeSigSegment2 = secondMeas->findSegmentR(SegmentType::TimeSig, Fraction(0, 1));
    ASSERT_TRUE(timeSigSegment2);
    for (staff_idx_t stfIdx = 0; stfIdx < score->nstaves(); ++stfIdx) {
        EngravingItem* timeSig = timeSigSegment2->element(staff2track(stfIdx));
        if (stfIdx == clarinetStaff) {
            ASSERT_TRUE(timeSig);
        } else {
            EXPECT_FALSE(timeSig);
        }
    }
    // Check no other timeSigs were added at measure 3
    for (staff_idx_t stfIdx = 0; stfIdx < score->nstaves(); ++stfIdx) {
        EngravingItem* timeSig = timeSigSegment->element(staff2track(stfIdx));
        if (stfIdx == clarinetStaff) {
            ASSERT_TRUE(timeSig);
        } else {
            EXPECT_FALSE(timeSig);
        }
    }

    // Add local timeSig to Oboe staff at meas 2
    score->startCmd(TranslatableString::untranslatable("Engraving time signature tests"));
    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, secondMeas, oboeStaff, timeSig3, true);
    score->endCmd();
    // Check timeSig exist at meas 2 on Oboe and Clarinet
    for (staff_idx_t stfIdx = 0; stfIdx < score->nstaves(); ++stfIdx) {
        EngravingItem* timeSig = timeSigSegment2->element(staff2track(stfIdx));
        if (stfIdx == oboeStaff || stfIdx == clarinetStaff) {
            ASSERT_TRUE(timeSig);
        } else {
            EXPECT_FALSE(timeSig);
        }
    }
    // Check no other timeSigs were added at measure 3
    for (staff_idx_t stfIdx = 0; stfIdx < score->nstaves(); ++stfIdx) {
        EngravingItem* timeSig = timeSigSegment->element(staff2track(stfIdx));
        if (stfIdx == clarinetStaff) {
            ASSERT_TRUE(timeSig);
        } else {
            EXPECT_FALSE(timeSig);
        }
    }

    // Check all timeSigs have been correctly cloned to parts
    for (Score* partScore : score->scoreList()) {
        if (partScore->isMaster()) {
            continue;
        }
        Segment* timeSigSeg1 = partScore->tick2segment(secondMeas->tick(), true, SegmentType::TimeSig);
        Segment* timeSigSeg2 = partScore->tick2segment(thirdMeas->tick(), true, SegmentType::TimeSig);
        ASSERT_TRUE(timeSigSeg1);
        ASSERT_TRUE(timeSigSeg2);
        if (partScore->name() == u"Oboe") {
            ASSERT_TRUE(timeSigSeg1->element(0));
            EXPECT_FALSE(timeSigSeg2->element(0));
        } else if (partScore->name() == u"Clarinet in B♭") {
            ASSERT_TRUE(timeSigSeg1->element(0));
            ASSERT_TRUE(timeSigSeg2->element(0));
        } else {
            EXPECT_FALSE(timeSigSeg1->element(0));
            EXPECT_FALSE(timeSigSeg2->element(0));
        }
    }

    delete score;
}

TEST_F(Engraving_TimesigTests, endOfMeasureTimeSigChange)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + u"endOfMeasureChange.mscz");
    ASSERT_TRUE(score);

    // Check underlying measures in all scores are the lengths expected

    std::array<Fraction, 5> expectedTimeSigs = { Fraction(4, 4), Fraction(4, 4), Fraction(3, 4), Fraction(4, 4), Fraction(4, 4) };

    for (Score* partScore : score->scoreList()) {
        for (Measure* m = partScore->firstMeasure(); m; m = m->nextMeasure()) {
            EXPECT_TRUE(m->timesig() == expectedTimeSigs.at(m->measureIndex()));
        }
    }

    // Check measures with MMRests turned on in the part are the lengths expected

    Score* part = score->scoreList().back();
    ASSERT_TRUE(part);
    std::array<Fraction, 3> expectedTimeSigsMM = { Fraction(4, 4), Fraction(3, 4), Fraction(4, 4) };

    size_t measureCount = 0;
    for (MeasureBase* mb = part->firstMM(); mb; mb = mb->nextMM()) {
        if (!mb->isMeasure()) {
            continue;
        }

        Measure* m = toMeasure(mb);
        EXPECT_TRUE(m->timesig() == expectedTimeSigsMM.at(measureCount));
        measureCount++;
    }
}

TEST_F(Engraving_TimesigTests, endOfMeasureMMRTimeSigChange)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + u"endOfMeasureMMRChange.mscz");
    ASSERT_TRUE(score);

    // Open score
    Score* part1 = score->excerpts().at(0)->excerptScore();
    Score* part2 = score->excerpts().at(1)->excerptScore();

    Measure* scoreM1 = score->firstMeasure()->nextMeasure();

    Measure* part1M1MM = part1->firstMeasureMM()->nextMeasureMM();
    EXPECT_TRUE(part1M1MM->isMMRest());

    Measure* part1M2MM = part1M1MM->nextMeasureMM();
    EXPECT_TRUE(part1M2MM->isMMRest());

    Measure* part2M1MM = part2->firstMeasureMM()->nextMeasureMM();
    EXPECT_TRUE(part2M1MM->isMMRest());

    Measure* part2M2 = part2M1MM->nextMeasureMM();
    EXPECT_FALSE(part2M2->isMMRest());

    // Drop end repeat barline onto measure
    Segment* endBlSeg = scoreM1->findSegment(SegmentType::EndBarLine, scoreM1->endTick());
    BarLine* endBl = toBarLine(endBlSeg->element(0));
    ASSERT_TRUE(endBl);

    EditData dropData(0);
    BarLine* barLine = Factory::createBarLine(score->dummy());
    barLine->setBarLineType(BarLineType::END_REPEAT);
    dropData.dropElement = barLine;
    dropData.track = 0;

    score->transactionManager()->transaction(TranslatableString::untranslatable("Timesig tests"), [&](Transaction& tx) {
        endBl->drop(tx, dropData);
    });

    // Check part1 m1 (mmr) has end of measure ts
    Segment* part1M1MMREndSeg = part1M1MM->findSegmentR(SegmentType::TimeSigAnnounce, part1M1MM->ticks());
    ASSERT_TRUE(part1M1MMREndSeg);

    // Check part1 m2 (mmr) has NO beginning ts
    Segment* part1M2MMREndSeg = part2M1MM->findSegmentR(SegmentType::TimeSigAnnounce, part1M2MM->ticks());
    EXPECT_FALSE(part1M2MMREndSeg);

    // Change style setting
    score->transactionManager()->transaction(TranslatableString::untranslatable("Timesig tests"), [&](Transaction&) {
        score->undoChangeStyleVal(Sid::changesBetweenEndStartRepeat, false);
    });

    // Check part2 m1 (mmr) ts is 6/8
    Segment* part2M1MMRTimeSigSeg = part2M1MM->findSegmentR(SegmentType::TimeSigTypes, part2M1MM->ticks());
    ASSERT_TRUE(part2M1MMRTimeSigSeg);
    TimeSig* topTimeSig = toTimeSig(part2M1MMRTimeSigSeg->element(0));
    ASSERT_TRUE(topTimeSig);
    EXPECT_EQ(topTimeSig->sig(), Fraction(6, 8));
}

TEST_F(Engraving_TimesigTests, endOfMeasureTie) {
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + u"endOfMeasureTie.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);

    Segment* tieSeg = score->tick2segment(Fraction(3, 4), true, SegmentType::ChordRest);
    ASSERT_TRUE(tieSeg);

    Chord* tieChord = toChord(tieSeg->element(0));
    ASSERT_TRUE(tieChord);

    Note* tieNote = tieChord->upNote();
    ASSERT_TRUE(tieNote);

    Tie* tie = tieNote->tieFor();
    ASSERT_TRUE(tie);
    ASSERT_TRUE(tie->endNote());

    score->transactionManager()->transaction(TranslatableString::untranslatable("TimesigTests"), [&](Transaction& tx) {
        TimeSig* newSig = Factory::createTimeSig(score->dummy());
        newSig->setSig(Fraction(3, 4));
        EditTimeSig::addTimeSig(tx, score, m1, 0, newSig, false);
    });

    // No suitable note to tie to after time sig has been changed, no tie should be present

    Segment* noTieSeg = score->tick2segment(Fraction(3, 4), true, SegmentType::ChordRest);
    ASSERT_TRUE(noTieSeg);

    Chord* noTieChord = toChord(noTieSeg->element(0));
    ASSERT_TRUE(noTieChord);

    Note* noTieNote = noTieChord->upNote();
    ASSERT_TRUE(noTieNote);

    EXPECT_FALSE(noTieNote->tieFor());

    score->undoRedo(true, nullptr);

    Segment* undoTieSeg = score->tick2segment(Fraction(3, 4), true, SegmentType::ChordRest);
    ASSERT_TRUE(undoTieSeg);

    Chord* undoTieChord = toChord(undoTieSeg->element(0));
    ASSERT_TRUE(undoTieChord);

    Note* undoTieNote = tieChord->upNote();
    ASSERT_TRUE(undoTieNote);

    Tie* undoTie = undoTieNote->tieFor();
    ASSERT_TRUE(undoTie);
    ASSERT_TRUE(undoTie->endNote());
}

TEST_F(Engraving_TimesigTests, deleteMMRTimeSig)
{
    // Open score
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + u"deleteMMRTimeSig.mscx");
    ASSERT_TRUE(score);
    EXPECT_EQ(score->measures()->size(), 34);

    {
        // Delete time sig
        Measure* tsMeasure = score->firstMeasureMM()->nextMeasureMM();
        ASSERT_TRUE(tsMeasure);
        EXPECT_TRUE(tsMeasure->isMMRest());
        EXPECT_EQ(tsMeasure->timesig(), Fraction(3, 4));

        Segment* tsSeg = tsMeasure->findSegmentR(SegmentType::TimeSig, Fraction(0, 1));
        TimeSig* ts = tsSeg ? toTimeSig(tsSeg->element(0)) : nullptr;
        ASSERT_TRUE(ts);

        score->transactionManager()->transaction(TranslatableString::untranslatable("TimesigTests"), [&](Transaction& tx) {
            EditTimeSig::removeTimeSig(tx, score, ts);
        });

        // Check timesig has been removed
        Measure* tsMeasure2 = score->firstMeasureMM()->nextMeasureMM();
        EXPECT_FALSE(tsMeasure2 == tsMeasure);
        EXPECT_EQ(tsMeasure2->timesig(), Fraction(4, 4));
    }

    // Repeat for time sig in the final measure of the score
    {
        // Delete time sig
        Measure* endMeasure = score->lastMeasureMM();
        ASSERT_TRUE(endMeasure);
        EXPECT_TRUE(endMeasure->isMMRest());
        EXPECT_EQ(endMeasure->timesig(), Fraction(3, 4));

        Segment* tsSeg = endMeasure->findSegmentR(SegmentType::TimeSig, Fraction(0, 1));
        TimeSig* ts = tsSeg ? toTimeSig(tsSeg->element(0)) : nullptr;
        ASSERT_TRUE(ts);

        score->transactionManager()->transaction(TranslatableString::untranslatable("TimesigTests"), [&](Transaction& tx) {
            EditTimeSig::removeTimeSig(tx, score, ts);
        });

        // Check timesig has been removed
        Measure* tsMeasure2 = score->lastMeasureMM();
        EXPECT_FALSE(tsMeasure2 == endMeasure);
        EXPECT_EQ(tsMeasure2->timesig(), Fraction(4, 4));
    }
}

//---------------------------------------------------------
//   Issue #35360: undo of a time signature replacement must
//   restore the old value, type and custom strings.
//---------------------------------------------------------

struct TimeSigState {
    Fraction sig;
    TimeSigType type;
    String num;
    String den;
};

static TimeSig* timeSigAt(Score* score, const Fraction& tick, staff_idx_t staffIdx)
{
    Measure* m = score->tick2measure(tick);
    if (!m) {
        return nullptr;
    }
    Segment* seg = m->findSegment(SegmentType::TimeSig, tick);
    return seg ? toTimeSig(seg->element(staffIdx * VOICES)) : nullptr;
}

static void expectState(const TimeSig* ts, const TimeSigState& s)
{
    ASSERT_TRUE(ts);
    EXPECT_TRUE(ts->sig().identical(s.sig)) << "sig is " << ts->sig().toString().toStdString()
                                            << ", expected " << s.sig.toString().toStdString();
    EXPECT_EQ(ts->timeSigType(), s.type);
    EXPECT_EQ(ts->numeratorString(), s.num);
    EXPECT_EQ(ts->denominatorString(), s.den);
}

static void expectStateOnStaves(Score* score, const TimeSigState& s)
{
    for (staff_idx_t staffIdx = 0; staffIdx < 2; ++staffIdx) {
        SCOPED_TRACE("staff " + std::to_string(staffIdx));
        expectState(timeSigAt(score, Fraction(0, 1), staffIdx), s);
    }
}

static TimeSig* makeTimeSig(Score* score, const Fraction& f, TimeSigType t,
                            const String& num = String(), const String& den = String())
{
    TimeSig* ts = Factory::createTimeSig(score->dummy());
    ts->setSig(f, TimeSigType::NORMAL);
    ts->setNumeratorString(num);
    ts->setDenominatorString(den);
    // set the type last, so a symbol type may still carry strings
    ts->setProperty(Pid::TIMESIG_TYPE, static_cast<int>(t));
    return ts;
}

static void replace(Score* score, Measure* m, staff_idx_t staffIdx, TimeSig* ts)
{
    score->startCmd(TranslatableString::untranslatable("Engraving time signature tests"));
    EditTimeSig::addTimeSig(score->transactionManager()->currentOrDummyTransaction(), score, m, staffIdx, ts, false);
    score->endCmd();
}

static void undo(Score* score)
{
    score->undoRedo(true, nullptr);
}

static void redo(Score* score)
{
    score->undoRedo(false, nullptr);
}

// Load `file`, check `start`, replace the first measure's time signature with `ts`,
// then check the state after the drop, after undo and after redo on both staves.
static void runReplaceCase(const String& file, const TimeSigState& start, const Fraction& f, TimeSigType t,
                           const String& num, const String& den,
                           const TimeSigState& afterDrop, const TimeSigState& afterUndo, const TimeSigState& afterRedo)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + file);
    ASSERT_TRUE(score);
    {
        SCOPED_TRACE("start");
        expectStateOnStaves(score, start);
    }

    replace(score, score->firstMeasure(), 0, makeTimeSig(score, f, t, num, den));
    {
        SCOPED_TRACE("after drop");
        expectStateOnStaves(score, afterDrop);
    }

    undo(score);
    {
        SCOPED_TRACE("after undo");
        expectStateOnStaves(score, afterUndo);
    }

    redo(score);
    {
        SCOPED_TRACE("after redo");
        expectStateOnStaves(score, afterRedo);
    }

    delete score;
}

static const TimeSigState CUT_2_2 { Fraction(2, 2), TimeSigType::ALLA_BREVE, String(), String() };
static const TimeSigState PLAIN_4_4 { Fraction(4, 4), TimeSigType::NORMAL, String(), String() };
static const TimeSigState PLAIN_6_8 { Fraction(6, 8), TimeSigType::NORMAL, String(), String() };
static const TimeSigState CUSTOM_3_4 { Fraction(3, 4), TimeSigType::NORMAL, u"129", u"37" };

// Replace cut-time 2/2 with plain 4/4 (same duration), then undo: cut time must come back.
TEST_F(Engraving_TimesigTests, undoEquivalentReplaceRestoresCutTime)
{
    runReplaceCase(u"timesig-undo-cut.mscx", CUT_2_2, Fraction(4, 4), TimeSigType::NORMAL, String(), String(),
                   PLAIN_4_4, CUT_2_2, PLAIN_4_4);
}

// Replace 3/4 with custom text "129"/"37" by plain 6/8, then undo: the custom text must come back.
TEST_F(Engraving_TimesigTests, undoEquivalentReplaceRestoresCustomText)
{
    runReplaceCase(u"timesig-undo-custom34.mscx", CUSTOM_3_4, Fraction(6, 8), TimeSigType::NORMAL, String(), String(),
                   PLAIN_6_8, CUSTOM_3_4, PLAIN_6_8);
}

// Each setProperty() call changes one field, so undo can restore them in any order.
TEST_F(Engraving_TimesigTests, setPropertyChangesOneFieldOnly)
{
    MasterScore* score = ScoreRW::readScore(TIMESIG_DATA_DIR + u"timesig-undo-cut.mscx");
    ASSERT_TRUE(score);

    {
        TimeSig* ts = makeTimeSig(score, Fraction(2, 2), TimeSigType::ALLA_BREVE);
        ts->setProperty(Pid::TIMESIG, Fraction(4, 4));
        EXPECT_TRUE(ts->sig().identical(Fraction(4, 4)));
        EXPECT_EQ(ts->timeSigType(), TimeSigType::ALLA_BREVE);
        delete ts;
    }
    {
        TimeSig* ts = makeTimeSig(score, Fraction(3, 4), TimeSigType::NORMAL, u"x", u"y");
        ts->setProperty(Pid::TIMESIG, Fraction(6, 8));
        EXPECT_EQ(ts->numeratorString(), u"x");
        EXPECT_EQ(ts->denominatorString(), u"y");
        delete ts;
    }
    {
        TimeSig* ts = makeTimeSig(score, Fraction(4, 4), TimeSigType::NORMAL);
        ts->setLargeParentheses(true);
        ts->setProperty(Pid::TIMESIG, Fraction(3, 4));
        EXPECT_FALSE(ts->largeParentheses());
        delete ts;
    }
    {
        TimeSig* ts = makeTimeSig(score, Fraction(4, 4), TimeSigType::FOUR_FOUR);
        ts->setProperty(Pid::NUMERATOR_STRING, String(u"x"));
        ts->setProperty(Pid::DENOMINATOR_STRING, String(u"y"));
        EXPECT_EQ(ts->numeratorString(), u"x");
        EXPECT_EQ(ts->denominatorString(), u"y");
        delete ts;
    }
    {
        // setSig() still resets the whole appearance
        TimeSig* ts = makeTimeSig(score, Fraction(2, 2), TimeSigType::ALLA_BREVE, u"x", u"y");
        ts->setSig(Fraction(3, 4));
        EXPECT_EQ(ts->timeSigType(), TimeSigType::NORMAL);
        EXPECT_TRUE(ts->numeratorString().isEmpty());
        EXPECT_TRUE(ts->denominatorString().isEmpty());
        delete ts;
    }

    delete score;
}
