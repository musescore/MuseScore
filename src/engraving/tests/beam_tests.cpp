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
#include <memory>

#include "engraving/dom/beam.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/tremolotwochord.h"

#include "engraving/editing/editbeam.h"
#include "engraving/editing/editdata.h"
#include "engraving/editing/flip.h"
#include "engraving/editing/navigation.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorecomp.h"
#include "utils/scorerw.h"

using namespace mu::engraving;

static const muse::io::path_t BEAM_DATA_DIR("beam_data/");

//---------------------------------------------------------
//   TestBeam
//---------------------------------------------------------

class Engraving_BeamTests : public ::testing::Test
{
public:
    void beam(const muse::io::path_t& fileName);
};

//---------------------------------------------------------
//   beam
//---------------------------------------------------------
void Engraving_BeamTests::beam(const muse::io::path_t& fileName)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + fileName);
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, fileName, BEAM_DATA_DIR + fileName));
    delete score;
}

TEST_F(Engraving_BeamTests, historicalTabGridModes)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + "historical-tab-grid.mscx"));
    ASSERT_TRUE(score);
    ChordRest* first = score->firstMeasure()->firstChordRest(0);
    ASSERT_TRUE(first);
    ChordRest* second = Navigation::nextChordRest(first);
    ASSERT_TRUE(second);
    ASSERT_EQ(first->durationType().type(), DurationType::V_QUARTER);
    ASSERT_EQ(second->durationType().type(), DurationType::V_QUARTER);

    auto setMode = [&](ChordRest* cr, BeamMode mode) {
        score->select(cr, SelectType::SINGLE);
        score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving beam tests"), [&](Transaction& tx) {
            EditBeam::setBeamMode(tx, score.get(), mode);
        });
    };
    setMode(first, BeamMode::BEGIN);
    ASSERT_EQ(first->beamMode(), BeamMode::BEGIN);
    setMode(second, BeamMode::MID);
    ASSERT_EQ(second->beamMode(), BeamMode::MID);

    EditData ed;
    score->undoRedo(true, &ed);
    EXPECT_EQ(second->beamMode(), BeamMode::AUTO);
    score->undoRedo(true, &ed);
    EXPECT_EQ(first->beamMode(), BeamMode::AUTO);
    score->undoRedo(false, &ed);
    score->undoRedo(false, &ed);
    EXPECT_EQ(first->beamMode(), BeamMode::BEGIN);
    EXPECT_EQ(second->beamMode(), BeamMode::MID);

    ASSERT_TRUE(ScoreRW::saveScore(score.get(), "historicalTabGridModes.mscx"));
    std::unique_ptr<MasterScore> reopened(ScoreRW::readScore("historicalTabGridModes.mscx", true));
    ASSERT_TRUE(reopened);
    ChordRest* restored = Navigation::nextChordRest(reopened->firstMeasure()->firstChordRest(0));
    ASSERT_TRUE(restored);
    EXPECT_EQ(restored->beamMode(), BeamMode::MID);

    // These modes subdivide modern beams and still require actual hooks.
    setMode(second, BeamMode::BEGIN16);
    EXPECT_EQ(second->beamMode(), BeamMode::MID);
    setMode(second, BeamMode::BEGIN32);
    EXPECT_EQ(second->beamMode(), BeamMode::MID);

    score->deselectAll();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving beam tests"), [&](Transaction& tx) {
        EditBeam::resetBeamMode(tx, score.get());
    });
    EXPECT_EQ(first->beamMode(), BeamMode::AUTO);
    EXPECT_EQ(second->beamMode(), BeamMode::AUTO);
    score->undoRedo(true, &ed);
    EXPECT_EQ(first->beamMode(), BeamMode::BEGIN);
    EXPECT_EQ(second->beamMode(), BeamMode::MID);
    score->undoRedo(false, &ed);
    EXPECT_EQ(first->beamMode(), BeamMode::AUTO);
    EXPECT_EQ(second->beamMode(), BeamMode::AUTO);

    score.reset(ScoreRW::readScore("selectionfilter_data/selectionfilter1.mscx"));
    ASSERT_TRUE(score);
    ChordRest* quarter = score->firstMeasure()->firstChordRest(0);
    ASSERT_TRUE(quarter);
    ASSERT_EQ(quarter->durationType().type(), DurationType::V_QUARTER);
    setMode(quarter, BeamMode::BEGIN);
    EXPECT_EQ(quarter->beamMode(), BeamMode::AUTO);
}

