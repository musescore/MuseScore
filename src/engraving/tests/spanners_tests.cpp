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

#include "engraving/dom/hairpin.h"
#include "engraving/dom/linkedobjects.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/glissando.h"
#include "engraving/dom/layoutbreak.h"
#include "engraving/dom/line.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/system.h"
#include "engraving/editing/editexcerpt.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t SPANNERS_DATA_DIR("spanners_data/");

class Engraving_SpannersTests : public ::testing::Test
{
public:
    void linkedHairpinRangeRoundTrip(bool existingIds);
};

//---------------------------------------------------------
//   Adds glissandi in several contexts.
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners01)
{
    EditData dropData(0);
    Glissando* gliss;

    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "glissando01.mscx");
    ASSERT_TRUE(score);

    // SIMPLE CASE: GLISSANDO FROM A NOTE TO THE FOLLOWING
    // go to top note of first chord
    Measure* msr   = score->firstMeasure();
    ASSERT_TRUE(msr);
    Segment* seg   = msr->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(seg);
    Chord* chord = toChord(seg->element(0));
    ASSERT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    Note* note  = chord->upNote();
    ASSERT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());   // create a new element each time, as drop() will eventually delete it
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(score->transactionManager()->currentOrDummyTransaction(), dropData);

    // GLISSANDO FROM TOP STAFF TO BOTTOM STAFF
    // go to top note of first chord of next measure
    msr   = msr->nextMeasure();
    ASSERT_TRUE(msr);
    seg   = msr->first();
    ASSERT_TRUE(seg);
    chord = toChord(seg->element(0));     // voice 0 of staff 0
    ASSERT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    note  = chord->upNote();
    ASSERT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(score->transactionManager()->currentOrDummyTransaction(), dropData);

    // GLISSANDO FROM BOTTOM STAFF TO TOP STAFF
    // go to bottom note of first chord of next measure
    msr   = msr->nextMeasure();
    ASSERT_TRUE(msr);
    seg   = msr->first();
    ASSERT_TRUE(seg);
    chord = toChord(seg->element(4));     // voice 0 of staff 1
    ASSERT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    note  = chord->upNote();
    ASSERT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(score->transactionManager()->currentOrDummyTransaction(), dropData);

    // GLISSANDO OVER INTERVENING NOTES IN ANOTHER VOICE
    // go to top note of first chord of next measure
    msr   = msr->nextMeasure();
    ASSERT_TRUE(msr);
    seg   = msr->first();
    ASSERT_TRUE(seg);
    chord = toChord(seg->element(0));     // voice 0 of staff 0
    ASSERT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    note  = chord->upNote();
    ASSERT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(score->transactionManager()->currentOrDummyTransaction(), dropData);

    // GLISSANDO OVER INTERVENING NOTES IN ANOTHER STAFF
    // go to top note of first chord of next measure
    ASSERT_TRUE(msr->nextMeasure());
    msr   = msr->nextMeasure()->nextMeasure();
    ASSERT_TRUE(msr);
    seg   = msr->first();
    ASSERT_TRUE(seg);
    chord = toChord(seg->element(0));     // voice 0 of staff 0
    ASSERT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    note  = chord->upNote();
    ASSERT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(score->transactionManager()->currentOrDummyTransaction(), dropData);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "glissando01.mscx", SPANNERS_DATA_DIR + "glissando01-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
//   Check loading of score with a glissando from a lower to a higher staff:
//    A score with:
//          grand staff,
//          glissando from a bass staff note to a treble staff note
//    is loaded and laid out and saved: should be round-trip safe.
//---------------------------------------------------------
TEST_F(Engraving_SpannersTests, spanners02)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "glissando-crossstaff01.mscx");
    ASSERT_TRUE(score);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "glissando-crossstaff01.mscx", SPANNERS_DATA_DIR + "glissando-crossstaff01-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
