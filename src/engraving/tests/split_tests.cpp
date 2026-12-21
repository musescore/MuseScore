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
#include "engraving/dom/chordrest.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/volta.h"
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

static std::vector<Slur*> slurs(const Score* score)
{
    std::vector<Slur*> result;
    for (const auto& [tick, spanner] : score->spanner()) {
        if (spanner->isSlur()) {
            result.push_back(toSlur(spanner));
        }
    }
    return result;
}

static bool isInScore(const Score* score, const Measure* measure)
{
    for (const Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        if (m == measure) {
            return true;
        }
    }
    return false;
}

static void splitMeasureAt(MasterScore* score, const Fraction& tick)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving split tests"), [&](auto& tx) {
        SplitJoinMeasure::splitMeasure(tx, score, tick);
    });
}

TEST_F(Engraving_SplitTests, splitSlurStartingInMeasure) {
    // Splitting a measure in which a slur starts must keep that slur, not duplicate it,
    // and anchor it in the new measures rather than the removed one
    MasterScore* score = ScoreRW::readScore(SPLIT_DATA_DIR + "split295207.mscx");
    ASSERT_TRUE(score);

    const std::vector<Slur*> slursBefore = slurs(score);
    ASSERT_EQ(slursBefore.size(), 2);

    // the second slur starts on the second chord of measure 2 (in 2/4), where the measure is split
    const Fraction splitTick(5, 4);
    Slur* slur = slursBefore.back();
    ASSERT_EQ(slur->tick(), splitTick);
    EngravingItem* startBefore = slur->startElement();
    EngravingItem* endBefore = slur->endElement();

    auto checkAnchoredInNewMeasures = [&]() {
        EXPECT_EQ(slurs(score), slursBefore);
        for (Slur* s : slurs(score)) {
            ASSERT_TRUE(s->startCR());
            ASSERT_TRUE(s->endCR());
            EXPECT_TRUE(isInScore(score, s->startCR()->measure()));
            EXPECT_TRUE(isInScore(score, s->endCR()->measure()));
        }
        EXPECT_EQ(slur->tick(), splitTick);
        EXPECT_EQ(slur->startCR()->measure()->tick(), splitTick);
        EXPECT_NE(slur->startElement(), startBefore);
        EXPECT_EQ(slur->endElement(), endBefore); // the measure it ends in is untouched
    };

    splitMeasureAt(score, splitTick);
    checkAnchoredInNewMeasures();

    score->undoRedo(true, nullptr);
    EXPECT_EQ(slurs(score), slursBefore);
    EXPECT_EQ(slur->startElement(), startBefore);
    EXPECT_EQ(slur->endElement(), endBefore);

    score->undoRedo(false, nullptr);
    checkAnchoredInNewMeasures();

    delete score;
}

