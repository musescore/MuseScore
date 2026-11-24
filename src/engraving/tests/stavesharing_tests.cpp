/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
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

#include "engraving/dom/beam.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/keysig.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/sharedpart.h"
#include "engraving/dom/tie.h"
#include "engraving/dom/timesig.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/tuplet.h"
#include "engraving/dom/stavesharingchange.h"
#include "engraving/dom/stavesharinglabel.h"
#include "engraving/dom/system.h"

#include "engraving/editing/editclef.h"
#include "engraving/editing/editkeysig.h"
#include "engraving/editing/editstavesharing.h"
#include "engraving/editing/edittimesig.h"
#include "engraving/editing/flip.h"
#include "engraving/editing/noteinput.h"
#include "engraving/editing/splitjoinmeasure.h"
#include "engraving/editing/transaction/transaction.h"

#include "global/async/asyncable.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t STAVE_SHARING_DIR("stavesharing_data/");

class Engraving_StaveSharingTests : public ::testing::Test, public muse::async::Asyncable
{
};

void collectSharedAndOriginParts(MasterScore* score, SharedPart** sharedPart, std::vector<Part*>& originParts)
{
    *sharedPart = nullptr;
    originParts.clear();

    for (Part* part : score->parts()) {
        if (part->isSharedPart()) {
            *sharedPart = toSharedPart(part);
        } else if (part->sharedPart()) {
            originParts.push_back(part);
        }
    }
}

bool checkSharedPartExist(SharedPart* sharedPart, const std::vector<Part*>& originParts)
{
    if (!(sharedPart && sharedPart->originParts() == originParts)) {
        return false;
    }

    for (Part* part : originParts) {
        if (part->sharedPart() != sharedPart) {
            return false;
        }
    }

    return true;
}

bool checkSharedPartNotExist(SharedPart* sharedPart, const std::vector<Part*>& originParts)
{
    if (sharedPart) {
        return false;
    }

    for (Part* part : originParts) {
        if (part->sharedPart()) {
            return false;
        }
    }

    return true;
}

static std::vector<Fraction> userModifiedStaveSharingTicks(const Score* score, const SharedPart* sharedPart)
{
    std::vector<Fraction> ticks;
    for (const auto& [tick, state] : sharedPart->staveSharingStatesBetweenTicks(Fraction(0, 1), score->endTick())) {
        if (state.isUserModified()) {
            ticks.push_back(tick);
        }
    }
    return ticks;
}

void checkSharedKeysMatchOrigins(const SharedPart* sharedPart, const Fraction& tick)
{
    // Each shared staff in use should show the same written key as the origin part mapped to its first voice
    size_t checkedStaves = 0;
    for (const Staff* sharedStaff : sharedPart->staves()) {
        const Part* originPart = sharedPart->originPartForStaff(sharedStaff->idx(), tick);
        if (!originPart) {
            continue;
        }

        ++checkedStaves;
        EXPECT_EQ(sharedStaff->key(tick), originPart->staff(0)->key(tick))
            << "shared staff " << sharedStaff->idx() << " at tick " << tick.ticks();
    }

    EXPECT_GT(checkedStaves, 0);
}

void toggleConcertPitch(MasterScore* score)
{
    for (bool concertPitch : { true, false }) {
        score->startCmd(muse::TranslatableString::untranslatable("Toggle concert pitch"));
        score->cmdConcertPitchChanged(concertPitch);
        score->endCmd();
    }
}

TEST_F(Engraving_StaveSharingTests, testCreateSharedPart)
{
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);

    EXPECT_TRUE(checkSharedPartExist(sharedPart, originParts));

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testCreateSharedPartUndoRedo)
{
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    score->undoRedo(true, nullptr);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);

    EXPECT_TRUE(checkSharedPartNotExist(sharedPart, originParts));

    score->undoRedo(false, nullptr);

    collectSharedAndOriginParts(score, &sharedPart, originParts);

    EXPECT_TRUE(checkSharedPartExist(sharedPart, originParts));

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testDeleteSharedStaves)
{
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);

    EXPECT_TRUE(checkSharedPartExist(sharedPart, originParts));

    score->startCmd(muse::TranslatableString::untranslatable("Remove shared part"));
    score->cmdRemovePart(sharedPart);
    score->endCmd();

    collectSharedAndOriginParts(score, &sharedPart, originParts);
    EXPECT_TRUE(checkSharedPartNotExist(sharedPart, originParts));

    score->undoRedo(true, nullptr);

    collectSharedAndOriginParts(score, &sharedPart, originParts);
    EXPECT_TRUE(checkSharedPartExist(sharedPart, originParts));

    Part* partToRemove = originParts.front();
    score->startCmd(muse::TranslatableString::untranslatable("Remove origin part"));
    score->cmdRemovePart(partToRemove);
    score->endCmd();

    collectSharedAndOriginParts(score, &sharedPart, originParts);
    EXPECT_FALSE(partToRemove->sharedPart());
    EXPECT_FALSE(muse::contains(sharedPart->originParts(), partToRemove));

    partToRemove = originParts.front();
    score->startCmd(muse::TranslatableString::untranslatable("Remove origin part"));
    score->cmdRemovePart(partToRemove);
    score->endCmd();

    collectSharedAndOriginParts(score, &sharedPart, originParts);
    EXPECT_FALSE(sharedPart);
    EXPECT_TRUE(originParts.empty());
}

TEST_F(Engraving_StaveSharingTests, testSaveReloadStaveSharing)
{
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "staveSharing", STAVE_SHARING_DIR + "staveSharing_00_ref.mscx"));

    delete score;

    score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00_ref.mscx");
    ASSERT_TRUE(score);

    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);

    EXPECT_TRUE(checkSharedPartExist(sharedPart, originParts));

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testChangeDurationAfterUndoingStaveSharing)
{
    // [GIVEN] A score of 1 measure with 2 staves and stave sharing disabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_01.mscx");
    ASSERT_TRUE(score);

    // [THEN] Check rest has no shared item yet
    Measure* m1 = score->firstMeasure();
    ChordRest* cr1 = m1->findChordRest(Fraction(0, 1), 0);
    EXPECT_TRUE(cr1 && cr1->isRest());
    ASSERT_FALSE(cr1->sharedItem());

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    // [THEN] Rest should have a shared item now
    ASSERT_TRUE(cr1->sharedItem());

    // [WHEN] Stave sharing is disabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Disable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, false);
    });

    // [THEN] Rest should stll have a shared item, as the shared parts still exist
    ASSERT_TRUE(cr1->sharedItem());

    // [WHEN] Undo twice
    // Undo "Disable stave sharing"
    score->undoRedo(true, nullptr);
    // Undo "Enable stave sharing" - creation of the stave sharing groups is now undone
    score->undoRedo(true, nullptr);

    // [THEN] The shared item should have been removed from the score and disconnected from the origin rest
    ASSERT_FALSE(cr1->sharedItem());

    // [THEN] Shared parts should have been removed
    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    EXPECT_TRUE(checkSharedPartNotExist(sharedPart, originParts));

    // [WHEN] The rest's duration is changed
    score->startCmd(muse::TranslatableString::untranslatable("Change rest duration"));
    score->changeCRlen(cr1, TDuration(DurationType::V_QUARTER));
    score->endCmd();

    // [THEN] We should not crash

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testChangeChordAfterUndoingStaveSharing)
{
    // [GIVEN] A score of 1 measure with 2 staves, each starting with a chord with a staccato, and stave sharing disabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_02.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    std::vector<Chord*> chords;
    for (track_idx_t track : { track_idx_t(0), track_idx_t(VOICES) }) {
        ChordRest* cr = m1->findChordRest(Fraction(0, 1), track);
        ASSERT_TRUE(cr && cr->isChord());
        chords.push_back(toChord(cr));
    }

    for (Chord* chord : chords) {
        ASSERT_EQ(chord->notes().size(), 1);
        ASSERT_EQ(chord->articulations().size(), 1);
    }

    // [THEN] Check the chord's children have no shared items yet
    for (Chord* chord : chords) {
        ASSERT_FALSE(chord->notes().front()->sharedItem());
        ASSERT_FALSE(chord->articulations().front()->sharedItem());
    }

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    // [THEN] Notes and articulations should have shared items now, but chords should not
    for (Chord* chord : chords) {
        ASSERT_FALSE(chord->sharedItem());
        ASSERT_TRUE(chord->notes().front()->sharedItem());
        ASSERT_TRUE(chord->articulations().front()->sharedItem());
    }

    // [WHEN] Stave sharing is disabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Disable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, false);
    });

    // [THEN] Notes and articulations should still have shared items, as the shared parts still exist
    for (Chord* chord : chords) {
        ASSERT_TRUE(chord->notes().front()->sharedItem());
        ASSERT_TRUE(chord->articulations().front()->sharedItem());
    }

    // [WHEN] Undo twice
    // Undo "Disable stave sharing"
    score->undoRedo(true, nullptr);
    // Undo "Enable stave sharing" - creation of the stave sharing groups is now undone
    score->undoRedo(true, nullptr);

    // [THEN] The shared chord's children should have been removed from the score and disconnected from the origin items
    for (Chord* chord : chords) {
        EXPECT_FALSE(chord->notes().front()->sharedItem());
        EXPECT_FALSE(chord->articulations().front()->sharedItem());
    }

    // [THEN] Shared parts should have been removed
    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    EXPECT_TRUE(checkSharedPartNotExist(sharedPart, originParts));

    // [WHEN] The chord's duration is changed
    score->startCmd(muse::TranslatableString::untranslatable("Change chord duration"));
    score->changeCRlen(chords.front(), TDuration(DurationType::V_HALF));
    score->endCmd();

    // [THEN] We should not crash

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testFlipTieAfterUndoingStaveSharing)
{
    // [GIVEN] A score of 1 measure with 2 staves, the first containing a tie, and stave sharing disabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_03.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ChordRest* cr = m1->findChordRest(Fraction(0, 1), 0);
    ASSERT_TRUE(cr && cr->isChord());
    Tie* tie = toChord(cr)->notes().front()->tieFor();
    ASSERT_TRUE(tie);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    // [WHEN] Stave sharing is disabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Disable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, false);
    });

    // [WHEN] Undo twice
    // Undo "Disable stave sharing"
    score->undoRedo(true, nullptr);
    // Undo "Enable stave sharing" - creation of the stave sharing groups is now undone
    score->undoRedo(true, nullptr);

    // [THEN] Shared parts should have been removed
    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    EXPECT_TRUE(checkSharedPartNotExist(sharedPart, originParts));

    // [WHEN] The tie is selected and its direction flipped twice
    ASSERT_FALSE(tie->segmentsEmpty());
    for (int i = 0; i < 2; ++i) {
        score->select(tie->frontSegment());
        score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Flip tie direction"), [&](Transaction& tx) {
            Flip::flip(tx, score);
        });
    }

    // [THEN] We should not crash

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testLocalClefKeyTimeSigsCopiedToSharedStaves)
{
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_04.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(sharedPart->nstaves(), 2);

    const track_idx_t firstSharedTrack = sharedPart->staff(0)->idx() * VOICES;
    const track_idx_t secondSharedTrack = sharedPart->staff(1)->idx() * VOICES;

    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    Measure* m4 = score->crMeasure(3);
    ASSERT_TRUE(m2 && m3 && m4);

    Segment* clefSeg = m3->findSegmentR(SegmentType::Clef, m3->ticks());
    ASSERT_TRUE(clefSeg);
    EXPECT_TRUE(clefSeg->element(firstSharedTrack) && clefSeg->element(firstSharedTrack)->isClef());
    EXPECT_FALSE(clefSeg->element(secondSharedTrack));

    Segment* timeSigSeg = m4->findSegment(SegmentType::TimeSig, m4->tick());
    ASSERT_TRUE(timeSigSeg);
    EXPECT_TRUE(timeSigSeg->element(firstSharedTrack) && timeSigSeg->element(firstSharedTrack)->isTimeSig());
    EXPECT_FALSE(timeSigSeg->element(secondSharedTrack));

    Segment* keySigSeg = m2->findSegment(SegmentType::KeySig, m2->tick());
    ASSERT_TRUE(keySigSeg);
    EXPECT_TRUE(keySigSeg->element(secondSharedTrack) && keySigSeg->element(secondSharedTrack)->isKeySig());
    EXPECT_FALSE(keySigSeg->element(firstSharedTrack));

    delete score;
}

static std::vector<EngravingItem*> sharedUserClefKeyTimeSigs(MasterScore* score, const SharedPart* sharedPart)
{
    std::vector<EngravingItem*> items;
    for (Segment* seg = score->firstSegment(SegmentType::Clef | SegmentType::KeySig | SegmentType::TimeSig); seg;
         seg = seg->next1(SegmentType::Clef | SegmentType::KeySig | SegmentType::TimeSig)) {
        if (seg->header()) {
            continue;
        }
        for (const Staff* staff : sharedPart->staves()) {
            EngravingItem* item = seg->element(staff2track(staff->idx()));
            if (item && !item->generated()) {
                items.push_back(item);
            }
        }
    }
    return items;
}

TEST_F(Engraving_StaveSharingTests, testSharedClefKeyTimeSigsKeptOnRelayout)
{
    // Relayout must reuse the shared copies of the origins' clefs, key and time signatures rather than recreating them
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_04.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));

    const std::vector<EngravingItem*> before = sharedUserClefKeyTimeSigs(score, sharedPart);
    ASSERT_FALSE(before.empty());

    score->doLayout();

    EXPECT_EQ(sharedUserClefKeyTimeSigs(score, sharedPart), before);
    for (const EngravingItem* item : before) {
        EXPECT_FALSE(item->originItems().empty()) << item->typeName() << " at tick " << item->tick().ticks();
    }

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testTimeShiftMovesSharedTupletsOnce)
{
    // [GIVEN] Two flutes, the second with an eighth triplet on beat 2, and stave sharing enabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_05.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->firstMeasure();
    score->transactionManager()->transaction(muse::TranslatableString("staveSharingTest", "Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();
    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);
    const track_idx_t flute1Track = originParts.front()->staff(0)->idx() * VOICES;

    // [THEN] The second flute and the shared staff each have the triplet on beat 2
    std::set<Tuplet*> tuplets;
    for (Segment* s = m1->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        for (EngravingItem* e : s->elist()) {
            if (e && toChordRest(e)->tuplet()) {
                tuplets.insert(toChordRest(e)->tuplet());
            }
        }
    }
    ASSERT_EQ(tuplets.size(), 2);
    for (Tuplet* t : tuplets) {
        ASSERT_EQ(t->tick(), Fraction(1, 4));
    }

    // [WHEN] A quarter is inserted on the first flute's beat 1
    InputState& is = score->inputState();
    is.setDuration(DurationType::V_QUARTER);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::TIMEWISE);
    is.setTrack(flute1Track);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    score->select(toChord(is.cr())->upNote());
    is.setTrack(flute1Track);
    score->transactionManager()->transaction(muse::TranslatableString("staveSharingTest", "Insert note"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, score, NoteInputParams { 0 }, false, false);
    });

    // [THEN] Both triplets move to beat 3, once
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(m1->ticks(), Fraction(5, 4));
    for (Tuplet* t : tuplets) {
        EXPECT_EQ(t->tick(), Fraction(2, 4));
        EXPECT_EQ(t->elements().front()->tick(), Fraction(2, 4));
    }

    // [WHEN] Undo
    score->undoRedo(true, nullptr);

    // [THEN] Both triplets are back on beat 2
    for (Tuplet* t : tuplets) {
        EXPECT_EQ(t->tick(), Fraction(1, 4));
    }

    // [WHEN] Redo, then remove the inserted quarter
    score->undoRedo(false, nullptr);
    is.setNoteEntryMode(false);
    score->select(toChord(m1->findChordRest(m1->tick(), flute1Track))->upNote());
    score->transactionManager()->transaction(muse::TranslatableString("staveSharingTest", "Remove time"), [&](Transaction& tx) {
        score->cmdTimeDelete(tx);
    });

    // [THEN] Both triplets move back to beat 2, once
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(m1->ticks(), Fraction(4, 4));
    for (Tuplet* t : tuplets) {
        EXPECT_EQ(t->tick(), Fraction(1, 4));
        EXPECT_EQ(t->elements().front()->tick(), Fraction(1, 4));
    }
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testDefualtStaveSharingPatterns)
{
    // [GIVEN] A score of 5 measures with 2 flute staves
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_15.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();
    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);

    const track_idx_t firstOriginTrack = originParts.at(0)->staff(0)->idx() * VOICES;
    const track_idx_t secondOriginTrack = originParts.at(1)->staff(0)->idx() * VOICES;
    const track_idx_t sharedVoice1Track = sharedPart->staff(0)->idx() * VOICES;
    const track_idx_t sharedVoice2Track = sharedVoice1Track + 1;

    EXPECT_EQ(firstOriginTrack,  8);
    EXPECT_EQ(secondOriginTrack, 12);
    EXPECT_EQ(sharedVoice1Track, 0);
    EXPECT_EQ(sharedVoice2Track, 1);

    // [THEN] Each measure should have the expected default track mapping
    const std::vector<SharedTrackMap> expectedTrackMaps = {
        { { firstOriginTrack, sharedVoice1Track }, { secondOriginTrack, sharedVoice1Track } }, // m1: unison
        { { firstOriginTrack, sharedVoice1Track }, { secondOriginTrack, sharedVoice2Track } }, // m2: different rhythms, 2
        { { firstOriginTrack, sharedVoice1Track }, { secondOriginTrack, sharedVoice1Track } }, // m3: unison
        { { firstOriginTrack, sharedVoice1Track }, { secondOriginTrack, sharedVoice2Track } }, // m4: 2nd staff has bar rest
        { { firstOriginTrack, sharedVoice1Track }, { secondOriginTrack, sharedVoice2Track } }, // m5: 1st staff has bar rest
    };

    for (size_t i = 0; i < expectedTrackMaps.size(); ++i) {
        Measure* m = score->crMeasure(static_cast<int>(i));
        ASSERT_TRUE(m);
        const SharedTrackMap& trackMap = sharedPart->staveSharingStateAtTick(m->tick()).sharedTrackMap();
        EXPECT_EQ(trackMap, expectedTrackMaps.at(i)) << "Measure " << i + 1 << ": " << dump(trackMap);
    }

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

static const Chord* chordInMeasure(const Measure* m, track_idx_t track)
{
    const Segment* seg = m ? m->first(SegmentType::ChordRest) : nullptr;
    const EngravingItem* item = seg ? seg->element(track) : nullptr;
    return item && item->isChord() ? toChord(item) : nullptr;
}

static std::vector<int> chordPitchesInMeasure(const Measure* m, track_idx_t track)
{
    const Chord* chord = chordInMeasure(m, track);
    std::vector<int> pitches;
    if (chord) {
        for (const Note* note : chord->notes()) {
            pitches.push_back(note->pitch());
        }
    }
    std::sort(pitches.begin(), pitches.end());
    return pitches;
}

static std::vector<StaveSharingLabel*> staveSharingLabels(const Measure* m, const Fraction& tick, track_idx_t track)
{
    const Segment* seg = m ? m->findSegment(SegmentType::ChordRest, tick) : nullptr;
    std::vector<StaveSharingLabel*> labels;
    if (seg) {
        for (EngravingItem* item : seg->annotations()) {
            if (item->isStaveSharingLabel() && item->track() == track) {
                labels.push_back(toStaveSharingLabel(item));
            }
        }
    }
    return labels;
}

static std::vector<String> staveSharingLabelTexts(const Measure* m, const Fraction& tick, track_idx_t track)
{
    std::vector<String> texts;
    for (const StaveSharingLabel* label : staveSharingLabels(m, tick, track)) {
        texts.push_back(label->xmlText());
    }
    return texts;
}

static std::vector<String> staveSharingLabelTexts(const Measure* m, track_idx_t track)
{
    return m ? staveSharingLabelTexts(m, m->tick(), track) : std::vector<String> {};
}

static void setUserTrackMap(MasterScore* score, SharedPart* sharedPart, Measure* m, const SharedTrackMap& userTrackMap)
{
    Segment* seg = m->first(SegmentType::ChordRest);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, seg, sharedPart, false);
        for (const auto& [originTrack, sharedTrack] : userTrackMap) {
            EditStaveSharing::setTrackMapping(tx, seg, sharedPart, originTrack, sharedTrack);
        }
    });
    score->doLayout();
}

