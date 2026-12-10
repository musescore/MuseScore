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

#include "engraving/dom/beam.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/drumset.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/input.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/stringdata.h"
#include "engraving/dom/timesig.h"
#include "engraving/dom/tuplet.h"
#include "engraving/editing/editbeam.h"
#include "engraving/editing/editcrossstaff.h"
#include "engraving/editing/editerror.h"
#include "engraving/editing/editmeasurerepeat.h"
#include "engraving/editing/edittie.h"
#include "engraving/editing/edittimesig.h"
#include "engraving/editing/edittuplet.h"
#include "engraving/editing/noteinput.h"
#include "engraving/editing/splitjoinmeasure.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"
#include "utils/testutils.h"

using namespace mu::engraving;

static const muse::io::path_t TUPLET_DATA_DIR("tuplet_data/");

class Engraving_TupletTests : public ::testing::Test
{
public:
    struct LongNoteEntry {
        int bar;
        int chordRest;
        Fraction duration;
        std::string rhythm;
        bool rest = false;
    };

    bool createTuplet(int n, ChordRest* cr);
    void tuplet(const char* p1, const char* p2);
    void split(const char* p1, const char* p2);
    void enterLongNotes(const muse::io::path_t& file, const std::vector<LongNoteEntry>& entries);
    void enterQuarters(MasterScore* score, track_idx_t track);
    void addQuarterTriplet(MasterScore* score, track_idx_t track);
    void insertQuarter(Score* score, track_idx_t track, const Fraction& tick, muse::Ret& ret);
    void fillLastMeasure(MasterScore* score);
    void startInsertInput(Score* score, track_idx_t track, const Fraction& tick, DurationType duration);
    muse::Ret insertTuplet(Score* score, const Fraction& ratio, bool autoBaseLen, bool durationAsSubdivision);
};

bool Engraving_TupletTests::createTuplet(int n, ChordRest* cr)
{
    if (cr->durationType() < TDuration(DurationType::V_128TH)) {
        return false;
    }

    Fraction f(cr->ticks());
    Fraction tick = cr->tick();
    Tuplet* ot    = cr->tuplet();

    f.reduce();         //measure duration might not be reduced
    Fraction ratio(n, f.numerator());
    Fraction fr(1, f.denominator());
    while (ratio.numerator() >= ratio.denominator() * 2) {
        ratio *= Fraction(1, 2);
        fr    *= Fraction(1, 2);
    }

    Tuplet* tuplet = Factory::createTuplet(cr->score()->dummy());
    tuplet->setRatio(ratio);

    //
    // "fr" is the fraction value of one tuple element
    //
    // "tuplet time" is "normal time" / tuplet->ratio()
    //    Example: an 1/8 has 240 midi ticks, in an 1/8 triplet the note
    //             has a tick duration of 240 / (3/2) = 160 ticks
    //             (assume tpq = 480)
    //

    tuplet->setTicks(f);
    TDuration baseLen(fr);
    tuplet->setBaseLen(baseLen);

    tuplet->setTrack(cr->track());
    tuplet->setTick(tick);
    Measure* measure = cr->measure();
    tuplet->setOwnershipParent(measure);

    if (ot) {
        tuplet->setTuplet(ot);
    }
    cr->score()->transactionManager()->transaction(TranslatableString::untranslatable("Engraving tuplet tests"), [&](Transaction& tx) {
        EditTuplet::createTuplet(tx, cr->score(), cr, tuplet);
    });
    return true;
}

// four quarters C D E F from the start of the first bar
void Engraving_TupletTests::enterQuarters(MasterScore* score, track_idx_t track)
{
    InputState& is = score->inputState();
    is.setTrack(track);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        for (int pitch : { 60, 62, 64, 65 }) {
            NoteVal nval(pitch);
            NoteInput::addPitch(tx, score, nval, false);
        }
    });
}

// a quarter triplet on beats 1-2 of the first bar: beat 2 falls inside its second note
void Engraving_TupletTests::addQuarterTriplet(MasterScore* score, track_idx_t track)
{
    InputState& is = score->inputState();
    is.setTrack(track);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_HALF);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        NoteVal nval(55);
        Note* note = NoteInput::addPitch(tx, score, nval, false);
        EditTuplet::addTuplet(tx, score, note->chord(), Fraction(3, 2), TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET);
    });
    const Segment* start = score->firstMeasure()->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    const ChordRest* first = start ? toChordRest(start->element(track)) : nullptr;
    ASSERT_TRUE(first);
    ASSERT_TRUE(first->tuplet());
    ASSERT_EQ(first->tuplet()->ticks(), Fraction(1, 2));
}

// Insert mode: a quarter C before the note at tick
void Engraving_TupletTests::insertQuarter(Score* score, track_idx_t track, const Fraction& tick, muse::Ret& ret)
{
    InputState& is = score->inputState();
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::TIMEWISE);
    is.setTrack(track);
    is.setSegment(score->tick2segment(tick, false, SegmentType::ChordRest));
    ASSERT_TRUE(is.cr());
    ASSERT_TRUE(is.cr()->isChord());
    score->select(toChord(is.cr())->upNote());
    is.setTrack(track);
    is.setDuration(DurationType::V_QUARTER);
    ret = score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, score, NoteInputParams { 0 }, false, false);
    });
}

// four quarters C D E F in the last bar; the input position is then past the end of the score
void Engraving_TupletTests::fillLastMeasure(MasterScore* score)
{
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->lastMeasure()->first(SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        for (int pitch : { 60, 62, 64, 65 }) {
            NoteVal nval(pitch);
            NoteInput::addPitch(tx, score, nval, false);
        }
    });
    ASSERT_TRUE(is.beyondScore());
}

// Insert input on the chord or rest at tick, with `duration` selected
void Engraving_TupletTests::startInsertInput(Score* score, track_idx_t track, const Fraction& tick, DurationType duration)
{
    InputState& is = score->inputState();
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::TIMEWISE);
    is.setTrack(track);
    is.setSegment(score->tick2segment(tick, false, SegmentType::ChordRest));
    ChordRest* cr = is.cr();
    ASSERT_TRUE(cr);
    score->select(cr->isChord() ? static_cast<EngravingItem*>(toChord(cr)->upNote()) : cr);
    is.setTrack(track);
    is.setDuration(duration);
}

// the tuplet of a tuplet command: a triplet command with `autoBaseLen`, else a custom ratio from the dialog
static PendingTuplet tupletCommand(const Fraction& ratio, bool autoBaseLen, bool durationAsSubdivision)
{
    PendingTuplet tuplet;
    tuplet.ratio = ratio;
    tuplet.numberType = TupletNumberType::SHOW_NUMBER;
    tuplet.bracketType = TupletBracketType::AUTO_BRACKET;
    tuplet.autoBaseLen = autoBaseLen;
    tuplet.durationAsSubdivision = durationAsSubdivision;
    return tuplet;
}

// a tuplet command in Insert input, which selects where input continues
muse::Ret Engraving_TupletTests::insertTuplet(Score* score, const Fraction& ratio, bool autoBaseLen, bool durationAsSubdivision)
{
    return score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        EditTuplet::addTupletAtInputPosition(tx, score, ratio, TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET, autoBaseLen,
                                             durationAsSubdivision ? TupletSelectedDuration::SUBDIVISION
                                             : TupletSelectedDuration::TUPLET_LENGTH);
    });
}

void Engraving_TupletTests::tuplet(const char* p1, const char* p2)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + p1);
    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);

    EXPECT_TRUE(m1 != m2);

    Segment* s = m2->first(SegmentType::ChordRest);
    ASSERT_TRUE(s);
    Chord* c = toChord(s->element(0));
    ASSERT_TRUE(c);

    EXPECT_TRUE(createTuplet(3, c));

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, p1, TUPLET_DATA_DIR + p2));
    delete score;
}

TEST_F(Engraving_TupletTests, join1)
{
    tuplet("tuplet1.mscx", "tuplet1-ref.mscx");
}

void Engraving_TupletTests::split(const char* p1, const char* p2)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + p1);
    Measure* m         = score->firstMeasure();
    TimeSig* ts        = Factory::createTimeSig(score->dummy());
    ts->setSig(Fraction(3, 4), TimeSigType::NORMAL);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving tuplet tests"), [&](Transaction& tx) {
        EditData dd(0);
        dd.dropElement = ts;
        dd.modifiers = {};
        dd.dragOffset = QPointF();
        dd.track = 0;
        m->drop(tx, dd);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, p1, TUPLET_DATA_DIR + p2));
    delete score;
}

TEST_F(Engraving_TupletTests, split1)
{
    split("split1.mscx",   "split1-ref.mscx");
}

TEST_F(Engraving_TupletTests, split2)
{
    split("split2.mscx",   "split2-ref.mscx");
}

TEST_F(Engraving_TupletTests, split3)
{
    split("split3.mscx",   "split3-ref.mscx");
}

TEST_F(Engraving_TupletTests, split4)
{
    split("split4.mscx",   "split4-ref.mscx");
}

//---------------------------------------------------------
//   addStaff
//    Checks that after adding a staff the resulting
//    score is equal to the reference score
//---------------------------------------------------------

TEST_F(Engraving_TupletTests, addStaff)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "nestedTuplets_addStaff.mscx");
    ASSERT_TRUE(score);

    // add a staff to the existing staff
    // (copied and adapted from void MuseScore::editInstrList() in mscore/instrdialog.cpp)
    Staff* oldStaff   = score->staff(0);
    Staff* newStaff   = Factory::createStaff(oldStaff->part());
    newStaff->setPart(oldStaff->part());
    newStaff->initFromStaffType(oldStaff->staffType(Fraction(0, 1)));
    newStaff->setDefaultClefType(ClefTypeList(ClefType::F));
    KeySigEvent ke = oldStaff->keySigEvent(Fraction(0, 1));
    newStaff->setKey(Fraction(0, 1), ke);
    score->undoInsertStaff(newStaff, 0, true);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "nestedTuplets_addStaff.mscx", TUPLET_DATA_DIR + "nestedTuplets_addStaff-ref.mscx"));
    delete score;
}

//-----------------------------------------
//    saveLoad
//     checks that properties persist after loading and saving
//-----------------------------------------
TEST_F(Engraving_TupletTests, saveLoad)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "save-load.mscx");
    ASSERT_TRUE(score);
    //simply load and save
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "save-load.mscx", TUPLET_DATA_DIR + "save-load.mscx"));
    delete score;
}

// the rhythm of a track in a measure, e.g. "3:5[8~ 8 r8] 8. 4": durations as note values
// (r = rest, . = dot, ~ = tie, R = measure rest), tuplets as actual:normal[...]
static std::string rhythm(Measure* measure, track_idx_t track = 0)
{
    std::string result;
    std::vector<const Tuplet*> open;
    for (Segment* s = measure->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        const ChordRest* cr = toChordRest(s->element(track));
        if (!cr) {
            continue;
        }

        std::vector<const Tuplet*> tuplets;
        for (const Tuplet* t = cr->tuplet(); t; t = t->tuplet()) {
            tuplets.insert(tuplets.begin(), t);
        }
        size_t common = 0;
        while (common < open.size() && common < tuplets.size() && open[common] == tuplets[common]) {
            ++common;
        }
        for (; open.size() > common; open.pop_back()) {
            result += "]";
        }
        for (size_t i = common; i < tuplets.size(); ++i) {
            result += " " + std::to_string(tuplets[i]->ratio().numerator()) + ":"
                      + std::to_string(tuplets[i]->ratio().denominator()) + "[";
            open.push_back(tuplets[i]);
        }

        result += (result.empty() || result.back() == '[') ? "" : " ";
        if (cr->durationType().type() == DurationType::V_MEASURE) {
            result += "R";
            continue;
        }
        result += cr->isRest() ? "r" : "";
        result += std::to_string(1 << (static_cast<int>(cr->durationType().type()) - static_cast<int>(DurationType::V_WHOLE)));
        result += std::string(cr->durationType().dots(), '.');
        result += cr->isChord() && toChord(cr)->upNote()->tieFor() ? "~" : "";
    }
    result += std::string(open.size(), ']');
    const size_t start = result.find_first_not_of(' ');
    return start == std::string::npos ? std::string() : result.substr(start);
}

//-----------------------------------------
//    longNoteIntoSpaceLeft
//     a note or rest longer than the space left in a tuplet writes
//     all of that space as tuplet notes, even when it needs two values,
//     and continues with ordinary notes or in the next or outer tuplet
//-----------------------------------------

void Engraving_TupletTests::enterLongNotes(const muse::io::path_t& file, const std::vector<LongNoteEntry>& entries)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + file + ".mscx");
    ASSERT_TRUE(score);

    for (const LongNoteEntry& e : entries) {
        Measure* m = score->measureAtIdx(e.bar);
        Segment* s = m->first(SegmentType::ChordRest);
        for (int i = 0; i < e.chordRest; ++i) {
            s = s->next(SegmentType::ChordRest);
        }
        ASSERT_TRUE(toChordRest(s->element(0))->tuplet());

        score->startCmd(TranslatableString::untranslatable("Engraving tuplet tests"));
        score->setNoteRest(s, 0, e.rest ? NoteVal() : NoteVal(72), e.duration, DirectionV::AUTO);
        score->endCmd();
        EXPECT_EQ(rhythm(m), e.rhythm) << "bar " << e.bar + 1;
    }

    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Engraving_TupletTests, longNoteIntoSpaceLeft)
{
    enterLongNotes("spaceLeft_longNote", {
        // 16th quintuplet: space left 5/16, two values
        { 0, 0, Fraction(1, 2), "5:4[4~ 16~] 8. r16 r2" },
        // eighth quintuplet: space left 5/8, two values
        { 1, 0, Fraction(1, 1), "5:4[2~ 8~] 4. r8" },
        // 16th quintuplet, a rest: space left 5/16, two values
        { 2, 0, Fraction(1, 2), "5:4[r4 r16] r8. r16 r2", true },
        // eighth quintuplet, a rest: space left 5/8, two values
        { 3, 0, Fraction(1, 1), "5:4[r2 r8] r4. r8", true },
        // 16th quintuplet from its 2nd note: space left 4/16
        { 4, 1, Fraction(1, 2), "5:4[r16 4~] 4 r2" },
        // 16th septuplet: space left 7/16
        { 5, 0, Fraction(1, 2), "7:4[4..~] 16 r16 r8 r2" },
        // spills from one eighth triplet into the next
        { 6, 0, Fraction(1, 1), "3:2[4.~] 3:2[4.~] 4 r4" },
        // 16th sextuplet from its 2nd note: space left 5/16
        { 7, 1, Fraction(1, 2), "6:4[r16 4~ 16~] 8. r16 r2" },
        // 9:8 16ths: space left 9/16
        { 8, 0, Fraction(1, 1), "9:8[2~ 16~] 4.. r16" },
        // two 16th quintuplets: two values in each
        { 9, 0, Fraction(1, 1), "5:4[4~ 16~] 5:4[4~ 16~] 4. r8" },
        // 5:3 eighths in 6/8: space left 5/8
        { 10, 0, Fraction(3, 4), "5:3[2~ 8~] 8 r8 r8" },
    });
}

//-----------------------------------------
//    longNoteIntoNestedSpaceLeft
//     the same, from the innermost of three nested tuplets,
//     continuing in the tuplets it is nested in,
//     and replacing a nested tuplet in its way as a whole
//-----------------------------------------

TEST_F(Engraving_TupletTests, longNoteIntoNestedSpaceLeft)
{
    enterLongNotes("spaceLeft_nested", {
        // half triplet > eighth quintuplet > 16th septuplet, from its 3rd note
        { 0, 2, Fraction(1, 1), "3:2[ 5:4[ 7:4[r16 r16 4~ 16~] 4.~] 4~ 16 r16 r8 r2]" },
        // the same nested tuplets, a rest
        { 1, 2, Fraction(1, 1), "3:2[ 5:4[ 7:4[r16 r16 r4 r16] r4.] r4 r16 r16 r8 r2]", true },
        // quarter quintuplet > eighth triplet > 32nd sextuplet, from its 2nd note
        { 2, 1, Fraction(1, 1), "5:4[ 3:2[ 6:4[r32 8~ 32~] 4~] 2~ 16. r32 r8 r4]" },
        // quarter quintuplet > two eighth triplets, from the 1st triplet's 3rd note into the 2nd triplet
        { 3, 2, Fraction(1, 2), "5:4[ 3:2[r8 r8 8~] 4. r8 r4 r4]" },
    });
}

//-----------------------------------------
//    nestedTupletsLengthen
//     lengthening a chord inside a tuplet over a nested tuplet
//     replaces the nested tuplet instead of overfilling the measure
//-----------------------------------------
TEST_F(Engraving_TupletTests, nestedTupletsLengthen)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "nestedTuplets_lengthen.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->firstMeasure();

    // 9:8 eighth tuplet: three eighths, a nested eighth triplet, four eighths
    ASSERT_EQ(rhythm(m1), "9:8[8 8 8 3:2[8 8 8] 8 8 8 8]");
    Segment* s = m1->first(SegmentType::ChordRest);
    s = s->next(SegmentType::ChordRest)->next(SegmentType::ChordRest);
    ChordRest* third = toChordRest(s->element(0));
    ASSERT_TRUE(third && third->tuplet());

    // a quarter reaches into the nested triplet
    score->startCmd(TranslatableString::untranslatable("Engraving tuplet tests"));
    score->changeCRlen(third, TDuration(DurationType::V_QUARTER));
    score->endCmd();

    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "9:8[8 8 4 r8 8 8 8 8]");

    score->undoRedo(true, nullptr);
    EXPECT_EQ(rhythm(m1), "9:8[8 8 8 3:2[8 8 8] 8 8 8 8]");
    delete score;
}

TEST_F(Engraving_TupletTests, nestedTupletStartDoesNotSplitTuplet)
{
    // quarter, a quarter triplet starting with an eighth triplet, quarter
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        for (DurationType duration : { DurationType::V_QUARTER, DurationType::V_HALF, DurationType::V_QUARTER }) {
            is.setDuration(duration);
            NoteVal nval(60);
            NoteInput::addPitch(tx, score, nval, false);
        }
    });
    Measure* m1 = score->firstMeasure();
    auto crAt = [&](const Fraction& tick) {
        Segment* s = m1->findSegment(SegmentType::ChordRest, tick);
        return s ? toChordRest(s->element(0)) : nullptr;
    };
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        EditTuplet::addTuplet(tx, score, crAt(Fraction(1, 4)), Fraction(3, 2), TupletNumberType::SHOW_NUMBER,
                              TupletBracketType::AUTO_BRACKET);
    });
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        EditTuplet::addTuplet(tx, score, crAt(Fraction(1, 4)), Fraction(3, 2), TupletNumberType::SHOW_NUMBER,
                              TupletBracketType::AUTO_BRACKET);
    });
    ASSERT_EQ(rhythm(m1), "4 3:2[ 3:2[8 r8 r8] r4 r4] 4");

    // only the start of both tuplets doesn't split one
    Segment* start = m1->findSegment(SegmentType::ChordRest, Fraction(1, 4));
    EXPECT_FALSE(start->splitsTuplet());
    EXPECT_TRUE(m1->findSegment(SegmentType::ChordRest, Fraction(1, 4) + Fraction(1, 18))->splitsTuplet());
    EXPECT_TRUE(m1->findSegment(SegmentType::ChordRest, Fraction(1, 4) + Fraction(1, 6))->splitsTuplet());

    // Insert adds a quarter before the tuplets
    is.setNoteEntryMethod(NoteEntryMethod::TIMEWISE);
    is.setSegment(start);
    score->select(toChord(crAt(Fraction(1, 4)))->upNote());
    is.setTrack(0);
    is.setDuration(DurationType::V_QUARTER);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, score, NoteInputParams { 0 }, false, false);
    });
    EXPECT_EQ(rhythm(m1), "4 4 3:2[ 3:2[8 r8 r8] r4 r4] 4");
    score->undoRedo(true, nullptr);
    ASSERT_EQ(rhythm(m1), "4 3:2[ 3:2[8 r8 r8] r4 r4] 4");

    // the measure splits before the tuplets
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        SplitJoinMeasure::splitMeasure(tx, score, Fraction(1, 4));
    });
    m1 = score->firstMeasure();
    EXPECT_EQ(rhythm(m1), "4");
    EXPECT_EQ(rhythm(m1->nextMeasure()), "3:2[ 3:2[8 r8 r8] r4 r4] 4");
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

TEST_F(Engraving_TupletTests, insertTimeMovesLaterTuplets)
{
    // voice 1: four quarters; voice 2: an eighth triplet on beat 2
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        for (int pitch : { 60, 62, 64, 65 }) {
            NoteVal nval(pitch);
            NoteInput::addPitch(tx, score, nval, false);
        }
    });
    is.setTrack(1);
    is.setSegment(score->tick2segment(Fraction(1, 4), false, SegmentType::ChordRest));
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        NoteVal nval(55);
        Note* note = NoteInput::addPitch(tx, score, nval, false);
        EditTuplet::addTuplet(tx, score, note->chord(), Fraction(3, 2), TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET);
    });
    Measure* m1 = score->firstMeasure();
    ChordRest* first = toChordRest(m1->findSegment(SegmentType::ChordRest, Fraction(1, 4))->element(1));
    ASSERT_TRUE(first && first->tuplet());
    Tuplet* tuplet = first->tuplet();
    ASSERT_EQ(tuplet->tick(), Fraction(1, 4));

    // a quarter inserted on beat 1 moves the triplet to beat 3
    is.setTrack(0);
    is.setNoteEntryMethod(NoteEntryMethod::TIMEWISE);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    score->select(toChord(is.cr())->upNote());
    is.setTrack(0);
    is.setDuration(DurationType::V_QUARTER);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, score, NoteInputParams { 0 }, false, false);
    });
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(m1->ticks(), Fraction(5, 4));
    EXPECT_EQ(first->tick(), Fraction(2, 4));
    EXPECT_EQ(tuplet->tick(), Fraction(2, 4));

    score->undoRedo(true, nullptr);
    EXPECT_EQ(tuplet->tick(), Fraction(1, 4));
    score->undoRedo(false, nullptr);
    EXPECT_EQ(tuplet->tick(), Fraction(2, 4));

    // deleting the triplet leaves a rest in its place
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        EditTuplet::deleteTuplet(tx, score, tuplet, true);
    });
    EXPECT_TRUE(score->sanityCheck());
    Segment* segment = m1->findSegment(SegmentType::ChordRest, Fraction(2, 4));
    ASSERT_TRUE(segment);
    ChordRest* rest = toChordRest(segment->element(1));
    ASSERT_TRUE(rest);
    EXPECT_TRUE(rest->isRest());
    EXPECT_EQ(rest->ticks(), Fraction(1, 4));

    delete score;
}

TEST_F(Engraving_TupletTests, insertTimeThenDeleteTupletKeepsMeasureComplete)
{
    // four quarters, the second made into an eighth triplet
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        for (int pitch : { 60, 62, 64, 65 }) {
            NoteVal nval(pitch);
            NoteInput::addPitch(tx, score, nval, false);
        }
    });
    Measure* m1 = score->firstMeasure();
    Chord* second = toChord(m1->findSegment(SegmentType::ChordRest, Fraction(1, 4))->element(0));
    ASSERT_TRUE(second);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        EditTuplet::addTuplet(tx, score, second, Fraction(3, 2), TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET);
    });
    ChordRest* tupletFirst = toChordRest(m1->findSegment(SegmentType::ChordRest, Fraction(1, 4))->element(0));
    ASSERT_TRUE(tupletFirst && tupletFirst->tuplet());
    Tuplet* tuplet = tupletFirst->tuplet();

    // a quarter inserted on beat 1 moves the triplet to beat 3
    is.setNoteEntryMethod(NoteEntryMethod::TIMEWISE);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    score->select(toChord(is.cr())->upNote());
    is.setTrack(0);
    is.setDuration(DurationType::V_QUARTER);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, score, NoteInputParams { 0 }, false, false);
    });
    ASSERT_EQ(m1->ticks(), Fraction(5, 4));

    // deleting the triplet leaves a rest on beat 3 and the first quarter on beat 2
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        EditTuplet::deleteTuplet(tx, score, tuplet, true);
    });
    EXPECT_TRUE(score->sanityCheck());
    ChordRest* beat2 = toChordRest(m1->findSegment(SegmentType::ChordRest, Fraction(1, 4))->element(0));
    ASSERT_TRUE(beat2 && beat2->isChord());
    EXPECT_EQ(toChord(beat2)->upNote()->pitch(), 60);
    Segment* beat3 = m1->findSegment(SegmentType::ChordRest, Fraction(2, 4));
    ASSERT_TRUE(beat3 && beat3->element(0));
    EXPECT_TRUE(beat3->element(0)->isRest());
    EXPECT_EQ(toChordRest(beat3->element(0))->ticks(), Fraction(1, 4));

    delete score;
}

