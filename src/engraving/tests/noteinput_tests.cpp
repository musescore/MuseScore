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
#include "engraving/dom/input.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/editing/navigation.h"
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
        }
        return result;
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

TEST_F(Engraving_NoteInputTests, resolvePitchBeyondScoreUsesLastNote)
{
    // [GIVEN] A last measure ending on C5 preceded by C4, and the input position past the end of the score
    InputState& is = m_score->inputState();
    is.setSegment(m_score->lastMeasure()->first(SegmentType::ChordRest));
    m_score->transactionManager()->transaction(TranslatableString::untranslatable("Note input tests"), [&](Transaction& tx) {
        for (int pitch : { 60, 60, 60, 72 }) {
            NoteVal nval(pitch);
            NoteInput::addPitch(tx, m_score, nval, false);
        }
    });
    ASSERT_TRUE(is.beyondScore());

    // [WHEN] Note B (step 6) is resolved and entered beyond the score
    NoteInputParams params;
    ASSERT_TRUE(NoteInput::resolveNoteInputParams(m_score, 6, false, params));
    EXPECT_EQ(params.step, 5 * 7 + 6);

    is.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    m_score->transactionManager()->transaction(TranslatableString::untranslatable("Note input tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, m_score, params, false, false);
    });

    // [THEN] The new note is B4 (MIDI 71, closest to C5), not B3 (MIDI 59, closest to C4)
    const ChordRest* cr = m_score->lastMeasure()->first(SegmentType::ChordRest)->cr(0);
    ASSERT_TRUE(cr && cr->isChord());
    EXPECT_EQ(toChord(cr)->upNote()->pitch(), 71);
}

TEST_F(Engraving_NoteInputTests, noteBeyondScoreIgnoresPreviousMeasureAccidental)
{
    // [GIVEN] A last measure in C major containing F#4, and the input position past the end of the score
    InputState& is = m_score->inputState();
    is.setSegment(m_score->lastMeasure()->first(SegmentType::ChordRest));
    m_score->transactionManager()->transaction(TranslatableString::untranslatable("Note input tests"), [&](Transaction& tx) {
        for (int pitch : { 66, 60, 62, 64 }) {
            NoteVal nval(pitch);
            NoteInput::addPitch(tx, m_score, nval, false);
        }
    });
    ASSERT_TRUE(is.beyondScore());

    // [WHEN] F (step 3) is entered by note name beyond the score
    is.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    NoteInputParams params;
    ASSERT_TRUE(NoteInput::resolveNoteInputParams(m_score, 3, false, params));
    m_score->transactionManager()->transaction(TranslatableString::untranslatable("Note input tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, m_score, params, false, false);
    });

    // [THEN] The entered note in the new measure is F4 natural (MIDI 65), not F#4 (MIDI 66)
    const ChordRest* cr = m_score->lastMeasure()->first(SegmentType::ChordRest)->cr(0);
    ASSERT_TRUE(cr && cr->isChord());
    EXPECT_EQ(toChord(cr)->upNote()->pitch(), 65);
}

TEST_F(Engraving_NoteInputTests, nextChordInEmptySecondaryVoiceDoesNotJumpBeyondScore)
{
    // [GIVEN] A note in voice 2 in the first measure, with subsequent measures empty in voice 2
    Measure* first = m_score->firstMeasure();
    Measure* second = first->nextMeasure();
    ASSERT_TRUE(second);

    InputState& is = m_score->inputState();
    is.setTrack(1);
    is.setSegment(first->first(SegmentType::ChordRest));
    is.setDuration(DurationType::V_WHOLE);
    m_score->transactionManager()->transaction(TranslatableString::untranslatable("Note input tests"), [&](Transaction& tx) {
        NoteVal nval(60);
        NoteInput::addPitch(tx, m_score, nval, false);
    });
    // Move back onto the voice 2 note in the first measure
    is.setSegment(first->first(SegmentType::ChordRest));
    m_score->select(toChord(first->first(SegmentType::ChordRest)->cr(1))->upNote());

    // [WHEN] Navigating right (next-chord) into the second measure where voice 2 is empty
    Navigation::move(m_score, u"next-chord");

    // [THEN] Cursor moves to the second measure and does not jump beyond the score
    EXPECT_FALSE(is.beyondScore());
    EXPECT_EQ(is.segment()->measure(), second);
}

TEST_F(Engraving_NoteInputTests, emptySecondaryVoiceCanEnterAndExitBeyondScore)
{
    // [GIVEN] Cursor in voice 2 on the last measure where voice 2 has no elements
    Measure* last = m_score->lastMeasure();
    InputState& is = m_score->inputState();
    is.setTrack(1);
    is.setSegment(last->first(SegmentType::ChordRest));
    m_score->deselectAll();

    // [WHEN] Moving right (next-chord) past the last measure, then back left (prev-chord)
    Navigation::move(m_score, u"next-chord");
    EXPECT_TRUE(is.beyondScore());

    Navigation::move(m_score, u"prev-chord");
    EXPECT_FALSE(is.beyondScore());
    EXPECT_EQ(is.segment()->measure(), last);

    // [WHEN] Moving by measure (next-measure / prev-measure) into and out of beyondScore
    Navigation::move(m_score, u"next-measure");
    EXPECT_TRUE(is.beyondScore());

    Navigation::move(m_score, u"prev-measure");
    EXPECT_FALSE(is.beyondScore());
    EXPECT_EQ(is.segment(), last->first(SegmentType::ChordRest));
}
