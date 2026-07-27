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

#include <gmock/gmock.h>

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/note.h"
#include "notation/inotationmidiinput.h"
#include "notation/inotationsolomutestate.h"
#include "notation/tests/mocks/masternotationmock.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/tests/mocks/notationinteractionmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationplaybackmock.h"
#include "notation/tests/mocks/notationselectionmock.h"
#include "playback/tests/mocks/playbackcontrollermock.h"
#include "project/tests/mocks/projectsessionmock.h"

#include "notationscene/qml/MuseScore/NotationScene/pianokeyboard/pianokeyboardcontroller.h"

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using namespace muse;
using namespace mu;
using namespace mu::notation;

namespace {
class NotationMidiInputFake : public INotationMidiInput
{
public:
    void onMidiEventReceived(const midi::Event&) override
    {
    }

    async::Channel<std::vector<const engraving::Note*> > notesReceived() const override
    {
        return m_notesReceived;
    }

    void onRealtimeAdvance() override
    {
    }

    void sendNotes(const std::vector<const engraving::Note*>& notes)
    {
        m_notesReceived.send(notes);
    }

private:
    mutable async::Channel<std::vector<const engraving::Note*> > m_notesReceived;
};

class NotationSoloMuteStateFake : public INotationSoloMuteState
{
public:
    Ret read(const engraving::MscReader&, const io::path_t&) override
    {
        return Ret();
    }

    Ret write(io::IODevice*) override
    {
        return Ret();
    }

    bool trackSoloMuteStateExists(const engraving::InstrumentTrackId&) const override
    {
        return false;
    }

    const SoloMuteState& trackSoloMuteState(const engraving::InstrumentTrackId&) const override
    {
        return m_state;
    }

    void setTrackSoloMuteState(const engraving::InstrumentTrackId& trackId, const SoloMuteState& state) override
    {
        m_state = state;
        m_trackSoloMuteStateChanged.send(trackId, state);
    }

    void removeTrackSoloMuteState(const engraving::InstrumentTrackId&) override
    {
    }

    async::Channel<engraving::InstrumentTrackId, SoloMuteState> trackSoloMuteStateChanged() const override
    {
        return m_trackSoloMuteStateChanged;
    }

private:
    SoloMuteState m_state;
    mutable async::Channel<engraving::InstrumentTrackId, SoloMuteState> m_trackSoloMuteStateChanged;
};

engraving::InstrumentTrackId makeTrackId(int partId, const char16_t* instrumentId)
{
    return engraving::InstrumentTrackId { ID(partId), String(instrumentId) };
}
}