TEST_F(Engraving_TupletTests, insertRefusedInTupletInOtherVoice)
{
    // voice 1: four quarters; voice 2: a quarter triplet on beats 1-2
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(enterQuarters(score, 0));
    ASSERT_NO_FATAL_FAILURE(addQuarterTriplet(score, 1));

    // Insert on beat 2 of voice 1 would split the triplet's second note
    muse::Ret ret;
    ASSERT_NO_FATAL_FAILURE(insertQuarter(score, 0, Fraction(1, 4), ret));
    EXPECT_EQ(editErrorFromRet(ret), EditError::CANNOT_INSERT_TUPLET);
    Measure* m1 = score->firstMeasure();
    EXPECT_EQ(m1->ticks(), Fraction(4, 4));
    EXPECT_EQ(rhythm(m1), "4 4 4 4");

    delete score;
}

TEST_F(Engraving_TupletTests, insertRefusedInTupletOnOtherStaff)
{
    // instrument 1: four quarters; instrument 2: a quarter triplet on beats 1-2
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "twoInstruments.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(enterQuarters(score, 0));
    ASSERT_NO_FATAL_FAILURE(addQuarterTriplet(score, staff2track(1)));

    // Insert on beat 2 of instrument 1 would split the triplet's second note
    muse::Ret ret;
    ASSERT_NO_FATAL_FAILURE(insertQuarter(score, 0, Fraction(1, 4), ret));
    EXPECT_EQ(editErrorFromRet(ret), EditError::CANNOT_INSERT_TUPLET);
    Measure* m1 = score->firstMeasure();
    EXPECT_EQ(m1->ticks(), Fraction(4, 4));
    EXPECT_EQ(rhythm(m1), "4 4 4 4");

    delete score;
}

TEST_F(Engraving_TupletTests, insertInPartRefusedInTupletOnStaffNotInPart)
{
    // instrument 1: four quarters, with a part; instrument 2: a quarter triplet on beats 1-2
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "twoInstruments.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(enterQuarters(score, 0));
    ASSERT_NO_FATAL_FAILURE(addQuarterTriplet(score, staff2track(1)));
    Score* part = TestUtils::createPart(score, 0);
    ASSERT_TRUE(part);

    // Insert on beat 2 in the part would split the triplet's second note in the main score
    muse::Ret ret;
    ASSERT_NO_FATAL_FAILURE(insertQuarter(part, 0, Fraction(1, 4), ret));
    EXPECT_EQ(editErrorFromRet(ret), EditError::CANNOT_INSERT_TUPLET);
    Measure* m1 = score->firstMeasure();
    EXPECT_EQ(m1->ticks(), Fraction(4, 4));
    EXPECT_EQ(rhythm(m1), "4 4 4 4");
    EXPECT_EQ(rhythm(part->firstMeasure()), "4 4 4 4");

    delete score;
}

TEST_F(Engraving_TupletTests, insertInPartRefusedInTupletUnderMainScoreMMRest)
{
    // instrument 2: a quarter triplet on beats 1-2, with a part; hidden in the main score,
    // where the empty instrument 1 lets a multimeasure rest cover the bar
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "twoInstruments.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(addQuarterTriplet(score, staff2track(1)));
    InputState& is = score->inputState();
    is.setTrack(staff2track(1));
    is.setSegment(score->tick2segment(Fraction(1, 6), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        NoteVal nval(57);
        NoteInput::addPitch(tx, score, nval, false);
    });
    Score* part = TestUtils::createPart(score, 1);
    ASSERT_TRUE(part);
    score->parts().at(1)->setShow(false);
    score->style().set(Sid::createMultiMeasureRests, true);
    score->setLayoutAll();
    score->doLayout();
    ASSERT_TRUE(score->firstMeasure()->mmRest());

    // Insert on the triplet's second note in the part would split the triplet
    const std::string partRhythm = rhythm(part->firstMeasure());
    muse::Ret ret;
    ASSERT_NO_FATAL_FAILURE(insertQuarter(part, 0, Fraction(1, 6), ret));
    EXPECT_EQ(editErrorFromRet(ret), EditError::CANNOT_INSERT_TUPLET);
    EXPECT_EQ(score->firstMeasure()->ticks(), Fraction(4, 4));
    EXPECT_EQ(rhythm(part->firstMeasure()), partRhythm);

    delete score;
}

TEST_F(Engraving_TupletTests, insertMeasureMovesOuterTuplets)
{
    // a quarter triplet made of three eighth triplets, then a half
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_HALF);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        for (int pitch : { 60, 62 }) {
            NoteVal nval(pitch);
            NoteInput::addPitch(tx, score, nval, false);
        }
    });
    auto crAt = [&](const Fraction& tick) {
        Segment* s = score->tick2segment(tick, false, SegmentType::ChordRest);
        return s ? toChordRest(s->element(0)) : nullptr;
    };
    for (const Fraction& tick : { Fraction(0, 1), Fraction(0, 1), Fraction(1, 6), Fraction(2, 6) }) {
        score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
            EditTuplet::addTuplet(tx, score, crAt(tick), Fraction(3, 2), TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET);
        });
    }
    ASSERT_TRUE(crAt(Fraction(0, 1))->tuplet());
    Tuplet* outer = crAt(Fraction(0, 1))->tuplet()->tuplet();
    ASSERT_TRUE(outer);
    for (const DurationElement* element : outer->elements()) {
        ASSERT_TRUE(element->isTuplet());
    }

    // a measure inserted before moves the outer triplet along with the inner ones
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        score->insertMeasure(tx, score->firstMeasure());
    });
    EXPECT_EQ(outer->tick(), Fraction(1, 1));

    // deleting the outer triplet leaves a half rest in its place
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        EditTuplet::deleteTuplet(tx, score, outer, true);
    });
    EXPECT_TRUE(score->sanityCheck());
    ChordRest* rest = crAt(Fraction(1, 1));
    EXPECT_TRUE(rest && rest->isRest() && rest->ticks() == Fraction(1, 2));
    ChordRest* half = crAt(Fraction(3, 2));
    EXPECT_TRUE(half && half->isChord());
    auto insertedMeasureIsRest = [&]() {
        ChordRest* cr = crAt(Fraction(0, 1));
        return cr && cr->isRest() && cr->ticks() == Fraction(1, 1);
    };
    EXPECT_TRUE(insertedMeasureIsRest());

    score->undoRedo(true, nullptr);
    EXPECT_EQ(outer->tick(), Fraction(1, 1));
    EXPECT_TRUE(insertedMeasureIsRest());
    EXPECT_TRUE(score->sanityCheck());
    score->undoRedo(true, nullptr);
    EXPECT_EQ(outer->tick(), Fraction(0, 1));
    EXPECT_TRUE(score->sanityCheck());

    delete score;
}

//-----------------------------------------
//    insertTuplet
//     a tuplet command in Insert input inserts the tuplet's
//     length at the input position, filled with rests
//-----------------------------------------

TEST_F(Engraving_TupletTests, insertTupletInsertsTime)
{
    // [GIVEN] Four quarters, and Insert input on beat 2 with an eighth selected
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(enterQuarters(score, 0));
    ASSERT_NO_FATAL_FAILURE(startInsertInput(score, 0, Fraction(1, 4), DurationType::V_EIGHTH));

    // [WHEN] A triplet is added, the selected duration as its subdivision
    const muse::Ret ret = insertTuplet(score, Fraction(3, 2), /*autoBaseLen*/ true, /*durationAsSubdivision*/ true);

    // [THEN] An eighth triplet of rests is inserted before the second quarter, and input continues on its first rest
    EXPECT_TRUE(ret);
    EXPECT_TRUE(score->sanityCheck());
    Measure* m1 = score->firstMeasure();
    EXPECT_EQ(m1->ticks(), Fraction(5, 4));
    EXPECT_EQ(rhythm(m1), "4 3:2[r8 r8 r8] 4 4 4");
    const InputState& is = score->inputState();
    ASSERT_TRUE(is.cr());
    EXPECT_TRUE(is.cr()->isRest());
    EXPECT_EQ(is.tick(), Fraction(1, 4));
    EXPECT_EQ(score->selection().element(), is.cr());
    EXPECT_EQ(is.duration(), TDuration(DurationType::V_EIGHTH));

    delete score;
}

TEST_F(Engraving_TupletTests, insertTupletCustomRatioNoteValue)
{
    // [GIVEN] Four quarters, and Insert input on beat 2 with a half selected
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(enterQuarters(score, 0));
    ASSERT_NO_FATAL_FAILURE(startInsertInput(score, 0, Fraction(1, 4), DurationType::V_HALF));

    // [WHEN] A 5:4 tuplet is added from the dialog, the selected duration as its length
    const muse::Ret ret = insertTuplet(score, Fraction(5, 4), /*autoBaseLen*/ false, /*durationAsSubdivision*/ false);

    // [THEN] A half's worth of eighth quintuplet rests is inserted, and the eighth becomes the input duration
    EXPECT_TRUE(ret);
    EXPECT_TRUE(score->sanityCheck());
    Measure* m1 = score->firstMeasure();
    EXPECT_EQ(m1->ticks(), Fraction(6, 4));
    EXPECT_EQ(rhythm(m1), "4 5:4[r8 r8 r8 r8 r8] 4 4 4");
    EXPECT_EQ(score->inputState().duration(), TDuration(DurationType::V_EIGHTH));

    delete score;
}

TEST_F(Engraving_TupletTests, insertTupletRatioNotPossible)
{
    // [GIVEN] Four quarters, and Insert input on beat 2 with a quarter selected
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(enterQuarters(score, 0));
    ASSERT_NO_FATAL_FAILURE(startInsertInput(score, 0, Fraction(1, 4), DurationType::V_QUARTER));

    // [WHEN] A 5:3 tuplet is added from the dialog, the selected duration as its length, which 3 doesn't divide
    const muse::Ret ret = insertTuplet(score, Fraction(5, 3), /*autoBaseLen*/ false, /*durationAsSubdivision*/ false);

    // [THEN] It is refused, and nothing is inserted
    EXPECT_EQ(editErrorFromRet(ret), EditError::TUPLET_RATIO_NOT_POSSIBLE);
    Measure* m1 = score->firstMeasure();
    EXPECT_EQ(m1->ticks(), Fraction(4, 4));
    EXPECT_EQ(rhythm(m1), "4 4 4 4");

    delete score;
}

TEST_F(Engraving_TupletTests, insertTupletAtTupletStart)
{
    // [GIVEN] A quarter triplet on beats 1-2, and Insert input on its first note with an eighth selected
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(addQuarterTriplet(score, 0));
    ASSERT_NO_FATAL_FAILURE(startInsertInput(score, 0, Fraction(0, 1), DurationType::V_EIGHTH));

    // [WHEN] A triplet is added, the selected duration as its subdivision
    const muse::Ret ret = insertTuplet(score, Fraction(3, 2), /*autoBaseLen*/ true, /*durationAsSubdivision*/ true);

    // [THEN] The new triplet is inserted before the quarter triplet
    EXPECT_TRUE(ret);
    EXPECT_TRUE(score->sanityCheck());
    Measure* m1 = score->firstMeasure();
    EXPECT_EQ(m1->ticks(), Fraction(5, 4));
    EXPECT_EQ(rhythm(m1), "3:2[r8 r8 r8] 3:2[4 r4 r4] r2");

    delete score;
}

TEST_F(Engraving_TupletTests, insertTupletRefusedInTupletInOtherVoice)
{
    // [GIVEN] Voice 1: four quarters; voice 2: a quarter triplet on beats 1-2; Insert input on beat 2 of voice 1
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(enterQuarters(score, 0));
    ASSERT_NO_FATAL_FAILURE(addQuarterTriplet(score, 1));
    ASSERT_NO_FATAL_FAILURE(startInsertInput(score, 0, Fraction(1, 4), DurationType::V_EIGHTH));

    // [WHEN] A triplet is added, which would split the voice 2 triplet's second note
    const muse::Ret ret = insertTuplet(score, Fraction(3, 2), /*autoBaseLen*/ true, /*durationAsSubdivision*/ true);

    // [THEN] It is refused, and nothing is inserted
    EXPECT_EQ(editErrorFromRet(ret), EditError::CANNOT_INSERT_TUPLET);
    Measure* m1 = score->firstMeasure();
    EXPECT_EQ(m1->ticks(), Fraction(4, 4));
    EXPECT_EQ(rhythm(m1), "4 4 4 4");

    delete score;
}

TEST_F(Engraving_TupletTests, insertTupletMeasureRepeat)
{
    // [GIVEN] Four quarters, a 1-bar repeat in bar 2, and Insert input on the repeat with an eighth selected
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(enterQuarters(score, 0));
    Measure* m2 = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(m2);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        EditMeasureRepeat::addMeasureRepeat(tx, score, m2, 1, 0);
    });
    ASSERT_TRUE(m2->isMeasureRepeatGroup(0));
    ASSERT_NO_FATAL_FAILURE(startInsertInput(score, 0, m2->tick(), DurationType::V_EIGHTH));

    // [WHEN] A triplet is added, the selected duration as its subdivision
    const muse::Ret ret = insertTuplet(score, Fraction(3, 2), /*autoBaseLen*/ true, /*durationAsSubdivision*/ true);

    // [THEN] The repeat is removed first, as when a note is entered, and the triplet is inserted at the start of the bar
    EXPECT_TRUE(ret);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_FALSE(m2->isMeasureRepeatGroup(0));
    EXPECT_EQ(m2->ticks(), Fraction(5, 4));
    EXPECT_EQ(rhythm(m2), "3:2[r8 r8 r8] r4 r2 r4");

    delete score;
}

TEST_F(Engraving_TupletTests, insertTupletBeyondScoreAddsMeasure)
{
    // [GIVEN] A full last bar, and Insert input past the end of the score with a quarter selected
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(fillLastMeasure(score));
    InputState& is = score->inputState();
    is.setNoteEntryMethod(NoteEntryMethod::TIMEWISE);
    Measure* last = score->lastMeasure();
    const size_t measures = score->nmeasures();

    // [WHEN] A triplet is added, the selected duration as its subdivision
    const muse::Ret ret = insertTuplet(score, Fraction(3, 2), /*autoBaseLen*/ true, /*durationAsSubdivision*/ true);

    // [THEN] A new bar starts with a quarter triplet of rests, input continues on its first rest, and the last bar
    // stays as it was
    EXPECT_TRUE(ret);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(last), "4 4 4 4");
    ASSERT_EQ(score->nmeasures(), measures + 1);
    EXPECT_EQ(score->lastMeasure()->ticks(), Fraction(4, 4));
    EXPECT_EQ(rhythm(score->lastMeasure()), "3:2[r4 r4 r4] r2");
    EXPECT_FALSE(is.beyondScore());
    EXPECT_EQ(is.tick(), score->lastMeasure()->tick());
    EXPECT_EQ(score->selection().element(), is.cr());

    delete score;
}

TEST_F(Engraving_TupletTests, insertTupletBeyondScoreDoesNotFit)
{
    // [GIVEN] A full last bar of 4/4, and Insert input past the end of the score with a whole selected
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(fillLastMeasure(score));
    InputState& is = score->inputState();
    is.setNoteEntryMethod(NoteEntryMethod::TIMEWISE);
    is.setDuration(DurationType::V_WHOLE);
    const size_t measures = score->nmeasures();

    // [WHEN] A triplet of wholes is added, longer than a new bar
    const muse::Ret ret = insertTuplet(score, Fraction(3, 2), /*autoBaseLen*/ true, /*durationAsSubdivision*/ true);

    // [THEN] It is refused, and no bar is added
    EXPECT_EQ(editErrorFromRet(ret), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_EQ(score->nmeasures(), measures);
    EXPECT_TRUE(is.beyondScore());

    delete score;
}

TEST_F(Engraving_TupletTests, insertTupletLocalTimeSigRefused)
{
    // [GIVEN] Instrument 2 with a local 2/4 in the first bar of 4/4, holding two quarters,
    // and Insert input on its second quarter with an eighth selected
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "twoInstruments.mscx");
    ASSERT_TRUE(score);
    const track_idx_t track = staff2track(1);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        TimeSig* ts = Factory::createTimeSig(score->dummy());
        ts->setSig(Fraction(2, 4));
        EditTimeSig::addTimeSig(tx, score, score->firstMeasure(), 1, ts, true);
    });
    InputState& is = score->inputState();
    is.setTrack(track);
    is.setSegment(score->firstMeasure()->first(SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        for (int pitch : { 60, 62 }) {
            NoteVal nval(pitch);
            NoteInput::addPitch(tx, score, nval, false);
        }
    });
    Measure* m1 = score->firstMeasure();
    ASSERT_EQ(rhythm(m1, track), "4 4");
    const ChordRest* second = m1->first(SegmentType::ChordRest)->next(SegmentType::ChordRest)->cr(track);
    ASSERT_TRUE(second);
    ASSERT_NO_FATAL_FAILURE(startInsertInput(score, track, second->tick(), DurationType::V_EIGHTH));
    Segment* inputSegment = is.segment();

    // [WHEN] A triplet is added, longer on this staff than the time inserted for it
    const muse::Ret ret = insertTuplet(score, Fraction(3, 2), /*autoBaseLen*/ true, /*durationAsSubdivision*/ true);

    // [THEN] It is refused before any time is inserted: the score and the input position are as they were
    EXPECT_EQ(editErrorFromRet(ret), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(m1->ticks(), Fraction(4, 4));
    EXPECT_EQ(rhythm(m1, track), "4 4");
    EXPECT_EQ(rhythm(m1), "R");
    EXPECT_EQ(is.segment(), inputSegment);

    delete score;
}

TEST_F(Engraving_TupletTests, insertTupletThenInsertNote)
{
    // [GIVEN] An eighth triplet of rests inserted on beat 2 of four quarters
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(enterQuarters(score, 0));
    ASSERT_NO_FATAL_FAILURE(startInsertInput(score, 0, Fraction(1, 4), DurationType::V_EIGHTH));
    ASSERT_TRUE(insertTuplet(score, Fraction(3, 2), /*autoBaseLen*/ true, /*durationAsSubdivision*/ true));

    // [WHEN] A note is inserted
    const muse::Ret ret = score->transactionManager()->transaction(
        TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, score, NoteInputParams { 0 }, false, false);
    });

    // [THEN] It goes before the triplet, as Insert input inserts before the input position
    EXPECT_TRUE(ret);
    EXPECT_TRUE(score->sanityCheck());
    Measure* m1 = score->firstMeasure();
    EXPECT_EQ(m1->ticks(), Fraction(11, 8));
    EXPECT_EQ(rhythm(m1), "4 8 3:2[r8 r8 r8] 4 4 4");

    delete score;
}

TEST_F(Engraving_TupletTests, insertTupletUndo)
{
    // [GIVEN] An eighth triplet of rests inserted on beat 2 of four quarters
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(enterQuarters(score, 0));
    ASSERT_NO_FATAL_FAILURE(startInsertInput(score, 0, Fraction(1, 4), DurationType::V_EIGHTH));
    ASSERT_TRUE(insertTuplet(score, Fraction(3, 2), /*autoBaseLen*/ true, /*durationAsSubdivision*/ true));

    // [WHEN] It is undone
    score->undoRedo(true, nullptr);

    // [THEN] The bar is as it was
    EXPECT_TRUE(score->sanityCheck());
    Measure* m1 = score->firstMeasure();
    EXPECT_EQ(m1->ticks(), Fraction(4, 4));
    EXPECT_EQ(rhythm(m1), "4 4 4 4");

    delete score;
}

//-----------------------------------------
//    addTuplet
//     creates tuplets whose total duration differs from the
//     chord/rest they start at, using addTuplet.mscx:
//      m1: eight eighths, m2: half note + half rest,
//      m3: a 9:8 eighth tuplet, m4: eight eighths
//-----------------------------------------

static ChordRest* chordRestAt(Measure* measure, size_t index)
{
    size_t i = 0;
    for (Segment* s = measure->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        if (i++ == index) {
            return toChordRest(s->element(0));
        }
    }
    return nullptr;
}

static bool addTuplet(ChordRest* cr, const Fraction& ratio, const TDuration& baseLen)
{
    Tuplet* tuplet = nullptr;

    Score* score = cr->score();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Add tuplet"), [&](Transaction& tx) {
        tuplet = EditTuplet::addTuplet(tx, score, cr, ratio, baseLen, TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET);
    });

    return tuplet;
}

TEST_F(Engraving_TupletTests, addTupletLongerThanChordRest)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->measureAtIdx(0);

    // 3 eighths in the time of 5, over the first five eighths of m1
    ASSERT_TRUE(addTuplet(chordRestAt(m1, 0), Fraction(3, 5), DurationType::V_EIGHTH));
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "3:5[8 r8 r8] 8 8 8");

    score->undoRedo(true, nullptr);
    EXPECT_EQ(rhythm(m1), "8 8 8 8 8 8 8 8");
    delete score;
}

TEST_F(Engraving_TupletTests, addTupletShorterThanChordRest)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m2 = score->measureAtIdx(1);

    // an eighth triplet on the half note of m2: the remaining quarter becomes a rest
    ASSERT_TRUE(addTuplet(chordRestAt(m2, 0), Fraction(3, 2), DurationType::V_EIGHTH));
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m2), "3:2[8 r8 r8] r4 r2");

    score->undoRedo(true, nullptr);
    EXPECT_EQ(rhythm(m2), "2 r2");
    delete score;
}

TEST_F(Engraving_TupletTests, addTupletShorterDotted)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m2 = score->measureAtIdx(1);

    // 2 dotted sixteenths in the time of 3 on the half note of m2: the tuplet's 9/32 isn't a
    // single note value, and the remaining 7/32 becomes rests
    TDuration dottedSixteenth(DurationType::V_16TH);
    dottedSixteenth.setDots(1);
    ASSERT_TRUE(addTuplet(chordRestAt(m2, 0), Fraction(2, 3), dottedSixteenth));
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m2), "2:3[16. r16.] r32 r16 r8 r2");

    score->undoRedo(true, nullptr);
    EXPECT_EQ(rhythm(m2), "2 r2");
    delete score;
}

TEST_F(Engraving_TupletTests, addTupletNested)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);

    // 3 eighths in the time of 5, over the last five elements of the 9:8 tuplet in m3 (#18980)
    ASSERT_TRUE(addTuplet(chordRestAt(score->measureAtIdx(2), 4), Fraction(3, 5), DurationType::V_EIGHTH));
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(2)), "9:8[8 8 8 8 3:5[8 r8 r8]]");

    // the nested tuplet survives a save and reload
    ASSERT_TRUE(ScoreRW::saveScore(score, "addTuplet-nested.mscx"));
    delete score;
    score = ScoreRW::readScore("addTuplet-nested.mscx", true);
    ASSERT_TRUE(score);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(2)), "9:8[8 8 8 8 3:5[8 r8 r8]]");
    delete score;
}

TEST_F(Engraving_TupletTests, addTupletKeepsSelection)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->measureAtIdx(0);
    Note* note = toChord(chordRestAt(m1, 7))->upNote();
    score->select(note);
    score->inputState().setDuration(DurationType::V_QUARTER);

    // the caller decides what to select, e.g. addTupletAtInputPosition() selects where input continues
    Tuplet* tuplet = nullptr;
    score->transactionManager()->transaction(TranslatableString::untranslatable("Add tuplet"), [&](Transaction& tx) {
        tuplet = EditTuplet::addTuplet(tx, score, chordRestAt(m1, 0), Fraction(3, 2),
                                       TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET);
    });
    ASSERT_TRUE(tuplet);
    EXPECT_EQ(rhythm(m1), "3:2[16 r16 r16] 8 8 8 8 8 8 8");
    EXPECT_EQ(score->selection().element(), note);
    EXPECT_EQ(score->inputState().duration(), TDuration(DurationType::V_QUARTER));
    delete score;
}

