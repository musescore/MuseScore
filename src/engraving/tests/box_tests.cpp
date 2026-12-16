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
#include "engraving/dom/figuredbass.h"
#include "engraving/dom/instrumentname.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/system.h"
#include "engraving/dom/text.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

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
//   leadingHBoxBeforeInstrumentNames
///   Place a horizontal frame before instrument name. It should retain that placement after saving.
//---------------------------------------------------------
TEST_F(Engraving_BoxTests, leadingHBoxBeforeInstrumentNames)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BOX_DATA_DIR + u"undoRemoveVBox.mscx"));
    ASSERT_TRUE(score);
    score->style().set(Sid::enableIndentationOnFirstSystem, false);
    score->style().set(Sid::hideInstrumentNameIfOneInstrument, false);

    Measure* firstMeasure = score->firstMeasure();
    HBox* afterNames = nullptr;
    HBox* beforeNames = nullptr;
    score->transactionManager()->transaction(TranslatableString::untranslatable("Insert horizontal frames"), [&](Transaction& tx) {
        afterNames = toHBox(score->insertBox(tx, ElementType::HBOX, firstMeasure));
        beforeNames = toHBox(score->insertBox(tx, ElementType::HBOX, firstMeasure));
        beforeNames->undoChangeProperty(Pid::TOP_GAP, 1.5_sp);
        beforeNames->undoChangeProperty(Pid::BOTTOM_GAP, 0.5_sp);
    });

    auto nameFor = [](const MeasureBase* frame) {
        return frame->system()->staff(0)->name(InstrumentNameRole::PART);
    };
    ASSERT_EQ(afterNames->next(), beforeNames);
    ASSERT_EQ(beforeNames->system(), firstMeasure->system());
    ASSERT_TRUE(nameFor(beforeNames));
    EXPECT_FALSE(beforeNames->beforeInstrumentNames());
    EXPECT_LT(nameFor(beforeNames)->pageBoundingRect().right(), afterNames->pageBoundingRect().left());
    EXPECT_LT(afterNames->x(), beforeNames->x());
    const double measureX = firstMeasure->x();

    score->startCmd(TranslatableString::untranslatable("Move horizontal frame before instrument names"));
    beforeNames->undoChangeProperty(Pid::HBOX_BEFORE_INSTRUMENT_NAMES, true);
    score->endCmd();

    auto checkPlacement = [nameFor](const HBox* leftFrame, const HBox* rightFrame) {
        const InstrumentName* name = nameFor(leftFrame);
        ASSERT_TRUE(name);
        EXPECT_LE(leftFrame->pageBoundingRect().right(), name->pageBoundingRect().left() + 1e-6);
        EXPECT_LT(name->pageBoundingRect().right(), rightFrame->pageBoundingRect().left());
        EXPECT_NEAR(rightFrame->x() + rightFrame->spacingWidth(), rightFrame->system()->firstMeasure()->x(), 1e-6);
    };
    checkPlacement(beforeNames, afterNames);
    EXPECT_NEAR(firstMeasure->x(), measureX, 1e-6);

    const String fileName(u"leadingHBoxBeforeInstrumentNames-test.mscx");
    ASSERT_TRUE(ScoreRW::saveScore(score.get(), fileName));
    std::unique_ptr<MasterScore> reopened(ScoreRW::readScore(fileName, true));
    ASSERT_TRUE(reopened);
    MeasureBase* savedBeforeNames = reopened->firstMeasure()->prev();
    ASSERT_TRUE(savedBeforeNames && savedBeforeNames->isHBox());
    MeasureBase* savedAfterNames = savedBeforeNames->prev();
    ASSERT_TRUE(savedAfterNames && savedAfterNames->isHBox());
    EXPECT_TRUE(toHBox(savedBeforeNames)->beforeInstrumentNames());
    EXPECT_FALSE(toHBox(savedAfterNames)->beforeInstrumentNames());
    checkPlacement(toHBox(savedBeforeNames), toHBox(savedAfterNames));

    for (LayoutMode mode : { LayoutMode::LINE, LayoutMode::HORIZONTAL_FIXED }) {
        score->setLayoutMode(mode);
        score->doLayout();
        checkPlacement(beforeNames, afterNames);
    }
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
