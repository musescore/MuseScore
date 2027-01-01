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
#include <cfloat>
#include <memory>

#include "engraving/dom/articulation.h"
#include "engraving/dom/beam.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/jianpuoctavedot.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/symbol.h"
#include "engraving/dom/tremolotwochord.h"

#include "engraving/editing/editbeam.h"
#include "engraving/editing/editchord.h"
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

static void expectJianpuBeamClearance(const Chord* chord, const Articulation* articulation, PlacementV placement, double minDistance)
{
    const Beam* beam = chord->beam();
    ASSERT_TRUE(beam);
    ASSERT_FALSE(beam->beamSegments().empty());
    const double left = articulation->pagePos().x() + articulation->ldata()->bbox().left();
    const double right = articulation->pagePos().x() + articulation->ldata()->bbox().right();
    int overlappingSegments = 0;
    for (const BeamSegment* segment : beam->beamSegments()) {
        const auto& line = segment->line;
        const double x1 = line.x1() + beam->pagePos().x();
        const double x2 = line.x2() + beam->pagePos().x();
        const double lo = std::max(left, std::min(x1, x2));
        const double hi = std::min(right, std::max(x1, x2));
        if (lo > hi || x1 == x2) {
            continue;
        }
        ++overlappingSegments;
        auto yAt = [&](double x) {
            return beam->pagePos().y() + line.y1() + (line.y2() - line.y1()) * (x - x1) / (x2 - x1);
        };
        const double top = articulation->pagePos().y() + articulation->ldata()->bbox().top();
        const double bottom = articulation->pagePos().y() + articulation->ldata()->bbox().bottom();
        const double gap = placement == PlacementV::ABOVE
                           ? std::min(yAt(lo), yAt(hi)) - beam->beamWidth() * 0.5 - bottom
                           : top - std::max(yAt(lo), yAt(hi)) - beam->beamWidth() * 0.5;
        EXPECT_GE(gap + 1e-6, minDistance);
    }
    EXPECT_GT(overlappingSegments, 0);
}

TEST_F(Engraving_BeamTests, jianpuArticulationAutoPlacement)
{
    for (SymId symbol : { SymId::articStaccatoAbove, SymId::articAccentAbove, SymId::articLaissezVibrerAbove }) {
        for (DirectionV stemDirection : { DirectionV::UP, DirectionV::DOWN }) {
            for (ArticulationAnchor anchor : { ArticulationAnchor::AUTO, ArticulationAnchor::TOP, ArticulationAnchor::BOTTOM }) {
                SCOPED_TRACE(static_cast<int>(symbol));
                SCOPED_TRACE(static_cast<int>(stemDirection));
                SCOPED_TRACE(static_cast<int>(anchor));
                std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
                ASSERT_TRUE(score);
                Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
                ASSERT_TRUE(chord);
                chord->setStemDirection(stemDirection);
                Articulation* articulation = Factory::createArticulation(chord);
                articulation->setSymId(symbol);
                articulation->setAnchor(anchor);
                chord->add(articulation);
                score->setLayoutAll();
                score->doLayout();
                EXPECT_EQ(articulation->anchor(), anchor);
                EXPECT_EQ(articulation->up(), anchor != ArticulationAnchor::BOTTOM);
            }
        }
    }
}

TEST_F(Engraving_BeamTests, standardArticulationAutoPlacement)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"flatBeams.mscx"));
    ASSERT_TRUE(score);
    Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    ASSERT_TRUE(chord);
    ASSERT_FALSE(chord->onJianpuStaff());
    Articulation* articulation = Factory::createArticulation(chord);
    articulation->setSymId(SymId::articStaccatoAbove);
    chord->add(articulation);
    for (DirectionV direction : { DirectionV::UP, DirectionV::DOWN }) {
        chord->setStemDirection(direction);
        score->setLayoutAll();
        score->doLayout();
        const bool multipleVoices = chord->measure()->hasVoices(chord->staffIdx(), chord->tick(), chord->actualTicks());
        EXPECT_EQ(articulation->up(), multipleVoices ? chord->up() : !chord->up());
    }
}

