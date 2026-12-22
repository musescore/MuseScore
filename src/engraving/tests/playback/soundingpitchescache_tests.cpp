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
#include <limits>

#include "engraving/playback/internal/soundingpitchescache.h"

using namespace mu::engraving;
using namespace muse::mpe;
using namespace muse;

static PitchSet pitchSet(std::initializer_list<int> pitches)
{
    PitchSet result;
    for (int pitch : pitches) {
        result.set(pitch);
    }

    return result;
}

static mpe::NoteEvent makeNoteEventWithPitchLevel(timestamp_t actualTimestamp, duration_t actualDuration, pitch_level_t pitchLevel)
{
    ArrangementContext arrangement;
    arrangement.actualTimestamp = actualTimestamp;
    arrangement.actualDuration = actualDuration;

    PitchContext pitch;
    pitch.nominalPitchLevel = pitchLevel;

    return mpe::NoteEvent(std::move(arrangement), std::move(pitch), ExpressionContext {});
}

static mpe::NoteEvent makeNoteEvent(timestamp_t actualTimestamp, duration_t actualDuration, int midiPitch)
{
    return makeNoteEventWithPitchLevel(actualTimestamp, actualDuration,
                                       (midiPitch - ZERO_PITCH_LEVEL_MIDI_EQUIVALENT) * PITCH_LEVEL_STEP);
}

TEST(Engraving_SoundingPitchesCacheTests, PitchesAt_Empty_ReturnsNone)
{
    // [GIVEN] A finalized cache without notes
    SoundingPitchesCache cache;
    cache.finalize();

    // [THEN] No pitch sounds
    EXPECT_TRUE(cache.pitchesAt(0).none());
}

TEST(Engraving_SoundingPitchesCacheTests, PitchesAt_NoteBounds_StartInclusiveEndExclusive)
{
    // [GIVEN] Two notes, the second one starts where the first one ends
    PlaybackEventsMap events;
    events[0].push_back(makeNoteEvent(-100, 200, 63));
    events[0].push_back(makeNoteEvent(100, 100, 64));

    SoundingPitchesCache cache;
    cache.add(events);
    cache.finalize();

    // [THEN] Each note sounds from its start up to its end
    EXPECT_TRUE(cache.pitchesAt(-101).none());
    EXPECT_EQ(cache.pitchesAt(-100), pitchSet({ 63 }));
    EXPECT_EQ(cache.pitchesAt(99), pitchSet({ 63 }));
    EXPECT_EQ(cache.pitchesAt(100), pitchSet({ 64 }));
    EXPECT_EQ(cache.pitchesAt(199), pitchSet({ 64 }));
    EXPECT_TRUE(cache.pitchesAt(200).none());
}

TEST(Engraving_SoundingPitchesCacheTests, PitchesAt_EventMapKey_Ignored)
{
    // [GIVEN] A note stored under a key that differs from its actual timestamp
    PlaybackEventsMap events;
    events[999999].push_back(makeNoteEvent(100, 100, 64));

    SoundingPitchesCache cache;
    cache.add(events);
    cache.finalize();

    // [THEN] The note sounds at its actual timestamp
    EXPECT_EQ(cache.pitchesAt(100), pitchSet({ 64 }));
    EXPECT_TRUE(cache.pitchesAt(999999).none());
}

TEST(Engraving_SoundingPitchesCacheTests, PitchesAt_FractionalPitch_RoundsToNearestKey)
{
    // [GIVEN] Notes between MIDI 60 and 61
    PlaybackEventsMap events;
    events[0].push_back(makeNoteEventWithPitchLevel(0, 100, (48 * PITCH_LEVEL_STEP) + 24)); // MIDI 60.48
    events[100].push_back(makeNoteEventWithPitchLevel(100, 100, (48 * PITCH_LEVEL_STEP) + 25)); // MIDI 60.5
    events[200].push_back(makeNoteEventWithPitchLevel(200, 100, (48 * PITCH_LEVEL_STEP) + 30)); // MIDI 60.6

    SoundingPitchesCache cache;
    cache.add(events);
    cache.finalize();

    // [THEN] Each note lights the nearest key, halfway rounds up
    EXPECT_EQ(cache.pitchesAt(0), pitchSet({ 60 }));
    EXPECT_EQ(cache.pitchesAt(100), pitchSet({ 61 }));
    EXPECT_EQ(cache.pitchesAt(200), pitchSet({ 61 }));
}

TEST(Engraving_SoundingPitchesCacheTests, PitchesAt_NestedSamePitch_SoundsUntilLastEnds)
{
    // [GIVEN] A long note with a shorter note of the same pitch inside it
    PlaybackEventsMap events;
    events[0].push_back(makeNoteEvent(0, 100, 72));
    events[20].push_back(makeNoteEvent(20, 20, 72));

    SoundingPitchesCache cache;
    cache.add(events);
    cache.finalize();

    // [THEN] The inner note's end doesn't silence the key
    EXPECT_EQ(cache.pitchesAt(40), pitchSet({ 72 }));
    EXPECT_EQ(cache.pitchesAt(99), pitchSet({ 72 }));
    EXPECT_TRUE(cache.pitchesAt(100).none());
}

TEST(Engraving_SoundingPitchesCacheTests, PitchesAt_AdjacentSamePitch_StaysOn)
{
    // [GIVEN] Back-to-back notes of the same pitch on two tracks
    PlaybackEventsMap firstTrack;
    firstTrack[0].push_back(makeNoteEvent(0, 100, 72));

    PlaybackEventsMap secondTrack;
    secondTrack[100].push_back(makeNoteEvent(100, 100, 72));

    SoundingPitchesCache cache;
    cache.add(firstTrack);
    cache.add(secondTrack);
    cache.finalize();

    // [THEN] The key stays on at the join
    EXPECT_EQ(cache.pitchesAt(100), pitchSet({ 72 }));
    EXPECT_TRUE(cache.pitchesAt(200).none());
}