TEST_F(Engraving_BeamTests, beamA)
{
    beam("Beam-A.mscx");
}

TEST_F(Engraving_BeamTests, beamB)
{
    beam("Beam-B.mscx");
}

TEST_F(Engraving_BeamTests, beamC)
{
    beam("Beam-C.mscx");
}

TEST_F(Engraving_BeamTests, beamD)
{
    beam("Beam-D.mscx");
}

TEST_F(Engraving_BeamTests, beamE)
{
    beam("Beam-E.mscx");
}

TEST_F(Engraving_BeamTests, beamF)
{
    beam("Beam-F.mscx");
}

TEST_F(Engraving_BeamTests, beamG)
{
    beam("Beam-G.mscx");
}

// make sure the beam end positions are correct for 2+ beams
TEST_F(Engraving_BeamTests, beamPositions)
{
    beam("beamPositions.mscx");
}

// if the beamNoSlope style parameter is true, all beams are flat
TEST_F(Engraving_BeamTests, beamNoSlope)
{
    beam("beamNoSlope.mscx");
}

TEST_F(Engraving_BeamTests, flippedDirection)
{
    beam("flippedDirection.mscx");
}

TEST_F(Engraving_BeamTests, wideBeams)
{
    beam("wideBeams.mscx");
}

TEST_F(Engraving_BeamTests, jianpuBeam)
{
    beam("jianpuBeam.mscx");
}

TEST_F(Engraving_BeamTests, jianpuDraggedBeamKeepsDurationLineStyle)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + "jianpuBeam.mscx"));
    ASSERT_TRUE(score);
    ChordRest* first = score->firstMeasure()->firstChordRest(0);
    ASSERT_TRUE(first);
    Beam* beam = first->beam();
    ASSERT_TRUE(beam);
    ASSERT_TRUE(beam->onJianpuStaff());
    ASSERT_FALSE(beam->beamFragments().empty());
    const double width = beam->beamWidth();
    const double distance = beam->beamDist();
    beam->setProperty(Pid::BEAM_NO_SLOPE, false);
    beam->setPropertyFlags(Pid::BEAM_NO_SLOPE, PropertyFlags::UNSTYLED);
    const PairF position = beam->beamPos();
    beam->setBeamPos(PairF(position.first, position.second + 1.0));

    score->doLayout();

    EXPECT_FALSE(beam->getProperty(Pid::BEAM_NO_SLOPE).toBool());
    EXPECT_TRUE(beam->userModified());
    EXPECT_DOUBLE_EQ(beam->beamWidth(), width);
    EXPECT_DOUBLE_EQ(beam->beamDist(), distance);
    EXPECT_NE(beam->slope(), 0.0);

    beam->resetProperty(Pid::BEAM_NO_SLOPE);
    score->doLayout();

    EXPECT_TRUE(beam->getProperty(Pid::BEAM_NO_SLOPE).toBool());
    EXPECT_DOUBLE_EQ(beam->slope(), 0.0);
}

TEST_F(Engraving_BeamTests, jianpuBeamDefaultsToForceHorizontal)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + "jianpuBeam.mscx"));
    ASSERT_TRUE(score);
    ChordRest* first = score->firstMeasure()->firstChordRest(0);
    ASSERT_TRUE(first);
    Beam* beam = first->beam();
    ASSERT_TRUE(beam);
    EXPECT_TRUE(beam->getProperty(Pid::BEAM_NO_SLOPE).toBool());

    const PairF position = beam->beamPos();
    beam->setBeamPos(PairF(position.first + 1.0, position.second + 2.0));
    score->doLayout();

    EXPECT_TRUE(beam->userModified());
    EXPECT_DOUBLE_EQ(beam->beamPos().first, beam->beamPos().second);
    EXPECT_DOUBLE_EQ(beam->slope(), 0.0);
}

