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

#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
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

static const String STAVE_SHARING_DIR(u"stavesharing_data/");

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
        } else {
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

TEST_F(Engraving_StaveSharingTests, testCreateSharedPart)
{
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable stave sharing"), [&](Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score, true);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"staveSharing", STAVE_SHARING_DIR + u"staveSharing_00_ref.mscx"));

    delete score;

    score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00_ref.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_01.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_02.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_03.mscx");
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

TEST_F(Engraving_StaveSharingTests, testTimeShiftMovesSharedTupletsOnce)
{
    // [GIVEN] Two flutes, the second with an eighth triplet on beat 2, and stave sharing enabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_05.mscx");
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
    score->transactionManager()->transaction(muse::TranslatableString("staveSharingTest", "Remove time"), [&](Transaction&) {
        score->cmdTimeDelete();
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_15.mscx");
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

static std::vector<String> staveSharingLabelTexts(const Measure* m, track_idx_t track)
{
    const Segment* seg = m ? m->first(SegmentType::ChordRest) : nullptr;
    std::vector<String> texts;
    if (seg) {
        for (const EngravingItem* item : seg->annotations()) {
            if (item->isStaveSharingLabel() && item->track() == track) {
                texts.push_back(toStaveSharingLabel(item)->xmlText());
            }
        }
    }
    return texts;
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_21.mscx");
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

TEST_F(Engraving_StaveSharingTests, testSharedNestedTupletAddedOnce)
{
    // [GIVEN] Two flutes, each with an eighth triplet nested in a quarter triplet on beat 2, and stave sharing enabled
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_20.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_06.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_06.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_07.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_07.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_15.mscx");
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
    score->startCmd(muse::TranslatableString::untranslatable("Insert measure"));
    score->insertMeasure(score->crMeasure(1));
    score->endCmd();

    // [THEN] The changes should move with their measures
    EXPECT_EQ(m3->tick(), Fraction(3, 1));
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), std::vector<Fraction>({ Fraction(3, 1), Fraction(4, 1) }));

    // [WHEN] The insertion is undone
    score->undoRedo(true, nullptr);

    // [THEN] The change should be back at the start of measure 3
    EXPECT_EQ(userModifiedStaveSharingTicks(score, sharedPart), originalTicks);

    // [WHEN] A measure is inserted after measure 4
    score->startCmd(muse::TranslatableString::untranslatable("Insert measure"));
    score->insertMeasure(score->crMeasure(4));
    score->endCmd();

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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_08.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_16.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_17.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_15.mscx");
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

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Remove time"), [&](Transaction&) {
        score->cmdTimeDelete();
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_18.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00.mscx");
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
    MasterScore* score = ScoreRW::readScore(STAVE_SHARING_DIR + u"staveSharing_00.mscx");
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
