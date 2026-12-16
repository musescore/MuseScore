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

#include "engraving/editing/reset.h"
#include "engraving/editing/transaction/transaction.h"

#include "types/translatablestring.h"
#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t RWUNDORESET_DATA_DIR("readwriteundoreset_data/");

class Engraving_ReadWriteUndoResetTests : public ::testing::Test
{
};

TEST_F(Engraving_ReadWriteUndoResetTests, testReadWriteResetPositions)
{
    const std::vector<muse::io::path_t> files = {
        "barlines",
        "slurs",
        "mmrestBarlineTextLinks" // see issue #296426
    };

    for (const muse::io::path_t& file : files) {
        muse::io::path_t readFile(RWUNDORESET_DATA_DIR + file + ".mscx");
        muse::io::path_t writeFile(file + "-undoreset-test.mscx");

        MasterScore* score = ScoreRW::readScore(readFile);
        ASSERT_TRUE(score);
        score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Reset all positions"), [&](Transaction& tx) {
            Reset::resetAllPositions(tx, score);
        });
        score->undoRedo(/* undo */ true, nullptr);
        EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile, readFile));

        delete score;
    }
}

//---------------------------------------------------------
//   testMMRestLinksRecreateMMRest
///   For barlines links with MM rests a separate test is
///   needed: in this test score, if creating MM rests from
///   scratch, <linked> tags in BarLines may have appeared
///   before <linkedMain> tags, so they were not able to
///   link and prevented text elements from linking as well.
///
///   See issue #296426
//---------------------------------------------------------

TEST_F(Engraving_ReadWriteUndoResetTests, testMMRestLinksRecreateMMRest)
{
    const muse::io::path_t file("mmrestBarlineTextLinks");

    muse::io::path_t readFile(RWUNDORESET_DATA_DIR + file + ".mscx");
    muse::io::path_t writeFile(file + "-recreate-mmrest-test.mscx");
    muse::io::path_t disableMMRestRefFile(RWUNDORESET_DATA_DIR + file + "-disable-mmrest-ref.mscx");
    muse::io::path_t recreateMMRestRefFile(RWUNDORESET_DATA_DIR + file + "-recreate-mmrest-ref.mscx");

    MasterScore* score = ScoreRW::readScore(readFile);
    ASSERT_TRUE(score);

    // Regenerate MM rests from scratch:
    // 1) turn MM rests off
    score->startCmd(TranslatableString::untranslatable("Read/write/undo/reset tests"));
    score->undoChangeStyleVal(Sid::createMultiMeasureRests, false);
    score->endCmd();

    // 2) save/close/reopen the score
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile, disableMMRestRefFile));
    delete score;
    score = ScoreRW::readScore(writeFile, true);
    ASSERT_TRUE(score);

    // 3) turn MM rests back on
    score->startCmd(TranslatableString::untranslatable("Read/write/undo/reset tests"));
    score->undoChangeStyleVal(Sid::createMultiMeasureRests, true);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile, recreateMMRestRefFile));

    delete score;
}