TEST_F(Engraving_TupletTests, addTupletKeepsTabString)
{
    // staff 0 as a guitar TAB staff
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    Staff* staff = score->staff(0);
    staff->setStaffType(Fraction(0, 1), *StaffType::preset(StaffTypes::TAB_6COMMON));
    int strings[] = { 40, 45, 50, 55, 59, 64 };
    staff->part()->instrument()->setStringData(StringData(24, 6, strings));

    // G4 at fret 8 on string 1, not its default string 0 (fret 3): the tuplet's first note keeps it
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    is.setNoteEntryMode(true);
    is.setString(1);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving tuplet tests"), [&](Transaction& tx) {
        NoteInput::addFret(tx, score, 8);
    });
    ASSERT_TRUE(addTuplet(chordRestAt(score->measureAtIdx(0), 0), Fraction(3, 2), DurationType::V_QUARTER));
    const Chord* chord = toChord(chordRestAt(score->measureAtIdx(0), 0));
    ASSERT_TRUE(chord->tuplet());
    EXPECT_EQ(chord->upNote()->string(), 1);
    EXPECT_EQ(chord->upNote()->fret(), 8);

    delete score;
}

// Divides the selected chords/rests, as the tuplet commands do
static std::vector<Tuplet*> addTuplets(Score* score, const Fraction& ratio)
{
    std::vector<Tuplet*> tuplets;
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving tuplet tests"), [&](Transaction& tx) {
        tuplets = EditTuplet::addTuplets(tx, score, ratio, TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET,
                                         /*autoBaseLen*/ true);
    });
    return tuplets;
}

// Adds a second staff to the first staff's part, linked to it or with measure rests
static void addSecondStaff(Score* score, bool linked)
{
    score->startCmd(TranslatableString::untranslatable("Engraving tuplet tests"));
    Staff* staff = score->staff(0);
    Staff* newStaff = Factory::createStaff(staff->part());
    newStaff->setPart(staff->part());
    score->undoInsertStaff(newStaff, 1, /*createRests*/ !linked);
    if (linked) {
        Excerpt::cloneStaff(staff, newStaff);
    }
    score->endCmd();
}

TEST_F(Engraving_TupletTests, addTuplets)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->measureAtIdx(0);

    // 3 eighths, selected from last to first: the tuplets come back in score order
    score->select(toChord(chordRestAt(m1, 5))->upNote(), SelectType::SINGLE);
    score->select(toChord(chordRestAt(m1, 2))->upNote(), SelectType::ADD);
    score->select(toChord(chordRestAt(m1, 0))->upNote(), SelectType::ADD);
    const std::vector<Tuplet*> tuplets = addTuplets(score, Fraction(3, 2));
    ASSERT_EQ(tuplets.size(), 3);
    EXPECT_EQ(tuplets[0]->tick(), Fraction(0, 1));
    EXPECT_EQ(tuplets[1]->tick(), Fraction(1, 4));
    EXPECT_EQ(tuplets[2]->tick(), Fraction(5, 8));
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "3:2[16 r16 r16] 8 3:2[16 r16 r16] 8 8 3:2[16 r16 r16] 8 8");

    // the start of the first tuplet is selected, and its note value becomes the input duration
    EXPECT_TRUE(score->selection().isSingle());
    EXPECT_EQ(score->selection().element(), toChord(tuplets[0]->elements().front())->upNote());
    EXPECT_EQ(score->inputState().duration(), TDuration(DurationType::V_16TH));

    score->undoRedo(true, nullptr);
    EXPECT_EQ(rhythm(m1), "8 8 8 8 8 8 8 8");

    delete score;
}

TEST_F(Engraving_TupletTests, addTupletsKeepsRange)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->measureAtIdx(0);

    score->select(chordRestAt(m1, 0), SelectType::RANGE);
    score->select(chordRestAt(m1, 1), SelectType::RANGE);
    ASSERT_EQ(score->selection().chordRests().size(), 2);
    EXPECT_EQ(addTuplets(score, Fraction(3, 2)).size(), 2);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "3:2[16 r16 r16] 3:2[16 r16 r16] 8 8 8 8 8 8");

    const Selection& selection = score->selection();
    EXPECT_TRUE(selection.isRange());
    EXPECT_EQ(selection.tickStart(), Fraction(0, 1));
    EXPECT_EQ(selection.tickEnd(), Fraction(1, 4));
    EXPECT_EQ(selection.staffStart(), 0);
    EXPECT_EQ(selection.staffEnd(), 1);
    EXPECT_EQ(score->selection().chordRests().size(), 6);

    delete score;
}

TEST_F(Engraving_TupletTests, addTupletsRangeAcrossStaves)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    addSecondStaff(score, /*linked*/ false);
    Measure* m1 = score->measureAtIdx(0);

    // the first 2 eighths of m1 and the measure rest below them
    score->selection().setRange(chordRestAt(m1, 0)->segment(), chordRestAt(m1, 2)->segment(), 0, 2);
    score->selection().updateSelectedElements();
    ASSERT_EQ(score->selection().chordRests().size(), 3);
    const std::vector<Tuplet*> tuplets = addTuplets(score, Fraction(3, 2));
    EXPECT_TRUE(score->sanityCheck());

    // score order: by tick, then by track
    ASSERT_EQ(tuplets.size(), 3);
    EXPECT_EQ(tuplets[0]->tick(), Fraction(0, 1));
    EXPECT_EQ(tuplets[0]->staffIdx(), 0);
    EXPECT_EQ(tuplets[1]->tick(), Fraction(0, 1));
    EXPECT_EQ(tuplets[1]->staffIdx(), 1);
    EXPECT_EQ(tuplets[2]->tick(), Fraction(1, 8));
    EXPECT_EQ(tuplets[2]->staffIdx(), 0);

    const Selection& selection = score->selection();
    EXPECT_TRUE(selection.isRange());
    EXPECT_EQ(selection.tickStart(), Fraction(0, 1));
    EXPECT_EQ(selection.tickEnd(), Fraction(1, 4));
    EXPECT_EQ(selection.staffStart(), 0);
    EXPECT_EQ(selection.staffEnd(), 2);

    delete score;
}

TEST_F(Engraving_TupletTests, addTupletsTooShort)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->measureAtIdx(0);

    score->startCmd(TranslatableString::untranslatable("Engraving tuplet tests"));
    score->changeCRlen(chordRestAt(m1, 1), TDuration(DurationType::V_1024TH));
    score->endCmd();
    const std::string rhythmBefore = rhythm(m1);

    // a 1024th can't be divided, so nothing is, not even the eighth selected with it
    score->select(chordRestAt(m1, 0), SelectType::SINGLE);
    score->select(chordRestAt(m1, 1), SelectType::ADD);
    std::vector<Tuplet*> tuplets;
    const muse::Ret ret
        = score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving tuplet tests"), [&](Transaction& tx) {
        tuplets = EditTuplet::addTuplets(tx, score, Fraction(3, 2), TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET,
                                         /*autoBaseLen*/ true);
    });
    EXPECT_TRUE(tuplets.empty());
    EXPECT_EQ(editErrorFromRet(ret), EditError::TUPLET_NOTE_VALUE_TOO_SHORT);
    EXPECT_EQ(rhythm(m1), rhythmBefore);

    delete score;
}

TEST_F(Engraving_TupletTests, addTupletsLinkedStaff)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    addSecondStaff(score, /*linked*/ true);
    Measure* m1 = score->measureAtIdx(0);

    // the first eighth of m1 on both staves: one tuplet, which the linked staff gets too
    Segment* first = m1->first(SegmentType::ChordRest);
    score->select(first->cr(0), SelectType::RANGE);
    score->select(first->cr(VOICES), SelectType::RANGE);
    ASSERT_EQ(score->selection().chordRests().size(), 2);
    EXPECT_EQ(addTuplets(score, Fraction(3, 2)).size(), 1);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "3:2[16 r16 r16] 8 8 8 8 8 8 8");

    const Tuplet* linkedTuplet = first->cr(VOICES)->tuplet();
    ASSERT_TRUE(linkedTuplet);
    EXPECT_EQ(linkedTuplet->ratio(), Fraction(3, 2));
    EXPECT_FALSE(linkedTuplet->tuplet());
    EXPECT_EQ(linkedTuplet->elements().size(), 3);
    EXPECT_TRUE(score->selection().isRange());
    EXPECT_EQ(score->selection().staffEnd(), 2);

    delete score;
}

TEST_F(Engraving_TupletTests, canAddTuplet)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);

    const TDuration eighth(DurationType::V_EIGHTH);

    // fits exactly up to the barline
    EXPECT_TRUE(EditTuplet::canAddTuplet(chordRestAt(score->measureAtIdx(3), 3), Fraction(3, 5), eighth));
    // would cross the barline
    EXPECT_FALSE(EditTuplet::canAddTuplet(chordRestAt(score->measureAtIdx(3), 4), Fraction(3, 5), eighth));
    // fits exactly up to the end of the parent tuplet
    EXPECT_TRUE(EditTuplet::canAddTuplet(chordRestAt(score->measureAtIdx(2), 4), Fraction(3, 5), eighth));
    // would cross the end of the parent tuplet
    EXPECT_FALSE(EditTuplet::canAddTuplet(chordRestAt(score->measureAtIdx(2), 5), Fraction(3, 5), eighth));
    // invalid ratio
    EXPECT_FALSE(EditTuplet::canAddTuplet(chordRestAt(score->measureAtIdx(0), 0), Fraction(0, 5), eighth));

    delete score;
}

TEST_F(Engraving_TupletTests, canAddTupletInEmptyVoice)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);

    // halfway through m1, where voice 2 is empty
    const Segment* segment = chordRestAt(score->measureAtIdx(0), 4)->segment();
    ASSERT_FALSE(segment->cr(1));

    // fits exactly up to the barline
    EXPECT_TRUE(EditTuplet::canAddTuplet(segment, 1, Fraction(3, 2), DurationType::V_QUARTER));
    // would cross the barline
    EXPECT_FALSE(EditTuplet::canAddTuplet(segment, 1, Fraction(3, 2), DurationType::V_HALF));
    // with a chord/rest in the track, the same as for that chord/rest: would cross the barline
    EXPECT_FALSE(EditTuplet::canAddTuplet(chordRestAt(score->measureAtIdx(3), 4)->segment(), 0, Fraction(3, 5), DurationType::V_EIGHTH));
    // invalid ratio
    EXPECT_FALSE(EditTuplet::canAddTuplet(segment, 1, Fraction(0, 2), DurationType::V_QUARTER));
    // no track
    EXPECT_FALSE(EditTuplet::canAddTuplet(segment, muse::nidx, Fraction(3, 2), DurationType::V_QUARTER));

    delete score;
}

TEST_F(Engraving_TupletTests, canAddTupletInEmptyVoiceDotted)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);

    TDuration dottedEighth(DurationType::V_EIGHTH);
    dottedEighth.setDots(1);
    TDuration doubleDottedEighth(DurationType::V_EIGHTH);
    doubleDottedEighth.setDots(2);

    // halfway through m1, where voice 2 is empty
    const Segment* segment = chordRestAt(score->measureAtIdx(0), 4)->segment();
    // 3 dotted eighths in the time of 2: 3/8 fits
    EXPECT_TRUE(EditTuplet::canAddTuplet(segment, 1, Fraction(3, 2), dottedEighth));
    // 2 dotted eighths in the time of 3: 9/16 would cross the barline
    EXPECT_FALSE(EditTuplet::canAddTuplet(segment, 1, Fraction(2, 3), dottedEighth));
    // 3 double-dotted eighths in the time of 2: 7/16 fits
    EXPECT_TRUE(EditTuplet::canAddTuplet(segment, 1, Fraction(3, 2), doubleDottedEighth));
    // 2 double-dotted eighths in the time of 3: 21/32 would cross the barline
    EXPECT_FALSE(EditTuplet::canAddTuplet(segment, 1, Fraction(2, 3), doubleDottedEighth));

    delete score;
}

TEST_F(Engraving_TupletTests, canAddTupletInsideLongerChordRest)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->measureAtIdx(0);

    // voice 2 of m1: 3 quarter rests in the time of 2 over the first half
    Segment* first = m1->first(SegmentType::ChordRest);
    score->startCmd(TranslatableString::untranslatable("Engraving tuplet tests"));
    score->expandVoice(first, 1);
    score->endCmd();
    ASSERT_TRUE(first->cr(1));
    ASSERT_TRUE(addTuplet(first->cr(1), Fraction(3, 2), DurationType::V_QUARTER));

    // the second eighth of m1, inside the first rest of that tuplet
    const Segment* segment = m1->findSegment(SegmentType::ChordRest, Fraction(1, 8));
    ASSERT_TRUE(segment);
    ASSERT_FALSE(segment->cr(1));

    // 3 eighths in the time of 2 fit in the tuplet
    EXPECT_TRUE(EditTuplet::canAddTuplet(segment, 1, Fraction(3, 2), DurationType::V_EIGHTH));
    // 4 quarters in the time of 3 would cross the end of the tuplet, though not the barline
    EXPECT_FALSE(EditTuplet::canAddTuplet(segment, 1, Fraction(4, 3), DurationType::V_QUARTER));

    delete score;
}

TEST_F(Engraving_TupletTests, tupletEndTick)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);

    const TDuration eighth(DurationType::V_EIGHTH);

    // 3 eighths in the time of 2, from the start of m1
    EXPECT_EQ(EditTuplet::tupletEndTick(chordRestAt(score->measureAtIdx(0), 0), Fraction(3, 2), eighth), Fraction(1, 4));
    // 3 eighths in the time of 5, from halfway through m1: it ends after the barline
    EXPECT_EQ(EditTuplet::tupletEndTick(chordRestAt(score->measureAtIdx(0), 4), Fraction(3, 5), eighth), Fraction(9, 8));
    // 3 eighths in the time of 5 in the 9:8 tuplet of m3: it ends with the 9:8 tuplet
    EXPECT_EQ(EditTuplet::tupletEndTick(chordRestAt(score->measureAtIdx(2), 4), Fraction(3, 5), eighth), score->measureAtIdx(2)->endTick());

    delete score;
}

TEST_F(Engraving_TupletTests, tupletEndTickDotted)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);

    TDuration dottedEighth(DurationType::V_EIGHTH);
    dottedEighth.setDots(1);
    TDuration doubleDottedEighth(DurationType::V_EIGHTH);
    doubleDottedEighth.setDots(2);

    // from the start of m1
    ChordRest* first = chordRestAt(score->measureAtIdx(0), 0);
    // 2 dotted eighths in the time of 3: 9/16
    EXPECT_EQ(EditTuplet::tupletEndTick(first, Fraction(2, 3), dottedEighth), Fraction(9, 16));
    // 2 double-dotted eighths in the time of 3: 21/32
    EXPECT_EQ(EditTuplet::tupletEndTick(first, Fraction(2, 3), doubleDottedEighth), Fraction(21, 32));

    delete score;
}

// Adds tuplets that use the selected durations as the subdivision, as the tuplet commands do
static std::vector<Tuplet*> addTupletsWithSelectedDurations(Score* score, const Fraction& ratio, muse::Ret* ret = nullptr)
{
    std::vector<Tuplet*> tuplets;
    const muse::Ret result
        = score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving tuplet tests"), [&](Transaction& tx) {
        tuplets = EditTuplet::addTuplets(tx, score, ratio, TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET,
                                         /*autoBaseLen*/ true, TupletSelectedDuration::SUBDIVISION);
    });
    if (ret) {
        *ret = result;
    } else {
        EXPECT_TRUE(result);
    }
    return tuplets;
}

// The error addTupletsWithSelectedDurations() fails with, checking that it changes nothing
static std::optional<EditError> addTupletsWithSelectedDurationsError(Score* score, const Fraction& ratio)
{
    muse::Ret ret;
    EXPECT_TRUE(addTupletsWithSelectedDurations(score, ratio, &ret).empty());
    return editErrorFromRet(ret);
}

TEST_F(Engraving_TupletTests, addTupletsWithSelectedDurations)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->measureAtIdx(0);

    // the first 3 eighths of m1: the first tuplet replaces the second eighth, so it gets no tuplet of its own
    score->select(chordRestAt(m1, 0), SelectType::SINGLE);
    score->select(chordRestAt(m1, 1), SelectType::ADD);
    score->select(chordRestAt(m1, 2), SelectType::ADD);
    EXPECT_EQ(addTupletsWithSelectedDurations(score, Fraction(3, 2)).size(), 2);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "3:2[8 r8 r8] 3:2[8 r8 r8] 8 8 8 8");

    // the start of the first tuplet is selected
    EXPECT_EQ(score->selection().element(), toChord(chordRestAt(m1, 0))->upNote());
    EXPECT_EQ(score->inputState().duration(), TDuration(DurationType::V_EIGHTH));

    score->undoRedo(true, nullptr);
    EXPECT_EQ(rhythm(m1), "8 8 8 8 8 8 8 8");

    delete score;
}

TEST_F(Engraving_TupletTests, addTupletsWithSelectedDurationsInRange)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->measureAtIdx(0);

    // a range of 1 eighth
    score->select(chordRestAt(m1, 0), SelectType::RANGE);
    EXPECT_EQ(addTupletsWithSelectedDurations(score, Fraction(3, 2)).size(), 1);
    EXPECT_EQ(rhythm(m1), "3:2[8 r8 r8] 8 8 8 8 8 8");

    // the range grows to the end of the tuplet
    EXPECT_TRUE(score->selection().isRange());
    EXPECT_EQ(score->selection().tickStart(), Fraction(0, 1));
    EXPECT_EQ(score->selection().tickEnd(), Fraction(1, 4));

    score->undoRedo(true, nullptr);
    EXPECT_EQ(rhythm(m1), "8 8 8 8 8 8 8 8");

    // a range of 3 eighths: the first tuplet replaces the second eighth, and the third gets a tuplet that ends after
    // the range
    score->select(chordRestAt(m1, 0), SelectType::RANGE);
    score->select(chordRestAt(m1, 2), SelectType::RANGE);
    EXPECT_EQ(addTupletsWithSelectedDurations(score, Fraction(3, 2)).size(), 2);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "3:2[8 r8 r8] 3:2[8 r8 r8] 8 8 8 8");
    EXPECT_EQ(score->selection().tickEnd(), Fraction(1, 2));

    score->undoRedo(true, nullptr);
    EXPECT_EQ(rhythm(m1), "8 8 8 8 8 8 8 8");

    // the whole measure: a tuplet on every other eighth
    score->select(chordRestAt(m1, 0), SelectType::RANGE);
    score->select(chordRestAt(m1, 7), SelectType::RANGE);
    EXPECT_EQ(addTupletsWithSelectedDurations(score, Fraction(3, 2)).size(), 4);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "3:2[8 r8 r8] 3:2[8 r8 r8] 3:2[8 r8 r8] 3:2[8 r8 r8]");

    delete score;
}

TEST_F(Engraving_TupletTests, addTupletsWithSelectedDurationsNoSpace)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->measureAtIdx(0);

    // the last eighth's tuplet would cross the barline: nothing fits
    score->select(chordRestAt(m1, 7), SelectType::SINGLE);
    EXPECT_EQ(addTupletsWithSelectedDurationsError(score, Fraction(3, 2)), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_EQ(rhythm(m1), "8 8 8 8 8 8 8 8");

    // the first one fits, the last one is left out
    score->select(chordRestAt(m1, 0), SelectType::SINGLE);
    score->select(chordRestAt(m1, 7), SelectType::ADD);
    EXPECT_EQ(addTupletsWithSelectedDurations(score, Fraction(3, 2)).size(), 1);
    EXPECT_EQ(rhythm(m1), "3:2[8 r8 r8] 8 8 8 8 8 8");

    score->undoRedo(true, nullptr);

    // would cross the end of the 9:8 tuplet of m3
    Measure* m3 = score->measureAtIdx(2);
    score->select(chordRestAt(m3, 8), SelectType::SINGLE);
    EXPECT_EQ(addTupletsWithSelectedDurationsError(score, Fraction(3, 2)), EditError::NO_SPACE_FOR_TUPLET);

    delete score;
}

TEST_F(Engraving_TupletTests, addTupletsWithSelectedDurationsInRangeNoSpace)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->measureAtIdx(0);

    TDuration dottedHalf(DurationType::V_HALF);
    dottedHalf.setDots(1);
    score->startCmd(TranslatableString::untranslatable("Engraving tuplet tests"));
    score->changeCRlen(chordRestAt(m1, 0), dottedHalf);
    score->endCmd();
    ASSERT_EQ(rhythm(m1), "2. 8 8");

    // 3 dotted halves in the time of 2 don't fit, so they replace nothing: the next eighth gets its tuplet
    score->select(chordRestAt(m1, 0), SelectType::RANGE);
    score->select(chordRestAt(m1, 2), SelectType::RANGE);
    EXPECT_EQ(addTupletsWithSelectedDurations(score, Fraction(3, 2)).size(), 1);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "2. 3:2[8 r8 r8]");

    score->undoRedo(true, nullptr);
    EXPECT_EQ(rhythm(m1), "2. 8 8");

    // a dotted half and a quarter: neither tuplet fits
    score->startCmd(TranslatableString::untranslatable("Engraving tuplet tests"));
    score->changeCRlen(chordRestAt(m1, 1), TDuration(DurationType::V_QUARTER));
    score->endCmd();
    ASSERT_EQ(rhythm(m1), "2. 4");
    score->select(chordRestAt(m1, 0), SelectType::RANGE);
    score->select(chordRestAt(m1, 1), SelectType::RANGE);
    EXPECT_EQ(addTupletsWithSelectedDurationsError(score, Fraction(3, 2)), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_EQ(rhythm(m1), "2. 4");

    delete score;
}

TEST_F(Engraving_TupletTests, addTupletsWithSelectedDurationsRangeAcrossStaves)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    addSecondStaff(score, /*linked*/ false);
    Measure* m1 = score->measureAtIdx(0);

    // m1 on both staves: the eighths of the first staff get a tuplet on every other eighth, and the measure rest of the
    // second staff is left as it is
    score->selection().setRange(chordRestAt(m1, 0)->segment(), chordRestAt(score->measureAtIdx(1), 0)->segment(), 0, 2);
    score->selection().updateSelectedElements();
    const std::vector<Tuplet*> tuplets = addTupletsWithSelectedDurations(score, Fraction(3, 2));
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "3:2[8 r8 r8] 3:2[8 r8 r8] 3:2[8 r8 r8] 3:2[8 r8 r8]");
    EXPECT_TRUE(m1->first(SegmentType::ChordRest)->cr(VOICES)->durationType().isMeasure());

    ASSERT_EQ(tuplets.size(), 4);
    for (const Tuplet* tuplet : tuplets) {
        EXPECT_EQ(tuplet->staffIdx(), 0);
    }

    delete score;
}

TEST_F(Engraving_TupletTests, addTupletsWithSelectedDurationsMeasureRest)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->measureAtIdx(0);

    // a measure rest has no duration to use as the subdivision, so it gets no tuplet, alone or in a range
    score->select(chordRestAt(m1, 0), SelectType::SINGLE);
    EXPECT_EQ(addTupletsWithSelectedDurationsError(score, Fraction(3, 2)), EditError::NO_SPACE_FOR_TUPLET);

    score->select(chordRestAt(m1, 0), SelectType::RANGE);
    score->select(chordRestAt(score->measureAtIdx(1), 0), SelectType::RANGE);
    EXPECT_EQ(addTupletsWithSelectedDurationsError(score, Fraction(3, 2)), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_EQ(rhythm(m1), "R");
    EXPECT_EQ(rhythm(score->measureAtIdx(1)), "R");

    // with the selected duration as the tuplet length, each is divided
    EXPECT_EQ(addTuplets(score, Fraction(3, 2)).size(), 2);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "3:2[r2 r2 r2]");
    EXPECT_EQ(rhythm(score->measureAtIdx(1)), "3:2[r2 r2 r2]");

    delete score;
}

