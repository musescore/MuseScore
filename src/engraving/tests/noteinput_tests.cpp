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

#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/input.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/timesig.h"
#include "engraving/editing/edittie.h"
#include "engraving/editing/edittimesig.h"
#include "engraving/editing/noteinput.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

static const muse::io::path_t NOTEINPUT_DATA_DIR("noteinput_data/");

class Engraving_NoteInputTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_score = ScoreRW::readScore(NOTEINPUT_DATA_DIR + "empty.mscx");
        ASSERT_TRUE(m_score);

        InputState& is = m_score->inputState();
        is.setTrack(0);
        is.setDuration(DurationType::V_QUARTER);
        is.setNoteEntryMode(true);
        is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
    }

    void TearDown() override
    {
        delete m_score;
    }

    // Fills the last measure with quarter notes C D E F, in By duration input
    void fillLastMeasure()
    {
        m_score->inputState().setSegment(m_score->lastMeasure()->first(SegmentType::ChordRest));
        m_score->transactionManager()->transaction(TranslatableString::untranslatable("Note input tests"), [&](Transaction& tx) {
            for (int pitch : { 60, 62, 64, 65 }) {
                NoteVal nval(pitch);
                NoteInput::addPitch(tx, m_score, nval, false);
            }
        });
    }

    Note* lastNote() const
    {
        EngravingItem* item = m_score->lastMeasure()->last(SegmentType::ChordRest)->element(0);
        return item && item->isChord() ? toChord(item)->upNote() : nullptr;
    }

    void moveBeyondScore()
    {
        InputState& is = m_score->inputState();
        is.setSegment(m_score->lastMeasure()->last(SegmentType::ChordRest));
        is.setBeyondScore(true);
    }

    // A letter in Insert input
    muse::Ret insertNote(int step)
    {
        m_score->inputState().setNoteEntryMethod(NoteEntryMethod::TIMEWISE);
        return m_score->transactionManager()->transaction(TranslatableString::untranslatable("Note input tests"), [&](Transaction& tx) {
            NoteInput::addPitch(tx, m_score, NoteInputParams { step }, false, false);
        });
    }

    // The note values in voice 1 of a measure, e.g. "4 r4 r2" (r = rest, R = measure rest)
    static std::string rhythm(Measure* measure)
    {
        std::string result;
        for (Segment* s = measure->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
            const ChordRest* cr = toChordRest(s->element(0));
            if (!cr) {
                continue;
            }
            result += result.empty() ? "" : " ";
            if (cr->durationType().type() == DurationType::V_MEASURE) {
                result += "R";
                continue;
            }
            result += cr->isRest() ? "r" : "";
            result += std::to_string(1 << (static_cast<int>(cr->durationType().type()) - static_cast<int>(DurationType::V_WHOLE)));
            result += std::string(cr->durationType().dots(), '.');
            if (cr->isChord() && toChord(cr)->upNote()->tieFor()) {
                result += "~";
            }
        }
        return result;
    }

    // Puts the input position at the start of the score, with C as the pitch
    void startInputAtScoreStart()
    {
        InputState& is = m_score->inputState();
        is.setSegment(m_score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
        is.setNotes({ NoteVal(60) });
    }

    void pressDuration(DurationType duration)
    {
        m_score->transactionManager()->transaction(TranslatableString::untranslatable("Note input tests"), [&](Transaction& tx) {
            NoteInput::setDuration(tx, m_score, duration);
        });
    }

    // The "dot" command in note input, applied to the previous (selected) note
    void dotPrevious(int dots)
    {
        m_score->transactionManager()->transaction(TranslatableString::untranslatable("Note input tests"), [&](Transaction& tx) {
            NoteInput::toggleDots(tx, m_score, dots, true /*toggleForSelectionOnly*/);
        });
    }

    void toggleTie()
    {
        m_score->transactionManager()->transaction(TranslatableString::untranslatable("Note input tests"), [&](Transaction&) {
            EditTie::cmdToggleTie(m_score);
        });
    }

    Measure* measureAt(int index) const
    {
        Measure* m = m_score->firstMeasure();
        for (int i = 0; m && i < index; ++i) {
            m = m->nextMeasure();
        }
        return m;
    }

    // The end of the chain of tied notes around the selected note
    Fraction tieChainEnd() const
    {
        const EngravingItem* e = m_score->selection().element();
        if (!e || !e->isNote()) {
            return Fraction(-1, 1);
        }
        const Note* note = toNote(e);
        while (note->tieBack()) {
            note = note->tieBack()->startNote();
        }
        while (note->tieFor() && note->tieFor()->endNote()) {
            note = note->tieFor()->endNote();
        }
        return note->chord()->tick() + note->chord()->actualTicks();
    }

    // 4 4 4 8 followed by `last`: the last note is tied over the barline and selected, the input position is behind it
    void enterTiedPrevious(DurationType last, bool atScoreEnd = false)
    {
        startInputAtScoreStart();
        if (atScoreEnd) {
            m_score->inputState().setSegment(m_score->lastMeasure()->first(SegmentType::ChordRest));
        }
        for (DurationType duration : { DurationType::V_QUARTER, DurationType::V_QUARTER, DurationType::V_QUARTER,
                                       DurationType::V_EIGHTH, last }) {
            pressDuration(duration);
        }
    }

    MasterScore* m_score = nullptr;
};