class PianoKeyboardControllerTests : public ::testing::Test, public async::Asyncable
{
public:
    void SetUp() override
    {
        static modularity::IoCID nextContextId = 100;
        m_iocContext = std::make_shared<modularity::Context>(nextContextId++);

        m_notationPlayback = std::make_shared<NiceMock<NotationPlaybackMock> >();
        m_masterNotation = std::make_shared<NiceMock<MasterNotationMock> >();
        ON_CALL(*m_masterNotation, playback()).WillByDefault(Return(m_notationPlayback));

        m_soloMuteState = std::make_shared<NotationSoloMuteStateFake>();
        m_interaction = std::make_shared<NiceMock<NotationInteractionMock> >();
        m_midiInput = std::make_shared<NotationMidiInputFake>();
        m_notation = std::make_shared<NiceMock<NotationMock> >();
        ON_CALL(*m_notation, soloMuteState()).WillByDefault(Return(m_soloMuteState));
        ON_CALL(*m_notation, interaction()).WillByDefault(Return(m_interaction));
        ON_CALL(*m_notation, midiInput()).WillByDefault(Return(m_midiInput));
        ON_CALL(*m_interaction, selectionChanged()).WillByDefault(Return(m_selectionChanged));

        m_projectSession = std::make_shared<NiceMock<project::ProjectSessionMock> >();
        ON_CALL(*m_projectSession, currentNotation()).WillByDefault([this]() { return m_currentNotation; });
        ON_CALL(*m_projectSession, currentNotationChanged()).WillByDefault(Return(m_currentNotationChanged));
        ON_CALL(*m_projectSession, masterNotation()).WillByDefault([this]() { return m_currentMasterNotation; });
        ON_CALL(*m_projectSession, masterNotationChanged()).WillByDefault(Return(m_masterNotationChanged));
        m_currentNotation = m_notation;
        m_currentMasterNotation = m_masterNotation;

        m_playbackController = std::make_shared<NiceMock<playback::PlaybackControllerMock> >();
        ON_CALL(*m_playbackController, isPlaying()).WillByDefault([this]() { return m_isPlaying; });
        ON_CALL(*m_playbackController, isPlayingChanged()).WillByDefault(Return(m_isPlayingChanged));
        ON_CALL(*m_playbackController, playbackPosition()).WillByDefault([this]() { return m_position; });
        ON_CALL(*m_playbackController, playbackPositionChanged()).WillByDefault(Return(m_positionChanged));
        m_audibleTracks = { makeTrackId(1, u"piano") };
        ON_CALL(*m_playbackController, audibleInstrumentTrackIds()).WillByDefault(Return(m_audibleTracks));
        ON_CALL(*m_playbackController, playbackInitedChanged()).WillByDefault(Return(m_playbackInitedChanged));
        ON_CALL(*m_playbackController, trackAdded()).WillByDefault(Return(m_trackAdded));
        ON_CALL(*m_playbackController, trackRemoved()).WillByDefault(Return(m_trackRemoved));

        modularity::ioc(m_iocContext)->registerExport<project::IProjectSession>("piano_keyboard_tests", m_projectSession);
        modularity::ioc(m_iocContext)->registerExport<playback::IPlaybackController>("piano_keyboard_tests", m_playbackController);

        m_configuration = std::make_shared<NiceMock<NotationConfigurationMock> >();
        ON_CALL(*m_configuration, isCountInEnabled()).WillByDefault(Return(false));
        ON_CALL(*m_configuration, isPlayChordSymbolsChanged()).WillByDefault(Return(m_playChordSymbolsChanged));

        m_controller = std::make_unique<PianoKeyboardController>(m_iocContext);
        m_controller->notationConfiguration.set(m_configuration);
        m_controller->keyStatesChanged().onNotify(this, [this]() {
            ++m_keyStatesChangedCount;
        });
        m_controller->init();
    }

    void TearDown() override
    {
        if (m_controller) {
            m_controller->keyStatesChanged().disconnect(this);
        }
        m_controller.reset();
        modularity::removeIoC(m_iocContext);
    }

protected:
    void enableTracking()
    {
        m_controller->setPlaybackTrackingEnabled(true);
    }

    void setPlaying(bool isPlaying)
    {
        m_isPlaying = isPlaying;
        m_isPlayingChanged.send(isPlaying);
    }

    void setPosition(audio::secs_t position)
    {
        m_position = position;
        m_positionChanged.send(position);
    }

    void setCurrentNotation(const INotationPtr& notation)
    {
        m_currentNotation = notation;
        m_currentNotationChanged.notify();
    }

    void setMasterNotation(const IMasterNotationPtr& notation)
    {
        m_currentMasterNotation = notation;
        m_masterNotationChanged.notify();
    }

    std::unique_ptr<PianoKeyboardController> m_controller;
    modularity::ContextPtr m_iocContext;
    std::shared_ptr<NiceMock<project::ProjectSessionMock> > m_projectSession;
    std::shared_ptr<NiceMock<NotationPlaybackMock> > m_notationPlayback;
    std::shared_ptr<NiceMock<MasterNotationMock> > m_masterNotation;
    std::shared_ptr<NiceMock<NotationMock> > m_notation;
    std::shared_ptr<NotationSoloMuteStateFake> m_soloMuteState;
    std::shared_ptr<NiceMock<NotationInteractionMock> > m_interaction;
    std::shared_ptr<NotationMidiInputFake> m_midiInput;
    std::shared_ptr<NiceMock<playback::PlaybackControllerMock> > m_playbackController;
    std::shared_ptr<NiceMock<NotationConfigurationMock> > m_configuration;
    INotationPtr m_currentNotation;
    IMasterNotationPtr m_currentMasterNotation;
    async::Notification m_currentNotationChanged;
    async::Notification m_masterNotationChanged;
    async::Notification m_selectionChanged;
    async::Notification m_playChordSymbolsChanged;
    bool m_isPlaying = false;
    audio::secs_t m_position = 0.0;
    async::Channel<bool> m_isPlayingChanged;
    async::Channel<audio::secs_t> m_positionChanged;
    async::Channel<bool> m_playbackInitedChanged;
    async::Channel<audio::TrackId> m_trackAdded;
    async::Channel<audio::TrackId> m_trackRemoved;
    engraving::InstrumentTrackIdSet m_audibleTracks;
    int m_keyStatesChangedCount = 0;
};