TEST_F(Engraving_TupletTests, addTupletsWithSelectedDurationsLinkedStaff)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    addSecondStaff(score, /*linked*/ true);
    Measure* m1 = score->measureAtIdx(0);

    // the first eighth of m1 on both staves: the tuplet on the first staff replaces the linked one
    Segment* first = m1->first(SegmentType::ChordRest);
    score->select(first->cr(0), SelectType::RANGE);
    score->select(first->cr(VOICES), SelectType::RANGE);
    ASSERT_EQ(score->selection().chordRests().size(), 2);
    EXPECT_EQ(addTupletsWithSelectedDurations(score, Fraction(3, 2)).size(), 1);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "3:2[8 r8 r8] 8 8 8 8 8 8");

    const Tuplet* linkedTuplet = first->cr(VOICES)->tuplet();
    ASSERT_TRUE(linkedTuplet);
    EXPECT_EQ(linkedTuplet->ratio(), Fraction(3, 2));
    EXPECT_FALSE(linkedTuplet->tuplet());
    EXPECT_EQ(linkedTuplet->elements().size(), 3);

    delete score;
}

TEST_F(Engraving_TupletTests, addTupletsWithSelectedDurationsDotted)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->measureAtIdx(0);

    TDuration dottedQuarter(DurationType::V_QUARTER);
    dottedQuarter.setDots(1);
    score->startCmd(TranslatableString::untranslatable("Engraving tuplet tests"));
    score->changeCRlen(chordRestAt(m1, 0), dottedQuarter);
    score->endCmd();
    ASSERT_EQ(rhythm(m1), "4. 8 8 8 8 8");

    // 3 dotted quarters in the time of 2 end at 3/4: the eighth at 3/8 gets no tuplet of its own
    score->select(chordRestAt(m1, 0), SelectType::SINGLE);
    score->select(chordRestAt(m1, 1), SelectType::ADD);
    score->select(chordRestAt(m1, 4), SelectType::ADD);
    EXPECT_EQ(addTupletsWithSelectedDurations(score, Fraction(3, 2)).size(), 2);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "3:2[4. r4. r4.] 3:2[8 r8 r8]");

    score->undoRedo(true, nullptr);
    EXPECT_EQ(rhythm(m1), "4. 8 8 8 8 8");

    // 2 dotted quarters in the time of 3: 9/8 would cross the barline
    score->select(chordRestAt(m1, 0), SelectType::SINGLE);
    EXPECT_EQ(addTupletsWithSelectedDurationsError(score, Fraction(2, 3)), EditError::NO_SPACE_FOR_TUPLET);

    delete score;
}

TEST_F(Engraving_TupletTests, addTupletsWithSelectedDurationsDoubleDotted)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    Measure* m2 = score->measureAtIdx(1);

    TDuration doubleDottedQuarter(DurationType::V_QUARTER);
    doubleDottedQuarter.setDots(2);
    score->startCmd(TranslatableString::untranslatable("Engraving tuplet tests"));
    score->changeCRlen(chordRestAt(m2, 0), doubleDottedQuarter);
    score->endCmd();
    ASSERT_EQ(rhythm(m2), "4.. r16 r2");

    // 3 double-dotted quarters in the time of 2 end at 7/8: the 16th rest at 7/16 gets no tuplet of its own
    score->select(chordRestAt(m2, 0), SelectType::SINGLE);
    score->select(chordRestAt(m2, 1), SelectType::ADD);
    EXPECT_EQ(addTupletsWithSelectedDurations(score, Fraction(3, 2)).size(), 1);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m2), "3:2[4.. r4.. r4..] r8");

    score->undoRedo(true, nullptr);
    EXPECT_EQ(rhythm(m2), "4.. r16 r2");

    // 2 double-dotted quarters in the time of 3: 21/16 would cross the barline
    score->select(chordRestAt(m2, 0), SelectType::SINGLE);
    EXPECT_EQ(addTupletsWithSelectedDurationsError(score, Fraction(2, 3)), EditError::NO_SPACE_FOR_TUPLET);

    delete score;
}

TEST_F(Engraving_TupletTests, conventionalTupletDenominator)
{
    // duplet to nonuplet: 2:3, 3:2, 4:3, 5:4, 6:4, 7:4, 8:6, 9:8
    const std::vector<std::pair<int, int> > ratios = { { 2, 3 }, { 3, 2 }, { 4, 3 }, { 5, 4 }, { 6, 4 }, { 7, 4 }, { 8, 6 }, { 9, 8 } };
    for (const auto& [numerator, denominator] : ratios) {
        EXPECT_EQ(Tuplet::conventionalTupletDenominator(numerator), denominator) << numerator;
    }
    EXPECT_EQ(Tuplet::conventionalTupletDenominator(0), 0);
}

//-----------------------------------------
//    deleteTupletSelection
//     deleting a tuplet selects the rest that replaces it
//-----------------------------------------
TEST_F(Engraving_TupletTests, deleteTupletSelection)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "tuplet1.mscx");
    ASSERT_TRUE(score);
    Measure* m2 = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(m2 && m2 != score->lastMeasure());

    // a triplet from the first chord of bar 2
    ChordRest* first = m2->first(SegmentType::ChordRest)->cr(0);
    ASSERT_TRUE(first && first->isChord());
    ASSERT_TRUE(createTuplet(3, first));
    Tuplet* tuplet = m2->first(SegmentType::ChordRest)->cr(0)->tuplet();
    ASSERT_TRUE(tuplet);
    Fraction tupletTick = tuplet->tick();

    score->select(tuplet);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving tuplet tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
    });

    ChordRest* selected = score->selection().firstChordRest();
    ASSERT_TRUE(selected);
    EXPECT_TRUE(selected->isRest());
    EXPECT_EQ(selected->measure(), m2);
    EXPECT_EQ(selected->tick(), tupletTick);
    EXPECT_FALSE(selected->tuplet());
    delete score;
}

//-----------------------------------------
//    deleteNestedTupletSelection
//     deleting a nested tuplet selects the rest that replaces it
//     in the outer tuplet
//-----------------------------------------
TEST_F(Engraving_TupletTests, deleteNestedTupletSelection)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "nestedTuplets_lengthen.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->firstMeasure();
    ASSERT_EQ(rhythm(m1), "9:8[8 8 8 3:2[8 8 8] 8 8 8 8]");

    // the nested triplet starts on the 4th chord
    Segment* s = m1->first(SegmentType::ChordRest);
    for (int i = 0; i < 3; ++i) {
        s = s->next(SegmentType::ChordRest);
    }
    Tuplet* nested = s->cr(0)->tuplet();
    ASSERT_TRUE(nested && nested->tuplet());
    Tuplet* outer = nested->tuplet();
    Fraction nestedTick = nested->tick();

    score->select(nested);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving tuplet tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
    });

    EXPECT_EQ(rhythm(m1), "9:8[8 8 8 r4 8 8 8 8]");
    ChordRest* selected = score->selection().firstChordRest();
    ASSERT_TRUE(selected);
    EXPECT_TRUE(selected->isRest());
    EXPECT_EQ(selected->tick(), nestedTick);
    EXPECT_EQ(selected->tuplet(), outer);
    delete score;
}

TEST_F(Engraving_TupletTests, removeTimeMovesLaterTuplets)
{
    // four quarters, the second made into an eighth triplet
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        for (int pitch : { 60, 62, 64, 65 }) {
            NoteVal nval(pitch);
            NoteInput::addPitch(tx, score, nval, false);
        }
    });
    Measure* m1 = score->firstMeasure();
    auto crAt = [&](const Fraction& tick) {
        Segment* s = m1->findSegment(SegmentType::ChordRest, tick);
        return s ? toChordRest(s->element(0)) : nullptr;
    };
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        EditTuplet::addTuplet(tx, score, crAt(Fraction(1, 4)), Fraction(3, 2), TupletNumberType::SHOW_NUMBER,
                              TupletBracketType::AUTO_BRACKET);
    });
    Tuplet* tuplet = crAt(Fraction(1, 4))->tuplet();
    ASSERT_TRUE(tuplet);

    // removing the first quarter moves the triplet to beat 1
    score->select(toChord(crAt(Fraction(0, 1)))->upNote());
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        score->cmdTimeDelete(tx);
    });
    EXPECT_TRUE(score->sanityCheck());
    ASSERT_EQ(rhythm(m1), "3:2[8 r8 r8] 4 4");
    EXPECT_EQ(tuplet->tick(), Fraction(0, 1));

    score->undoRedo(true, nullptr);
    EXPECT_EQ(tuplet->tick(), Fraction(1, 4));
    score->undoRedo(false, nullptr);
    EXPECT_EQ(tuplet->tick(), Fraction(0, 1));

    // deleting the triplet leaves a rest in its place
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        EditTuplet::deleteTuplet(tx, score, tuplet, true);
    });
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "r4 4 4");

    delete score;
}

TEST_F(Engraving_TupletTests, removeInsertedTimeMovesNestedTupletsBack)
{
    // quarter, a quarter triplet starting with an eighth triplet, quarter
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        for (DurationType duration : { DurationType::V_QUARTER, DurationType::V_HALF, DurationType::V_QUARTER }) {
            is.setDuration(duration);
            NoteVal nval(60);
            NoteInput::addPitch(tx, score, nval, false);
        }
    });
    Measure* m1 = score->firstMeasure();
    auto crAt = [&](const Fraction& tick) {
        Segment* s = m1->findSegment(SegmentType::ChordRest, tick);
        return s ? toChordRest(s->element(0)) : nullptr;
    };
    for (int i = 0; i < 2; ++i) {
        score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
            EditTuplet::addTuplet(tx, score, crAt(Fraction(1, 4)), Fraction(3, 2), TupletNumberType::SHOW_NUMBER,
                                  TupletBracketType::AUTO_BRACKET);
        });
    }
    ASSERT_EQ(rhythm(m1), "4 3:2[ 3:2[8 r8 r8] r4 r4] 4");
    Tuplet* inner = crAt(Fraction(1, 4))->tuplet();
    ASSERT_TRUE(inner && inner->tuplet());
    Tuplet* outer = inner->tuplet();

    // Insert adds a quarter on beat 1, then removing it moves both tuplets back to beat 2
    is.setNoteEntryMethod(NoteEntryMethod::TIMEWISE);
    is.setSegment(m1->first(SegmentType::ChordRest));
    score->select(toChord(crAt(Fraction(0, 1)))->upNote());
    is.setTrack(0);
    is.setDuration(DurationType::V_QUARTER);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, score, NoteInputParams { 0 }, false, false);
    });
    ASSERT_EQ(rhythm(m1), "4 4 3:2[ 3:2[8 r8 r8] r4 r4] 4");
    ASSERT_EQ(outer->tick(), Fraction(2, 4));
    is.setNoteEntryMode(false);
    score->select(toChord(crAt(Fraction(0, 1)))->upNote());
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        score->cmdTimeDelete(tx);
    });
    EXPECT_TRUE(score->sanityCheck());
    ASSERT_EQ(rhythm(m1), "4 3:2[ 3:2[8 r8 r8] r4 r4] 4");
    EXPECT_EQ(outer->tick(), Fraction(1, 4));
    EXPECT_EQ(inner->tick(), Fraction(1, 4));

    // deleting the outer triplet leaves a rest in its place
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        EditTuplet::deleteTuplet(tx, score, outer, true);
    });
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1), "4 r4 r4 4");

    delete score;
}

//-----------------------------------------
//    addNestedTriplets
//     fills a half note's length at the start of a bar with a quarter triplet
//     of three eighth triplets, the given pitches in each,
//     and returns the outer triplet
//-----------------------------------------

static Tuplet* addNestedTriplets(Measure* measure, const std::vector<int>& pitches)
{
    Score* score = measure->score();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction&) {
        score->setNoteRest(measure->first(SegmentType::ChordRest), 0, NoteVal(pitches[0]), Fraction(1, 2));
    });
    if (!addTuplet(chordRestAt(measure, 0), Fraction(3, 2), DurationType::V_QUARTER)) {
        ADD_FAILURE() << "quarter triplet not added";
        return nullptr;
    }
    for (size_t i = 0; i < 9; i += 3) {
        if (!addTuplet(chordRestAt(measure, i), Fraction(3, 2), DurationType::V_EIGHTH)) {
            ADD_FAILURE() << "eighth triplet not added at element " << i;
            return nullptr;
        }
    }
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction&) {
        for (size_t i = 0; i < 9; ++i) {
            score->setNoteRest(chordRestAt(measure, i)->segment(), 0, NoteVal(pitches[i % 3]), Fraction(1, 8));
        }
    });
    const std::string expected = "3:2[ 3:2[8 8 8] 3:2[8 8 8] 3:2[8 8 8]]";
    const std::string result = rhythm(measure);
    if (result.substr(0, expected.size()) != expected) {
        ADD_FAILURE() << "unexpected rhythm: " << result;
        return nullptr;
    }
    return chordRestAt(measure, 0)->tuplet()->tuplet();
}

static void changeProperty(EngravingItem* item, Pid pid, const PropertyValue& value)
{
    item->score()->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction&) {
        item->undoChangeProperty(pid, value);
    });
}

//-----------------------------------------
//    nestedTupletsAvoidEachOther
//     an outer tuplet's bracket or lone number clears
//     the brackets of the tuplets nested inside it
//-----------------------------------------

TEST_F(Engraving_TupletTests, nestedTupletsAvoidEachOther)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    // E4 F4 G4: stems up, all tuplets above
    Measure* m1 = score->firstMeasure();
    Tuplet* outer = addNestedTriplets(m1, { 64, 65, 67 });
    ASSERT_TRUE(outer);

    // nested tuplets with a bracket and no number
    for (DurationElement* e : outer->elements()) {
        changeProperty(toTuplet(e), Pid::NUMBER_TYPE, int(TupletNumberType::NO_TEXT));
        changeProperty(toTuplet(e), Pid::BRACKET_TYPE, int(TupletBracketType::SHOW_BRACKET));
    }
    auto expectOuterClear = [&]() {
        const Shape outerShape = outer->shape().translated(outer->pagePos());
        for (const DurationElement* e : outer->elements()) {
            const Tuplet* inner = toTuplet(e);
            EXPECT_TRUE(inner->hasBracket());
            EXPECT_FALSE(outerShape.intersects(inner->shape().translated(inner->pagePos())));
        }
    };

    // the outer tuplet with a bracket and no number
    changeProperty(outer, Pid::NUMBER_TYPE, int(TupletNumberType::NO_TEXT));
    changeProperty(outer, Pid::BRACKET_TYPE, int(TupletBracketType::SHOW_BRACKET));
    ASSERT_TRUE(outer->hasBracket());
    expectOuterClear();

    // the outer tuplet with a number and no bracket
    changeProperty(outer, Pid::NUMBER_TYPE, int(TupletNumberType::SHOW_NUMBER));
    changeProperty(outer, Pid::BRACKET_TYPE, int(TupletBracketType::SHOW_NO_BRACKET));
    ASSERT_FALSE(outer->hasBracket());
    ASSERT_TRUE(outer->number());
    expectOuterClear();

    delete score;
}

// moves to the staff below the chords from index `from` up to, but not including, index `to`
static void moveToStaffBelow(Measure* measure, size_t from, size_t to)
{
    Score* score = measure->score();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        for (size_t i = from; i < to; ++i) {
            EditCrossStaff::moveDown(tx, score, chordRestAt(measure, i));
        }
    });
}

// writes an eighth note over the rest at `index` and joins its beam to the previous chord's
static void addEighthJoinedToBeam(Measure* measure, size_t index, int pitch)
{
    Score* score = measure->score();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction&) {
        score->setNoteRest(chordRestAt(measure, index)->segment(), 0, NoteVal(pitch), Fraction(1, 8));
    });
    score->select(chordRestAt(measure, index), SelectType::SINGLE);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        EditBeam::setBeamMode(tx, score, BeamMode::MID);
    });
}

//-----------------------------------------
//    nestedTupletsOuterBracketInvisible
//     invisible nested tuplets don't give the outer tuplet a bracket
//-----------------------------------------

TEST_F(Engraving_TupletTests, nestedTupletsOuterBracketInvisible)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    // E4 F4 G4: stems up, all nine notes under one beam
    Tuplet* outer = addNestedTriplets(score->firstMeasure(), { 64, 65, 67 });
    ASSERT_TRUE(outer);
    ASSERT_TRUE(outer->hasBracket());

    for (DurationElement* e : outer->elements()) {
        changeProperty(toTuplet(e), Pid::VISIBLE, false);
    }
    EXPECT_FALSE(outer->hasBracket());

    delete score;
}

//-----------------------------------------
//    nestedTupletsOuterBracketCrossStaff
//     where a nested note is cross-staff, the nested tuplets
//     don't give the outer tuplet a bracket
//-----------------------------------------

TEST_F(Engraving_TupletTests, nestedTupletsOuterBracketCrossStaff)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    addSecondStaff(score, false);
    // D4 E4 F4: stems up, all nine notes under one beam
    Measure* m1 = score->firstMeasure();
    Tuplet* outer = addNestedTriplets(m1, { 62, 64, 65 });
    ASSERT_TRUE(outer);

    // the second and third nested triplets moved to the staff below, still above their notes
    moveToStaffBelow(m1, 3, 9);
    ASSERT_TRUE(outer->cross());
    ASSERT_EQ(toChord(chordRestAt(m1, 0))->beam(), toChord(chordRestAt(m1, 8))->beam());
    ASSERT_TRUE(outer->isUp());
    ASSERT_TRUE(toTuplet(outer->elements().at(2))->isUp());
    EXPECT_FALSE(outer->hasBracket());

    delete score;
}

//-----------------------------------------
//    nestedTupletsOuterDirectionCrossStaffGroup
//     where any note of a nested group is cross-staff, a tuplet in it without cross-staff notes
//     doesn't take its side from its nested chords
//-----------------------------------------

TEST_F(Engraving_TupletTests, nestedTupletsOuterDirectionCrossStaffGroup)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    addSecondStaff(score, false);
    // three levels: a half-note triplet whose first two notes are quarter triplets of eighth triplets,
    // the first one D4 E4 F4, the second one D5 E5 F5 with its own beam: stems down
    Measure* m1 = score->firstMeasure();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction&) {
        score->setNoteRest(m1->first(SegmentType::ChordRest), 0, NoteVal(62), Fraction(1, 1));
    });
    ASSERT_TRUE(addTuplet(chordRestAt(m1, 0), Fraction(3, 2), DurationType::V_HALF));
    for (size_t start : { size_t(0), size_t(9) }) {
        ASSERT_TRUE(addTuplet(chordRestAt(m1, start), Fraction(3, 2), DurationType::V_QUARTER));
        for (size_t i = start; i < start + 9; i += 3) {
            ASSERT_TRUE(addTuplet(chordRestAt(m1, i), Fraction(3, 2), DurationType::V_EIGHTH));
        }
    }
    const int pitches[] = { 62, 64, 65, 74, 76, 77 };
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction&) {
        for (size_t i = 0; i < 18; ++i) {
            score->setNoteRest(chordRestAt(m1, i)->segment(), 0, NoteVal(pitches[i % 3 + (i < 9 ? 0 : 3)]), Fraction(1, 8));
        }
    });
    ASSERT_EQ(rhythm(m1), "3:2[ 3:2[ 3:2[8 8 8] 3:2[8 8 8] 3:2[8 8 8]] 3:2[ 3:2[8 8 8] 3:2[8 8 8] 3:2[8 8 8]] r2]");
    score->select(chordRestAt(m1, 9), SelectType::SINGLE);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        EditBeam::setBeamMode(tx, score, BeamMode::BEGIN);
    });
    const Tuplet* second = toTuplet(chordRestAt(m1, 0)->topTuplet()->elements().at(1));
    ASSERT_FALSE(second->isUp());

    // only the first note of the group moved to the staff below: the second quarter triplet goes above,
    // although its stems are still down and its beam isn't cross-staff
    moveToStaffBelow(m1, 0, 1);
    ASSERT_FALSE(second->cross());
    ASSERT_FALSE(toChord(chordRestAt(m1, 9))->up());
    ASSERT_FALSE(toChord(chordRestAt(m1, 9))->beam()->cross());
    EXPECT_TRUE(second->isUp());

    delete score;
}

//-----------------------------------------
//    nestedTupletsOuterDirectionCrossStaffBeam
//     where a nested group is under a cross-staff beam, the outer tuplet
//     doesn't take its side from its nested chords
//-----------------------------------------

TEST_F(Engraving_TupletTests, nestedTupletsOuterDirectionCrossStaffBeam)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    addSecondStaff(score, false);
    // D4 E4 F4: stems up
    Measure* m1 = score->firstMeasure();
    Tuplet* outer = addNestedTriplets(m1, { 62, 64, 65 });
    ASSERT_TRUE(outer);
    ASSERT_TRUE(outer->isUp());

    // a G4 beamed to the group and moved to the staff below: no note of the group is cross-staff, but the
    // cross-staff beam turns its stems down, and the outer tuplet stays above
    addEighthJoinedToBeam(m1, 9, 67);
    moveToStaffBelow(m1, 9, 10);
    ASSERT_FALSE(outer->cross());
    const Beam* beam = toChord(chordRestAt(m1, 0))->beam();
    ASSERT_TRUE(beam);
    ASSERT_EQ(beam, toChord(chordRestAt(m1, 9))->beam());
    ASSERT_TRUE(beam->cross());
    ASSERT_FALSE(toChord(chordRestAt(m1, 0))->up());
    EXPECT_TRUE(outer->isUp());

    delete score;
}

//-----------------------------------------
//    nestedTupletsOppositeSideVoiceAfter
//     the style still applies where another voice
//     starts only after the outer tuplet
//-----------------------------------------

TEST_F(Engraving_TupletTests, nestedTupletsOppositeSideVoiceAfter)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    // E4 F4 G4: stems up, in the first half of the bar
    Measure* m1 = score->firstMeasure();
    Tuplet* outer = addNestedTriplets(m1, { 64, 65, 67 });
    ASSERT_TRUE(outer);

    // a note in voice 2 in the second half, and no voice 2 rests before it
    Segment* afterTuplets = m1->findSegment(SegmentType::ChordRest, m1->tick() + outer->ticks());
    ASSERT_TRUE(afterTuplets);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction&) {
        score->undoChangeStyleVal(Sid::tupletNestedOppositeSide, true);
        score->setNoteRest(afterTuplets, 1, NoteVal(60), Fraction(1, 4));
    });
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction&) {
        for (Segment* s = m1->first(SegmentType::ChordRest); s != afterTuplets; s = s->next(SegmentType::ChordRest)) {
            if (EngravingItem* rest = s->element(1)) {
                score->deleteItem(rest);
            }
        }
    });
    ASSERT_TRUE(m1->hasVoices(0));
    ASSERT_FALSE(m1->hasVoices(0, outer->tick(), outer->ticks()));

    EXPECT_TRUE(outer->isUp());
    for (const DurationElement* e : outer->elements()) {
        EXPECT_FALSE(toTuplet(e)->isUp());
    }

    delete score;
}

//! A measure of four quarters
static Measure* measureWithQuarters(MasterScore* score)
{
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
    is.setDuration(DurationType::V_QUARTER);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        for (int i = 0; i < 4; ++i) {
            NoteVal nval(60);
            NoteInput::addPitch(tx, score, nval, false);
        }
    });
    return score->firstMeasure();
}

//! A tuplet that cannot be created is reported through the error, for the caller to show it
TEST_F(Engraving_TupletTests, addTuplet_RatioNotPossible_ReportsTheError)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = measureWithQuarters(score);
    ChordRest* quarter = toChordRest(m1->first(SegmentType::ChordRest)->element(0));

    //! [WHEN] A quarter is divided by 3, which gives no note value (1/12)...
    Tuplet* tuplet = nullptr;
    const muse::Ret ret = score->transactionManager()->transaction(
        TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        tuplet = EditTuplet::addTuplet(tx, score, quarter, Fraction(7, 3), TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET);
    });

    //! [THEN] ...there is no tuplet, and the error tells why
    EXPECT_FALSE(tuplet);
    EXPECT_EQ(editErrorFromRet(ret), EditError::TUPLET_RATIO_NOT_POSSIBLE);
    EXPECT_EQ(rhythm(m1), "4 4 4 4");

    delete score;
}