TEST_F(Engraving_BeamTests, jianpuArticulationAutoPlacementMultipleVoices)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
    ASSERT_TRUE(score);
    Chord* first = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    ASSERT_TRUE(first);
    Chord* second = first->clone();
    second->setTrack(1);
    first->segment()->add(second);
    score->setLayoutAll();
    score->doLayout();
    for (track_idx_t track : { 0, 1 }) {
        Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), track);
        ASSERT_TRUE(chord);
        ASSERT_TRUE(chord->measure()->hasVoices(chord->staffIdx(), chord->tick(), chord->actualTicks()));
        Articulation* articulation = Factory::createArticulation(chord);
        articulation->setSymId(SymId::articStaccatoAbove);
        chord->add(articulation);
        score->setLayoutAll();
        score->doLayout();
        EXPECT_EQ(articulation->anchor(), ArticulationAnchor::AUTO);
        EXPECT_TRUE(articulation->up());
    }
}

TEST_F(Engraving_BeamTests, articulationDragKeepsPositionAfterLayout)
{
    for (bool jianpu : { false, true }) {
        for (SymId symbol : { SymId::articStaccatoAbove, SymId::articAccentAbove }) {
            for (ArticulationAnchor anchor : { ArticulationAnchor::TOP, ArticulationAnchor::BOTTOM }) {
                SCOPED_TRACE(jianpu);
                SCOPED_TRACE(static_cast<int>(symbol));
                SCOPED_TRACE(static_cast<int>(anchor));
                std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + (jianpu ? u"jianpuBeam.mscx" : u"flatBeams.mscx")));
                ASSERT_TRUE(score);
                Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
                ASSERT_TRUE(chord);
                Articulation* articulation = Factory::createArticulation(chord);
                articulation->setSymId(symbol);
                articulation->setAnchor(anchor);
                chord->add(articulation);
                score->setLayoutAll();
                score->doLayout();
                const PointF originalPos = articulation->pos();

                EditData ed;
                score->startCmd(TranslatableString::untranslatable("Drag articulation"));
                articulation->startDrag(ed);
                ed.evtDelta = PointF(2.0 * chord->spatium(),
                                     (anchor == ArticulationAnchor::TOP ? -2.0 : 2.0) * chord->spatium());
                articulation->drag(ed);
                const PointF draggedPos = articulation->pos();
                articulation->endDrag(ed);
                score->endCmd();
                score->doLayout();

                EXPECT_NEAR(articulation->pos().x(), draggedPos.x(), 1e-6);
                EXPECT_NEAR(articulation->pos().y(), draggedPos.y(), 1e-6);
                score->setLayoutAll();
                score->doLayout();
                EXPECT_NEAR(articulation->pos().x(), draggedPos.x(), 1e-6);
                EXPECT_NEAR(articulation->pos().y(), draggedPos.y(), 1e-6);
                score->undoRedo(true, &ed);
                score->doLayout();
                EXPECT_NEAR(articulation->pos().x(), originalPos.x(), 1e-6);
                EXPECT_NEAR(articulation->pos().y(), originalPos.y(), 1e-6);
                score->undoRedo(false, &ed);
                score->doLayout();
                EXPECT_NEAR(articulation->pos().x(), draggedPos.x(), 1e-6);
                EXPECT_NEAR(articulation->pos().y(), draggedPos.y(), 1e-6);
            }
        }
    }
}

