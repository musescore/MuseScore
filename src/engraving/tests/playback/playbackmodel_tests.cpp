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
#include <gmock/gmock.h>
#include <cmath>
#include <memory>
#include <set>

#include "async/asyncable.h"
#include "async/channel.h"
#include "mpe/tests/utils/articulationutils.h"
#include "mpe/tests/mocks/articulationprofilesrepositorymock.h"

#include "engraving/dom/part.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/ornament.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/guitarbend.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/tie.h"

#include "engraving/editing/transaction/undoablecommand.h"

#include "engraving/playback/playbackmodel.h"

#include "utils/scorerw.h"

using ::testing::NiceMock;
using ::testing::Return;
using ::testing::_;

using namespace mu::engraving;
using namespace muse::mpe;
using namespace muse;

static const muse::io::path_t PLAYBACK_MODEL_TEST_FILES_DIR("playback/playbackmodel_data/");
static constexpr duration_t QUARTER_NOTE_DURATION = 500000; // duration in microseconds for 4/4 120BPM
static constexpr duration_t HALF_NOTE_DURATION = QUARTER_NOTE_DURATION * 2; // duration in microseconds for 1/2 120BPM
static constexpr duration_t WHOLE_NOTE_DURATION = QUARTER_NOTE_DURATION * 4; // duration in microseconds for 4/4 120BPM

static PitchSet pitchSet(std::initializer_list<int> pitches)
{
    PitchSet result;
    for (int pitch : pitches) {
        result.set(pitch);
    }

    return result;
}

class Engraving_PlaybackModelTests : public ::testing::Test, public muse::async::Asyncable
{
protected:
    void SetUp() override
    {
        m_dummyPatternSegment.arrangementPattern
            = tests::createArrangementPattern(HUNDRED_PERCENT /*duration_factor*/, 0 /*timestamp_offset*/);
        m_dummyPatternSegment.pitchPattern = tests::createSimplePitchPattern(0 /*increment_pitch_diff*/);
        m_dummyPatternSegment.expressionPattern = tests::createSimpleExpressionPattern(dynamicLevelFromType(mpe::DynamicType::Natural));
        m_dummyPattern.emplace(0, m_dummyPatternSegment);

        m_defaultProfile = std::make_shared<ArticulationsProfile>();

        m_repositoryMock = std::make_shared<NiceMock<ArticulationProfilesRepositoryMock> >();
    }

    ArticulationPattern buildTestArticulationPattern() const
    {
        ArticulationPatternSegment blankSegment(ArrangementPattern(HUNDRED_PERCENT /*durationFactor*/, 0 /*timestampOffset*/),
                                                PitchPattern(ArticulationMap::EXPECTED_SIZE, TEN_PERCENT, 0),
                                                ExpressionPattern(ArticulationMap::EXPECTED_SIZE, TEN_PERCENT, 0));

        ArticulationPattern pattern;
        pattern.emplace(0, std::move(blankSegment));

        return pattern;
    }

    //! Restricts all notes of the given measure (0-based index) to the given repeat passes
    static void setPlayOnPasses(const Score* score, size_t measureIdx, const std::vector<int>& passes)
    {
        const Measure* measure = score->firstMeasure();
        for (size_t i = 0; measure && i < measureIdx; ++i) {
            measure = measure->nextMeasure();
        }

        ASSERT_TRUE(measure);

        for (const Segment* seg = measure->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
            for (const EngravingItem* item : seg->elist()) {
                if (!item || !item->isChord()) {
                    continue;
                }

                for (Note* note : toChord(item)->notes()) {
                    note->setPlayOnPasses(passes);
                }
            }
        }
    }

    //! Loads the score into a playback model and returns the start and length of the rendered note events, sorted
    std::vector<std::pair<timestamp_t, duration_t> > renderedNoteTimings(Score* score, bool playRepeats = true)
    {
        EXPECT_EQ(score->parts().size(), 1);
        const Part* part = score->parts().at(0);

        m_defaultProfile->setPattern(ArticulationType::Standard, buildTestArticulationPattern());
        EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

        PlaybackModel model(modularity::globalCtx());
        model.profilesRepository.set(m_repositoryMock);
        model.setPlayRepeats(playRepeats);
        model.load(score);

        std::vector<std::pair<timestamp_t, duration_t> > timings;
        for (const auto& pair : model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents) {
            for (const PlaybackEvent& event : pair.second) {
                if (std::holds_alternative<mpe::NoteEvent>(event)) {
                    const auto& arrangement = std::get<mpe::NoteEvent>(event).arrangementCtx();
                    timings.emplace_back(arrangement.actualTimestamp, arrangement.actualDuration);
                }
            }
        }
        std::sort(timings.begin(), timings.end());

        return timings;
    }

    size_t renderedNoteEventCount(Score* score, bool playRepeats = true)
    {
        return renderedNoteTimings(score, playRepeats).size();
    }

    ArticulationsProfilePtr m_defaultProfile = nullptr;

    ArticulationPattern m_dummyPattern;
    ArticulationPatternSegment m_dummyPatternSegment;

    std::shared_ptr<NiceMock<ArticulationProfilesRepositoryMock> > m_repositoryMock = nullptr;
};

TEST_F(Engraving_PlaybackModelTests, SoundingPitches_TrackFilterAndReload)
{
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_range/repeat_range.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().front();
    ASSERT_TRUE(part);

    m_defaultProfile->setPattern(ArticulationType::Standard, buildTestArticulationPattern());
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const InstrumentTrackIdSet tracks = part->instrumentTrackIdSet();
    EXPECT_EQ(model.soundingPitches(0, tracks), pitchSet({ 65 }));
    EXPECT_TRUE(model.soundingPitches(0, {}).none());
    EXPECT_EQ(model.soundingPitches(0, tracks), pitchSet({ 65 }));

    model.reload();

    EXPECT_EQ(model.soundingPitches(0, tracks), pitchSet({ 65 }));
}

TEST_F(Engraving_PlaybackModelTests, SoundingPitches_ScoreChange_Invalidated)
{
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_range/repeat_range.mscx");

    ASSERT_TRUE(score);
    m_defaultProfile->setPattern(ArticulationType::Standard, buildTestArticulationPattern());
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const InstrumentTrackIdSet tracks = score->parts().front()->instrumentTrackIdSet();
    EXPECT_EQ(model.soundingPitches(0, tracks), pitchSet({ 65 }));

    Segment* firstSegment = score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(firstSegment);

    Chord* firstChord = toChord(firstSegment->element(0));
    ASSERT_TRUE(firstChord);
    score->deleteItem(firstChord);

    ScoreChanges changes;
    changes.tickFrom = 0;
    changes.tickTo = 480;
    changes.staffIdxFrom = 0;
    changes.staffIdxTo = 0;
    changes.changedTypes = { ElementType::NOTE };
    score->changesChannel().send(changes);

    EXPECT_TRUE(model.soundingPitches(0, tracks).none());
}

/**
 * @brief PlaybackModelTests_SimpleRepeat
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 4 measures
 *          Additionally, there is a simple repeat from measure 2 up to measure 3. In total, we'll be playing 6 measures overall
 */
TEST_F(Engraving_PlaybackModelTests, SimpleRepeat)
{
    // [GIVEN] Simple piece of score (Violin, 4/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_range/repeat_range.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] Expected amount of events - 4 quarter notes on every measure * 6 overall measures which should be played
    int expectedSize = 24;

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [THEN] Amount of events does match expectations
    EXPECT_EQ(result.size(), expectedSize);
}

/**
 * @brief PlaybackModelTests_Two_Ending_Repeat
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 6 measures
 *          Additionally, there is a repeat at the end of the second measure. Measure 2 is the first ending of the repeat.
 *          Measure 3 is the second ending of the repeat. In total, we'll be playing 7 measures overall
 */
TEST_F(Engraving_PlaybackModelTests, Two_Ending_Repeat)
{
    // [GIVEN] Simple piece of score (Violin, 4/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_with_2_voltas/repeat_with_2_voltas.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] Expected amount of events - 4 quarter notes on every measure * 7 measures which should be played
    int expectedSize = 28;

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [THEN] Amount of events does match expectations
    EXPECT_EQ(result.size(), expectedSize);
}

/**
 * @brief PlaybackModelTests_Repeat_And_Tremolo
 * @details Checks that tremolos after a repeated section are rendered at the correct timestamp
 */