//   Loads a score with before- and after-grace notes and adds several glissandi from/to them.
//---------------------------------------------------------
TEST_F(Engraving_SpannersTests, spanners03)
{
    EditData dropData(0);
    Glissando* gliss;

    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "glissando-graces01.mscx");
    ASSERT_TRUE(score);

    // GLISSANDO FROM MAIN NOTE TO AFTER-GRACE
    // go to top note of first chord
    Measure* msr   = score->firstMeasure();
    ASSERT_TRUE(msr);
    Segment* seg   = msr->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(seg);
    Chord* chord = toChord(seg->element(0));
    ASSERT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    Note* note  = chord->upNote();
    ASSERT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());   // create a new element each time, as drop() will eventually delete it
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(score->transactionManager()->currentOrDummyTransaction(), dropData);

    // GLISSANDO FROM AFTER-GRACE TO BEFORE-GRACE OF NEXT CHORD
    // go to last after-grace of chord and drop a glissando on it
    Chord* grace = chord->graceNotesAfter().back();
    ASSERT_TRUE(grace);
    EXPECT_EQ(grace->type(), ElementType::CHORD);
    note              = grace->upNote();
    ASSERT_TRUE(note);
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(score->transactionManager()->currentOrDummyTransaction(), dropData);

    // GLISSANDO FROM MAIN NOTE TO BEFORE-GRACE OF NEXT CHORD
    // go to next chord
    seg               = seg->nextCR(0);
    ASSERT_TRUE(seg);
    chord             = toChord(seg->element(0));
    ASSERT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    note              = chord->upNote();
    ASSERT_TRUE(note);
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(score->transactionManager()->currentOrDummyTransaction(), dropData);

    // GLISSANDO FROM BEFORE-GRACE TO MAIN NOTE
    // go to next chord
    seg               = seg->nextCR(0);
    ASSERT_TRUE(seg);
    chord             = toChord(seg->element(0));
    ASSERT_TRUE(chord);
    ASSERT_TRUE(chord->isChord());
    // go to its last before-grace note
    grace             = chord->graceNotesBefore().back();
    ASSERT_TRUE(grace);
    EXPECT_TRUE(grace->isChord());
    note              = grace->upNote();
    ASSERT_TRUE(note);
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(score->transactionManager()->currentOrDummyTransaction(), dropData);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "glissando-graces01.mscx", SPANNERS_DATA_DIR + "glissando-graces01-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
//   Linking a staff to an existing staff containing a glissando
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners04)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "glissando-cloning01.mscx");
    ASSERT_TRUE(score);

    // add a linked staff to the existing staff
    // (copied and adapted from void MuseScore::editInstrList() in mscore/instrdialog.cpp)
    Staff* oldStaff   = score->staff(0);
    Staff* newStaff   = Factory::createStaff(oldStaff->part());
    newStaff->setPart(oldStaff->part());
    newStaff->initFromStaffType(oldStaff->staffType(Fraction(0, 1)));
    newStaff->setDefaultClefType(ClefTypeList(ClefType::G));

    KeySigEvent ke;
    ke.setConcertKey(Key::C);
    newStaff->setKey(Fraction(0, 1), ke);

    score->undoInsertStaff(newStaff, 1, false);
    Excerpt::cloneStaff(oldStaff, newStaff);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "glissando-cloning01.mscx", SPANNERS_DATA_DIR + "glissando-cloning01-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners05
///   Creating part from an existing staff containing a glissando
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, DISABLED_spanners05)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "glissando-cloning02.mscx");
    ASSERT_TRUE(score);

    // create parts
    // (copied and adapted from void TestParts::createParts() in mtest/libmscore/parts/tst_parts.cpp)
    std::vector<Part*> parts;
    parts.push_back(score->parts().at(0));

    Excerpt* ex = new Excerpt(score);
    score->initAndAddExcerpt(ex, false);
    ex->setName(parts.front()->longName());
    ex->setParts(parts);