TEST_F(Engraving_BeamTests, jianpuArticulationsClearDurationLines)
{
    for (PlacementV placement : { PlacementV::BELOW, PlacementV::ABOVE }) {
        for (SymId symbol : { SymId::articStaccatoAbove, SymId::articTenutoStaccatoAbove }) {
            for (double distance : { 0.4, 0.8 }) {
                SCOPED_TRACE(static_cast<int>(placement));
                SCOPED_TRACE(static_cast<int>(symbol));
                SCOPED_TRACE(distance);
                std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
                ASSERT_TRUE(score);
                Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
                ASSERT_TRUE(chord);
                chord->setDurationType(TDuration(DurationType::V_16TH));
                if (placement == PlacementV::ABOVE) {
                    ChordRest* next = Navigation::nextChordRest(chord);
                    ASSERT_TRUE(next && next->isChord());
                    toChord(next)->upNote()->setPitch(84);
                }
                score->style().set(Sid::jianpuDiminutionBeamPlacement, placement);
                score->style().set(Sid::articulationMinDistance, Spatium(distance));
                Articulation* articulation = Factory::createArticulation(chord);
                articulation->setSymId(symbol);
                articulation->setAnchor(placement == PlacementV::ABOVE ? ArticulationAnchor::TOP : ArticulationAnchor::BOTTOM);
                chord->add(articulation);
                score->setLayoutAll();
                score->doLayout();

                const double minDistance = score->style().styleAbsolute(Sid::articulationMinDistance) * chord->mag();
                expectJianpuBeamClearance(chord, articulation, placement, minDistance);
            }
        }
    }
}

TEST_F(Engraving_BeamTests, jianpuArticulationsClearBeamRaisedByRest)
{
    for (SymId symbol : { SymId::articStaccatoAbove, SymId::articAccentAbove }) {
        SCOPED_TRACE(static_cast<int>(symbol));
        std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
        ASSERT_TRUE(score);
        ChordRest* previous = score->firstMeasure()->firstChordRest(0);
        ASSERT_TRUE(previous);
        ChordRest* rest = Navigation::nextChordRest(previous);
        while (rest && !rest->isRest()) {
            previous = rest;
            rest = Navigation::nextChordRest(rest);
        }
        ASSERT_TRUE(rest);
        ASSERT_TRUE(previous->isChord());
        Chord* chord = toChord(previous);
        chord->upNote()->setPitch(60);
        rest->setDurationType(TDuration(DurationType::V_32ND));
        score->style().set(Sid::jianpuDiminutionBeamPlacement, PlacementV::ABOVE);
        Articulation* articulation = Factory::createArticulation(chord);
        articulation->setSymId(symbol);
        chord->add(articulation);
        score->setLayoutAll();
        score->doLayout();

        ASSERT_TRUE(chord->beam());
        ASSERT_EQ(chord->beam(), rest->beam());
        ASSERT_TRUE(articulation->up());
        expectJianpuBeamClearance(chord, articulation, PlacementV::ABOVE,
                                  score->style().styleAbsolute(Sid::articulationMinDistance) * chord->mag());
    }
}

TEST_F(Engraving_BeamTests, jianpuSmallChordArticulationClearsBeam)
{
    for (PlacementV placement : { PlacementV::ABOVE, PlacementV::BELOW }) {
        for (bool smallFirst : { false, true }) {
            SCOPED_TRACE(static_cast<int>(placement));
            SCOPED_TRACE(smallFirst);
            std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
            ASSERT_TRUE(score);
            Chord* first = score->firstMeasure()->findChord(Fraction(0, 1), 0);
            ASSERT_TRUE(first);
            ChordRest* next = Navigation::nextChordRest(first);
            ASSERT_TRUE(next && next->isChord());
            Chord* second = toChord(next);
            (smallFirst ? first : second)->setSmall(true);
            second->setDurationType(TDuration(DurationType::V_32ND));
            score->style().set(Sid::jianpuDiminutionBeamPlacement, placement);
            Articulation* articulation = Factory::createArticulation(second);
            articulation->setSymId(SymId::articStaccatoAbove);
            articulation->setAnchor(placement == PlacementV::ABOVE ? ArticulationAnchor::TOP : ArticulationAnchor::BOTTOM);
            second->add(articulation);
            score->setLayoutAll();
            score->doLayout();

            ASSERT_TRUE(first->beam());
            ASSERT_EQ(first->beam(), second->beam());
            ASSERT_NE(first->mag(), second->mag());
            expectJianpuBeamClearance(second, articulation, placement,
                                      score->style().styleAbsolute(Sid::articulationMinDistance));
        }
    }
}