TEST_F(Engraving_PlaybackModelTests, Repeat_And_Tremolo)
{
    // [GIVEN] Simple piece of score (Flute, 4/4, 120 bpm)
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_and_tremolo/repeat_and_tremolo.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [WHEN] The articulation profiles repository will be returning profiles
    m_defaultProfile->setPattern(ArticulationType::Standard, buildTestArticulationPattern());
    m_defaultProfile->setPattern(ArticulationType::Tremolo32nd, buildTestArticulationPattern());

    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [GIVEN] Expected amount of events per timestamp
    const std::map<timestamp_t, size_t> expectedSizePerTimestamp {
        // The first four half notes; repeated
        { 0 * 2 * QUARTER_NOTE_DURATION, 16 },
        { 1 * 2 * QUARTER_NOTE_DURATION, 16 },
        { 2 * 2 * QUARTER_NOTE_DURATION, 16 },
        { 3 * 2 * QUARTER_NOTE_DURATION, 16 },
        { 4 * 2 * QUARTER_NOTE_DURATION, 16 },
        { 5 * 2 * QUARTER_NOTE_DURATION, 16 },
        { 6 * 2 * QUARTER_NOTE_DURATION, 16 },
        { 7 * 2 * QUARTER_NOTE_DURATION, 16 },

        // After the repeat
        { 8 * 2 * QUARTER_NOTE_DURATION, 16 },

        // Final three half notes
        { 10 * 2 * QUARTER_NOTE_DURATION, 16 },
        { 11 * 2 * QUARTER_NOTE_DURATION, 16 },
        { 12 * 2 * QUARTER_NOTE_DURATION, 16 },
    };

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [THEN] Amount of events per timestamp matches expectations
    auto isExpectedTimestamp = [&expectedSizePerTimestamp](timestamp_t timestamp) {
        if (muse::contains(expectedSizePerTimestamp, timestamp)) {
            return testing::AssertionSuccess();
        } else {
            return testing::AssertionFailure() << "timestamp " << timestamp << " is not contained in expectedSizePerTimestamp";
        }
    };

    size_t timestampCount = 0;
    for (const auto& pair : result) {
        ++timestampCount;

        ASSERT_TRUE(isExpectedTimestamp(pair.first));

        size_t notes = 0;
        for (const PlaybackEvent& event : pair.second) {
            if (std::holds_alternative<mpe::NoteEvent>(event)) {
                // Check actual timestamp
                const mpe::NoteEvent& noteEvent = std::get<mpe::NoteEvent>(event);
                EXPECT_EQ(noteEvent.arrangementCtx().actualTimestamp, pair.first + notes * (2 * QUARTER_NOTE_DURATION / 16));

                ++notes;
            }
        }

        EXPECT_EQ(expectedSizePerTimestamp.at(pair.first), notes);
    }

    EXPECT_EQ(timestampCount, expectedSizePerTimestamp.size());

    const InstrumentTrackIdSet tracks = part->instrumentTrackIdSet();
    const timestamp_t postRepeatTremoloStart = 8 * 2 * QUARTER_NOTE_DURATION;
    EXPECT_EQ(model.soundingPitches(postRepeatTremoloStart, tracks),
              pitchSet({ 72 }));
    EXPECT_EQ(model.soundingPitches(postRepeatTremoloStart + QUARTER_NOTE_DURATION / 32, tracks),
              pitchSet({ 72 }));
    EXPECT_TRUE(model.soundingPitches(postRepeatTremoloStart + 2 * QUARTER_NOTE_DURATION, tracks).none());
}

/**
 * @brief PlaybackModelTests_Repeat_Tempo_Changes_And_Tie
 * @details Checks that the length of tied notes is correct even after tempo changes and repeats
 */
TEST_F(Engraving_PlaybackModelTests, Repeat_Tempo_Changes_And_Tie)
{
    // [GIVEN] Score containing some repeated measures, some tempo changes and a tied note
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_tempo_changes_and_tie/repeat_tempo_changes_and_tie.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [WHEN] The articulation profiles repository will be returning profiles
    m_defaultProfile->setPattern(ArticulationType::Standard, buildTestArticulationPattern());

    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [THEN] The duration of the tied note matches expectations
    size_t noteEventCount = 0;
    const mpe::NoteEvent* tiedNoteEvent = nullptr;
    for (const auto& pair : result) {
        for (const PlaybackEvent& event : pair.second) {
            if (std::holds_alternative<mpe::NoteEvent>(event)) {
                const mpe::NoteEvent& noteEvent = std::get<mpe::NoteEvent>(event);
                EXPECT_EQ(noteEvent.arrangementCtx().nominalDuration, 8 * QUARTER_NOTE_DURATION);
                tiedNoteEvent = &noteEvent;

                ++noteEventCount;
            }
        }
    }

    // [THEN] The amount of note events matches expectations
    EXPECT_EQ(noteEventCount, 1);
    ASSERT_TRUE(tiedNoteEvent);

    const ArrangementContext& arrangement = tiedNoteEvent->arrangementCtx();
    const InstrumentTrackIdSet tracks = part->instrumentTrackIdSet();
    EXPECT_TRUE(model.soundingPitches(arrangement.actualTimestamp - 1, tracks).none());
    EXPECT_EQ(model.soundingPitches(arrangement.actualTimestamp, tracks),
              pitchSet({ 67 }));
    EXPECT_EQ(model.soundingPitches(arrangement.actualTimestamp + arrangement.actualDuration / 2, tracks),
              pitchSet({ 67 }));
    EXPECT_EQ(model.soundingPitches(arrangement.actualTimestamp + arrangement.actualDuration - 1, tracks),
              pitchSet({ 67 }));
    EXPECT_TRUE(model.soundingPitches(arrangement.actualTimestamp + arrangement.actualDuration, tracks).none());
}

/**
 * @brief PlaybackModelTests_Da_Capo_Al_Fine
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 6 measures
 *          Additionally, there is a "D.C. Al Fine" marking at the end of the 6-th measure. Measure 2 is marked by "Fine"
 *          In total, we'll be playing 8 measures overall
 */
TEST_F(Engraving_PlaybackModelTests, Da_Capo_Al_Fine)
{
    // [GIVEN] Simple piece of score (Violin, 4/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "da_capo_al_fine/da_capo_al_fine.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] Expected amount of events - 4 quarter notes on every measure * 8 measures which should be played
    int expectedSize = 32;

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [THEN] Amount of events does match expectations
    EXPECT_EQ(result.size(), expectedSize);
}

/**
 * @brief PlaybackModelTests_Dal_Segno_Al_Coda
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 6 measures
 *          Additionally, there is a "D.S. Al Coda" marking at the end of the 4-th measure. Measure 2 is marked by "Segno" marking.
 *          The end of the 3-rd measure is marked by "To Coda" marking. The beginning of the 5-th measure is marked by "Coda" sign
 *          In total, we'll be playing 8 measures overall
 */
TEST_F(Engraving_PlaybackModelTests, Dal_Segno_Al_Coda)
{
    // [GIVEN] Simple piece of score (Violin, 4/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "dal_segno_al_coda/dal_segno_al_coda.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] Expected amount of events - 4 quarter notes on every measure * 8 measures which should be played
    int expectedSize = 32;

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [THEN] Amount of events does match expectations
    EXPECT_EQ(result.size(), expectedSize);
}

/**
 * @brief PlaybackModelTests_Dal_Segno_Al_Fine
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 6 measures
 *          Additionally, there is a "D.S. Al Fine" marking at the end of the 6-th measure. Measure 2 is marked by "Segno" marking.
 *          The end of the 4-th measure is marked by "Fine" marking. In total, we'll be playing 9 measures overall
 */
TEST_F(Engraving_PlaybackModelTests, Dal_Segno_Al_Fine)
{
    // [GIVEN] Simple piece of score (Violin, 4/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "dal_segno_al_fine/dal_segno_al_fine.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] Expected amount of events - 4 quarter notes on every measure * 9 measures which should be played
    int expectedSize = 36;

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [THEN] Amount of events does match expectations
    EXPECT_EQ(result.size(), expectedSize);
}

/**
 * @brief PlaybackModelTests_Da_Capo_Al_Coda
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 6 measures
 *          Additionally, there is a "D.C. Al Coda" marking at the end of the 6-th measure. The end of the measure 2 is marked by "To Coda".
 *          The beginning of the 4-th measure is marked by "Coda" sign. In total, we'll be playing 11 measures overall
 */
TEST_F(Engraving_PlaybackModelTests, Da_Capo_Al_Coda)
{
    // [GIVEN] Simple piece of score (Violin, 4/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "da_capo_al_coda/da_capo_al_coda.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] Expected amount of events - 4 quarter notes on every measure * 11 measures which should be played
    int expectedSize = 44;

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [THEN] Amount of events does match expectations
    EXPECT_EQ(result.size(), expectedSize);
}

/**
 * @brief PlaybackModelTests_Spanners
 * @details Given a score where in each measure there is a spanner over the second and third note,
 *          we check that the spanner affects indeed the expected notes.
 */
TEST_F(Engraving_PlaybackModelTests, Spanners)
{
    // [GIVEN] Simple piece of score, where in each measure there is a spanner over the second and third note
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "spanners/spanners.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] Expected amount of events
    static constexpr int expectedNumberOfEvents = 3 * 4;

    // [WHEN] The articulation profiles repository will be returning profiles
    m_defaultProfile->setPattern(ArticulationType::Standard, buildTestArticulationPattern());
    m_defaultProfile->setPattern(ArticulationType::Pedal, buildTestArticulationPattern());
    m_defaultProfile->setPattern(ArticulationType::Trill, buildTestArticulationPattern());
    m_defaultProfile->setPattern(ArticulationType::Legato, buildTestArticulationPattern());

    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [THEN] Amount of events matches expectations
    EXPECT_EQ(result.size(), expectedNumberOfEvents);

    // [THEN] Details of applied articulations match expectations
    struct ExpectedArticulation {
        ArticulationType articulationType = ArticulationType::Standard;
        timestamp_t from = 0;
        timestamp_t to = 0;
    };

    // [THEN] Amount of applied articulations matches expectations
    static const std::vector<ExpectedArticulation> expectedArticulations = {
        {},
        { ArticulationType::Pedal, 1 * QUARTER_NOTE_DURATION, 3 * QUARTER_NOTE_DURATION },
        { ArticulationType::Pedal, 1 * QUARTER_NOTE_DURATION, 3 * QUARTER_NOTE_DURATION },
        {},
        {},
        { ArticulationType::Trill, 5 * QUARTER_NOTE_DURATION, 7 * QUARTER_NOTE_DURATION },
        { ArticulationType::Trill, 5 * QUARTER_NOTE_DURATION, 7 * QUARTER_NOTE_DURATION },
        {},
        {},
        { ArticulationType::Legato, 9 * QUARTER_NOTE_DURATION, 11 * QUARTER_NOTE_DURATION },
        { ArticulationType::Legato, 9 * QUARTER_NOTE_DURATION, 11 * QUARTER_NOTE_DURATION },
        {}
    };

    for (size_t i=0; i < expectedNumberOfEvents; ++i) {
        const mpe::NoteEvent& noteEvent = std::get<mpe::NoteEvent>(result.at(i * QUARTER_NOTE_DURATION).at(0));

        EXPECT_EQ(noteEvent.expressionCtx().articulations.size(), 1);

        const ArticulationMap::PairType& articulation = *noteEvent.expressionCtx().articulations.cbegin();

        const ExpectedArticulation& expectedArticulation = expectedArticulations[i];

        if (expectedArticulation.articulationType == ArticulationType::Standard) {
            EXPECT_EQ(articulation.first, ArticulationType::Standard);
        } else {
            EXPECT_EQ(articulation.first, expectedArticulation.articulationType);
            EXPECT_EQ(articulation.second.meta.timestamp, expectedArticulation.from);
            EXPECT_EQ(articulation.second.meta.timestamp + articulation.second.meta.overallDuration, expectedArticulation.to);
        }
    }
}

