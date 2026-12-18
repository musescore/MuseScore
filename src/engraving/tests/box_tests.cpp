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

#include <algorithm>
#include <memory>

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/box.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/figuredbass.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/part.h"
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
//   textAlignmentInFixedHeightVBox
///   Checks vertical alignment in a fixed-height VBox above a single measure.
//---------------------------------------------------------
TEST_F(Engraving_BoxTests, textAlignmentInFixedHeightVBox)
{
    std::unique_ptr<MasterScore> score(compat::ScoreAccess::createMasterScoreWithBaseStyle(nullptr));
    Part* part = new Part(score.get());
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));

    score->startCmd(TranslatableString::untranslatable("Engraving box tests"));
    score->appendMeasures(1);
    Measure* firstMeasure = score->firstMeasure();
    VBox* box = toVBox(score->insertBox(ElementType::VBOX, firstMeasure));
    box->setAutoSizeEnabled(false);
    box->setBoxHeight(30.0_sp);
    Text* credits = Factory::createText(box, TextStyleType::COMPOSER);
    credits->setAlign({ AlignH::RIGHT, AlignV::BOTTOM });
    const String creditsText(u"Music by\nA. Example\n\nArranged by\nB. Example");
    credits->setXmlText(creditsText);
    box->add(credits);
    score->endCmd();
    score->doLayout();

    // The old overflow check compared the frame height with the text's bottom
    // edge before vertical alignment, not with the text's actual height. We
    // measure both so this test can reproduce that case even if the font
    // metrics vary.
    double unalignedBottom = 0.0;
    double baseline = 0.0;
    for (const TextBlock& line : credits->ldata()->blocks) {
        baseline += line.lineSpacing();
        unalignedBottom = std::max(unalignedBottom, baseline + line.boundingRect().bottom());
    }
    const double textHeight = credits->height();
    const double gap = unalignedBottom - textHeight;
    ASSERT_GT(gap, 0.0);

    // Keep frame smaller than old threshold, but inner height larger than text.
    box->setTopMargin(gap * 0.125 / DPMM);
    box->setBottomMargin(gap * 0.25 / DPMM);
    box->setBoxHeight(Spatium((unalignedBottom - gap * 0.25) / box->absoluteFromSpatium(1.0_sp)));
    credits->setXmlText(u"Music by\nA. Example");
    score->doLayout();

    // Record inner frame bounds and the layout with shorter text.
    constexpr double tolerance = 1e-6;
    const double height = box->height();
    const double innerTop = box->topMargin() * DPMM;
    const double innerBottom = height - box->bottomMargin() * DPMM;
    const double innerCenter = (innerTop + innerBottom) * 0.5;
    const double firstSystemY = firstMeasure->system()->pagePos().y();
    const size_t pageCount = score->pages().size();
    auto textBounds = [credits]() {
        return credits->ldata()->bbox().translated(credits->pos());
    };

    // Check that changing bottom-aligned text doesn't resize the frame,
    // move the first system vertically, or change the page count.
    auto expectUnchangedLayout = [&]() {
        EXPECT_NEAR(box->height(), height, tolerance);
        EXPECT_NEAR(firstMeasure->system()->pagePos().y(), firstSystemY, tolerance);
        EXPECT_EQ(score->pages().size(), pageCount);
    };

    // The short text should already sit at the inner bottom edge.
    EXPECT_NEAR(textBounds().bottom(), innerBottom, tolerance);

    // The longer text still fits. Its bottom should stay anchored even though
    // its unaligned bottom edge would have triggered the old overflow check.
    credits->setXmlText(creditsText);
    score->doLayout();
    ASSERT_LT(height, unalignedBottom);
    ASSERT_LT(textBounds().height(), innerBottom - innerTop);
    EXPECT_GE(textBounds().top(), innerTop);
    EXPECT_NEAR(textBounds().bottom(), innerBottom, tolerance);
    expectUnchangedLayout();

    // Center the text's bounding box within the frame's inner height.
    credits->setAlign({ AlignH::RIGHT, AlignV::VCENTER });
    score->doLayout();
    EXPECT_NEAR(textBounds().center().y(), innerCenter, tolerance);

    // Align the first line's baseline to the same midpoint.
    credits->setAlign({ AlignH::RIGHT, AlignV::BASELINE });
    score->doLayout();
    EXPECT_NEAR(credits->pos().y() + credits->ldata()->blocks.front().y(), innerCenter, tolerance);

    // Taller text should extend above top margin while bottom stays anchored.
    credits->setAlign({ AlignH::RIGHT, AlignV::BOTTOM });
    credits->setXmlText(creditsText + u"\n\nEdited by\nC. Example");
    score->doLayout();
    ASSERT_GT(textBounds().height(), innerBottom - innerTop);
    EXPECT_LT(textBounds().top(), innerTop);
    EXPECT_NEAR(textBounds().bottom(), innerBottom, tolerance);
    expectUnchangedLayout();
}