//      nscore->setName(parts.front()->partName());

    score->Score::undo(new AddExcerpt(ex));

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "glissando-cloning02.mscx", SPANNERS_DATA_DIR + "glissando-cloning02-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners06
///   Drop a glissando on a staff with a linked staff
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners06)
{
    EditData dropData(0);
    Glissando* gliss;

    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "glissando-cloning03.mscx");
    ASSERT_TRUE(score);

    // DROP A GLISSANDO ON FIRST NOTE
    Measure* msr   = score->firstMeasure();
    ASSERT_TRUE(msr);
    Segment* seg   = msr->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(seg);
    Chord* chord = toChord(seg->element(0));
    ASSERT_TRUE(chord);
    ASSERT_TRUE(chord->isChord());
    Note* note  = chord->upNote();
    ASSERT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(score->transactionManager()->currentOrDummyTransaction(), dropData);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "glissando-cloning03.mscx", SPANNERS_DATA_DIR + "glissando-cloning03-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners07
///   Drop a glissando on a staff with an excerpt
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners07)
{
    EditData dropData(0);
    Glissando* gliss;

    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "glissando-cloning04.mscx");
    ASSERT_TRUE(score);

    // DROP A GLISSANDO ON FIRST NOTE
    Measure* msr   = score->firstMeasure();
    ASSERT_TRUE(msr);
    Segment* seg   = msr->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(seg);
    Chord* chord = toChord(seg->element(0));
    ASSERT_TRUE(chord);
    ASSERT_TRUE(chord->isChord());
    Note* note  = chord->upNote();
    ASSERT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(score->transactionManager()->currentOrDummyTransaction(), dropData);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "glissando-cloning04.mscx", SPANNERS_DATA_DIR + "glissando-cloning04-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners09
