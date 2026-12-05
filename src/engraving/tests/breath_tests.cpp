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

#include "engraving/dom/breath.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t BREATH_DATA_DIR("breath_data/");

class Engraving_BreathTests : public ::testing::Test
{
};

TEST_F(Engraving_BreathTests, breath)
{
    muse::io::path_t readFile(BREATH_DATA_DIR + "breath.mscx");
    muse::io::path_t beforeFile("breath-before.mscx");
    muse::io::path_t writeFile1("breath01-test.mscx");
    muse::io::path_t reference1(BREATH_DATA_DIR + "breath01-ref.mscx");
    muse::io::path_t writeFile2("breath02-test.mscx");

    MasterScore* score = ScoreRW::readScore(readFile);
    ASSERT_TRUE(score);

    score->doLayout();

    EXPECT_TRUE(ScoreRW::saveScore(score, beforeFile));

    // do
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving breath tests"), [&](Transaction& tx) {
        score->cmdSelectAll();
        for (EngravingItem* e : score->selection().elements()) {
            EditData dd(0);
            Breath* b = Factory::createBreath(score->dummy());
            b->setSymId(SymId::breathMarkComma);
            dd.dropElement = b;
            if (e->acceptDrop(dd)) {
                e->drop(tx, dd);
            }
        }
    });
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile1, reference1));

    // undo
    score->undoStack()->undo(0);
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile2, beforeFile, /*compareWithSavedFile*/ true));

    delete score;
}