//---------------------------------------------------------
//   autoSizedVBoxAccountsForTextOffset
///   An auto-sized VBox should account for styles and offsets.
//---------------------------------------------------------
TEST_F(Engraving_BoxTests, autoSizedVBoxAccountsForTextOffset)
{
    std::unique_ptr<MasterScore> score(compat::ScoreAccess::createMasterScoreWithBaseStyle(nullptr));
    Part* part = new Part(score.get());
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));

    score->style().set(Sid::subTitleOffset, PointF());
    score->startCmd(TranslatableString::untranslatable("Engraving box tests"));
    score->appendMeasures(1);
    VBox* box = toVBox(score->insertBox(ElementType::VBOX, score->firstMeasure()));
    box->setAutoSizeEnabled(true);
    box->setTopMargin(2.0);
    box->setBottomMargin(3.0);
    Text* subtitle = Factory::createText(box, TextStyleType::SUBTITLE);
    subtitle->setXmlText(u"One\nTwo\nThree\nFour\nFive\nSix");
    box->add(subtitle);
    score->endCmd();
    score->doLayout();

    const double initialHeight = box->height();
    constexpr double tolerance = 1e-6;

    // Converts bottom edge to frame coords, leaving room for bottom margin.
    auto heightNeeded = [&]() {
        return subtitle->ldata()->bbox().bottom() + subtitle->pos().y() + box->bottomMargin() * DPMM;
    };

    // Make sure content correctly influences initial height.
    ASSERT_GT(heightNeeded(), box->minHeight());
    EXPECT_NEAR(initialHeight, heightNeeded(), tolerance);

    // Make sure frame grows with style change.
    score->style().set(Sid::subTitleOffset, PointF(0, 5.0));
    score->doLayout();
    EXPECT_NEAR(box->height(), initialHeight + 5.0 * DPMM, tolerance);
    EXPECT_NEAR(box->height(), heightNeeded(), tolerance);

    // Make sure frame grows with offset change.
    subtitle->setOffset(PointF(0, 2.0 * DPMM));
    score->doLayout();
    EXPECT_NEAR(box->height(), initialHeight + 7.0 * DPMM, tolerance);
    EXPECT_NEAR(box->height(), heightNeeded(), tolerance);
}

//---------------------------------------------------------
//   resizingAutoVBoxIsUndoable
///   Resizing an autoSize VBox and then undoing it should result in the
///   same previous height and autoSize being enabled again.
//---------------------------------------------------------
TEST_F(Engraving_BoxTests, resizingAutoVBoxIsUndoable)
{
    std::unique_ptr<MasterScore> score(compat::ScoreAccess::createMasterScoreWithBaseStyle(nullptr));
    Part* part = new Part(score.get());
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));

    score->startCmd(TranslatableString::untranslatable("Engraving box tests"));
    score->appendMeasures(1);
    VBox* box = toVBox(score->insertBox(ElementType::VBOX, score->firstMeasure()));
    Text* text = Factory::createText(box, TextStyleType::FRAME);
    text->setXmlText(u"One\nTwo\nThree\nFour\nFive\nSix\nSeven");
    box->add(text);
    score->endCmd();
    score->doLayout();

    constexpr double tolerance = 1e-6;
    const Spatium storedHeight = box->boxHeight();
    const double autoHeight = box->height();
    const double staffSpace = box->absoluteFromSpatium(1.0_sp);
    ASSERT_TRUE(box->isAutoSizeEnabled());
    ASSERT_GT(box->renderedBoxHeight().val(), storedHeight.val());

    // Drag the vertical frame downward to make it larger.
    EditData ed;
    ed.curGrip = Grip::START;
    ed.delta = PointF(0, staffSpace);
    score->startCmd(TranslatableString::untranslatable("Resize vertical frame"));
    box->startEdit(ed);
    box->startDragGrip(ed);
    box->dragGrip(ed);
    box->endDragGrip(ed);
    box->endEdit(ed);
    score->endCmd();
    EXPECT_FALSE(box->isAutoSizeEnabled());
    EXPECT_NEAR(box->height(), autoHeight + staffSpace, tolerance);

    // Check that undo restores both the mode and height in one step.
    score->undoStack()->undo(nullptr);
    score->doLayout();
    EXPECT_TRUE(box->isAutoSizeEnabled());
    EXPECT_EQ(box->boxHeight(), storedHeight);
    EXPECT_NEAR(box->height(), autoHeight, tolerance);

    // Check that redo also works in one step.
    score->undoStack()->redo();
    score->doLayout();
    EXPECT_FALSE(box->isAutoSizeEnabled());
    EXPECT_NEAR(box->height(), autoHeight + staffSpace, tolerance);

    // Re-enabling autoSize should shrink back to fit the text.
    score->startCmd(TranslatableString::untranslatable("Adjust vertical frame height automatically"));
    box->undoChangeProperty(Pid::BOX_AUTOSIZE, true);
    score->endCmd();
    EXPECT_TRUE(box->isAutoSizeEnabled());
    EXPECT_NEAR(box->height(), autoHeight, tolerance);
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