TEST_F(Engraving_BeamTests, singleGraceNoteBeam)
{
    for (bool jianpu : { false, true }) {
        for (int duration : { Constants::DIVISION / 2, Constants::DIVISION / 4 }) {
            std::unique_ptr<MasterScore> score(ScoreRW::readScore(jianpu
                                                                  ? BEAM_DATA_DIR + "jianpuBeam.mscx"
                                                                  : "note_data/grace.mscx"));
            ASSERT_TRUE(score);
            Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
            ASSERT_TRUE(chord);
            score->setGraceNote(chord, chord->upNote()->pitch(), NoteType::APPOGGIATURA, duration);
            ASSERT_EQ(chord->graceNotes().size(), 1);
            Chord* grace = chord->graceNotes().front();
            score->doLayout();
            if (!jianpu) {
                EXPECT_EQ(grace->beam(), nullptr);
                continue;
            }
            Beam* beam = grace->beam();
            ASSERT_TRUE(beam);
            EXPECT_TRUE(beam->isGrace());
            ASSERT_EQ(beam->elements().size(), 1);
            EXPECT_EQ(beam->elements().front(), grace);
            ASSERT_EQ(beam->beamSegments().size(), duration == Constants::DIVISION / 2 ? 1 : 2);
            for (const BeamSegment* segment : beam->beamSegments()) {
                EXPECT_NEAR(segment->line.x2() - segment->line.x1(), grace->ldata()->bbox().width(), 0.001);
            }
            score->doLayout();
            EXPECT_EQ(grace->beam(), beam);
            grace->setBeamMode(BeamMode::NONE);
            score->doLayout();
            EXPECT_EQ(grace->beam(), nullptr);
        }
    }
}

TEST_F(Engraving_BeamTests, flatBeams)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "flatBeams.mscx");
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "flatBeams.mscx", BEAM_DATA_DIR + "flatBeams-ref.mscx"));
    delete score;
}

// cross staff beaming is not yet supported
// in the new beams code
TEST_F(Engraving_BeamTests, DISABLED_beamCrossMeasure2)
{
    beam("Beam-CrossM2.mscx");
}

TEST_F(Engraving_BeamTests, DISABLED_beamCrossMeasure3)
{
    beam("Beam-CrossM3.mscx");
}

TEST_F(Engraving_BeamTests, DISABLED_beamCrossMeasure4)
{
    beam("Beam-CrossM4.mscx");
}

//---------------------------------------------------------
//   beamCrossMeasure1
//   This method simulates following operations:
//   - Update the score
//   - Check if the beam has been recreated. If yes, this is wrong behaviour
//---------------------------------------------------------

// cross measure beams are not yet supported
// in the refactored beams code
TEST_F(Engraving_BeamTests, DISABLED_beamCrossMeasure1)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "Beam-CrossM1.mscx");
    ASSERT_TRUE(score);

    Measure* first_measure = score->firstMeasure();
    ASSERT_TRUE(first_measure);

    // find the first segment that has a chord
    Segment* s = first_measure->first(SegmentType::ChordRest);
    while (s && !s->element(0)->isChord()) {
        s = s->next(SegmentType::ChordRest);
    }
    ASSERT_TRUE(s);

    // locate the first beam
    ChordRest* first_note = toChordRest(s->element(0));
    ASSERT_TRUE(first_note);

    Beam* b = first_note->beam();
    score->update();
    // locate the beam again, and check if it is still b
    Beam* new_b = first_note->beam();

    EXPECT_EQ(new_b, b);

    delete score;
}

//---------------------------------------------------------
//   beamStemDir
//   This method tests if a beam's stem direction will be set to
//   all its chords and will not affect other beams in score
//---------------------------------------------------------

TEST_F(Engraving_BeamTests, beamStemDir)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "beamStemDir.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ChordRest* cr = toChordRest(m1->findSegment(SegmentType::ChordRest, m1->tick())->element(0));

    cr->beam()->setDirection(DirectionV::UP);

    score->update();
    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "beamStemDir-01.mscx", BEAM_DATA_DIR + "beamStemDir-01-ref.mscx"));

    delete score;
}

//---------------------------------------------------------
//   flipBeamStemDir
//   This method tests if a beam's stem direction will be set to
//   all its chords and will not affect other beams in score
//   after using the flip command
//---------------------------------------------------------

TEST_F(Engraving_BeamTests, flipBeamStemDir)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "flipBeamStemDir.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ChordRest* cr = toChordRest(m1->findSegment(SegmentType::ChordRest, m1->tick())->element(0));
    Chord* c2 = toChord(cr->beam()->elements()[1]);

    score->select(c2);
    score->startCmd(TranslatableString::untranslatable("Engraving beam tests"));
    Flip::flip(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    cr->beam()->setDirection(DirectionV::DOWN);

    score->update();
    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "flipBeamStemDir-01.mscx", BEAM_DATA_DIR + "flipBeamStemDir-01-ref.mscx"));

    delete score;
}

//---------------------------------------------------------
//   flipTremoloStemDir
//   This method tests if a tremolo's stem direction will be set to
//   all its chords and will not affect other tremolos in score
//   after using the flip command
//---------------------------------------------------------