TEST_F(Engraving_StaveSharingTests, testChordsDontCombine)
{
    // [GIVEN] 3 flutes, with one measure per system:
    // m1: flute 1 plays a chord, flutes 2 and 3 play single notes
    // m2: flutes 1 and 2 play the same chord
    // m3: flutes 1 and 2 play different chords with the same number of notes, flute 3 has a bar rest
    // m5: all three flutes play the same chord with the same grace note
    // (m4, with flute 1 in two voices, isn't checked here)
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_23.mscx");
    ASSERT_TRUE(score);
    ASSERT_FALSE(score->style().styleB(Sid::allowVoiceCrossing));

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared1Voice2 = staff2track(sharedPart->staff(0)->idx(), 1);
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());
    const track_idx_t shared2Voice2 = staff2track(sharedPart->staff(1)->idx(), 1);
    const track_idx_t shared3 = staff2track(sharedPart->staff(2)->idx());

    // [THEN] Instruments with chords have a voice to themselves
    const std::map<int, SharedTrackMap> expectedTrackMaps = {
        { 0, { { origin1, shared1 }, { origin2, shared1Voice2 }, { origin3, shared1Voice2 } } }, // m1: chord in its own voice
        { 1, { { origin1, shared1 }, { origin2, shared2 }, { origin3, shared2Voice2 } } },       // m2: identical chords don't combine
        { 2, { { origin1, shared1 }, { origin2, shared1Voice2 }, { origin3, shared2 } } },       // m3: different chords don't combine
        { 4, { { origin1, shared1 }, { origin2, shared2 }, { origin3, shared3 } } },             // m5: nor with grace notes
    };

    for (const auto& [measureIdx, expectedTrackMap] : expectedTrackMaps) {
        Measure* m = score->crMeasure(measureIdx);
        ASSERT_TRUE(m);
        const SharedTrackMap& trackMap = sharedPart->staveSharingStateAtTick(m->tick()).sharedTrackMap();
        EXPECT_EQ(trackMap, expectedTrackMap) << "Measure " << measureIdx + 1 << ": " << dump(trackMap);
    }

    // [THEN] Every note of a chord is copied to the shared stave
    const Measure* m1 = score->crMeasure(0);
    const Measure* m2 = score->crMeasure(1);
    const Measure* m3 = score->crMeasure(2);
    const Measure* m5 = score->crMeasure(4);
    EXPECT_EQ(chordPitchesInMeasure(m1, shared1), (std::vector<int> { 72, 76 }));
    EXPECT_EQ(chordPitchesInMeasure(m1, shared1Voice2), (std::vector<int> { 65, 67 }));
    EXPECT_EQ(chordPitchesInMeasure(m2, shared1), (std::vector<int> { 72, 76 }));
    EXPECT_EQ(chordPitchesInMeasure(m2, shared2), (std::vector<int> { 72, 76 }));
    EXPECT_EQ(chordPitchesInMeasure(m3, shared1), (std::vector<int> { 72, 76 }));
    EXPECT_EQ(chordPitchesInMeasure(m3, shared1Voice2), (std::vector<int> { 67, 71 }));

    // [THEN] Each flute's grace note is copied to its own shared chord, with no unison
    for (track_idx_t sharedTrack : { shared1, shared2, shared3 }) {
        const Chord* sharedChord = chordInMeasure(m5, sharedTrack);
        ASSERT_TRUE(sharedChord);
        ASSERT_EQ(sharedChord->graceNotes().size(), 1);
        const std::vector<Note*>& graceNotes = sharedChord->graceNotes().front()->notes();
        ASSERT_EQ(graceNotes.size(), 1);
        EXPECT_EQ(graceNotes.front()->pitch(), 74);
        EXPECT_EQ(graceNotes.front()->originItems().size(), 1);
    }

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testUserTrackMapCombinesUnisonChords)
{
    // [GIVEN] 3 flutes, with flutes 1 and 2 playing the same chord in measure 2, and stave sharing enabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_23.mscx");
    ASSERT_TRUE(score);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    // [WHEN] A user track map puts flutes 1 and 2 in the same voice in measure 2
    Measure* m2 = score->crMeasure(1);
    ASSERT_TRUE(m2);
    const SharedTrackMap userTrackMap = { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared2 } };
    setUserTrackMap(score, sharedPart, m2, userTrackMap);

    // [THEN] The user track map is valid and used
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m2->tick());
    ASSERT_TRUE(state && state->userTrackMap());
    EXPECT_TRUE(state->isUserMapValid());
    EXPECT_EQ(state->sharedTrackMap(), userTrackMap) << dump(state->sharedTrackMap());

    // [THEN] The chords are combined note by note
    const Chord* sharedChord = chordInMeasure(m2, shared1);
    ASSERT_TRUE(sharedChord);
    ASSERT_EQ(sharedChord->notes().size(), 2);
    for (const Note* note : sharedChord->notes()) {
        EXPECT_EQ(note->originItems().size(), 2);
    }

    // [THEN] The chord has a single unison label for the 2 flutes
    const String expectedLabel = score->style().styleSt(Sid::textForUnisonLabel) + u"2";
    EXPECT_EQ(staveSharingLabelTexts(m2, shared1), (std::vector<String> { expectedLabel }));

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testUserTrackMapRejectsDifferentChords)
{
    // [GIVEN] 3 flutes, with flutes 1 and 2 playing different chords with the same number of notes in measure 3
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_23.mscx");
    ASSERT_TRUE(score);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared1Voice2 = staff2track(sharedPart->staff(0)->idx(), 1);
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    // [WHEN] A user track map puts flutes 1 and 2 in the same voice in measure 3
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m3);
    setUserTrackMap(score, sharedPart, m3, { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared2 } });

    // [THEN] The user track map is invalid, and the computed map is used
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m3->tick());
    ASSERT_TRUE(state && state->userTrackMap());
    EXPECT_FALSE(state->isUserMapValid());
    const SharedTrackMap computedTrackMap = { { origin1, shared1 }, { origin2, shared1Voice2 }, { origin3, shared2 } };
    EXPECT_EQ(state->sharedTrackMap(), computedTrackMap) << dump(state->sharedTrackMap());

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testUserTrackMapCombinesUnisonChordsWithGraceNotes)
{
    // [GIVEN] 3 flutes, all playing the same chord with the same grace note in measure 5
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_23.mscx");
    ASSERT_TRUE(score);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());

    // [WHEN] A user track map puts all three flutes in the same voice in measure 5
    Measure* m5 = score->crMeasure(4);
    ASSERT_TRUE(m5);
    const SharedTrackMap userTrackMap = { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared1 } };
    setUserTrackMap(score, sharedPart, m5, userTrackMap);

    // [THEN] The user track map is valid and used
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m5->tick());
    ASSERT_TRUE(state && state->userTrackMap());
    EXPECT_TRUE(state->isUserMapValid());
    EXPECT_EQ(state->sharedTrackMap(), userTrackMap) << dump(state->sharedTrackMap());

    // [THEN] The chords and their grace notes are combined note by note
    const Chord* sharedChord = chordInMeasure(m5, shared1);
    ASSERT_TRUE(sharedChord);
    ASSERT_EQ(sharedChord->notes().size(), 2);
    for (const Note* note : sharedChord->notes()) {
        EXPECT_EQ(note->originItems().size(), 3);
    }
    ASSERT_EQ(sharedChord->graceNotes().size(), 1);
    const std::vector<Note*>& graceNotes = sharedChord->graceNotes().front()->notes();
    ASSERT_EQ(graceNotes.size(), 1);
    EXPECT_EQ(graceNotes.front()->originItems().size(), 3);

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testTiedChordOnSharedStave)
{
    // [GIVEN] 3 flutes, with flute 1 playing a chord in measure 6 tied to the same chord in measure 7
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_23.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());

    const Chord* originM7Chord = chordInMeasure(score->crMeasure(6), origin1);
    ASSERT_TRUE(originM7Chord);
    for (const Note* note : originM7Chord->notes()) {
        ASSERT_TRUE(note->tieBack()) << "origin pitch " << note->pitch();
    }

    // [THEN] Every note of the shared chord in measure 7 is tied from the note of the same pitch in measure 6
    const Chord* m6Chord = chordInMeasure(score->crMeasure(5), shared1);
    const Chord* m7Chord = chordInMeasure(score->crMeasure(6), shared1);
    ASSERT_TRUE(m6Chord && m7Chord);
    ASSERT_EQ(m6Chord->notes().size(), 2);
    ASSERT_EQ(m7Chord->notes().size(), 2);
    for (const Note* note : m7Chord->notes()) {
        const Tie* tieBack = note->tieBack();
        ASSERT_TRUE(tieBack) << "pitch " << note->pitch();
        const Note* startNote = tieBack->startNote();
        ASSERT_TRUE(startNote) << "pitch " << note->pitch();
        EXPECT_EQ(startNote->chord(), m6Chord);
        EXPECT_EQ(startNote->pitch(), note->pitch());
        EXPECT_EQ(tieBack->originItems().size(), 1);
    }

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testMultipleVoicesTakeWholeStave)
{
    // [GIVEN] 3 flutes, with flute 1 having notes in voices 1 and 2 in measure 4
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_23.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const staff_idx_t originStaff1 = originParts.at(0)->staff(0)->idx();
    const track_idx_t origin1 = staff2track(originStaff1);
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const staff_idx_t sharedStaff1 = sharedPart->staff(0)->idx();
    const track_idx_t shared1 = staff2track(sharedStaff1);
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    // [THEN] Flute 1 takes the whole first shared stave, with each of its voices in the same shared voice
    Measure* m4 = score->crMeasure(3);
    ASSERT_TRUE(m4);
    const SharedTrackMap expectedTrackMap = {
        { origin1, shared1 },
        { staff2track(originStaff1, 1), staff2track(sharedStaff1, 1) },
        { staff2track(originStaff1, 2), staff2track(sharedStaff1, 2) },
        { staff2track(originStaff1, 3), staff2track(sharedStaff1, 3) },
        { origin2, shared2 },
        { origin3, shared2 },
    };
    const SharedTrackMap& trackMap = sharedPart->staveSharingStateAtTick(m4->tick()).sharedTrackMap();
    EXPECT_EQ(trackMap, expectedTrackMap) << dump(trackMap);

    // [THEN] Voice 2 of flute 1 is copied to the shared stave
    EXPECT_EQ(chordPitchesInMeasure(m4, shared1), (std::vector<int> { 72 }));
    EXPECT_EQ(chordPitchesInMeasure(m4, staff2track(sharedStaff1, 1)), (std::vector<int> { 60 }));
    EXPECT_EQ(chordPitchesInMeasure(m4, shared2), (std::vector<int> { 65, 69 }));

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testMultipleVoicesAfterSingleVoice)
{
    // [GIVEN] 3 flutes, with flute 2 having notes in voices 1 and 2 in measure 8, and flutes 1 and 3 in one voice
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_23.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const staff_idx_t originStaff2 = originParts.at(1)->staff(0)->idx();
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const staff_idx_t sharedStaff2 = sharedPart->staff(1)->idx();
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared3 = staff2track(sharedPart->staff(2)->idx());

    // [THEN] Flute 2 moves on from the stave flute 1 is on to a stave of its own, and flute 3 moves on to the next stave
    Measure* m8 = score->crMeasure(7);
    ASSERT_TRUE(m8);
    const SharedTrackMap expectedTrackMap = {
        { origin1, shared1 },
        { staff2track(originStaff2, 0), staff2track(sharedStaff2, 0) },
        { staff2track(originStaff2, 1), staff2track(sharedStaff2, 1) },
        { staff2track(originStaff2, 2), staff2track(sharedStaff2, 2) },
        { staff2track(originStaff2, 3), staff2track(sharedStaff2, 3) },
        { origin3, shared3 },
    };
    const SharedTrackMap& trackMap = sharedPart->staveSharingStateAtTick(m8->tick()).sharedTrackMap();
    EXPECT_EQ(trackMap, expectedTrackMap) << dump(trackMap);

    // [THEN] Both voices of flute 2 are copied to its shared stave
    EXPECT_EQ(chordPitchesInMeasure(m8, staff2track(sharedStaff2, 0)), (std::vector<int> { 69 }));
    EXPECT_EQ(chordPitchesInMeasure(m8, staff2track(sharedStaff2, 1)), (std::vector<int> { 60 }));

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testBarRestInVoice2IsNotMultipleVoices)
{
    // [GIVEN] 3 flutes playing compatible single notes in measure 9, with only a bar rest in voice 2 of flute 1
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_23.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());

    // [THEN] The bar rest doesn't count as a second voice, so all three flutes combine into one voice
    Measure* m9 = score->crMeasure(8);
    ASSERT_TRUE(m9);
    const SharedTrackMap expectedTrackMap = { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared1 } };
    const SharedTrackMap& trackMap = sharedPart->staveSharingStateAtTick(m9->tick()).sharedTrackMap();
    EXPECT_EQ(trackMap, expectedTrackMap) << dump(trackMap);
    EXPECT_EQ(chordPitchesInMeasure(m9, shared1), (std::vector<int> { 65, 69, 72 }));

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testItemsOnStaveOfPartWithMultipleVoicesKeepOriginSettings)
{
    // [GIVEN] 3 flutes, with flute 1 having notes in voices 1 and 2 and a dynamic in voice 1 in measure 10
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_23.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());

    Measure* m10 = score->crMeasure(9);
    ASSERT_TRUE(m10);
    Segment* seg = m10->first(SegmentType::ChordRest);
    ASSERT_TRUE(seg);
    const EngravingItem* originDynamic = seg->findAnnotation(ElementType::DYNAMIC, origin1, origin1);
    const EngravingItem* sharedDynamic = seg->findAnnotation(ElementType::DYNAMIC, shared1, shared1);
    ASSERT_TRUE(originDynamic && sharedDynamic);
    ASSERT_EQ(originDynamic->getProperty(Pid::VOICE_ASSIGNMENT).value<VoiceAssignment>(), VoiceAssignment::ALL_VOICE_IN_INSTRUMENT);

    // [THEN] Flute 1 has the stave to itself, so the shared dynamic keeps the voice settings and placement of the origin dynamic
    EXPECT_EQ(sharedDynamic->getProperty(Pid::VOICE_ASSIGNMENT).value<VoiceAssignment>(), VoiceAssignment::ALL_VOICE_IN_INSTRUMENT);
    EXPECT_EQ(sharedDynamic->placement(), originDynamic->placement());

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testUserTrackMapWithMultipleVoices)
{
    // [GIVEN] 3 flutes, with flute 1 having notes in voices 1 and 2 in measure 4, and stave sharing enabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_23.mscx");
    ASSERT_TRUE(score);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const staff_idx_t originStaff1 = originParts.at(0)->staff(0)->idx();
    const track_idx_t origin1 = staff2track(originStaff1);
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const staff_idx_t sharedStaff1 = sharedPart->staff(0)->idx();
    const staff_idx_t sharedStaff2 = sharedPart->staff(1)->idx();
    const track_idx_t shared1 = staff2track(sharedStaff1);
    const track_idx_t shared2 = staff2track(sharedStaff2);

    Measure* m4 = score->crMeasure(3);
    ASSERT_TRUE(m4);
    Segment* seg = m4->first(SegmentType::ChordRest);
    ASSERT_TRUE(seg);

    // Sets a user track map for measure 4 only: adding the change also adds a reset at the start of measure 5
    auto setUserTrackMap = [&](const SharedTrackMap& userTrackMap) {
        score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
            // Layout stores a computed state at the start of each system, so check for a user state
            const std::optional<StaveSharingState> existingState = sharedPart->exactStaveSharingStateAtTick(m4->tick());
            if (!existingState || !existingState->isUserModified()) {
                EditStaveSharing::addStaveSharingChange(tx, seg, sharedPart, false);
            }
            for (const auto& [originTrack, sharedTrack] : userTrackMap) {
                EditStaveSharing::setTrackMapping(tx, seg, sharedPart, originTrack, sharedTrack);
            }
        });
        score->doLayout();
    };

    // [WHEN] A user track map puts flute 2 on the same stave as flute 1
    setUserTrackMap({ { origin1, shared1 }, { origin2, staff2track(sharedStaff1, 1) }, { origin3, shared2 } });

    // [THEN] The user track map is invalid, and the computed map is used
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m4->tick());
    ASSERT_TRUE(state && state->userTrackMap());
    EXPECT_FALSE(state->isUserMapValid());
    const SharedTrackMap computedTrackMap = {
        { origin1, shared1 },
        { staff2track(originStaff1, 1), staff2track(sharedStaff1, 1) },
        { staff2track(originStaff1, 2), staff2track(sharedStaff1, 2) },
        { staff2track(originStaff1, 3), staff2track(sharedStaff1, 3) },
        { origin2, shared2 },
        { origin3, shared2 },
    };
    EXPECT_EQ(state->sharedTrackMap(), computedTrackMap) << dump(state->sharedTrackMap());

    // [WHEN] A user track map puts flute 1 alone on the second shared stave
    const SharedTrackMap userTrackMap = { { origin1, shared2 }, { origin2, shared1 }, { origin3, shared1 } };
    setUserTrackMap(userTrackMap);

    // [THEN] The user track map is valid, only maps voice 1 of each flute, and the other voices of flute 1 follow it
    state = sharedPart->exactStaveSharingStateAtTick(m4->tick());
    ASSERT_TRUE(state && state->userTrackMap());
    EXPECT_TRUE(state->isUserMapValid());
    EXPECT_EQ(state->userTrackMap().value(), userTrackMap) << dump(state->userTrackMap().value());
    const SharedTrackMap expectedTrackMap = {
        { origin1, shared2 },
        { staff2track(originStaff1, 1), staff2track(sharedStaff2, 1) },
        { staff2track(originStaff1, 2), staff2track(sharedStaff2, 2) },
        { staff2track(originStaff1, 3), staff2track(sharedStaff2, 3) },
        { origin2, shared1 },
        { origin3, shared1 },
    };
    EXPECT_EQ(state->sharedTrackMap(), expectedTrackMap) << dump(state->sharedTrackMap());
    EXPECT_EQ(chordPitchesInMeasure(m4, shared2), (std::vector<int> { 72 }));
    EXPECT_EQ(chordPitchesInMeasure(m4, staff2track(sharedStaff2, 1)), (std::vector<int> { 60 }));
    EXPECT_EQ(chordPitchesInMeasure(m4, shared1), (std::vector<int> { 65, 69 }));

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

// Adds a user track map change at the start of the given measure which runs to the end of the score
static void setUserTrackMapToEndOfScore(MasterScore* score, SharedPart* sharedPart, Measure* m, const SharedTrackMap& userTrackMap)
{
    Segment* seg = m->first(SegmentType::ChordRest);
    const staff_idx_t sharedStartStaff = sharedPart->staff(0)->idx();
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChangeToRange(tx, seg, nullptr, sharedStartStaff, sharedStartStaff + sharedPart->nstaves(), false);
        for (const auto& [originTrack, sharedTrack] : userTrackMap) {
            EditStaveSharing::setTrackMapping(tx, seg, sharedPart, originTrack, sharedTrack);
        }
    });
    score->doLayout();
}

TEST_F(Engraving_StaveSharingTests, testUserTrackMapInvalidInLaterSystemIsInvalid)
{
    // [GIVEN] 3 flutes, playing single notes in one voice each in measure 9, with flute 1 in two voices in measure 10
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_23.mscx");
    ASSERT_TRUE(score);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared1Voice2 = staff2track(sharedPart->staff(0)->idx(), 1);
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    // [WHEN] A user track map from measure 9 to the end of the score puts flute 2 on the same stave as flute 1.
    // This is valid in measure 9, but not in measure 10, where flute 1 has two voices
    Measure* m9 = score->crMeasure(8);
    ASSERT_TRUE(m9);
    setUserTrackMapToEndOfScore(score, sharedPart, m9, { { origin1, shared1 }, { origin2, shared1Voice2 }, { origin3, shared2 } });

    // [THEN] The change is invalid, so measure 9 uses the computed map, combining all three flutes into one voice
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m9->tick());
    ASSERT_TRUE(state && state->userTrackMap());
    EXPECT_FALSE(state->isUserMapValid());
    const SharedTrackMap computedTrackMap = { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared1 } };
    EXPECT_EQ(state->sharedTrackMap(), computedTrackMap) << dump(state->sharedTrackMap());
    EXPECT_EQ(chordPitchesInMeasure(m9, shared1), (std::vector<int> { 65, 69, 72 }));

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testUserTrackMapInvalidInFirstSystemStaysInvalid)
{
    // [GIVEN] 3 flutes, with flute 1 in two voices in measure 4, and the same chord in all three flutes in measure 5
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_23.mscx");
    ASSERT_TRUE(score);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());
    const track_idx_t shared3 = staff2track(sharedPart->staff(2)->idx());

    // [WHEN] A user track map from measure 4 to the end of the score puts flutes 1 and 2 in the same voice,
    // which is invalid in measure 4, where flute 1 has two voices
    Measure* m4 = score->crMeasure(3);
    ASSERT_TRUE(m4);
    setUserTrackMapToEndOfScore(score, sharedPart, m4, { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared2 } });

    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m4->tick());
    ASSERT_TRUE(state && state->userTrackMap());
    EXPECT_FALSE(state->isUserMapValid());

    // [THEN] Later systems don't use the user track map either: measure 5 uses its computed map, with each chord in its own voice
    Measure* m5 = score->crMeasure(4);
    ASSERT_TRUE(m5);
    const SharedTrackMap& m5TrackMap = sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap();
    const SharedTrackMap expectedM5TrackMap = { { origin1, shared1 }, { origin2, shared2 }, { origin3, shared3 } };
    EXPECT_EQ(m5TrackMap, expectedM5TrackMap) << dump(m5TrackMap);

    // [THEN] The user change is still invalid after measure 5 has been laid out
    state = sharedPart->exactStaveSharingStateAtTick(m4->tick());
    ASSERT_TRUE(state);
    EXPECT_FALSE(state->isUserMapValid());

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

// Reads a score of 5 measures, each on its own system, with stave sharing enabled. The 2 flutes are in unison
// from measure 3 to the end of the score, playing quarter notes on pitch 77 in measures 4 and 5
static MasterScore* readFlutesInUnisonFromMeasure3()
{
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_15.mscx");
    if (!score) {
        return nullptr;
    }
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    if (originParts.size() != 2) {
        delete score;
        return nullptr;
    }

    // In the file, flute 2 rests in measure 4 and flute 1 rests in measure 5
    const track_idx_t flute1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t flute2 = staff2track(originParts.at(1)->staff(0)->idx());
    score->startCmd(muse::TranslatableString::untranslatable("Add notes"));
    for (const auto& [measure, track] : { std::pair { score->crMeasure(3), flute2 }, std::pair { score->crMeasure(4), flute1 } }) {
        for (int beat = 0; beat < 4; ++beat) {
            Segment* seg = score->tick2segment(measure->tick() + Fraction(beat, 4), true, SegmentType::ChordRest);
            score->setNoteRest(seg, track, NoteVal(77), Fraction(1, 4));
        }
    }
    score->endCmd();
    score->doLayout();

    return score;
}

// Each origin chord/rest in the measure should be mirrored, with the same duration, on the shared track it is mapped to
static void expectMirroredOnSharedTracks(const Measure* m, const SharedTrackMap& trackMap)
{
    for (const auto& [originTrack, sharedTrack] : trackMap) {
        for (const Segment* seg = m->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
            const EngravingItem* originItem = seg->element(originTrack);
            if (!originItem) {
                continue;
            }
            const EngravingItem* sharedItem = seg->element(sharedTrack);
            const bool isMirrored = sharedItem && sharedItem->isChordRest();
            EXPECT_TRUE(isMirrored) << "Origin track " << originTrack << ", tick " << seg->tick().toString().toStdString();
            if (isMirrored) {
                EXPECT_EQ(toChordRest(sharedItem)->ticks(), toChordRest(originItem)->ticks())
                    << "Origin track " << originTrack << ", tick " << seg->tick().toString().toStdString();
            }
        }
    }
}

