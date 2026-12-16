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

#include "engraving/dom/chord.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/score.h"
#include "engraving/editing/editvoice.h"
#include "engraving/editing/exchangevoices.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t EXCHVOICES_DATA_DIR("exchangevoices_data/");

class Engraving_ExchangevoicesTests : public ::testing::Test
{
};

TEST_F(Engraving_ExchangevoicesTests, slurs)
{
    Score* score = ScoreRW::readScore(EXCHVOICES_DATA_DIR + "exchangevoices-slurs.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    // select all
    score->startCmd(TranslatableString::untranslatable("Exchange select all"));
    score->cmdSelectAll();
    score->endCmd();

    // do
    score->transactionManager()->transaction(TranslatableString::untranslatable("Exchange voices tests"), [&](Transaction& tx) {
        ExchangeVoices::exchangeVoicesInSelection(tx, score, 0, 1);
    });

    // compare
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "exchangevoices-slurs.mscx", EXCHVOICES_DATA_DIR + "exchangevoices-slurs-ref.mscx"));
}

TEST_F(Engraving_ExchangevoicesTests, glissandi)
{
    Score* score = ScoreRW::readScore(EXCHVOICES_DATA_DIR + "exchangevoices-gliss.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    // select all
    score->startCmd(TranslatableString::untranslatable("Exchange voices select all"));
    score->cmdSelectAll();
    score->endCmd();

    // do
    score->transactionManager()->transaction(TranslatableString::untranslatable("Exchange voices tests"), [&](Transaction& tx) {
        ExchangeVoices::exchangeVoicesInSelection(tx, score, 0, 1);
    });

    // compare
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "exchangevoices-gliss.mscx", EXCHVOICES_DATA_DIR + "exchangevoices-gliss-ref.mscx"));
}

TEST_F(Engraving_ExchangevoicesTests, rangeSelection)
{
    // Change voice of range selection including lyrics, lyrics lines, partial ties, slur, glissando, note anchored line, dynamics
    Score* score = ScoreRW::readScore(EXCHVOICES_DATA_DIR + "exchangevoices-range.mscx");
    ASSERT_TRUE(score);
    score->doLayout();
    EXPECT_TRUE(ScoreRW::saveScore(score, "exchangevoices-range-before.mscx"));

    score->startCmd(TranslatableString::untranslatable("Exchange voices select all"));
    score->cmdSelectAll();
    score->endCmd();

    score->transactionManager()->transaction(TranslatableString::untranslatable("Exchange voices tests"), [&](Transaction& tx) {
        ExchangeVoices::exchangeVoicesInSelection(tx, score, 0, 1);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "exchangevoices-range.mscx",
                                            EXCHVOICES_DATA_DIR + "exchangevoices-range-ref.mscx"));

    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "exchangevoices-range.mscx", "exchangevoices-range-before.mscx",
                                            /*compareWithSavedFile*/ true));
}

TEST_F(Engraving_ExchangevoicesTests, undoChangeVoice)
{
    muse::io::path_t readFile(EXCHVOICES_DATA_DIR + "undoChangeVoice.mscx");
    muse::io::path_t writeFile1("undoChangeVoice01-test.mscx");
    muse::io::path_t reference1(EXCHVOICES_DATA_DIR + "undoChangeVoice01-ref.mscx");
    muse::io::path_t writeFile2("undoChangeVoice02-test.mscx");
    muse::io::path_t reference2(EXCHVOICES_DATA_DIR + "undoChangeVoice02-ref.mscx");

    MasterScore* score = ScoreRW::readScore(readFile);
    ASSERT_TRUE(score);
    score->doLayout();

    // do
    score->deselectAll();
    // select bottom note of all voice 1 chords
    for (Segment* s = score->firstSegment(SegmentType::ChordRest); s; s = s->next1(SegmentType::ChordRest)) {
        ChordRest* cr = toChordRest(s->element(0));
        if (cr && cr->isChord()) {
            Chord* c = toChord(cr);
            score->select(c->downNote(), SelectType::ADD);
        }
    }
    // change voice
    score->startCmd(TranslatableString::untranslatable("Exchange voices tests"));
    EditVoice::changeSelectedElementsVoice(score->transactionManager()->currentOrDummyTransaction(), score, 1);
    score->endCmd(false, /*layoutAllParts = */ true);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile1, reference1));

    // undo
    EditData ed;
    score->undoStack()->undo(&ed);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, writeFile2, reference2));

    delete score;
}