TEST_F(Engraving_BeamTests, jianpuGraceArticulationClearsDurationLines)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
    ASSERT_TRUE(score);
    Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    ASSERT_TRUE(chord);
    score->setGraceNote(chord, chord->upNote()->pitch(), NoteType::APPOGGIATURA, Constants::DIVISION / 4);
    ASSERT_EQ(chord->graceNotes().size(), 1);
    Chord* grace = chord->graceNotes().front();
    grace->upNote()->setPitch(36);
    Articulation* articulation = Factory::createArticulation(grace);
    articulation->setSymId(SymId::articStaccatoAbove);
    articulation->setAnchor(ArticulationAnchor::BOTTOM);
    grace->add(articulation);
    score->setLayoutAll();
    score->doLayout();
    expectJianpuBeamClearance(grace, articulation, PlacementV::BELOW,
                              score->style().styleAbsolute(Sid::articulationMinDistance) * grace->mag());
    ASSERT_EQ(grace->upNote()->jianpuOctaveDots().size(), 2);
    for (const JianpuOctaveDot* dot : grace->upNote()->jianpuOctaveDots()) {
        const double gap = articulation->pagePos().y() + articulation->ldata()->bbox().top()
                           - dot->pagePos().y() - dot->ldata()->radius;
        EXPECT_GE(gap + 1e-6, score->style().styleAbsolute(Sid::articulationMinDistance) * grace->mag());
    }
}

TEST_F(Engraving_BeamTests, jianpuStandaloneArticulationsClearDurationLines)
{
    struct TestCase {
        SymId symbol;
        DurationType duration;
        int chordIndex;
        bool isolated;
    };
    const TestCase cases[] = {
        { SymId::articStaccatoAbove, DurationType::V_EIGHTH, 0, false },
        { SymId::articStaccatoAbove, DurationType::V_16TH, 1, true },
        { SymId::articStaccatoAbove, DurationType::V_32ND, 1, false },
        { SymId::articTenutoAbove, DurationType::V_EIGHTH, 1, true },
        { SymId::articTenutoAbove, DurationType::V_16TH, 0, false },
        { SymId::articTenutoAbove, DurationType::V_32ND, 0, true },
    };
    for (const TestCase& test : cases) {
        SCOPED_TRACE(static_cast<int>(test.symbol));
        SCOPED_TRACE(static_cast<int>(test.duration));
        SCOPED_TRACE(test.chordIndex);
        SCOPED_TRACE(test.isolated);
        std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
        ASSERT_TRUE(score);
        Chord* first = score->firstMeasure()->findChord(Fraction(0, 1), 0);
        ASSERT_TRUE(first);
        ChordRest* cr = test.chordIndex == 0 ? first : Navigation::nextChordRest(first);
        ASSERT_TRUE(cr && cr->isChord());
        Chord* chord = toChord(cr);
        chord->setDurationType(TDuration(test.duration));
        score->style().set(Sid::jianpuDiminutionBeamPlacement, PlacementV::ABOVE);
        if (test.isolated) {
            chord->setBeamMode(BeamMode::BEGIN);
            ChordRest* next = Navigation::nextChordRest(chord);
            ASSERT_TRUE(next);
            next->setBeamMode(BeamMode::BEGIN);
        }
        score->setLayoutAll();
        score->doLayout();
        if (test.isolated) {
            ASSERT_TRUE(chord->beam());
            ASSERT_EQ(chord->beam()->elements().size(), 1);
        }

        Articulation* articulation = Factory::createArticulation(chord);
        articulation->setSymId(test.symbol);
        score->startCmd(TranslatableString::untranslatable("Add articulation"));
        ASSERT_TRUE(EditChord::toggleArticulation(score.get(), chord, articulation));
        score->endCmd();
        score->doLayout();
        ASSERT_EQ(articulation->anchor(), ArticulationAnchor::AUTO);
        ASSERT_TRUE(articulation->up());
        expectJianpuBeamClearance(chord, articulation, PlacementV::ABOVE,
                                  score->style().styleAbsolute(Sid::articulationMinDistance) * chord->mag());
    }
}

