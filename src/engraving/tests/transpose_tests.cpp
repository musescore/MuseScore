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
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transpose.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t TRANSPOSE_DATA_DIR("transpose_data/");

class Engraving_TransposeTests : public ::testing::Test
{
public:
    void undoTransposeTest(String scoreName, int interval = 4, bool undoRestoresScore = true) //! NOTE: major second by default
    {
        muse::io::path_t readFile(TRANSPOSE_DATA_DIR + scoreName + ".mscx");
        muse::io::path_t beforeFile(scoreName + "-before.mscx");
        muse::io::path_t writeFile1(scoreName + "01-test.mscx");
        muse::io::path_t reference1(TRANSPOSE_DATA_DIR + scoreName + "01-ref.mscx");
        muse::io::path_t writeFile2(scoreName + "02-test.mscx");

        MasterScore* score = ScoreRW::readScore(readFile);

        // select all
        score->cmdSelectAll();

        EXPECT_TRUE(ScoreRW::saveScore(score, beforeFile));

        // transpose up by interval
        score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving transpose tests"), [&](auto& tx) {
            Transpose::transpose(tx, score, TransposeMode::BY_INTERVAL, TransposeDirection::UP, Key::C, interval,
                                 true, true, true);
        });
        EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile1, reference1));

        // undo
        EditData ed;
        score->transactionManager()->undoRedo(true, &ed);
        if (undoRestoresScore) {
            EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile2, beforeFile, /*compareWithSavedFile*/ true));
        } else {
            // undo doesn't restore this score exactly yet
            EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile2, TRANSPOSE_DATA_DIR + scoreName + "02-ref.mscx"));
        }

        delete score;
    }

    void undoDiatonicTransposeTest(String scoreName)
    {
        muse::io::path_t readFile(TRANSPOSE_DATA_DIR + scoreName + ".mscx");
        muse::io::path_t beforeFile(scoreName + "-before.mscx");
        muse::io::path_t writeFile1(scoreName + "01-test.mscx");
        muse::io::path_t reference1(TRANSPOSE_DATA_DIR + scoreName + "01-ref.mscx");
        muse::io::path_t writeFile2(scoreName + "02-test.mscx");

        MasterScore* score = ScoreRW::readScore(readFile);
        score->doLayout();

        // select all
        score->cmdSelectAll();

        EXPECT_TRUE(ScoreRW::saveScore(score, beforeFile));

        // transpose diatonic fourth down
        score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving transpose tests"), [&](auto& tx) {
            Transpose::transpose(tx, score, TransposeMode::DIATONICALLY, TransposeDirection::DOWN, Key::C, 3,
                                 true, false, false);
        });
        EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile1, reference1));

        // undo
        EditData ed;
        score->transactionManager()->undoRedo(true, &ed);
        EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile2, beforeFile, /*compareWithSavedFile*/ true));

        delete score;
    }
};

TEST_F(Engraving_TransposeTests, undoTranspose)
{
    undoTransposeTest(u"undoTranspose", /*interval*/ 4, /*undoRestoresScore*/ false);
}

TEST_F(Engraving_TransposeTests, undoTransposeChordSymbols)
{
    undoTransposeTest(u"undoTransposeChordSymbols");
}

TEST_F(Engraving_TransposeTests, undoTransposeFretDiagramsChordSymbols)
{
    undoTransposeTest(u"undoTransposeFretDiagramsChordSymbols");
}

TEST_F(Engraving_TransposeTests, undoTransposeFretDiagrams)
{
    undoTransposeTest(u"undoTransposeFretDiagrams");
}

TEST_F(Engraving_TransposeTests, undoDiatonicTransposeChordSymbols)
{
    undoDiatonicTransposeTest(u"undoDiatonicTransposeChordSymbols");
}

TEST_F(Engraving_TransposeTests, undoDiatonicTransposeFretDiagramsChordSymbols)
{
    undoTransposeTest(u"undoDiatonicTransposeFretDiagramsChordSymbols");
}

TEST_F(Engraving_TransposeTests, undoDiatonicTransposeFretDiagrams)
{
    undoTransposeTest(u"undoDiatonicTransposeFretDiagrams");
}

TEST_F(Engraving_TransposeTests, undoDiatonicTranspose)
{
    undoDiatonicTransposeTest(u"undoDiatonicTranspose");
}

TEST_F(Engraving_TransposeTests, undoTransposeDiminishedSecond)
{
    undoTransposeTest(u"undoTransposeDiminishedSecond", /*interval*/ 2);
}