TEST_F(Engraving_NoteInputTests, insertBeyondScoreAddsMeasure)
{
    // [GIVEN] A full last measure, its last note selected, and the input position past the end of the score
    Measure* last = m_score->lastMeasure();
    fillLastMeasure();
    ASSERT_EQ(rhythm(last), "4 4 4 4");
    m_score->select(lastNote());
    moveBeyondScore();
    const size_t measures = m_score->nmeasures();

    // [WHEN] A note is entered in Insert input
    const muse::Ret ret = insertNote(0);

    // [THEN] It goes in a new measure in the same time signature, and the last measure stays as it was
    EXPECT_TRUE(ret);
    EXPECT_TRUE(m_score->sanityCheck());
    EXPECT_EQ(rhythm(last), "4 4 4 4");
    ASSERT_EQ(m_score->nmeasures(), measures + 1);
    EXPECT_EQ(m_score->lastMeasure()->ticks(), Fraction(4, 4));
    EXPECT_EQ(rhythm(m_score->lastMeasure()), "4 r4 r2");
    EXPECT_FALSE(m_score->inputState().beyondScore());
}

TEST_F(Engraving_NoteInputTests, insertBeyondScoreWithoutSelectionAddsMeasure)
{
    // [GIVEN] A full last measure, nothing selected, and the input position past the end of the score
    Measure* last = m_score->lastMeasure();
    fillLastMeasure();
    ASSERT_EQ(rhythm(last), "4 4 4 4");
    m_score->deselectAll();
    moveBeyondScore();
    const size_t measures = m_score->nmeasures();

    // [WHEN] A note is entered in Insert input
    const muse::Ret ret = insertNote(0);

    // [THEN] It goes in a new measure in the same time signature, and the last measure stays as it was
    EXPECT_TRUE(ret);
    EXPECT_TRUE(m_score->sanityCheck());
    EXPECT_EQ(rhythm(last), "4 4 4 4");
    ASSERT_EQ(m_score->nmeasures(), measures + 1);
    EXPECT_EQ(m_score->lastMeasure()->ticks(), Fraction(4, 4));
    EXPECT_EQ(rhythm(m_score->lastMeasure()), "4 r4 r2");
    EXPECT_FALSE(m_score->inputState().beyondScore());
}

TEST_F(Engraving_NoteInputTests, insertAfterNoteBeyondScoreGrowsMeasure)
{
    // [GIVEN] A first note entered past the end of the score in Insert input, in a new measure
    fillLastMeasure();
    m_score->select(lastNote());
    moveBeyondScore();
    const size_t measures = m_score->nmeasures();
    insertNote(0);
    ASSERT_EQ(m_score->nmeasures(), measures + 1);
    Measure* added = m_score->lastMeasure();
    ASSERT_EQ(rhythm(added), "4 r4 r2");

    // [WHEN] The next note is entered
    const muse::Ret ret = insertNote(1);

    // [THEN] It is inserted in front of the rests, and the measure grows
    EXPECT_TRUE(ret);
    EXPECT_TRUE(m_score->sanityCheck());
    EXPECT_EQ(m_score->nmeasures(), measures + 1);
    EXPECT_EQ(added->ticks(), Fraction(5, 4));
    EXPECT_EQ(rhythm(added), "4 4 r4 r2");
}

//-----------------------------------------
//    cursor after changing the length of a tied previous note ("to previous" dot in note input)
//-----------------------------------------

