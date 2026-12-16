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

#include "engraving/dom/box.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/figuredbass.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/system.h"
#include "engraving/dom/text.h"
#include "engraving/editing/editmeasurerepeat.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"
#include "utils/testutils.h"

using namespace mu::engraving;

static const muse::io::path_t BOX_DATA_DIR("box_data/");

class Engraving_BoxTests : public ::testing::Test
{
};

//---------------------------------------------------------
//   undoRemoveVBox
///   read a file with a vbox. Delete it, and undo. Check that the VBox still exists.
//---------------------------------------------------------
TEST_F(Engraving_BoxTests, undoRemoveVBox)
{
    muse::io::path_t readFile(BOX_DATA_DIR + "undoRemoveVBox.mscx");
    muse::io::path_t beforeFile("undoRemoveVBox-before.mscx");
    muse::io::path_t writeFile1("undoRemoveVBox1-test.mscx");
    muse::io::path_t reference1(BOX_DATA_DIR + "undoRemoveVBox1-ref.mscx");
    muse::io::path_t writeFile2("undoRemoveVBox2-test.mscx");

    MasterScore* score = ScoreRW::readScore(readFile);
    ASSERT_TRUE(score);

    score->doLayout();

    EXPECT_TRUE(ScoreRW::saveScore(score, beforeFile));

    System* s = score->systems()[0];
    VBox* box = toVBox(s->measure(0));

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving box tests"), [&](Transaction& tx) {
        score->select(box);
        score->cmdDeleteSelection(tx);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile1, reference1));

    // undo
    score->undoStack()->undo(nullptr);
    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile2, beforeFile, /*compareWithSavedFile*/ true));

    delete score;
}

//---------------------------------------------------------
//   editVBoxKeepsNextSystemLayout
///   Typing into a frame's text relays out the frame and the system after it; the system after that is
///   kept and restored. Restoring it must not add its ties to its skyline again, nor give its volta
///   another segment, and must lay out its figured bass the same as before, even though that system is not
///   among the laid out systems.
//---------------------------------------------------------
TEST_F(Engraving_BoxTests, editVBoxKeepsNextSystemLayout)
{
    MasterScore* score = ScoreRW::readScore(BOX_DATA_DIR + "editVBoxNextSystem.mscx");
    ASSERT_TRUE(score);
    ASSERT_EQ(score->systems().size(), 4);

    Text* title = toText(toVBox(score->first())->el().front());
    const System* keptSystem = score->systems()[2];
    const Segment* figuredBassSegment = keptSystem->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_EQ(figuredBassSegment->annotations().size(), 1);
    const FiguredBass* figuredBass = toFiguredBass(figuredBassSegment->annotations().front());

    auto skylineSize = [keptSystem]() {
        const Skyline& skyline = keptSystem->staff(0)->skyline();
        return skyline.north().elements().size() + skyline.south().elements().size();
    };
    auto voltaSegmentCount = [score]() {
        size_t count = 0;
        for (const auto& pair : score->spanner()) {
            if (pair.second->isVolta()) {
                count += pair.second->spannerSegments().size();
            }
        }
        return count;
    };

    const size_t initialSkylineSize = skylineSize();
    const size_t initialVoltaSegmentCount = voltaSegmentCount();
    EXPECT_EQ(initialVoltaSegmentCount, 1);
    const std::vector<double> initialFiguredBassLines = figuredBass->ldata()->lineLengths;
    ASSERT_EQ(initialFiguredBassLines.size(), 1);
    EXPECT_GT(initialFiguredBassLines.front(), 0);

    EditData ed;
    title->startEdit(ed);
    title->cursor()->moveCursorToEnd();
    for (int i = 0; i < 3; ++i) {
        score->startCmd(TranslatableString::untranslatable("Engraving box tests"));
        ed.s = u"x";
        title->edit(ed);
        score->endCmd();
    }
    title->endEdit(ed);

    ASSERT_EQ(score->systems()[2], keptSystem);
    EXPECT_EQ(skylineSize(), initialSkylineSize);
    EXPECT_EQ(voltaSegmentCount(), initialVoltaSegmentCount);
    EXPECT_EQ(figuredBass->ldata()->lineLengths, initialFiguredBassLines);

    delete score;
}