///   Remove a measure containing the end point of a LyricsLine and undo
//
//  +---spanner---+
//         +---remove----+
//
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners09)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "lyricsline02.mscx");
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "lyricsline02-before.mscx"));

    // DELETE SECOND MEASURE AND VERIFY
    Measure* msr   = score->firstMeasure();
    ASSERT_TRUE(msr);
    msr = msr->nextMeasure();
    ASSERT_TRUE(msr);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving spanners tests"), [&](Transaction& tx) {
        score->select(msr);
        score->cmdTimeDelete(tx);
    });
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "lyricsline02.mscx", SPANNERS_DATA_DIR + "lyricsline02-ref.mscx"));

    // UNDO AND VERIFY
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();   // measure needs to be renumbered
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "lyricsline02.mscx", "lyricsline02-before.mscx", /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
///  spanners10
///   Remove a measure containing the start point of a LyricsLine and undo
//
//         +---spanner---+
//  +---remove----+
//
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners10)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "lyricsline03.mscx");
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "lyricsline03-before.mscx"));

    // DELETE SECOND MEASURE AND VERIFY
    Measure* msr   = score->firstMeasure();
    ASSERT_TRUE(msr);
    msr = msr->nextMeasure();
    ASSERT_TRUE(msr);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving spanners tests"), [&](Transaction& tx) {
        score->select(msr);
        score->cmdTimeDelete(tx);
    });
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "lyricsline03.mscx", SPANNERS_DATA_DIR + "lyricsline03-ref.mscx"));

    // UNDO AND VERIFY
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();   // measure needs to be renumbered
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "lyricsline03.mscx", "lyricsline03-before.mscx", /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
///  spanners11
///   Remove a measure entirely containing a LyricsLine and undo
//
//         +---spanner---+
//  +-----------remove------------+
//
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners11)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "lyricsline04.mscx");
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "lyricsline04-before.mscx"));

    // DELETE SECOND MEASURE AND VERIFY
    Measure* msr   = score->firstMeasure();
    ASSERT_TRUE(msr);
    msr = msr->nextMeasure();
    ASSERT_TRUE(msr);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving spanners tests"), [&](Transaction& tx) {
        score->select(msr);
        score->cmdTimeDelete(tx);
    });
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "lyricsline04.mscx", SPANNERS_DATA_DIR + "lyricsline04-ref.mscx"));

    // UNDO AND VERIFY
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();   // measure needs to be renumbered
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "lyricsline04.mscx", "lyricsline04-before.mscx", /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
///  spanners12
///   Remove a measure containing the middle portion of a LyricsLine and undo
//
//  +-----------spanner-----------+
//          +---remove----+
//
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners12)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "lyricsline05.mscx");
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "lyricsline05-before.mscx"));

    // DELETE SECOND MEASURE AND VERIFY
    Measure* msr   = score->firstMeasure();
    ASSERT_TRUE(msr);
    msr = msr->nextMeasure();
    ASSERT_TRUE(msr);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving spanners tests"), [&](Transaction& tx) {
        score->select(msr);
        score->cmdTimeDelete(tx);
    });
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "lyricsline05.mscx", SPANNERS_DATA_DIR + "lyricsline05-ref.mscx"));

    // UNDO AND VERIFY
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();   // measure needs to be renumbered
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "lyricsline05.mscx", "lyricsline05-before.mscx", /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
///  spanners13
///   Drop a line break at a bar line in the middle of a LyricsLine and check LyricsLineSegments are correct
//
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, DISABLED_spanners13)
{
    LayoutBreak* brk;

    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "lyricsline06.mscx");
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "lyricsline06-before.mscx"));

    // DROP A BREAK AT FIRST MEASURE AND VERIFY
    Measure* msr   = score->firstMeasure();
    ASSERT_TRUE(msr);
    brk = Factory::createLayoutBreak(score->dummy());
    brk->setLayoutBreakType(LayoutBreakType::LINE);

    EditData dropData(0);
    dropData.pos      = msr->pagePos();
    dropData.dropElement  = brk;
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving spanners tests"), [&](Transaction& tx) {
        msr->drop(tx, dropData);
    });

    // VERIFY SEGMENTS IN SYSTEMS AND THEN SCORE
    for (System* sys : score->systems()) {
        EXPECT_TRUE(sys->spannerSegments().size() == 1);
    }
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "lyricsline06.mscx", SPANNERS_DATA_DIR + "lyricsline06-ref.mscx"));

    // UNDO AND VERIFY
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();        // systems need to be re-computed
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "lyricsline06.mscx", "lyricsline06-before.mscx", /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
///  spanners14
///   creating part from an existing grand staff containing a cross staff glissando
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, DISABLED_spanners14)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "glissando-cloning05.mscx");
    ASSERT_TRUE(score);

    // create parts
    // (copied and adapted from void TestParts::createParts() in mtest/libmscore/parts/tst_parts.cpp)
    std::vector<Part*> parts;
    parts.push_back(score->parts().at(0));

    Excerpt* ex = new Excerpt(score);
    score->initAndAddExcerpt(ex, false);

    ex->setName(parts.front()->longName());
    ex->setParts(parts);

//      nscore->setName(parts.front()->partName());

    score->Score::undo(new AddExcerpt(ex));
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "glissando-cloning05.mscx", SPANNERS_DATA_DIR + "glissando-cloning05-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners15
///   set the color of a spanner and save
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners15)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "linecolor01.mscx");
    ASSERT_TRUE(score);

    for (auto it = score->spanner().cbegin(); it != score->spanner().cend(); ++it) {
        Spanner* spanner = (*it).second;
        SLine* sl = static_cast<SLine*>(spanner);
        sl->setProperty(Pid::COLOR, Color(255, 0, 0, 255));
        for (auto ss : sl->spannerSegments()) {
            ss->setProperty(Pid::MIN_DISTANCE, 0.0_sp);
            ss->setPropertyFlags(Pid::MIN_DISTANCE, PropertyFlags::UNSTYLED);
        }
    }

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "linecolor01.mscx", SPANNERS_DATA_DIR + "linecolor01-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners16
///   read manually adjusted lines on a small staff and save
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners16)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "smallstaff01.mscx");
    ASSERT_TRUE(score);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "smallstaff01.mscx", SPANNERS_DATA_DIR + "smallstaff01-ref.mscx"));
    delete score;
}