TEST_F(PianoKeyboardControllerTests, RunningQueriesImmediatelyAndUsesAudibleTracks)
{
    enableTracking();
    setPosition(1.25);

    EXPECT_CALL(*m_playbackController, audibleInstrumentTrackIds())
    .WillOnce(Return(m_audibleTracks));
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.25), m_audibleTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 60, 64 }));

    setPlaying(true);

    EXPECT_EQ(m_controller->keyState(60), KeyState::Played);
    EXPECT_EQ(m_controller->keyState(64), KeyState::Played);
    EXPECT_EQ(m_controller->keyState(65), KeyState::None);
    EXPECT_EQ(m_keyStatesChangedCount, 1);
}

TEST_F(PianoKeyboardControllerTests, CountInWaitsForFirstDifferentPosition)
{
    ON_CALL(*m_configuration, isCountInEnabled()).WillByDefault(Return(true));
    enableTracking();
    setPosition(3.0);

    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(_, _)).Times(0);
    setPlaying(true);
    setPosition(3.0);
    EXPECT_EQ(m_keyStatesChangedCount, 0);

    testing::Mock::VerifyAndClearExpectations(m_notationPlayback.get());
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(3.1), m_audibleTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 67 }));

    setPosition(3.1);

    EXPECT_EQ(m_controller->keyState(67), KeyState::Played);
    EXPECT_EQ(m_keyStatesChangedCount, 1);
}

TEST_F(PianoKeyboardControllerTests, ResumeFromPauseWaitsForCountInAgain)
{
    ON_CALL(*m_configuration, isCountInEnabled()).WillByDefault(Return(true));
    enableTracking();
    setPosition(3.0);

    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(_, _)).Times(0);
    setPlaying(true);
    setPosition(3.0);

    testing::Mock::VerifyAndClearExpectations(m_notationPlayback.get());
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(3.1), m_audibleTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 67 }));
    setPosition(3.1);
    setPlaying(false);

    testing::Mock::VerifyAndClearExpectations(m_notationPlayback.get());
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(_, _)).Times(0);
    setPlaying(true);
    setPosition(3.1);

    testing::Mock::VerifyAndClearExpectations(m_notationPlayback.get());
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(3.2), m_audibleTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 69 }));
    setPosition(3.2);

    EXPECT_EQ(m_controller->keyState(67), KeyState::None);
    EXPECT_EQ(m_controller->keyState(69), KeyState::Played);
    EXPECT_EQ(m_keyStatesChangedCount, 3);
}

TEST_F(PianoKeyboardControllerTests, PositionChangesAreIgnoredUnlessRunningAndSameKeysDoNotNotify)
{
    enableTracking();

    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(_, _)).Times(0);
    setPosition(1.0);
    setPlaying(false);
    setPosition(2.0);
    EXPECT_EQ(m_keyStatesChangedCount, 0);

    testing::Mock::VerifyAndClearExpectations(m_notationPlayback.get());
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(_, _))
    .Times(2)
    .WillRepeatedly(Return(std::vector<midi::note_idx_t> { 60 }));

    setPlaying(true);
    setPosition(2.5);
    setPosition(2.5);

    EXPECT_EQ(m_controller->keyState(60), KeyState::Played);
    EXPECT_EQ(m_keyStatesChangedCount, 1);
}

TEST_F(PianoKeyboardControllerTests, PositionChangesReuseCachedAudibleTracks)
{
    enableTracking();
    setPosition(1.0);

    EXPECT_CALL(*m_playbackController, audibleInstrumentTrackIds())
    .Times(1)
    .WillOnce(Return(m_audibleTracks));
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(_, m_audibleTracks))
    .Times(3)
    .WillRepeatedly(Return(std::vector<midi::note_idx_t> { 60 }));

    setPlaying(true);
    setPosition(2.0);
    setPosition(3.0);
}