// Halves cr and the rests this leaves, up to a 1024th that ends where cr ended
static ChordRest* shortenToLast1024th(ChordRest* cr)
{
    Score* score = cr->score();
    const Fraction endTick = cr->endTick();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Tuplet tests"), [&](Transaction&) {
        while (cr->durationType() != TDuration(DurationType::V_1024TH)) {
            score->changeCRlen(cr, cr->ticks() / 2);
            cr = score->tick2segment(cr->endTick(), false, SegmentType::ChordRest)->cr(cr->track());
        }
    });
    EXPECT_EQ(cr->endTick(), endTick);
    return cr;
}

// Re-pitch input at cr, with a quarter chosen: adding a triplet fails and changes nothing
static void checkNoSpaceForInputTuplet(MasterScore* score, ChordRest* cr)
{
    EngravingItem* selected = cr->isChord() ? static_cast<EngravingItem*>(toChord(cr)->upNote()) : cr;
    score->select(selected);
    InputState& is = score->inputState();
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::REPITCH);
    is.setTrack(cr->track());
    is.setSegment(cr->segment());
    is.setDuration(DurationType::V_QUARTER);

    Measure* measure = cr->measure();
    const std::string rhythmBefore = rhythm(measure);
    const std::string nextRhythmBefore = rhythm(measure->nextMeasure());

    Tuplet* tuplet = nullptr;
    const muse::Ret ret = score->transactionManager()->transaction(
        TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        tuplet = EditTuplet::addTupletAtInputPosition(tx, score, Fraction(3, 2), TupletNumberType::SHOW_NUMBER,
                                                      TupletBracketType::AUTO_BRACKET, /*autoBaseLen*/ true);
    });

    EXPECT_FALSE(tuplet);
    EXPECT_EQ(editErrorFromRet(ret), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_EQ(rhythm(measure), rhythmBefore);
    EXPECT_EQ(rhythm(measure->nextMeasure()), nextRhythmBefore);
    EXPECT_EQ(score->selection().element(), selected);
    EXPECT_TRUE(score->sanityCheck());
}

TEST_F(Engraving_TupletTests, addTupletAtInputPosition_NoSpaceBeforeBarline_ReportsTheError)
{
    //! [GIVEN] An eighth right before a barline: a quarter there would continue in the next measure
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    ChordRest* lastEighth = chordRestAt(score->firstMeasure(), 7);

    checkNoSpaceForInputTuplet(score, lastEighth);
    //! [GIVEN] The same with a 1024th
    checkNoSpaceForInputTuplet(score, shortenToLast1024th(lastEighth));

    delete score;
}

TEST_F(Engraving_TupletTests, addTupletAtInputPosition_NoSpaceInTuplet_ReportsTheError)
{
    //! [GIVEN] The last note of a tuplet: a quarter doesn't fit there
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "addTuplet.mscx");
    ASSERT_TRUE(score);
    ChordRest* lastInTuplet = chordRestAt(score->measureAtIdx(2), 8);
    ASSERT_TRUE(lastInTuplet->tuplet());
    ASSERT_LT(lastInTuplet->ticks(), Fraction(1, 4));

    checkNoSpaceForInputTuplet(score, lastInTuplet);
    //! [GIVEN] The same with a 1024th
    checkNoSpaceForInputTuplet(score, shortenToLast1024th(lastInTuplet));

    delete score;
}

TEST_F(Engraving_TupletTests, addTuplet_NoSpace_ReportsTheError)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = measureWithQuarters(score);
    ChordRest* lastQuarter = toChordRest(m1->last(SegmentType::ChordRest)->element(0));

    //! [WHEN] A half note triplet starts on the last quarter of the measure...
    Tuplet* tuplet = nullptr;
    const muse::Ret ret = score->transactionManager()->transaction(
        TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        tuplet = EditTuplet::addTuplet(tx, score, lastQuarter, Fraction(3, 2), TDuration(DurationType::V_QUARTER),
                                       TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET);
    });

    //! [THEN] ...there is no tuplet, and the error tells why
    EXPECT_FALSE(tuplet);
    EXPECT_EQ(editErrorFromRet(ret), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_EQ(rhythm(m1), "4 4 4 4");

    delete score;
}

//-----------------------------------------
//    pending tuplets
//     in By duration and Rhythm input, a tuplet waits for the
//     next duration, in an empty 4/4 score
//-----------------------------------------

static MasterScore* pendingTupletScore(NoteEntryMethod method = NoteEntryMethod::BY_DURATION)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "empty.mscx");
    if (!score) {
        return nullptr;
    }
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    is.setNotes({ NoteVal(60) });
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(method);
    return score;
}

// like a triplet command in By duration or Rhythm input
static void setPendingTriplet(Score* score, bool durationAsSubdivision)
{
    InputState& is = score->inputState();
    PendingTuplet pending = tupletCommand(Fraction(3, 2), /*autoBaseLen*/ true, durationAsSubdivision);
    pending.tick = is.tick();
    pending.track = is.track();
    pending.beyondScore = is.beyondScore();
    is.setPendingTuplet(pending);
}

static muse::Ret pressDuration(Score* score, DurationType duration)
{
    return score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
        NoteInput::setDuration(tx, score, duration);
    });
}

// a click on the staff in note input, at line `line` of staff 0
static muse::Ret clickNote(Score* score, const Fraction& tick, int line, bool beyondScore = false)
{
    Position pos;
    pos.segment = score->tick2segment(tick, false, SegmentType::ChordRest);
    pos.staffIdx = 0;
    pos.line = line;
    pos.beyondScore = beyondScore;
    return score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
        NoteInput::putNote(tx, score, pos, false);
    });
}

TEST_F(Engraving_TupletTests, pendingTupletNoteValue)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // triplet, eighth: an eighth triplet with the note first
        setPendingTriplet(score, true);
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8 r8 r8] r4 r2");
        EXPECT_FALSE(is.pendingTuplet());
        EXPECT_EQ(is.tick(), Fraction(1, 12));
        EXPECT_EQ(is.duration().type(), DurationType::V_EIGHTH);

        pressDuration(score, DurationType::V_EIGHTH);
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8 8 8] r4 r2");

        // undoing the first note takes the tuplet away too, and the tuplet waits again
        score->undoRedo(true, nullptr);
        score->undoRedo(true, nullptr);
        score->undoRedo(true, nullptr);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
        EXPECT_TRUE(is.pendingTupletHere());

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletUndoAfterEscape)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // after Escape, undoing the first note doesn't bring the tuplet back
        setPendingTriplet(score, true);
        for (int i = 0; i < 3; ++i) {
            pressDuration(score, DurationType::V_EIGHTH);
        }
        is.forgetPendingTuplets();
        for (int i = 0; i < 3; ++i) {
            score->undoRedo(true, nullptr);
        }
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
        EXPECT_FALSE(is.pendingTuplet());

        // a tuplet that waits after Escape comes back
        setPendingTriplet(score, true);
        pressDuration(score, DurationType::V_EIGHTH);
        score->undoRedo(true, nullptr);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
        EXPECT_TRUE(is.pendingTupletHere());

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletUndoAfterCancelAndRedo)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        setPendingTriplet(score, true);
        pressDuration(score, DurationType::V_EIGHTH);
        score->undoRedo(true, nullptr);
        ASSERT_TRUE(is.pendingTupletHere());

        // the next undo only cancels the wait
        is.setPendingTuplet(std::nullopt);

        // after a redo, undo brings the wait back
        score->undoRedo(false, nullptr);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8 r8 r8] r4 r2");
        score->undoRedo(true, nullptr);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
        EXPECT_TRUE(is.pendingTupletHere());

        // but not after Escape
        is.forgetPendingTuplets();
        is.setPendingTuplet(std::nullopt);
        score->undoRedo(false, nullptr);
        score->undoRedo(true, nullptr);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
        EXPECT_FALSE(is.pendingTuplet());

        delete score;
    }
}

// like a tuplet command in By duration or Rhythm input, for any ratio
static void setPendingTuplet(Score* score, const Fraction& ratio, bool durationAsSubdivision)
{
    setPendingTriplet(score, durationAsSubdivision);
    InputState& is = score->inputState();
    PendingTuplet pending = *is.pendingTuplet();
    pending.ratio = ratio;
    is.setPendingTuplet(pending);
}

TEST_F(Engraving_TupletTests, pendingTupletRatios)
{
    struct Case {
        Fraction ratio;
        bool durationAsSubdivision;
        DurationType duration;
        int dots;
        std::string expected;
        DurationType inputDuration;
    };
    const std::vector<Case> cases {
        // triplet, half: three quarters in the time of a half
        { Fraction(3, 2), false, DurationType::V_HALF, 0, "3:2[4 r4 r4] r2", DurationType::V_QUARTER },
        // quintuplet, sixteenth: five sixteenths in the time of four
        { Fraction(5, 4), true, DurationType::V_16TH, 0, "5:4[16 r16 r16 r16 r16] r4 r2", DurationType::V_16TH },
        // quintuplet, quarter: a quarter divided into five
        { Fraction(5, 4), false, DurationType::V_QUARTER, 0, "5:4[16 r16 r16 r16 r16] r4 r2", DurationType::V_16TH },
        // duplet, eighth: two eighths in the time of three
        { Fraction(2, 3), true, DurationType::V_EIGHTH, 0, "2:3[8 r8] r8 r2", DurationType::V_EIGHTH },
        // duplet, dotted quarter: a dotted quarter divided into two
        { Fraction(2, 3), false, DurationType::V_QUARTER, 1, "2:3[8 r8] r8 r2", DurationType::V_EIGHTH },
    };
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        for (const Case& c : cases) {
            MasterScore* score = pendingTupletScore(method);
            ASSERT_TRUE(score);
            InputState& is = score->inputState();

            is.setDots(c.dots);
            setPendingTuplet(score, c.ratio, c.durationAsSubdivision);
            pressDuration(score, c.duration);
            EXPECT_TRUE(score->sanityCheck());
            EXPECT_EQ(rhythm(score->measureAtIdx(0)), c.expected);
            EXPECT_FALSE(is.pendingTuplet());
            EXPECT_EQ(is.duration().type(), c.inputDuration);
            EXPECT_EQ(is.duration().dots(), 0);

            delete score;
        }
    }
}

TEST_F(Engraving_TupletTests, pendingTupletRest)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        setPendingTriplet(score, true);
        is.setRest(true);
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[r8 r8 r8] r4 r2");
        EXPECT_FALSE(is.pendingTuplet());
        EXPECT_EQ(is.tick(), Fraction(1, 12));

        // notes after the rest go into the tuplet
        is.setRest(false);
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[r8 8 r8] r4 r2");

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletMixedDurations)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);

        // triplet, eighth, then a quarter fills the tuplet, and the next eighth comes after it
        setPendingTriplet(score, true);
        pressDuration(score, DurationType::V_EIGHTH);
        pressDuration(score, DurationType::V_QUARTER);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8 4] r4 r2");
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8 4] 8 r8 r2");

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletDoesNotFit)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // a quarter on beat 4, then a quarter triplet would cross the barline
        pressDuration(score, DurationType::V_HALF);
        pressDuration(score, DurationType::V_QUARTER);
        setPendingTriplet(score, true);
        EXPECT_EQ(editErrorFromRet(pressDuration(score, DurationType::V_QUARTER)), EditError::NO_SPACE_FOR_TUPLET);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "2 4 r4");
        EXPECT_TRUE(is.pendingTupletHere());
        EXPECT_EQ(is.duration().type(), DurationType::V_QUARTER);

        // a rest neither
        is.setRest(true);
        pressDuration(score, DurationType::V_QUARTER);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "2 4 r4");
        EXPECT_TRUE(is.pendingTupletHere());
        is.setRest(false);

        // an eighth triplet fits
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "2 4 3:2[8 r8 r8]");

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletCannotDivide)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // 7:6 dividing a quarter: a quarter can't be divided into six, so nothing is entered and it keeps waiting
        setPendingTuplet(score, Fraction(7, 6), false);
        PendingTuplet pending = *is.pendingTuplet();
        pending.autoBaseLen = false;
        is.setPendingTuplet(pending);
        EXPECT_EQ(editErrorFromRet(pressDuration(score, DurationType::V_QUARTER)), EditError::TUPLET_RATIO_NOT_POSSIBLE);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
        EXPECT_TRUE(is.pendingTupletHere());

        // the same for a click
        EXPECT_EQ(editErrorFromRet(clickNote(score, Fraction(0, 1), 1)), EditError::TUPLET_RATIO_NOT_POSSIBLE);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
        EXPECT_TRUE(is.pendingTupletHere());

        // a dotted quarter can: seven sixteenths in the time of six
        is.setDots(1);
        pressDuration(score, DurationType::V_QUARTER);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "7:6[16 r16 r16 r16 r16 r16 r16] r8 r2");

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletPitchAlreadyInChord)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // a triplet waiting on the second of three eighths, whose pitch is the input pitch: the eighth is the
        // triplet's first note, and it's selected, so that the status bar describes it
        for (int i = 0; i < 3; ++i) {
            pressDuration(score, DurationType::V_EIGHTH);
        }
        is.setSegment(score->tick2segment(Fraction(1, 8), false, SegmentType::ChordRest));
        setPendingTriplet(score, true);
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "8 3:2[8 r8 r8] r8 r2");
        const ChordRest* first = chordRestAt(score->measureAtIdx(0), 1);
        ASSERT_TRUE(first && first->isChord() && first->tuplet());
        const EngravingItem* selected = score->selection().element();
        ASSERT_TRUE(selected && selected->isNote());
        EXPECT_EQ(toNote(selected)->chord(), first);
        EXPECT_EQ(is.tick(), Fraction(5, 24));
        // Alt+letter and T act on the triplet's first chord
        EXPECT_EQ(is.lastSegment(), first->segment());

        // a click with the pitch that's already there goes the same way
        is.setDuration(DurationType::V_EIGHTH);
        clickNote(score, Fraction(1, 1), 1);
        is.setSegment(score->tick2segment(Fraction(1, 1), false, SegmentType::ChordRest));
        setPendingTriplet(score, true);
        clickNote(score, Fraction(1, 1), 1);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(1)), "3:2[8 r8 r8] r4 r2");
        const ChordRest* clicked = chordRestAt(score->measureAtIdx(1), 0);
        ASSERT_TRUE(clicked && clicked->isChord() && clicked->tuplet());
        EXPECT_EQ(score->selection().element(), toChord(clicked)->upNote());

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletMovedAway)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // moving the input position cancels the tuplet: the duration enters a plain note
        setPendingTriplet(score, true);
        is.setSegment(score->tick2segment(Fraction(1, 1), false, SegmentType::ChordRest));
        EXPECT_FALSE(is.pendingTupletHere());
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_EQ(rhythm(score->measureAtIdx(1)), "8 r8 r4 r2");
        EXPECT_FALSE(is.pendingTuplet());

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletFollowsDottedPreviousNote)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // dotting the previous note moves the input position: the tuplet waits there instead
        pressDuration(score, DurationType::V_QUARTER);
        pressDuration(score, DurationType::V_QUARTER);
        setPendingTriplet(score, true);
        const EngravingItem* secondNote = toChord(chordRestAt(score->measureAtIdx(0), 1))->upNote();
        ASSERT_EQ(score->selection().element(), secondNote);
        score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
            NoteInput::toggleDots(tx, score, 1, true /*toggleForSelectionOnly*/);
        });
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "4 4. r8 r4");
        EXPECT_EQ(is.tick(), Fraction(5, 8));
        EXPECT_TRUE(is.pendingTupletHere());

        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "4 4. 3:2[8 r8 r8] r8");

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletBeyondScore)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // past the last measure, the tuplet goes in a new measure
        const size_t measures = score->nmeasures();
        is.setSegment(score->lastMeasure()->first(SegmentType::ChordRest));
        is.setBeyondScore(true);
        setPendingTriplet(score, true);
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_TRUE(score->sanityCheck());
        ASSERT_EQ(score->nmeasures(), measures + 1);
        EXPECT_EQ(rhythm(score->lastMeasure()), "3:2[8 r8 r8] r4 r2");

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletBeyondShortLastMeasure)
{
    MasterScore* score = pendingTupletScore();
    ASSERT_TRUE(score);
    InputState& is = score->inputState();

    // a last measure of 1/4 in 4/4: the new measure is a whole 4/4 measure
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving tuplet tests"), [&](Transaction&) {
        score->lastMeasure()->adjustToLen(Fraction(1, 4));
    });
    ASSERT_EQ(score->lastMeasure()->ticks(), Fraction(1, 4));

    // a quarter-note triplet doesn't fit in the last measure, but fits in the new one
    const size_t measures = score->nmeasures();
    is.setSegment(score->lastMeasure()->first(SegmentType::ChordRest));
    is.setBeyondScore(true);
    setPendingTriplet(score, true);
    pressDuration(score, DurationType::V_QUARTER);
    EXPECT_TRUE(score->sanityCheck());
    ASSERT_EQ(score->nmeasures(), measures + 1);
    EXPECT_EQ(rhythm(score->lastMeasure()), "3:2[4 r4 r4] r2");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletBeyondLocalTimeSig)
{
    MasterScore* score = pendingTupletScore();
    ASSERT_TRUE(score);
    InputState& is = score->inputState();

    // a local 3/4 in the last measure: the new measure is 3/4 on this staff too
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving tuplet tests"), [&](Transaction& tx) {
        TimeSig* ts = Factory::createTimeSig(score->dummy());
        ts->setSig(Fraction(3, 4));
        EditTimeSig::addTimeSig(tx, score, score->lastMeasure(), 0, ts, true);
    });

    // a half-note triplet doesn't fit in 3/4: refused, no measure added, and the tuplet still waits
    const size_t measures = score->nmeasures();
    is.setSegment(score->lastMeasure()->first(SegmentType::ChordRest));
    is.setBeyondScore(true);
    setPendingTriplet(score, true);
    EXPECT_EQ(editErrorFromRet(pressDuration(score, DurationType::V_HALF)), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(score->nmeasures(), measures);
    EXPECT_TRUE(is.pendingTupletHere());

    // a quarter-note triplet fits
    pressDuration(score, DurationType::V_QUARTER);
    EXPECT_TRUE(score->sanityCheck());
    ASSERT_EQ(score->nmeasures(), measures + 1);
    EXPECT_EQ(rhythm(score->lastMeasure()), "3:2[4 r4 r4] r4");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNested)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // a quarter triplet on beats 1 and 2
        setPendingTriplet(score, true);
        for (int i = 0; i < 3; ++i) {
            pressDuration(score, DurationType::V_QUARTER);
        }
        ASSERT_EQ(rhythm(score->measureAtIdx(0)), "3:2[4 4 4] r2");

        // on its last quarter, another quarter triplet doesn't fit: nothing is entered, it keeps waiting
        is.setSegment(score->tick2segment(Fraction(1, 3), false, SegmentType::ChordRest));
        setPendingTriplet(score, true);
        EXPECT_EQ(editErrorFromRet(pressDuration(score, DurationType::V_QUARTER)), EditError::NO_SPACE_FOR_TUPLET);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[4 4 4] r2");
        EXPECT_TRUE(is.pendingTupletHere());

        // on its second quarter, an eighth triplet replaces it
        is.setSegment(score->tick2segment(Fraction(1, 6), false, SegmentType::ChordRest));
        setPendingTriplet(score, true);
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[4 3:2[8 r8 r8] 4] r2");
        EXPECT_EQ(is.tick(), Fraction(2, 9));

        delete score;
    }
}

// quarters in voice 2, as after a switch to voice 1: the selection is in voice 2, and voice 1 has an
// input position on every beat
static void enterVoice2Quarters(Score* score)
{
    InputState& is = score->inputState();
    is.setTrack(1);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    for (int i = 0; i < 4; ++i) {
        pressDuration(score, DurationType::V_QUARTER);
    }
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
}

TEST_F(Engraving_TupletTests, pendingTupletOtherVoiceSelected)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // the tuplet and its first note go in the input voice
        enterVoice2Quarters(score);
        setPendingTriplet(score, true);
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8 r8 r8] r4 r2");
        EXPECT_EQ(is.track(), 0);
        EXPECT_EQ(is.tick(), Fraction(1, 12));

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletInsideLongerChordRest)
{
    // the tuplet waits on beat 2, inside a half note or rest: it shortens it, as a plain note does
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        for (bool rest : { false, true }) {
            for (DurationType duration : { DurationType::V_EIGHTH, DurationType::V_QUARTER }) {
                MasterScore* score = pendingTupletScore(method);
                ASSERT_TRUE(score);
                InputState& is = score->inputState();

                is.setRest(rest);
                pressDuration(score, DurationType::V_HALF);
                is.setRest(false);
                enterVoice2Quarters(score);
                is.setSegment(score->tick2segment(Fraction(1, 4), false, SegmentType::ChordRest));
                ASSERT_FALSE(is.cr());

                setPendingTriplet(score, true);
                pressDuration(score, duration);
                EXPECT_TRUE(score->sanityCheck());
                const std::string first = rest ? "r4" : "4";
                if (duration == DurationType::V_EIGHTH) {
                    EXPECT_EQ(rhythm(score->measureAtIdx(0)), first + " 3:2[8 r8 r8] r2");
                    EXPECT_EQ(is.tick(), Fraction(1, 3));
                } else {
                    EXPECT_EQ(rhythm(score->measureAtIdx(0)), first + " 3:2[4 r4 r4] r4");
                    EXPECT_EQ(is.tick(), Fraction(5, 12));
                }
                EXPECT_FALSE(is.pendingTuplet());
                EXPECT_EQ(is.track(), 0);

                delete score;
            }
        }
    }
}