/**
 * @brief PlaybackModelTests_Dynamics
 * @details Test simple dynamic markings and hairpins
 */

TEST_F(Engraving_PlaybackModelTests, Dynamics)
{
    // [GIVEN] Score with piano marking at the start, then crescendo to forte,
    //         then again crescendo, followed by sudden pianissimo
    MasterScore* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "dynamics/dynamics.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [WHEN] The articulation profiles repository will be returning profiles
    m_defaultProfile->setPattern(ArticulationType::Standard, buildTestArticulationPattern());

    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] Init automation
    score->initAutomation();

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const DynamicAutomationLayers& dynamics = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).dynamics;
    ASSERT_FALSE(dynamics.empty());
    const DynamicAutomationMap& dynamicCurve = dynamics.begin()->second;

    // dynamics is now a sparse curve resolved on read (mirrors Volume/Pan automation), not a pre-baked dense
    // map -- resolve levels via evaluateCurveAt instead of exact-key lookup.
    auto levelAt = [&dynamicCurve](timestamp_t t) {
        return dynamicLevelFromNormalized(evaluateCurveAt(dynamicCurve, t));
    };

    // [THEN] Resolved dynamic levels match expectations
    EXPECT_LT(dynamicCurve.size(), 10u); // sparse: one point per marking/hairpin endpoint, not a resampled ramp

    static constexpr dynamic_level_t piano = dynamicLevelFromType(mpe::DynamicType::p);
    static constexpr dynamic_level_t forte = dynamicLevelFromType(mpe::DynamicType::f);
    static constexpr dynamic_level_t fortePlusSomething = dynamicLevelFromType(mpe::DynamicType::f) + DYNAMIC_LEVEL_STEP;
    static constexpr dynamic_level_t pianissimo = dynamicLevelFromType(mpe::DynamicType::pp);

    // Start piano
    EXPECT_EQ(levelAt(0 * QUARTER_NOTE_DURATION), piano);

    // Still piano at the start of the crescendo
    EXPECT_EQ(levelAt(4 * QUARTER_NOTE_DURATION), piano);

    // Reach forte
    EXPECT_EQ(levelAt(8 * QUARTER_NOTE_DURATION), forte);

    // Still forte at the start of next crescendo
    EXPECT_EQ(levelAt(12 * QUARTER_NOTE_DURATION), forte);

    // The 2nd crescendo's end tick coincides with the pianissimo marking below, so its true target
    // (fortePlusSomething) is approached but never exactly reached -- check it's gotten very close by
    // the tick before
    const dynamic_level_t justBeforePianissimo = levelAt(12 * QUARTER_NOTE_DURATION + 1919 / 480.0 * QUARTER_NOTE_DURATION);
    EXPECT_LE(std::abs(justBeforePianissimo - fortePlusSomething), 1);

    // Finally, jump to pianissimo
    EXPECT_EQ(levelAt(16 * QUARTER_NOTE_DURATION), pianissimo);

    // That should be the last real curve point
    EXPECT_EQ(std::prev(dynamicCurve.cend())->first, 16 * QUARTER_NOTE_DURATION);

    delete score;
}

/**
 * @brief PlaybackModelTests_Pizz_To_Arco_Technique
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 1 measure
 *          Additionally, the first note is marked by "pizzicato" + "stacattissimo". The 3-rd note is marked by "arco"
 *          We'll be playing 4 events overall
 */
TEST_F(Engraving_PlaybackModelTests, Pizz_To_Arco_Technique)
{
    // [GIVEN] Simple piece of score (Violin, 4/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "pizz_to_arco/pizz_to_arco.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] Expected amount of events
    int expectedSize = 4;

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    m_defaultProfile->setPattern(ArticulationType::Standard, buildTestArticulationPattern());
    m_defaultProfile->setPattern(ArticulationType::Pizzicato, buildTestArticulationPattern());
    m_defaultProfile->setPattern(ArticulationType::Staccatissimo, buildTestArticulationPattern());

    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [THEN] Amount of events does match expectations
    EXPECT_EQ(result.size(), expectedSize);

    // [THEN] The first note has Pizzicato and Staccatissimo articulations applied
    const mpe::NoteEvent& firstNoteEvent = std::get<mpe::NoteEvent>(result.at(0).at(0));
    EXPECT_EQ(firstNoteEvent.expressionCtx().articulations.size(), 2);
    EXPECT_TRUE(firstNoteEvent.expressionCtx().articulations.contains(ArticulationType::Pizzicato));
    EXPECT_TRUE(firstNoteEvent.expressionCtx().articulations.contains(ArticulationType::Staccatissimo));

    // [THEN] The second note has only Pizzicato articulation applied
    const mpe::NoteEvent& secondNoteEvent = std::get<mpe::NoteEvent>(result.at(500000).at(0));
    EXPECT_EQ(secondNoteEvent.expressionCtx().articulations.size(), 1);
    EXPECT_TRUE(secondNoteEvent.expressionCtx().articulations.contains(ArticulationType::Pizzicato));

    // [THEN] The third note has only Standard articulation applied
    const mpe::NoteEvent& thirdNoteEvent = std::get<mpe::NoteEvent>(result.at(1000000).at(0));
    EXPECT_EQ(thirdNoteEvent.expressionCtx().articulations.size(), 1);
    EXPECT_TRUE(thirdNoteEvent.expressionCtx().articulations.contains(ArticulationType::Standard));

    // [THEN] The fourth note has only Standard articulation applied
    const mpe::NoteEvent& fourthNoteEvent = std::get<mpe::NoteEvent>(result.at(1500000).at(0));
    EXPECT_EQ(fourthNoteEvent.expressionCtx().articulations.size(), 1);
    EXPECT_TRUE(fourthNoteEvent.expressionCtx().articulations.contains(ArticulationType::Standard));
}

/**
 * @brief PlaybackModelTests_FallbackToStandardArticulation
 * @details In this case we're building up a playback model of a simple score - Winds + Voice, 4/4, 120bpm, Treble Cleff, 2 measures
 *          The user added a bunch of articulations that are not supported by these instruments. These include:
 *          * pizz, detache for Winds
 *          * Fall/Doit/Plop/Scoop and notes with crosshead for Voice
 *          Make sure that we will fallback to the Standard articulation
 */
TEST_F(Engraving_PlaybackModelTests, FallbackToStandardArticulation)
{
    // [GIVEN] Simple piece of score (Winds + Voice, 4/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "wrong_articulations/wrong_articulations.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 2);

    const Part* windsPart = score->parts().at(0);
    ASSERT_EQ(windsPart->instrumentId(), "winds");

    const Part* voicePart = score->parts().at(1);
    ASSERT_EQ(voicePart->instrumentId(), "voice");

    constexpr int NOTE_COUNT = 8;

    // [WHEN] The articulation profiles repository will be returning profiles for Winds/Voices families
    m_defaultProfile->setPattern(ArticulationType::Standard, buildTestArticulationPattern());

    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    // [WHEN] Request events for Winds
    const PlaybackEventsMap& windsResult
        = model.resolveTrackPlaybackData(windsPart->id(), windsPart->instrumentId()).originEvents;

    // [THEN] Amount of events does match expectations
    EXPECT_EQ(windsResult.size(), NOTE_COUNT);

    for (auto pair : windsResult) {
        const mpe::PlaybackEventList& events = pair.second;

        for (const PlaybackEvent& event : events) {
            ASSERT_TRUE(std::holds_alternative<mpe::NoteEvent>(event));
            const mpe::NoteEvent& noteEvent = std::get<mpe::NoteEvent>(event);

            // [THEN] Use the Standard articulation instead of the one added by the user
            EXPECT_EQ(noteEvent.expressionCtx().articulations.size(), 1);
            EXPECT_TRUE(noteEvent.expressionCtx().articulations.contains(ArticulationType::Standard));
            EXPECT_GT(noteEvent.arrangementCtx().actualDuration, 0);
        }
    }

    // [WHEN] Request events for Voice
    const PlaybackEventsMap& voiceResult
        = model.resolveTrackPlaybackData(voicePart->id(), voicePart->instrumentId()).originEvents;

    // [THEN] Amount of events does match expectations
    EXPECT_EQ(voiceResult.size(), NOTE_COUNT);

    for (auto pair : voiceResult) {
        const mpe::PlaybackEventList& events = pair.second;

        for (const PlaybackEvent& event : events) {
            ASSERT_TRUE(std::holds_alternative<mpe::NoteEvent>(event));
            const mpe::NoteEvent& noteEvent = std::get<mpe::NoteEvent>(event);

            // [THEN] Use the Standard articulation instead of the one added by the user
            EXPECT_EQ(noteEvent.expressionCtx().articulations.size(), 1);
            EXPECT_TRUE(noteEvent.expressionCtx().articulations.contains(ArticulationType::Standard));
            EXPECT_GT(noteEvent.arrangementCtx().actualDuration, 0);
        }
    }
}