TEST_F(Engraving_StaveSharingTests, testEditInLaterSystemInvalidatesUserTrackMap)
{
    // [GIVEN] 2 flutes in unison from measure 3 to the end of the score, with each measure on its own system
    MasterScore* score = readFlutesInUnisonFromMeasure3();
    ASSERT_TRUE(score);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());

    Measure* m3 = score->crMeasure(2);
    Measure* m4 = score->crMeasure(3);
    Measure* m5 = score->crMeasure(4);
    ASSERT_TRUE(m3 && m4 && m5);

    // [GIVEN] A user track map from measure 3 to the end of the score puts both flutes in the same voice, which is valid
    const SharedTrackMap userTrackMap = { { origin1, shared1 }, { origin2, shared1 } };
    setUserTrackMapToEndOfScore(score, sharedPart, m3, userTrackMap);

    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m3->tick());
    ASSERT_TRUE(state && state->userTrackMap());
    ASSERT_TRUE(state->isUserMapValid());
    ASSERT_EQ(sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap(), userTrackMap)
        << dump(sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap());

    // [WHEN] Flute 2's first note in measure 5 is lengthened to a half note.
    // Layout of an edit starts one measure earlier, so this lays out from measure 4's system, after the user change's system
    ChordRest* cr = m5->findChordRest(m5->tick(), origin2);
    ASSERT_TRUE(cr && cr->isChord());
    score->startCmd(muse::TranslatableString::untranslatable("Change note duration"));
    score->changeCRlen(cr, TDuration(DurationType::V_HALF));
    score->endCmd();

    // [THEN] The user change should be invalid, as the flutes no longer have the same rhythm in measure 5
    state = sharedPart->exactStaveSharingStateAtTick(m3->tick());
    ASSERT_TRUE(state);
    EXPECT_FALSE(state->isUserMapValid());

    // [THEN] Measure 5 should use a computed track map, with the flutes in different voices
    const SharedTrackMap& m5TrackMap = sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap();
    EXPECT_NE(muse::value(m5TrackMap, origin1, muse::nidx), muse::value(m5TrackMap, origin2, muse::nidx)) << dump(m5TrackMap);
    expectMirroredOnSharedTracks(m5, m5TrackMap);
    EXPECT_TRUE(score->sanityCheck());

    // [WHEN] The edit is undone
    score->undoRedo(true, nullptr);

    // [THEN] The user change should be valid again, and used in measures 4 and 5, with no computed states left after it
    state = sharedPart->exactStaveSharingStateAtTick(m3->tick());
    ASSERT_TRUE(state);
    EXPECT_TRUE(state->isUserMapValid());
    EXPECT_FALSE(sharedPart->exactStaveSharingStateAtTick(m4->tick()));
    EXPECT_FALSE(sharedPart->exactStaveSharingStateAtTick(m5->tick()));
    EXPECT_EQ(sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap(), userTrackMap)
        << dump(sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap());

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testEditInLaterSystemKeepsUserTrackMapValid)
{
    // [GIVEN] 2 flutes in unison from measure 3 to the end of the score, with each measure on its own system
    MasterScore* score = readFlutesInUnisonFromMeasure3();
    ASSERT_TRUE(score);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());

    Measure* m3 = score->crMeasure(2);
    Measure* m5 = score->crMeasure(4);
    ASSERT_TRUE(m3 && m5);

    // [GIVEN] A valid user track map from measure 3 to the end of the score puts both flutes in the same voice
    const SharedTrackMap userTrackMap = { { origin1, shared1 }, { origin2, shared1 } };
    setUserTrackMapToEndOfScore(score, sharedPart, m3, userTrackMap);
    ASSERT_TRUE(sharedPart->staveSharingStateAtTick(m3->tick()).isUserMapValid());

    // [WHEN] Flute 2's first note in measure 5 is lowered, keeping the same rhythm
    const ChordRest* cr = m5->findChordRest(m5->tick(), origin2);
    ASSERT_TRUE(cr && cr->isChord());
    score->startCmd(muse::TranslatableString::untranslatable("Change pitch"));
    score->setNoteRest(cr->segment(), origin2, NoteVal(72), Fraction(1, 4));
    score->endCmd();

    // [THEN] The user change should still be valid, and used in measure 5, which shows both notes as a chord
    const StaveSharingState& state = sharedPart->staveSharingStateAtTick(m3->tick());
    EXPECT_TRUE(state.isUserMapValid());
    EXPECT_EQ(sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap(), userTrackMap)
        << dump(sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap());
    EXPECT_EQ(chordPitchesInMeasure(m5, shared1), (std::vector<int> { 72, 77 }));

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testVoiceAddedInLaterSystemUpdatesUserTrackMap)
{
    // [GIVEN] 2 flutes in unison from measure 3 to the end of the score, with each measure on its own system
    MasterScore* score = readFlutesInUnisonFromMeasure3();
    ASSERT_TRUE(score);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);

    const staff_idx_t originStaff1 = originParts.at(0)->staff(0)->idx();
    const track_idx_t origin1 = staff2track(originStaff1);
    const track_idx_t origin1Voice2 = staff2track(originStaff1, 1);
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const staff_idx_t sharedStaff1 = sharedPart->staff(0)->idx();
    const track_idx_t shared1 = staff2track(sharedStaff1);
    const track_idx_t shared1Voice2 = staff2track(sharedStaff1, 1);
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    Measure* m3 = score->crMeasure(2);
    Measure* m5 = score->crMeasure(4);
    ASSERT_TRUE(m3 && m5);

    // [GIVEN] A valid user track map from measure 3 to the end of the score puts the flutes on separate staves
    const SharedTrackMap userTrackMap = { { origin1, shared1 }, { origin2, shared2 } };
    setUserTrackMapToEndOfScore(score, sharedPart, m3, userTrackMap);
    ASSERT_TRUE(sharedPart->staveSharingStateAtTick(m3->tick()).isUserMapValid());
    ASSERT_EQ(sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap(), userTrackMap)
        << dump(sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap());

    // [WHEN] A note is added in voice 2 of flute 1 in measure 5
    score->startCmd(muse::TranslatableString::untranslatable("Add note"));
    score->setNoteRest(m5->first(SegmentType::ChordRest), origin1Voice2, NoteVal(72), Fraction(1, 4));
    score->endCmd();

    // [THEN] The user change should still be valid, with flute 1's voice 2 mapped to voice 2 of its shared stave
    EXPECT_TRUE(sharedPart->staveSharingStateAtTick(m3->tick()).isUserMapValid());
    const SharedTrackMap& m5TrackMap = sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap();
    EXPECT_EQ(muse::value(m5TrackMap, origin1Voice2, muse::nidx), shared1Voice2) << dump(m5TrackMap);
    expectMirroredOnSharedTracks(m5, m5TrackMap);
    EXPECT_TRUE(score->sanityCheck());

    // [WHEN] The edit is undone
    score->undoRedo(true, nullptr);

    // [THEN] The user change should be back to the flutes' first voices only
    EXPECT_TRUE(sharedPart->staveSharingStateAtTick(m3->tick()).isUserMapValid());
    EXPECT_EQ(sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap(), userTrackMap)
        << dump(sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap());

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testAddingChangeInLaterSystemRechecksPreviousChange)
{
    // [GIVEN] 2 flutes in unison from measure 3 to the end of the score, with each measure on its own system
    MasterScore* score = readFlutesInUnisonFromMeasure3();
    ASSERT_TRUE(score);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());

    Measure* m3 = score->crMeasure(2);
    Measure* m4 = score->crMeasure(3);
    Measure* m5 = score->crMeasure(4);
    ASSERT_TRUE(m3 && m4 && m5);

    // [GIVEN] Flute 2's first note in measure 5 is a half note, so the flutes have different rhythms there
    ChordRest* cr = m5->findChordRest(m5->tick(), origin2);
    ASSERT_TRUE(cr && cr->isChord());
    score->startCmd(muse::TranslatableString::untranslatable("Change note duration"));
    score->changeCRlen(cr, TDuration(DurationType::V_HALF));
    score->endCmd();
    score->doLayout();

    // [GIVEN] A user track map from measure 3 to the end of the score puts both flutes in the same voice,
    // which is invalid because of measure 5
    const SharedTrackMap userTrackMap = { { origin1, shared1 }, { origin2, shared1 } };
    setUserTrackMapToEndOfScore(score, sharedPart, m3, userTrackMap);
    ASSERT_FALSE(sharedPart->staveSharingStateAtTick(m3->tick()).isUserMapValid());

    // [WHEN] A reset is added at the start of measure 5, so the user change only applies to measures 3 and 4.
    // This lays out from measure 4's system, after the user change's system
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add reset"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, m5->first(SegmentType::ChordRest), sharedPart, true);
    });

    // [THEN] The user change should now be valid, and used in measures 3 and 4 with no computed states after it
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m3->tick());
    ASSERT_TRUE(state);
    EXPECT_TRUE(state->isUserMapValid());
    EXPECT_EQ(state->sharedTrackMap(), userTrackMap) << dump(state->sharedTrackMap());
    EXPECT_FALSE(sharedPart->exactStaveSharingStateAtTick(m4->tick()));
    expectMirroredOnSharedTracks(m4, userTrackMap);
    EXPECT_TRUE(score->sanityCheck());

    // [WHEN] Adding the reset is undone
    score->undoRedo(true, nullptr);

    // [THEN] The user change should be invalid again, with computed states after it
    EXPECT_FALSE(sharedPart->staveSharingStateAtTick(m3->tick()).isUserMapValid());
    const std::optional<StaveSharingState> m4State = sharedPart->exactStaveSharingStateAtTick(m4->tick());
    ASSERT_TRUE(m4State);
    EXPECT_FALSE(m4State->isUserModified());
    const SharedTrackMap& m5TrackMap = sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap();
    EXPECT_NE(muse::value(m5TrackMap, origin1, muse::nidx), muse::value(m5TrackMap, origin2, muse::nidx)) << dump(m5TrackMap);
    expectMirroredOnSharedTracks(m5, m5TrackMap);

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testSharedNestedTupletAddedOnce)
{
    // [GIVEN] Two flutes, each with an eighth triplet nested in a quarter triplet on beat 2, and stave sharing enabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_20.mscx");
    ASSERT_TRUE(score);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();
    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    const track_idx_t sharedTrack = staff2track(sharedPart->staff(0)->idx());

    // [WHEN] The layout is updated twice more
    score->doLayout();
    score->doLayout();

    // [THEN] Each shared tuplet holds its three elements once
    ChordRest* cr = score->firstMeasure()->findChordRest(Fraction(1, 4), sharedTrack);
    ASSERT_TRUE(cr);
    Tuplet* innerTuplet = cr->tuplet();
    ASSERT_TRUE(innerTuplet);
    Tuplet* outerTuplet = innerTuplet->tuplet();
    ASSERT_TRUE(outerTuplet);
    EXPECT_EQ(innerTuplet->elements().size(), 3);
    EXPECT_EQ(outerTuplet->elements().size(), 3);

    delete score;
}
TEST_F(Engraving_StaveSharingTests, testInvalidUserTrackMaps)
{
    // [GIVEN] A score with 3 staves
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_06.mscx");
    ASSERT_TRUE(score);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);
    ASSERT_GE(sharedPart->nstaves(), 2);

    // Track of the first voice of each stave
    const track_idx_t origin1 = originParts.at(0)->staff(0)->idx() * VOICES;
    const track_idx_t origin2 = originParts.at(1)->staff(0)->idx() * VOICES;
    const track_idx_t origin3 = originParts.at(2)->staff(0)->idx() * VOICES;
    const track_idx_t shared1 = sharedPart->staff(0)->idx() * VOICES;
    const track_idx_t shared2 = sharedPart->staff(1)->idx() * VOICES;

    EXPECT_EQ(origin1, 12);
    EXPECT_EQ(origin2, 16);
    EXPECT_EQ(origin3, 20);
    EXPECT_EQ(shared1, 0);
    EXPECT_EQ(shared2, 4);

    const std::vector<SharedTrackMap> userTrackMaps = {
        { { origin1, shared1 }, { origin2, shared2 + 1 }, { origin3, shared1 } }, // m1
        { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared2 } },     // m2
        { { origin1, shared1 }, { origin2, shared1 + 1 }, { origin3, shared1 } }, // m3
    };

    // [WHEN] The invalid user track maps are applied to each measure
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Set track mapping"), [&](Transaction& tx) {
        for (size_t i = 0; i < userTrackMaps.size(); ++i) {
            Measure* m = score->crMeasure(static_cast<int>(i));
            ASSERT_TRUE(m);
            Segment* seg = m->first(SegmentType::ChordRest);
            ASSERT_TRUE(seg);
            for (const auto& [originTrack, sharedTrack] : userTrackMaps.at(i)) {
                EditStaveSharing::setTrackMapping(tx, seg, sharedPart, originTrack, sharedTrack);
            }
        }
    });
    score->doLayout();

    // [THEN] Each user track map should be stored but flagged as invalid
    for (size_t i = 0; i < userTrackMaps.size(); ++i) {
        Measure* m = score->crMeasure(static_cast<int>(i));
        ASSERT_TRUE(m);
        std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m->tick());
        ASSERT_TRUE(state) << "Measure " << i + 1;
        ASSERT_TRUE(state->userTrackMap()) << "Measure " << i + 1;
        EXPECT_EQ(state->userTrackMap().value(), userTrackMaps.at(i)) << "Measure " << i + 1;
        EXPECT_FALSE(state->isUserMapValid()) << "Measure " << i + 1;
    }

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testUserTrackMapInvalidInLaterSystem)
{
    // [GIVEN] A score of 3 measures, each on its own system, with 3 staves in unison in measure 1 only
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_06.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    Measure* m1 = score->crMeasure(0);
    Measure* m2 = score->crMeasure(1);
    ASSERT_TRUE(m1 && m2);

    // [WHEN] A stave sharing change is added at the start of the score, with no reset after it
    const SharedTrackMap m1TrackMap = sharedPart->staveSharingStateAtTick(m1->tick()).sharedTrackMap();
    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    ASSERT_TRUE(muse::contains(m1TrackMap, origin1)) << dump(m1TrackMap);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::setTrackMapping(tx, m1->first(SegmentType::ChordRest), sharedPart, origin1, m1TrackMap.at(origin1));
    });
    score->doLayout();

    // [THEN] The change should be the only user change in the score, so it applies to the whole score
    ASSERT_EQ(userModifiedStaveSharingTicks(score, sharedPart), std::vector<Fraction>({ Fraction(0, 1) }));

    // [THEN] The change should be flagged as invalid, as the staves are not in unison in measure 2
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m1->tick());
    ASSERT_TRUE(state && state->userTrackMap());
    EXPECT_EQ(state->userTrackMap().value(), m1TrackMap);
    EXPECT_FALSE(state->isUserMapValid());

    // [THEN] Measure 2 should use a computed track map rather than the invalid user one
    const StaveSharingState& m2State = sharedPart->staveSharingStateAtTick(m2->tick());
    EXPECT_FALSE(m2State.isUserModified());
    const SharedTrackMap& m2TrackMap = m2State.sharedTrackMap();
    EXPECT_NE(m2TrackMap, m1TrackMap) << dump(m2TrackMap);

    // [THEN] Measure 2 should not be corrupt - each origin chord/rest should be mirrored on its mapped shared track
    for (const auto& [originTrack, sharedTrack] : m2TrackMap) {
        for (Segment* seg = m2->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
            const EngravingItem* originItem = seg->element(originTrack);
            if (!originItem) {
                continue;
            }
            const EngravingItem* sharedItem = seg->element(sharedTrack);
            ASSERT_TRUE(sharedItem && sharedItem->isChordRest())
                << "Origin track " << originTrack << ", tick " << seg->tick().toString().toStdString();
            EXPECT_EQ(toChordRest(sharedItem)->ticks(), toChordRest(originItem)->ticks())
                << "Origin track " << originTrack << ", tick " << seg->tick().toString().toStdString();
            EXPECT_EQ(sharedItem->type(), originItem->type())
                << "Origin track " << originTrack << ", tick " << seg->tick().toString().toStdString();
        }
    }

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testFillVoice1WithRests)
{
    // [GIVEN] A score of 5 measures with 4 staves, 3 of which are grouped for stave sharing
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_07.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(sharedPart);
    ASSERT_EQ(sharedPart->nstaves(), 3);

    // [WHEN] A stave sharing change is added at beat 3 of measure 3, moving the 3rd origin stave onto the 2nd shared stave
    Segment* seg = score->tick2segment(Fraction(5, 2), true, SegmentType::ChordRest);
    ASSERT_TRUE(seg);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, seg, sharedPart, false);
    });
    score->doLayout();

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());

    const track_idx_t sharedStave2Track = staff2track(sharedPart->staff(1)->idx());

    // [THEN] Voice 1 of the 2nd shared stave should have measure rests in measures 1 and 2
    for (const Fraction& tick : { Fraction(0, 1), Fraction(1, 1) }) {
        ChordRest* measureRest = score->findCR(tick, sharedStave2Track);
        ASSERT_TRUE(measureRest) << "Tick " << tick.toString().toStdString();
        EXPECT_EQ(measureRest->tick(), tick) << "Tick " << tick.toString().toStdString();
        EXPECT_TRUE(measureRest->isFullMeasureRest()) << "Tick " << tick.toString().toStdString();
    }

    // [THEN] Voice 1 of the 2nd shared stave should be filled with a minim rest up to the stave sharing change
    ChordRest* cr = score->findCR(Fraction(2, 1), sharedStave2Track);
    ASSERT_TRUE(cr);
    EXPECT_EQ(cr->tick(), Fraction(2, 1));
    EXPECT_TRUE(cr->isRest());
    EXPECT_EQ(cr->durationType().type(), DurationType::V_HALF);
    EXPECT_EQ(cr->ticks(), Fraction(1, 2));

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testFillVoice1WithRests2)
{
    // [GIVEN] A score of 5 measures with 4 staves, 3 of which are grouped for stave sharing
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_07.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(sharedPart);
    ASSERT_EQ(sharedPart->nstaves(), 3);

    // [WHEN] A stave sharing change is added at beat 3 of measure 3, moving the 3rd origin stave onto the 2nd shared stave
    Segment* seg = score->tick2segment(Fraction(5, 2), true, SegmentType::ChordRest);
    ASSERT_TRUE(seg);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, seg, sharedPart, false);
    });
    score->doLayout();

    // [WHEN] The added stave sharing change is edited to move the 2nd origin stave (flute 2) onto the 3rd shared stave
    const TrackRange sharedTracks = sharedPart->trackRange();
    const StaveSharingChange* change = toStaveSharingChange(seg->findAnnotation(ElementType::STAVE_SHARING_CHANGE,
                                                                                sharedTracks.startTrack, sharedTracks.endTrack - 1));
    ASSERT_TRUE(change);
    ASSERT_EQ(change->tick(), Fraction(5, 2));

    const track_idx_t origin2Track = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t sharedStave3Track = staff2track(sharedPart->staff(2)->idx());

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::setTrackMapping(tx, change->segment(), sharedPart, origin2Track, sharedStave3Track);
    });
    score->doLayout();

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());

    // [THEN] Voice 1 of the 3rd shared stave should be filled with a minim rest up to the stave sharing change
    ChordRest* cr = score->findCR(Fraction(2, 1), sharedStave3Track);
    ASSERT_TRUE(cr);
    EXPECT_EQ(cr->tick(), Fraction(2, 1));
    EXPECT_TRUE(cr->isRest());
    EXPECT_EQ(cr->durationType().type(), DurationType::V_HALF);
    EXPECT_EQ(cr->ticks(), Fraction(1, 2));

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testStaveSharingChangeMovesWithMeasure)
{
    // [GIVEN] A score of 5 measures of 4/4 with 2 staves
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_15.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));

    // [WHEN] A stave sharing change is added at the start of measure 3
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m3);
    ASSERT_EQ(m3->tick(), Fraction(2, 1));

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add stave sharing change"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, m3->first(SegmentType::ChordRest), sharedPart, false);
    });
    score->doLayout();

    // [THEN] The change should be at the start of measure 3, with a reset at the start of the next system (measure 4)
    const std::vector<Fraction> originalTicks = { Fraction(2, 1), Fraction(3, 1) };
    ASSERT_EQ(userModifiedStaveSharingTicks(score, sharedPart), originalTicks);

    // [WHEN] A measure is inserted before measure 2
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Insert measure"), [&](Transaction& tx) {
        score->insertMeasure(tx, score->crMeasure(1));
    });

    // [THEN] The changes should move with their measures
    EXPECT_EQ(m3->tick(), Fraction(3, 1));
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), std::vector<Fraction>({ Fraction(3, 1), Fraction(4, 1) }));

    // [WHEN] The insertion is undone
    score->undoRedo(true, nullptr);

    // [THEN] The change should be back at the start of measure 3
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), originalTicks);

    // [WHEN] A measure is inserted after measure 4
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Insert measure"), [&](Transaction& tx) {
        score->insertMeasure(tx, score->crMeasure(4));
    });

    // [THEN] The changes should not move
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), originalTicks);

    score->undoRedo(true, nullptr);

    // [WHEN] Measure 1 is deleted
    score->startCmd(muse::TranslatableString::untranslatable("Delete measure"));
    score->deleteMeasures(score->crMeasure(0), score->crMeasure(0));
    score->endCmd();

    // [THEN] The changes should move with their measures
    EXPECT_EQ(m3->tick(), Fraction(1, 1));
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), std::vector<Fraction>({ Fraction(1, 1), Fraction(2, 1) }));

    // [WHEN] The deletion is undone
    score->undoRedo(true, nullptr);

    // [THEN] The change should be back at the start of measure 3
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), originalTicks);

    // [WHEN] Measure 3 itself is deleted
    score->startCmd(muse::TranslatableString::untranslatable("Delete measure"));
    score->deleteMeasures(m3, m3);
    score->endCmd();

    // [THEN] The change should be removed along with the measure, and the reset should move back into its place
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), std::vector<Fraction>({ Fraction(2, 1) }));

    // [WHEN] The deletion is undone
    score->undoRedo(true, nullptr);

    // [THEN] The change should be restored at the start of measure 3
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), originalTicks);

    // [WHEN] A 2/4 time signature is added to measure 2, rewriting the measures containing the changes
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add time signature"), [&](Transaction& tx) {
        TimeSig* ts = Factory::createTimeSig(score->dummy());
        ts->setSig(Fraction(2, 4));
        EditTimeSig::addTimeSig(tx, score, score->crMeasure(1), 0, ts, false);
    });

    // [THEN] The changes should keep their ticks
    EXPECT_EQ(score->tick2measure(Fraction(2, 1))->timesig(), Fraction(2, 4));
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), originalTicks);

    // [WHEN] The time signature change is undone
    score->undoRedo(true, nullptr);

    // [THEN] The changes should still be in place
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), originalTicks);

    // [WHEN] Measure 3 is split on beat 3
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Split measure"), [&](Transaction& tx) {
        SplitJoinMeasure::splitMeasure(tx, score, Fraction(5, 2));
    });

    // [THEN] The changes should keep their ticks
    EXPECT_EQ(score->tick2measure(Fraction(5, 2))->tick(), Fraction(5, 2));
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), originalTicks);

    // [WHEN] The split is undone
    score->undoRedo(true, nullptr);

    // [THEN] The changes should still be in place
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), originalTicks);

    // [WHEN] Measures 3 and 4 are joined
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Join measures"), [&](Transaction& tx) {
        SplitJoinMeasure::joinMeasures(tx, score, Fraction(2, 1), Fraction(3, 1));
    });

    // [THEN] The changes should keep their ticks
    EXPECT_EQ(score->tick2measure(Fraction(3, 1))->tick(), Fraction(2, 1));
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), originalTicks);

    // [WHEN] The join is undone
    score->undoRedo(true, nullptr);

    // [THEN] The changes should still be in place
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), originalTicks);

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testTieBetweenVoicesAfterStaveSharingChange)
{
    // Test stale ties don't break links between notes and new ties upon removal

    // [GIVEN] A score of 2 measures with 2 shared staves and 2 origin staves, where origin stave 2 has a tie across the barline
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_08.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);
    ASSERT_EQ(sharedPart->nstaves(), 2);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    // [WHEN] A stave sharing change is added at the start of measure 2, mapping origin stave 1 to shared stave 2
    // and origin stave 2 to voice 1 of shared stave 1
    Measure* m2 = score->crMeasure(1);
    ASSERT_TRUE(m2);
    ASSERT_EQ(m2->tick(), Fraction(1, 1));
    Segment* seg = m2->first(SegmentType::ChordRest);
    ASSERT_TRUE(seg);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, seg, sharedPart, false);
        EditStaveSharing::setTrackMapping(tx, seg, sharedPart, origin1, shared2);
        EditStaveSharing::setTrackMapping(tx, seg, sharedPart, origin2, shared1);
    });
    score->doLayout();

    const SharedTrackMap& m2TrackMap = sharedPart->staveSharingStateAtTick(m2->tick()).sharedTrackMap();
    ASSERT_EQ(m2TrackMap, SharedTrackMap({ { origin1, shared2 }, { origin2, shared1 } })) << dump(m2TrackMap);

    // [THEN] There should be a tie from the note on voice 2 of shared stave 1 at beat 4 of measure 1
    // to the note on voice 1 of shared stave 1 at the start of measure 2
    ChordRest* startCR = score->findCR(Fraction(3, 4), shared1 + 1);
    ASSERT_TRUE(startCR && startCR->isChord());
    ASSERT_EQ(startCR->tick(), Fraction(3, 4));
    ChordRest* endCR = score->findCR(Fraction(1, 1), shared1);
    ASSERT_TRUE(endCR && endCR->isChord());
    ASSERT_EQ(endCR->tick(), Fraction(1, 1));

    ASSERT_EQ(toChord(startCR)->notes().size(), 1);
    ASSERT_EQ(toChord(endCR)->notes().size(), 1);
    Note* startNote = toChord(startCR)->notes().front();
    Note* endNote = toChord(endCR)->notes().front();

    Tie* tie = startNote->tieFor();
    ASSERT_TRUE(tie);
    EXPECT_FALSE(tie->isPartialTie());
    EXPECT_EQ(tie->startNote(), startNote);
    EXPECT_EQ(tie->endNote(), endNote);
    EXPECT_EQ(endNote->tieBack(), tie);

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testMultipleSharedParts)
{
    // Test stave sharing doesn't corrupt the score when it creates more than one shared part

    // [GIVEN] A score of 5 measures with 2 flute staves and 2 oboe staves
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_16.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    // [THEN] A shared part should be created for each instrument
    size_t sharedPartCount = 0;
    for (const Part* part : score->parts()) {
        if (part->isSharedPart()) {
            ++sharedPartCount;
        }
    }
    EXPECT_EQ(sharedPartCount, 2);

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testUserTrackMapWithVoiceCrossing)
{
    // Test a user track map is valid when it causes voice crossing, even if voice crossing is disabled in the style

    // [GIVEN] A score of 4 measures with 2 flute staves, in unison in measures 1 and 2, with flute 1 above flute 2 in measures 3 and 4
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_17.mscx");
    ASSERT_TRUE(score);
    ASSERT_FALSE(score->style().styleB(Sid::allowVoiceCrossing));

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());

    // [WHEN] A stave sharing change is added at the start of measure 2, mapping origin stave 1 to voice 2 of shared stave 1
    // and origin stave 2 to voice 1 of shared stave 1
    Measure* m2 = score->crMeasure(1);
    ASSERT_TRUE(m2);
    ASSERT_EQ(m2->tick(), Fraction(1, 1));
    Segment* seg = m2->first(SegmentType::ChordRest);
    ASSERT_TRUE(seg);

    const SharedTrackMap userTrackMap = { { origin1, shared1 + 1 }, { origin2, shared1 } };

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, seg, sharedPart, false);
        for (const auto& [originTrack, sharedTrack] : userTrackMap) {
            EditStaveSharing::setTrackMapping(tx, seg, sharedPart, originTrack, sharedTrack);
        }
    });
    score->doLayout();

    // [THEN] The user track map should be stored and flagged as valid
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m2->tick());
    ASSERT_TRUE(state && state->userTrackMap());
    EXPECT_EQ(state->userTrackMap().value(), userTrackMap) << dump(state->userTrackMap().value());
    EXPECT_TRUE(state->isUserMapValid());

    // [THEN] The user track map should be used from measure 2
    const SharedTrackMap& m2TrackMap = sharedPart->staveSharingStateAtTick(m2->tick()).sharedTrackMap();
    EXPECT_EQ(m2TrackMap, userTrackMap) << dump(m2TrackMap);

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testTimeDeleteAtStaveSharingChangeUndo)
{
    // [GIVEN] A score of 5 measures of 4/4 with 2 staves
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_15.mscx");
    ASSERT_TRUE(score);

    // [GIVEN] Stave sharing is enabled, with a stave sharing change at the start of measure 2
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));

    Measure* m2 = score->crMeasure(1);
    ASSERT_TRUE(m2);
    ASSERT_EQ(m2->tick(), Fraction(1, 1));

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add stave sharing change"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, m2->first(SegmentType::ChordRest), sharedPart, false);
    });
    score->doLayout();

    using SegmentInfo = std::pair<SegmentType, Fraction>;
    auto collectSegments = [m2]() {
        std::vector<SegmentInfo> segments;
        for (Segment* s = m2->first(); s; s = s->next()) {
            segments.emplace_back(s->segmentType(), s->tick());
        }
        return segments;
    };

    auto expectTicksInOrder = [](const std::vector<SegmentInfo>& segments) {
        for (size_t i = 1; i < segments.size(); ++i) {
            EXPECT_LE(segments[i - 1].second, segments[i].second);
        }
    };

    const std::vector<SegmentInfo> segmentsBefore = collectSegments();
    expectTicksInOrder(segmentsBefore);

    // [WHEN] The time of the first note in measure 2 is deleted
    const track_idx_t originTrack = staff2track(originParts.front()->staff(0)->idx());
    ChordRest* cr = m2->findChordRest(m2->tick(), originTrack);
    ASSERT_TRUE(cr && cr->isChord());
    const Fraction deletedTicks = cr->actualTicks();
    score->select(toChord(cr)->upNote());

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Remove time"), [&](Transaction& tx) {
        score->cmdTimeDelete(tx);
    });
    score->doLayout();

    // [THEN] Measure 2 is shortened, and its segment ticks are in order
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(m2->ticks(), Fraction(4, 4) - deletedTicks);
    expectTicksInOrder(collectSegments());

    // [WHEN] The deletion is undone
    score->undoRedo(true, nullptr);
    score->doLayout();

    // [THEN] The segments are back in their original order
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(m2->ticks(), Fraction(4, 4));
    const std::vector<SegmentInfo> segmentsAfter = collectSegments();
    EXPECT_EQ(segmentsAfter, segmentsBefore);
    expectTicksInOrder(segmentsAfter);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, CreateSharedPart)
{
    // [GIVEN] Two flutes, not in a shared part
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00.mscx");
    ASSERT_TRUE(score);

    Part* flute1 = score->parts().at(0);
    Part* flute2 = score->parts().at(1);

    // [WHEN] A shared part is created for both flutes
    SharedPart* sharedPart = nullptr;
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Create shared part"), [&](Transaction& tx) {
        sharedPart = EditStaveSharing::createSharedPart(tx, { flute1, flute2 });
    });

    // [THEN] It's right before the first flute, with one staff per flute, and both flutes are in it
    ASSERT_TRUE(sharedPart);
    EXPECT_EQ(score->parts().at(0), sharedPart);
    EXPECT_EQ(score->parts().at(1), flute1);
    EXPECT_EQ(score->parts().at(2), flute2);
    EXPECT_EQ(sharedPart->nstaves(), 2);
    EXPECT_TRUE(checkSharedPartExist(sharedPart, { flute1, flute2 }));

    // [WHEN] It's undone
    score->undoRedo(true, nullptr);

    // [THEN] The shared part is gone
    SharedPart* foundSharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &foundSharedPart, originParts);
    EXPECT_TRUE(checkSharedPartNotExist(foundSharedPart, originParts));

    delete score;
}