void Engraving_SpannersTests::linkedHairpinRangeRoundTrip(bool existingIds)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "linked-hairpin-range.mscx");
    ASSERT_TRUE(score);
    Hairpin* hairpin = Factory::createHairpin(score->dummy());
    hairpin->setTrack(0);
    hairpin->setTrack2(0);
    hairpin->setTick(Fraction(0, 1));
    hairpin->setTicks(Fraction(2, 1));
    score->addSpanner(hairpin);
    Staff* staff = score->staff(0);
    Staff* linkedStaff = Factory::createStaff(staff->part());
    linkedStaff->initFromStaffType(staff->staffType(Fraction(0, 1)));
    score->undoInsertStaff(linkedStaff, 1, false);
    Excerpt::cloneStaff(staff, linkedStaff);
    score->doLayout();

    auto deleteRange = [&](Measure* measure) {
        score->transactionManager()->transaction(TranslatableString::untranslatable("Shorten linked hairpins"), [&](Transaction& tx) {
            score->select(measure, SelectType::SINGLE, 0);
            score->select(measure, SelectType::RANGE, 1);
            score->cmdDeleteSelection(tx);
        });
    };
    deleteRange(score->firstMeasure());
    score->undoRedo(true, nullptr);
    score->undoRedo(false, nullptr);
    score->undoRedo(true, nullptr);
    deleteRange(score->firstMeasure()->nextMeasure());
    score->undoRedo(true, nullptr);
    score->undoRedo(false, nullptr);

    ASSERT_EQ(score->spannerMap().map().size(), 2u);
    Spanner* first = score->spannerMap().map().begin()->second;
    ASSERT_TRUE(first->links());
    EXPECT_NE(first->links()->mainElement(), first);
    if (existingIds) {
        for (const auto& entry : score->spannerMap().map()) {
            entry.second->assignNewEID();
        }
    }
    ASSERT_TRUE(ScoreRW::saveScore(score, "linked-hairpin-range-test.mscx"));
    MasterScore* reopened = ScoreRW::readScore("linked-hairpin-range-test.mscx", true);
    ASSERT_TRUE(reopened);
    ASSERT_EQ(reopened->spannerMap().map().size(), 2u);
    for (const auto& entry : reopened->spannerMap().map()) {
        Spanner* spanner = entry.second;
        EXPECT_EQ(spanner->type(), ElementType::HAIRPIN);
        EXPECT_EQ(spanner->tick(), Fraction(0, 1));
        EXPECT_EQ(spanner->ticks(), Fraction(1, 1));
        ASSERT_TRUE(spanner->links());
        EXPECT_EQ(spanner->links()->size(), 2u);
        EXPECT_EQ(spanner->links(), reopened->spannerMap().map().begin()->second->links());
    }
    delete reopened;
    delete score;
}

TEST_F(Engraving_SpannersTests, linkedHairpinRangeFirstSave)
{
    linkedHairpinRangeRoundTrip(false);
}

TEST_F(Engraving_SpannersTests, linkedHairpinRangeExistingIds)
{
    linkedHairpinRangeRoundTrip(true);
}

//---------------------------------------------------------
///  timeDeleteSlurEndpoint
///   Remove the measure containing one end of a slur: the slur must be
///   reconnected to the nearest chord outside the removed measure
//---------------------------------------------------------

static void timeDeleteSlurEndpoint(const String& fileName, int measureIdx, const Fraction& expectedTick, const Fraction& expectedTick2)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + fileName);
    ASSERT_TRUE(score);

    auto slurs = [&]() {
        std::vector<Slur*> result;
        for (const auto& [tick, spanner] : score->spanner()) {
            if (spanner->isSlur()) {
                result.push_back(toSlur(spanner));
            }
        }
        return result;
    };
    auto isInScore = [&](const ChordRest* cr) {
        return cr && score->findCR(cr->tick(), cr->track()) == cr;
    };

    const std::vector<Slur*> slursBefore = slurs();
    ASSERT_EQ(slursBefore.size(), 1);

    Measure* measure = score->measureAtIdx(measureIdx);
    ASSERT_TRUE(measure);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving spanners tests"), [&](Transaction& tx) {
        score->select(measure);
        score->cmdTimeDelete(tx);
    });

    const std::vector<Slur*> slursAfter = slurs();
    ASSERT_EQ(slursAfter.size(), 1);
    Slur* slur = slursAfter.front();
    EXPECT_TRUE(isInScore(slur->startCR()));
    EXPECT_TRUE(isInScore(slur->endCR()));
    EXPECT_EQ(slur->tick(), expectedTick);
    EXPECT_EQ(slur->tick2(), expectedTick2);

    score->undoRedo(true, nullptr);
    EXPECT_EQ(slurs(), slursBefore);

    delete score;
}