/**
 * @brief PlaybackModelTests_Single_Measure_Repeat
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 7 measures
 *          The first measure contains 4 quarter notes, and the second measure contains a "repeat last measure" sign to repeat these.
 *          The third measure contains 8 eighth notes, and the fourth through sixth measures contain "repeat last measure" signs to
 *          repeat these three times.
 *          The final measure contains a final whole note.
 */
TEST_F(Engraving_PlaybackModelTests, Single_Measure_Repeat)
{
    // [GIVEN] Simple piece of score (Violin, 4/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "single_measure_repeat/single_measure_repeat.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] Expected amount of events - 2 measures of 4 quarter notes, 4 measures of 8 eighth notes, 1 final note
    int expectedSize = 2 * 4 + 4 * 8 + 1;

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [THEN] Amount of events does match expectations
    EXPECT_EQ(result.size(), expectedSize);
}

/**
 * @brief PlaybackModelTests_Multi_Measure_Repeat
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 9 measures
 *          The first measure contains a simple pattern of 4 quarter notes.
 *          The second measure contains a "repeat last measure" sign; the third and fourth measures contain a "repeat last
 *          two measures" sign; the fifth through eighth measures contain a "repeat last four measures" sign.
 *          This means that we will repeat the same pattern eight times. The final measure contains a whole note.
 */
TEST_F(Engraving_PlaybackModelTests, Multi_Measure_Repeat)
{
    // [GIVEN] Simple piece of score (Violin, 4/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "multi_measure_repeat/multi_measure_repeat.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] Expected amount of events - 8 measures of 4 quarter notes, 1 final note
    int expectedSize = 8 * 4 + 1;

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [THEN] Amount of events does match expectations
    EXPECT_EQ(result.size(), expectedSize);
}

//! See: https://github.com/musescore/MuseScore/issues/29051
TEST_F(Engraving_PlaybackModelTests, MeasureRepeat_TiedNotes)
{
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "measure_repeat_tied_notes.mscx");
    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    m_defaultProfile->setPattern(ArticulationType::Standard, buildTestArticulationPattern());
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.setPlayRepeats(true);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [THEN] Expected timestamps & durations
    constexpr duration_t expectedDuration = HALF_NOTE_DURATION + HALF_NOTE_DURATION; // 2 tied half notes

    const std::vector<TimestampAndDuration> expectedTnDList {
        // 2nd measure
        { WHOLE_NOTE_DURATION, expectedDuration },

        // 3nd measure: measure repeat
        { WHOLE_NOTE_DURATION* 2, expectedDuration },

        // 2nd measure (repeated)
        { WHOLE_NOTE_DURATION* 4, expectedDuration },

        // 3nd measure (repeated): measure repeat
        { WHOLE_NOTE_DURATION* 5, expectedDuration },
    };

    size_t noteEventNum = 0;

    for (const auto& pair : result) {
        for (const PlaybackEvent& event : pair.second) {
            if (!std::holds_alternative<mpe::NoteEvent>(event)) {
                continue;
            }

            const mpe::NoteEvent& noteEvent = std::get<mpe::NoteEvent>(event);
            const mpe::ArrangementContext& arrangementCtx = noteEvent.arrangementCtx();
            const TimestampAndDuration& expectedTnD = expectedTnDList.at(noteEventNum);

            EXPECT_EQ(arrangementCtx.actualTimestamp, expectedTnD.timestamp);
            EXPECT_EQ(arrangementCtx.actualDuration, expectedTnD.duration);

            ++noteEventNum;
        }
    }

    EXPECT_EQ(expectedTnDList.size(), noteEventNum);

    delete score;
}

/**
 * @brief PlaybackModelTests_SimpleRepeat_Changes_Notification
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 4 measures
 *          Additionally, there is a simple repeat from measure 2 up to measure 3. In total, we'll be playing 6 measures overall
 *
 *          When the model will be loaded we'll emulate a change notification on the 2-nd measure, so that there will be updated events
 *          on the main stream channel
 */
TEST_F(Engraving_PlaybackModelTests, SimpleRepeat_Changes_Notification)
{
    // [GIVEN] Simple piece of score (Violin, 4/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_range/repeat_range.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    ON_CALL(*m_repositoryMock, defaultProfile(_)).WillByDefault(Return(m_defaultProfile));

    // [GIVEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    InstrumentTrackId trackId {
        part->id(),
        part->instrumentId()
    };

    PlaybackData result = model.resolveTrackPlaybackData(trackId);
    size_t expectedEventCount = 24;
    EXPECT_EQ(result.originEvents.size(), expectedEventCount);

    // [WHEN] Notify on score change
    size_t receivedEventCount = 0;
    model.setSendEventsOnScoreChange(trackId, true);

    // [THEN] Updated events map will match our expectations
    result.mainStream.onReceive(this, [&receivedEventCount](const PlaybackEventsMap& updatedEvents, const DynamicAutomationLayers&) {
        receivedEventCount = updatedEvents.size();
    });

    // [WHEN] Score has been changed: the range starts ouside the repeat and ends inside it
    ScoreChanges changes;
    changes.tickFrom = 480; // 2nd note of the 1st measure (outside the repeat)
    changes.tickTo = 3840; // 1st note of the 3rd measure (inside the repeat)
    changes.staffIdxFrom = 0;
    changes.staffIdxTo = 0;
    changes.changedTypes = { ElementType::NOTE };

    score->changesChannel().send(changes);

    // [THEN] Main stream events received
    EXPECT_EQ(receivedEventCount, expectedEventCount);

    // [WHEN] Notify on score change
    receivedEventCount = 0;
    model.setSendEventsOnScoreChange(trackId, false);

    // [WHEN] Score has been changed: the range is inside the repeat and tickTo == the end tick of the repeat
    // See: https://github.com/musescore/MuseScore/issues/25899
    changes.tickFrom = 4800; // 3rd note of the 3rd measure (inside the repeat)
    changes.tickTo = 5760; // end tick of the repeat
    changes.staffIdxFrom = 0;
    changes.staffIdxTo = 0;
    changes.changedTypes = { ElementType::PEDAL };

    score->changesChannel().send(changes);

    // [THEN] Events not sent despite score change
    EXPECT_EQ(receivedEventCount, 0);

    // [WHEN] Send events
    model.sendEventsForChangedTracks();

    // [THEN] Events received
    EXPECT_EQ(receivedEventCount, expectedEventCount);

    // [WHEN] Send score changes
    score->changesChannel().send(changes);

    // [WHEN] Re-enable sending events on score change
    receivedEventCount = 0;
    model.setSendEventsOnScoreChange(trackId, true);

    // [THEN] Events are sent and received immediately
    EXPECT_EQ(receivedEventCount, expectedEventCount);
}

/**
 * @brief PlaybackModelTests_TempoChangesDuringNotes
 * @details Test that notes and other elements have the correct length when tempo changes occur during them
 */