TEST_F(Engraving_StaveSharingTests, ChangeSharedParts_Join)
{
    // [GIVEN] A shared part with the first flute
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00.mscx");
    ASSERT_TRUE(score);

    Part* flute1 = score->parts().at(0);
    Part* flute2 = score->parts().at(1);

    SharedPart* sharedPart = nullptr;
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Create shared part"), [&](Transaction& tx) {
        sharedPart = EditStaveSharing::createSharedPart(tx, { flute1 });
    });
    ASSERT_TRUE(sharedPart);

    ElementTypeSet changedTypes;
    score->changesChannel().onReceive(this, [&changedTypes](const ScoreChanges& changes) {
        changedTypes = changes.changedTypes;
    });

    // [WHEN] The second flute is added to it
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add to shared part"), [&](Transaction& tx) {
        EditStaveSharing::changeSharedParts(tx, score, SharedPartsChange().join({ flute2 }, sharedPart));
    });

    // [THEN] Both flutes are in it, one staff each, and the changes include the shared part and the flute
    EXPECT_TRUE(checkSharedPartExist(sharedPart, { flute1, flute2 }));
    EXPECT_EQ(sharedPart->nstaves(), 2);
    EXPECT_TRUE(muse::contains(changedTypes, ElementType::SHARED_PART));
    EXPECT_TRUE(muse::contains(changedTypes, ElementType::PART));

    // [WHEN] It's undone
    changedTypes.clear();
    score->undoRedo(true, nullptr);

    // [THEN] Only the first flute is in it, and the changes include the shared part and the flute
    EXPECT_TRUE(checkSharedPartExist(sharedPart, { flute1 }));
    EXPECT_FALSE(flute2->sharedPart());
    EXPECT_EQ(sharedPart->nstaves(), 1);
    EXPECT_TRUE(muse::contains(changedTypes, ElementType::SHARED_PART));
    EXPECT_TRUE(muse::contains(changedTypes, ElementType::PART));

    delete score;
}

TEST_F(Engraving_StaveSharingTests, ChangeSharedParts_MoveToOther_RemovesEmptied)
{
    // [GIVEN] Each flute in its own shared part
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00.mscx");
    ASSERT_TRUE(score);

    Part* flute1 = score->parts().at(0);
    Part* flute2 = score->parts().at(1);

    SharedPart* sharedPart1 = nullptr;
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Create shared parts"), [&](Transaction& tx) {
        sharedPart1 = EditStaveSharing::createSharedPart(tx, { flute1 });
        EditStaveSharing::createSharedPart(tx, { flute2 });
    });
    ASSERT_TRUE(sharedPart1);
    ASSERT_EQ(score->sharedParts().size(), 2);

    // [WHEN] The second flute moves to the first flute's shared part
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add to shared part"), [&](Transaction& tx) {
        EditStaveSharing::changeSharedParts(tx, score, SharedPartsChange().join({ flute2 }, sharedPart1));
    });

    // [THEN] Both flutes are in the first shared part, and the second one is removed
    EXPECT_TRUE(checkSharedPartExist(sharedPart1, { flute1, flute2 }));
    ASSERT_EQ(score->sharedParts().size(), 1);
    EXPECT_EQ(score->sharedParts().front(), sharedPart1);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, ChangeSharedParts_Leave)
{
    // [GIVEN] Both flutes in a shared part
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));

    Part* flute1 = originParts.at(0);
    Part* flute2 = originParts.at(1);

    ElementTypeSet changedTypes;
    score->changesChannel().onReceive(this, [&changedTypes](const ScoreChanges& changes) {
        changedTypes = changes.changedTypes;
    });

    // [WHEN] The first flute leaves it
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Remove from shared part"), [&](Transaction& tx) {
        EditStaveSharing::changeSharedParts(tx, score, SharedPartsChange().leave({ flute1 }));
    });

    // [THEN] Only the second flute is in it, with one staff, and the changes include the shared part and the flute
    EXPECT_FALSE(flute1->sharedPart());
    EXPECT_TRUE(checkSharedPartExist(sharedPart, { flute2 }));
    EXPECT_EQ(sharedPart->nstaves(), 1);
    EXPECT_TRUE(muse::contains(changedTypes, ElementType::SHARED_PART));
    EXPECT_TRUE(muse::contains(changedTypes, ElementType::PART));

    // [WHEN] It's undone
    changedTypes.clear();
    score->undoRedo(true, nullptr);

    // [THEN] Both flutes are back in the shared part, with two staves, and the changes include the shared part and the flute
    EXPECT_TRUE(checkSharedPartExist(sharedPart, { flute1, flute2 }));
    EXPECT_EQ(sharedPart->nstaves(), 2);
    EXPECT_TRUE(muse::contains(changedTypes, ElementType::SHARED_PART));
    EXPECT_TRUE(muse::contains(changedTypes, ElementType::PART));

    delete score;
}

TEST_F(Engraving_StaveSharingTests, ChangeSharedParts_AllLeave_RemovesSharedPart)
{
    // [GIVEN] Both flutes in a shared part
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));

    Part* flute1 = originParts.at(0);
    Part* flute2 = originParts.at(1);

    // [WHEN] Both flutes leave it at once
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Remove from shared part"), [&](Transaction& tx) {
        EditStaveSharing::changeSharedParts(tx, score, SharedPartsChange().leave({ flute1, flute2 }));
    });

    // [THEN] The shared part is removed
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    EXPECT_TRUE(checkSharedPartNotExist(sharedPart, originParts));

    // [WHEN] It's undone
    score->undoRedo(true, nullptr);

    // [THEN] Both flutes are back in the shared part
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    EXPECT_TRUE(checkSharedPartExist(sharedPart, { flute1, flute2 }));

    delete score;
}

TEST_F(Engraving_StaveSharingTests, RemovePart_AboveSharedPart_KeepsCustomVoiceMap)
{
    // [GIVEN] A shared part with the second flute
    // Staves: 0 flute 1 (tracks 0-3), 1 shared part (tracks 4-7), 2 flute 2 (tracks 8-11)
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00.mscx");
    ASSERT_TRUE(score);

    Part* flute1 = score->parts().at(0);
    Part* flute2 = score->parts().at(1);

    SharedPart* sharedPart = nullptr;
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Create shared part"), [&](Transaction& tx) {
        sharedPart = EditStaveSharing::createSharedPart(tx, { flute2 });
    });
    ASSERT_TRUE(sharedPart);
    ASSERT_EQ(sharedPart->staff(0)->idx(), 1);
    ASSERT_EQ(flute2->staff(0)->idx(), 2);
    score->doLayout();

    // [GIVEN] From measure 2, the second flute (track 8) is put in voice 2 of the shared staff (track 5)
    Segment* m2Seg = score->crMeasure(1)->first(SegmentType::ChordRest);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Custom voice map"), [&](Transaction& tx) {
        EditStaveSharing::setTrackMapping(tx, m2Seg, sharedPart, 8, 5);
    });

    auto customVoiceMap = [&]() {
        return sharedPart->exactStaveSharingStateAtTick(m2Seg->tick())->userTrackMap().value();
    };
    ASSERT_EQ(customVoiceMap().at(8), 5);

    // [WHEN] The first flute is removed
    // Staves: 0 shared part (tracks 0-3), 1 flute 2 (tracks 4-7)
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Remove instrument"), [&](Transaction&) {
        score->cmdRemovePart(flute1);
    });
    ASSERT_EQ(sharedPart->staff(0)->idx(), 0);
    ASSERT_EQ(flute2->staff(0)->idx(), 1);

    // [THEN] The second flute (track 4) is still in voice 2 of the shared staff (track 1)
    EXPECT_EQ(customVoiceMap().count(8), 0);
    EXPECT_EQ(customVoiceMap().at(4), 1);

    // [WHEN] It's undone
    score->undoRedo(true, nullptr);

    // [THEN] The second flute (track 8) is back in voice 2 of the shared staff (track 5)
    EXPECT_EQ(customVoiceMap().at(8), 5);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, InsertStaff_AboveSharedPart_KeepsCustomVoiceMap)
{
    // [GIVEN] A shared part with the second flute
    // Staves: 0 flute 1 (tracks 0-3), 1 shared part (tracks 4-7), 2 flute 2 (tracks 8-11)
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00.mscx");
    ASSERT_TRUE(score);

    Part* flute1 = score->parts().at(0);
    Part* flute2 = score->parts().at(1);

    SharedPart* sharedPart = nullptr;
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Create shared part"), [&](Transaction& tx) {
        sharedPart = EditStaveSharing::createSharedPart(tx, { flute2 });
    });
    ASSERT_TRUE(sharedPart);
    ASSERT_EQ(sharedPart->staff(0)->idx(), 1);
    ASSERT_EQ(flute2->staff(0)->idx(), 2);
    score->doLayout();

    // [GIVEN] From measure 2, the second flute (track 8) is put in voice 2 of the shared staff (track 5)
    Segment* m2Seg = score->crMeasure(1)->first(SegmentType::ChordRest);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Custom voice map"), [&](Transaction& tx) {
        EditStaveSharing::setTrackMapping(tx, m2Seg, sharedPart, 8, 5);
    });

    auto customVoiceMap = [&]() {
        return sharedPart->exactStaveSharingStateAtTick(m2Seg->tick())->userTrackMap().value();
    };
    ASSERT_EQ(customVoiceMap().at(8), 5);

    // [WHEN] The first flute gets a second staff
    // Staves: 0-1 flute 1 (tracks 0-7), 2 shared part (tracks 8-11), 3 flute 2 (tracks 12-15)
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add staff"), [&](Transaction&) {
        Staff* staff = Factory::createStaff(flute1);
        staff->setPart(flute1);
        score->undoInsertStaff(staff, 1, true);
    });
    ASSERT_EQ(sharedPart->staff(0)->idx(), 2);
    ASSERT_EQ(flute2->staff(0)->idx(), 3);

    // [THEN] The second flute (track 12) is still in voice 2 of the shared staff (track 9)
    EXPECT_EQ(customVoiceMap().count(8), 0);
    EXPECT_EQ(customVoiceMap().at(12), 9);

    // [WHEN] It's undone
    score->undoRedo(true, nullptr);

    // [THEN] The second flute (track 8) is back in voice 2 of the shared staff (track 5)
    EXPECT_EQ(customVoiceMap().at(8), 5);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, ChangeSharedParts_Join_MapsNewMemberInCustomVoiceMap)
{
    // [GIVEN] Two flutes playing different notes in measure 2, and a shared part with the first one
    // Staves: 0 shared part (tracks 0-3), 1 flute 1 (tracks 4-7), 2 flute 2 (tracks 8-11)
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_18.mscx");
    ASSERT_TRUE(score);
    score->style().set(Sid::enableStaveSharing, true);

    Part* flute1 = score->parts().at(0);
    Part* flute2 = score->parts().at(1);

    SharedPart* sharedPart = nullptr;
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Create shared part"), [&](Transaction& tx) {
        sharedPart = EditStaveSharing::createSharedPart(tx, { flute1 });
    });
    ASSERT_TRUE(sharedPart);
    ASSERT_EQ(flute1->staff(0)->idx(), 1);
    score->doLayout();

    // [GIVEN] A custom voice map from measure 2, a copy of the default one: the first flute (track 4) in voice 1 (track 0)
    Measure* m2 = score->crMeasure(1);
    ASSERT_TRUE(m2);
    Segment* m2Seg = m2->first(SegmentType::ChordRest);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Custom voice map"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, m2Seg, sharedPart, false);
    });

    auto customVoiceMap = [&]() {
        return sharedPart->exactStaveSharingStateAtTick(m2->tick())->userTrackMap().value();
    };
    ASSERT_EQ(customVoiceMap(), (SharedTrackMap { { 4, 0 } })) << dump(customVoiceMap());

    // [WHEN] The second flute joins
    // Staves: 0-1 shared part (tracks 0-7), 2 flute 1 (tracks 8-11), 3 flute 2 (tracks 12-15)
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add to shared part"), [&](Transaction& tx) {
        EditStaveSharing::changeSharedParts(tx, score, SharedPartsChange().join({ flute2 }, sharedPart));
    });
    ASSERT_EQ(flute1->staff(0)->idx(), 2);
    ASSERT_EQ(flute2->staff(0)->idx(), 3);
    score->doLayout();

    // [THEN] The first flute (track 8) stays in voice 1 of the first shared staff (track 0),
    //        and the second flute (track 12) is in voice 1 of its new shared staff (track 4)
    EXPECT_EQ(customVoiceMap(), (SharedTrackMap { { 8, 0 }, { 12, 4 } })) << dump(customVoiceMap());
    ASSERT_TRUE(sharedPart->exactStaveSharingStateAtTick(m2->tick())->isUserMapValid());

    // [THEN] Both flutes are drawn on the shared staves in measure 2
    for (const auto& [originTrack, sharedTrack] : customVoiceMap()) {
        bool hasNotes = false;
        for (Segment* seg = m2->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
            const EngravingItem* originItem = seg->element(originTrack);
            if (!originItem) {
                continue;
            }
            hasNotes = hasNotes || originItem->isChord();
            const EngravingItem* sharedItem = seg->element(sharedTrack);
            ASSERT_TRUE(sharedItem && sharedItem->isChordRest())
                << "Origin track " << originTrack << ", tick " << seg->tick().toString().toStdString();
            EXPECT_EQ(sharedItem->type(), originItem->type())
                << "Origin track " << originTrack << ", tick " << seg->tick().toString().toStdString();
            if (originItem->isChord() && sharedItem->isChord()) {
                const Chord* originChord = toChord(originItem);
                const Chord* sharedChord = toChord(sharedItem);
                EXPECT_EQ(sharedChord->notes().size(), originChord->notes().size())
                    << "Origin track " << originTrack << ", tick " << seg->tick().toString().toStdString();
                for (const Note* note : originChord->notes()) {
                    EXPECT_TRUE(sharedChord->findNote(note->pitch()))
                        << "Origin track " << originTrack << ", tick " << seg->tick().toString().toStdString()
                        << ", pitch " << note->pitch();
                }
            }
        }
        EXPECT_TRUE(hasNotes) << "Origin track " << originTrack;
    }

    // [WHEN] It's undone
    score->undoRedo(true, nullptr);

    // [THEN] The custom voice map is as it was
    EXPECT_EQ(customVoiceMap(), (SharedTrackMap { { 4, 0 } })) << dump(customVoiceMap());

    delete score;
}

