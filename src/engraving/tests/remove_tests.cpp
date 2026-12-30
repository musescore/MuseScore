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

#include "global/containers.h"

#include "engraving/dom/bracket.h"
#include "engraving/dom/bracketitem.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/parenthesis.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/system.h"

#include "utils/scorerw.h"

#include "log.h"

using namespace mu::engraving;

static const muse::io::path_t REMOVE_DATA_DIR("remove_data/");

class Engraving_RemoveTests : public ::testing::Test
{
};

static bool staffHasElements(Score* score, staff_idx_t staffIdx)
{
    for (auto i = score->spannerMap().cbegin(); i != score->spannerMap().cend(); ++i) {
        Spanner* s = i->second;
        if (s->staffIdx() == staffIdx) {
            LOGD() << s->typeName() << " is in staff " << staffIdx;
            return true;
        }
    }
    for (Spanner* s : score->unmanagedSpanners()) {
        if (s->staffIdx() == staffIdx) {
            LOGD() << s->typeName() << " is in staff " << staffIdx;
            return true;
        }
    }

    bool staffHasElements = false;

    auto inStaff = [&](EngravingItem* item) {
        if (item->staffIdx() == staffIdx) {
            staffHasElements = true;
        }
    };
    score->scanElements(inStaff);

    return staffHasElements;
}

//---------------------------------------------------------
//   removeStaff
//    Checks that after a staff removal all elements
//    belonging to it are not removed in excerpts.
//---------------------------------------------------------

TEST_F(Engraving_RemoveTests, removeStaff)
{
    MasterScore* score = ScoreRW::readScore(REMOVE_DATA_DIR + "remove_staff.mscx");
    ASSERT_TRUE(score);

    // Remove the second staff and see what happens
    score->startCmd(TranslatableString::untranslatable("Engraving remove tests"));
    score->cmdRemoveStaff(1);
    score->endCmd(false, /*layoutAllParts = */ true);

    EXPECT_FALSE(staffHasElements(score, 1));
    for (Excerpt* ex : score->excerpts()) {
        Score* s = ex->excerptScore();
        EXPECT_TRUE(staffHasElements(s, 1));
    }

    delete score;
}

TEST_F(Engraving_RemoveTests, removeStaffWithCourtesyClefs)
{
    MasterScore* score = ScoreRW::readScore(REMOVE_DATA_DIR + "remove_staff_courtesy.mscx");
    ASSERT_TRUE(score);

    score->startCmd(TranslatableString::untranslatable("Engraving remove tests"));
    score->cmdRemoveStaff(0);
    score->endCmd(false, /*layoutAllParts = */ true);

    score->doLayout();

    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);
    Segment* courtesyClefSeg = m2->findSegmentR(SegmentType::ClefRepeatAnnounce, m2->ticks());
    ASSERT_TRUE(courtesyClefSeg);
    Clef* courtesyClef = toClef(courtesyClefSeg->element(0));

    ASSERT_TRUE(courtesyClef);
    const ParenthesisGroup* group = courtesyClef->elementParenthesisGroup();
    ASSERT_TRUE(group);
    ASSERT_TRUE(group->leftParen());
    ASSERT_TRUE(group->rightParen());
}

//! A bracket is only a rendering of its bracket item, so it must not outlive it:
//! otherwise the system is left holding a bracket that points at freed memory.
TEST_F(Engraving_RemoveTests, removingABracketItemRemovesItsBrackets)
{
    MasterScore* score = ScoreRW::readScore(REMOVE_DATA_DIR + "remove_staff.mscx");
    ASSERT_TRUE(score);

    System* system = nullptr;
    for (System* s : score->systems()) {
        if (!s->brackets().empty()) {
            system = s;
            break;
        }
    }
    ASSERT_TRUE(system);

    const size_t bracketsBefore = system->brackets().size();

    BracketItem* bracketItem = system->brackets().front()->bracketItem();
    ASSERT_TRUE(bracketItem);
    muse::remove(score->brackets(bracketItem->startStaffIdx()), bracketItem);
    delete bracketItem;

    EXPECT_EQ(system->brackets().size(), bracketsBefore - 1);

    delete score;
}