TEST_F(Engraving_TupletTests, pendingTupletInsideLongerChordRestInTuplet)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // a quarter triplet on beats 1 and 2
        setPendingTriplet(score, true);
        for (int i = 0; i < 3; ++i) {
            pressDuration(score, DurationType::V_QUARTER);
        }
        enterVoice2Quarters(score);
        ASSERT_EQ(rhythm(score->measureAtIdx(0)), "3:2[4 4 4] r2");

        // the tuplet waits on beat 2, inside the second quarter: it fits up to the end of the quarter triplet
        is.setSegment(score->tick2segment(Fraction(1, 4), false, SegmentType::ChordRest));
        ASSERT_FALSE(is.cr());
        setPendingTriplet(score, true);
        EXPECT_EQ(editErrorFromRet(pressDuration(score, DurationType::V_QUARTER)), EditError::NO_SPACE_FOR_TUPLET);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[4 4 4] r2");
        EXPECT_TRUE(is.pendingTupletHere());
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[4 8 3:2[8 r8 r8] 8] r2");
        EXPECT_FALSE(is.pendingTuplet());

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletDrums)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "tupletDrums.mscx");
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);

    // a snare (voice 1) takes the tuplet
    is.setNotes({ NoteVal(38) });
    setPendingTriplet(score, true);
    pressDuration(score, DurationType::V_EIGHTH);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8 r8 r8] r4 r2");

    // a bass drum (voice 2) takes it to its own voice: no empty tuplet in voice 1
    auto crAt = [score](const Fraction& tick, track_idx_t track) -> const ChordRest* {
        const Segment* s = score->tick2segment(tick, false, SegmentType::ChordRest);
        return s ? toChordRest(s->element(track)) : nullptr;
    };
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(1, 2), false, SegmentType::ChordRest));
    is.setNotes({ NoteVal(36) });
    setPendingTriplet(score, true);
    pressDuration(score, DurationType::V_EIGHTH);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_FALSE(is.pendingTuplet());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8 r8 r8] r4 r2");
    const ChordRest* bassDrum = crAt(Fraction(1, 2), 1);
    ASSERT_TRUE(bassDrum && bassDrum->isChord() && bassDrum->tuplet());
    EXPECT_EQ(bassDrum->tuplet()->ratio(), Fraction(3, 2));
    EXPECT_EQ(toChord(bassDrum)->upNote()->pitch(), 36);
    EXPECT_EQ(is.track(), 1);
    EXPECT_EQ(is.tick(), Fraction(7, 12));

    // where the tuplet doesn't fit, a snare is refused, and so is a bass drum in its own voice: it keeps waiting there
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(1, 2), false, SegmentType::ChordRest));
    setPendingTriplet(score, true);
    is.setNotes({ NoteVal(38) });
    EXPECT_EQ(editErrorFromRet(pressDuration(score, DurationType::V_HALF)), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8 r8 r8] r4 r2");
    EXPECT_TRUE(is.pendingTupletHere());
    is.setNotes({ NoteVal(36) });
    EXPECT_EQ(editErrorFromRet(pressDuration(score, DurationType::V_HALF)), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_TRUE(is.pendingTupletHere());
    EXPECT_EQ(is.track(), 1);

    // and back: a snare takes it to voice 1
    is.setNotes({ NoteVal(38) });
    pressDuration(score, DurationType::V_EIGHTH);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_FALSE(is.pendingTuplet());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8 r8 r8] r4 3:2[8 r8 r8] r4");
    EXPECT_EQ(is.track(), 0);

    // picking a drum while the tuplet waits, as in By duration input: the tuplet goes with it, at the same tick
    is.setSegment(score->tick2segment(Fraction(1, 1), false, SegmentType::ChordRest));
    setPendingTriplet(score, true);
    is.moveToDrumVoice(1);
    EXPECT_TRUE(is.pendingTupletHere());
    EXPECT_EQ(is.track(), 1);
    EXPECT_EQ(is.tick(), Fraction(1, 1));
    is.moveToDrumVoice(0);
    EXPECT_TRUE(is.pendingTupletHere());
    EXPECT_EQ(is.track(), 0);

    // the voice a tuplet command starts the wait in: the next drum's, if it's another voice
    is.setNotes({ NoteVal(36) });
    EXPECT_EQ(is.otherDrumVoice(), std::optional<voice_idx_t>(1));
    is.setNotes({ NoteVal(38) });
    EXPECT_FALSE(is.otherDrumVoice());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletDrumPad)
{
    // in Rhythm input, a drum pad key enters a drum: a bass drum takes the tuplet to voice 2
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "tupletDrums.mscx");
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::RHYTHM);

    setPendingTriplet(score, true);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, score, NoteInputParams { 0, 36 }, false, false);
    });
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_FALSE(is.pendingTuplet());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
    const Segment* s = score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest);
    ASSERT_TRUE(s && s->element(1) && s->element(1)->isChord());
    const Chord* bassDrum = toChord(s->element(1));
    ASSERT_TRUE(bassDrum->tuplet());
    EXPECT_EQ(bassDrum->tuplet()->ratio(), Fraction(3, 2));
    EXPECT_EQ(bassDrum->actualTicks(), Fraction(1, 6));
    EXPECT_EQ(bassDrum->upNote()->pitch(), 36);
    EXPECT_EQ(is.track(), 1);
    EXPECT_EQ(is.tick(), Fraction(1, 6));

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletRhythmSelectedDrum)
{
    // in Rhythm input, the selected note's drum is entered, in its own voice; the tuplet goes with it there
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "tupletDrums.mscx");
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setDuration(DurationType::V_QUARTER);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::RHYTHM);

    auto crAt = [score](const Fraction& tick, track_idx_t track) -> const ChordRest* {
        const Segment* s = score->tick2segment(tick, false, SegmentType::ChordRest);
        return s ? toChordRest(s->element(track)) : nullptr;
    };

    // a bass drum (voice 2) entered at `tick`, then changed to a snare (voice 1) and selected; the bass drum is still the input note
    auto selectSnareInVoice2 = [&](const Fraction& tick) {
        is.setTrack(1);
        is.setSegment(score->tick2segment(tick, false, SegmentType::ChordRest));
        is.setDuration(DurationType::V_QUARTER);
        is.setNotes({ NoteVal(36) });
        score->deselectAll();
        pressDuration(score, DurationType::V_QUARTER);
        const ChordRest* cr = crAt(tick, 1);
        ASSERT_TRUE(cr && cr->isChord());
        Note* note = toChord(cr)->upNote();
        score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction&) {
            note->undoChangeProperty(Pid::PITCH, 38);
        });
        score->select(note, SelectType::SINGLE, 0);
        is.setTrack(1);
        is.setSegment(score->tick2segment(tick, false, SegmentType::ChordRest));
        ASSERT_EQ(is.notes().front().pitch, 36);
    };

    // with no tuplet waiting, the snare goes into voice 1
    ASSERT_NO_FATAL_FAILURE(selectSnareInVoice2(Fraction(0, 1)));
    pressDuration(score, DurationType::V_EIGHTH);
    EXPECT_TRUE(score->sanityCheck());
    const ChordRest* control = crAt(Fraction(0, 1), 0);
    ASSERT_TRUE(control && control->isChord());
    EXPECT_EQ(toChord(control)->upNote()->pitch(), 38);

    // a tuplet command waits in the snare's voice, as it takes the selected note as the next one
    ASSERT_NO_FATAL_FAILURE(selectSnareInVoice2(Fraction(1, 1)));
    NoteInput::useSelectedNoteForRhythm(score);
    EXPECT_EQ(is.otherDrumVoice(), std::optional<voice_idx_t>(0));

    // with a tuplet waiting, the snare takes it to voice 1 too, also from another voice with the bass drum as the input note
    is.setNotes({ NoteVal(36) });
    setPendingTriplet(score, true);
    pressDuration(score, DurationType::V_EIGHTH);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_FALSE(is.pendingTuplet());
    const ChordRest* snare = crAt(Fraction(1, 1), 0);
    ASSERT_TRUE(snare && snare->isChord());
    EXPECT_EQ(toChord(snare)->upNote()->pitch(), 38);
    ASSERT_TRUE(snare->tuplet());
    EXPECT_EQ(snare->tuplet()->ratio(), Fraction(3, 2));
    const ChordRest* voice2 = crAt(Fraction(1, 1), 1);
    EXPECT_TRUE(voice2 && !voice2->tuplet());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletDrumVoiceInsideTuplet)
{
    // the drum's voice has a tuplet around the input position: the waiting tuplet goes to that tuplet's start,
    // as a voice change does, whether the drum is picked first or comes with the duration
    for (bool pickDrumFirst : { true, false }) {
        SCOPED_TRACE(pickDrumFirst ? "drum picked first" : "drum with the duration");
        MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "tupletDrums.mscx");
        ASSERT_TRUE(score);
        InputState& is = score->inputState();
        is.setTrack(0);
        is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
        is.setNoteEntryMode(true);
        is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
        auto crAt = [score](const Fraction& tick, track_idx_t track) -> const ChordRest* {
            const Segment* s = score->tick2segment(tick, false, SegmentType::ChordRest);
            return s ? toChordRest(s->element(track)) : nullptr;
        };

        // a quarter triplet of bass drums in voice 2, then a snare eighth in voice 1
        is.setNotes({ NoteVal(36) });
        setPendingTriplet(score, true);
        for (int i = 0; i < 3; ++i) {
            pressDuration(score, DurationType::V_QUARTER);
        }
        is.setTrack(0);
        is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
        is.setNotes({ NoteVal(38) });
        pressDuration(score, DurationType::V_EIGHTH);
        ASSERT_EQ(is.tick(), Fraction(1, 8));

        // a triplet waits at beat 1.5 in voice 1; a bass drum takes it to the voice 2 triplet's start
        setPendingTriplet(score, true);
        is.setNotes({ NoteVal(36) });
        if (pickDrumFirst) {
            is.moveToDrumVoice(1);
            EXPECT_TRUE(is.pendingTupletHere());
            EXPECT_EQ(is.track(), 1);
            EXPECT_EQ(is.tick(), Fraction(0, 1));
        }
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_FALSE(is.pendingTuplet());

        // nested in the first note; the other two notes stay as they were
        const ChordRest* first = crAt(Fraction(0, 1), 1);
        ASSERT_TRUE(first && first->isChord() && first->tuplet());
        EXPECT_EQ(first->tuplet()->ratio(), Fraction(3, 2));
        EXPECT_TRUE(first->tuplet()->tuplet());
        for (const Fraction& tick : { Fraction(1, 6), Fraction(1, 3) }) {
            const ChordRest* cr = crAt(tick, 1);
            ASSERT_TRUE(cr && cr->isChord() && cr->tuplet());
            EXPECT_EQ(cr->durationType(), TDuration(DurationType::V_QUARTER));
            EXPECT_FALSE(cr->tuplet()->tuplet());
        }

        delete score;
    }
}

//-----------------------------------------
//    pending tuplets taken up by a note entered with its pitch
//     a click, a TAB fret or a drum pad at the input position
//     where the tuplet waits: the input duration sizes it
//-----------------------------------------

TEST_F(Engraving_TupletTests, pendingTupletTakenUpByNote)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // a click where the tuplet waits: a quarter triplet, with the clicked E5 first
        setPendingTriplet(score, true);
        clickNote(score, Fraction(0, 1), 1);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[4 r4 r4] r2");
        EXPECT_EQ(toChord(chordRestAt(score->measureAtIdx(0), 0))->upNote()->pitch(), 76);
        EXPECT_FALSE(is.pendingTuplet());
        EXPECT_EQ(is.tick(), Fraction(1, 6));

        // a click elsewhere enters a plain note: the tuplet no longer waits at the input position
        is.setSegment(score->tick2segment(Fraction(1, 2), false, SegmentType::ChordRest));
        setPendingTriplet(score, true);
        clickNote(score, Fraction(1, 1), 1);
        EXPECT_EQ(rhythm(score->measureAtIdx(1)), "4 r4 r2");
        EXPECT_FALSE(is.pendingTupletHere());

        // where it doesn't fit, nothing is entered and it keeps waiting
        is.setSegment(score->tick2segment(Fraction(3, 2), false, SegmentType::ChordRest));
        setPendingTriplet(score, true);
        is.setDuration(DurationType::V_HALF);
        EXPECT_EQ(editErrorFromRet(clickNote(score, Fraction(3, 2), 1)), EditError::NO_SPACE_FOR_TUPLET);
        EXPECT_EQ(rhythm(score->measureAtIdx(1)), "4 r4 r2");
        EXPECT_TRUE(is.pendingTupletHere());

        // a note name key in Rhythm input goes the same way
        is.setDuration(DurationType::V_EIGHTH);
        score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
            NoteInput::addPitch(tx, score, NoteInputParams { 35 }, false, false);
        });
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(1)), "4 r4 3:2[8 r8 r8] r4");
        EXPECT_FALSE(is.pendingTuplet());

        // an inserted note doesn't take it up: the inserted time is the input duration
        is.setSegment(score->tick2segment(Fraction(5, 4), false, SegmentType::ChordRest));
        setPendingTriplet(score, true);
        score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
            NoteInput::addPitch(tx, score, NoteInputParams { 35 }, false, true);
        });
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(1)), "4 8 r4 3:2[8 r8 r8] r4");
        EXPECT_FALSE(is.pendingTupletHere());

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletTakenUpByNoteBeyondScore)
{
    MasterScore* score = pendingTupletScore(NoteEntryMethod::RHYTHM);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    const size_t measures = score->nmeasures();
    is.setSegment(score->lastMeasure()->first(SegmentType::ChordRest));
    is.setBeyondScore(true);

    // a whole note triplet doesn't fit in a 4/4 measure: no measure is added
    setPendingTriplet(score, true);
    is.setDuration(DurationType::V_WHOLE);
    EXPECT_EQ(editErrorFromRet(clickNote(score, is.tick(), 1, true)), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_EQ(score->nmeasures(), measures);
    EXPECT_TRUE(is.pendingTupletHere());

    // an eighth triplet goes in one new measure
    is.setDuration(DurationType::V_EIGHTH);
    clickNote(score, is.tick(), 1, true);
    EXPECT_TRUE(score->sanityCheck());
    ASSERT_EQ(score->nmeasures(), measures + 1);
    EXPECT_EQ(rhythm(score->lastMeasure()), "3:2[8 r8 r8] r4 r2");
    EXPECT_FALSE(is.pendingTuplet());

    delete score;
}

static void enterNote(Score* score, int pitch = 60, bool addToChord = false)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
        NoteVal nval(pitch);
        NoteInput::addPitch(tx, score, nval, addToChord);
    });
}

// a key played on a MIDI keyboard or the Piano keyboard panel
static muse::Ret playMidiNote(Score* score, int pitch)
{
    return score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
        NoteInput::addMidiPitch(tx, score, pitch, false, false);
    });
}

// R (repeat) in note input
static void repeatChord(Score* score, const Chord* chord)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
        NoteInput::repeatChord(tx, score, chord);
    });
}

// a quarter (a chord of `notes`), and a triplet waiting on beat 2, sized by `duration`
static MasterScore* tripletAfterQuarterScore(NoteEntryMethod method, DurationType duration,
                                             const std::vector<NoteVal>& notes = { NoteVal(60) })
{
    MasterScore* score = pendingTupletScore(method);
    if (!score) {
        return nullptr;
    }
    score->inputState().setNotes(notes);
    pressDuration(score, DurationType::V_QUARTER);
    setPendingTriplet(score, true);
    score->inputState().setDuration(duration);
    return score;
}

// a full last measure C D E F, the input position past the end of the score, and a triplet waiting there, sized by
// `duration`
static MasterScore* tripletBeyondScoreScore(DurationType duration)
{
    MasterScore* score = pendingTupletScore(NoteEntryMethod::BY_DURATION);
    if (!score) {
        return nullptr;
    }
    InputState& is = score->inputState();
    is.setSegment(score->lastMeasure()->first(SegmentType::ChordRest));
    for (int pitch : { 60, 62, 64, 65 }) {
        enterNote(score, pitch);
    }
    is.setDuration(duration);
    setPendingTriplet(score, true);
    return score;
}

// the drum set in Rhythm input, and an eighth triplet waiting at the start of voice 1
static MasterScore* drumTripletScore()
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "tupletDrums.mscx");
    if (!score) {
        return nullptr;
    }
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::RHYTHM);
    is.setDuration(DurationType::V_EIGHTH);
    setPendingTriplet(score, true);
    return score;
}

static int unmappedDrumPitch(const Score* score)
{
    int pitch = 0;
    while (score->inputState().drumset()->isValid(pitch)) {
        ++pitch;
    }
    return pitch;
}

TEST_F(Engraving_TupletTests, pendingTupletRepeat)
{
    // [GIVEN] A quarter chord C E, and an eighth triplet waiting on beat 2
    MasterScore* score = tripletAfterQuarterScore(NoteEntryMethod::BY_DURATION, DurationType::V_EIGHTH,
                                                  { NoteVal(60), NoteVal(64) });
    ASSERT_TRUE(score);

    // [WHEN] R repeats the chord
    repeatChord(score, toChord(chordRestAt(score->measureAtIdx(0), 0)));

    // [THEN] The chord takes up the triplet, sized by the input duration
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "4 3:2[8 r8 r8] r2");
    const ChordRest* repeated = chordRestAt(score->measureAtIdx(0), 1);
    ASSERT_TRUE(repeated);
    ASSERT_TRUE(repeated->isChord());
    EXPECT_EQ(toChord(repeated)->notes().size(), 2u);
    EXPECT_FALSE(score->inputState().pendingTuplet());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletMidi)
{
    // [GIVEN] In Rhythm input, a quarter C, and an eighth triplet waiting on beat 2
    MasterScore* score = tripletAfterQuarterScore(NoteEntryMethod::RHYTHM, DurationType::V_EIGHTH);
    ASSERT_TRUE(score);

    // [WHEN] A MIDI note is played
    const muse::Ret ret = playMidiNote(score, 62);

    // [THEN] It takes up the triplet
    EXPECT_TRUE(ret);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "4 3:2[8 r8 r8] r2");
    EXPECT_FALSE(score->inputState().pendingTuplet());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletMidiDoesNotFit)
{
    // [GIVEN] In Rhythm input, a quarter C, and a half triplet waiting on beat 2, which doesn't fit in the measure
    MasterScore* score = tripletAfterQuarterScore(NoteEntryMethod::RHYTHM, DurationType::V_HALF);
    ASSERT_TRUE(score);

    // [WHEN] A MIDI note is played
    const muse::Ret ret = playMidiNote(score, 62);

    // [THEN] It is refused, and the triplet keeps waiting
    EXPECT_EQ(editErrorFromRet(ret), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "4 r4 r2");
    EXPECT_TRUE(score->inputState().pendingTupletHere());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletMidiUnmappedDrum)
{
    // [GIVEN] A drum set in Rhythm input, and an eighth triplet waiting at the start
    MasterScore* score = drumTripletScore();
    ASSERT_TRUE(score);

    // [WHEN] A MIDI note is played for a drum that the drum set doesn't map
    playMidiNote(score, unmappedDrumPitch(score));

    // [THEN] Nothing is entered, and the triplet keeps waiting
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
    EXPECT_TRUE(score->inputState().pendingTupletHere());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletMidiDrumVoice)
{
    // [GIVEN] A drum set in Rhythm input, and an eighth triplet waiting at the start of voice 1
    MasterScore* score = drumTripletScore();
    ASSERT_TRUE(score);

    // [WHEN] A MIDI note is played for the bass drum, which the drum set puts in voice 2
    playMidiNote(score, 36);

    // [THEN] The bass drum takes up the triplet in voice 2
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_FALSE(score->inputState().pendingTuplet());
    EXPECT_EQ(rhythm(score->measureAtIdx(0), 1), "3:2[8 r8 r8] r4 r2");
    EXPECT_EQ(score->inputState().track(), track_idx_t(1));

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletRepeatUnmappedDrum)
{
    // [GIVEN] A drum set in Rhythm input, a snare in measure 2 that the drum set no longer maps, and an eighth
    // triplet waiting at the start of measure 1
    MasterScore* score = drumTripletScore();
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setSegment(score->measureAtIdx(1)->first(SegmentType::ChordRest));
    enterNote(score, 38);
    const ChordRest* snare = chordRestAt(score->measureAtIdx(1), 0);
    ASSERT_TRUE(snare);
    ASSERT_TRUE(snare->isChord());
    is.drumset()->drum(38).name.clear();
    is.setSegment(score->measureAtIdx(0)->first(SegmentType::ChordRest));
    setPendingTriplet(score, true);
    ASSERT_TRUE(is.pendingTupletHere());

    // [WHEN] R repeats the snare
    repeatChord(score, toChord(snare));

    // [THEN] Nothing is entered, and the triplet keeps waiting
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
    EXPECT_TRUE(is.pendingTupletHere());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletTie)
{
    // [GIVEN] A quarter chord C E, and an eighth triplet waiting on beat 2
    MasterScore* score = tripletAfterQuarterScore(NoteEntryMethod::BY_DURATION, DurationType::V_EIGHTH,
                                                  { NoteVal(60), NoteVal(64) });
    ASSERT_TRUE(score);

    // [WHEN] The tie key is pressed
    const muse::Ret ret = EditTie::cmdAddTie(score);

    // [THEN] A chord C E, each note tied from the chord before, takes up the triplet
    EXPECT_TRUE(ret);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "4~ 3:2[8 r8 r8] r2");
    EXPECT_FALSE(score->inputState().pendingTuplet());
    const ChordRest* first = chordRestAt(score->measureAtIdx(0), 0);
    const ChordRest* tied = chordRestAt(score->measureAtIdx(0), 1);
    ASSERT_TRUE(first);
    ASSERT_TRUE(first->isChord());
    ASSERT_EQ(toChord(first)->notes().size(), 2u);
    ASSERT_TRUE(tied);
    ASSERT_TRUE(tied->isChord());
    ASSERT_TRUE(tied->tuplet());
    ASSERT_EQ(toChord(tied)->notes().size(), 2u);
    for (size_t i = 0; i < 2; ++i) {
        const Note* note = toChord(tied)->notes()[i];
        ASSERT_TRUE(note->tieBack());
        EXPECT_EQ(note->tieBack()->startNote(), toChord(first)->notes()[i]);
    }

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletTieDoesNotFit)
{
    // [GIVEN] A quarter C, and a half triplet waiting on beat 2, which doesn't fit in the measure
    MasterScore* score = tripletAfterQuarterScore(NoteEntryMethod::BY_DURATION, DurationType::V_HALF);
    ASSERT_TRUE(score);

    // [WHEN] The tie key is pressed
    const muse::Ret ret = EditTie::cmdAddTie(score);

    // [THEN] It is refused, and the triplet keeps waiting
    EXPECT_EQ(editErrorFromRet(ret), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "4 r4 r2");
    EXPECT_TRUE(score->inputState().pendingTupletHere());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletTieOnNote)
{
    // [GIVEN] C D E F, the input position moved back onto E (selected), and a quarter triplet waiting there
    MasterScore* score = pendingTupletScore(NoteEntryMethod::BY_DURATION);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    for (int pitch : { 60, 62, 64, 65 }) {
        enterNote(score, pitch);
    }
    is.setSegment(score->tick2segment(Fraction(1, 2), false, SegmentType::ChordRest));
    score->select(toChord(is.cr())->upNote());
    setPendingTriplet(score, true);

    // [WHEN] The tie key is pressed
    EditTie::cmdAddTie(score);

    // [THEN] A D tied from the D before the input position takes up the triplet; E isn't tied forward
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "4 4~ 3:2[4 r4 r4]");
    EXPECT_FALSE(is.pendingTuplet());
    const ChordRest* d = chordRestAt(score->measureAtIdx(0), 1);
    const ChordRest* tied = chordRestAt(score->measureAtIdx(0), 2);
    ASSERT_TRUE(d);
    ASSERT_TRUE(d->isChord());
    ASSERT_TRUE(tied);
    ASSERT_TRUE(tied->isChord());
    ASSERT_TRUE(tied->tuplet());
    ASSERT_TRUE(toChord(tied)->upNote()->tieBack());
    EXPECT_EQ(toChord(tied)->upNote()->tieBack()->startNote(), toChord(d)->upNote());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletTieAfterGap)
{
    // [GIVEN] In voice 2, a whole-note C in measure 1 and nothing in measure 2, the input position on beat 3 of
    // measure 2, and a quarter triplet waiting there
    MasterScore* score = pendingTupletScore(NoteEntryMethod::BY_DURATION);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    Measure* m1 = score->measureAtIdx(0);
    Measure* m2 = score->measureAtIdx(1);
    ASSERT_TRUE(m1);
    ASSERT_TRUE(m2);
    is.setTrack(1);
    is.setDuration(DurationType::V_WHOLE);
    enterNote(score, 72);
    // voice 1 quarters in measure 2, for an input position on beat 3
    is.setTrack(0);
    is.setDuration(DurationType::V_QUARTER);
    is.setSegment(m2->first(SegmentType::ChordRest));
    for (int pitch : { 60, 62, 64, 65 }) {
        enterNote(score, pitch);
    }
    ASSERT_EQ(rhythm(m1, 1), "1");
    ASSERT_FALSE(m2->hasVoice(1));
    is.setTrack(1);
    is.setSegment(score->tick2segment(m2->tick() + Fraction(1, 2), false, SegmentType::ChordRest));
    setPendingTriplet(score, true);
    ASSERT_TRUE(is.pendingTupletHere());

    // [WHEN] The tie key is pressed
    const muse::Ret ret = EditTie::cmdAddTie(score);

    // [THEN] Nothing changes: C doesn't end where the triplet waits, so there is nothing to tie from
    EXPECT_TRUE(ret);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(m1, 1), "1");
    EXPECT_FALSE(m2->hasVoice(1));
    EXPECT_TRUE(is.pendingTupletHere());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletTieBeyondScore)
{
    // [GIVEN] A full last measure C D E F, the input position past the end of the score, and an eighth triplet waiting
    // there
    MasterScore* score = tripletBeyondScoreScore(DurationType::V_EIGHTH);
    ASSERT_TRUE(score);
    ASSERT_TRUE(score->inputState().beyondScore());
    const size_t measures = score->nmeasures();

    // [WHEN] The tie key is pressed
    const muse::Ret ret = EditTie::cmdAddTie(score);

    // [THEN] One measure is appended, which the triplet starts with an F tied into it
    EXPECT_TRUE(ret);
    EXPECT_TRUE(score->sanityCheck());
    ASSERT_EQ(score->nmeasures(), measures + 1);
    EXPECT_EQ(rhythm(score->measureAtIdx(measures - 1)), "4 4 4 4~");
    EXPECT_EQ(rhythm(score->lastMeasure()), "3:2[8 r8 r8] r4 r2");
    EXPECT_FALSE(score->inputState().pendingTuplet());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletTieBeyondScoreDoesNotFit)
{
    // [GIVEN] A full last measure C D E F, the input position past the end of the score, and a whole-note triplet
    // waiting there, which is longer than a measure
    MasterScore* score = tripletBeyondScoreScore(DurationType::V_WHOLE);
    ASSERT_TRUE(score);
    ASSERT_TRUE(score->inputState().beyondScore());
    const size_t measures = score->nmeasures();

    // [WHEN] The tie key is pressed
    const muse::Ret ret = EditTie::cmdAddTie(score);

    // [THEN] It is refused: no measure is appended, F isn't tied, and the triplet keeps waiting
    EXPECT_EQ(editErrorFromRet(ret), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(score->nmeasures(), measures);
    EXPECT_EQ(rhythm(score->lastMeasure()), "4 4 4 4");
    EXPECT_TRUE(score->inputState().pendingTupletHere());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletTakenUpByInsertBeyondScore)
{
    // [GIVEN] A full last measure C D E F, the input position past the end of the score, and a quarter triplet waiting
    // there
    MasterScore* score = tripletBeyondScoreScore(DurationType::V_QUARTER);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    ASSERT_TRUE(is.beyondScore());
    Measure* last = score->lastMeasure();
    const size_t measures = score->nmeasures();

    // [WHEN] A note is inserted (Ctrl+Shift+letter)
    const muse::Ret ret = score->transactionManager()->transaction(
        TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, score, NoteInputParams { 0 }, false, true);
    });

    // [THEN] The triplet takes up the note in a new measure, and the last measure stays as it was
    EXPECT_TRUE(ret);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(last), "4 4 4 4");
    ASSERT_EQ(score->nmeasures(), measures + 1);
    EXPECT_EQ(score->lastMeasure()->ticks(), Fraction(4, 4));
    EXPECT_EQ(rhythm(score->lastMeasure()), "3:2[4 r4 r4] r2");
    EXPECT_FALSE(is.beyondScore());
    EXPECT_FALSE(is.pendingTuplet());

    delete score;
}

