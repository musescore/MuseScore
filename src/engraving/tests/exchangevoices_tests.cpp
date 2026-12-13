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
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/score.h"
#include "engraving/dom/tuplet.h"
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
public:
    static Measure* measureAt(Score* score, int index)
    {
        Measure* m = score->firstMeasure();
        for (int i = 0; i < index; ++i) {
            m = m->nextMeasure();
        }
        return m;
    }

    static ChordRest* crAt(Measure* m, const Fraction& rtick, track_idx_t track)
    {
        Segment* s = m->findSegment(SegmentType::ChordRest, m->tick() + rtick);
        return s ? toChordRest(s->element(track)) : nullptr;
    }

    //! Turns the given voice 2 rests into a gap
    static void removeRests(Score* score, Measure* m, const std::vector<Fraction>& rticks)
    {
        score->startCmd(TranslatableString::untranslatable("Remove rests"));
        for (const Fraction& rtick : rticks) {
            score->undoRemoveElement(crAt(m, rtick, 1));
        }
        score->endCmd();
    }

    static void moveToVoice2(Score* score, ChordRest* chord)
    {
        score->deselectAll();
        score->select(toChord(chord)->upNote());
        score->startCmd(TranslatableString::untranslatable("Change voice"));
        EditVoice::changeSelectedElementsVoice(score->transactionManager()->currentOrDummyTransaction(), score, 1);
        score->endCmd();
    }

    static void undo(Score* score)
    {
        EditData ed;
        score->undoStack()->undo(&ed);
        score->doLayout();
    }

    //! Moves the note at rtick to voice 2 and expects nothing to change
    static void expectNotMoved(int measureIndex, const Fraction& rtick, const std::vector<Fraction>& gaps, const std::string& name)
    {
        const muse::io::path_t before(name + "-before.mscx");
        const muse::io::path_t after(name + "-after.mscx");

        MasterScore* score = ScoreRW::readScore(EXCHVOICES_DATA_DIR + "changevoice-tuplet.mscx");
        ASSERT_TRUE(score);
        score->doLayout();

        Measure* m = measureAt(score, measureIndex);
        removeRests(score, m, gaps);
        EXPECT_TRUE(ScoreRW::saveScore(score, before.toString()));

        moveToVoice2(score, crAt(m, rtick, 0));

        EXPECT_TRUE(ScoreComp::saveCompareScore(score, after, before,
                                                /*compareWithSavedFile*/ true));
        delete score;
    }

    //! Moves the note at rtick to voice 2 and expects it to replace whatever rests are there
    static void expectMoved(int measureIndex, const Fraction& rtick, const std::vector<Fraction>& gaps, const Fraction& ticks,
                            const std::string& name)
    {
        const muse::io::path_t before(name + "-before.mscx");
        const muse::io::path_t undone(name + "-undone.mscx");

        MasterScore* score = ScoreRW::readScore(EXCHVOICES_DATA_DIR + "changevoice-tuplet.mscx");
        ASSERT_TRUE(score);
        score->doLayout();

        Measure* m = measureAt(score, measureIndex);
        removeRests(score, m, gaps);
        EXPECT_TRUE(ScoreRW::saveScore(score, before.toString()));

        moveToVoice2(score, crAt(m, rtick, 0));

        ChordRest* moved = crAt(m, rtick, 1);
        ASSERT_TRUE(moved);
        ASSERT_TRUE(moved->isChord());
        EXPECT_FALSE(moved->tuplet());
        EXPECT_EQ(moved->ticks(), ticks);
        EXPECT_EQ(moved->durationType().fraction(), ticks);

        // nothing in voice 2 may overlap anything else, including the empty parts of a tuplet
        Fraction end = m->tick();
        const Tuplet* previous = nullptr;
        for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
            ChordRest* cr = toChordRest(s->element(1));
            if (!cr || (cr->tuplet() && cr->topTuplet() == previous)) {
                continue;
            }
            previous = cr->tuplet() ? cr->topTuplet() : nullptr;
            EXPECT_GE(previous ? previous->tick() : cr->tick(), end);
            end = previous ? previous->endTick() : cr->endTick();
        }
        EXPECT_LE(end, m->endTick());
        EXPECT_TRUE(score->sanityCheck());

        undo(score);
        EXPECT_TRUE(ScoreComp::saveCompareScore(score, undone, before,
                                                /*compareWithSavedFile*/ true));
        delete score;
    }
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