TEST_F(PianoKeyboardControllerTests, PlaybackTrackChangesInvalidateAudibleTracksCache)
{
    enableTracking();
    setPosition(1.0);
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), m_audibleTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 60 }));
    setPlaying(true);

    const engraving::InstrumentTrackIdSet replacementTracks = { makeTrackId(2, u"violin") };
    EXPECT_CALL(*m_playbackController, audibleInstrumentTrackIds())
    .WillOnce(Return(replacementTracks));
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), replacementTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 67 }));

    m_trackAdded.send(42);

    EXPECT_EQ(m_controller->keyState(60), KeyState::None);
    EXPECT_EQ(m_controller->keyState(67), KeyState::Played);

    const engraving::InstrumentTrackIdSet removedTrackResult = { makeTrackId(3, u"flute") };
    EXPECT_CALL(*m_playbackController, audibleInstrumentTrackIds())
    .WillOnce(Return(removedTrackResult));
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), removedTrackResult))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 69 }));

    m_trackRemoved.send(42);

    EXPECT_EQ(m_controller->keyState(67), KeyState::None);
    EXPECT_EQ(m_controller->keyState(69), KeyState::Played);

    const engraving::InstrumentTrackIdSet initializedTrackResult = { makeTrackId(4, u"trumpet") };
    EXPECT_CALL(*m_playbackController, audibleInstrumentTrackIds())
    .WillOnce(Return(initializedTrackResult));
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), initializedTrackResult))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 72 }));

    m_playbackInitedChanged.send(true);

    EXPECT_EQ(m_controller->keyState(69), KeyState::None);
    EXPECT_EQ(m_controller->keyState(72), KeyState::Played);
}

TEST_F(PianoKeyboardControllerTests, PauseStopAndResumePreservePressedKey)
{
    m_controller->setPressedKey(60);
    enableTracking();
    setPosition(1.0);
    ON_CALL(*m_notationPlayback, activePlaybackPitches(_, _))
    .WillByDefault(Return(std::vector<midi::note_idx_t> { 64 }));

    setPlaying(true);
    EXPECT_EQ(m_controller->keyState(60), KeyState::Played);
    EXPECT_EQ(m_controller->keyState(64), KeyState::Played);

    setPlaying(false);
    EXPECT_EQ(m_controller->keyState(60), KeyState::Played);
    EXPECT_EQ(m_controller->keyState(64), KeyState::None);

    setPlaying(true);
    EXPECT_EQ(m_controller->keyState(64), KeyState::Played);

    setPlaying(false);
    EXPECT_EQ(m_controller->keyState(60), KeyState::Played);
    EXPECT_EQ(m_controller->keyState(64), KeyState::None);
}

TEST_F(PianoKeyboardControllerTests, PlaybackPreservesSelectionAndMidiStates)
{
    muse::ValCh<bool> useWrittenPitch;
    useWrittenPitch.val = true;
    ON_CALL(*m_configuration, midiUseWrittenPitch()).WillByDefault(Return(useWrittenPitch));

    std::unique_ptr<engraving::MasterScore> score(engraving::compat::ScoreAccess::createMasterScore(nullptr));
    std::shared_ptr<engraving::Chord> chord = engraving::Factory::makeChord(score->dummy());
    engraving::Note* note60 = engraving::Factory::createNote(chord.get());
    note60->setPitch(60);
    chord->add(note60);
    engraving::Note* note64 = engraving::Factory::createNote(chord.get());
    note64->setPitch(64);
    chord->add(note64);

    auto selection = std::make_shared<NiceMock<NotationSelectionMock> >();
    ON_CALL(*selection, isNone()).WillByDefault(Return(false));
    ON_CALL(*selection, notes(_)).WillByDefault(Return(std::vector<engraving::Note*> { note60 }));
    ON_CALL(*m_interaction, selection()).WillByDefault(Return(selection));
    m_selectionChanged.notify();

    EXPECT_EQ(m_controller->keyState(60), KeyState::Selected);
    EXPECT_EQ(m_controller->keyState(64), KeyState::OtherInSelectedChord);
    EXPECT_FALSE(m_controller->isFromMidi());

    enableTracking();
    setPosition(1.0);
    ON_CALL(*m_notationPlayback, activePlaybackPitches(_, _))
    .WillByDefault(Return(std::vector<midi::note_idx_t> { 60, 67 }));
    setPlaying(true);

    EXPECT_EQ(m_controller->keyState(60), KeyState::Played);
    EXPECT_EQ(m_controller->keyState(64), KeyState::OtherInSelectedChord);
    EXPECT_EQ(m_controller->keyState(67), KeyState::Played);

    m_midiInput->sendNotes({ note64 });
    EXPECT_TRUE(m_controller->isFromMidi());
    EXPECT_EQ(m_controller->keyState(60), KeyState::Played);
    EXPECT_EQ(m_controller->keyState(64), KeyState::Selected);
    EXPECT_EQ(m_controller->keyState(67), KeyState::Played);

    setPlaying(false);
    EXPECT_TRUE(m_controller->isFromMidi());
    EXPECT_EQ(m_controller->keyState(60), KeyState::OtherInSelectedChord);
    EXPECT_EQ(m_controller->keyState(64), KeyState::Selected);
    EXPECT_EQ(m_controller->keyState(67), KeyState::None);
}