TEST_F(Engraving_TupletTests, insertBeyondScoreAfterTupletAddsMeasure)
{
    // [GIVEN] A last measure that ends with an eighth triplet, and the input position past the end of the score
    MasterScore* score = pendingTupletScore();
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    Measure* last = score->lastMeasure();
    is.setSegment(last->first(SegmentType::ChordRest));
    for (int pitch : { 60, 62, 64, 65 }) {
        enterNote(score, pitch);
    }
    ChordRest* fourth = toChordRest(last->findSegment(SegmentType::ChordRest, last->tick() + Fraction(3, 4))->element(0));
    ASSERT_TRUE(fourth);
    ASSERT_TRUE(addTuplet(fourth, Fraction(3, 2), TDuration(DurationType::V_EIGHTH)));
    ASSERT_EQ(rhythm(last), "4 4 4 3:2[8 r8 r8]");
    is.setSegment(last->last(SegmentType::ChordRest));
    is.setBeyondScore(true);
    const size_t measures = score->nmeasures();

    // [WHEN] A note is entered in Insert input
    is.setNoteEntryMethod(NoteEntryMethod::TIMEWISE);
    const muse::Ret ret = score->transactionManager()->transaction(
        TranslatableString::untranslatable("Tuplet tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, score, NoteInputParams { 0 }, false, false);
    });

    // [THEN] It goes in a new measure, and the triplet stays as it was
    EXPECT_TRUE(ret);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(last), "4 4 4 3:2[8 r8 r8]");
    ASSERT_EQ(score->nmeasures(), measures + 1);
    EXPECT_EQ(score->lastMeasure()->ticks(), Fraction(4, 4));
    EXPECT_EQ(rhythm(score->lastMeasure()), "4 r4 r2");
    EXPECT_FALSE(is.beyondScore());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletMeasureRepeat)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // 1-measure repeats in measures 2 and 3
        Measure* m2 = score->measureAtIdx(1);
        Measure* m3 = score->measureAtIdx(2);
        score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
            EditMeasureRepeat::addMeasureRepeat(tx, score, m2, 1, 0);
            EditMeasureRepeat::addMeasureRepeat(tx, score, m3, 1, 0);
        });
        ASSERT_TRUE(m2->isMeasureRepeatGroup(0));
        ASSERT_TRUE(m3->isMeasureRepeatGroup(0));

        // a triplet that fills the measure removes the repeat first, as a plain note does
        is.setSegment(m2->first(SegmentType::ChordRest));
        setPendingTriplet(score, true);
        pressDuration(score, DurationType::V_HALF);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_FALSE(m2->isMeasureRepeatGroup(0));
        EXPECT_EQ(rhythm(m2), "3:2[2 r2 r2]");

        // undo brings back the repeat and the waiting tuplet
        score->undoRedo(true, nullptr);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_TRUE(m2->isMeasureRepeatGroup(0));
        EXPECT_TRUE(is.pendingTupletHere());

        // a shorter one too
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_FALSE(m2->isMeasureRepeatGroup(0));
        EXPECT_EQ(rhythm(m2), "3:2[8 r8 r8] r4 r2");

        // one that doesn't fit the measure leaves the repeat and keeps waiting
        is.setSegment(m3->first(SegmentType::ChordRest));
        setPendingTriplet(score, true);
        EXPECT_EQ(editErrorFromRet(pressDuration(score, DurationType::V_WHOLE)), EditError::NO_SPACE_FOR_TUPLET);
        EXPECT_TRUE(m3->isMeasureRepeatGroup(0));
        EXPECT_TRUE(is.pendingTupletHere());

        // a click takes it up the same way
        is.setDuration(DurationType::V_EIGHTH);
        clickNote(score, m3->tick(), 1);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_FALSE(m3->isMeasureRepeatGroup(0));
        EXPECT_EQ(rhythm(m3), "3:2[8 r8 r8] r4 r2");

        delete score;
    }
}

// staff 0 as a guitar TAB staff, in Rhythm input
static MasterScore* pendingTupletTabScore()
{
    MasterScore* score = pendingTupletScore(NoteEntryMethod::RHYTHM);
    if (!score) {
        return nullptr;
    }
    Staff* staff = score->staff(0);
    staff->setStaffType(Fraction(0, 1), *StaffType::preset(StaffTypes::TAB_6COMMON));
    int strings[] = { 40, 45, 50, 55, 59, 64 };
    staff->part()->instrument()->setStringData(StringData(24, 6, strings));
    return score;
}

static void addFret(Score* score, int fret)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
        NoteInput::addFret(tx, score, fret);
    });
}

TEST_F(Engraving_TupletTests, pendingTupletTab)
{
    MasterScore* score = pendingTupletTabScore();
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setString(2);

    // the first digit makes a quarter triplet; the input position stays on it, for a second digit
    setPendingTriplet(score, true);
    addFret(score, 1);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[4 r4 r4] r2");
    EXPECT_FALSE(is.pendingTuplet());
    EXPECT_EQ(is.tick(), Fraction(0, 1));
    const Chord* chord = toChord(chordRestAt(score->measureAtIdx(0), 0));
    ASSERT_EQ(chord->notes().size(), 1u);
    EXPECT_EQ(chord->upNote()->fret(), 1);

    // a second digit makes fret 12, another string joins the chord
    addFret(score, 2);
    EXPECT_EQ(chord->upNote()->fret(), 12);
    is.setString(4);
    addFret(score, 3);
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[4 r4 r4] r2");
    EXPECT_EQ(chord->notes().size(), 2u);

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletTabSameString)
{
    // a fret on the string of the note where the tuplet waits changes that note, as with no tuplet waiting
    for (int string = 0; string < 6; ++string) {
        SCOPED_TRACE("string " + std::to_string(string));
        MasterScore* score = pendingTupletTabScore();
        ASSERT_TRUE(score);
        InputState& is = score->inputState();
        is.setString(string);

        addFret(score, 3);
        setPendingTriplet(score, true);
        addFret(score, 2);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[4 r4 r4] r2");
        const Chord* chord = toChord(chordRestAt(score->measureAtIdx(0), 0));
        ASSERT_EQ(chord->notes().size(), 1u);
        EXPECT_EQ(chord->upNote()->fret(), 2);
        EXPECT_EQ(chord->upNote()->string(), string);
        // selected, so that the status bar describes it
        EXPECT_EQ(score->selection().element(), chord->upNote());

        delete score;
    }
}

//-----------------------------------------
//    pending tuplets with dotted durations
//     single and double dots, before and after the
//     tuplet command
//-----------------------------------------

static void pressDot(Score* score, int dots)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
        NoteInput::toggleDots(tx, score, dots);
    });
}

TEST_F(Engraving_TupletTests, pendingTupletDots)
{
    // a dotted input duration stays dotted, as without a tuplet: a dotted eighth triplet, of notes or rests
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        for (int dots : { 1, 2 }) {
            for (bool rest : { false, true }) {
                MasterScore* score = pendingTupletScore(method);
                ASSERT_TRUE(score);
                InputState& is = score->inputState();

                is.setDots(dots);
                is.setRest(rest);
                setPendingTriplet(score, true);
                pressDuration(score, DurationType::V_EIGHTH);
                EXPECT_TRUE(score->sanityCheck());
                const std::string first = rest ? "r8" : "8";
                EXPECT_EQ(rhythm(score->measureAtIdx(0)),
                          dots == 1 ? "3:2[" + first + ". r8. r8.] r8 r2" : "3:2[" + first + ".. r8.. r8..] r16 r2");
                EXPECT_FALSE(is.pendingTuplet());
                EXPECT_EQ(is.duration().dots(), dots);

                delete score;
            }
        }
    }
}

TEST_F(Engraving_TupletTests, pendingTupletDotWhileWaiting)
{
    // a dot pressed while the tuplet waits: the same as before the tuplet command;
    // pressed again it goes, and the other dot replaces it
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        for (int dots : { 1, 2 }) {
            MasterScore* score = pendingTupletScore(method);
            ASSERT_TRUE(score);
            InputState& is = score->inputState();

            setPendingTriplet(score, true);
            pressDot(score, dots);
            EXPECT_TRUE(is.pendingTupletHere());
            EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
            EXPECT_EQ(is.duration().dots(), dots);
            pressDot(score, dots);
            EXPECT_EQ(is.duration().dots(), 0);
            pressDot(score, 3 - dots);
            pressDot(score, dots);
            EXPECT_TRUE(is.pendingTupletHere());
            EXPECT_EQ(is.duration().dots(), dots);

            pressDuration(score, DurationType::V_EIGHTH);
            EXPECT_TRUE(score->sanityCheck());
            EXPECT_EQ(rhythm(score->measureAtIdx(0)), dots == 1 ? "3:2[8. r8. r8.] r8 r2" : "3:2[8.. r8.. r8..] r16 r2");

            delete score;
        }
    }
}

TEST_F(Engraving_TupletTests, pendingTupletDottedDivide)
{
    // a dotted length is divided like a selected dotted note: plain notes where they fit
    // triplet, dotted half: three quarters (3:3); triplet, double-dotted half: three eighths in the time of 7
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        for (int dots : { 1, 2 }) {
            MasterScore* score = pendingTupletScore(method);
            ASSERT_TRUE(score);
            InputState& is = score->inputState();

            is.setDots(dots);
            setPendingTriplet(score, false);
            pressDuration(score, DurationType::V_HALF);
            EXPECT_TRUE(score->sanityCheck());
            EXPECT_EQ(rhythm(score->measureAtIdx(0)), dots == 1 ? "3:3[4 r4 r4] r4" : "3:7[8 r8 r8] r8");
            EXPECT_FALSE(is.pendingTuplet());
            EXPECT_EQ(is.duration().type(), dots == 1 ? DurationType::V_QUARTER : DurationType::V_EIGHTH);
            EXPECT_EQ(is.duration().dots(), 0);

            delete score;
        }
    }
}

TEST_F(Engraving_TupletTests, pendingTupletDottedDoesNotFit)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // a half note, then a dotted quarter triplet would cross the barline: nothing is entered
        pressDuration(score, DurationType::V_HALF);
        setPendingTriplet(score, true);
        is.setDots(1);
        EXPECT_EQ(editErrorFromRet(pressDuration(score, DurationType::V_QUARTER)), EditError::NO_SPACE_FOR_TUPLET);
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "2 r2");
        EXPECT_TRUE(is.pendingTupletHere());

        // a double-dotted eighth triplet fits
        is.setDots(2);
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_TRUE(score->sanityCheck());
        EXPECT_EQ(rhythm(score->measureAtIdx(0)), "2 3:2[8.. r8.. r8..] r16");

        delete score;
    }
}

TEST_F(Engraving_TupletTests, pendingTupletDottedUndo)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        for (int dots : { 1, 2 }) {
            MasterScore* score = pendingTupletScore(method);
            ASSERT_TRUE(score);
            InputState& is = score->inputState();
            const std::string dotted = dots == 1 ? "8." : "8..";
            const std::string after = dots == 1 ? " r8 r2" : " r16 r2";

            is.setDots(dots);
            setPendingTriplet(score, true);
            pressDuration(score, DurationType::V_EIGHTH);
            pressDuration(score, DurationType::V_EIGHTH);
            pressDuration(score, DurationType::V_EIGHTH);
            EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[" + dotted + " " + dotted + " " + dotted + "]" + after);

            // undoing the first note takes the tuplet away too, and the dotted tuplet waits again
            score->undoRedo(true, nullptr);
            score->undoRedo(true, nullptr);
            score->undoRedo(true, nullptr);
            EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
            EXPECT_TRUE(is.pendingTupletHere());
            EXPECT_EQ(is.duration().dots(), dots);
            pressDuration(score, DurationType::V_EIGHTH);
            EXPECT_TRUE(score->sanityCheck());
            EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[" + dotted + " r" + dotted + " r" + dotted + "]" + after);

            delete score;
        }
    }
}

//-----------------------------------------
//    tupletPreview
//     the tuplet that the next note or rest creates, shown while
//     note input waits
//-----------------------------------------

TEST_F(Engraving_TupletTests, tupletPreviewPending)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        MasterScore* score = pendingTupletScore(method);
        ASSERT_TRUE(score);
        InputState& is = score->inputState();

        // nothing waits
        EXPECT_FALSE(NoteInput::tupletPreview(score));

        // a triplet waits for the next duration
        setPendingTriplet(score, true);
        std::optional<TupletPreview> preview = NoteInput::tupletPreview(score);
        ASSERT_TRUE(preview);
        EXPECT_EQ(preview->levels.back().ratio, Fraction(3, 2));
        EXPECT_EQ(preview->levels.back().numberType, TupletNumberType::SHOW_NUMBER);

        // the next duration adds it
        pressDuration(score, DurationType::V_EIGHTH);
        EXPECT_FALSE(NoteInput::tupletPreview(score));

        // after the triplet, with the number type it was asked for
        pressDuration(score, DurationType::V_EIGHTH);
        pressDuration(score, DurationType::V_EIGHTH);
        for (TupletNumberType numberType : { TupletNumberType::SHOW_RELATION, TupletNumberType::NO_TEXT }) {
            setPendingTriplet(score, true);
            PendingTuplet pending = *is.pendingTuplet();
            pending.numberType = numberType;
            is.setPendingTuplet(pending);
            preview = NoteInput::tupletPreview(score);
            ASSERT_TRUE(preview);
            EXPECT_EQ(preview->levels.back().numberType, numberType);
        }

        // moving away cancels it
        is.setSegment(score->tick2segment(Fraction(1, 2), false, SegmentType::ChordRest));
        EXPECT_FALSE(NoteInput::tupletPreview(score));

        // divided, the ratio follows the input duration: a dotted half gives 3:3
        TDuration dottedHalf(DurationType::V_HALF);
        dottedHalf.setDots(1);
        is.setDuration(dottedHalf);
        setPendingTriplet(score, false);
        preview = NoteInput::tupletPreview(score);
        ASSERT_TRUE(preview);
        EXPECT_EQ(preview->levels.back().ratio, Fraction(3, 3));

        // a duration it can't divide still shows its number: 7:6 dividing a quarter
        is.setDuration(DurationType::V_QUARTER);
        setPendingTuplet(score, Fraction(7, 6), false);
        PendingTuplet pending = *is.pendingTuplet();
        pending.autoBaseLen = false;
        is.setPendingTuplet(pending);
        preview = NoteInput::tupletPreview(score);
        ASSERT_TRUE(preview);
        EXPECT_EQ(preview->levels.back().ratio, Fraction(7, 6));

        delete score;
    }
}

TEST_F(Engraving_TupletTests, tupletPreviewPendingBeyondScore)
{
    MasterScore* score = pendingTupletScore();
    ASSERT_TRUE(score);
    InputState& is = score->inputState();

    // past the last measure, where the next duration appends a measure
    is.setSegment(score->lastMeasure()->first(SegmentType::ChordRest));
    is.setBeyondScore(true);
    setPendingTriplet(score, true);
    std::optional<TupletPreview> preview = NoteInput::tupletPreview(score);
    ASSERT_TRUE(preview);
    EXPECT_EQ(preview->levels.back().ratio, Fraction(3, 2));

    delete score;
}

//-----------------------------------------
//    pending tuplets in By note name input
//     the tuplet waits, sized by the input duration, and
//     the next note or rest adds it, in an empty 4/4 score
//-----------------------------------------

// a letter in note input: `note` 0 (C) to 6 (B), added to the selected chord with `addToChord`
static muse::Ret enterLetter(Score* score, int note = 0, bool addToChord = false)
{
    NoteInputParams params;
    EXPECT_TRUE(NoteInput::resolveNoteInputParams(score, note, addToChord, params));
    return score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, score, params, addToChord, false);
    });
}

static muse::Ret enterRest(Score* score)
{
    return score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
        score->enterRest(tx, score->inputState().duration());
    });
}

// a drum by its shortcut: 38 (snare) goes in voice 1, 36 (bass drum) in voice 2
static void enterDrum(Score* score, int drumPitch)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Pending tuplet tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, score, NoteInputParams { 0, drumPitch }, false, false);
    });
}

// like a tuplet command in By note name input
static bool waitForTuplet(Score* score, bool durationAsSubdivision, const Fraction& ratio = Fraction(3, 2))
{
    return NoteInput::setPendingTuplet(score, tupletCommand(ratio, /*autoBaseLen*/ true, durationAsSubdivision));
}

// in By note name input, `duration`, then a tuplet command: the tuplet waits at the start
static MasterScore* noteNameTupletScore(const TDuration& duration, bool durationAsSubdivision = true)
{
    MasterScore* score = pendingTupletScore(NoteEntryMethod::BY_NOTE_NAME);
    if (!score) {
        return nullptr;
    }
    score->inputState().setDuration(duration);
    if (!waitForTuplet(score, durationAsSubdivision)) {
        delete score;
        return nullptr;
    }
    return score;
}