TEST_F(Engraving_SpannersTests, timeDeleteSlurStartMidMeasure)
{
    timeDeleteSlurEndpoint(u"slur-timedelete-midbar.mscx", 0, Fraction(0, 1), Fraction(3, 4));
}

TEST_F(Engraving_SpannersTests, timeDeleteSlurEndMidMeasure)
{
    timeDeleteSlurEndpoint(u"slur-timedelete-midbar.mscx", 1, Fraction(1, 2), Fraction(3, 4));
}

TEST_F(Engraving_SpannersTests, timeDeleteSlurStartBeforeRestMeasure)
{
    timeDeleteSlurEndpoint(u"slur-timedelete-restbar.mscx", 0, Fraction(1, 1), Fraction(3, 2));
}

TEST_F(Engraving_SpannersTests, timeDeleteSlurEndAfterRestMeasure)
{
    timeDeleteSlurEndpoint(u"slur-timedelete-restbar.mscx", 2, Fraction(0, 1), Fraction(3, 4));
}

//---------------------------------------------------------
///  timeDeleteLinkedSlurEndpoint
///   As timeDeleteSlurEndpoint, with a linked staff: each linked
///   slur must be reconnected once, not duplicated, to chords on its own staff.
///   The range [startTick, endTick) is deleted on all staves
//---------------------------------------------------------

static void timeDeleteLinkedSlurEndpoint(const Fraction& startTick, const Fraction& endTick)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "slur-timedelete-midbar.mscx");
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving spanners tests"), [&](Transaction&) {
        Staff* staff = score->staff(0);
        Staff* linkedStaff = Factory::createStaff(staff->part());
        linkedStaff->setPart(staff->part());
        score->undoInsertStaff(linkedStaff, 1, false);
        Excerpt::cloneStaff(staff, linkedStaff);
    });

    auto slurTracks = [&]() {
        std::vector<track_idx_t> result;
        for (const auto& [tick, spanner] : score->spanner()) {
            if (spanner->isSlur()) {
                result.push_back(spanner->track());
            }
        }
        std::sort(result.begin(), result.end());
        return result;
    };
    auto expectAnchoredOnOwnStaff = [&]() {
        for (const auto& [tick, spanner] : score->spanner()) {
            if (!spanner->isSlur()) {
                continue;
            }
            const ChordRest* startCR = spanner->startCR();
            const ChordRest* endCR = spanner->endCR();
            ASSERT_TRUE(startCR && endCR);
            EXPECT_EQ(startCR->track(), spanner->track());
            EXPECT_EQ(endCR->track(), spanner->track2());
            EXPECT_EQ(score->findCR(startCR->tick(), startCR->track()), startCR);
            EXPECT_EQ(score->findCR(endCR->tick(), endCR->track()), endCR);
        }
    };
    const std::vector<track_idx_t> expectedTracks { staff2track(0), staff2track(1) };
    ASSERT_EQ(slurTracks(), expectedTracks);
    expectAnchoredOnOwnStaff();

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving spanners tests"), [&](Transaction& tx) {
        Segment* start = score->tick2segment(startTick, true, SegmentType::ChordRest);
        Segment* end = score->tick2segment(endTick, true, SegmentType::ChordRest); // null at the end of the score
        score->selection().setRange(start, end, 0, score->nstaves());
        score->selection().updateSelectedElements();
        score->cmdTimeDelete(tx);
    });
    EXPECT_EQ(slurTracks(), expectedTracks);
    expectAnchoredOnOwnStaff();

    score->undoRedo(true, nullptr);
    EXPECT_EQ(slurTracks(), expectedTracks);
    expectAnchoredOnOwnStaff();

    delete score;
}