TEST(Engraving_SoundingPitchesCacheTests, PitchesAt_GapBetweenNotes_Silent)
{
    // [GIVEN] Two notes of the same pitch with a gap between them
    PlaybackEventsMap events;
    events[0].push_back(makeNoteEvent(0, 100, 72));
    events[200].push_back(makeNoteEvent(200, 100, 72));

    SoundingPitchesCache cache;
    cache.add(events);
    cache.finalize();

    // [THEN] The key is off during the gap
    EXPECT_EQ(cache.pitchesAt(99), pitchSet({ 72 }));
    EXPECT_TRUE(cache.pitchesAt(150).none());
    EXPECT_EQ(cache.pitchesAt(200), pitchSet({ 72 }));
}

TEST(Engraving_SoundingPitchesCacheTests, PitchesAt_InfiniteDuration_NeverEnds)
{
    constexpr timestamp_t MAX_TIMESTAMP = std::numeric_limits<timestamp_t>::max();

    // [GIVEN] An open-ended note and a later finite note of the same pitch
    PlaybackEventsMap events;
    events[10].push_back(makeNoteEvent(10, INFINITE_DURATION, 40));
    events[50].push_back(makeNoteEvent(50, 10, 40));

    SoundingPitchesCache cache;
    cache.add(events);
    cache.finalize();

    // [THEN] The key stays on after the finite note ends
    EXPECT_TRUE(cache.pitchesAt(9).none());
    EXPECT_EQ(cache.pitchesAt(60), pitchSet({ 40 }));
    EXPECT_EQ(cache.pitchesAt(MAX_TIMESTAMP), pitchSet({ 40 }));
}

TEST(Engraving_SoundingPitchesCacheTests, PitchesAt_OverflowingEnd_ClampedToMax)
{
    constexpr timestamp_t MAX_TIMESTAMP = std::numeric_limits<timestamp_t>::max();

    // [GIVEN] A note whose end overflows, one ending exactly at the max and one starting at the max
    PlaybackEventsMap events;
    events[0].push_back(makeNoteEvent(MAX_TIMESTAMP - 5, 10, 41));
    events[0].push_back(makeNoteEvent(MAX_TIMESTAMP - 5, 5, 42));
    events[0].push_back(makeNoteEvent(MAX_TIMESTAMP, 10, 43));

    SoundingPitchesCache cache;
    cache.add(events);
    cache.finalize();

    // [THEN] All of them end at the max timestamp
    EXPECT_EQ(cache.pitchesAt(MAX_TIMESTAMP - 1), pitchSet({ 41, 42 }));
    EXPECT_TRUE(cache.pitchesAt(MAX_TIMESTAMP).none());
}

TEST(Engraving_SoundingPitchesCacheTests, Add_InvalidEvents_Skipped)
{
    // [GIVEN] A valid note among events that can't light a key
    PlaybackEventsMap events;
    events[0].push_back(std::monostate {});
    events[0].push_back(makeNoteEvent(0, 0, 60));
    events[0].push_back(makeNoteEvent(0, -1, 61));
    events[0].push_back(makeNoteEvent(0, 100, -1));
    events[0].push_back(makeNoteEvent(0, 100, 128));
    events[0].push_back(makeNoteEventWithPitchLevel(0, 100, (115 * PITCH_LEVEL_STEP) + 30)); // MIDI 127.6
    events[0].push_back(makeNoteEventWithPitchLevel(0, 100, (-12 * PITCH_LEVEL_STEP) - 30)); // MIDI -0.6
    events[0].push_back(makeNoteEvent(0, 100, 62));

    SoundingPitchesCache cache;
    cache.add(events);
    cache.finalize();

    // [THEN] Only the valid note sounds
    EXPECT_EQ(cache.pitchesAt(0), pitchSet({ 62 }));
}

TEST(Engraving_SoundingPitchesCacheTests, Clear_AfterFinalize_ReturnsNone)
{
    // [GIVEN] A finalized cache with a note
    PlaybackEventsMap events;
    events[0].push_back(makeNoteEvent(0, 100, 60));

    SoundingPitchesCache cache;
    cache.add(events);
    cache.finalize();

    // [WHEN] The cache is cleared
    cache.clear();

    // [THEN] No pitch sounds
    EXPECT_TRUE(cache.pitchesAt(0).none());
}

TEST(Engraving_SoundingPitchesCacheTests, Finalize_AfterMoreAdds_IncludesNewNotes)
{
    // [GIVEN] A finalized cache with a note
    PlaybackEventsMap firstTrack;
    firstTrack[0].push_back(makeNoteEvent(0, 100, 60));

    SoundingPitchesCache cache;
    cache.add(firstTrack);
    cache.finalize();

    // [WHEN] Another note is added and the cache is finalized again
    PlaybackEventsMap secondTrack;
    secondTrack[0].push_back(makeNoteEvent(50, 100, 64));

    cache.add(secondTrack);
    cache.finalize();

    // [THEN] Both notes sound
    EXPECT_EQ(cache.pitchesAt(0), pitchSet({ 60 }));
    EXPECT_EQ(cache.pitchesAt(50), pitchSet({ 60, 64 }));
    EXPECT_EQ(cache.pitchesAt(100), pitchSet({ 64 }));
}