// in By note name input, a half and a quarter: the input position on beat 4, the input duration a quarter
static MasterScore* noteNameBeat4Score()
{
    MasterScore* score = pendingTupletScore(NoteEntryMethod::BY_NOTE_NAME);
    if (!score) {
        return nullptr;
    }
    InputState& is = score->inputState();
    is.setDuration(DurationType::V_HALF);
    enterLetter(score);
    is.setDuration(DurationType::V_QUARTER);
    enterLetter(score);
    return score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteName)
{
    // [GIVEN] By note name input, with an eighth
    MasterScore* score = pendingTupletScore(NoteEntryMethod::BY_NOTE_NAME);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setDuration(DurationType::V_EIGHTH);

    // [WHEN] The triplet command is given
    ASSERT_TRUE(waitForTuplet(score, true));

    // [THEN] Nothing is added: the triplet waits for the next note, with an eighth as its note value
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
    EXPECT_TRUE(is.pendingTupletHere());
    EXPECT_EQ(is.duration().type(), DurationType::V_EIGHTH);

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameLetter)
{
    // [GIVEN] An eighth triplet waiting
    MasterScore* score = noteNameTupletScore(DurationType::V_EIGHTH);
    ASSERT_TRUE(score);

    // [WHEN] A letter is entered
    enterLetter(score);

    // [THEN] The note takes up the triplet
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8 r8 r8] r4 r2");
    EXPECT_FALSE(score->inputState().pendingTuplet());
    EXPECT_EQ(score->inputState().tick(), Fraction(1, 12));

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameCannotDivide)
{
    // [GIVEN] By note name input, with a quarter
    MasterScore* score = pendingTupletScore(NoteEntryMethod::BY_NOTE_NAME);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setDuration(DurationType::V_QUARTER);

    // [WHEN] 7:6 is asked for, dividing the quarter
    PendingTuplet pending;
    pending.ratio = Fraction(7, 6);
    const muse::Ret ret = NoteInput::setPendingTuplet(score, pending);

    // [THEN] A quarter can't be divided into six, so no tuplet waits
    EXPECT_EQ(editErrorFromRet(ret), EditError::TUPLET_RATIO_NOT_POSSIBLE);
    EXPECT_FALSE(is.pendingTuplet());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameCancel)
{
    // [GIVEN] A quarter divided into a triplet: the input duration is its note value, an eighth
    MasterScore* score = noteNameTupletScore(DurationType::V_QUARTER, false);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    ASSERT_EQ(is.duration().type(), DurationType::V_EIGHTH);

    // [WHEN] It is cancelled
    NoteInput::cancelPendingTuplet(score);

    // [THEN] The quarter that sized it comes back
    EXPECT_FALSE(is.pendingTuplet());
    EXPECT_EQ(is.duration().type(), DurationType::V_QUARTER);

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameCancelAfterAskedAgain)
{
    // [GIVEN] A quarter divided into a triplet, which is asked for again with the quarter
    MasterScore* score = noteNameTupletScore(DurationType::V_QUARTER, false);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    pressDuration(score, DurationType::V_QUARTER);
    ASSERT_TRUE(waitForTuplet(score, false));
    ASSERT_TRUE(is.pendingTuplet()->nested.empty());
    ASSERT_EQ(is.duration().type(), DurationType::V_EIGHTH);

    // [WHEN] It is cancelled
    NoteInput::cancelPendingTuplet(score);

    // [THEN] The quarter that sized the first one comes back
    EXPECT_FALSE(is.pendingTuplet());
    EXPECT_EQ(is.duration().type(), DurationType::V_QUARTER);

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameDivided)
{
    // [GIVEN] A quarter divided into a triplet
    MasterScore* score = noteNameTupletScore(DurationType::V_QUARTER, false);
    ASSERT_TRUE(score);

    // [WHEN] A letter is entered
    enterLetter(score);

    // [THEN] The quarter is divided into three eighths
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8 r8 r8] r4 r2");
    EXPECT_EQ(score->inputState().duration().type(), DurationType::V_EIGHTH);

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameDurationForFirstNote)
{
    // [GIVEN] An eighth triplet waiting, then a quarter
    MasterScore* score = noteNameTupletScore(DurationType::V_EIGHTH);
    ASSERT_TRUE(score);
    pressDuration(score, DurationType::V_QUARTER);

    // [WHEN] A letter is entered
    enterLetter(score);

    // [THEN] The quarter is the first note of the eighth triplet, not a quarter triplet
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[4 r8] r4 r2");
    EXPECT_EQ(score->inputState().duration().type(), DurationType::V_QUARTER);

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameAskedAgain)
{
    // [GIVEN] An eighth triplet waiting
    MasterScore* score = noteNameTupletScore(DurationType::V_EIGHTH);
    ASSERT_TRUE(score);

    // [WHEN] The quintuplet command is given, then a letter
    ASSERT_TRUE(waitForTuplet(score, true, Fraction(5, 4)));
    enterLetter(score);

    // [THEN] An eighth quintuplet replaces the triplet: the same duration keeps what sized it
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "5:4[8 r8 r8 r8 r8] r2");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameAskedAgainDotted)
{
    // [GIVEN] A dotted eighth triplet waiting
    MasterScore* score = noteNameTupletScore(DurationTypeWithDots(DurationType::V_EIGHTH, 1));
    ASSERT_TRUE(score);

    // [WHEN] The quintuplet command is given, then a letter
    ASSERT_TRUE(waitForTuplet(score, true, Fraction(5, 4)));
    enterLetter(score);

    // [THEN] A dotted eighth quintuplet replaces the triplet
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "5:4[8. r8. r8. r8. r8.] r4");
    EXPECT_EQ(score->inputState().duration(), TDuration(DurationTypeWithDots(DurationType::V_EIGHTH, 1)));

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameAskedAgainWithNewDuration)
{
    // [GIVEN] An eighth triplet waiting, then a quarter
    MasterScore* score = noteNameTupletScore(DurationType::V_EIGHTH);
    ASSERT_TRUE(score);
    pressDuration(score, DurationType::V_QUARTER);

    // [WHEN] The triplet command is given again, then a letter
    ASSERT_TRUE(waitForTuplet(score, true));
    enterLetter(score);

    // [THEN] A quarter triplet replaces the eighth triplet
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[4 r4 r4] r2");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameDividedAskedAgain)
{
    // [GIVEN] A quarter divided into a triplet
    MasterScore* score = noteNameTupletScore(DurationType::V_QUARTER, false);
    ASSERT_TRUE(score);

    // [WHEN] The quarter and the quintuplet command are given, then a letter
    pressDuration(score, DurationType::V_QUARTER);
    ASSERT_TRUE(waitForTuplet(score, false, Fraction(5, 4)));
    enterLetter(score);

    // [THEN] The quarter is divided into five instead
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "5:4[16 r16 r16 r16 r16] r4 r2");
    EXPECT_EQ(score->inputState().duration().type(), DurationType::V_16TH);

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameDoesNotFit)
{
    // [GIVEN] A quarter triplet waiting on beat 4, which doesn't fit
    MasterScore* score = noteNameBeat4Score();
    ASSERT_TRUE(score);
    ASSERT_TRUE(waitForTuplet(score, true));
    ASSERT_FALSE(NoteInput::pendingTupletFitsHere(score));

    // [WHEN] A letter is entered
    const muse::Ret ret = enterLetter(score);

    // [THEN] It is refused, and the triplet keeps waiting
    EXPECT_EQ(editErrorFromRet(ret), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "2 4 r4");
    EXPECT_TRUE(score->inputState().pendingTupletHere());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameDoesNotFitAskedAgain)
{
    // [GIVEN] A quarter triplet waiting on beat 4, which doesn't fit
    MasterScore* score = noteNameBeat4Score();
    ASSERT_TRUE(score);
    ASSERT_TRUE(waitForTuplet(score, true));

    // [WHEN] An eighth and the triplet command are given, then a letter
    pressDuration(score, DurationType::V_EIGHTH);
    ASSERT_TRUE(waitForTuplet(score, true));
    enterLetter(score);

    // [THEN] An eighth triplet, which fits, replaces it
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "2 4 3:2[8 r8 r8]");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameDoesNotFitUndo)
{
    // [GIVEN] A quarter triplet on beat 4, which doesn't fit, replaced by an eighth triplet that a letter took up
    MasterScore* score = noteNameBeat4Score();
    ASSERT_TRUE(score);
    ASSERT_TRUE(waitForTuplet(score, true));
    pressDuration(score, DurationType::V_EIGHTH);
    ASSERT_TRUE(waitForTuplet(score, true));
    enterLetter(score);

    // [WHEN] The note is undone
    score->undoRedo(true, nullptr);

    // [THEN] The eighth triplet waits again, not the one that didn't fit
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "2 4 r4");
    EXPECT_TRUE(score->inputState().pendingTupletHere());
    EXPECT_TRUE(NoteInput::pendingTupletFitsHere(score));

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameRest)
{
    // [GIVEN] An eighth triplet waiting
    MasterScore* score = noteNameTupletScore(DurationType::V_EIGHTH);
    ASSERT_TRUE(score);

    // [WHEN] A rest is entered
    enterRest(score);

    // [THEN] The rest takes up the triplet
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[r8 r8 r8] r4 r2");
    EXPECT_FALSE(score->inputState().pendingTuplet());
    EXPECT_EQ(score->inputState().tick(), Fraction(1, 12));

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameRestDoesNotFit)
{
    // [GIVEN] A quarter triplet waiting on beat 4, which doesn't fit
    MasterScore* score = noteNameBeat4Score();
    ASSERT_TRUE(score);
    ASSERT_TRUE(waitForTuplet(score, true));

    // [WHEN] A rest is entered
    const muse::Ret ret = enterRest(score);

    // [THEN] It is refused, and the triplet keeps waiting
    EXPECT_EQ(editErrorFromRet(ret), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "2 4 r4");
    EXPECT_TRUE(score->inputState().pendingTupletHere());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameAddToChord)
{
    // [GIVEN] An eighth C, and an eighth triplet waiting after it
    MasterScore* score = pendingTupletScore(NoteEntryMethod::BY_NOTE_NAME);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setDuration(DurationType::V_EIGHTH);
    enterLetter(score);
    ASSERT_TRUE(waitForTuplet(score, true));

    // [WHEN] E is added to the chord
    enterLetter(score, 2, true);

    // [THEN] The triplet keeps waiting after the chord
    EXPECT_TRUE(is.pendingTupletHere());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "8 r8 r4 r2");
    EXPECT_EQ(toChord(chordRestAt(score->measureAtIdx(0), 0))->notes().size(), 2u);

    delete score;
}

// the drum set in By note name input, the input at the start of voice 1
static MasterScore* drumScore()
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "tupletDrums.mscx");
    if (!score) {
        return nullptr;
    }
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    return score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameDrumVoice)
{
    // [GIVEN] The drum set, and an eighth triplet waiting in voice 1
    MasterScore* score = drumScore();
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setDuration(DurationType::V_EIGHTH);
    ASSERT_TRUE(waitForTuplet(score, true));

    // [WHEN] A bass drum, which goes in voice 2, is entered
    enterDrum(score, 36);

    // [THEN] It takes the triplet to its own voice: no empty triplet in voice 1
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_FALSE(is.pendingTuplet());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
    EXPECT_EQ(rhythm(score->measureAtIdx(0), 1), "3:2[8 r8 r8] r4 r2");
    EXPECT_EQ(is.track(), 1);

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameDotAfterCommand)
{
    // [GIVEN] An eighth triplet waiting
    MasterScore* score = noteNameTupletScore(DurationType::V_EIGHTH);
    ASSERT_TRUE(score);

    // [WHEN] A dot is added, then a letter entered
    pressDot(score, 1);
    enterLetter(score);

    // [THEN] The first note is dotted, in the eighth triplet
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8. r16 r8] r4 r2");
    EXPECT_EQ(score->inputState().tick(), Fraction(1, 8));
    const ChordRest* first = chordRestAt(score->measureAtIdx(0), 0);
    ASSERT_TRUE(first);
    ASSERT_TRUE(first->tuplet());
    EXPECT_EQ(first->tuplet()->baseLen(), TDuration(DurationType::V_EIGHTH));

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameDoubleDotAfterCommand)
{
    // [GIVEN] An eighth triplet waiting
    MasterScore* score = noteNameTupletScore(DurationType::V_EIGHTH);
    ASSERT_TRUE(score);

    // [WHEN] A double dot is added, then a letter entered
    pressDot(score, 2);
    enterLetter(score);

    // [THEN] The first note is double-dotted, in the eighth triplet
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8.. r32 r8] r4 r2");
    EXPECT_EQ(score->inputState().tick(), Fraction(7, 48));
    const ChordRest* first = chordRestAt(score->measureAtIdx(0), 0);
    ASSERT_TRUE(first);
    ASSERT_TRUE(first->tuplet());
    EXPECT_EQ(first->tuplet()->baseLen(), TDuration(DurationType::V_EIGHTH));

    delete score;
}

//-----------------------------------------
//    tupletPreview in By note name input
//     the tuplet waiting for a note, whose length is known
//-----------------------------------------

TEST_F(Engraving_TupletTests, tupletPreviewPendingNoteName)
{
    // [GIVEN] An eighth triplet waiting
    MasterScore* score = noteNameTupletScore(DurationType::V_EIGHTH);
    ASSERT_TRUE(score);

    // [WHEN] Its preview is asked for
    const std::optional<TupletPreview> preview = NoteInput::tupletPreview(score);

    // [THEN] Its length is known while it waits
    ASSERT_TRUE(preview);
    ASSERT_EQ(preview->levels.size(), 1u);
    EXPECT_EQ(preview->levels.back().ticks, Fraction(1, 4));
    EXPECT_EQ(preview->space, Fraction(1, 1));
    EXPECT_TRUE(preview->fits);
    EXPECT_TRUE(preview->sized);

    delete score;
}

TEST_F(Engraving_TupletTests, tupletPreviewPendingNoteNameDoesNotFit)
{
    // [GIVEN] A quarter triplet waiting on beat 4
    MasterScore* score = noteNameBeat4Score();
    ASSERT_TRUE(score);
    ASSERT_TRUE(waitForTuplet(score, true));

    // [WHEN] Its preview is asked for
    const std::optional<TupletPreview> preview = NoteInput::tupletPreview(score);

    // [THEN] It would cross the barline
    ASSERT_TRUE(preview);
    ASSERT_EQ(preview->levels.size(), 1u);
    EXPECT_EQ(preview->tick, Fraction(3, 4));
    EXPECT_EQ(preview->levels.back().ticks, Fraction(1, 2));
    EXPECT_EQ(preview->space, Fraction(1, 4));
    EXPECT_FALSE(preview->fits);

    delete score;
}

//-----------------------------------------
//    tuplets nested in a waiting tuplet in By note name
//     input: a tuplet command with a shorter duration than
//     the waiting tuplet's note value nests a tuplet in its
//     first note
//-----------------------------------------

// `outer`, triplet, `inner`, triplet: an `inner` triplet waiting in the first note of an `outer` triplet
static MasterScore* nestedPendingTupletScore(const TDuration& outer = TDuration(DurationType::V_QUARTER),
                                             const TDuration& inner = TDuration(DurationType::V_EIGHTH))
{
    MasterScore* score = noteNameTupletScore(outer, true);
    if (!score) {
        return nullptr;
    }
    score->inputState().setDuration(inner);
    if (!waitForTuplet(score, true)) {
        delete score;
        return nullptr;
    }
    return score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedWaits)
{
    // [GIVEN] A quarter triplet waiting
    MasterScore* score = noteNameTupletScore(DurationType::V_QUARTER, true);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();

    // [WHEN] An eighth and the triplet command are given
    is.setDuration(DurationType::V_EIGHTH);
    ASSERT_TRUE(waitForTuplet(score, true));

    // [THEN] An eighth triplet waits in its first quarter, and nothing is added
    ASSERT_TRUE(is.pendingTupletHere());
    EXPECT_EQ(is.pendingTuplet()->nested.size(), 1u);
    EXPECT_TRUE(NoteInput::pendingTupletFitsHere(score));
    EXPECT_EQ(is.duration().type(), DurationType::V_EIGHTH);
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNested)
{
    // [GIVEN] An eighth triplet waiting in a quarter triplet
    MasterScore* score = nestedPendingTupletScore();
    ASSERT_TRUE(score);

    // [WHEN] C D E are entered
    enterLetter(score, 0);
    enterLetter(score, 1);
    enterLetter(score, 2);

    // [THEN] Both tuplets are added with the first note
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[ 3:2[8 8 8] r4 r4] r2");
    EXPECT_FALSE(score->inputState().pendingTuplet());
    EXPECT_EQ(score->inputState().tick(), Fraction(1, 6));
    const ChordRest* first = chordRestAt(score->measureAtIdx(0), 0);
    ASSERT_TRUE(first);
    ASSERT_TRUE(first->tuplet());
    ASSERT_TRUE(first->tuplet()->tuplet());
    EXPECT_EQ(first->tuplet()->baseLen(), TDuration(DurationType::V_EIGHTH));
    EXPECT_EQ(first->tuplet()->tuplet()->baseLen(), TDuration(DurationType::V_QUARTER));

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedDotted)
{
    // [GIVEN] A dotted eighth triplet waiting in a dotted quarter triplet
    MasterScore* score = nestedPendingTupletScore(DurationTypeWithDots(DurationType::V_QUARTER, 1),
                                                  DurationTypeWithDots(DurationType::V_EIGHTH, 1));
    ASSERT_TRUE(score);

    // [WHEN] C D E are entered
    enterLetter(score, 0);
    enterLetter(score, 1);
    enterLetter(score, 2);

    // [THEN] Both dotted tuplets are added with the first note
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[ 3:2[8. 8. 8.] r4. r4.] r4");
    EXPECT_EQ(score->inputState().tick(), Fraction(1, 4));

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedDoubleDotted)
{
    // [GIVEN] A double-dotted eighth triplet waiting in a double-dotted quarter triplet
    MasterScore* score = nestedPendingTupletScore(DurationTypeWithDots(DurationType::V_QUARTER, 2),
                                                  DurationTypeWithDots(DurationType::V_EIGHTH, 2));
    ASSERT_TRUE(score);

    // [WHEN] C D E are entered
    enterLetter(score, 0);
    enterLetter(score, 1);
    enterLetter(score, 2);

    // [THEN] Both double-dotted tuplets are added with the first note
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[ 3:2[8.. 8.. 8..] r4.. r4..] r8");
    EXPECT_EQ(score->inputState().tick(), Fraction(7, 24));

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedUndo)
{
    // [GIVEN] An eighth triplet in a quarter triplet, which a letter took up
    MasterScore* score = nestedPendingTupletScore();
    ASSERT_TRUE(score);
    enterLetter(score);

    // [WHEN] The note is undone
    score->undoRedo(true, nullptr);

    // [THEN] Both tuplets go, and both wait again
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
    ASSERT_TRUE(score->inputState().pendingTupletHere());
    EXPECT_EQ(score->inputState().pendingTuplet()->nested.size(), 1u);

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedCancel)
{
    // [GIVEN] An eighth triplet waiting in a quarter triplet
    MasterScore* score = nestedPendingTupletScore();
    ASSERT_TRUE(score);
    InputState& is = score->inputState();

    // [WHEN] It is cancelled
    NoteInput::cancelPendingTuplet(score);

    // [THEN] Only the inner triplet goes: the outer one still waits, with its note value
    ASSERT_TRUE(is.pendingTupletHere());
    EXPECT_TRUE(is.pendingTuplet()->nested.empty());
    EXPECT_EQ(is.duration().type(), DurationType::V_QUARTER);
    const std::optional<TupletPreview> preview = NoteInput::tupletPreview(score);
    ASSERT_TRUE(preview);
    EXPECT_EQ(preview->levels.size(), 1u);

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedCancelAllLevels)
{
    // [GIVEN] An eighth triplet waiting in a quarter triplet
    MasterScore* score = nestedPendingTupletScore();
    ASSERT_TRUE(score);
    InputState& is = score->inputState();

    // [WHEN] All levels are cancelled, as when the input position moves away
    NoteInput::cancelPendingTuplet(score, true);

    // [THEN] Nothing waits, and the quarter that sized the outer triplet comes back
    EXPECT_FALSE(is.pendingTuplet());
    EXPECT_EQ(is.duration().type(), DurationType::V_QUARTER);

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedUndoAfterEscape)
{
    // [GIVEN] An eighth triplet in a quarter triplet: Escape cancels the inner one, and a letter takes up the outer one
    MasterScore* score = nestedPendingTupletScore();
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.forgetPendingTuplets();
    NoteInput::cancelPendingTuplet(score);
    ASSERT_TRUE(is.pendingTupletHere());
    ASSERT_TRUE(is.pendingTuplet()->nested.empty());
    enterLetter(score);
    ASSERT_EQ(rhythm(score->measureAtIdx(0)), "3:2[4 r4 r4] r2");

    // [WHEN] The note is undone
    score->undoRedo(true, nullptr);

    // [THEN] The outer triplet waits again, without the inner one
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
    ASSERT_TRUE(is.pendingTupletHere());
    EXPECT_TRUE(is.pendingTuplet()->nested.empty());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedAskedAgain)
{
    // [GIVEN] An eighth triplet waiting in a quarter triplet
    MasterScore* score = nestedPendingTupletScore();
    ASSERT_TRUE(score);

    // [WHEN] The quintuplet command is given, then a letter
    ASSERT_TRUE(waitForTuplet(score, true, Fraction(5, 4)));
    ASSERT_EQ(score->inputState().pendingTuplet()->nested.size(), 1u);
    enterLetter(score);

    // [THEN] An eighth quintuplet replaces the inner triplet only
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[ 5:4[8 r8 r8 r8 r8] r4] r2");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedAskedAgainNotShorter)
{
    // [GIVEN] An eighth triplet waiting in a quarter triplet
    MasterScore* score = nestedPendingTupletScore();
    ASSERT_TRUE(score);

    // [WHEN] A quarter and the triplet command are given, then a letter
    pressDuration(score, DurationType::V_QUARTER);
    ASSERT_TRUE(waitForTuplet(score, true));
    ASSERT_EQ(score->inputState().pendingTuplet()->nested.size(), 1u);
    enterLetter(score);

    // [THEN] A quarter triplet replaces the inner triplet: it isn't shorter, so it doesn't nest
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[ 3:2[4 r4 r4] r4] r2");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedAskedAgainDoesNotFit)
{
    // [GIVEN] An eighth triplet waiting in a quarter triplet, replaced by a half triplet
    MasterScore* score = nestedPendingTupletScore();
    ASSERT_TRUE(score);
    pressDuration(score, DurationType::V_HALF);
    ASSERT_TRUE(waitForTuplet(score, true));
    ASSERT_FALSE(NoteInput::pendingTupletFitsHere(score));

    // [WHEN] A letter is entered
    const muse::Ret ret = enterLetter(score);

    // [THEN] A half triplet doesn't fit in the quarter triplet: it is refused
    EXPECT_EQ(editErrorFromRet(ret), EditError::NO_SPACE_FOR_TUPLET);
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "R");
    EXPECT_TRUE(score->inputState().pendingTupletHere());

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedThird)
{
    // [GIVEN] An eighth triplet waiting in a quarter triplet
    MasterScore* score = nestedPendingTupletScore();
    ASSERT_TRUE(score);

    // [WHEN] A 16th and the triplet command are given, then a letter
    pressDuration(score, DurationType::V_16TH);
    ASSERT_TRUE(waitForTuplet(score, true));
    ASSERT_EQ(score->inputState().pendingTuplet()->nested.size(), 2u);
    enterLetter(score);

    // [THEN] A 16th triplet goes in the eighth triplet
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[ 3:2[ 3:2[16 r16 r16] r8 r8] r4 r4] r2");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedDivided)
{
    // [GIVEN] A quarter divided into a triplet
    MasterScore* score = noteNameTupletScore(DurationType::V_QUARTER, false);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();

    // [WHEN] A 16th is divided into a triplet, then a letter entered
    is.setDuration(DurationType::V_16TH);
    ASSERT_TRUE(waitForTuplet(score, false));
    ASSERT_EQ(is.pendingTuplet()->nested.size(), 1u);
    EXPECT_EQ(is.duration().type(), DurationType::V_32ND);
    enterLetter(score);

    // [THEN] Three 32nds in the time of a 16th go in the first eighth
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[ 3:2[32 r32 r32] r16 r8 r8] r4 r2");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedDividedNoteValue)
{
    // [GIVEN] A quarter divided into a triplet: the input duration is its note value, an eighth
    MasterScore* score = noteNameTupletScore(DurationType::V_QUARTER, false);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();

    // [WHEN] The triplet command is given again, then a letter
    ASSERT_TRUE(waitForTuplet(score, false));
    ASSERT_EQ(is.pendingTuplet()->nested.size(), 1u);
    EXPECT_EQ(is.duration().type(), DurationType::V_16TH);
    enterLetter(score);

    // [THEN] The first eighth is divided into three 16ths
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[ 3:2[16 r16 r16] r8 r8] r4 r2");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameNestedDividedOtherRatio)
{
    // [GIVEN] A quarter divided into a triplet: the input duration is its note value, an eighth
    MasterScore* score = noteNameTupletScore(DurationType::V_QUARTER, false);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();

    // [WHEN] The quintuplet command is given, then a letter
    ASSERT_TRUE(waitForTuplet(score, false, Fraction(5, 4)));
    ASSERT_EQ(is.pendingTuplet()->nested.size(), 1u);
    EXPECT_EQ(is.duration().type(), DurationType::V_32ND);
    enterLetter(score);

    // [THEN] The first eighth is divided into five 32nds
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[ 5:4[32 r32 r32 r32 r32] r8 r8] r4 r2");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameDottedDoesNotNest)
{
    // [GIVEN] An eighth triplet waiting
    MasterScore* score = noteNameTupletScore(DurationType::V_EIGHTH);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();

    // [WHEN] A dotted eighth and the triplet command are given, then a letter
    is.setDuration(DurationTypeWithDots(DurationType::V_EIGHTH, 1));
    ASSERT_TRUE(waitForTuplet(score, true));
    EXPECT_TRUE(is.pendingTuplet()->nested.empty());
    enterLetter(score);

    // [THEN] A dotted eighth isn't shorter than an eighth: its triplet replaces the first
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8. r8. r8.] r8 r2");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletNoteNameDoubleDottedDoesNotNest)
{
    // [GIVEN] A dotted eighth triplet waiting
    MasterScore* score = noteNameTupletScore(DurationTypeWithDots(DurationType::V_EIGHTH, 1));
    ASSERT_TRUE(score);
    InputState& is = score->inputState();

    // [WHEN] A double-dotted eighth and the triplet command are given, then a letter
    is.setDuration(DurationTypeWithDots(DurationType::V_EIGHTH, 2));
    ASSERT_TRUE(waitForTuplet(score, true));
    EXPECT_TRUE(is.pendingTuplet()->nested.empty());
    enterLetter(score);

    // [THEN] A double-dotted eighth isn't shorter than a dotted one: its triplet replaces the first
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(rhythm(score->measureAtIdx(0)), "3:2[8.. r8.. r8..] r16 r2");

    delete score;
}

TEST_F(Engraving_TupletTests, pendingTupletDurationNeverNests)
{
    // [GIVEN] By duration input, with a quarter triplet waiting
    MasterScore* score = pendingTupletScore(NoteEntryMethod::BY_DURATION);
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setDuration(DurationType::V_QUARTER);
    ASSERT_TRUE(waitForTuplet(score, true));

    // [WHEN] An eighth and the triplet command are given
    is.setDuration(DurationType::V_EIGHTH);
    ASSERT_TRUE(waitForTuplet(score, true));

    // [THEN] It replaces the waiting tuplet: tuplets nest only in By note name input
    ASSERT_TRUE(is.pendingTuplet());
    EXPECT_TRUE(is.pendingTuplet()->nested.empty());

    delete score;
}

TEST_F(Engraving_TupletTests, tupletPreviewPendingNested)
{
    // [GIVEN] An eighth triplet waiting in a quarter triplet
    MasterScore* score = nestedPendingTupletScore();
    ASSERT_TRUE(score);

    // [WHEN] Its preview is asked for
    const std::optional<TupletPreview> preview = NoteInput::tupletPreview(score);

    // [THEN] Two levels, from the outermost in, in score time
    ASSERT_TRUE(preview);
    ASSERT_EQ(preview->levels.size(), 2u);
    EXPECT_EQ(preview->levels[0].ticks, Fraction(1, 2));
    EXPECT_EQ(preview->levels[1].ticks, Fraction(1, 6));
    EXPECT_EQ(preview->levels[1].ratio, Fraction(3, 2));
    EXPECT_TRUE(preview->fits);

    delete score;
}