TEST_F(Engraving_SpannersTests, timeDeleteLinkedSlurStart)
{
    timeDeleteLinkedSlurEndpoint(Fraction(0, 1), Fraction(1, 1));
}

TEST_F(Engraving_SpannersTests, timeDeleteLinkedSlurEnd)
{
    timeDeleteLinkedSlurEndpoint(Fraction(1, 1), Fraction(2, 1));
}

// The range ends mid-measure, so the partial delete changes the ticks of every linked slur before reconnection
TEST_F(Engraving_SpannersTests, timeDeleteLinkedSlurStartPartialRange)
{
    timeDeleteLinkedSlurEndpoint(Fraction(0, 1), Fraction(5, 4));
}

//---------------------------------------------------------
///  timeDeleteSlurToGraceNote
///   Remove the measure containing one end of a slur whose other end is
///   on a grace note of the nearest chord outside the removed measure:
///   reconnecting to that grace note would make a zero-length slur, so
///   the slur must be removed
//---------------------------------------------------------

static void timeDeleteSlurToGraceNote(NoteType graceType)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "slur-timedelete-restbar.mscx");
    ASSERT_TRUE(score);

    auto slurs = [&]() {
        std::vector<Slur*> result;
        for (const auto& [tick, spanner] : score->spanner()) {
            if (spanner->isSlur()) {
                result.push_back(toSlur(spanner));
            }
        }
        return result;
    };

    // Replace the slur with one to/from a grace note:
    // before the first chord of measure 3, from measure 1; or after the last chord of measure 1, to measure 3
    const bool graceBefore = graceType == NoteType::APPOGGIATURA;
    Chord* graceParent = toChord(score->findCR(graceBefore ? Fraction(2, 1) : Fraction(3, 4), 0));
    Chord* otherEnd = toChord(score->findCR(graceBefore ? Fraction(0, 1) : Fraction(2, 1), 0));
    ASSERT_TRUE(graceParent && otherEnd);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving spanners tests"), [&](Transaction&) {
        for (Slur* slur : slurs()) {
            score->undoRemoveElement(slur);
        }
        score->setGraceNote(graceParent, graceParent->upNote()->pitch(), graceType, Constants::DIVISION / 2);
        Chord* grace = graceParent->graceNotes().front();
        if (graceBefore) {
            score->addSlur(otherEnd, grace, nullptr);
        } else {
            score->addSlur(grace, otherEnd, nullptr);
        }
    });
    const std::vector<Slur*> slursBefore = slurs();
    ASSERT_EQ(slursBefore.size(), 1);
    ASSERT_TRUE(graceBefore ? slursBefore.front()->endCR()->isGrace() : slursBefore.front()->startCR()->isGrace());

    // Remove measure 1 (slur start) or measure 3 (slur end); measure 2 is a full-measure rest
    Measure* measure = score->measureAtIdx(graceBefore ? 0 : 2);
    ASSERT_TRUE(measure);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving spanners tests"), [&](Transaction& tx) {
        score->select(measure);
        score->cmdTimeDelete(tx);
    });
    EXPECT_TRUE(slurs().empty());

    score->undoRedo(true, nullptr);
    EXPECT_EQ(slurs(), slursBefore);

    delete score;
}

TEST_F(Engraving_SpannersTests, timeDeleteSlurStartBeforeGraceEnd)
{
    timeDeleteSlurToGraceNote(NoteType::APPOGGIATURA);
}

TEST_F(Engraving_SpannersTests, timeDeleteSlurEndAfterGraceStart)
{
    timeDeleteSlurToGraceNote(NoteType::GRACE8_AFTER);
}

