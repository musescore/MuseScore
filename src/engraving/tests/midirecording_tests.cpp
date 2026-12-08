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
#include "engraving/dom/chordrest.h"
#include "engraving/dom/engravingobject.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/tie.h"
#include "engraving/editing/midirecorder.h"
#include "engraving/editing/transaction/undostack.h"
#include "engraving/types/constants.h"
#include "engraving/types/fraction.h"

#include "utils/scorerw.h"

namespace mu::engraving {
static const String NOTE_DATA_DIR("note_data/");

class MidiRecordingTests : public ::testing::Test
{
};

TEST_F(MidiRecordingTests, ChordGroupingSameOnsetAndDuration)
{
    // Three notes played together: C4 (60), E4 (64), G4 (67)
    // with slightly different raw times (human jitter: 0ms, 15ms, -10ms)
    // Quarter note at 120 BPM = 480 ticks
    std::vector<RecordedNote> rawNotes = {
        { 60, 90, 0, 475 },
        { 64, 85, 12, 485 },
        { 67, 88, 5, 470 }
    };

    int gridTicks = 120; // 1/16 grid
    std::vector<QuantizedChord> chords = MidiRecorder::analyzeAndQuantize(rawNotes, gridTicks);

    ASSERT_EQ(chords.size(), 1u);
    EXPECT_EQ(chords[0].startTick, 0);
    EXPECT_EQ(chords[0].durationTicks, 480);
    EXPECT_EQ(chords[0].voice, 0);
    ASSERT_EQ(chords[0].pitches.size(), 3u);
    EXPECT_EQ(chords[0].pitches[0], 60);
    EXPECT_EQ(chords[0].pitches[1], 64);
    EXPECT_EQ(chords[0].pitches[2], 67);
}

TEST_F(MidiRecordingTests, PolyphonyOverlappingNotesAssignedToSeparateVoices)
{
    // Note 1: Bass note C4 (60) held for a half note (960 ticks) starting at tick 0
    // Note 2: Melody note G4 (67) quarter note (480 ticks) starting at beat 2 (tick 480)
    std::vector<RecordedNote> rawNotes = {
        { 60, 100, 0, 960 },
        { 67, 95, 480, 480 }
    };

    int gridTicks = 120;
    std::vector<QuantizedChord> chords = MidiRecorder::analyzeAndQuantize(rawNotes, gridTicks);

    ASSERT_EQ(chords.size(), 2u);

    // First note should be in Voice 0
    EXPECT_EQ(chords[0].pitches[0], 60);
    EXPECT_EQ(chords[0].startTick, 0);
    EXPECT_EQ(chords[0].durationTicks, 960);
    EXPECT_EQ(chords[0].voice, 1);

    // Second note overlaps with Voice 1, so it must be allocated to upper Voice 0
    EXPECT_EQ(chords[1].pitches[0], 67);
    EXPECT_EQ(chords[1].startTick, 480);
    EXPECT_EQ(chords[1].durationTicks, 480);
    EXPECT_EQ(chords[1].voice, 0);
}

TEST_F(MidiRecordingTests, WriteChordsToScore)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + u"empty.mscx");
    ASSERT_TRUE(score != nullptr);

    // C-major chord (C4, E4, G4) quarter note at tick 0
    std::vector<QuantizedChord> chords = {
        { 0, 480, 0, { 60, 64, 67 } }
    };

    score->startCmd(TranslatableString::untranslatable("MIDI Recording"));
    MidiRecorder::writeToScore(score, 0 /*staffIdx*/, 0 /*startTick*/, chords);
    score->endCmd();

    Segment* seg = score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest);
    ASSERT_TRUE(seg != nullptr);

    EngravingItem* item = seg->element(0 /*track: staff 0 voice 0*/);
    ASSERT_TRUE(item != nullptr);
    ASSERT_TRUE(item->isChord());

    Chord* chord = toChord(item);
    EXPECT_EQ(chord->ticks(), Fraction(1, 4));
    ASSERT_EQ(chord->notes().size(), 3u);

    std::vector<int> pitches;
    for (Note* n : chord->notes()) {
        pitches.push_back(n->pitch());
    }
    std::sort(pitches.begin(), pitches.end());
    EXPECT_EQ(pitches[0], 60);
    EXPECT_EQ(pitches[1], 64);
    EXPECT_EQ(pitches[2], 67);

    delete score;
}