// 8~2.. dotted becomes 8~1~2: the cursor goes after the last of the three pieces
TEST_F(Engraving_NoteInputTests, tiedCursorAfterDottingThreePieceChain)
{
    enterTiedPrevious(DurationType::V_WHOLE);
    InputState& is = m_score->inputState();
    ASSERT_EQ(rhythm(measureAt(1)), "2.. r8");
    EXPECT_EQ(is.tick(), Fraction(15, 8));

    dotPrevious(1);
    EXPECT_EQ(rhythm(measureAt(0)), "4 4 4 8 8~");
    EXPECT_EQ(rhythm(measureAt(1)), "1~");
    EXPECT_EQ(rhythm(measureAt(2)), "2 r2");
    EXPECT_EQ(tieChainEnd(), Fraction(5, 2));
    EXPECT_EQ(is.tick(), Fraction(5, 2));
    ASSERT_TRUE(is.segment());
    EXPECT_EQ(is.segment()->tick(), Fraction(5, 2));
}

// a breve and two dots make a four-piece chain
TEST_F(Engraving_NoteInputTests, tiedCursorAfterDoubleDottingLongChain)
{
    enterTiedPrevious(DurationType::V_BREVE);
    InputState& is = m_score->inputState();

    dotPrevious(2);
    EXPECT_EQ(rhythm(measureAt(1)), "1~");
    EXPECT_EQ(rhythm(measureAt(2)), "1~");
    EXPECT_EQ(rhythm(measureAt(3)), "1");
    EXPECT_EQ(tieChainEnd(), Fraction(4, 1));
    EXPECT_EQ(is.tick(), Fraction(4, 1));
    ASSERT_TRUE(is.segment());
    EXPECT_EQ(is.segment()->tick(), Fraction(4, 1));
}

// a two-piece chain stays two pieces
TEST_F(Engraving_NoteInputTests, tiedCursorAfterDottingTwoPieceChain)
{
    enterTiedPrevious(DurationType::V_HALF);
    InputState& is = m_score->inputState();
    ASSERT_EQ(rhythm(measureAt(1)), "4. r8 r2");

    dotPrevious(1);
    EXPECT_EQ(rhythm(measureAt(1)), "2 r2");
    EXPECT_EQ(tieChainEnd(), Fraction(3, 2));
    EXPECT_EQ(is.tick(), Fraction(3, 2));
    ASSERT_TRUE(is.segment());
    EXPECT_EQ(is.segment()->tick(), Fraction(3, 2));
}

TEST_F(Engraving_NoteInputTests, tiedCursorAfterDoubleDottingTwoPieceChain)
{
    enterTiedPrevious(DurationType::V_HALF);
    InputState& is = m_score->inputState();

    dotPrevious(2);
    EXPECT_EQ(rhythm(measureAt(1)), "2.. r8");
    EXPECT_EQ(tieChainEnd(), Fraction(15, 8));
    EXPECT_EQ(is.tick(), Fraction(15, 8));
}

// in note input the duration key sets the input duration only, so the position stays
TEST_F(Engraving_NoteInputTests, tiedCursorAfterSetDurationOnTiedNote)
{
    enterTiedPrevious(DurationType::V_HALF);
    InputState& is = m_score->inputState();
    is.setNoteEntryMethod(NoteEntryMethod::DEFAULT);
    const Fraction tick = is.tick();

    pressDuration(DurationType::V_QUARTER);
    EXPECT_EQ(rhythm(measureAt(1)), "4. r8 r2");
    EXPECT_EQ(is.tick(), tick);
    EXPECT_EQ(is.tick(), tieChainEnd());
}

// no tie: the position follows the dotted note
TEST_F(Engraving_NoteInputTests, tiedCursorAfterDottingUntiedNote)
{
    startInputAtScoreStart();
    pressDuration(DurationType::V_QUARTER);
    pressDuration(DurationType::V_QUARTER);

    dotPrevious(1);
    EXPECT_EQ(rhythm(measureAt(0)), "4 4. r8 r4");
    EXPECT_EQ(m_score->inputState().tick(), Fraction(5, 8));
}

// the chain reaches the last measure of the score
TEST_F(Engraving_NoteInputTests, tiedCursorAfterDottingThreePieceChainAtScoreEnd)
{
    enterTiedPrevious(DurationType::V_WHOLE, true /*atScoreEnd*/);
    InputState& is = m_score->inputState();
    EXPECT_EQ(is.tick(), tieChainEnd());

    dotPrevious(1);
    EXPECT_TRUE(m_score->sanityCheck());
    EXPECT_EQ(is.tick(), tieChainEnd());
}

