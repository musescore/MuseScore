/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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

#include "io/file.h"

#include "engraving/tests/utils/scorerw.h"
#include "engraving/tests/utils/scorecomp.h"

#include "engraving/dom/masterscore.h"
#include "engraving/dom/excerpt.h"

using namespace mu::engraving;

static const muse::io::path_t GUITARPRO_DIR("guitarbendimporter_data/");

namespace mu::iex::guitarpro {
extern Err importGTP(MasterScore*, muse::io::IODevice* io, const muse::modularity::ContextPtr& iocCtx, bool experimental = false);
class GuitarBendImporter_Tests : public ::testing::Test, public muse::Contextable
{
public:
    GuitarBendImporter_Tests();
    void gpReadTest(const muse::io::path_t& folderName, const char* extension);
};

GuitarBendImporter_Tests::GuitarBendImporter_Tests()
    : muse::Contextable(muse::modularity::globalCtx())
{
}

void GuitarBendImporter_Tests::gpReadTest(const muse::io::path_t& fileName, const char* extension)
{
    muse::io::path_t gpFileName = GUITARPRO_DIR + fileName + "." + extension;
    muse::io::path_t refFileName = GUITARPRO_DIR + fileName + "-" + extension + ".mscx";

    auto importFunc = [](MasterScore* score, const muse::io::path_t& path) -> Err {
        muse::io::File file(path);
        return importGTP(score, &file, muse::modularity::globalCtx(), true);
    };

    MasterScore* score = ScoreRW::readScore(gpFileName, false, importFunc);
    EXPECT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "guitarbend-" + fileName + "-" + extension + ".mscx", refFileName));

    delete score;
}

TEST_F(GuitarBendImporter_Tests, gpSlightBend) {
    gpReadTest("slight_bend", "gp");
}

TEST_F(GuitarBendImporter_Tests, gp5SlightBend) {
    gpReadTest("slight_bend", "gp5");
}

TEST_F(GuitarBendImporter_Tests, gpPrebend) {
    gpReadTest("prebend", "gp");
}

TEST_F(GuitarBendImporter_Tests, gp5Prebend) {
    gpReadTest("prebend", "gp5");
}