TEST_F(Engraving_ExchangevoicesTests, changeVoiceQuarterOntoEmptyQuintuplet)
{
    // A quintuplet of rests that is fully covered is replaced
    expectMoved(0, Fraction(0, 1), {}, Fraction(1, 4), "changevoice-quintuplet");
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceDottedQuarterIntoTriplet)
{
    // A dotted quarter would be 9/16 inside a triplet, which is not a single note value
    expectNotMoved(1, Fraction(0, 1), {}, "changevoice-dotted");
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceHalfOverTripletFollowedByGap)
{
    expectMoved(3, Fraction(0, 1), { Fraction(1, 4), Fraction(1, 2) }, Fraction(1, 2), "changevoice-tuplet-end");
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceIntoHoleInsideTriplet)
{
    // Nothing spans the note's position, but the position is inside a triplet
    expectNotMoved(4, Fraction(1, 8), { Fraction(1, 12) }, "changevoice-tuplet-hole");
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceIntoGapAfterTriplet)
{
    MasterScore* score = ScoreRW::readScore(EXCHVOICES_DATA_DIR + "changevoice-tuplet.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    // voice 2 has a triplet at beat 1 and nothing afterwards
    Measure* m = measureAt(score, 2);
    removeRests(score, m, { Fraction(1, 4), Fraction(1, 2), Fraction(3, 4) });
    EXPECT_TRUE(ScoreRW::saveScore(score, "changevoice-gap-before.mscx"));

    // move the quarter at beat 3
    moveToVoice2(score, crAt(m, Fraction(1, 2), 0));

    ChordRest* moved = crAt(m, Fraction(1, 2), 1);
    ASSERT_TRUE(moved);
    ASSERT_TRUE(moved->isChord());
    EXPECT_FALSE(moved->tuplet());
    EXPECT_EQ(moved->ticks(), Fraction(1, 4));
    EXPECT_EQ(moved->durationType().type(), DurationType::V_QUARTER);
    EXPECT_TRUE(score->sanityCheck());

    // the triplet is left alone
    ChordRest* first = crAt(m, Fraction(0, 1), 1);
    ASSERT_TRUE(first && first->tuplet());
    EXPECT_EQ(first->tuplet()->elements().size(), 3);

    undo(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "changevoice-gap-undone.mscx", "changevoice-gap-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceHalfOverHoleAndTriplet)
{
    // Nothing precedes the note's position, but a triplet starts within its duration
    expectNotMoved(5, Fraction(0, 1), { Fraction(0, 1) }, "changevoice-hole-triplet");
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceHalfOverHoleAndEmptyTriplet)
{
    // A triplet of rests that is only partly covered must not be replaced
    expectNotMoved(6, Fraction(0, 1), { Fraction(0, 1) }, "changevoice-hole-empty-triplet");
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceHalfOverTripletWithLeadingHoles)
{
    // Only the last triplet rest exists: the gap ends where the triplet starts, not at that rest
    expectNotMoved(7, Fraction(0, 1), { Fraction(1, 4), Fraction(5, 12) }, "changevoice-leading-holes");
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceDottedQuarterOverTripletWithLeadingHole)
{
    // The voice 2 note at the end of the triplet must survive
    expectNotMoved(8, Fraction(0, 1), { Fraction(1, 4) }, "changevoice-leading-hole-note");
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceIntoLeadingHoleOfTriplet)
{
    // The position is inside a triplet, but nothing precedes it
    expectNotMoved(9, Fraction(1, 8), { Fraction(0, 1), Fraction(1, 6) }, "changevoice-in-leading-hole");
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceBeforeTripletWithLeadingHole)
{
    // Filling the empty voice must not put rests into the triplet's leading hole
    expectMoved(10, Fraction(0, 1), { Fraction(0, 1), Fraction(1, 4), Fraction(1, 2) }, Fraction(1, 4),
                "changevoice-before-leading-hole");
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceHalfOntoEmptyTripletWithLeadingHole)
{
    expectMoved(11, Fraction(0, 1), { Fraction(1, 4) }, Fraction(1, 2), "changevoice-replace-leading-hole");
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceHalfOverEmptyTripletWithTrailingHole)
{
    // Replacing the triplet must not lose the voice 2 rest before it on undo
    expectMoved(12, Fraction(1, 4), { Fraction(7, 12) }, Fraction(1, 2), "changevoice-replace-trailing-hole");
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceWithLocalTimeSignature)
{
    // 12/8 on a 4/4 score: the note's position is 1/8 as written, but 1/12 in score time
    MasterScore* score = ScoreRW::readScore(EXCHVOICES_DATA_DIR + "changevoice-localtimesig.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    Measure* m = score->firstMeasure();
    EXPECT_TRUE(ScoreRW::saveScore(score, "changevoice-localtimesig-before.mscx"));

    moveToVoice2(score, crAt(m, Fraction(1, 12), 0));

    ChordRest* moved = crAt(m, Fraction(1, 12), 1);
    ASSERT_TRUE(moved);
    ASSERT_TRUE(moved->isChord());
    EXPECT_EQ(moved->ticks(), Fraction(1, 8));
    EXPECT_EQ(moved->durationType().type(), DurationType::V_EIGHTH);
    EXPECT_TRUE(score->sanityCheck());

    undo(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "changevoice-localtimesig-undone.mscx", "changevoice-localtimesig-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}