TEST_F(Engraving_StaveSharingTests, ChangeSharedParts_Join_MapsNewMemberInResetVoiceMap)
{
    // [GIVEN] A shared part with the first flute
    // Staves: 0 shared part (tracks 0-3), 1 flute 1 (tracks 4-7), 2 flute 2 (tracks 8-11)
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00.mscx");
    ASSERT_TRUE(score);
    score->style().set(Sid::enableStaveSharing, true);

    Part* flute1 = score->parts().at(0);
    Part* flute2 = score->parts().at(1);

    SharedPart* sharedPart = nullptr;
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Create shared part"), [&](Transaction& tx) {
        sharedPart = EditStaveSharing::createSharedPart(tx, { flute1 });
    });
    ASSERT_TRUE(sharedPart);
    score->doLayout();

    // [GIVEN] A reset from measure 2, storing the first flute (track 4) in voice 1 (track 0)
    Segment* m2Seg = score->crMeasure(1)->first(SegmentType::ChordRest);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Reset voice map"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, m2Seg, sharedPart, true);
    });

    auto m2State = [&]() {
        return sharedPart->exactStaveSharingStateAtTick(m2Seg->tick());
    };
    ASSERT_TRUE(m2State() && m2State()->isReset());
    ASSERT_EQ(m2State()->userTrackMap(), (SharedTrackMap { { 4, 0 } }));

    // [WHEN] The second flute joins
    // Staves: 0-1 shared part (tracks 0-7), 2 flute 1 (tracks 8-11), 3 flute 2 (tracks 12-15)
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add to shared part"), [&](Transaction& tx) {
        EditStaveSharing::changeSharedParts(tx, score, SharedPartsChange().join({ flute2 }, sharedPart));
    });

    // [THEN] It's still a reset, and the stored map includes the second flute (track 12) on its new shared staff (track 4)
    ASSERT_TRUE(m2State());
    EXPECT_TRUE(m2State()->isReset());
    EXPECT_EQ(m2State()->userTrackMap(), (SharedTrackMap { { 8, 0 }, { 12, 4 } }));

    delete score;
}

TEST_F(Engraving_StaveSharingTests, ChangeSharedParts_Leave_ResetsCustomVoiceMapOnRemovedStaff)
{
    // [GIVEN] Both flutes in a shared part
    // Staves: 0-1 shared part (tracks 0-7), 2 flute 1 (tracks 8-11), 3 flute 2 (tracks 12-15)
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + "staveSharing_00.mscx");
    ASSERT_TRUE(score);
    score->style().set(Sid::enableStaveSharing, true);

    Part* flute1 = score->parts().at(0);
    Part* flute2 = score->parts().at(1);

    SharedPart* sharedPart = nullptr;
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Create shared part"), [&](Transaction& tx) {
        sharedPart = EditStaveSharing::createSharedPart(tx, { flute1, flute2 });
    });
    ASSERT_TRUE(sharedPart);
    ASSERT_EQ(flute1->staff(0)->idx(), 2);
    ASSERT_EQ(flute2->staff(0)->idx(), 3);
    score->doLayout();

    // [GIVEN] From measure 2, the first flute (track 8) is on the second shared staff (track 4),
    //         and the second flute (track 12) on the first one (track 0)
    Segment* m2Seg = score->crMeasure(1)->first(SegmentType::ChordRest);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Custom voice map"), [&](Transaction& tx) {
        EditStaveSharing::setTrackMapping(tx, m2Seg, sharedPart, 8, 4);
        EditStaveSharing::setTrackMapping(tx, m2Seg, sharedPart, 12, 0);
    });

    auto m2State = [&]() {
        return sharedPart->exactStaveSharingStateAtTick(m2Seg->tick());
    };
    ASSERT_TRUE(m2State());
    ASSERT_EQ(m2State()->userTrackMap(), (SharedTrackMap { { 8, 4 }, { 12, 0 } }));

    // [WHEN] The second flute leaves, so the second shared staff is removed
    // Staves: 0 shared part (tracks 0-3), 1 flute 1 (tracks 4-7), 2 flute 2 (tracks 8-11)
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Remove from shared part"), [&](Transaction& tx) {
        EditStaveSharing::changeSharedParts(tx, score, SharedPartsChange().leave({ flute2 }));
    });
    ASSERT_EQ(sharedPart->nstaves(), 1);
    score->doLayout();

    // [THEN] The custom voice map is reset to the default, and layout keeps it
    ASSERT_TRUE(m2State());
    EXPECT_TRUE(m2State()->isReset());

    // [WHEN] The reset is cleared
    StaveSharingChange* change = toStaveSharingChange(m2Seg->findAnnotation(ElementType::STAVE_SHARING_CHANGE, 0, 0));
    ASSERT_TRUE(change);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Clear reset"), [&](Transaction& tx) {
        EditStaveSharing::setIsReset(tx, change, false);
    });

    // [THEN] The custom voice map is the default one: the first flute (track 4) on the shared staff (track 0)
    ASSERT_TRUE(m2State());
    EXPECT_FALSE(m2State()->isReset());
    EXPECT_EQ(m2State()->userTrackMap(), (SharedTrackMap { { 4, 0 } }));

    // [WHEN] Clearing the reset is undone
    score->undoRedo(true, nullptr);

    // [THEN] It's a reset again
    ASSERT_TRUE(m2State());
    EXPECT_TRUE(m2State()->isReset());

    // [WHEN] Leaving is undone
    score->undoRedo(true, nullptr);

    // [THEN] The custom voice map is back
    ASSERT_TRUE(m2State());
    EXPECT_FALSE(m2State()->isReset());
    EXPECT_EQ(m2State()->userTrackMap(), (SharedTrackMap { { 8, 4 }, { 12, 0 } }));

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testHeaderClefsOnSharedStaves)
{
    // [GIVEN] A score with 2 staves, both changing to bass clef at the end of the first measure
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_11.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    // [THEN] The final system should have 2 visible staves, both with bass header clefs
    Measure* lastMeasure = score->lastMeasure();
    ASSERT_TRUE(lastMeasure);
    System* lastSystem = lastMeasure->system();
    ASSERT_TRUE(lastSystem);
    Measure* firstMeasure = lastSystem->firstMeasure();
    ASSERT_TRUE(firstMeasure);
    Segment* headerClefSeg = firstMeasure->findSegment(SegmentType::HeaderClef, firstMeasure->tick());
    ASSERT_TRUE(headerClefSeg);

    std::vector<staff_idx_t> visibleStaves;
    for (staff_idx_t staffIdx = 0; staffIdx < lastSystem->staves().size(); ++staffIdx) {
        if (lastSystem->staff(staffIdx)->show()) {
            visibleStaves.push_back(staffIdx);
        }
    }
    ASSERT_EQ(visibleStaves.size(), 2);

    for (staff_idx_t staffIdx : visibleStaves) {
        EngravingItem* item = headerClefSeg->element(staff2track(staffIdx));
        ASSERT_TRUE(item && item->isClef());
        EXPECT_EQ(toClef(item)->clefType(), ClefType::F);
    }

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testHeaderAndCourtesyKeySigsOnSharedStaves)
{
    // [GIVEN] A score with 2 staves, the second changing instrument (and key) at the start of the final system
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_12.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(sharedPart->nstaves(), 2);

    const staff_idx_t secondSharedStaff = sharedPart->staff(1)->idx();
    const track_idx_t secondSharedTrack = staff2track(secondSharedStaff);

    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m2 && m3);

    // [THEN] The second shared staff should be visible on the final system
    System* lastSystem = score->lastMeasure()->system();
    ASSERT_TRUE(lastSystem);
    ASSERT_EQ(lastSystem->firstMeasure(), m3);
    EXPECT_TRUE(lastSystem->staff(secondSharedStaff)->show());

    // [THEN] It should have a header key signature of A major at the start of bar 3
    Segment* headerKeySigSeg = m3->findSegment(SegmentType::KeySig, m3->tick());
    ASSERT_TRUE(headerKeySigSeg);
    EngravingItem* headerKeySig = headerKeySigSeg->element(secondSharedTrack);
    ASSERT_TRUE(headerKeySig && headerKeySig->isKeySig());
    EXPECT_EQ(toKeySig(headerKeySig)->key(), Key::A);

    // [THEN] There should be a courtesy key signature in the trailer of bar 2
    Segment* courtesyKeySigSeg = m2->findSegment(SegmentType::KeySigAnnounce, m2->endTick());
    ASSERT_TRUE(courtesyKeySigSeg);
    EngravingItem* courtesyKeySig = courtesyKeySigSeg->element(secondSharedTrack);
    ASSERT_TRUE(courtesyKeySig && courtesyKeySig->isKeySig());
    EXPECT_EQ(toKeySig(courtesyKeySig)->key(), Key::A);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testUserSetFirstClefOnSharedStaves)
{
    // [GIVEN] A score with 2 staves, the second with a user-set header clef at the start of the score
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_13.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);

    Measure* firstMeasure = score->firstMeasure();
    ASSERT_TRUE(firstMeasure);
    Segment* headerClefSeg = firstMeasure->findSegment(SegmentType::HeaderClef, firstMeasure->tick());
    ASSERT_TRUE(headerClefSeg);

    const Staff* secondOriginStaff = originParts.at(1)->staff(0);
    EngravingItem* originClef = headerClefSeg->element(staff2track(secondOriginStaff->idx()));
    ASSERT_TRUE(originClef && originClef->isClef());
    ASSERT_FALSE(originClef->generated());

    // [THEN] The shared staff showing the second origin staff should have the same header clef
    const Staff* sharedStaff = nullptr;
    for (const Staff* staff : sharedPart->staves()) {
        if (sharedPart->originStaffForStaff(staff->idx(), firstMeasure->tick()) == secondOriginStaff) {
            sharedStaff = staff;
            break;
        }
    }
    ASSERT_TRUE(sharedStaff);

    EngravingItem* sharedClef = headerClefSeg->element(staff2track(sharedStaff->idx()));
    ASSERT_TRUE(sharedClef && sharedClef->isClef());
    EXPECT_EQ(toClef(sharedClef)->clefTypeList(), toClef(originClef)->clefTypeList());
    EXPECT_EQ(toClef(sharedClef)->clefTypeList(), ClefTypeList(ClefType::G, ClefType::F));

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testNoCourtesyKeySigWhenMappingChanges)
{
    // [GIVEN] A score with 3 staves, the third in a different key, where the origin mapped to the
    // second shared staff changes from the third staff to the second staff at the start of the second system
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_14.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled and the score is laid out again
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->setLayoutAll();
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(sharedPart->nstaves(), 3);
    ASSERT_EQ(originParts.size(), 3);

    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m2 && m3);
    ASSERT_TRUE(m2->system() && m3->system());
    ASSERT_NE(m2->system(), m3->system());

    const staff_idx_t secondSharedStaff = sharedPart->staff(1)->idx();
    ASSERT_EQ(sharedPart->originStaffForStaff(secondSharedStaff, m2->tick()), originParts.at(2)->staff(0));
    ASSERT_EQ(sharedPart->originStaffForStaff(secondSharedStaff, m3->tick()), originParts.at(1)->staff(0));

    // [THEN] There should be no courtesy key signature at the end of the first system
    EXPECT_FALSE(m2->hasCourtesyKeySig());
    Segment* courtesyKeySigSeg = m2->findSegment(SegmentType::KeySigAnnounce, m2->endTick());
    if (courtesyKeySigSeg) {
        EXPECT_FALSE(courtesyKeySigSeg->enabled() && courtesyKeySigSeg->element(staff2track(secondSharedStaff)));
    }

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testTimeSigsFollowOriginWhenMappingChanges)
{
    // [GIVEN] A score with 3 staves, the first two in 3/4 and the third in 6/8, where the origins mapped to the
    // second and third shared staves swap at the start of the second system without any time signature being present
    // 1st system   2nd system
    // 1 -> 1       1 -> 1
    // 2 -> 1       2 -> 2
    // 3 -> 2       3 -> 3
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled and the score is laid out again
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->setLayoutAll();
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(sharedPart->nstaves(), 3);
    ASSERT_EQ(originParts.size(), 3);

    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m2 && m3);
    ASSERT_TRUE(m2->system() && m3->system());
    ASSERT_NE(m2->system(), m3->system());

    const staff_idx_t secondSharedStaff = sharedPart->staff(1)->idx();
    const staff_idx_t thirdSharedStaff = sharedPart->staff(2)->idx();
    ASSERT_EQ(sharedPart->originStaffForStaff(secondSharedStaff, m2->tick()), originParts.at(2)->staff(0));
    ASSERT_EQ(sharedPart->originStaffForStaff(secondSharedStaff, m3->tick()), originParts.at(1)->staff(0));
    ASSERT_EQ(sharedPart->originStaffForStaff(thirdSharedStaff, m3->tick()), originParts.at(2)->staff(0));

    // [THEN] The shared staves should use the time signature of the origin mapped to them in the second system
    for (staff_idx_t sharedStaffIdx : { secondSharedStaff, thirdSharedStaff }) {
        const Staff* originStaff = sharedPart->originStaffForStaff(sharedStaffIdx, m3->tick());
        const TimeSig* sharedTimeSig = score->staff(sharedStaffIdx)->timeSig(m3->tick());
        const TimeSig* originTimeSig = originStaff->timeSig(m3->tick());
        ASSERT_TRUE(sharedTimeSig && originTimeSig);
        // == compares values, which would treat 6/8 and 3/4 as equal
        EXPECT_TRUE(sharedTimeSig->sig().identical(originTimeSig->sig()));
    }

    // [THEN] The 6/8 eighths on the third shared staff should be beamed in groups of 3, like on the origin staff
    const Segment* firstCRSeg = m3->first(SegmentType::ChordRest);
    ASSERT_TRUE(firstCRSeg);
    const ChordRest* sharedCR = toChordRest(firstCRSeg->element(staff2track(thirdSharedStaff)));
    const ChordRest* originCR = toChordRest(firstCRSeg->element(staff2track(originParts.at(2)->staff(0)->idx())));
    ASSERT_TRUE(sharedCR && originCR);
    ASSERT_TRUE(sharedCR->beam() && originCR->beam());
    EXPECT_EQ(originCR->beam()->elements().size(), 3);
    EXPECT_EQ(sharedCR->beam()->elements().size(), originCR->beam()->elements().size());

    delete score;
}

static const Staff* sharedStaffForOrigin(const SharedPart* sharedPart, const Staff* originStaff, const Fraction& tick)
{
    const StaveSharingState& state = sharedPart->staveSharingStateAtTick(tick);
    const track_idx_t sharedTrack = muse::value(state.sharedTrackMap(), staff2track(originStaff->idx()), muse::nidx);
    return sharedTrack != muse::nidx ? originStaff->score()->staff(track2staff(sharedTrack)) : nullptr;
}