// TODO: primary staff is ok, in linked staff notes are mixed
TEST_F(GuitarBendImporter_Tests, DISABLED_gpTiedBendChord) {
    gpReadTest("tied_bend_chord", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpSlightBendChord) {
    gpReadTest("slight_bend_chord", "gp");
}

// TODO: primary staff is ok, in linked staff notes are mixed
TEST_F(GuitarBendImporter_Tests, DISABLED_gpPrebendChord) {
    gpReadTest("prebend_chord", "gp");
}

#ifdef SPLIT_CHORD_DURATIONS
TEST_F(GuitarBendImporter_Tests, gpBend_1) {
    gpReadTest("bend_1", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpBend_2) {
    gpReadTest("bend_2", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpBend_3) {
    gpReadTest("bend_3", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpBend_4) {
    gpReadTest("bend_4", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpBendRelease_1) {
    gpReadTest("bend+release_1", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpPrebendBend) {
    gpReadTest("prebend+bend", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpTiedBend_1) {
    gpReadTest("tied_bend_1", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpTiedBend_2) {
    gpReadTest("tied_bend_2", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpTiedPrebendBend) {
    gpReadTest("tied_prebend+bend", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpBendRelease2Notes) {
    gpReadTest("bend_release_2_notes", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpBendRelease3Notes) {
    gpReadTest("bend_release_3_notes", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpBendsCombinations) {
    gpReadTest("bends_combinations", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpTuples1Bend) {
    gpReadTest("tuples_1_bend", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpTuplesTiedBends) {
    gpReadTest("tuples_tied_bends", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDottedDurations) {
    gpReadTest("dotted_durations", "gp");
}
#else
TEST_F(GuitarBendImporter_Tests, gpSimpleBend) {
    gpReadTest("simple_bend", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpBendRelease) {
    gpReadTest("bend_release", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpPrebendBend) {
    gpReadTest("prebend_bend", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpSimpleBendChord) {
    gpReadTest("simple_bend_chord", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpBendsTied1) {
    gpReadTest("bends_tied_1", "gp");
}
TEST_F(GuitarBendImporter_Tests, gpBendsTied2) {
    gpReadTest("bends_tied_2", "gp");
}
TEST_F(GuitarBendImporter_Tests, gpBendsTied3) {
    gpReadTest("bends_tied_3", "gp");
}
TEST_F(GuitarBendImporter_Tests, gpBendHold) {
    gpReadTest("bend_hold", "gp");
}
TEST_F(GuitarBendImporter_Tests, gpBendOnTuplet) {
    gpReadTest("bend_on_tuplet", "gp");
}
TEST_F(GuitarBendImporter_Tests, gpBendOnUnequalChords) {
    gpReadTest("bend_on_unequal_chords", "gp");
}
TEST_F(GuitarBendImporter_Tests, gpGraceChordDiffBends) {
    gpReadTest("grace_chord_diff_bends", "gp");
}
TEST_F(GuitarBendImporter_Tests, gpTiedBendsReleaseOrHold) {
    gpReadTest("tied_bends_release_or_hold", "gp");
}
TEST_F(GuitarBendImporter_Tests, gpBendReleaseGraceAfter) {
    gpReadTest("bends_release_grace_after", "gp");
}
TEST_F(GuitarBendImporter_Tests, gpPrebendReleaseBend) {
    gpReadTest("prebend_release_bend", "gp");
}
TEST_F(GuitarBendImporter_Tests, gpSlightBendTied) {
    gpReadTest("slight_bend_tied", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpSlightBendHold) {
    gpReadTest("slight_bend_hold", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpTiedBendTieBack) {
    gpReadTest("tied_bend_tieback", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpTiedChordSlightBend) {
    gpReadTest("tied_chord_slight_bend", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpBendChordTied) {
    gpReadTest("bend_chord_tied", "gp");
}
#endif

TEST_F(GuitarBendImporter_Tests, gpSimpleDive) {
    gpReadTest("simple_dive", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpxSimpleDive) {
    gpReadTest("simple_dive", "gpx");
}

TEST_F(GuitarBendImporter_Tests, gpDiveDownUp) {
    gpReadTest("dive_down_up", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveChord) {
    gpReadTest("dive_chord", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveHarmonic) {
    gpReadTest("dive_harmonic", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveWithPrebend) {
    gpReadTest("dive_with_prebend", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDivesMulti) {
    gpReadTest("dives_multi", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpPredive) {
    gpReadTest("predive", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpPrediveDive) {
    gpReadTest("predive_dive", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpPrediveRelease) {
    gpReadTest("predive_release", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpPrediveNonNeutral) {
    gpReadTest("predive_non_neutral", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpSimpleDiveTied) {
    gpReadTest("simple_dive_tied", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveHold) {
    gpReadTest("dive_hold", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveAcrossMeasure) {
    gpReadTest("dive_across_measure", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveContinuedWhammy) {
    gpReadTest("dive_continued_whammy", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveTwoBeats) {
    gpReadTest("dive_two_beats", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveTwoBeats2) {
    gpReadTest("dive_two_beats_2", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveWithRest) {
    gpReadTest("dive_with_rest", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveWithRestMultiTrack) {
    gpReadTest("dive_with_rest_2", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveDipMultiple) {
    gpReadTest("dive_dip_multiple", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveHarmonicSolo) {
    gpReadTest("dive_harmonic_solo", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpPrediveDiveSameSign) {
    gpReadTest("predive_dive_same_sign", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveChordReturn) {
    gpReadTest("dive_chord_return", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveTiedReturn) {
    gpReadTest("dive_tied_return", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveTiedPrediveReturn) {
    gpReadTest("dive_tied_predive_return", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveReturnDifferentFret) {
    gpReadTest("dive_return_different_fret", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveReturnTied) {
    gpReadTest("dive_return_tied", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveReturnTiedDip) {
    gpReadTest("dive_return_tied_dip", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveReturnTiedDipChain) {
    gpReadTest("dive_return_tied_dip_chain", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveTiedDip) {
    gpReadTest("dive_tied_dip", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveDipTiedContinuation) {
    gpReadTest("dive_dip_tied_continuation", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveReturnNeutralPitch) {
    gpReadTest("dive_return_neutral_pitch", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveGlissando) {
    gpReadTest("dive_glissando", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveReturnUpGlissando) {
    gpReadTest("dive_return_up_glissando", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveBend) {
    gpReadTest("dive_bend", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveCrossZeroUp) {
    gpReadTest("dive_cross_zero_up", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpDiveArtificialHarmonic) {
    gpReadTest("dive_artificial_harmonic", "gp");
}

TEST_F(GuitarBendImporter_Tests, gpPrediveWithGrace) {
    gpReadTest("predive_with_grace", "gp");
}
}