TEST_F(Engraving_NoteInputTests, tiedCursorAfterDottingTwoPieceChainAtScoreEnd)
{
    enterTiedPrevious(DurationType::V_HALF, true /*atScoreEnd*/);
    InputState& is = m_score->inputState();

    dotPrevious(1);
    EXPECT_TRUE(m_score->sanityCheck());
    EXPECT_EQ(is.tick(), tieChainEnd());
}

// The dotted note is already tied to a later note: the cursor goes after the dotted note's own pieces,
// not after the later note
TEST_F(Engraving_NoteInputTests, tiedCursorAfterDottingNoteTiedToLaterNote)
{
    // [GIVEN] A quarter at the end of a measure tied to a half in the next one, the input position on the quarter
    startInputAtScoreStart();
    for (DurationType duration : { DurationType::V_QUARTER, DurationType::V_QUARTER, DurationType::V_QUARTER,
                                   DurationType::V_QUARTER, DurationType::V_HALF }) {
        pressDuration(duration);
    }
    Chord* quarter = toChord(measureAt(0)->last(SegmentType::ChordRest)->element(0));
    m_score->select(quarter->upNote());
    toggleTie();
    ASSERT_EQ(rhythm(measureAt(0)), "4 4 4 4~");
    ASSERT_EQ(rhythm(measureAt(1)), "2 r2");
    InputState& is = m_score->inputState();
    is.setSegment(quarter->segment());
    is.setLastSegment(quarter->segment());
    is.setDuration(DurationType::V_QUARTER);
    m_score->select(quarter->upNote());
    ASSERT_EQ(is.tick(), Fraction(3, 4));

    // [WHEN] The quarter is dotted
    dotPrevious(1);

    // [THEN] The cursor is behind the dotted note, in front of what is left of the half
    EXPECT_TRUE(m_score->sanityCheck());
    EXPECT_EQ(rhythm(measureAt(1)), "8 8 4 r2");
    EXPECT_EQ(is.tick(), Fraction(9, 8));
}

// a rest dotted across a barline
TEST_F(Engraving_NoteInputTests, cursorAfterDottingPreviousRestAcrossBarline)
{
    // [GIVEN] 4 4 4 8 and then a quarter rest: it is split over the barline, the first piece is selected
    startInputAtScoreStart();
    for (DurationType duration : { DurationType::V_QUARTER, DurationType::V_QUARTER, DurationType::V_QUARTER,
                                   DurationType::V_EIGHTH }) {
        pressDuration(duration);
    }
    InputState& is = m_score->inputState();
    is.setRest(true);
    pressDuration(DurationType::V_QUARTER);
    is.setRest(false);
    ASSERT_EQ(rhythm(measureAt(0)), "4 4 4 8 r8");
    ASSERT_EQ(rhythm(measureAt(1)), "r8 r8 r4 r2");
    ASSERT_EQ(is.tick(), Fraction(9, 8));

    // [WHEN] The rest is dotted
    dotPrevious(1);

    // [THEN] The cursor is at the end of the dotted rest
    EXPECT_TRUE(m_score->sanityCheck());
    EXPECT_EQ(rhythm(measureAt(0)), "4 4 4 8 r8");
    EXPECT_EQ(rhythm(measureAt(1)), "r4. r8 r2");
    EXPECT_EQ(is.tick(), Fraction(11, 8));
}