TEST_F(MidiRecordingTests, WriteMultiVoiceToScore)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + u"empty.mscx");
    ASSERT_TRUE(score != nullptr);

    // Voice 0: Half note (C4=60) from tick 0 to 960
    // Voice 1: Quarter note (G4=67) from tick 480 to 960
    std::vector<QuantizedChord> chords = {
        { 0, 960, 0, { 60 } },
        { 480, 480, 1, { 67 } }
    };

    score->startCmd(TranslatableString::untranslatable("MIDI Recording"));
    MidiRecorder::writeToScore(score, 0 /*staffIdx*/, 0 /*startTick*/, chords);
    score->endCmd();

    // Verify Voice 0 (track 0)
    Segment* seg0 = score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest);
    ASSERT_TRUE(seg0 != nullptr);
    EngravingItem* item0 = seg0->element(0);
    ASSERT_TRUE(item0 != nullptr && item0->isChord());
    EXPECT_EQ(toChord(item0)->ticks(), Fraction(1, 2));
    EXPECT_EQ(toChord(item0)->upNote()->pitch(), 60);

    // Verify Voice 1 (track 1) at tick 480 (Fraction(1, 4))
    Segment* seg1 = score->tick2segment(Fraction(1, 4), false, SegmentType::ChordRest);
    ASSERT_TRUE(seg1 != nullptr);
    EngravingItem* item1 = seg1->element(1);
    ASSERT_TRUE(item1 != nullptr && item1->isChord());
    EXPECT_EQ(toChord(item1)->ticks(), Fraction(1, 4));
    EXPECT_EQ(toChord(item1)->upNote()->pitch(), 67);

    delete score;
}

TEST_F(MidiRecordingTests, BarlineCrossingAndTies)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + u"empty.mscx");
    ASSERT_TRUE(score != nullptr);

    // In 4/4 meter (measure length = 1920 ticks):
    // Note starts at tick 1440 (beat 4) with duration 960 ticks (half note)
    // It spans across the barline (1440 + 960 = 2400 ticks, into measure 2)
    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1 != nullptr);
    int lastBeatTick = m1->endTick().ticks() - 480;
    std::vector<QuantizedChord> chords = {
        { lastBeatTick, 960, 0, { 62 } } // D4 spanning across barline of measure 1
    };

    score->startCmd(TranslatableString::untranslatable("MIDI Recording"));
    MidiRecorder::writeToScore(score, 0, 0, chords);
    score->endCmd();

    Segment* segMeasure1 = score->tick2segment(Fraction::fromTicks(lastBeatTick), false, SegmentType::ChordRest);
    ASSERT_TRUE(segMeasure1 != nullptr);
    EngravingItem* item1 = segMeasure1->element(0);
    ASSERT_TRUE(item1 != nullptr && item1->isChord());
    Chord* chord1 = toChord(item1);
    EXPECT_EQ(chord1->ticks(), Fraction(1, 4)); // truncated to quarter note at barline

    Note* note1 = chord1->upNote();
    ASSERT_TRUE(note1 != nullptr);
    ASSERT_TRUE(note1->tieFor() != nullptr); // must have forward tie!

    // Measure 2, beat 1: tick 1920 = Fraction(1, 1)
    Segment* segMeasure2 = score->tick2segment(m1->endTick(), false, SegmentType::ChordRest);
    ASSERT_TRUE(segMeasure2 != nullptr);
    EngravingItem* item2 = segMeasure2->element(0);
    ASSERT_TRUE(item2 != nullptr && item2->isChord());
    Chord* chord2 = toChord(item2);
    EXPECT_EQ(chord2->ticks(), Fraction(1, 4)); // continuation tied note

    Note* note2 = chord2->upNote();
    ASSERT_TRUE(note2 != nullptr);
    ASSERT_TRUE(note2->tieBack() != nullptr); // must have backward tie!
    EXPECT_EQ(note1->tieFor(), note2->tieBack());

    delete score;
}

TEST_F(MidiRecordingTests, UndoRedoPackage)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + u"empty.mscx");
    ASSERT_TRUE(score != nullptr);

    // Initial state: Measure 1 has a full measure rest in Voice 0
    Segment* initialSeg = score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest);
    ASSERT_TRUE(initialSeg != nullptr);
    ASSERT_TRUE(initialSeg->element(0)->isRest());

    // Record two chords
    std::vector<QuantizedChord> chords = {
        { 0, 480, 0, { 60 } },
        { 480, 480, 0, { 62 } }
    };

    score->startCmd(TranslatableString::untranslatable("MIDI Recording"));
    MidiRecorder::writeToScore(score, 0, 0, chords);
    score->endCmd();

    // Verify notes are inserted
    Segment* afterSeg = score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest);
    ASSERT_TRUE(afterSeg->element(0)->isChord());

    // Single Undo step should revert entire recording session
    score->undoStack()->undo(nullptr);

    // Verify score is reverted to rest
    Segment* revertedSeg = score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest);
    ASSERT_TRUE(revertedSeg != nullptr);
    ASSERT_TRUE(revertedSeg->element(0)->isRest());

    delete score;
}
} // namespace mu::engraving