//---------------------------------------------------------
///  timeDeleteCrossStaffSlur
///   Remove the measure containing one end of a cross-staff slur whose
///   nearest chord outside the removed measure is at the same tick as
///   the other end, on the other staff: reconnecting would make a
///   zero-length slur, so the slur must be removed. If there is a grace
///   note to reconnect to instead, the slur must be kept on it
//---------------------------------------------------------

static void timeDeleteCrossStaffSlur(int measureIdx, NoteType graceType)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "slur-timedelete-crossstaff.mscx");
    ASSERT_TRUE(score);

    auto slurs = [&]() {
        std::vector<Slur*> result;
        for (const auto& [tick, spanner] : score->spanner()) {
            if (spanner->isSlur()) {
                result.push_back(toSlur(spanner));
            }
        }
        return result;
    };

    // Slur from beat 3 of measure 1 on the upper staff to beat 1 of measure 2 on the lower staff
    Chord* start = toChord(score->findCR(Fraction(1, 2), staff2track(0)));
    Chord* end = toChord(score->findCR(Fraction(1, 1), staff2track(1)));
    ASSERT_TRUE(start && end);

    // A grace note before beat 1 of measure 2 on the upper staff, or after beat 3 of measure 1 on the lower staff
    const bool hasGrace = graceType != NoteType::NORMAL;
    Chord* graceParent = nullptr;
    if (hasGrace) {
        const bool graceBefore = graceType == NoteType::APPOGGIATURA;
        graceParent = toChord(score->findCR(graceBefore ? Fraction(1, 1) : Fraction(1, 2), staff2track(graceBefore ? 0 : 1)));
        ASSERT_TRUE(graceParent);
    }

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving spanners tests"), [&](Transaction&) {
        if (graceParent) {
            score->setGraceNote(graceParent, graceParent->upNote()->pitch(), graceType, Constants::DIVISION / 2);
        }
        score->addSlur(start, end, nullptr);
    });
    const std::vector<Slur*> slursBefore = slurs();
    ASSERT_EQ(slursBefore.size(), 1);
    ASSERT_EQ(slursBefore.front()->track(), staff2track(0));
    ASSERT_EQ(slursBefore.front()->track2(), staff2track(1));

    Measure* measure = score->measureAtIdx(measureIdx);
    ASSERT_TRUE(measure);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving spanners tests"), [&](Transaction& tx) {
        score->select(measure);
        score->cmdTimeDelete(tx);
    });

    const std::vector<Slur*> slursAfter = slurs();
    if (hasGrace) {
        ASSERT_EQ(slursAfter.size(), 1);
        Slur* slur = slursAfter.front();
        const ChordRest* startCR = slur->startCR();
        const ChordRest* endCR = slur->endCR();
        ASSERT_TRUE(startCR && endCR);
        EXPECT_TRUE(measureIdx == 0 ? startCR->isGraceBefore() : endCR->isGraceAfter());
        EXPECT_TRUE(startCR->isBefore(endCR));
        const Fraction expectedTick = measureIdx == 0 ? Fraction(0, 1) : Fraction(1, 2);
        EXPECT_EQ(slur->tick(), expectedTick);
        EXPECT_EQ(slur->tick2(), expectedTick);
    } else {
        EXPECT_TRUE(slursAfter.empty());
    }

    score->undoRedo(true, nullptr);
    EXPECT_EQ(slurs(), slursBefore);

    delete score;
}

TEST_F(Engraving_SpannersTests, timeDeleteCrossStaffSlurStart)
{
    timeDeleteCrossStaffSlur(0, NoteType::NORMAL);
}

TEST_F(Engraving_SpannersTests, timeDeleteCrossStaffSlurEnd)
{
    timeDeleteCrossStaffSlur(1, NoteType::NORMAL);
}

TEST_F(Engraving_SpannersTests, timeDeleteCrossStaffSlurStartToGraceBefore)
{
    timeDeleteCrossStaffSlur(0, NoteType::APPOGGIATURA);
}

TEST_F(Engraving_SpannersTests, timeDeleteCrossStaffSlurEndToGraceAfter)
{
    timeDeleteCrossStaffSlur(1, NoteType::GRACE8_AFTER);
}