TEST_F(Engraving_BeamTests, jianpuArticulationsClearOctaveDots)
{
    struct TestCase {
        bool above;
        int dotCount;
        DurationType duration;
        SymId symbol;
    };
    const TestCase cases[] = {
        { false, 1, DurationType::V_EIGHTH, SymId::articStaccatoAbove },
        { false, 2, DurationType::V_EIGHTH, SymId::articTenutoAbove },
        { false, 1, DurationType::V_QUARTER, SymId::articTenutoStaccatoAbove },
        { false, 2, DurationType::V_QUARTER, SymId::articStaccatoAbove },
        { true, 1, DurationType::V_EIGHTH, SymId::articTenutoAbove },
        { true, 2, DurationType::V_EIGHTH, SymId::articTenutoStaccatoAbove },
        { true, 1, DurationType::V_QUARTER, SymId::articStaccatoAbove },
        { true, 2, DurationType::V_QUARTER, SymId::articTenutoAbove },
    };
    for (const TestCase& test : cases) {
        SCOPED_TRACE(test.above);
        SCOPED_TRACE(test.dotCount);
        SCOPED_TRACE(static_cast<int>(test.duration));
        SCOPED_TRACE(static_cast<int>(test.symbol));
        std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
        ASSERT_TRUE(score);
        Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
        ASSERT_TRUE(chord);
        chord->setDurationType(TDuration(test.duration));
        chord->upNote()->setPitch(60 + (test.above ? 12 : -12) * test.dotCount);
        Articulation* articulation = Factory::createArticulation(chord);
        articulation->setSymId(test.symbol);
        if (test.above) {
            articulation->setAnchor(ArticulationAnchor::TOP);
            score->style().set(Sid::jianpuDiminutionBeamPlacement, PlacementV::ABOVE);
        } else {
            articulation->setAnchor(ArticulationAnchor::BOTTOM);
        }
        chord->add(articulation);
        score->setLayoutAll();
        score->doLayout();
        ASSERT_EQ(articulation->up(), test.above);

        const auto& dots = chord->upNote()->jianpuOctaveDots();
        ASSERT_EQ(dots.size(), test.dotCount);
        const double minDistance = score->style().styleAbsolute(Sid::articulationMinDistance) * chord->mag();
        for (const JianpuOctaveDot* dot : dots) {
            ASSERT_EQ(dot->ldata()->above, test.above);
            const double artEdge = articulation->pagePos().y()
                                   + (test.above ? articulation->ldata()->bbox().bottom() : articulation->ldata()->bbox().top());
            const double dotEdge = dot->pagePos().y() + (test.above ? -dot->ldata()->radius : dot->ldata()->radius);
            const double gap = test.above ? dotEdge - artEdge : artEdge - dotEdge;
            EXPECT_GE(gap + 1e-6, minDistance);
        }
        if (test.duration == DurationType::V_EIGHTH) {
            expectJianpuBeamClearance(chord, articulation, test.above ? PlacementV::ABOVE : PlacementV::BELOW, minDistance);
        }
    }
}