TEST_F(Engraving_PlaybackModelTests, TempoChangesDuringNotes)
{
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "tempo_changes_during_notes/tempo_changes_during_notes.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [WHEN] The articulation profiles repository will be returning profiles
    m_defaultProfile->setPattern(ArticulationType::Standard, buildTestArticulationPattern());
    m_defaultProfile->setPattern(ArticulationType::Tremolo8th, buildTestArticulationPattern());
    m_defaultProfile->setPattern(ArticulationType::Pedal, buildTestArticulationPattern());

    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents;

    // [GIVEN] Expected events durations
    auto quarterAtTempo = [](double tempo) { return static_cast<duration_t>(QUARTER_NOTE_DURATION / (tempo / 120.0)); };

    const std::vector<duration_t> expectedDurations {
        // Tied note of two measures long, with tempo changes in the middle of it
        2 * quarterAtTempo(100) + 4 * quarterAtTempo(10) + 2 * quarterAtTempo(100),

        // Tied note of two measures long, with ritenuto over it
        quarterAtTempo(100) + quarterAtTempo(95) + quarterAtTempo(90) + quarterAtTempo(85) + quarterAtTempo(80) + quarterAtTempo(75)
        + quarterAtTempo(70) + quarterAtTempo(65),

        // Tied note of two measures long, with tempo changes in the middle of it, with eighth notes tremolo
        static_cast<duration_t>(quarterAtTempo(100) * 0.5),
        static_cast<duration_t>(quarterAtTempo(100) * 0.5),
        static_cast<duration_t>(quarterAtTempo(100) * 0.5),
        static_cast<duration_t>(quarterAtTempo(100) * 0.5),
        static_cast<duration_t>(quarterAtTempo(10) * 0.5),
        static_cast<duration_t>(quarterAtTempo(10) * 0.5),
        static_cast<duration_t>(quarterAtTempo(10) * 0.5),
        static_cast<duration_t>(quarterAtTempo(10) * 0.5),
        static_cast<duration_t>(quarterAtTempo(10) * 0.5),
        static_cast<duration_t>(quarterAtTempo(10) * 0.5),
        static_cast<duration_t>(quarterAtTempo(10) * 0.5),
        static_cast<duration_t>(quarterAtTempo(10) * 0.5),
        static_cast<duration_t>(quarterAtTempo(100) * 0.5),
        static_cast<duration_t>(quarterAtTempo(100) * 0.5),
        static_cast<duration_t>(quarterAtTempo(100) * 0.5),
        static_cast<duration_t>(quarterAtTempo(100) * 0.5),

        // Tied note of two measures long, with ritenuto over it, with eighth notes tremolo
        static_cast<duration_t>(quarterAtTempo(100) * 0.5),
        static_cast<duration_t>(quarterAtTempo(100) * 0.5),
        static_cast<duration_t>(quarterAtTempo(95) * 0.5),
        static_cast<duration_t>(quarterAtTempo(95) * 0.5),
        static_cast<duration_t>(quarterAtTempo(90) * 0.5),
        static_cast<duration_t>(quarterAtTempo(90) * 0.5),
        static_cast<duration_t>(quarterAtTempo(85) * 0.5),
        static_cast<duration_t>(quarterAtTempo(85) * 0.5),
        static_cast<duration_t>(quarterAtTempo(80) * 0.5),
        static_cast<duration_t>(quarterAtTempo(80) * 0.5),
        static_cast<duration_t>(quarterAtTempo(75) * 0.5),
        static_cast<duration_t>(quarterAtTempo(75) * 0.5),
        static_cast<duration_t>(quarterAtTempo(70) * 0.5),
        static_cast<duration_t>(quarterAtTempo(70) * 0.5),
        static_cast<duration_t>(quarterAtTempo(65) * 0.5),
        static_cast<duration_t>(quarterAtTempo(65) * 0.5),

        // Same as beginning, but now with pedal
        2 * quarterAtTempo(100) + 4 * quarterAtTempo(10) + 2 * quarterAtTempo(100),
        quarterAtTempo(100) + quarterAtTempo(95) + quarterAtTempo(90) + quarterAtTempo(85) + quarterAtTempo(80) + quarterAtTempo(75)
        + quarterAtTempo(70) + quarterAtTempo(65),
    };

    // Allow slight deviations because of rounding errors
    auto approxEqual = [](duration_t lhs, duration_t rhs) {
        if (std::abs(lhs - rhs) < 2000) {
            return testing::AssertionSuccess();
        } else {
            return testing::AssertionFailure() << lhs << " vs " << rhs;
        }
    };

    // [THEN] Events match expectations
    size_t index = 0;
    for (const auto& pair : result) {
        for (const auto& event : pair.second) {
            SCOPED_TRACE("event " + std::to_string(index) + " at timestamp " + std::to_string(pair.first));

            ASSERT_TRUE(index < expectedDurations.size());

            ASSERT_TRUE(std::holds_alternative<mpe::NoteEvent>(event));
            const mpe::NoteEvent& noteEvent = std::get<mpe::NoteEvent>(event);

            EXPECT_TRUE(approxEqual(noteEvent.arrangementCtx().nominalDuration, expectedDurations.at(index)));

            if (index >= expectedDurations.size() - 2) { // For the last two notes
                // [THEN] Expect Pedal to be present
                EXPECT_EQ(noteEvent.expressionCtx().articulations.size(), 1);

                const ArticulationMap::PairType& articulation = *noteEvent.expressionCtx().articulations.cbegin();

                // and have same length as note
                EXPECT_EQ(articulation.first, ArticulationType::Pedal);
                EXPECT_TRUE(approxEqual(articulation.second.meta.timestamp, noteEvent.arrangementCtx().nominalTimestamp));
                EXPECT_TRUE(approxEqual(articulation.second.meta.overallDuration, noteEvent.arrangementCtx().nominalDuration));
            }

            ++index;
        }
    }

    // [THEN] Number of events matches expectations
    ASSERT_EQ(index, expectedDurations.size());
}

/**
 * @brief PlaybackModelTests_Metronome_4_4
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 4 measures
 *          Measure 1: 4 quarter notes, Measure 2: full measure rest, Measure 3: 8 eighth-notes, Measure 4: 16 sixteen-notes
 *          So that we'll be playing 16 beats in total
 */
TEST_F(Engraving_PlaybackModelTests, Metronome_4_4)
{
    // [GIVEN] Simple piece of score (Violin, 4/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "metronome_4_4/metronome_4_4.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] Expected amount of metronome events - 4 beats on every measure * 4 measures which should be played
    int expectedSize = 16;

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded with Metronome enabled
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.setIsMetronomeEnabled(true);
    model.load(score);

    const PlaybackEventsMap& eventsWhenMetronomeEnabled = model.resolveTrackPlaybackData(model.metronomeTrackId()).originEvents;

    // [THEN] Amount of events does match expectations
    EXPECT_EQ(eventsWhenMetronomeEnabled.size(), expectedSize);
    for (const auto& [timestamp, list] : eventsWhenMetronomeEnabled) {
        EXPECT_EQ(list.size(), 1);
    }

    // [WHEN] Score has been changed
    ScoreChanges changes;
    changes.tickFrom = 480;
    changes.tickTo = 960;
    changes.staffIdxFrom = 0;
    changes.staffIdxTo = 0;
    changes.changedTypes = { ElementType::NOTE };

    score->changesChannel().send(changes);

    // [THEN] Amount of events does match expectations
    const PlaybackEventsMap& eventsAfterScoreChange = model.resolveTrackPlaybackData(model.metronomeTrackId()).originEvents;
    EXPECT_EQ(eventsAfterScoreChange.size(), expectedSize);
    for (const auto& [timestamp, list] : eventsAfterScoreChange) {
        EXPECT_EQ(list.size(), 1);
    }

    // [WHEN] The playback model requested to be loaded with Metronome disabled
    model.setIsMetronomeEnabled(false);
    model.reload();

    const PlaybackEventsMap& eventsWhenMetronomeDisabled = model.resolveTrackPlaybackData(model.metronomeTrackId()).originEvents;

    // [THEN] No Metronome events
    EXPECT_TRUE(eventsWhenMetronomeDisabled.empty());

    delete score;
}

/**
 * @brief PlaybackModelTests_Metronome_6_4_Repeat
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 4 measures
 *          Additionally, there is a simple repeat on measure 2. In total, we'll be playing 30 beats, including repeated measure
 */
TEST_F(Engraving_PlaybackModelTests, Metronome_6_4_Repeat)
{
    // [GIVEN] Simple piece of score (Violin, 6/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(
        PLAYBACK_MODEL_TEST_FILES_DIR + "metronome_6_4_with_repeat/metronome_6_4_with_repeat.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] Expected amount of metronome events - 6 beats on every measure * 5 measures which should be played
    int expectedSize = 30;

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.setIsMetronomeEnabled(true);
    model.load(score);

    const PlaybackEventsMap& result = model.resolveTrackPlaybackData(model.metronomeTrackId()).originEvents;

    // [THEN] Amount of events does match expectations
    EXPECT_EQ(result.size(), expectedSize);

    delete score;
}

/**
 * @brief PlaybackModelTests_Note_Entry_Playback_Note
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 1 measure
 *          Additionally, we'll emulate the situation where user clicks on the first note, so that we should playback it
 *
 */