TEST_F(Engraving_StaveSharingTests, testSingleClefChangeAtEndOfSystemOnSharedStave)
{
    // [GIVEN] A score with 2 unison bass clef staves and a line break after bar 2
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_22.mscx");
    ASSERT_TRUE(score);

    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m2 && m3);

    // [WHEN] Stave sharing is enabled and the first staff changes to treble clef at the start of the second system
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);

    Staff* firstOriginStaff = originParts.at(0)->staff(0);
    Staff* secondOriginStaff = originParts.at(1)->staff(0);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Change clef"), [&](Transaction& tx) {
        EditClef::undoChangeClef(tx, score, firstOriginStaff, m3, ClefType::G);
    });
    score->setLayoutAll();
    score->doLayout();
    ASSERT_NE(m2->system(), m3->system());

    // [THEN] Both origin staves share a stave on the first system, and are split on the second
    const Staff* sharedStaffInFirstSystem = sharedStaffForOrigin(sharedPart, firstOriginStaff, m2->tick());
    ASSERT_TRUE(sharedStaffInFirstSystem);
    EXPECT_EQ(sharedStaffForOrigin(sharedPart, secondOriginStaff, m2->tick()), sharedStaffInFirstSystem);

    const Staff* firstSharedStaff = sharedStaffForOrigin(sharedPart, firstOriginStaff, m3->tick());
    const Staff* secondSharedStaff = sharedStaffForOrigin(sharedPart, secondOriginStaff, m3->tick());
    ASSERT_TRUE(firstSharedStaff && secondSharedStaff);
    ASSERT_NE(firstSharedStaff, secondSharedStaff);

    // [THEN] The shared stave on the first system shows the treble clef change at the end of the system
    Segment* clefSeg = m2->findSegment(SegmentType::Clef, m2->endTick());
    ASSERT_TRUE(clefSeg);
    EngravingItem* courtesyClef = clefSeg->element(staff2track(sharedStaffInFirstSystem->idx()));
    ASSERT_TRUE(courtesyClef && courtesyClef->isClef());
    EXPECT_EQ(toClef(courtesyClef)->clefType(), ClefType::G);

    // [THEN] The split staves on the second system have the header clefs of their origin staves
    Segment* headerClefSeg = m3->findSegment(SegmentType::HeaderClef, m3->tick());
    ASSERT_TRUE(headerClefSeg);
    EngravingItem* firstHeaderClef = headerClefSeg->element(staff2track(firstSharedStaff->idx()));
    EngravingItem* secondHeaderClef = headerClefSeg->element(staff2track(secondSharedStaff->idx()));
    ASSERT_TRUE(firstHeaderClef && firstHeaderClef->isClef());
    ASSERT_TRUE(secondHeaderClef && secondHeaderClef->isClef());
    EXPECT_EQ(toClef(firstHeaderClef)->clefType(), ClefType::G);
    EXPECT_EQ(toClef(secondHeaderClef)->clefType(), ClefType::F);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testMultipleClefChangesAtEndOfSystemOnSharedStave)
{
    // [GIVEN] A score with 2 unison bass clef staves and a line break after bar 2
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_22.mscx");
    ASSERT_TRUE(score);

    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m2 && m3);

    // [WHEN] Stave sharing is enabled and both staves change to different clefs at the start of the second system
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);

    Staff* firstOriginStaff = originParts.at(0)->staff(0);
    Staff* secondOriginStaff = originParts.at(1)->staff(0);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Change clefs"), [&](Transaction& tx) {
        EditClef::undoChangeClef(tx, score, firstOriginStaff, m3, ClefType::G);
        EditClef::undoChangeClef(tx, score, secondOriginStaff, m3, ClefType::C3);
    });
    score->setLayoutAll();
    score->doLayout();
    ASSERT_NE(m2->system(), m3->system());

    // [THEN] Both origin staves share a stave on the first system, and are split on the second
    const Staff* sharedStaffInFirstSystem = sharedStaffForOrigin(sharedPart, firstOriginStaff, m2->tick());
    ASSERT_TRUE(sharedStaffInFirstSystem);
    EXPECT_EQ(sharedStaffForOrigin(sharedPart, secondOriginStaff, m2->tick()), sharedStaffInFirstSystem);

    const Staff* firstSharedStaff = sharedStaffForOrigin(sharedPart, firstOriginStaff, m3->tick());
    const Staff* secondSharedStaff = sharedStaffForOrigin(sharedPart, secondOriginStaff, m3->tick());
    ASSERT_TRUE(firstSharedStaff && secondSharedStaff);
    ASSERT_NE(firstSharedStaff, secondSharedStaff);

    // [THEN] The shared stave on the first system shows no clef change at the end of the system
    Segment* clefSeg = m2->findSegment(SegmentType::Clef, m2->endTick());
    ASSERT_TRUE(clefSeg);
    EXPECT_FALSE(clefSeg->element(staff2track(sharedStaffInFirstSystem->idx())));

    // [THEN] The split staves on the second system have the header clefs of their origin staves
    Segment* headerClefSeg = m3->findSegment(SegmentType::HeaderClef, m3->tick());
    ASSERT_TRUE(headerClefSeg);
    EngravingItem* firstHeaderClef = headerClefSeg->element(staff2track(firstSharedStaff->idx()));
    EngravingItem* secondHeaderClef = headerClefSeg->element(staff2track(secondSharedStaff->idx()));
    ASSERT_TRUE(firstHeaderClef && firstHeaderClef->isClef());
    ASSERT_TRUE(secondHeaderClef && secondHeaderClef->isClef());
    EXPECT_EQ(toClef(firstHeaderClef)->clefType(), ClefType::G);
    EXPECT_EQ(toClef(secondHeaderClef)->clefType(), ClefType::C3);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testMultipleClefChangesMidSystemOnSharedStave)
{
    // [GIVEN] A score with 2 unison bass clef staves and a line break after bar 2
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_22.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->crMeasure(0);
    Measure* m2 = score->crMeasure(1);
    ASSERT_TRUE(m1 && m2);

    // [WHEN] Stave sharing is enabled and both staves change to tenor clef at the start of bar 2, in the middle of the first system
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);

    Staff* firstOriginStaff = originParts.at(0)->staff(0);
    Staff* secondOriginStaff = originParts.at(1)->staff(0);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Change clefs"), [&](Transaction& tx) {
        EditClef::undoChangeClef(tx, score, firstOriginStaff, m2, ClefType::C4);
        EditClef::undoChangeClef(tx, score, secondOriginStaff, m2, ClefType::C4);
    });
    score->setLayoutAll();
    score->doLayout();
    ASSERT_EQ(m1->system(), m2->system());

    // [THEN] Both origin staves share a stave in bar 1
    const Staff* sharedStaff = sharedStaffForOrigin(sharedPart, firstOriginStaff, m1->tick());
    ASSERT_TRUE(sharedStaff);
    EXPECT_EQ(sharedStaffForOrigin(sharedPart, secondOriginStaff, m1->tick()), sharedStaff);

    // [THEN] The shared stave shows the tenor clef change at the end of bar 1
    Segment* clefSeg = m1->findSegment(SegmentType::Clef, m1->endTick());
    ASSERT_TRUE(clefSeg);
    EngravingItem* sharedClef = clefSeg->element(staff2track(sharedStaff->idx()));
    ASSERT_TRUE(sharedClef && sharedClef->isClef());
    EXPECT_EQ(toClef(sharedClef)->clefType(), ClefType::C4);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testMatchingClefChangesAtEndOfSystemOnSharedStave)
{
    // [GIVEN] A score with 2 unison bass clef staves and a line break after bar 2
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_22.mscx");
    ASSERT_TRUE(score);

    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m2 && m3);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);

    Staff* firstOriginStaff = originParts.at(0)->staff(0);
    Staff* secondOriginStaff = originParts.at(1)->staff(0);

    // [WHEN] Both staves change to treble clef at the start of the second system
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Change clefs"), [&](Transaction& tx) {
        EditClef::undoChangeClef(tx, score, firstOriginStaff, m3, ClefType::G);
        EditClef::undoChangeClef(tx, score, secondOriginStaff, m3, ClefType::G);
    });
    score->setLayoutAll();
    score->doLayout();
    ASSERT_NE(m2->system(), m3->system());

    const Staff* sharedStaffInFirstSystem = sharedStaffForOrigin(sharedPart, firstOriginStaff, m2->tick());
    ASSERT_TRUE(sharedStaffInFirstSystem);
    ASSERT_EQ(sharedStaffForOrigin(sharedPart, secondOriginStaff, m2->tick()), sharedStaffInFirstSystem);
    const track_idx_t sharedTrack = staff2track(sharedStaffInFirstSystem->idx());

    // [THEN] The shared stave on the first system shows the treble clef change at the end of the system
    Segment* clefSeg = m2->findSegment(SegmentType::Clef, m2->endTick());
    ASSERT_TRUE(clefSeg);
    EngravingItem* courtesyClef = clefSeg->element(sharedTrack);
    ASSERT_TRUE(courtesyClef && courtesyClef->isClef());
    EXPECT_EQ(toClef(courtesyClef)->clefType(), ClefType::G);

    // [WHEN] The second staff changes to a different clef, so the clefs no longer match
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Change clef"), [&](Transaction& tx) {
        EditClef::undoChangeClef(tx, score, secondOriginStaff, m3, ClefType::C3);
    });
    score->setLayoutAll();
    score->doLayout();
    ASSERT_NE(m2->system(), m3->system());
    ASSERT_EQ(sharedStaffForOrigin(sharedPart, firstOriginStaff, m2->tick()), sharedStaffInFirstSystem);
    ASSERT_EQ(sharedStaffForOrigin(sharedPart, secondOriginStaff, m2->tick()), sharedStaffInFirstSystem);

    // [THEN] The previous shared clef at the end of the system is removed
    clefSeg = m2->findSegment(SegmentType::Clef, m2->endTick());
    ASSERT_TRUE(clefSeg);
    EXPECT_FALSE(clefSeg->element(sharedTrack));

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testEndOfSystemClefChangeOnOneOfSeveralSharedStaves)
{
    // [GIVEN] A score with 3 treble clef staves and a line break after bar 2, where on the first system
    // the first two staves share the first shared stave and the third staff is on the second shared stave
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
    ASSERT_TRUE(score);

    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m2 && m3);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    Staff* firstOriginStaff = originParts.at(0)->staff(0);
    Staff* secondOriginStaff = originParts.at(1)->staff(0);
    Staff* thirdOriginStaff = originParts.at(2)->staff(0);

    // [WHEN] Only the third staff changes clef at the start of the second system
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Change clef"), [&](Transaction& tx) {
        EditClef::undoChangeClef(tx, score, thirdOriginStaff, m3, ClefType::F);
    });
    score->setLayoutAll();
    score->doLayout();
    ASSERT_NE(m2->system(), m3->system());

    const Staff* firstSharedStaff = sharedStaffForOrigin(sharedPart, firstOriginStaff, m2->tick());
    const Staff* thirdSharedStaff = sharedStaffForOrigin(sharedPart, thirdOriginStaff, m2->tick());
    ASSERT_TRUE(firstSharedStaff && thirdSharedStaff);
    ASSERT_EQ(sharedStaffForOrigin(sharedPart, secondOriginStaff, m2->tick()), firstSharedStaff);
    ASSERT_NE(firstSharedStaff, thirdSharedStaff);

    // [THEN] Only the shared stave showing the third staff has the clef change at the end of the system
    Segment* clefSeg = m2->findSegment(SegmentType::Clef, m2->endTick());
    ASSERT_TRUE(clefSeg);
    EXPECT_FALSE(clefSeg->element(staff2track(firstSharedStaff->idx())));
    EngravingItem* courtesyClef = clefSeg->element(staff2track(thirdSharedStaff->idx()));
    ASSERT_TRUE(courtesyClef && courtesyClef->isClef());
    EXPECT_EQ(toClef(courtesyClef)->clefType(), ClefType::F);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testPreferFlatsOnSharedStaves)
{
    // [GIVEN] Flute and two clarinets preferring flats, with a key change to E major (concert) for all staves in m.2
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_09.mscx");
    ASSERT_TRUE(score);

    const Fraction keyChangeTick = score->crMeasure(1)->tick();

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(sharedPart->nstaves(), 2);

    // [THEN] The shared staves show G♭ major, like the origin staves
    for (const Part* originPart : sharedPart->originParts()) {
        EXPECT_EQ(originPart->staff(0)->key(keyChangeTick), Key::G_B);
    }
    for (const Staff* sharedStaff : sharedPart->staves()) {
        if (sharedPart->originPartForStaff(sharedStaff->idx(), keyChangeTick)) {
            EXPECT_EQ(sharedStaff->key(keyChangeTick), Key::G_B);
        }
    }
    checkSharedKeysMatchOrigins(sharedPart, keyChangeTick);

    // [WHEN] Concert pitch is toggled on and off
    toggleConcertPitch(score);
    score->doLayout();

    // [THEN] The shared staves still match the origin staves
    checkSharedKeysMatchOrigins(sharedPart, keyChangeTick);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testInstrumentChangeForAllOriginParts)
{
    // [GIVEN] Flute and two clarinets, both changing to alto saxophone in m.2, with a key change to G major (concert) for all staves in m.4
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_10.mscx");
    ASSERT_TRUE(score);

    const Fraction instrumentChangeTick = score->crMeasure(1)->tick();
    const Fraction keyChangeTick = score->crMeasure(3)->tick();

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(sharedPart->nstaves(), 2);

    // [THEN] The shared staves show E major from m.4, like the origin staves
    for (const Part* originPart : sharedPart->originParts()) {
        EXPECT_EQ(originPart->staff(0)->key(keyChangeTick), Key::E);
    }
    for (const Staff* sharedStaff : sharedPart->staves()) {
        if (sharedPart->originPartForStaff(sharedStaff->idx(), keyChangeTick)) {
            EXPECT_EQ(sharedStaff->key(keyChangeTick), Key::E);
        }
    }
    checkSharedKeysMatchOrigins(sharedPart, instrumentChangeTick);
    checkSharedKeysMatchOrigins(sharedPart, keyChangeTick);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testNoStaleHeaderKeySigAfterDisablingStaveSharing)
{
    // [GIVEN] Two clarinets with a key change in m.2, and m.8 at the start of the second system
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staleHeaderKeySig.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled, then disabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Disable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, false);
    });
    score->doLayout();

    // [WHEN] A system break is added at measure 3
    Measure* m3 = score->crMeasure(2);
    Measure* m8 = score->crMeasure(7);
    ASSERT_TRUE(m3 && m8);
    ASSERT_TRUE(m8->system());
    ASSERT_EQ(m8->system()->firstMeasure(), m8);

    score->startCmd(muse::TranslatableString::untranslatable("Add system break"));
    m3->undoSetLineBreak(true);
    score->endCmd();
    score->doLayout();

    // [THEN] Measure 8 should not be the start of a system
    ASSERT_TRUE(m8->system());
    ASSERT_NE(m8->system()->firstMeasure(), m8);

    // [THEN] Measure 8 should not have a key signature on any staff
    const Segment* keySigSeg = m8->findSegment(SegmentType::KeySig, m8->tick());
    if (keySigSeg && keySigSeg->enabled()) {
        for (staff_idx_t staffIdx = 0; staffIdx < score->nstaves(); ++staffIdx) {
            EXPECT_FALSE(keySigSeg->element(staff2track(staffIdx))) << "Key signature in measure 8 on staff " << staffIdx;
        }
    }

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testHeaderKeySigUpdatedWhenStavesSplitMidSystem)
{
    // [GIVEN] Two clarinets in D major, resting until crossing voices in m.3, with a line break after m.4
    // The first system must not be the last on the page, as page layout rebuilds the last system's header
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staleHeaderKeySigAfterMappingChange.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(sharedPart->nstaves(), 2);

    Measure* m1 = score->crMeasure(0);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m1 && m3);
    ASSERT_TRUE(m1->system());
    ASSERT_EQ(m1->system(), m3->system());
    ASSERT_NE(m1->system(), score->lastMeasure()->system());

    // [THEN] The second shared staff should show the second clarinet from the start of the system
    const staff_idx_t secondSharedStaff = sharedPart->staff(1)->idx();
    ASSERT_EQ(sharedPart->originStaffForStaff(secondSharedStaff, m1->tick()), originParts.at(1)->staff(0));
    EXPECT_TRUE(m1->system()->staff(secondSharedStaff)->show());

    // [THEN] Its header key signature should be D major, not the C major from before the staves split
    Segment* headerKeySigSeg = m1->findSegment(SegmentType::KeySig, m1->tick());
    ASSERT_TRUE(headerKeySigSeg);
    EngravingItem* headerKeySig = headerKeySigSeg->element(staff2track(secondSharedStaff));
    ASSERT_TRUE(headerKeySig && headerKeySig->isKeySig());
    EXPECT_EQ(toKeySig(headerKeySig)->key(), Key::D);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testNoStaleSystemHeaderAfterTogglingStaveSharingAndAddingSystemBreaks)
{
    // [GIVEN] A new score with two clarinets
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staleHeaderAfterSystemBreaks.mscx");
    ASSERT_TRUE(score);

    auto toggleStaveSharing = [score](bool enable) {
        score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Toggle stave sharing"), [&](Transaction& tx) {
            EditStaveSharing::toggleStaveSharing(tx, score, enable);
        });
    };

    auto addSystemBreak = [score](int measureIdx) {
        Measure* m = score->crMeasure(measureIdx);
        ASSERT_TRUE(m);
        score->startCmd(muse::TranslatableString::untranslatable("Add system break"));
        m->undoSetLineBreak(true);
        score->endCmd();
    };

    // [WHEN] Stave sharing is toggled on and off, then a system break is added at the end of m.2,
    // then stave sharing is toggled on and off, then a system break is added at the end of m.4,
    // then stave sharing is toggled on
    toggleStaveSharing(true);
    toggleStaveSharing(false);
    addSystemBreak(1);
    toggleStaveSharing(true);
    toggleStaveSharing(false);
    addSystemBreak(3);
    toggleStaveSharing(true);

    // [THEN] Only measures starting a system should have a header clef, header key signature or start barline
    for (Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        ASSERT_TRUE(m->system());
        if (m->isFirstInSystem()) {
            continue;
        }

        for (const Segment& seg : m->segments()) {
            const bool isHeaderSeg = seg.isHeaderClefType() || (seg.isKeySigType() && seg.header()) || seg.isBeginBarLineType();
            if (!isHeaderSeg || !seg.enabled()) {
                continue;
            }
            for (staff_idx_t staffIdx = 0; staffIdx < score->nstaves(); ++staffIdx) {
                EXPECT_FALSE(seg.element(staff2track(staffIdx)))
                    << seg.subTypeName() << " in measure " << m->measureNumber() + 1 << " on staff " << staffIdx;
            }
        }
    }

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testUserTrackMapValidAfterLocalTimeSig)
{
    // [GIVEN] A score with 2 flute staves, the first with a local 3/4 time signature in measure 2,
    // and the staves in unison from measure 4
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"localTimeSigSharingChange.mscx");
    ASSERT_TRUE(score);

    // [WHEN] Stave sharing is enabled
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());

    // [WHEN] A stave sharing change is added at the start of measure 5, mapping both origin staves to the first shared stave
    Measure* m5 = score->crMeasure(4);
    ASSERT_TRUE(m5);
    Segment* seg = m5->first(SegmentType::ChordRest);
    ASSERT_TRUE(seg);

    const SharedTrackMap userTrackMap = { { origin1, shared1 }, { origin2, shared1 } };

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Stave sharing tests"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, seg, sharedPart, false);
        for (const auto& [originTrack, sharedTrack] : userTrackMap) {
            EditStaveSharing::setTrackMapping(tx, seg, sharedPart, originTrack, sharedTrack);
        }
    });
    score->doLayout();

    // [THEN] The user track map should be stored and flagged as valid
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m5->tick());
    ASSERT_TRUE(state && state->userTrackMap());
    EXPECT_EQ(state->userTrackMap().value(), userTrackMap) << dump(state->userTrackMap().value());
    EXPECT_TRUE(state->isUserMapValid());

    // [THEN] The user track map should be used from measure 5
    const SharedTrackMap& m5TrackMap = sharedPart->staveSharingStateAtTick(m5->tick()).sharedTrackMap();
    EXPECT_EQ(m5TrackMap, userTrackMap) << dump(m5TrackMap);

    // [THEN] The score should not be corrupt
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

static void expectLaidOut(const Segment* seg, const EngravingItem* item)
{
    EXPECT_TRUE(seg->enabled()) << item->typeName() << " segment disabled on track " << item->track() << " at tick "
                                << seg->tick().toString().toStdString();
    EXPECT_FALSE(item->ldata()->bbox().isEmpty()) << item->typeName() << " not laid out on track " << item->track() << " at tick "
                                                  << seg->tick().toString().toStdString();
}

static void expectClefAt(const Measure* measure, const Fraction& tick, track_idx_t track, ClefType expectedType)
{
    const Segment* seg = measure->findSegment(SegmentType::Clef, tick);
    const EngravingItem* clef = seg ? seg->element(track) : nullptr;
    EXPECT_TRUE(clef && clef->isClef()) << "No clef on track " << track << " at tick " << tick.toString().toStdString();
    if (clef && clef->isClef()) {
        EXPECT_EQ(toClef(clef)->clefType(), expectedType) << "Track " << track << " at tick " << tick.toString().toStdString();
        expectLaidOut(seg, clef);
    }
}

static void expectKeySigAt(const Measure* measure, const Fraction& tick, track_idx_t track, Key expectedKey)
{
    const Segment* seg = measure->findSegment(SegmentType::KeySig, tick);
    const EngravingItem* keySig = seg ? seg->element(track) : nullptr;
    EXPECT_TRUE(keySig && keySig->isKeySig()) << "No key signature on track " << track << " at tick " << tick.toString().toStdString();
    if (keySig && keySig->isKeySig()) {
        EXPECT_EQ(toKeySig(keySig)->key(), expectedKey) << "Track " << track << " at tick " << tick.toString().toStdString();
        expectLaidOut(seg, keySig);
    }
}

static void expectKeySigAt(const Measure* measure, track_idx_t track, Key expectedKey)
{
    expectKeySigAt(measure, measure->tick(), track, expectedKey);
}

TEST_F(Engraving_StaveSharingTests, testClefAtSharingChangeMovingPlayerInOtherClef)
{
    // PR #35482 review comment 6913362608: a stave sharing change moving a player in another clef onto a staff
    // must draw that player's clef at the change

    // [GIVEN] Three clarinets in unison, with Cl.2 in tenor clef, and stave sharing enabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"sharingChangeClarinets.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    Measure* m1 = score->crMeasure(0);
    Measure* m2 = score->crMeasure(1);
    ASSERT_TRUE(m1 && m2);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Change clef"), [&](Transaction& tx) {
        EditClef::undoChangeClef(tx, score, originParts.at(1)->staff(0), m1, ClefType::C4);
    });
    score->setLayoutAll();
    score->doLayout();

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    // [THEN] Cl.1 and Cl.3 share the first shared staff, and Cl.2 is on the second
    const SharedTrackMap& m1TrackMap = sharedPart->staveSharingStateAtTick(m1->tick()).sharedTrackMap();
    ASSERT_EQ(m1TrackMap, SharedTrackMap({ { origin1, shared1 }, { origin2, shared2 }, { origin3, shared1 } })) << dump(m1TrackMap);

    // [WHEN] A stave sharing change at bar 2 swaps the players on the two shared staves
    const SharedTrackMap userTrackMap = { { origin1, shared2 }, { origin2, shared1 }, { origin3, shared2 } };
    Segment* seg = m2->first(SegmentType::ChordRest);
    ASSERT_TRUE(seg);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add stave sharing change"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, seg, sharedPart, false);
        for (const auto& [originTrack, sharedTrack] : userTrackMap) {
            EditStaveSharing::setTrackMapping(tx, seg, sharedPart, originTrack, sharedTrack);
        }
    });
    score->doLayout();

    ASSERT_EQ(m1->system(), m2->system());
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m2->tick());
    ASSERT_TRUE(state && state->isUserMapValid());
    const SharedTrackMap& m2TrackMap = sharedPart->staveSharingStateAtTick(m2->tick()).sharedTrackMap();
    ASSERT_EQ(m2TrackMap, userTrackMap) << dump(m2TrackMap);
    ASSERT_EQ(sharedPart->staff(0)->clefType(m2->tick()), originParts.at(1)->staff(0)->clefType(m2->tick()));
    ASSERT_EQ(sharedPart->staff(1)->clefType(m2->tick()), originParts.at(0)->staff(0)->clefType(m2->tick()));
    ASSERT_EQ(sharedPart->staff(0)->clefType(m2->tick()).transposingClef, ClefType::C4);
    ASSERT_EQ(sharedPart->staff(1)->clefType(m2->tick()).transposingClef, ClefType::G);

    // [THEN] Each shared staff shows the clef of the players moved onto it at the end of bar 1
    expectClefAt(m1, m2->tick(), shared1, ClefType::C4);
    expectClefAt(m1, m2->tick(), shared2, ClefType::G);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testKeySigsAtSharingChangeSwappingTranspositions)
{
    // PR #35482 review comment 6913522087: a stave sharing change or reset swapping players with different
    // transpositions must draw their key signatures at the change

    // [GIVEN] Cl.1 and Cl.2 in B flat in unison, Cl.3 in A, in concert C, and stave sharing enabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"sharingChangeTranspositions.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    Measure* m1 = score->crMeasure(0);
    Measure* m3 = score->crMeasure(2);
    Measure* m6 = score->crMeasure(5);
    ASSERT_TRUE(m1 && m3 && m6);

    // [THEN] Cl.1 and Cl.2 share the first shared staff, and Cl.3 is on the second
    const SharedTrackMap defaultTrackMap = { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared2 } };
    const SharedTrackMap& m1TrackMap = sharedPart->staveSharingStateAtTick(m1->tick()).sharedTrackMap();
    ASSERT_EQ(m1TrackMap, defaultTrackMap) << dump(m1TrackMap);

    // [WHEN] A stave sharing change at bar 3 swaps the players, and a reset at bar 6 swaps them back
    const SharedTrackMap userTrackMap = { { origin1, shared2 }, { origin2, shared2 }, { origin3, shared1 } };
    Segment* m3Seg = m3->first(SegmentType::ChordRest);
    Segment* m6Seg = m6->first(SegmentType::ChordRest);
    ASSERT_TRUE(m3Seg && m6Seg);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add stave sharing change"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, m3Seg, sharedPart, false);
        for (const auto& [originTrack, sharedTrack] : userTrackMap) {
            EditStaveSharing::setTrackMapping(tx, m3Seg, sharedPart, originTrack, sharedTrack);
        }
    });
    score->doLayout();
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add stave sharing reset"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, m6Seg, sharedPart, true);
    });
    score->doLayout();

    ASSERT_EQ(m3->system(), m6->system());
    ASSERT_FALSE(m3->isFirstInSystem());
    ASSERT_FALSE(m6->isFirstInSystem());

    std::optional<StaveSharingState> m3State = sharedPart->exactStaveSharingStateAtTick(m3->tick());
    ASSERT_TRUE(m3State && m3State->isUserMapValid());
    const SharedTrackMap& m3TrackMap = sharedPart->staveSharingStateAtTick(m3->tick()).sharedTrackMap();
    ASSERT_EQ(m3TrackMap, userTrackMap) << dump(m3TrackMap);

    std::optional<StaveSharingState> m6State = sharedPart->exactStaveSharingStateAtTick(m6->tick());
    ASSERT_TRUE(m6State && m6State->isReset());
    const SharedTrackMap& m6TrackMap = sharedPart->staveSharingStateAtTick(m6->tick()).sharedTrackMap();
    ASSERT_EQ(m6TrackMap, defaultTrackMap) << dump(m6TrackMap);

    ASSERT_EQ(sharedPart->staff(0)->key(m3->tick()), Key::E_B);
    ASSERT_EQ(sharedPart->staff(1)->key(m3->tick()), Key::D);
    ASSERT_EQ(sharedPart->staff(0)->key(m6->tick()), Key::D);
    ASSERT_EQ(sharedPart->staff(1)->key(m6->tick()), Key::E_B);

    // [THEN] Each shared staff shows the key signature of the players moved onto it at the change and at the reset
    expectKeySigAt(m3, shared1, Key::E_B);
    expectKeySigAt(m3, shared2, Key::D);
    expectKeySigAt(m6, shared1, Key::D);
    expectKeySigAt(m6, shared2, Key::E_B);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testKeySigOnStaffBroughtInBySharingChange)
{
    // PR #35482 review comments 6913617268 & 7105375641: a shared staff brought in by a stave sharing change mid-system
    // must start the system with the clef and key signature of the player it is brought in for, and not restate them at the change

    // [GIVEN] Three clarinets in unison in written D major, and stave sharing enabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"sharingChangeClarinets.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });
    score->doLayout();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const staff_idx_t sharedStaff2 = sharedPart->staff(1)->idx();
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedStaff2);

    Measure* m1 = score->crMeasure(0);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m1 && m3);

    // [THEN] All players share the first shared staff, so nothing is mapped to the second
    const SharedTrackMap& m1TrackMap = sharedPart->staveSharingStateAtTick(m1->tick()).sharedTrackMap();
    ASSERT_EQ(m1TrackMap, SharedTrackMap({ { origin1, shared1 }, { origin2, shared1 }, { origin3, shared1 } })) << dump(m1TrackMap);

    // [WHEN] A stave sharing change at bar 3 moves Cl.3 onto the second shared staff
    Segment* seg = m3->first(SegmentType::ChordRest);
    ASSERT_TRUE(seg);
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add stave sharing change"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, seg, sharedPart, false);
        EditStaveSharing::setTrackMapping(tx, seg, sharedPart, origin3, shared2);
    });
    score->doLayout();

    ASSERT_EQ(m1->system(), m3->system());
    const SharedTrackMap& m3TrackMap = sharedPart->staveSharingStateAtTick(m3->tick()).sharedTrackMap();
    ASSERT_EQ(m3TrackMap, SharedTrackMap({ { origin1, shared1 }, { origin2, shared1 }, { origin3, shared2 } })) << dump(m3TrackMap);
    ASSERT_TRUE(m3->system()->staff(sharedStaff2)->show());
    ASSERT_EQ(score->staff(sharedStaff2)->key(m3->tick()), Key::D);
    ASSERT_EQ(score->staff(sharedStaff2)->key(m1->tick()), Key::D);
    ASSERT_TRUE(m1->isFirstInSystem());

    // [THEN] The second shared staff starts the system with Cl.3's clef and key signature
    expectKeySigAt(m1, shared2, Key::D);
    const ClefType cl3Clef = score->staff(track2staff(origin3))->clef(m3->tick());
    const Segment* headerClefSeg = m1->findSegment(SegmentType::HeaderClef, m1->tick());
    const EngravingItem* headerClef = headerClefSeg ? headerClefSeg->element(shared2) : nullptr;
    ASSERT_TRUE(headerClef && headerClef->isClef());
    EXPECT_EQ(toClef(headerClef)->clefType(), cl3Clef);

    // [THEN] They aren't restated at the change
    const Segment* m3KeySigSeg = m3->findSegment(SegmentType::KeySig, m3->tick());
    EXPECT_FALSE(m3KeySigSeg && m3KeySigSeg->enabled() && m3KeySigSeg->element(shared2));
    const Segment* m3ClefSeg = m3->prevMeasure()->findSegment(SegmentType::Clef, m3->tick());
    EXPECT_FALSE(m3ClefSeg && m3ClefSeg->element(shared2));

    delete score;
}

static void addSharingChange(MasterScore* score, Segment* seg, SharedPart* sharedPart, const SharedTrackMap& trackMap)
{
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add stave sharing change"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, seg, sharedPart, false);
        for (const auto& [originTrack, sharedTrack] : trackMap) {
            EditStaveSharing::setTrackMapping(tx, seg, sharedPart, originTrack, sharedTrack);
        }
    });
    score->doLayout();
}