// 4/4: C dotted quarter, D half; dotting D moves the cursor to the eighth rest in bar 2
TEST_F(Engraving_NoteInputTests, tiedCursorAfterDottingHalfAcrossBarline)
{
    // [GIVEN] C dotted quarter and D half
    startInputAtScoreStart();
    InputState& is = m_score->inputState();
    m_score->transactionManager()->transaction(TranslatableString::untranslatable("Note input tests"), [&](Transaction& tx) {
        TDuration dottedQuarter(DurationType::V_QUARTER);
        dottedQuarter.setDots(1);
        is.setDuration(dottedQuarter);
        NoteVal c(60);
        NoteInput::addPitch(tx, m_score, c, false);
        is.setDuration(DurationType::V_HALF);
        NoteVal d(62);
        NoteInput::addPitch(tx, m_score, d, false);
    });
    ASSERT_EQ(rhythm(measureAt(0)), "4. 2 r8");

    // [WHEN] D is dotted
    dotPrevious(1);

    // [THEN] D is tied over the barline, and the cursor is on the eighth rest after it in bar 2
    EXPECT_TRUE(m_score->sanityCheck());
    EXPECT_EQ(rhythm(measureAt(0)), "4. 8~ 2~");
    EXPECT_EQ(rhythm(measureAt(1)), "8 r8 r4 r2");
    EXPECT_EQ(is.tick(), Fraction(9, 8));
    ASSERT_TRUE(is.segment());
    EXPECT_EQ(is.segment()->measure(), measureAt(1));
    const EngravingItem* atCursor = is.segment()->element(0);
    ASSERT_TRUE(atCursor && atCursor->isRest());
    EXPECT_EQ(toRest(atCursor)->durationType().type(), DurationType::V_EIGHTH);
}

// A staff in local 2/4 under a 4/4 score: its quarter lasts a half of score time. The quarter starts in the middle
// of the bar, so dotting it ties it over the barline
TEST_F(Engraving_NoteInputTests, tiedCursorAfterDottingOnStretchedStaff)
{
    // [GIVEN] The first staff in local 2/4, holding a quarter rest and a quarter
    TimeSig* ts = Factory::createTimeSig(m_score->dummy());
    ts->setSig(Fraction(2, 4), TimeSigType::NORMAL);
    m_score->transactionManager()->transaction(TranslatableString::untranslatable("Note input tests"), [&](Transaction& tx) {
        EditTimeSig::addTimeSig(tx, m_score, m_score->firstMeasure(), 0, ts, true /*local*/);
    });
    ASSERT_EQ(m_score->staff(0)->timeStretch(Fraction(0, 1)), Fraction(1, 2));
    startInputAtScoreStart();
    InputState& is = m_score->inputState();
    is.setRest(true);
    pressDuration(DurationType::V_QUARTER);
    is.setRest(false);
    pressDuration(DurationType::V_QUARTER);
    ASSERT_EQ(rhythm(measureAt(0)), "r4 4");

    // [WHEN] The quarter is dotted
    dotPrevious(1);

    // [THEN] The cursor is behind the tied eighth in the next bar
    EXPECT_TRUE(m_score->sanityCheck());
    EXPECT_EQ(rhythm(measureAt(0)), "r4 4~");
    EXPECT_EQ(rhythm(measureAt(1)), "8 r8 r4");
    EXPECT_EQ(tieChainEnd(), Fraction(5, 4));
    EXPECT_EQ(is.tick(), Fraction(5, 4));
}

// The last eighth of a triplet cannot be dotted. It is tied to the eighth after the triplet, and the input position
// is on it: the cursor stops on that eighth, as after any note which keeps its length
TEST_F(Engraving_NoteInputTests, tiedCursorAfterRejectedDotInTriplet)
{
    // [GIVEN] A triplet of eighths, its last note tied to an ordinary eighth
    startInputAtScoreStart();
    InputState& is = m_score->inputState();
    pressDuration(DurationType::V_QUARTER);
    Chord* first = toChord(measureAt(0)->first(SegmentType::ChordRest)->element(0));
    m_score->transactionManager()->transaction(TranslatableString::untranslatable("Note input tests"), [&](Transaction& tx) {
        m_score->addTuplet(tx, first, Fraction(3, 2), TupletNumberType::SHOW_NUMBER, TupletBracketType::AUTO_BRACKET);
    });
    is.setSegment(m_score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    for (int i = 0; i < 4; ++i) {
        pressDuration(DurationType::V_EIGHTH);
    }
    Chord* third = toChord(m_score->tick2segment(Fraction(1, 6), false, SegmentType::ChordRest)->element(0));
    m_score->select(third->upNote());
    toggleTie();
    ASSERT_TRUE(third->upNote()->tieFor());
    is.setSegment(third->segment());
    is.setDuration(DurationType::V_EIGHTH);
    m_score->select(third->upNote());
    ASSERT_EQ(is.tick(), Fraction(1, 6));
    const std::string before = rhythm(measureAt(0));

    // [WHEN] The dot is pressed
    dotPrevious(1);

    // [THEN] Nothing changes length, and the cursor is on the tied eighth
    EXPECT_EQ(rhythm(measureAt(0)), before);
    EXPECT_EQ(is.tick(), Fraction(1, 4));
}