TEST_F(Engraving_PlaybackModelTests, Note_Entry_Playback_Note)
{
    // [GIVEN] Simple piece of score (Violin, 4/4, 120 bpm, Treble Cleff)
    MasterScore* score = ScoreRW::readScore(
        PLAYBACK_MODEL_TEST_FILES_DIR + "note_entry_playback/note_entry_playback_note.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] The articulation profiles repository will be returning required profiles
    ON_CALL(*m_repositoryMock, defaultProfile(_)).WillByDefault(Return(m_defaultProfile));

    // [GIVEN] The very first note of the score
    Measure* firstMeasure = score->firstMeasure();
    ASSERT_TRUE(firstMeasure);

    Segment* firstSegment = firstMeasure->segments().firstCRSegment();
    ASSERT_TRUE(firstSegment);

    const Chord* chord = toChord(firstSegment->nextChordRest(0));
    ASSERT_TRUE(chord);
    ASSERT_TRUE(chord->notes().size() == 1);

    const Note* firstNote = chord->notes().front();
    mpe::timestamp_t firstNoteTimestamp = 0;

    // [WHEN] Init automation
    score->initAutomation();

    // [GIVEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    PlaybackData result = model.resolveTrackPlaybackData(part->id(), part->instrumentId());

    // [GIVEN] Expected note event
    const mpe::NoteEvent& expectedEvent = std::get<mpe::NoteEvent>(result.originEvents.at(firstNoteTimestamp).front());

    // [THEN] Triggered events map will match our expectations
    result.offStream.onReceive(this, [firstNoteTimestamp, expectedEvent](const PlaybackEventsMap& triggeredEvents,
                                                                         bool flushOffstream) {
        ASSERT_EQ(triggeredEvents.size(), 1);
        const PlaybackEventList& eventList = triggeredEvents.at(firstNoteTimestamp);

        ASSERT_EQ(eventList.size(), 1);
        const mpe::NoteEvent& noteEvent = std::get<mpe::NoteEvent>(eventList.front());

        EXPECT_EQ(noteEvent.arrangementCtx().actualTimestamp, expectedEvent.arrangementCtx().actualTimestamp);
        // Use the score dynamics for offstream playback by default -- nominalDynamicLevel is baked into
        // the note event itself (see PlaybackModel::triggerEventsForItems), covered by this equality check
        EXPECT_EQ(noteEvent.expressionCtx(), expectedEvent.expressionCtx());
        EXPECT_EQ(noteEvent.pitchCtx(), expectedEvent.pitchCtx());

        EXPECT_TRUE(flushOffstream);
    });

    // [WHEN] User has clicked on the first note
    model.triggerEventsForItems({ firstNote }, QUARTER_NOTE_DURATION, true /*flushSounds*/);

    delete score;
}

/**
 * @brief PlaybackModelTests_Note_Entry_Playback_Chord
 * @details In this case we're building up a playback model of a simple score - Violin, 4/4, 120bpm, Treble Cleff, 1 measure
 *          Additionally, we'll emulate the situation where user wants to playback the third chord and make sure that we'll sent
 *          all the necessary events into audio-engine
 *
 */
TEST_F(Engraving_PlaybackModelTests, Note_Entry_Playback_Chord)
{
    // [GIVEN] Simple piece of score (Violin, 4/4, 120 bpm, Treble Cleff)
    Score* score = ScoreRW::readScore(
        PLAYBACK_MODEL_TEST_FILES_DIR + "note_entry_playback/note_entry_playback_chord.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1);

    const Part* part = score->parts().at(0);
    ASSERT_TRUE(part);
    ASSERT_EQ(part->instruments().size(), 1);

    // [GIVEN] The articulation profiles repository will be returning required profiles
    ON_CALL(*m_repositoryMock, defaultProfile(_)).WillByDefault(Return(m_defaultProfile));

    // [GIVEN] The third chord of the score
    Measure* firstMeasure = score->firstMeasure();
    ASSERT_TRUE(firstMeasure);

    size_t expectedNoteCount = 3;
    int thirdChordPositionTick = 480 * 2;
    timestamp_t thirdChordTimestamp = 500000 * 2;

    const Chord* thirdChord = firstMeasure->findChord(Fraction::fromTicks(thirdChordPositionTick), 0);
    ASSERT_TRUE(thirdChord);
    ASSERT_TRUE(thirdChord->notes().size() == expectedNoteCount);

    // [GIVEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    PlaybackData result = model.resolveTrackPlaybackData(part->id(), part->instrumentId());

    // [GIVEN] Expected note event
    const PlaybackEventList& expectedEvents = result.originEvents.at(thirdChordTimestamp);

    // [THEN] Triggered events map will match our expectations
    result.offStream.onReceive(this, [expectedEvents](const PlaybackEventsMap& triggeredEvents,
                                                      bool flushOffstream) {
        ASSERT_EQ(triggeredEvents.size(), 1);
        const PlaybackEventList& actualEvents = triggeredEvents.at(0);
        ASSERT_EQ(actualEvents.size(), expectedEvents.size());

        for (size_t i = 0; i < expectedEvents.size(); ++i) {
            const mpe::NoteEvent expectedNoteEvent = std::get<mpe::NoteEvent>(expectedEvents.at(i));
            const mpe::NoteEvent actualNoteEvent = std::get<mpe::NoteEvent>(actualEvents.at(i));

            EXPECT_TRUE(actualNoteEvent.arrangementCtx().actualTimestamp == 0);
            EXPECT_FALSE(actualNoteEvent.expressionCtx() == expectedNoteEvent.expressionCtx());
            EXPECT_TRUE(actualNoteEvent.pitchCtx() == expectedNoteEvent.pitchCtx());

            EXPECT_TRUE(flushOffstream);
        }
    });

    // [WHEN] Don't use the score dynamics
    model.setUseScoreDynamicsForOffstreamPlayback(false);

    // [WHEN] User has clicked on the first note
    model.triggerEventsForItems({ thirdChord }, QUARTER_NOTE_DURATION, true /*flushSounds*/);
}

/**
 * @brief PlaybackModelTests_Playback_Setup_Data_MultiInstrument
 * @details In this case we're building up a playback model of a score with 12 instruments:
 *          - sopranissimo-saxophone
 *          - marching-tenor-drums
 *          - hand-clap
 *          - guitar-steel
 *          - bass-steel-drums
 *          - alto-viol
 *          - f-wagner-tuba
 *          - bass-harmonica-hohner
 *          - chinese-tom-toms
 *          - electric-piano
 *          - boy-soprano
 *
 *          We need to make sure that playback setup data will be properly prepared, so that the score will be played with appropriate sounds
 */
TEST_F(Engraving_PlaybackModelTests, Playback_Setup_Data_MultiInstrument)
{
    // [GIVEN] Score with 12 instruments
    Score* score = ScoreRW::readScore(
        PLAYBACK_MODEL_TEST_FILES_DIR + "playback_setup_instruments/playback_setup_instruments.mscx");

    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 12);

    constexpr bool supportsSND = true; // supports single note dynamics

    // [GIVEN] Expected setup data for each instrument
    std::unordered_map<String, mpe::PlaybackSetupData> expectedSetupData = {
        { u"sopranissimo-saxophone", { SoundId::Saxophone, SoundCategory::Winds, { SoundSubCategory::Sopranissimo }, supportsSND } },
        { u"marching-tenor-drums", { SoundId::Drum, SoundCategory::Percussions, { SoundSubCategory::Marching,
                                                                                  SoundSubCategory::Snare,
                                                                                  SoundSubCategory::Tenor } } },
        { u"hand-clap", { SoundId::Clap, SoundCategory::Percussions, { SoundSubCategory::Hand } } },
        { u"guitar-steel", { SoundId::Guitar, SoundCategory::Strings, { SoundSubCategory::Acoustic,
                                                                        SoundSubCategory::Steel,
                                                                        SoundSubCategory::Plucked } } },
        { u"bass-steel-drums", { SoundId::SteelDrums, SoundCategory::Percussions, { SoundSubCategory::Metal,
                                                                                    SoundSubCategory::Steel,
                                                                                    SoundSubCategory::Bass } } },
        { u"alto-viol", { SoundId::Viol, SoundCategory::Strings, { SoundSubCategory::Alto }, supportsSND } },
        { u"f-wagner-tuba", { SoundId::Tuba, SoundCategory::Winds, { SoundSubCategory::Wagner }, supportsSND } },
        { u"bass-harmonica-hohner", { SoundId::Harmonica, SoundCategory::Winds, { SoundSubCategory::Bass,
                                                                                  SoundSubCategory::Hohner }, supportsSND } },
        { u"chinese-tom-toms", { SoundId::TomToms, SoundCategory::Percussions, { SoundSubCategory::Chinese } } },
        { u"electric-piano", { SoundId::Piano, SoundCategory::Keyboards, { SoundSubCategory::Electric } } },
        { u"crystal-synth", { SoundId::Synthesizer, SoundCategory::Keyboards, { SoundSubCategory::Electric,
                                                                                SoundSubCategory::FX_Crystal }, supportsSND } },
        { u"boy-soprano", { SoundId::Choir, SoundCategory::Voices, { SoundSubCategory::Soprano,
                                                                     SoundSubCategory::Boy }, supportsSND } },
    };

    // [WHEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    // [WHEN] The playback model requested to be loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    // [THEN] Result matches with our expectations
    for (const Part* part : score->parts()) {
        for (const auto& pair : part->instruments()) {
            const String& instrumentId = pair.second->id();
            const PlaybackData& result = model.resolveTrackPlaybackData(part->id(), instrumentId);

            EXPECT_EQ(result.setupData, expectedSetupData.at(instrumentId));
        }
    }
}

/**
 * @brief PlaybackModelTests_Score_Changes_Track_Range
 * @details A score-level change with a narrow range (e.g. inserting measures) must re-render all tracks,
 *          while an automation edit on one staff must only re-render the tracks of that staff
 *          See: https://github.com/musescore/MuseScore/issues/35246
 */
TEST_F(Engraving_PlaybackModelTests, Score_Changes_Track_Range)
{
    // [GIVEN] Score with multiple instruments
    Score* score = ScoreRW::readScore(
        PLAYBACK_MODEL_TEST_FILES_DIR + "playback_setup_instruments/playback_setup_instruments.mscx");

    ASSERT_TRUE(score);
    ASSERT_GT(score->parts().size(), 1);

    const Part* firstPart = score->parts().front();
    const Part* lastPart = score->parts().back();
    const InstrumentTrackId firstTrackId { firstPart->id(), firstPart->instrumentId() };
    const InstrumentTrackId lastTrackId { lastPart->id(), lastPart->instrumentId() };

    // [GIVEN] The articulation profiles repository will be returning profiles for StringsArticulation family
    ON_CALL(*m_repositoryMock, defaultProfile(_)).WillByDefault(Return(m_defaultProfile));

    // [GIVEN] The playback model is loaded
    PlaybackModel model(modularity::globalCtx());
    model.profilesRepository.set(m_repositoryMock);
    model.load(score);

    InstrumentTrackIdSet changedTracks;
    model.tracksDataChanged().onReceive(this, [&changedTracks](const InstrumentTrackIdSet& tracks) {
        changedTracks = tracks;
    });

    // [WHEN] A score-level change (e.g. inserting a measure) with a narrow range on the 1st staff
    ScoreChanges changes;
    changes.tickFrom = 0;
    changes.tickTo = 1920;
    changes.staffIdxFrom = 0;
    changes.staffIdxTo = 0;
    changes.changedTypes = { ElementType::SCORE, ElementType::MEASURE };
    changes.changedObjects = { { score, { CommandType::InsertTime } } };

    score->changesChannel().send(changes);

    // [THEN] All tracks are re-rendered
    EXPECT_TRUE(muse::contains(changedTracks, firstTrackId));
    EXPECT_TRUE(muse::contains(changedTracks, lastTrackId));

    // [WHEN] An automation edit on the 1st staff
    changedTracks.clear();
    changes.changedTypes = { ElementType::SCORE };
    changes.changedObjects = { { score, { CommandType::EditAutomationPoints } } };

    score->changesChannel().send(changes);

    // [THEN] Only the tracks of the 1st staff are re-rendered
    EXPECT_TRUE(muse::contains(changedTracks, firstTrackId));
    EXPECT_FALSE(muse::contains(changedTracks, lastTrackId));

    // [WHEN] An automation edit together with another score-level change on the 1st staff
    changedTracks.clear();
    changes.changedObjects = { { score, { CommandType::EditAutomationPoints, CommandType::InsertTime } } };

    score->changesChannel().send(changes);

    // [THEN] All tracks are re-rendered
    EXPECT_TRUE(muse::contains(changedTracks, firstTrackId));
    EXPECT_TRUE(muse::contains(changedTracks, lastTrackId));

    delete score;
}

/**
 * @brief PlaybackModelTests_PlayOnPasses
 * @details repeat_range.mscx has 4 measures with 4 quarter notes each. Measures 2-3 are repeated once,
 *          so the played order is: 1, 2, 3, 2, 3, 4 (24 notes in total). Measures 2 and 3 are played on passes 1 and 2
 */
TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_NoRestriction)
{
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_range/repeat_range.mscx");
    ASSERT_TRUE(score);

    EXPECT_EQ(renderedNoteEventCount(score), 24);

    delete score;
}

TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_SecondTimeOnly)
{
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_range/repeat_range.mscx");
    ASSERT_TRUE(score);

    // [GIVEN] The notes of measure 2 are played on the second pass only
    setPlayOnPasses(score, 1, { 2 });

    // [THEN] The 4 notes of measure 2 are silent on the first pass
    EXPECT_EQ(renderedNoteEventCount(score), 20);

    delete score;
}

TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_FirstTimeOnly)
{
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_range/repeat_range.mscx");
    ASSERT_TRUE(score);

    // [GIVEN] The notes of measures 2 and 3 are played on the first pass only
    setPlayOnPasses(score, 1, { 1 });
    setPlayOnPasses(score, 2, { 1 });

    // [THEN] Both measures are silent on the second pass
    EXPECT_EQ(renderedNoteEventCount(score), 16);

    delete score;
}

TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_AllPassesListed)
{
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_range/repeat_range.mscx");
    ASSERT_TRUE(score);

    setPlayOnPasses(score, 1, { 1, 2 });

    EXPECT_EQ(renderedNoteEventCount(score), 24);

    delete score;
}

TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_PassNeverReached)
{
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_range/repeat_range.mscx");
    ASSERT_TRUE(score);

    // [GIVEN] Measure 2 is only played on a third pass, which never happens
    setPlayOnPasses(score, 1, { 3 });

    // [THEN] Measure 2 is silent on both of its passes
    EXPECT_EQ(renderedNoteEventCount(score), 16);

    delete score;
}

TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_IgnoredWithoutRepeats)
{
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_range/repeat_range.mscx");
    ASSERT_TRUE(score);

    // [GIVEN] Notes restricted to the second pass, with repeat playback turned off
    setPlayOnPasses(score, 1, { 2 });

    // [THEN] The score plays straight through (4 measures) and no note is muted
    EXPECT_EQ(renderedNoteEventCount(score, false /*playRepeats*/), 16);

    delete score;
}

TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_AfterDaCapo)
{
    // [GIVEN] 6 measures with a D.C. al Fine at the end. Measures 1-2 are played twice, in the order 1-6, 1-2
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "da_capo_al_fine/da_capo_al_fine.mscx");
    ASSERT_TRUE(score);

    EXPECT_EQ(renderedNoteEventCount(score), 32);

    // [WHEN] Measure 1 is restricted to the pass after the D.C.
    setPlayOnPasses(score, 0, { 2 });

    // [THEN] It is silent the first time
    EXPECT_EQ(renderedNoteEventCount(score), 28);

    delete score;
}

TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_TiedNotesAreRestrictedSeparately)
{
    // [GIVEN] A whole note in measure 3 tied to a whole note in measure 4, rendered as one 8-quarter-note event
    Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "repeat_tempo_changes_and_tie/repeat_tempo_changes_and_tie.mscx");
    ASSERT_TRUE(score);

    EXPECT_EQ(renderedNoteEventCount(score), 1);

    // [WHEN] The restriction on the tied-to note excludes this pass
    setPlayOnPasses(score, 3, { 2 });

    // [THEN] Only the first note sounds
    EXPECT_EQ(renderedNoteEventCount(score), 1);

    // [WHEN] Only the restriction on the first note of the tie excludes this pass
    setPlayOnPasses(score, 3, {});
    setPlayOnPasses(score, 2, { 2 });

    // [THEN] The tied-to note is struck by itself
    EXPECT_EQ(renderedNoteEventCount(score), 1);

    // [WHEN] Both restrictions exclude this pass
    setPlayOnPasses(score, 3, { 2 });

    // [THEN] Nothing sounds
    EXPECT_EQ(renderedNoteEventCount(score), 0);

    delete score;
}

//! Three tied quarter notes in a repeated measure, at 120 BPM. One of them is restricted to the second pass
TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_TieChainTimings)
{
    using Timings = std::vector<std::pair<timestamp_t, duration_t> >;

    // [THEN] The expected start and length (in microseconds) of the sounds of the first pass
    const std::vector<Timings> firstPass = {
        { { 500000, 1000000 } },
        { { 0, 500000 }, { 1000000, 500000 } },
        { { 0, 1000000 } },
    };

    for (size_t restricted = 0; restricted < firstPass.size(); ++restricted) {
        Score* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-ties.mscx"));
        ASSERT_TRUE(score);

        Chord* chord = score->firstMeasure()->findChord(Fraction(static_cast<int>(restricted), 4), 0);
        ASSERT_TRUE(chord);
        chord->notes().front()->setPlayOnPasses({ 2 });

        // The second pass, starting after 4 seconds, plays the whole tie
        Timings expected = firstPass[restricted];
        expected.emplace_back(4000000, 1500000);

        EXPECT_EQ(renderedNoteTimings(score), expected) << "restricted note " << restricted;

        delete score;
    }
}

//! Quarter notes A, B tied to C, and D, in a repeated measure, with bends from A to B and from C to D
static Score* readBendScore()
{
    Score* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-bends.mscx"));
    if (!score) {
        return nullptr;
    }

    Measure* measure = score->firstMeasure();
    score->startCmd(TranslatableString::untranslatable("Playback model tests"));
    for (int i : { 0, 2 }) {
        Note* start = measure->findChord(Fraction(i, 4), 0)->notes().front();
        Note* end = measure->findChord(Fraction(i + 1, 4), 0)->notes().front();
        score->addGuitarBend(GuitarBendType::BEND, start, end);
    }
    score->endCmd();

    return score;
}

TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_BendOnStruckTiedNote)
{
    Score* score = readBendScore();
    ASSERT_TRUE(score);
    m_defaultProfile->setPattern(ArticulationType::Multibend, buildTestArticulationPattern());

    // [GIVEN] B is played on the second pass only
    score->firstMeasure()->findChord(Fraction(1, 4), 0)->notes().front()->setPlayOnPasses({ 2 });

    // [THEN] On the first pass C is struck by itself and bends to D
    const std::vector<std::pair<timestamp_t, duration_t> > expected {
        { 0, 500000 }, { 1000000, 1000000 }, { 4000000, 2000000 }
    };
    EXPECT_EQ(renderedNoteTimings(score), expected);

    delete score;
}

TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_BendOnExcludedTiedNote)
{
    Score* score = readBendScore();
    ASSERT_TRUE(score);
    m_defaultProfile->setPattern(ArticulationType::Multibend, buildTestArticulationPattern());

    // [GIVEN] C is played on the second pass only
    score->firstMeasure()->findChord(Fraction(2, 4), 0)->notes().front()->setPlayOnPasses({ 2 });

    // [THEN] On the first pass the sound ends with B, without the bend of C
    const std::vector<std::pair<timestamp_t, duration_t> > expected {
        { 0, 1000000 }, { 4000000, 2000000 }
    };
    EXPECT_EQ(renderedNoteTimings(score), expected);

    delete score;
}

//! Adds a trill to the first of three tied notes and returns that note
static Note* addTrillToTiedNotes(Score* score)
{
    Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    Ornament* trill = Factory::createOrnament(chord);
    trill->setSymId(SymId::ornamentTrill);
    chord->add(trill);

    return chord->notes().front();
}

TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_OrnamentStopsAtExcludedTiedNote)
{
    Score* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-ties.mscx"));
    ASSERT_TRUE(score);
    m_defaultProfile->setPattern(ArticulationType::Trill, buildTestArticulationPattern());

    // [GIVEN] A trill on the first of three tied notes, and the second one played on the second pass only
    addTrillToTiedNotes(score);
    score->firstMeasure()->findChord(Fraction(1, 4), 0)->notes().front()->setPlayOnPasses({ 2 });

    // [THEN] On the first pass nothing sounds while the excluded note would be played
    const auto timings = renderedNoteTimings(score);
    ASSERT_FALSE(timings.empty());
    for (const auto& [timestamp, duration] : timings) {
        EXPECT_FALSE(timestamp < 1000000 && timestamp + duration > 500000) << timestamp << " " << duration;
    }

    delete score;
}

TEST_F(Engraving_PlaybackModelTests, OrnamentStopsAtTieThatIsNotPlayed)
{
    Score* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-ties.mscx"));
    ASSERT_TRUE(score);
    m_defaultProfile->setPattern(ArticulationType::Trill, buildTestArticulationPattern());

    // [GIVEN] A trill on the first of three tied notes, whose tie is not played. No note is restricted
    addTrillToTiedNotes(score)->tieFor()->setPlaySpanner(false);

    // [THEN] From the second note on, only the tied second and third notes sound
    std::vector<std::pair<timestamp_t, duration_t> > afterTrill;
    for (const auto& timing : renderedNoteTimings(score)) {
        if (timing.first >= 500000 && timing.first < 4000000) {
            afterTrill.push_back(timing);
        }
    }

    const std::vector<std::pair<timestamp_t, duration_t> > expected { { 500000, 1000000 } };
    EXPECT_EQ(afterTrill, expected);

    delete score;
}