TEST_F(PianoKeyboardControllerTests, SeekReplacesPlaybackKeys)
{
    enableTracking();
    setPosition(1.0);
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), _))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 60 }));
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(8.0), _))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 72 }));

    setPlaying(true);
    setPosition(8.0);

    EXPECT_EQ(m_controller->keyState(60), KeyState::None);
    EXPECT_EQ(m_controller->keyState(72), KeyState::Played);
    EXPECT_EQ(m_keyStatesChangedCount, 2);
}

TEST_F(PianoKeyboardControllerTests, AudibleTracksChangeRefreshesAtSamePosition)
{
    enableTracking();
    setPosition(1.0);
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), m_audibleTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 60 }));
    setPlaying(true);

    const engraving::InstrumentTrackIdSet replacementTracks = { makeTrackId(2, u"violin") };
    EXPECT_CALL(*m_playbackController, audibleInstrumentTrackIds())
    .WillOnce(Return(replacementTracks));
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), replacementTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 67 }));

    m_soloMuteState->setTrackSoloMuteState(*replacementTracks.cbegin(), { false, true });

    EXPECT_EQ(m_controller->keyState(60), KeyState::None);
    EXPECT_EQ(m_controller->keyState(67), KeyState::Played);
    EXPECT_EQ(m_keyStatesChangedCount, 2);
}

TEST_F(PianoKeyboardControllerTests, ChordSymbolsConfigurationChangeRefreshesAtSamePosition)
{
    enableTracking();
    setPosition(1.0);
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), _))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 60 }));
    setPlaying(true);

    const engraving::InstrumentTrackIdSet replacementTracks = { makeTrackId(2, u"chord-symbols") };
    EXPECT_CALL(*m_playbackController, audibleInstrumentTrackIds())
    .WillOnce(Return(replacementTracks));
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), replacementTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 64 }));

    m_playChordSymbolsChanged.notify();

    EXPECT_EQ(m_controller->keyState(60), KeyState::None);
    EXPECT_EQ(m_controller->keyState(64), KeyState::Played);
    EXPECT_EQ(m_keyStatesChangedCount, 2);
}

TEST_F(PianoKeyboardControllerTests, SelectionChangeRefreshesRangePlaybackAtSamePosition)
{
    enableTracking();
    setPosition(1.0);
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), _))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 60 }));
    setPlaying(true);

    const engraving::InstrumentTrackIdSet replacementTracks = { makeTrackId(2, u"violin") };
    EXPECT_CALL(*m_playbackController, audibleInstrumentTrackIds())
    .WillOnce(Return(replacementTracks));
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), replacementTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 72 }));

    m_selectionChanged.notify();

    EXPECT_EQ(m_controller->keyState(60), KeyState::None);
    EXPECT_EQ(m_controller->keyState(72), KeyState::Played);
    EXPECT_EQ(m_keyStatesChangedCount, 2);
}