TEST_F(Engraving_BeamTests, jianpuChordBoundaryTracksOctaveDots)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
    ASSERT_TRUE(score);
    Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    ASSERT_TRUE(chord);
    Note* note = chord->upNote();
    Articulation* articulation = Factory::createArticulation(chord);
    articulation->setSymId(SymId::articTenutoAbove);
    articulation->setAnchor(ArticulationAnchor::BOTTOM);
    chord->add(articulation);
    double noDotsY = 0.0;
    bool savedNoDotsY = false;

    for (int pitch : { 36, 60, 84, 48, 60 }) {
        SCOPED_TRACE(pitch);
        note->setPitch(pitch);
        score->doLayout();
        const auto& dots = note->jianpuOctaveDots();
        ASSERT_EQ(dots.size(), static_cast<size_t>(std::abs(pitch - 60) / 12));
        const auto& bbox = chord->ldata()->bbox();
        for (const JianpuOctaveDot* dot : dots) {
            const double top = note->pos().y() + dot->pos().y() - dot->ldata()->radius;
            const double bottom = note->pos().y() + dot->pos().y() + dot->ldata()->radius;
            EXPECT_LE(bbox.top(), top + 1e-6);
            EXPECT_GE(bbox.bottom() + 1e-6, bottom);
            if (!dot->ldata()->above) {
                const double artTop = articulation->pos().y() + articulation->ldata()->bbox().top();
                EXPECT_GE(artTop - bottom + 1e-6,
                          score->style().styleAbsolute(Sid::articulationMinDistance) * chord->mag());
            }
        }
        if (dots.empty()) {
            EXPECT_NEAR(bbox.top(), note->pos().y() + note->ldata()->bbox().top(), 1e-6);
            EXPECT_NEAR(bbox.bottom(), note->pos().y() + note->ldata()->bbox().bottom(), 1e-6);
            if (!savedNoDotsY) {
                noDotsY = articulation->y();
                savedNoDotsY = true;
            } else {
                EXPECT_NEAR(articulation->y(), noDotsY, 1e-6);
            }
        }
    }
}

TEST_F(Engraving_BeamTests, jianpuArticulationIgnoresDistantNoteSymbol)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
    ASSERT_TRUE(score);
    Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    ASSERT_TRUE(chord);
    Articulation* articulation = Factory::createArticulation(chord);
    articulation->setSymId(SymId::articStaccatoAbove);
    articulation->setAnchor(ArticulationAnchor::BOTTOM);
    chord->add(articulation);
    score->setLayoutAll();
    score->doLayout();
    ASSERT_FALSE(articulation->up());
    const double originalY = articulation->y();

    Symbol* symbol = Factory::createSymbol(chord->upNote());
    symbol->setSym(SymId::articTenutoAbove);
    symbol->setOffset(8.0 * chord->spatium(), 8.0 * chord->spatium());
    chord->upNote()->add(symbol);
    score->setLayoutAll();
    score->doLayout();
    EXPECT_GT(chord->ldata()->bbox().bottom(), 5.0 * chord->spatium());
    EXPECT_NEAR(articulation->y(), originalY, 1e-6);
}

TEST_F(Engraving_BeamTests, jianpuArticulationClearsStackedNotes)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
    ASSERT_TRUE(score);
    Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    ASSERT_TRUE(chord);
    Note* lower = Factory::createNote(chord);
    lower->setPitch(36);
    lower->setTpcFromPitch();
    chord->add(lower);
    Articulation* articulation = Factory::createArticulation(chord);
    articulation->setSymId(SymId::articStaccatoAbove);
    articulation->setAnchor(ArticulationAnchor::BOTTOM);
    chord->add(articulation);
    score->setLayoutAll();
    score->doLayout();

    ASSERT_EQ(lower->jianpuOctaveDots().size(), 2);
    const double minDistance = score->style().styleAbsolute(Sid::articulationMinDistance) * chord->mag();
    const double artTop = articulation->pagePos().y() + articulation->ldata()->bbox().top();
    for (const JianpuOctaveDot* dot : lower->jianpuOctaveDots()) {
        EXPECT_GE(artTop - dot->pagePos().y() - dot->ldata()->radius + 1e-6, minDistance);
    }
    expectJianpuBeamClearance(chord, articulation, PlacementV::BELOW, minDistance);
}