static void toggleStaveSharing(MasterScore* score, bool enable)
{
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Toggle stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, enable);
    });
    score->doLayout();
}

static void expectGeneratedItemAt(const Measure* measure, SegmentType segType, const Fraction& tick, track_idx_t track)
{
    const Segment* seg = measure->findSegment(segType, tick);
    const EngravingItem* item = seg ? seg->element(track) : nullptr;
    ASSERT_TRUE(item) << "Nothing on track " << track << " at tick " << tick.toString().toStdString();
    EXPECT_TRUE(item->generated()) << item->typeName() << " on track " << track << " at tick " << tick.toString().toStdString();
    EXPECT_TRUE(seg->enabled()) << item->typeName() << " on track " << track << " at tick " << tick.toString().toStdString();
}

static void expectTimeSigAt(const Measure* measure, track_idx_t track, const Fraction& expectedSig)
{
    const Segment* seg = measure->findSegment(SegmentType::TimeSig, measure->tick());
    const EngravingItem* timeSig = seg ? seg->element(track) : nullptr;
    EXPECT_TRUE(timeSig && timeSig->isTimeSig()) << "No time signature on track " << track << " at tick "
                                                 << measure->tick().toString().toStdString();
    if (timeSig && timeSig->isTimeSig()) {
        EXPECT_EQ(toTimeSig(timeSig)->sig(), expectedSig) << "Track " << track << " at tick " << measure->tick().toString().toStdString();
        expectLaidOut(seg, timeSig);
    }
}

static void expectNoGeneratedClefKeyTimeSigsMidSystem(const Score* score, const std::vector<Staff*>& staves)
{
    // System headers and trailers (courtesies) are expected to be generated
    for (const Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        for (const Segment& seg : m->segments()) {
            if (!seg.isType(SegmentType::Clef | SegmentType::KeySig | SegmentType::TimeSig) || seg.trailer()
                || (seg.header() && m->isFirstInSystem())) {
                continue;
            }
            for (const Staff* staff : staves) {
                const EngravingItem* item = seg.element(staff2track(staff->idx()));
                EXPECT_FALSE(item && item->generated())
                    << "Generated " << seg.subTypeName() << " in measure " << m->measureNumber() + 1 << " on staff " << staff->idx();
            }
        }
    }
}

static void expectNoStaleHeaderKeySigs(const Score* score)
{
    for (const Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        if (m->isFirstInSystem()) {
            continue;
        }
        for (const Segment& seg : m->segments()) {
            if (!seg.isKeySigType() || !seg.header() || !seg.enabled()) {
                continue;
            }
            for (staff_idx_t staffIdx = 0; staffIdx < score->nstaves(); ++staffIdx) {
                const EngravingItem* item = seg.element(staff2track(staffIdx));
                EXPECT_FALSE(item && item->generated())
                    << "Header key signature in measure " << m->measureNumber() + 1 << " on staff " << staffIdx;
            }
        }
    }
}

static std::vector<Staff*> originStaves(const std::vector<Part*>& originParts)
{
    std::vector<Staff*> staves;
    for (const Part* part : originParts) {
        muse::join(staves, part->staves());
    }
    return staves;
}

TEST_F(Engraving_StaveSharingTests, testTimeSigsAtSharingChangeSwappingLocalTimeSig)
{
    // [GIVEN] Two flutes resting, Fl.2 in a local 3/4 from bar 2 against the global 4/4, and stave sharing enabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"localTimeSigSwap.mscx");
    ASSERT_TRUE(score);
    toggleStaveSharing(score, true);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);
    ASSERT_EQ(sharedPart->nstaves(), 2);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    Measure* m1 = score->crMeasure(0);
    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m1 && m2 && m3);

    // [THEN] The different time signatures keep the flutes on separate shared staves
    const SharedTrackMap& m1TrackMap = sharedPart->staveSharingStateAtTick(m1->tick()).sharedTrackMap();
    ASSERT_EQ(m1TrackMap, SharedTrackMap({ { origin1, shared1 }, { origin2, shared2 } })) << dump(m1TrackMap);

    // [WHEN] A stave sharing change at bar 3 swaps the flutes
    const SharedTrackMap userTrackMap = { { origin1, shared2 }, { origin2, shared1 } };
    addSharingChange(score, m3->first(SegmentType::ChordRest), sharedPart, userTrackMap);

    ASSERT_EQ(m1->system(), m3->system());
    ASSERT_FALSE(m3->isFirstInSystem());
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m3->tick());
    ASSERT_TRUE(state && state->isUserMapValid());
    const SharedTrackMap& m3TrackMap = sharedPart->staveSharingStateAtTick(m3->tick()).sharedTrackMap();
    ASSERT_EQ(m3TrackMap, userTrackMap) << dump(m3TrackMap);

    // [THEN] The staff Fl.2 moves onto shows 3/4 at bar 3, and the staff it leaves shows 4/4
    expectTimeSigAt(m3, shared1, Fraction(3, 4));
    expectTimeSigAt(m3, shared2, Fraction(4, 4));
    expectGeneratedItemAt(m3, SegmentType::TimeSig, m3->tick(), shared1);
    expectGeneratedItemAt(m3, SegmentType::TimeSig, m3->tick(), shared2);

    // [THEN] The shared staves are stretched like the flute they show
    EXPECT_EQ(sharedPart->staff(0)->timeStretch(m2->tick()), Fraction(1, 1));
    EXPECT_EQ(sharedPart->staff(1)->timeStretch(m2->tick()), Fraction(3, 4));
    EXPECT_EQ(sharedPart->staff(0)->timeStretch(m3->tick()), Fraction(3, 4));
    EXPECT_EQ(sharedPart->staff(1)->timeStretch(m3->tick()), Fraction(1, 1));

    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testTimeSigsAtSharingChangeSwappingLocalTimeSigAtSystemStart)
{
    // [GIVEN] Two flutes resting, Fl.2 in a local 3/4 from bar 2 against the global 4/4, a system break after bar 2,
    // and stave sharing enabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"localTimeSigSwap.mscx");
    ASSERT_TRUE(score);

    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m2 && m3);
    score->startCmd(muse::TranslatableString::untranslatable("Add system break"));
    m2->undoSetLineBreak(true);
    score->endCmd();
    toggleStaveSharing(score, true);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);
    ASSERT_EQ(sharedPart->nstaves(), 2);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    const SharedTrackMap& m2TrackMap = sharedPart->staveSharingStateAtTick(m2->tick()).sharedTrackMap();
    ASSERT_EQ(m2TrackMap, SharedTrackMap({ { origin1, shared1 }, { origin2, shared2 } })) << dump(m2TrackMap);

    // [WHEN] A stave sharing change at bar 3, the first bar of the second system, swaps the flutes
    const SharedTrackMap userTrackMap = { { origin1, shared2 }, { origin2, shared1 } };
    addSharingChange(score, m3->first(SegmentType::ChordRest), sharedPart, userTrackMap);

    ASSERT_TRUE(m3->isFirstInSystem());
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m3->tick());
    ASSERT_TRUE(state && state->isUserMapValid());
    const SharedTrackMap& m3TrackMap = sharedPart->staveSharingStateAtTick(m3->tick()).sharedTrackMap();
    ASSERT_EQ(m3TrackMap, userTrackMap) << dump(m3TrackMap);

    // [THEN] Bar 3's time signature segment shows 3/4 on the staff Fl.2 moves onto and 4/4 on the staff it leaves
    expectTimeSigAt(m3, shared1, Fraction(3, 4));
    expectTimeSigAt(m3, shared2, Fraction(4, 4));
    expectGeneratedItemAt(m3, SegmentType::TimeSig, m3->tick(), shared1);
    expectGeneratedItemAt(m3, SegmentType::TimeSig, m3->tick(), shared2);

    EXPECT_EQ(sharedPart->staff(0)->timeStretch(m3->tick()), Fraction(3, 4));
    EXPECT_EQ(sharedPart->staff(1)->timeStretch(m3->tick()), Fraction(1, 1));

    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

static void stretchBars1And2OntoFirstSystem(MasterScore* score)
{
    // Bars 1 & 2 on the first system, bars 3 & 4 on the second
    Measure* m1 = score->crMeasure(0);
    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    Measure* m4 = score->crMeasure(3);
    for (double stretch : { 3.0, 4.0, 5.0, 6.0, 8.0 }) {
        score->startCmd(muse::TranslatableString::untranslatable("Stretch bars 1 & 2"));
        m1->undoChangeProperty(Pid::USER_STRETCH, stretch);
        m2->undoChangeProperty(Pid::USER_STRETCH, stretch);
        score->endCmd();
        if (m3->isFirstInSystem() && m1->system() == m2->system() && m3->system() == m4->system()) {
            break;
        }
    }
    ASSERT_TRUE(m3->isFirstInSystem() && m1->system() == m2->system() && m3->system() == m4->system());
}

TEST_F(Engraving_StaveSharingTests, testNextSystemUnchangedAfterPartialRelayoutOfPreviousSystem)
{
    // [GIVEN] Three clarinets in unison sharing the first shared staff, bars 1 & 2 on the first system and bars 3 & 4 on the second
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"sharingChangeClarinets.mscx");
    ASSERT_TRUE(score);
    toggleStaveSharing(score, true);
    ASSERT_NO_FATAL_FAILURE(stretchBars1And2OntoFirstSystem(score));

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    Measure* m1 = score->crMeasure(0);
    Measure* m4 = score->crMeasure(3);
    const Segment* m4FirstSeg = m4->first(SegmentType::ChordRest);
    ASSERT_TRUE(m4FirstSeg && m4FirstSeg->element(shared1) && m4FirstSeg->element(shared1)->isChord());

    // [WHEN] Only bar 1 is relaid out, so layout stops after the first system
    score->doLayoutRange(m1->tick(), m1->tick());

    // [THEN] The second system's shared notation is unchanged
    m4FirstSeg = m4->first(SegmentType::ChordRest);
    ASSERT_TRUE(m4FirstSeg);
    const EngravingItem* m4Shared = m4FirstSeg->element(shared1);
    EXPECT_TRUE(m4Shared && m4Shared->isChord());
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testSystemStartKeyKeptAfterPartialRelayoutOfPreviousSystem)
{
    // [GIVEN] Three clarinets in unison in written D major, bars 1 & 2 on the first system and bars 3 & 4 on the second
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"sharingChangeClarinets.mscx");
    ASSERT_TRUE(score);
    toggleStaveSharing(score, true);
    ASSERT_NO_FATAL_FAILURE(stretchBars1And2OntoFirstSystem(score));

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());
    const Staff* sharedStaff2 = sharedPart->staff(1);
    Measure* m1 = score->crMeasure(0);
    Measure* m3 = score->crMeasure(2);
    Measure* m4 = score->crMeasure(3);

    // [GIVEN] A user change keeping all clarinets on the first shared staff at the start of the second system
    addSharingChange(score, m3->first(SegmentType::ChordRest), sharedPart,
                     { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared1 } });

    // [GIVEN] Cl.3 moved onto the second shared staff at bar 4, so that staff starts the second system in Cl.3's D major
    addSharingChange(score, m4->first(SegmentType::ChordRest), sharedPart,
                     { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared2 } });
    ASSERT_TRUE(m3->isFirstInSystem() && m3->system() == m4->system());
    ASSERT_TRUE(m4->system()->staff(sharedStaff2->idx())->show());
    ASSERT_EQ(sharedStaff2->key(m3->tick()), Key::D);
    expectKeySigAt(m3, shared2, Key::D);

    // [WHEN] Only bar 1 is relaid out, so layout stops after the first system
    score->doLayoutRange(m1->tick(), m1->tick());

    // [THEN] The second system still starts with Cl.3's key on the second shared staff
    ASSERT_TRUE(m3->isFirstInSystem());
    EXPECT_EQ(sharedStaff2->key(m3->tick()), Key::D);
    expectKeySigAt(m3, shared2, Key::D);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testNoCourtesyKeySigForStaffBroughtInOnNextSystem)
{
    // [GIVEN] Cl.1 and Cl.2 in B flat in unison, Cl.3 in A, in concert C, bars 1 & 2 on the first system and bars 3 & 4 on the second
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"sharingChangeTranspositions.mscx");
    ASSERT_TRUE(score);
    toggleStaveSharing(score, true);
    ASSERT_NO_FATAL_FAILURE(stretchBars1And2OntoFirstSystem(score));

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_EQ(sharedPart->nstaves(), 3);
    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());
    const track_idx_t shared3 = staff2track(sharedPart->staff(2)->idx());
    Measure* m1 = score->crMeasure(0);
    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    Measure* m4 = score->crMeasure(3);

    const SharedTrackMap& m1TrackMap = sharedPart->staveSharingStateAtTick(m1->tick()).sharedTrackMap();
    ASSERT_EQ(m1TrackMap, SharedTrackMap({ { origin1, shared1 }, { origin2, shared1 }, { origin3, shared2 } })) << dump(m1TrackMap);

    // [WHEN] Cl.3 moves off the second shared staff at the start of the second system, and Cl.2 moves onto it at bar 4
    addSharingChange(score, m3->first(SegmentType::ChordRest), sharedPart,
                     { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared3 } });
    addSharingChange(score, m4->first(SegmentType::ChordRest), sharedPart,
                     { { origin1, shared1 }, { origin2, shared2 }, { origin3, shared3 } });
    ASSERT_TRUE(m3->isFirstInSystem() && m3->system() == m4->system());

    auto expectNoCourtesyKeySig = [&]() {
        const Segment* courtesySeg = m2->findSegment(SegmentType::KeySigAnnounce, m3->tick());
        const EngravingItem* courtesy = courtesySeg && courtesySeg->enabled() ? courtesySeg->element(shared2) : nullptr;
        EXPECT_FALSE(courtesy) << "Courtesy key signature " << int(toKeySig(courtesy)->key());
    };

    // [THEN] The end of the first system has no courtesy key signature on the second shared staff for a change of player
    ASSERT_EQ(sharedPart->staff(1)->key(m3->tick()), Key::D);
    expectNoCourtesyKeySig();

    // [WHEN] Only the first system is relaid out, after the second system has set its start
    score->doLayoutRange(m1->tick(), m1->tick());

    // [THEN] There's still no courtesy key signature
    expectNoCourtesyKeySig();

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testKeyChangeBetweenSystemStartAndStaffBroughtIn)
{
    // [GIVEN] Three clarinets in unison in written D major, changing to written G major at bar 2 on every staff
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"sharingChangeClarinets.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->crMeasure(0);
    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    toggleStaveSharing(score, true);
    score->startCmd(muse::TranslatableString::untranslatable("Change key"));
    for (Staff* staff : score->staves()) {
        KeySigEvent key;
        key.setConcertKey(Key::F);
        EditKeySig::undoChangeKeySig(score->transactionManager()->currentOrDummyTransaction(), score, staff, m2->tick(), key);
    }
    score->endCmd();

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());
    ASSERT_EQ(score->staff(track2staff(origin3))->key(m1->tick()), Key::D);
    ASSERT_EQ(score->staff(track2staff(origin3))->key(m3->tick()), Key::G);

    // [WHEN] A stave sharing change at bar 3 moves Cl.3 onto the second shared staff
    addSharingChange(score, m3->first(SegmentType::ChordRest), sharedPart,
                     { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared2 } });
    ASSERT_EQ(m1->system(), m3->system());
    ASSERT_TRUE(m3->system()->staff(sharedPart->staff(1)->idx())->show());

    // [THEN] The second shared staff starts the system in bar 1's key, not the key Cl.3 has at bar 3
    EXPECT_EQ(score->staff(track2staff(shared2))->key(m1->tick()), Key::D);
    expectKeySigAt(m1, shared2, Key::D);

    // [THEN] It shows Cl.3's key at the change
    expectKeySigAt(m3, shared2, Key::G);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testKeySigsAtMidMeasureSharingChangeSwappingTranspositions)
{
    // [GIVEN] Cl.1 and Cl.2 in B flat in unison, Cl.3 in A, in concert C, in half notes, and stave sharing enabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"sharingChangeTranspositionsHalves.mscx");
    ASSERT_TRUE(score);
    toggleStaveSharing(score, true);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    Measure* m1 = score->crMeasure(0);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m1 && m3);

    const SharedTrackMap& m1TrackMap = sharedPart->staveSharingStateAtTick(m1->tick()).sharedTrackMap();
    ASSERT_EQ(m1TrackMap, SharedTrackMap({ { origin1, shared1 }, { origin2, shared1 }, { origin3, shared2 } })) << dump(m1TrackMap);

    // [WHEN] A stave sharing change on beat 3 of bar 3 swaps the players
    Segment* firstSeg = m3->first(SegmentType::ChordRest);
    Segment* midSeg = firstSeg ? firstSeg->next(SegmentType::ChordRest) : nullptr;
    ASSERT_TRUE(midSeg);
    const Fraction changeTick = midSeg->tick();
    ASSERT_EQ(changeTick, m3->tick() + Fraction(1, 2));

    const SharedTrackMap userTrackMap = { { origin1, shared2 }, { origin2, shared2 }, { origin3, shared1 } };
    addSharingChange(score, midSeg, sharedPart, userTrackMap);

    ASSERT_EQ(m1->system(), m3->system());
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(changeTick);
    ASSERT_TRUE(state && state->isUserMapValid());
    const SharedTrackMap& changeTrackMap = sharedPart->staveSharingStateAtTick(changeTick).sharedTrackMap();
    ASSERT_EQ(changeTrackMap, userTrackMap) << dump(changeTrackMap);
    ASSERT_EQ(sharedPart->staff(0)->key(changeTick), Key::E_B);
    ASSERT_EQ(sharedPart->staff(1)->key(changeTick), Key::D);

    // [THEN] Each shared staff shows the key signature of the players moved onto it in the middle of bar 3
    expectKeySigAt(m3, changeTick, shared1, Key::E_B);
    expectKeySigAt(m3, changeTick, shared2, Key::D);
    expectGeneratedItemAt(m3, SegmentType::KeySig, changeTick, shared1);
    expectGeneratedItemAt(m3, SegmentType::KeySig, changeTick, shared2);

    // [THEN] There is no key signature at the start of bar 3
    const Segment* m3StartKeySigSeg = m3->findSegment(SegmentType::KeySig, m3->tick());
    if (m3StartKeySigSeg && m3StartKeySigSeg->enabled()) {
        EXPECT_FALSE(m3StartKeySigSeg->element(shared1));
        EXPECT_FALSE(m3StartKeySigSeg->element(shared2));
    }

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testNoStaleClefAfterUndoingSharingChange)
{
    // [GIVEN] Three clarinets in unison, with Cl.2 in tenor clef, stave sharing enabled,
    // and a stave sharing change at bar 2 swapping the players on the two shared staves
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"sharingChangeClarinets.mscx");
    ASSERT_TRUE(score);
    toggleStaveSharing(score, true);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    Measure* m1 = score->crMeasure(0);
    Measure* m2 = score->crMeasure(1);
    ASSERT_TRUE(m1 && m2);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Change clef"), [&](Transaction& tx) {
        EditClef::undoChangeClef(tx, score, originParts.at(1)->staff(0), m1, ClefType::C4);
    });
    score->setLayoutAll();
    score->doLayout();

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    const SharedTrackMap userTrackMap = { { origin1, shared2 }, { origin2, shared1 }, { origin3, shared2 } };
    addSharingChange(score, m2->first(SegmentType::ChordRest), sharedPart, userTrackMap);

    ASSERT_EQ(m1->system(), m2->system());
    ASSERT_EQ(sharedPart->staveSharingStateAtTick(m2->tick()).sharedTrackMap(), userTrackMap);
    expectClefAt(m1, m2->tick(), shared1, ClefType::C4);
    expectClefAt(m1, m2->tick(), shared2, ClefType::G);
    expectGeneratedItemAt(m1, SegmentType::Clef, m2->tick(), shared1);
    expectGeneratedItemAt(m1, SegmentType::Clef, m2->tick(), shared2);

    // [WHEN] The change is undone
    score->undoRedo(true, nullptr);
    score->doLayout();

    ASSERT_FALSE(sharedPart->exactStaveSharingStateAtTick(m2->tick()));

    // [THEN] No generated clef, key or time signature remains on the shared staves mid-system
    expectNoGeneratedClefKeyTimeSigsMidSystem(score, sharedPart->staves());
    expectNoStaleHeaderKeySigs(score);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testNoStaleKeySigsAfterUndoingSharingChange)
{
    // [GIVEN] Cl.1 and Cl.2 in B flat in unison, Cl.3 in A, in concert C, stave sharing enabled,
    // and a stave sharing change at bar 3 swapping the players
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"sharingChangeTranspositions.mscx");
    ASSERT_TRUE(score);
    toggleStaveSharing(score, true);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    Measure* m1 = score->crMeasure(0);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m1 && m3);

    const SharedTrackMap userTrackMap = { { origin1, shared2 }, { origin2, shared2 }, { origin3, shared1 } };
    addSharingChange(score, m3->first(SegmentType::ChordRest), sharedPart, userTrackMap);

    ASSERT_EQ(m1->system(), m3->system());
    ASSERT_EQ(sharedPart->staveSharingStateAtTick(m3->tick()).sharedTrackMap(), userTrackMap);
    expectKeySigAt(m3, shared1, Key::E_B);
    expectKeySigAt(m3, shared2, Key::D);
    expectGeneratedItemAt(m3, SegmentType::KeySig, m3->tick(), shared1);
    expectGeneratedItemAt(m3, SegmentType::KeySig, m3->tick(), shared2);

    // [WHEN] The change is undone
    score->undoRedo(true, nullptr);
    score->doLayout();

    ASSERT_FALSE(sharedPart->exactStaveSharingStateAtTick(m3->tick()));

    // [THEN] No generated clef, key or time signature remains on the shared staves mid-system
    expectNoGeneratedClefKeyTimeSigsMidSystem(score, sharedPart->staves());
    expectNoStaleHeaderKeySigs(score);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testKeySigsAtSharingChangeAfterRemovingSystemBreak)
{
    // [GIVEN] Cl.1 and Cl.2 in B flat in unison, Cl.3 in A, in concert C, stave sharing enabled,
    // and a stave sharing change at bar 3 swapping the players
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"sharingChangeTranspositions.mscx");
    ASSERT_TRUE(score);
    toggleStaveSharing(score, true);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    Measure* m1 = score->crMeasure(0);
    Measure* m2 = score->crMeasure(1);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m1 && m2 && m3);

    const SharedTrackMap userTrackMap = { { origin1, shared2 }, { origin2, shared2 }, { origin3, shared1 } };
    addSharingChange(score, m3->first(SegmentType::ChordRest), sharedPart, userTrackMap);

    ASSERT_EQ(m1->system(), m3->system());
    expectKeySigAt(m3, shared1, Key::E_B);
    expectKeySigAt(m3, shared2, Key::D);

    // [WHEN] A system break is added after bar 2, so bar 3 starts a system
    score->startCmd(muse::TranslatableString::untranslatable("Add system break"));
    m2->undoSetLineBreak(true);
    score->endCmd();
    score->doLayout();

    ASSERT_TRUE(m3->isFirstInSystem());
    ASSERT_EQ(sharedPart->staveSharingStateAtTick(m3->tick()).sharedTrackMap(), userTrackMap);

    // [THEN] Bar 3's header shows the swapped players' key signatures
    expectKeySigAt(m3, shared1, Key::E_B);
    expectKeySigAt(m3, shared2, Key::D);

    // [WHEN] The system break is removed
    score->startCmd(muse::TranslatableString::untranslatable("Remove system break"));
    m2->undoSetLineBreak(false);
    score->endCmd();
    score->doLayout();

    ASSERT_EQ(m1->system(), m3->system());
    ASSERT_FALSE(m3->isFirstInSystem());
    ASSERT_EQ(sharedPart->staveSharingStateAtTick(m3->tick()).sharedTrackMap(), userTrackMap);

    // [THEN] No header key signature is left mid-system, and the origin staves have no key signature at bar 3
    expectNoStaleHeaderKeySigs(score);
    const Segment* keySigSeg = m3->findSegment(SegmentType::KeySig, m3->tick());
    ASSERT_TRUE(keySigSeg);
    for (const Staff* staff : originStaves(originParts)) {
        EXPECT_FALSE(keySigSeg->element(staff2track(staff->idx()))) << "Key signature at bar 3 on staff " << staff->idx();
    }

    // [THEN] The generated key signatures are back at bar 3
    expectKeySigAt(m3, shared1, Key::E_B);
    expectKeySigAt(m3, shared2, Key::D);
    expectGeneratedItemAt(m3, SegmentType::KeySig, m3->tick(), shared1);
    expectGeneratedItemAt(m3, SegmentType::KeySig, m3->tick(), shared2);

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testKeySigsAtSharingChangeAfterTogglingStaveSharing)
{
    // [GIVEN] Cl.1 and Cl.2 in B flat in unison, Cl.3 in A, in concert C, stave sharing enabled,
    // and a stave sharing change at bar 3 swapping the players
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"sharingChangeTranspositions.mscx");
    ASSERT_TRUE(score);
    toggleStaveSharing(score, true);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());

    Measure* m1 = score->crMeasure(0);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m1 && m3);

    const SharedTrackMap userTrackMap = { { origin1, shared2 }, { origin2, shared2 }, { origin3, shared1 } };
    addSharingChange(score, m3->first(SegmentType::ChordRest), sharedPart, userTrackMap);

    ASSERT_EQ(m1->system(), m3->system());
    expectKeySigAt(m3, shared1, Key::E_B);
    expectKeySigAt(m3, shared2, Key::D);

    // [WHEN] Stave sharing is turned off and on again
    toggleStaveSharing(score, false);
    toggleStaveSharing(score, true);

    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(m1->system(), m3->system());
    ASSERT_FALSE(m3->isFirstInSystem());
    ASSERT_EQ(sharedPart->staveSharingStateAtTick(m3->tick()).sharedTrackMap(), userTrackMap);

    // [THEN] Each shared staff has a single generated key signature at bar 3 with the swapped players' key
    size_t keySigSegsAtM3 = 0;
    for (const Segment& seg : m3->segments()) {
        if (seg.isKeySigType() && seg.tick() == m3->tick()) {
            ++keySigSegsAtM3;
        }
    }
    EXPECT_EQ(keySigSegsAtM3, 1);
    expectKeySigAt(m3, shared1, Key::E_B);
    expectKeySigAt(m3, shared2, Key::D);
    expectGeneratedItemAt(m3, SegmentType::KeySig, m3->tick(), shared1);
    expectGeneratedItemAt(m3, SegmentType::KeySig, m3->tick(), shared2);

    // [THEN] No generated items are on the origin staves mid-system, and no header key signature is left mid-system
    expectNoGeneratedClefKeyTimeSigsMidSystem(score, originStaves(originParts));
    expectNoStaleHeaderKeySigs(score);

    delete score;
}