TEST_F(Engraving_BeamTests, flipTremoloStemDir)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "flipTremoloStemDir.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ChordRest* cr = toChordRest(m1->findSegment(SegmentType::ChordRest, m1->tick())->element(0));
    TremoloTwoChord* t = toChord(cr)->tremoloTwoChord();
    Chord* c1 = t->chord1();
    Chord* c2 = t->chord2();
    EXPECT_TRUE(t->up() && c1->up() && c2->up());

    score->select(c1->upNote());
    score->startCmd(TranslatableString::untranslatable("Engraving beam tests"));
    Flip::flip(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();

    score->update();
    score->doLayout();
    EXPECT_FALSE(t->up() || c1->up() || c2->up());

    delete score;
}

TEST_F(Engraving_BeamTests, deleteBeamStemDirection)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "deleteBeamStemDirection.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ChordRest* cr1 = toChordRest(m1->findSegment(SegmentType::ChordRest, Fraction(0, 8))->element(0));
    ASSERT_TRUE(cr1);
    ChordRest* cr2 = toChordRest(m1->findSegment(SegmentType::ChordRest, Fraction(1, 8))->element(0));
    ASSERT_TRUE(cr2);
    ChordRest* cr3 = toChordRest(m1->findSegment(SegmentType::ChordRest, Fraction(2, 8))->element(0));
    ASSERT_TRUE(cr3);
    ChordRest* cr4 = toChordRest(m1->findSegment(SegmentType::ChordRest, Fraction(3, 8))->element(0));
    ASSERT_TRUE(cr4);

    for (ChordRest* cr : { cr1, cr2, cr3, cr4 }) {
        EXPECT_TRUE(cr->ldata()->up);
    }

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving beam tests"), [&](Transaction& tx) {
        score->select({ cr2, cr3, cr4 }, SelectType::RANGE);
        score->cmdDeleteSelection(tx);
    });
    score->setLayoutAll();
    score->doLayout();

    EXPECT_FALSE(cr1->ldata()->up);

    score->undoRedo(true, nullptr);

    toChord(cr1)->setStemDirection(DirectionV::UP);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving beam tests"), [&](Transaction& tx) {
        score->select({ cr2, cr3, cr4 }, SelectType::RANGE);
        score->cmdDeleteSelection(tx);
    });
    score->setLayoutAll();
    score->doLayout();

    EXPECT_TRUE(cr1->ldata()->up);
}

TEST_F(Engraving_BeamTests, drumKitBeam)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "drumKitBeam.mscx");
    ASSERT_TRUE(score);
    score->setLayoutAll();
    score->doLayout();
    Measure* m = score->firstMeasure();
    Chord* cr1 = toChord(m->findSegment(SegmentType::ChordRest, Fraction(0, 1))->element(0));
    ASSERT_TRUE(cr1);
    EXPECT_TRUE(cr1->up() && cr1->stemDirection() == DirectionV::UP);
    Chord* cr2 = toChord(m->findSegment(SegmentType::ChordRest, Fraction(2, 8))->element(0));
    ASSERT_TRUE(cr2);
    EXPECT_TRUE(cr2->up() && cr2->stemDirection() == DirectionV::UP);
    Chord* cr3 = toChord(m->findSegment(SegmentType::ChordRest, Fraction(3, 8))->element(0));
    ASSERT_TRUE(cr3);
    EXPECT_TRUE(cr3->up() && cr3->stemDirection() == DirectionV::UP);

    score->startCmd(TranslatableString::untranslatable("Engraving beam tests"));
    score->select({ cr1, cr2, cr3 }, SelectType::RANGE);
    Flip::flip(score->transactionManager()->currentOrDummyTransaction(), score);
    score->setLayoutAll();
    score->doLayout();
    score->endCmd();

    EXPECT_TRUE(!cr1->up() && cr1->stemDirection() == DirectionV::DOWN);
    EXPECT_TRUE(!cr2->up() && cr2->stemDirection() == DirectionV::DOWN);
    EXPECT_TRUE(!cr3->up() && cr3->stemDirection() == DirectionV::DOWN);

    score->undoRedo(true, nullptr);

    EXPECT_TRUE(cr1->up() && cr1->stemDirection() == DirectionV::UP);
    // These chords inherit their direction from the beam
    EXPECT_TRUE(cr2->up() && cr2->stemDirection() == DirectionV::AUTO);
    EXPECT_TRUE(cr3->up() && cr3->stemDirection() == DirectionV::AUTO);
}