TEST_F(Engraving_BeamTests, jianpuLoureSplitArticulationsClearDurationLines)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
    ASSERT_TRUE(score);
    Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    ASSERT_TRUE(chord);
    chord->setDurationType(TDuration(DurationType::V_16TH));
    chord->upNote()->setPitch(36);
    std::unique_ptr<Articulation> loure(Factory::createArticulation(chord));
    loure->setSymId(SymId::articTenutoStaccatoAbove);
    score->startCmd(TranslatableString::untranslatable("Add loure"));
    ASSERT_TRUE(EditChord::toggleArticulation(score.get(), chord, loure.get()));
    score->endCmd();
    ASSERT_EQ(chord->articulations().size(), 2);
    for (Articulation* articulation : chord->articulations()) {
        articulation->setAnchor(ArticulationAnchor::BOTTOM);
    }

    for (int pass = 0; pass < 2; ++pass) {
        score->setLayoutAll();
        score->doLayout();
        const Beam* beam = chord->beam();
        ASSERT_TRUE(beam);
        ASSERT_GE(beam->beamSegments().size(), 2);
        const double minDistance = score->style().styleAbsolute(Sid::articulationMinDistance) * chord->mag();
        double beamBottom = -DBL_MAX;
        for (const BeamSegment* segment : beam->beamSegments()) {
            beamBottom = std::max(beamBottom, beam->pagePos().y() + segment->line.y1() + beam->beamWidth() * 0.5);
        }
        Articulation* staccato = chord->articulations()[0];
        Articulation* tenuto = chord->articulations()[1];
        ASSERT_TRUE(staccato->isStaccato());
        ASSERT_TRUE(tenuto->isTenuto());
        ASSERT_FALSE(staccato->up());
        ASSERT_FALSE(tenuto->up());
        const double staccatoTop = staccato->pagePos().y() + staccato->ldata()->bbox().top();
        const double staccatoBottom = staccato->pagePos().y() + staccato->ldata()->bbox().bottom();
        const double tenutoTop = tenuto->pagePos().y() + tenuto->ldata()->bbox().top();
        EXPECT_GE(staccatoTop - beamBottom + 1e-6, minDistance);
        ASSERT_EQ(chord->upNote()->jianpuOctaveDots().size(), 2);
        for (const JianpuOctaveDot* dot : chord->upNote()->jianpuOctaveDots()) {
            EXPECT_GE(staccatoTop - dot->pagePos().y() - dot->ldata()->radius + 1e-6, minDistance);
        }
        EXPECT_GE(tenutoTop - staccatoBottom + 1e-6, minDistance);
    }
}

TEST_F(Engraving_BeamTests, jianpuSplitArticulationsDragIndependently)
{
    for (ArticulationAnchor anchor : { ArticulationAnchor::TOP, ArticulationAnchor::BOTTOM }) {
        SCOPED_TRACE(static_cast<int>(anchor));
        std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
        ASSERT_TRUE(score);
        Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
        ASSERT_TRUE(chord);
        std::unique_ptr<Articulation> loure(Factory::createArticulation(chord));
        loure->setSymId(SymId::articTenutoStaccatoAbove);
        score->startCmd(TranslatableString::untranslatable("Add loure"));
        ASSERT_TRUE(EditChord::toggleArticulation(score.get(), chord, loure.get()));
        score->endCmd();
        ASSERT_EQ(chord->articulations().size(), 2);
        Articulation* first = chord->articulations()[0];
        Articulation* second = chord->articulations()[1];
        ASSERT_TRUE(first->isStaccato());
        ASSERT_TRUE(second->isTenuto());
        first->setAnchor(anchor);
        second->setAnchor(anchor);
        score->setLayoutAll();
        score->doLayout();

        const bool above = anchor == ArticulationAnchor::TOP;
        const double minDistance = score->style().styleAbsolute(Sid::articulationMinDistance) * chord->mag();
        const double gap = above ? first->y() + first->ldata()->bbox().top() - second->y() - second->ldata()->bbox().bottom()
                           : second->y() + second->ldata()->bbox().top() - first->y() - first->ldata()->bbox().bottom();
        EXPECT_GE(gap + 1e-6, minDistance);
        const double firstY = first->y();
        const double secondY = second->y();
        const double delta = (above ? -2.0 : 2.0) * chord->spatium();

        auto drag = [&](Articulation* articulation) {
            EditData ed;
            score->startCmd(TranslatableString::untranslatable("Drag articulation"));
            articulation->startDrag(ed);
            ed.evtDelta = PointF(0.0, delta);
            articulation->drag(ed);
            articulation->endDrag(ed);
            score->endCmd();
            score->doLayout();
        };
        drag(first);
        EXPECT_NEAR(first->y(), firstY + delta, 1e-6);
        EXPECT_NEAR(second->y(), secondY, 1e-6);
        drag(second);
        EXPECT_NEAR(first->y(), firstY + delta, 1e-6);
        EXPECT_NEAR(second->y(), secondY + delta, 1e-6);
        score->setLayoutAll();
        score->doLayout();
        EXPECT_NEAR(first->y(), firstY + delta, 1e-6);
        EXPECT_NEAR(second->y(), secondY + delta, 1e-6);
    }
}