//! A frame can go between the bars of a measure repeat group, and a frame added in a part goes to the
//! main score and the other parts too
class Engraving_BoxMeasureRepeatTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        //! Alto and Tenor, each with its part; a 2-measure repeat on Alto in measures 2 and 3
        m_score = ScoreRW::readScore(BOX_DATA_DIR + "twoInstruments.mscx");
        ASSERT_TRUE(m_score);
        TestUtils::createParts(m_score, 2);
        ASSERT_EQ(m_score->excerpts().size(), 2);

        Measure* groupStart = m_score->firstMeasure()->nextMeasure();
        ASSERT_TRUE(groupStart);
        m_score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving box tests"), [&](Transaction& tx) {
            EditMeasureRepeat::addMeasureRepeat(tx, m_score, groupStart, 2, 0);
        });
        ASSERT_TRUE(groupStart->nextMeasure()->isMeasureRepeatGroupWithPrevM(0));
        m_insideGroupTick = groupStart->nextMeasure()->tick();

        m_initialFrameCounts = frameCounts();
    }

    void TearDown() override
    {
        delete m_score;
    }

    Score* tenorPart() const
    {
        return m_score->excerpts().at(1)->excerptScore();
    }

    muse::Ret insertFrame(Score* score, MeasureBase* before)
    {
        return m_score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving box tests"), [&](Transaction& tx) {
            m_insertedFrame = score->insertBox(tx, ElementType::VBOX, before);
        });
    }

    muse::Ret insertFrameInsideGroup(Score* score)
    {
        return insertFrame(score, score->tick2measure(m_insideGroupTick));
    }

    static size_t frameCount(const Score* score)
    {
        size_t count = 0;
        for (const MeasureBase* mb = score->first(); mb; mb = mb->next()) {
            if (mb->isBox()) {
                ++count;
            }
        }
        return count;
    }

    std::vector<size_t> frameCounts() const
    {
        std::vector<size_t> counts;
        for (const Score* score : m_score->scoreList()) {
            counts.push_back(frameCount(score));
        }
        return counts;
    }

    bool hasVBoxInsideGroup(const Score* score) const
    {
        for (const MeasureBase* mb = score->first(); mb; mb = mb->next()) {
            if (mb->isVBox() && mb->tick() == m_insideGroupTick) {
                return true;
            }
        }
        return false;
    }

    void expectFrameInEveryScore(const std::vector<size_t>& countsBefore) const
    {
        std::vector<size_t> expected = countsBefore;
        for (size_t& count : expected) {
            ++count;
        }
        EXPECT_EQ(frameCounts(), expected);
        for (const Score* score : m_score->scoreList()) {
            EXPECT_TRUE(hasVBoxInsideGroup(score));
        }
        EXPECT_TRUE(m_score->tick2measure(m_insideGroupTick)->isMeasureRepeatGroupWithPrevM(0));
    }

    MasterScore* m_score = nullptr;
    Fraction m_insideGroupTick;
    std::vector<size_t> m_initialFrameCounts;
    MeasureBase* m_insertedFrame = nullptr;
};

TEST_F(Engraving_BoxMeasureRepeatTests, InsertFrame_MainScoreInsideGroup_AddsItEverywhere)
{
    const muse::Ret ret = insertFrameInsideGroup(m_score);

    EXPECT_TRUE(ret);
    EXPECT_TRUE(m_insertedFrame);
    expectFrameInEveryScore(m_initialFrameCounts);
}

TEST_F(Engraving_BoxMeasureRepeatTests, InsertFrame_PartWithoutTheGroup_AddsItEverywhere)
{
    const muse::Ret ret = insertFrameInsideGroup(tenorPart());

    EXPECT_TRUE(ret);
    EXPECT_TRUE(m_insertedFrame);
    expectFrameInEveryScore(m_initialFrameCounts);
}

TEST_F(Engraving_BoxMeasureRepeatTests, InsertFrame_PartBeforeLocalFrameInsideGroup_AddsItEverywhere)
{
    // a fretboard diagram legend stays in the part
    Score* part = tenorPart();
    MeasureBase* legend = nullptr;
    Score::InsertMeasureOptions options;
    options.cloneBoxToAllParts = false;
    m_score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving box tests"), [&](Transaction& tx) {
        legend = part->insertBox(tx, ElementType::FBOX, part->tick2measure(m_insideGroupTick), options);
    });
    ASSERT_TRUE(legend);
    const std::vector<size_t> countsWithLegend = frameCounts();

    const muse::Ret ret = insertFrame(part, legend);

    EXPECT_TRUE(ret);
    EXPECT_TRUE(m_insertedFrame);
    expectFrameInEveryScore(countsWithLegend);
}

TEST_F(Engraving_BoxMeasureRepeatTests, InsertFrame_PartWithoutTheGroup_UndoRemovesItEverywhere)
{
    ASSERT_TRUE(insertFrameInsideGroup(tenorPart()));

    m_score->undoStack()->undo(nullptr);

    EXPECT_EQ(frameCounts(), m_initialFrameCounts);
    for (const Score* score : m_score->scoreList()) {
        EXPECT_FALSE(hasVBoxInsideGroup(score));
    }
}