static void setTrackMappingStave(MasterScore* score, Segment* seg, SharedPart* sharedPart, track_idx_t originTrack,
                                 staff_idx_t sharedStaffIdx)
{
    // Like StaveSharingChangePopupModel::setTrackMappingStave: keep the voice, change the staff, in its own command
    const SharedTrackMap& trackMap = sharedPart->staveSharingStateAtTick(seg->tick()).sharedTrackMap();
    const track_idx_t currentSharedTrack = trackMap.at(originTrack);
    const track_idx_t newSharedTrack = staff2track(sharedPart->staff(sharedStaffIdx)->idx(), track2voice(currentSharedTrack));

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Change stave sharing mapping"),
                                             [&](Transaction& tx) {
        EditStaveSharing::setTrackMapping(tx, seg, sharedPart, originTrack, newSharedTrack);
    });
    score->doLayout();
}

TEST_F(Engraving_StaveSharingTests, testRedoSharingChangeMappingEdits)
{
    // PR #35482 comment 7127781349: redoing a stave sharing change with mapping edits may crash

    // [GIVEN] Three clarinets, with Cl.2 in tenor clef, and stave sharing enabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"sharing-change-clefs.mscx");
    ASSERT_TRUE(score);
    toggleStaveSharing(score, true);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);
    ASSERT_GE(sharedPart->nstaves(), 3);

    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());

    Measure* m2 = score->crMeasure(1);
    ASSERT_TRUE(m2);
    Segment* seg = m2->first(SegmentType::ChordRest);
    ASSERT_TRUE(seg);

    // [WHEN] A stave sharing change is added at bar 2
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add stave sharing change"), [&](Transaction& tx) {
        EditStaveSharing::addStaveSharingChange(tx, seg, sharedPart, false);
    });
    score->doLayout();
    ASSERT_TRUE(sharedPart->exactStaveSharingStateAtTick(m2->tick()));
    const SharedTrackMap trackMapAfterAdd = sharedPart->staveSharingStateAtTick(m2->tick()).sharedTrackMap();

    // [WHEN] Cl.2 is put on staff 3, then Cl.3 on staff 2, each as a separate command
    setTrackMappingStave(score, seg, sharedPart, origin2, 2);
    setTrackMappingStave(score, seg, sharedPart, origin3, 1);

    const SharedTrackMap trackMapAfterEdits = sharedPart->staveSharingStateAtTick(m2->tick()).sharedTrackMap();
    EXPECT_EQ(track2staff(trackMapAfterEdits.at(origin2)), sharedPart->staff(2)->idx()) << dump(trackMapAfterEdits);
    EXPECT_EQ(track2staff(trackMapAfterEdits.at(origin3)), sharedPart->staff(1)->idx()) << dump(trackMapAfterEdits);
    EXPECT_TRUE(score->sanityCheck());

    // [WHEN] Both mapping edits are undone
    score->undoRedo(true, nullptr);
    score->doLayout();
    score->undoRedo(true, nullptr);
    score->doLayout();

    // [THEN] The track map is back to how it was after adding the change
    ASSERT_TRUE(sharedPart->exactStaveSharingStateAtTick(m2->tick()));
    EXPECT_EQ(sharedPart->staveSharingStateAtTick(m2->tick()).sharedTrackMap(), trackMapAfterAdd)
        << dump(sharedPart->staveSharingStateAtTick(m2->tick()).sharedTrackMap());
    EXPECT_TRUE(score->sanityCheck());

    // [WHEN] Both mapping edits are redone
    score->undoRedo(false, nullptr);
    score->doLayout();
    score->undoRedo(false, nullptr);
    score->doLayout();

    // [THEN] The edited track map is restored, and the score is not corrupt
    ASSERT_TRUE(sharedPart->exactStaveSharingStateAtTick(m2->tick()));
    EXPECT_EQ(sharedPart->staveSharingStateAtTick(m2->tick()).sharedTrackMap(), trackMapAfterEdits)
        << dump(sharedPart->staveSharingStateAtTick(m2->tick()).sharedTrackMap());
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_StaveSharingTests, testKeySigsAtMidMeasureSharingChange)
{
    // [GIVEN] Two B flat clarinets, Cl.1 in concert C and Cl.2 in concert A, with stave sharing enabled
    // and a stave sharing change half way through bar 3 swapping the players
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"missingMidMeasureSigs.mscx");
    ASSERT_TRUE(score);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 2);

    const Fraction changeTick(5, 2);
    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared2 = staff2track(sharedPart->staff(1)->idx());
    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(changeTick);
    ASSERT_TRUE(state && state->userTrackMap());
    ASSERT_EQ(*state->userTrackMap(), SharedTrackMap({ { origin1, shared2 }, { origin2, shared1 } }));
    EXPECT_EQ(sharedPart->staveSharingStateAtTick(changeTick).sharedTrackMap(),
              SharedTrackMap({ { origin1, shared2 }, { origin2, shared1 } }));

    Measure* m3 = score->tick2measure(changeTick);
    ASSERT_TRUE(m3);
    ASSERT_NE(m3->tick(), changeTick);

    // [THEN] Each shared staff has a key signature at the change with the swapped players' written key
    expectKeySigAt(m3, changeTick, shared1, Key::B);
    expectKeySigAt(m3, changeTick, shared2, Key::D);

    // [THEN] The key signature segment takes up space
    const Segment* keySigSeg = m3->findSegment(SegmentType::KeySig, changeTick);
    ASSERT_TRUE(keySigSeg);
    EXPECT_GT(keySigSeg->width(), 0.0);

    delete score;
}

struct NonUnisonFlutes {
    Measure* m1 = nullptr;
    Measure* m2 = nullptr;
    Measure* m3 = nullptr;
    track_idx_t shared1 = muse::nidx;
    track_idx_t shared1Voice2 = muse::nidx;
    Fraction fl3FirstNoteTick;
};

static NonUnisonFlutes setUpNonUnisonFlutes(MasterScore* score)
{
    // firstNoteLabelAfterStaleRestate.mscx: Flutes 1 and 2 in unison from bar 1, Flute 3 resting until beat 3 of bar 3,
    // and a system break after bar 2. Flutes 1 and 2 share voice 1 of the first shared stave, and Flute 3 takes voice 2
    toggleStaveSharing(score, true);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    if (!checkSharedPartExist(sharedPart, originParts) || originParts.size() != 3) {
        return {};
    }

    NonUnisonFlutes fl;
    fl.m1 = score->crMeasure(0);
    fl.m2 = score->crMeasure(1);
    fl.m3 = score->crMeasure(2);
    fl.shared1 = staff2track(sharedPart->staff(0)->idx());
    fl.shared1Voice2 = staff2track(sharedPart->staff(0)->idx(), 1);
    if (!fl.m1 || !fl.m2 || !fl.m3) {
        return {};
    }

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    setUserTrackMap(score, sharedPart, fl.m1, { { origin1, fl.shared1 }, { origin2, fl.shared1 }, { origin3, fl.shared1Voice2 } });

    fl.fl3FirstNoteTick = fl.m3->tick() + Fraction(2, 4);
    return fl;
}

static void removeSystemBreakAfter(MasterScore* score, Measure* m)
{
    score->startCmd(muse::TranslatableString::untranslatable("Remove system break"));
    m->undoSetLineBreak(false);
    // Only endCmd's partial relayout: a further full layout would rebuild the labels and hide a lost label
    score->endCmd();
}

TEST_F(Engraving_StaveSharingTests, testFirstNoteLabelKeptWhenRestateBecomesStale)
{
    // [GIVEN] Flutes 1 and 2 in unison from bar 1, with Flute 3 resting until beat 3 of bar 3,
    // non-unison labels placed on the first note, and a system break after bar 2
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"firstNoteLabelAfterStaleRestate.mscx");
    ASSERT_TRUE(score);
    ASSERT_TRUE(score->style().styleB(Sid::placeNonUnisonLabelOnFirstNote));
    const NonUnisonFlutes fl = setUpNonUnisonFlutes(score);
    ASSERT_TRUE(fl.m3);
    Measure* m1 = fl.m1;
    Measure* m2 = fl.m2;
    Measure* m3 = fl.m3;
    const track_idx_t shared1 = fl.shared1;
    const track_idx_t shared1Voice2 = fl.shared1Voice2;
    const Fraction fl3FirstNoteTick = fl.fl3FirstNoteTick;
    ASSERT_TRUE(m3->isFirstInSystem());

    // [THEN] Bar 3 restates the unison, and Flute 3's first note gets a restated non-unison label
    ASSERT_EQ(staveSharingLabelTexts(m3, shared1).size(), 1);
    const std::vector<String> restatedTexts = staveSharingLabelTexts(m3, fl3FirstNoteTick, shared1Voice2);
    ASSERT_EQ(restatedTexts.size(), 1);
    const String restatedText = restatedTexts.front();
    ASSERT_TRUE(restatedText.startsWith(u'(') && restatedText.endsWith(u')')) << restatedText.toStdString();

    // [WHEN] The system break is removed, so bar 3 is mid-system
    removeSystemBreakAfter(score, m2);

    ASSERT_EQ(m1->system(), m3->system());

    // [THEN] The unison is no longer restated at bar 3
    EXPECT_TRUE(staveSharingLabelTexts(m3, shared1).empty());

    // [THEN] Flute 3's first note since the unison started in bar 1 keeps its label, without brackets
    const String plainText = restatedText.mid(1, restatedText.size() - 2);
    EXPECT_EQ(staveSharingLabelTexts(m3, fl3FirstNoteTick, shared1Voice2), (std::vector<String> { plainText }));

    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testNonUnisonLabelOnRestRemovedWhenRestateBecomesStale)
{
    // [GIVEN] The flutes, with non-unison labels at the unison tick, and bar 3 starting a system
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"firstNoteLabelAfterStaleRestate.mscx");
    ASSERT_TRUE(score);
    score->style().set(Sid::placeNonUnisonLabelOnFirstNote, false);
    const NonUnisonFlutes fl = setUpNonUnisonFlutes(score);
    ASSERT_TRUE(fl.m3);
    ASSERT_TRUE(fl.m3->isFirstInSystem());

    // [THEN] Flute 3's rest at bar 3 has a restated non-unison label, and its first note has none
    const std::vector<String> restatedTexts = staveSharingLabelTexts(fl.m3, fl.shared1Voice2);
    ASSERT_EQ(restatedTexts.size(), 1);
    EXPECT_TRUE(restatedTexts.front().startsWith(u'(')) << restatedTexts.front().toStdString();
    EXPECT_TRUE(staveSharingLabelTexts(fl.m3, fl.fl3FirstNoteTick, fl.shared1Voice2).empty());

    // [WHEN] The system break is removed, so bar 3 is mid-system
    removeSystemBreakAfter(score, fl.m2);
    ASSERT_EQ(fl.m1->system(), fl.m3->system());

    // [THEN] Neither the unison nor Flute 3's voice is labelled in bar 3
    EXPECT_TRUE(staveSharingLabelTexts(fl.m3, fl.shared1).empty());
    EXPECT_TRUE(staveSharingLabelTexts(fl.m3, fl.shared1Voice2).empty());
    EXPECT_TRUE(staveSharingLabelTexts(fl.m3, fl.fl3FirstNoteTick, fl.shared1Voice2).empty());

    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testFirstNoteLabelInLaterSystem)
{
    // [GIVEN] The flutes, with non-unison labels on the first note and no unison restates,
    // so the only unison label is in bar 1 and Flute 3's first note is on the next system
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"firstNoteLabelAfterStaleRestate.mscx");
    ASSERT_TRUE(score);
    score->style().set(Sid::unisonLabelRestateOnNewSystem, AutoOnOff::OFF);
    const NonUnisonFlutes fl = setUpNonUnisonFlutes(score);
    ASSERT_TRUE(fl.m3);
    ASSERT_NE(fl.m1->system(), fl.m3->system());

    // [THEN] Bar 3 has no unison label, and Flute 3's first note is labelled, without brackets
    EXPECT_TRUE(staveSharingLabelTexts(fl.m3, fl.shared1).empty());
    const std::vector<StaveSharingLabel*> labels = staveSharingLabels(fl.m3, fl.fl3FirstNoteTick, fl.shared1Voice2);
    ASSERT_EQ(labels.size(), 1);
    EXPECT_TRUE(labels.front()->isNonUnison());
    EXPECT_FALSE(labels.front()->xmlText().startsWith(u'(')) << labels.front()->xmlText().toStdString();

    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testNonUnisonLabelsRemovedWhenStyleTurnedOff)
{
    // [GIVEN] The flutes, with a non-unison label on Flute 3's first note
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"firstNoteLabelAfterStaleRestate.mscx");
    ASSERT_TRUE(score);
    const NonUnisonFlutes fl = setUpNonUnisonFlutes(score);
    ASSERT_TRUE(fl.m3);
    ASSERT_EQ(staveSharingLabels(fl.m3, fl.fl3FirstNoteTick, fl.shared1Voice2).size(), 1);

    // [WHEN] Non-unison labels are turned off
    score->style().set(Sid::makeNonUnisonLabel, false);
    score->doLayout();

    // [THEN] No non-unison labels are left, and the unison labels stay
    for (const Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        for (const Segment* seg = m->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
            for (const EngravingItem* item : seg->annotations()) {
                EXPECT_FALSE(item->isStaveSharingLabel() && toStaveSharingLabel(item)->isNonUnison())
                    << "Non-unison label at tick " << seg->tick().toString().toStdString();
            }
        }
    }
    EXPECT_EQ(staveSharingLabelTexts(fl.m1, fl.shared1).size(), 1);

    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testNonUnisonLabelFlagSavedAndRead)
{
    // [GIVEN] The flutes, with a non-unison label on Flute 3's first note
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"firstNoteLabelAfterStaleRestate.mscx");
    ASSERT_TRUE(score);
    const NonUnisonFlutes fl = setUpNonUnisonFlutes(score);
    ASSERT_TRUE(fl.m3);
    const std::vector<StaveSharingLabel*> labels = staveSharingLabels(fl.m3, fl.fl3FirstNoteTick, fl.shared1Voice2);
    ASSERT_EQ(labels.size(), 1);
    ASSERT_TRUE(labels.front()->isNonUnison());

    // [WHEN] The non-unison label and a unison label are written and read back
    const std::vector<StaveSharingLabel*> unisonLabels = staveSharingLabels(fl.m1, fl.m1->tick(), fl.shared1);
    ASSERT_EQ(unisonLabels.size(), 1);
    ASSERT_FALSE(unisonLabels.front()->isNonUnison());

    EngravingItem* readNonUnison = ScoreRW::writeReadElement(labels.front());
    EngravingItem* readUnison = ScoreRW::writeReadElement(unisonLabels.front());

    // [THEN] Each keeps whether it is a non-unison label
    ASSERT_TRUE(readNonUnison && readNonUnison->isStaveSharingLabel());
    ASSERT_TRUE(readUnison && readUnison->isStaveSharingLabel());
    EXPECT_TRUE(toStaveSharingLabel(readNonUnison)->isNonUnison());
    EXPECT_FALSE(toStaveSharingLabel(readUnison)->isNonUnison());

    delete readNonUnison;
    delete readUnison;
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testNoFirstNoteLabelAfterUnisonEnds)
{
    // [GIVEN] Flutes 1 and 2 in unison in bar 1, then playing different notes, with Flute 3 resting until beat 3 of bar 3,
    // and non-unison labels placed on the first note
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"nonUnisonLabelAfterUnisonEnds.mscx");
    ASSERT_TRUE(score);
    ASSERT_TRUE(score->style().styleB(Sid::placeNonUnisonLabelOnFirstNote));
    toggleStaveSharing(score, true);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 3);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared1Voice2 = staff2track(sharedPart->staff(0)->idx(), 1);

    Measure* m1 = score->crMeasure(0);
    Measure* m3 = score->crMeasure(2);
    ASSERT_TRUE(m1 && m3);

    // [WHEN] Flutes 1 and 2 share voice 1 of the first shared stave, and Flute 3 takes voice 2
    setUserTrackMap(score, sharedPart, m1, { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared1Voice2 } });

    std::optional<StaveSharingState> state = sharedPart->exactStaveSharingStateAtTick(m1->tick());
    ASSERT_TRUE(state && state->userTrackMap() && state->isUserMapValid());
    const Chord* splitChord = chordInMeasure(score->crMeasure(1), shared1);
    ASSERT_TRUE(splitChord);
    ASSERT_EQ(splitChord->notes().size(), 2);

    // [THEN] The unison in bar 1 is labelled, but Flute 3's first note comes after it ended, so has no label
    EXPECT_EQ(staveSharingLabelTexts(m1, shared1).size(), 1);
    EXPECT_TRUE(staveSharingLabelTexts(m3, m3->tick() + Fraction(2, 4), shared1Voice2).empty());

    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_StaveSharingTests, testUnisonChordGetsNoNonUnisonLabel)
{
    // [GIVEN] Flutes 1 and 2 playing the same two-note chords, and flutes 3 and 4 the same single notes
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"nonUnisonLabelUnisonChordsInBothVoices.mscx");
    ASSERT_TRUE(score);
    toggleStaveSharing(score, true);

    SharedPart* sharedPart = nullptr;
    std::vector<Part*> originParts;
    collectSharedAndOriginParts(score, &sharedPart, originParts);
    ASSERT_TRUE(checkSharedPartExist(sharedPart, originParts));
    ASSERT_EQ(originParts.size(), 4);

    const track_idx_t origin1 = staff2track(originParts.at(0)->staff(0)->idx());
    const track_idx_t origin2 = staff2track(originParts.at(1)->staff(0)->idx());
    const track_idx_t origin3 = staff2track(originParts.at(2)->staff(0)->idx());
    const track_idx_t origin4 = staff2track(originParts.at(3)->staff(0)->idx());
    const track_idx_t shared1 = staff2track(sharedPart->staff(0)->idx());
    const track_idx_t shared1Voice2 = staff2track(sharedPart->staff(0)->idx(), 1);

    Measure* m1 = score->crMeasure(0);
    ASSERT_TRUE(m1);

    // [WHEN] Flutes 1 and 2 share voice 1 of the first shared stave, and flutes 3 and 4 share voice 2
    setUserTrackMap(score, sharedPart, m1, { { origin1, shared1 }, { origin2, shared1 }, { origin3, shared1Voice2 },
                        { origin4, shared1Voice2 } });
    const Chord* chord = chordInMeasure(m1, shared1);
    ASSERT_TRUE(chord);
    ASSERT_EQ(chord->notes().size(), 2);

    // [THEN] Each voice has only its own unison label, even though the other voice is a labelled unison
    for (track_idx_t track : { shared1, shared1Voice2 }) {
        const std::vector<StaveSharingLabel*> labels = staveSharingLabels(m1, m1->tick(), track);
        ASSERT_EQ(labels.size(), 1) << "track " << track;
        EXPECT_FALSE(labels.front()->isNonUnison()) << "track " << track;
    }

    EXPECT_TRUE(score->sanityCheck());
    delete score;
}
