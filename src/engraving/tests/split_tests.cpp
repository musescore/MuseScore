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

#include "engraving/dom/chordrest.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/slur.h"
#include "engraving/editing/splitjoinmeasure.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t SPLIT_DATA_DIR("split_data/");

class Engraving_SplitTests : public ::testing::Test
{
public:
    void split(const char* file, const char* reference, int index = 2);
};

void Engraving_SplitTests::split(const char* f1, const char* ref, int index)
{
    MasterScore* score = ScoreRW::readScore(SPLIT_DATA_DIR + String::fromUtf8(f1));
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    Segment* s = m->first(SegmentType::ChordRest);
    for (int i = 0; i < index; ++i) {
        s = s->next1(SegmentType::ChordRest);
    }

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving split tests"), [&](auto& tx) {
        SplitJoinMeasure::splitMeasure(tx, score, s->tick());
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, String::fromUtf8(f1), SPLIT_DATA_DIR + String::fromUtf8(ref)));
    delete score;
}

TEST_F(Engraving_SplitTests, split01)
{
    split("split01.mscx", "split01-ref.mscx");
}

TEST_F(Engraving_SplitTests, split02)
{
    split("split02.mscx", "split02-ref.mscx");
}

TEST_F(Engraving_SplitTests, split03)
{
    split("split03.mscx", "split03-ref.mscx");
}

TEST_F(Engraving_SplitTests, split04)
{
    split("split04.mscx", "split04-ref.mscx");
}

TEST_F(Engraving_SplitTests, split05)
{
    split("split05.mscx", "split05-ref.mscx");
}

TEST_F(Engraving_SplitTests, split06)
{
    split("split06.mscx", "split06-ref.mscx", 6);
}

TEST_F(Engraving_SplitTests, split07)
{
    split("split07.mscx", "split07-ref.mscx");
}

TEST_F(Engraving_SplitTests, split08)
{
    split("split08.mscx", "split08-ref.mscx");
}

TEST_F(Engraving_SplitTests, split183846)
{
    split("split183846-irregular-qn-qn-wn.mscx",          "split183846-irregular-qn-qn-wn-ref.mscx", 1);
    split("split183846-irregular-wn-wn.mscx",             "split183846-irregular-wn-wn-ref.mscx", 1);
    split("split183846-irregular-wn-wr-wn-hr-qr.mscx",    "split183846-irregular-wn-wr-wn-hr-qr-ref.mscx", 2);
    split("split183846-irregular-wr-wn-wr-hn-qn.mscx",    "split183846-irregular-wr-wn-wr-hn-qn-ref.mscx", 3);
    split("split183846-irregular-hn-hn-qn-qn-hn-hn.mscx", "split183846-irregular-hn-hn-qn-qn-hn-hn-ref.mscx", 5);
    split("split183846-irregular-verylong.mscx",          "split183846-irregular-verylong-ref.mscx", 7);
}

TEST_F(Engraving_SplitTests, split184061)
{
    split("split184061-no-tie.mscx", "split184061-no-tie-ref.mscx", 3);       // splitting on 11/16th the way though measure, but voice 2 has whole note which can't be divided into two durations
    split("split184061-keep-tie.mscx", "split184061-keep-tie-ref.mscx", 3);     // same, but this split-up whole note has a tie to the next measure...
    split("split184061-keep-tie-before-break-voice-4.mscx", "split184061-keep-tie-before-break-voice-4-ref.mscx",
          2);                                                                                                             // splitting 1/64th after middle of measure...voice 4 already has a tie that need to be preserved after splitting, and voice 2 has whole note that must be split up with triple-dotted
    split("split184061-other-inst-only-one-tie.mscx", "split184061-other-inst-only-one-tie-ref.mscx", 2);     // only the one tied note of the chord in the flute should still be tied over
}

TEST_F(Engraving_SplitTests, split295207)
{
    split("split295207.mscx", "split295207-ref.mscx", 5);
}

TEST_F(Engraving_SplitTests, splitTieAtStart) {
    // Test splitting a measure when there is a tie ending on the first chord on the split range
    MasterScore* score = ScoreRW::readScore(SPLIT_DATA_DIR + "splitTieAtStart.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);

    Segment* s1 = m1->last(SegmentType::ChordRest);
    ChordRest* cr1 = toChordRest(s1->element(0));
    ASSERT_TRUE(cr1);
    ASSERT_TRUE(cr1->isChord());
    Chord* c1 = toChord(cr1);
    Note* n1 = c1->upNote();
    ASSERT_TRUE(n1);

    auto checkTie = [&]() -> Tie* {
        Tie* t = n1->tieFor();
        if (!t) {
            ADD_FAILURE() << "t is null";
            return nullptr;
        }

        Note* n2 = t->endNote();
        if (!n2) {
            ADD_FAILURE() << "n2 is null";
            return nullptr;
        }
        EXPECT_EQ(n2->tick(), Fraction(1, 1));
        EXPECT_EQ(n2->chord()->measure(), m1->nextMeasure());

        return t;
    };

    Tie* tie1 = checkTie();
    ASSERT_TRUE(tie1);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving split tests"), [&](auto& tx) {
        SplitJoinMeasure::splitMeasure(tx, score, Fraction(3, 2));
    });

    Tie* tie2 = checkTie();
    ASSERT_TRUE(tie2);
    EXPECT_NE(tie2, tie1);

    score->undoRedo(true, nullptr);

    Tie* tie3 = checkTie();
    ASSERT_TRUE(tie3);
    EXPECT_EQ(tie3, tie1);

    delete score;
}

TEST_F(Engraving_SplitTests, splitSlurStartingInMeasure) {
    // Splitting a measure in which a slur starts must replace that slur, not duplicate it,
    // and leave it anchored in the new measures rather than the removed one
    MasterScore* score = ScoreRW::readScore(SPLIT_DATA_DIR + "split295207.mscx");
    ASSERT_TRUE(score);

    auto slurs = [&]() {
        std::vector<Slur*> result;
        for (const auto& [tick, spanner] : score->spanner()) {
            if (spanner->isSlur()) {
                result.push_back(toSlur(spanner));
            }
        }
        return result;
    };
    auto isInScore = [&](const Measure* measure) {
        for (const Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
            if (m == measure) {
                return true;
            }
        }
        return false;
    };

    const std::vector<Slur*> slursBefore = slurs();
    ASSERT_EQ(slursBefore.size(), 2);

    // the second slur starts on the second chord of measure 2 (in 2/4), where the measure is split
    const Fraction splitTick(5, 4);
    ASSERT_EQ(slursBefore.back()->tick(), splitTick);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving split tests"), [&](auto& tx) {
        SplitJoinMeasure::splitMeasure(tx, score, splitTick);
    });

    const std::vector<Slur*> slursAfter = slurs();
    ASSERT_EQ(slursAfter.size(), 2);
    for (Slur* slur : slursAfter) {
        ASSERT_TRUE(slur->startCR());
        ASSERT_TRUE(slur->endCR());
        EXPECT_TRUE(isInScore(slur->startCR()->measure()));
        EXPECT_TRUE(isInScore(slur->endCR()->measure()));
    }
    EXPECT_EQ(slursAfter.back()->tick(), splitTick);
    EXPECT_EQ(slursAfter.back()->startCR()->measure()->tick(), splitTick);

    score->undoRedo(true, nullptr);

    EXPECT_EQ(slurs(), slursBefore);

    delete score;
}
