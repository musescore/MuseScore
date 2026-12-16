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
#include "engraving/dom/measure.h"
#include "engraving/editing/editenharmonicspelling.h"
#include "engraving/editing/editrehearsalmark.h"
#include "engraving/editing/editslashnotation.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t TOOLS_DATA_DIR("tools_data/");

class Engraving_ToolsTests : public ::testing::Test
{
public:
    void changeEnharmonic(bool);
};

TEST_F(Engraving_ToolsTests, undoSlashFill)
{
    muse::io::path_t readFile(TOOLS_DATA_DIR + "undoSlashFill.mscx");
    muse::io::path_t beforeFile("undoSlashFill-before.mscx");
    muse::io::path_t writeFile1("undoSlashFill01-test.mscx");
    muse::io::path_t reference1(TOOLS_DATA_DIR + "undoSlashFill01-ref.mscx");
    muse::io::path_t writeFile2("undoSlashFill02-test.mscx");

    MasterScore* score = ScoreRW::readScore(readFile);

    // select
    Segment* s = score->firstMeasure()->findSegment(SegmentType::ChordRest, Fraction(2, 4));
    score->selection().setRange(s, score->lastSegment(), 0, 2);

    EXPECT_TRUE(ScoreRW::saveScore(score, beforeFile));

    // do
    score->startCmd(TranslatableString::untranslatable("Engraving tools tests"));
    EditSlashNotation::slashFill(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile1, reference1));

    // undo
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile2, beforeFile, /*compareWithSavedFile*/ true));

    delete score;
}

TEST_F(Engraving_ToolsTests, undoSlashRhythm)
{
    muse::io::path_t readFile(TOOLS_DATA_DIR + "undoSlashRhythm.mscx");
    muse::io::path_t writeFile1("undoSlashRhythm01-test.mscx");
    muse::io::path_t reference1(TOOLS_DATA_DIR + "undoSlashRhythm01-ref.mscx");
    muse::io::path_t writeFile2("undoSlashRhythm02-test.mscx");
    muse::io::path_t reference2(TOOLS_DATA_DIR + "undoSlashRhythm02-ref.mscx");

    MasterScore* score = ScoreRW::readScore(readFile);
    score->doLayout();

    // select all
    score->startCmd(TranslatableString::untranslatable("Engraving tools tests"));
    score->cmdSelectAll();
    score->endCmd();

    // do
    score->startCmd(TranslatableString::untranslatable("Engraving tools tests"));
    EditSlashNotation::slashRhythm(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile1, reference1));

    // undo
    EditData ed;
    score->undoStack()->undo(&ed);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile2, reference2));

    delete score;
}

TEST_F(Engraving_ToolsTests, undoResequenceAlpha)
{
    muse::io::path_t readFile(TOOLS_DATA_DIR + "undoResequenceAlpha.mscx");
    muse::io::path_t beforeFile("undoResequenceAlpha-before.mscx");
    muse::io::path_t writeFile1("undoResequenceAlpha01-test.mscx");
    muse::io::path_t reference1(TOOLS_DATA_DIR + "undoResequenceAlpha01-ref.mscx");
    muse::io::path_t writeFile2("undoResequenceAlpha02-test.mscx");

    MasterScore* score = ScoreRW::readScore(readFile);
    score->doLayout();

    EXPECT_TRUE(ScoreRW::saveScore(score, beforeFile));

    // do
    score->startCmd(TranslatableString::untranslatable("Engraving tools tests"));
    EditRehearsalMark::resequenceRehearsalMarks(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile1, reference1));

    // undo
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile2, beforeFile, /*compareWithSavedFile*/ true));

    delete score;
}

TEST_F(Engraving_ToolsTests, undoResequenceNumeric)
{
    muse::io::path_t readFile(TOOLS_DATA_DIR + "undoResequenceNumeric.mscx");
    muse::io::path_t beforeFile("undoResequenceNumeric-before.mscx");
    muse::io::path_t writeFile1("undoResequenceNumeric01-test.mscx");
    muse::io::path_t reference1(TOOLS_DATA_DIR + "undoResequenceNumeric01-ref.mscx");
    muse::io::path_t writeFile2("undoResequenceNumeric02-test.mscx");

    MasterScore* score = ScoreRW::readScore(readFile);
    score->doLayout();

    EXPECT_TRUE(ScoreRW::saveScore(score, beforeFile));

    // do
    score->startCmd(TranslatableString::untranslatable("Engraving tools tests"));
    EditRehearsalMark::resequenceRehearsalMarks(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile1, reference1));

    // undo
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile2, beforeFile, /*compareWithSavedFile*/ true));

    delete score;
}

TEST_F(Engraving_ToolsTests, undoResequenceMeasure)
{
    muse::io::path_t readFile(TOOLS_DATA_DIR + "undoResequenceMeasure.mscx");
    muse::io::path_t beforeFile("undoResequenceMeasure-before.mscx");
    muse::io::path_t writeFile1("undoResequenceMeasure01-test.mscx");
    muse::io::path_t reference1(TOOLS_DATA_DIR + "undoResequenceMeasure01-ref.mscx");
    muse::io::path_t writeFile2("undoResequenceMeasure02-test.mscx");

    MasterScore* score = ScoreRW::readScore(readFile);
    score->doLayout();

    EXPECT_TRUE(ScoreRW::saveScore(score, beforeFile));

    // do
    score->startCmd(TranslatableString::untranslatable("Engraving tools tests"));
    EditRehearsalMark::resequenceRehearsalMarks(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile1, reference1));

    // undo
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile2, beforeFile, /*compareWithSavedFile*/ true));

    delete score;
}

TEST_F(Engraving_ToolsTests, undoResequencePart)
{
    muse::io::path_t readFile(TOOLS_DATA_DIR + "undoResequencePart.mscx");
    muse::io::path_t beforeFile("undoResequencePart-before.mscx");
    muse::io::path_t writeFile1("undoResequencePart01-test.mscx");
    muse::io::path_t reference1(TOOLS_DATA_DIR + "undoResequencePart01-ref.mscx");
    muse::io::path_t writeFile2("undoResequencePart02-test.mscx");

    MasterScore* score = ScoreRW::readScore(readFile);
    score->doLayout();

    EXPECT_TRUE(ScoreRW::saveScore(score, beforeFile));

    // do
    score->startCmd(TranslatableString::untranslatable("Engraving tools tests"));
    EditRehearsalMark::resequenceRehearsalMarks(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile1, reference1));

    // undo
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile2, beforeFile, /*compareWithSavedFile*/ true));

    delete score;
}

void Engraving_ToolsTests::changeEnharmonic(bool both)
{
    muse::io::path_t readFile(TOOLS_DATA_DIR + "change-enharmonic.mscx");
    MasterScore* score = ScoreRW::readScore(readFile);
    String mode = both ? u"both" : u"current";
    score->doLayout();
    score->cmdSelectAll();
    for (int i = 1; i < 6; ++i) {
        score->startCmd(TranslatableString::untranslatable("Engraving tools tests"));
        EditEnharmonicSpelling::changeEnharmonicSpelling(score, both);
        score->endCmd();
        String prefix = u"change-enharmonic-" + mode + u"-0" + (u'0' + i);
        EXPECT_TRUE(ScoreComp::saveCompareScore(score, prefix + "-test.mscx", TOOLS_DATA_DIR + prefix + "-ref.mscx"));
    }
}

TEST_F(Engraving_ToolsTests, changeEnharmonicBoth)
{
    changeEnharmonic(true);
}

TEST_F(Engraving_ToolsTests, changeEnharmonicCurrent)
{
    changeEnharmonic(false);
}
