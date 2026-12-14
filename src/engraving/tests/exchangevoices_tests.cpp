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

#include <QMimeData>

#include "engraving/internal/qmimedataadapter.h"
#include "engraving/editing/editslashnotation.h"
#include "engraving/editing/paste.h"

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

//---------------------------------------------------------
//   Gaps, tuplets and stretched staves
//---------------------------------------------------------

static MasterScore* readLaidOutScore(const std::string& name)
{
    MasterScore* score = ScoreRW::readScore(muse::io::path_t("exchangevoices_data/" + name + ".mscx"));
    if (score) {
        score->doLayout();
    }
    return score;
}

//! Nothing in the voice may overlap anything else or cross the barline
static void expectNoOverlap(Measure* m, track_idx_t track)
{
    Fraction end = m->tick();
    for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        ChordRest* cr = toChordRest(s->element(track));
        if (!cr) {
            continue;
        }
        EXPECT_GE(cr->tick(), end) << "overlap at " << cr->rtick().toString().toStdString()
                                   << ", previous ends at " << (end - m->tick()).toString().toStdString();
        end = cr->tick() + cr->actualTicks();
    }
    EXPECT_LE(end, m->endTick()) << "voice ends at " << (end - m->tick()).toString().toStdString();
}

//! The voice as "rtick:duration" entries in global time, chords marked with a "c"
static std::string voiceContent(Measure* m, track_idx_t track)
{
    String content;
    for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        if (ChordRest* cr = toChordRest(s->element(track))) {
            content += cr->rtick().reduced().toString() + u":" + cr->actualTicks().reduced().toString()
                       + (cr->isChord() ? u"c " : u" ");
        }
    }
    return content.toStdString();
}