TEST_F(Engraving_PlaybackModelTests, OrnamentOnCyclicTies)
{
    Score* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-ties.mscx"));
    ASSERT_TRUE(score);
    m_defaultProfile->setPattern(ArticulationType::Trill, buildTestArticulationPattern());

    // [GIVEN] A trill on the first of three tied notes, and a corrupted tie from the last one back to the first one
    Note* first = addTrillToTiedNotes(score);
    Note* last = first->lastTiedNote();
    Tie* tie = Factory::createTie(last);
    tie->setTrack(last->track());
    tie->setStartNote(last);
    tie->setEndNote(first);
    last->setTieFor(tie);

    // [THEN] Rendering the trill ends
    EXPECT_FALSE(renderedNoteTimings(score).empty());

    delete score;
}

TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_GlissandoOnStruckTiedNote)
{
    Score* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-glissando.mscx"));
    ASSERT_TRUE(score);
    m_defaultProfile->setPattern(ArticulationType::DiscreteGlissando, buildTestArticulationPattern());

    // [GIVEN] B, tied to C which starts a glissando, is played on the second pass only
    score->firstMeasure()->findChord(Fraction(1, 4), 0)->notes().front()->setPlayOnPasses({ 2 });

    // [THEN] On the first pass the glissando starts with C's own attack
    const auto timings = renderedNoteTimings(score);
    EXPECT_TRUE(std::any_of(timings.begin(), timings.end(), [](const auto& timing) { return timing.first == 1000000; }));

    delete score;
}

//! B is tied to C, which starts a glissando. No note is restricted
TEST_F(Engraving_PlaybackModelTests, GlissandoAfterTieThatIsNotPlayed)
{
    m_defaultProfile->setPattern(ArticulationType::DiscreteGlissando, buildTestArticulationPattern());

    for (bool tiePlays : { true, false }) {
        Score* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-glissando.mscx"));
        ASSERT_TRUE(score);

        score->firstMeasure()->findChord(Fraction(1, 4), 0)->notes().front()->tieFor()->setPlaySpanner(tiePlays);

        // [THEN] The first step of the glissando is only struck if the tie isn't played
        const auto timings = renderedNoteTimings(score);
        EXPECT_EQ(std::any_of(timings.begin(), timings.end(), [](const auto& timing) { return timing.first == 1000000; }),
                  !tiePlays);

        delete score;
    }
}

//! The last note of the repeated section is partially tied to the first note of the score
TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_PartialTieFromExcludedNote)
{
    for (bool restricted : { false, true }) {
        Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "../playbackeventsrenderer_data/partial_tie.mscx");
        ASSERT_TRUE(score);

        // [GIVEN] The outgoing note is played on the second pass only
        if (restricted) {
            Chord* chord = score->firstMeasure()->nextMeasure()->nextMeasure()->findChord(Fraction(11, 4), 0);
            ASSERT_TRUE(chord);
            chord->notes().front()->setPlayOnPasses({ 2 });
        }

        // [THEN] Only then is the incoming note struck after the jump back
        const auto timings = renderedNoteTimings(score);
        EXPECT_EQ(std::any_of(timings.begin(), timings.end(), [](const auto& timing) { return timing.first == 6000000; }),
                  restricted);

        delete score;
    }
}

//! Changes the passes of a note while the score is loaded, and compares the result with a newly loaded model
TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_ChangeUpdatesRelatedNotes)
{
    struct Case {
        String file;
        int measureIdx = 0;
        Fraction rtick;
        std::vector<int> passes;
    };

    const std::vector<Case> cases {
        { u"playback/playbackeventsrenderer_data/partial_tie.mscx", 2, Fraction(3, 4), { 2 } }, // outgoing partial tie
        { u"playback/playbackeventsrenderer_data/partial_tie.mscx", 0, Fraction(0, 1), { 1 } }, // incoming partial tie
        { u"unrollrepeats_data/play-on-passes-ties.mscx", 0, Fraction(1, 4), { 2 } }, // tie
        { u"", 0, Fraction(3, 4), { 2 } }, // target of a bend
    };

    for (const Case& testCase : cases) {
        Score* score = testCase.file.empty() ? readBendScore() : ScoreRW::readScore(muse::io::path_t(testCase.file));
        ASSERT_TRUE(score);

        m_defaultProfile->setPattern(ArticulationType::Standard, buildTestArticulationPattern());
        m_defaultProfile->setPattern(ArticulationType::Multibend, buildTestArticulationPattern());
        EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

        const Part* part = score->parts().at(0);

        PlaybackModel model(modularity::globalCtx());
        model.profilesRepository.set(m_repositoryMock);
        model.load(score);

        const Measure* measure = score->firstMeasure();
        for (int i = 0; i < testCase.measureIdx; ++i) {
            measure = measure->nextMeasure();
        }
        Note* note = measure->findChord(measure->tick() + testCase.rtick, 0)->notes().front();

        // [WHEN] The property is changed
        score->startCmd(TranslatableString::untranslatable("Playback model tests"));
        note->undoChangeProperty(Pid::PLAY_ON_PASSES, PropertyValue::fromValue(testCase.passes));
        score->endCmd();

        // [THEN] The events are the same as if the score was loaded with it
        PlaybackModel reloaded(modularity::globalCtx());
        reloaded.profilesRepository.set(m_repositoryMock);
        reloaded.load(score);

        EXPECT_EQ(model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents,
                  reloaded.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents)
            << testCase.file.toStdString() << " " << testCase.measureIdx << " " << testCase.rtick.ticks();

        delete score;
    }
}

//! Whole notes: A tied into the repeated section B, C, with C partially tied back to B
TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_TieIntoRepeatFromExcludedNote)
{
    using Timings = std::vector<std::pair<timestamp_t, duration_t> >;

    for (bool restricted : { false, true }) {
        Score* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-tie-into-repeat.mscx"));
        ASSERT_TRUE(score);

        // [GIVEN] C is played on the second pass only
        if (restricted) {
            setPlayOnPasses(score, 2, { 2 });
        }

        // [THEN] B is held from C after the jump back, or struck by itself if C is silent
        const Timings expected = restricted
                                 ? Timings { { 0, 4000000 }, { 6000000, 2000000 }, { 8000000, 2000000 } }
        : Timings { { 0, 4000000 }, { 4000000, 4000000 }, { 8000000, 2000000 } };
        EXPECT_EQ(renderedNoteTimings(score), expected);

        delete score;
    }
}

//! Whole note A tied into the repeated section B, C, with C partially tied back to B. B has a glissando
TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_GlissandoAfterTieIntoRepeat)
{
    m_defaultProfile->setPattern(ArticulationType::DiscreteGlissando, buildTestArticulationPattern());

    for (bool restricted : { false, true }) {
        Score* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-glissando-into-repeat.mscx"));
        ASSERT_TRUE(score);

        // [GIVEN] C is played on the second pass only
        if (restricted) {
            setPlayOnPasses(score, 2, { 2 });
        }

        std::vector<timestamp_t> startTimes;
        for (const auto& timing : renderedNoteTimings(score)) {
            startTimes.push_back(timing.first);
        }

        // [THEN] After the jump back, the first step of the glissando is only played if C is silent
        EXPECT_EQ(muse::contains(startTimes, timestamp_t(6000000)), restricted);

        // [THEN] On the first pass it is held from A
        EXPECT_FALSE(muse::contains(startTimes, timestamp_t(2000000)));

        delete score;
    }
}

//! Half notes with tremolos, partially tied from the end of the repeated section to its start
TEST_F(Engraving_PlaybackModelTests, PlayOnPasses_TremoloOnPartiallyTiedNotes)
{
    using Timings = std::set<std::pair<timestamp_t, duration_t> >;

    m_defaultProfile->setPattern(ArticulationType::Standard, buildTestArticulationPattern());
    m_defaultProfile->setPattern(ArticulationType::Tremolo16th, buildTestArticulationPattern());
    EXPECT_CALL(*m_repositoryMock, defaultProfile(_)).WillRepeatedly(Return(m_defaultProfile));

    for (bool outgoingExcluded : { true, false }) {
        Score* score = ScoreRW::readScore(PLAYBACK_MODEL_TEST_FILES_DIR + "../playbackeventsrenderer_data/partially_tied_tremolo.mscx");
        ASSERT_TRUE(score);

        // [GIVEN] Either the outgoing note doesn't play before the jump back, or the incoming one after it
        if (outgoingExcluded) {
            setPlayOnPasses(score, 2, { 2 });
        } else {
            setPlayOnPasses(score, 0, { 1 });
        }

        PlaybackModel model(modularity::globalCtx());
        model.profilesRepository.set(m_repositoryMock);
        model.load(score);

        Timings tremolos;
        const Part* part = score->parts().at(0);
        for (const auto& pair : model.resolveTrackPlaybackData(part->id(), part->instrumentId()).originEvents) {
            for (const PlaybackEvent& event : pair.second) {
                if (std::holds_alternative<mpe::NoteEvent>(event)) {
                    const auto& meta = std::get<mpe::NoteEvent>(event).expressionCtx().articulations.at(ArticulationType::Tremolo16th).meta;
                    tremolos.emplace(meta.timestamp, meta.overallDuration);
                }
            }
        }

        // [THEN] The tremolo of the note that is played doesn't include the excluded one
        const Timings expected {
            { 0, HALF_NOTE_DURATION },
            { outgoingExcluded ? 6000000 : 5000000, HALF_NOTE_DURATION },
            { 11000000, HALF_NOTE_DURATION },
        };
        EXPECT_EQ(tremolos, expected) << "outgoing note excluded: " << outgoingExcluded;

        delete score;
    }
}