TEST_F(Engraving_SplitTests, splitSlurOnGraceNotes) {
    // A slur starting or ending on a grace note must still do so after splitting the measure it starts in
    MasterScore* score = ScoreRW::readScore(SPLIT_DATA_DIR + "split295207.mscx");
    ASSERT_TRUE(score);

    const Fraction splitTick(5, 4);
    Slur* slur = slurs(score).back();
    ASSERT_EQ(slur->tick(), splitTick);
    Chord* startChord = toChord(slur->startCR());
    Chord* endChord = toChord(slur->endCR());

    Chord* startGrace = nullptr;
    Chord* endGrace = nullptr;
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving split tests"), [&](auto&) {
        startGrace = score->setGraceNote(startChord, startChord->upNote()->pitch(), NoteType::APPOGGIATURA,
                                         Constants::DIVISION / 2)->chord();
        endGrace = score->setGraceNote(endChord, endChord->upNote()->pitch(), NoteType::APPOGGIATURA,
                                       Constants::DIVISION / 2)->chord();
    });

    // move the slur onto the grace chords, as reading a score with such a slur would
    ASSERT_TRUE(muse::contains(startChord->startingSpanners(), static_cast<Spanner*>(slur)));
    ASSERT_TRUE(muse::contains(endChord->endingSpanners(), static_cast<Spanner*>(slur)));
    startChord->removeStartingSpanner(slur);
    endChord->removeEndingSpanner(slur);
    slur->setStartElement(startGrace);
    slur->setEndElement(endGrace);
    startGrace->addStartingSpanner(slur);
    endGrace->addEndingSpanner(slur);

    splitMeasureAt(score, splitTick);

    ASSERT_EQ(slurs(score).size(), 2);
    ChordRest* newStart = slur->startCR();
    ASSERT_TRUE(newStart);
    ASSERT_TRUE(newStart->isGrace());
    EXPECT_NE(newStart, startGrace);
    EXPECT_EQ(newStart->tick(), splitTick);
    EXPECT_TRUE(isInScore(score, newStart->measure()));
    EXPECT_EQ(slur->endElement(), endGrace);

    // the slur is registered with the grace chords, not with the chords they belong to
    Chord* newStartGrace = toChord(newStart);
    Chord* newStartChord = toChord(newStartGrace->ownershipParent());
    EXPECT_TRUE(muse::contains(newStartGrace->startingSpanners(), static_cast<Spanner*>(slur)));
    EXPECT_FALSE(muse::contains(newStartChord->startingSpanners(), static_cast<Spanner*>(slur)));
    EXPECT_TRUE(muse::contains(endGrace->endingSpanners(), static_cast<Spanner*>(slur)));
    EXPECT_FALSE(muse::contains(endChord->endingSpanners(), static_cast<Spanner*>(slur)));

    score->undoRedo(true, nullptr);
    EXPECT_EQ(slur->startElement(), startGrace);
    EXPECT_EQ(slur->endElement(), endGrace);
    EXPECT_TRUE(muse::contains(startGrace->startingSpanners(), static_cast<Spanner*>(slur)));
    EXPECT_FALSE(muse::contains(startChord->startingSpanners(), static_cast<Spanner*>(slur)));
    EXPECT_TRUE(muse::contains(endGrace->endingSpanners(), static_cast<Spanner*>(slur)));
    EXPECT_FALSE(muse::contains(endChord->endingSpanners(), static_cast<Spanner*>(slur)));

    score->undoRedo(false, nullptr);
    EXPECT_EQ(slur->startElement(), newStartGrace);
    EXPECT_EQ(slur->endElement(), endGrace);
    EXPECT_TRUE(muse::contains(newStartGrace->startingSpanners(), static_cast<Spanner*>(slur)));
    EXPECT_FALSE(muse::contains(newStartChord->startingSpanners(), static_cast<Spanner*>(slur)));
    EXPECT_TRUE(muse::contains(endGrace->endingSpanners(), static_cast<Spanner*>(slur)));
    EXPECT_FALSE(muse::contains(endChord->endingSpanners(), static_cast<Spanner*>(slur)));

    delete score;
}

TEST_F(Engraving_SplitTests, splitMeasureBeforeVolta) {
    // Splitting the measure before a volta must not extend the volta into the new measures
    MasterScore* score = ScoreRW::readScore(SPLIT_DATA_DIR + "split295207.mscx");
    ASSERT_TRUE(score);

    // measure 2 is in 2/4 from 1 to 3/2; the volta covers measure 3
    Measure* voltaMeasure = score->tick2measure(Fraction(3, 2));
    ASSERT_TRUE(voltaMeasure);
    ASSERT_EQ(voltaMeasure->tick(), Fraction(3, 2));

    Volta* volta = Factory::createVolta(score->dummy());
    volta->setTick(voltaMeasure->tick());
    volta->setTicks(voltaMeasure->ticks());
    volta->setTrack(0);
    volta->setTrack2(0);
    volta->setEndings({ 1 });
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving split tests"), [&](auto&) {
        score->undoAddElement(volta);
    });
    ASSERT_EQ(volta->startElement(), voltaMeasure);

    auto checkVolta = [&]() {
        EXPECT_EQ(volta->tick(), voltaMeasure->tick());
        EXPECT_EQ(volta->ticks(), voltaMeasure->ticks());
        EXPECT_EQ(volta->startElement(), voltaMeasure);
        EXPECT_EQ(volta->endElement(), voltaMeasure);
    };

    splitMeasureAt(score, Fraction(5, 4));
    checkVolta();

    score->undoRedo(true, nullptr);
    checkVolta();

    score->undoRedo(false, nullptr);
    checkVolta();

    delete score;
}