static void slashFill(Score* score, Measure* m)
{
    score->deselectAll();
    score->select(m);
    score->startCmd(TranslatableString::untranslatable("Slash fill"));
    EditSlashNotation::slashFill(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
}

//! Copies the range from first to last and pastes it at dst
static void copyPaste(Score* score, ChordRest* first, ChordRest* last, ChordRest* dst)
{
    score->deselectAll();
    score->select(first, SelectType::RANGE, 0);
    if (last != first) {
        score->select(last, SelectType::RANGE, 0);
    }
    const String mimeType = score->selection().mimeType();
    QMimeData mimeData;
    mimeData.setData(mimeType, score->selection().mimeData().toQByteArray());
    score->deselectAll();
    score->select(dst);

    score->startCmd(TranslatableString::untranslatable("Paste"));
    QMimeDataAdapter ma(&mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();
}

TEST_F(Engraving_ExchangevoicesTests, slashFillReplacesTupletWithLeadingHole)
{
    MasterScore* score = readLaidOutScore("slashfill-tuplet-hole");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    removeRests(score, m, { Fraction(0, 1) });
    EXPECT_TRUE(ScoreRW::saveScore(score, "slashfill-tuplet-hole-before.mscx"));

    slashFill(score, m);

    expectNoOverlap(m, 1);
    EXPECT_EQ(voiceContent(m, 1), "0/1:1/4c 1/4:1/4c 1/2:1/4c 3/4:1/4c ");

    undo(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "slashfill-tuplet-hole-undone.mscx", "slashfill-tuplet-hole-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, slashFillReplacesTripletWithLeadingHole)
{
    // The second beat is covered by a rest of the triplet, which the fill replaces from its start
    MasterScore* score = readLaidOutScore("slashfill-triplet-hole");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    removeRests(score, m, { Fraction(0, 1) });
    EXPECT_TRUE(ScoreRW::saveScore(score, "slashfill-triplet-hole-before.mscx"));

    slashFill(score, m);

    expectNoOverlap(m, 1);
    EXPECT_EQ(voiceContent(m, 1), "0/1:1/4c 1/4:1/4c 1/2:1/4c 3/4:1/4c ");

    undo(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "slashfill-triplet-hole-undone.mscx", "slashfill-triplet-hole-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, slashFillReplacesLaterTupletWithLeadingHole)
{
    // The tuplet starts on beat 2, after the fill has already chosen voice 2 on beat 1
    MasterScore* score = readLaidOutScore("slashfill-later-tuplet-hole");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    removeRests(score, m, { Fraction(1, 4) });
    EXPECT_TRUE(ScoreRW::saveScore(score, "slashfill-later-tuplet-hole-before.mscx"));

    slashFill(score, m);

    expectNoOverlap(m, 1);
    EXPECT_EQ(voiceContent(m, 1), "0/1:1/4c 1/4:1/4c 1/2:1/4c 3/4:1/4c ");

    undo(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "slashfill-later-tuplet-hole-undone.mscx",
                                            "slashfill-later-tuplet-hole-before.mscx", /*compareWithSavedFile*/ true));
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, slashFillStartingInTheMiddleOfTriplet)
{
    // Beat 2 falls within the second rest of a triplet in voice 2, which therefore stays as it is
    MasterScore* score = readLaidOutScore("slashfill-middle-of-triplet");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    EXPECT_TRUE(ScoreRW::saveScore(score, "slashfill-middle-of-triplet-before.mscx"));

    score->deselectAll();
    score->select(crAt(m, Fraction(1, 4), 0), SelectType::RANGE, 0);
    score->select(crAt(m, Fraction(3, 4), 0), SelectType::RANGE, 0);
    score->startCmd(TranslatableString::untranslatable("Slash fill"));
    EditSlashNotation::slashFill(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();

    expectNoOverlap(m, 1);
    EXPECT_EQ(voiceContent(m, 1), "0/1:1/6 1/6:1/6 1/3:1/6 1/2:1/4c 3/4:1/4c ");

    undo(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "slashfill-middle-of-triplet-undone.mscx", "slashfill-middle-of-triplet-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceCountsHoleInDestinationOnce)
{
    MasterScore* score = readLaidOutScore("hole-in-destination");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    removeRests(score, m, { Fraction(1, 12) });

    moveToVoice2(score, crAt(m, Fraction(0, 1), 0));

    ChordRest* moved = crAt(m, Fraction(0, 1), 1);
    ASSERT_TRUE(moved && moved->isChord());
    expectNoOverlap(m, 1);
    EXPECT_EQ(voiceContent(m, 1), "0/1:1/3c 1/3:1/12 5/12:1/12 1/2:1/12 7/12:1/12 2/3:1/12 3/4:1/12 5/6:1/12 11/12:1/12 ");
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, pasteInStretchedStaffClearsPastBarline)
{
    MasterScore* score = readLaidOutScore("stretched-paste");
    ASSERT_TRUE(score);
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1->nextMeasure();
    Measure* m3 = m2->nextMeasure();
    EXPECT_TRUE(ScoreRW::saveScore(score, "stretched-paste-before.mscx"));

    score->select(crAt(m3, Fraction(0, 1), 1), SelectType::RANGE, 0);
    const String mimeType = score->selection().mimeType();
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeType, score->selection().mimeData().toQByteArray());

    Segment* last = m1->last(SegmentType::ChordRest);
    ASSERT_TRUE(last && last->element(1));
    ASSERT_EQ(toChordRest(last->element(1))->ticks(), Fraction(1, 512));
    score->deselectAll();
    score->select(last->element(1));

    score->startCmd(TranslatableString::untranslatable("Paste"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    ASSERT_TRUE(last->element(1) && toChordRest(last->element(1))->isChord());
    expectNoOverlap(m1, 1);
    expectNoOverlap(m2, 1);
    EXPECT_EQ(voiceContent(m2, 1), "0/1:1/768c 1/768:1/6c 43/256:1/24c "
                                   "161/768:1/48c 59/256:1/96c 185/768:1/192c 63/256:1/384c 191/768:1/768c 1/4:1/4 1/2:1/2 ");

    undo(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "stretched-paste-undone.mscx", "stretched-paste-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

static void expectMovedWithExactDottedType(int measureIndex)
{
    MasterScore* score = readLaidOutScore("dotted-128th");
    ASSERT_TRUE(score);
    Measure* m = Engraving_ExchangevoicesTests::measureAt(score, measureIndex);

    Engraving_ExchangevoicesTests::moveToVoice2(score, Engraving_ExchangevoicesTests::crAt(m, Fraction(0, 1), 0));

    ChordRest* moved = Engraving_ExchangevoicesTests::crAt(m, Fraction(0, 1), 1);
    ASSERT_TRUE(moved && moved->isChord());
    EXPECT_EQ(moved->ticks(), Fraction(3, 256));
    EXPECT_EQ(moved->durationType().type(), DurationType::V_128TH);
    EXPECT_EQ(moved->durationType().dots(), 1);
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceOntoRestKeepsDotted128th)
{
    expectMovedWithExactDottedType(0);
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceIntoEmptyVoiceKeepsDotted128th)
{
    expectMovedWithExactDottedType(1);
}

//! The rest has the duration of the note, but no single note value can express it
TEST_F(Engraving_ExchangevoicesTests, changeVoiceOntoRestOfUnrepresentableDuration)
{
    MasterScore* score = readLaidOutScore("unrepresentable-rest");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();

    moveToVoice2(score, crAt(m, Fraction(0, 1), 0));

    EXPECT_EQ(voiceContent(m, 0), "0/1:5/8c ");
    EXPECT_EQ(voiceContent(m, 1), "0/1:5/8 ");
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceFillsHoleAtTupletEnd)
{
    MasterScore* score = readLaidOutScore("trailing-hole");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    removeRests(score, m, { Fraction(2, 3) });
    EXPECT_TRUE(ScoreRW::saveScore(score, "trailing-hole-before.mscx"));

    moveToVoice2(score, crAt(m, Fraction(1, 2), 0));

    ChordRest* moved = crAt(m, Fraction(1, 2), 1);
    ASSERT_TRUE(moved && moved->isChord());
    expectNoOverlap(m, 1);
    EXPECT_EQ(voiceContent(m, 1), "0/1:1/3 1/3:1/6 1/2:1/2c ");
    EXPECT_EQ(voiceContent(m->nextMeasure(), 1), "");

    undo(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "trailing-hole-undone.mscx", "trailing-hole-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, changeVoiceKeepsSplitRestInTuplet)
{
    MasterScore* score = readLaidOutScore("split-rest");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();

    moveToVoice2(score, crAt(m, Fraction(5, 48), 0));

    ChordRest* moved = crAt(m, Fraction(5, 48), 1);
    ASSERT_TRUE(moved && moved->isChord());
    for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        if (ChordRest* cr = toChordRest(s->element(1))) {
            EXPECT_TRUE(cr->tuplet()) << "no tuplet at " << cr->rtick().toString().toStdString();
        }
    }
    expectNoOverlap(m, 1);
    EXPECT_EQ(voiceContent(m, 1), "0/1:1/12 1/12:1/48 5/48:1/48c 1/8:1/24 1/6:1/6 1/3:1/3 2/3:1/3 ");
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, pasteTupletOntoStretchedStaff)
{
    MasterScore* score = readLaidOutScore("stretched-paste-tuplet");
    ASSERT_TRUE(score);
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1->nextMeasure();
    EXPECT_TRUE(ScoreRW::saveScore(score, "stretched-paste-tuplet-before.mscx"));

    ChordRest* first = crAt(m1, Fraction(0, 1), 0);
    ASSERT_TRUE(first && first->tuplet());
    copyPaste(score, first, toChordRest(first->tuplet()->elements().back()), crAt(m2, Fraction(0, 1), 0));

    expectNoOverlap(m2, 0);
    EXPECT_EQ(voiceContent(m2, 0), "0/1:1/9c 1/9:1/9c 2/9:1/9c 1/3:1/6c 1/2:1/6c 2/3:1/6c 5/6:1/6c ");

    undo(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "stretched-paste-tuplet-undone.mscx", "stretched-paste-tuplet-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, pasteOverHoleBeforeTupletMember)
{
    // The half note ends where a triplet with a leading hole ends
    MasterScore* score = readLaidOutScore("paste-over-nested-hole");
    ASSERT_TRUE(score);
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1->nextMeasure();
    removeRests(score, m1, { Fraction(1, 4) });
    EXPECT_TRUE(ScoreRW::saveScore(score, "paste-over-nested-hole-before.mscx"));

    ChordRest* src = crAt(m2, Fraction(0, 1), 1);
    copyPaste(score, src, src, crAt(m1, Fraction(0, 1), 0));

    expectNoOverlap(m1, 1);
    EXPECT_EQ(voiceContent(m1, 1), "0/1:1/2c 1/2:1/4c 3/4:1/4 ");

    undo(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "paste-over-nested-hole-undone.mscx", "paste-over-nested-hole-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, pasteReplacesTupletWithLeadingHole)
{
    MasterScore* score = readLaidOutScore("paste-holed-tuplet");
    ASSERT_TRUE(score);
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1->nextMeasure();
    Measure* m3 = m2->nextMeasure();
    Measure* m4 = m3->nextMeasure();
    removeRests(score, m3, { Fraction(0, 1) });
    EXPECT_TRUE(ScoreRW::saveScore(score, "paste-holed-tuplet-before.mscx"));

    copyPaste(score, crAt(m1, Fraction(0, 1), 0), crAt(m2, Fraction(3, 4), 0), crAt(m3, Fraction(0, 1), 0));

    const std::string quarters = "0/1:1/4c 1/4:1/4c 1/2:1/4c 3/4:1/4c ";
    for (Measure* m : { m3, m4 }) {
        EXPECT_EQ(voiceContent(m, 0), quarters);
        EXPECT_EQ(voiceContent(m, 1), quarters);
    }

    undo(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "paste-holed-tuplet-undone.mscx", "paste-holed-tuplet-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, pasteIntoLeadingTupletHoleOfEmptyVoiceChangesNothing)
{
    // Voice 2 has nothing before the destination, which is inside a triplet whose first element is missing
    MasterScore* score = readLaidOutScore("paste-into-hole");
    ASSERT_TRUE(score);
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1->nextMeasure();
    removeRests(score, m2, { Fraction(0, 1) });
    EXPECT_TRUE(ScoreRW::saveScore(score, "paste-into-hole-before.mscx"));

    ChordRest* src = crAt(m1, Fraction(0, 1), 1);
    copyPaste(score, src, src, crAt(m2, Fraction(1, 16), 0));

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "paste-into-hole-after.mscx", "paste-into-hole-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, slashFillIntoTrailingHole)
{
    // Voice 2 has a rest on beat 1 and nothing after it
    MasterScore* score = readLaidOutScore("slashfill-trailing-hole");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    removeRests(score, m, { Fraction(1, 4), Fraction(1, 2), Fraction(3, 4) });

    score->deselectAll();
    score->select(crAt(m, Fraction(1, 4), 0), SelectType::RANGE, 0);
    score->select(crAt(m, Fraction(3, 4), 0), SelectType::RANGE, 0);
    score->startCmd(TranslatableString::untranslatable("Slash fill"));
    EditSlashNotation::slashFill(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();

    expectNoOverlap(m, 1);
    EXPECT_EQ(voiceContent(m, 1), "0/1:1/4 1/4:1/4c 1/2:1/4c 3/4:1/4c ");
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, pasteTwoVoicesIntoTrailingHole)
{
    MasterScore* score = readLaidOutScore("paste-trailing-hole");
    ASSERT_TRUE(score);
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1->nextMeasure();
    removeRests(score, m2, { Fraction(1, 4), Fraction(1, 2), Fraction(3, 4) });
    EXPECT_TRUE(ScoreRW::saveScore(score, "paste-trailing-hole-before.mscx"));

    copyPaste(score, crAt(m1, Fraction(0, 1), 0), crAt(m1, Fraction(3, 4), 0), crAt(m2, Fraction(0, 1), 0));

    const std::string quarters = "0/1:1/4c 1/4:1/4c 1/2:1/4c 3/4:1/4c ";
    EXPECT_EQ(voiceContent(m2, 0), quarters);
    EXPECT_EQ(voiceContent(m2, 1), quarters);

    undo(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "paste-trailing-hole-undone.mscx", "paste-trailing-hole-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

TEST_F(Engraving_ExchangevoicesTests, pasteAcrossBarlineBeforeHole)
{
    // The pasted half note continues into a measure where voice 2 starts with a hole
    MasterScore* score = readLaidOutScore("paste-across-barline");
    ASSERT_TRUE(score);
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1->nextMeasure();
    Measure* m3 = m2->nextMeasure();
    removeRests(score, m2, { Fraction(0, 1), Fraction(1, 4) });
    EXPECT_TRUE(ScoreRW::saveScore(score, "paste-across-barline-before.mscx"));

    ChordRest* src = crAt(m3, Fraction(0, 1), 1);
    copyPaste(score, src, src, crAt(m1, Fraction(3, 4), 0));

    expectNoOverlap(m2, 1);
    EXPECT_EQ(voiceContent(m1, 1), "0/1:1/4 1/4:1/4 1/2:1/4 3/4:1/4c ");
    EXPECT_EQ(voiceContent(m2, 1), "0/1:1/4c 1/4:1/4 1/2:1/4c 3/4:1/4 ");

    undo(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "paste-across-barline-undone.mscx", "paste-across-barline-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}