TEST_F(PianoKeyboardControllerTests, DisabledTrackingDoesNotQueryOrNotifyAndReopenRefreshes)
{
    setPosition(2.0);
    ON_CALL(*m_configuration, isCountInEnabled()).WillByDefault(Return(true));

    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(_, _)).Times(0);
    setPlaying(true);
    setPosition(2.0);
    setPosition(2.1);
    m_soloMuteState->setTrackSoloMuteState(*m_audibleTracks.cbegin(), { true, false });
    m_playChordSymbolsChanged.notify();
    m_selectionChanged.notify();
    EXPECT_EQ(m_keyStatesChangedCount, 0);

    testing::Mock::VerifyAndClearExpectations(m_notationPlayback.get());
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(2.1), m_audibleTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 69 }));

    enableTracking();

    EXPECT_EQ(m_controller->keyState(69), KeyState::Played);
    EXPECT_EQ(m_keyStatesChangedCount, 1);

    m_controller->setPlaybackTrackingEnabled(false);
    EXPECT_EQ(m_controller->keyState(69), KeyState::None);
    EXPECT_EQ(m_keyStatesChangedCount, 1);

    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(2.1), m_audibleTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 69 }));
    enableTracking();
    EXPECT_EQ(m_controller->keyState(69), KeyState::Played);
    EXPECT_EQ(m_keyStatesChangedCount, 2);
}

TEST_F(PianoKeyboardControllerTests, CurrentNotationSwitchRefreshesAndDisconnectsOldSoloMuteState)
{
    enableTracking();
    setPosition(1.0);
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), _))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 60 }));
    setPlaying(true);

    auto replacementSoloMuteState = std::make_shared<NotationSoloMuteStateFake>();
    auto replacementInteraction = std::make_shared<NiceMock<NotationInteractionMock> >();
    auto replacementMidiInput = std::make_shared<NotationMidiInputFake>();
    auto replacementNotation = std::make_shared<NiceMock<NotationMock> >();
    ON_CALL(*replacementNotation, soloMuteState()).WillByDefault(Return(replacementSoloMuteState));
    ON_CALL(*replacementNotation, interaction()).WillByDefault(Return(replacementInteraction));
    ON_CALL(*replacementNotation, midiInput()).WillByDefault(Return(replacementMidiInput));

    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), m_audibleTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 65 }));
    setCurrentNotation(replacementNotation);

    EXPECT_EQ(m_controller->keyState(60), KeyState::None);
    EXPECT_EQ(m_controller->keyState(65), KeyState::Played);

    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(_, _)).Times(0);
    m_soloMuteState->setTrackSoloMuteState(*m_audibleTracks.cbegin(), { true, false });

    testing::Mock::VerifyAndClearExpectations(m_notationPlayback.get());
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), m_audibleTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 69 }));
    replacementSoloMuteState->setTrackSoloMuteState(*m_audibleTracks.cbegin(), { false, true });

    EXPECT_EQ(m_controller->keyState(65), KeyState::None);
    EXPECT_EQ(m_controller->keyState(69), KeyState::Played);
}

TEST_F(PianoKeyboardControllerTests, MasterNotationSwitchAndMissingMasterRefreshPlayback)
{
    enableTracking();
    setPosition(1.0);
    EXPECT_CALL(*m_notationPlayback, activePlaybackPitches(audio::secs_t(1.0), _))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 60 }));
    setPlaying(true);

    auto replacementPlayback = std::make_shared<NiceMock<NotationPlaybackMock> >();
    auto replacementMaster = std::make_shared<NiceMock<MasterNotationMock> >();
    ON_CALL(*replacementMaster, playback()).WillByDefault(Return(replacementPlayback));
    EXPECT_CALL(*replacementPlayback, activePlaybackPitches(audio::secs_t(1.0), m_audibleTracks))
    .WillOnce(Return(std::vector<midi::note_idx_t> { 65 }));

    setMasterNotation(replacementMaster);
    EXPECT_EQ(m_controller->keyState(60), KeyState::None);
    EXPECT_EQ(m_controller->keyState(65), KeyState::Played);

    setMasterNotation(nullptr);
    EXPECT_EQ(m_controller->keyState(65), KeyState::None);
}

TEST_F(PianoKeyboardControllerTests, DestructionDisconnectsPlaybackSubscriptions)
{
    m_controller->keyStatesChanged().disconnect(this);
    m_controller.reset();

    setPlaying(true);
    setPosition(10.0);
    SUCCEED();
}