TEST_F(Engraving_BeamTests, jianpuTenutoAndStaccatissimoDragIndependently)
{
    for (ArticulationAnchor anchor : { ArticulationAnchor::AUTO, ArticulationAnchor::TOP, ArticulationAnchor::BOTTOM }) {
        SCOPED_TRACE(static_cast<int>(anchor));
        std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + u"jianpuBeam.mscx"));
        ASSERT_TRUE(score);
        Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
        ASSERT_TRUE(chord);
        for (SymId symbol : { SymId::articTenutoAbove, SymId::articStaccatissimoAbove }) {
            std::unique_ptr<Articulation> articulation(Factory::createArticulation(chord));
            articulation->setSymId(symbol);
            score->startCmd(TranslatableString::untranslatable("Add articulation"));
            ASSERT_TRUE(EditChord::toggleArticulation(score.get(), chord, articulation.get()));
            articulation.release();
            score->endCmd();
        }
        ASSERT_EQ(chord->articulations().size(), 2);
        Articulation* first = chord->articulations()[0];
        Articulation* second = chord->articulations()[1];
        ASSERT_TRUE(first->isTenuto());
        ASSERT_TRUE(first->layoutCloseToNote());
        ASSERT_FALSE(second->layoutCloseToNote());
        first->setAnchor(anchor);
        second->setAnchor(anchor);
        score->setLayoutAll();
        score->doLayout();

        auto drag = [&](Articulation* articulation, double delta) {
            EditData ed;
            score->startCmd(TranslatableString::untranslatable("Drag articulation"));
            articulation->startDrag(ed);
            ed.evtDelta = PointF(0.0, delta * chord->spatium());
            articulation->drag(ed);
            articulation->endDrag(ed);
            score->endCmd();
            score->doLayout();
        };
        const double firstY = first->y();
        const double secondY = second->y();
        drag(first, -2.0);
        EXPECT_NEAR(first->y(), firstY - 2.0 * chord->spatium(), 1e-6);
        EXPECT_NEAR(second->y(), secondY, 1e-6);
        drag(second, -2.0);
        EXPECT_NEAR(first->y(), firstY - 2.0 * chord->spatium(), 1e-6);
        EXPECT_NEAR(second->y(), secondY - 2.0 * chord->spatium(), 1e-6);
        drag(first, 4.0);
        EXPECT_NEAR(first->y(), firstY + 2.0 * chord->spatium(), 1e-6);
        EXPECT_NEAR(second->y(), secondY - 2.0 * chord->spatium(), 1e-6);
        drag(first, 1.0);
        EXPECT_NEAR(first->y(), firstY + 3.0 * chord->spatium(), 1e-6);
        EXPECT_NEAR(second->y(), secondY - 2.0 * chord->spatium(), 1e-6);
        score->setLayoutAll();
        score->doLayout();
        EXPECT_NEAR(first->y(), firstY + 3.0 * chord->spatium(), 1e-6);
        EXPECT_NEAR(second->y(), secondY - 2.0 * chord->spatium(), 1e-6);
    }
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
