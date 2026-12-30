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
#include "engraving/editing/splitstaff.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t SPLITSTAFF_DATA_DIR("splitstaff_data/");

class Engraving_SplitStaffTests : public ::testing::Test
{
public:
    void splitstaff(const muse::io::path_t& filename, int staffIdx);
};

void Engraving_SplitStaffTests::splitstaff(const muse::io::path_t& filename, int staffIdx)
{
    MasterScore* score = ScoreRW::readScore(SPLITSTAFF_DATA_DIR + filename + ".mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving split staff tests"), [&](Transaction& tx) {
        SplitStaff::splitStaff(tx, score, staffIdx, 60);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, filename + ".mscx",
                                            SPLITSTAFF_DATA_DIR + filename + "-ref.mscx"));
    delete score;
}

TEST_F(Engraving_SplitStaffTests, splitstaff01)
{
    splitstaff("splitstaff01", 0); //single notes
}

TEST_F(Engraving_SplitStaffTests, splitstaff02)
{
    splitstaff("splitstaff02", 0); //chord
}

TEST_F(Engraving_SplitStaffTests, splitstaff03)
{
    splitstaff("splitstaff03", 1); //non-top staff
}

TEST_F(Engraving_SplitStaffTests, splitstaff04)
{
    splitstaff("splitstaff04", 0); //slur up
}

TEST_F(Engraving_SplitStaffTests, splitstaff05)
{
    splitstaff("splitstaff05", 0); //slur down
}

TEST_F(Engraving_SplitStaffTests, splitstaff06)
{
    splitstaff("splitstaff06", 0); //tuplet
}
