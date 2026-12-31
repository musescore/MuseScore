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

#include <chrono>
#include <thread>

#include <gmock/gmock.h>

#include "async/processevents.h"
#include "async/promise.h"
#include "itickerprovider.h"
#include "modularity/ioc.h"

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/durationtype.h"
#include "engraving/dom/input.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/masterscore.h"
#include "engraving/editing/editpart.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/tests/utils/scorerw.h"

#include "midi/midievent.h"
#include "async/asyncable.h"
#include "global/timer.h"
#include "playback/iplaybackcontroller.h"
#include "notation/inotationconfiguration.h"
#include "rcommand/icommanddispatcher.h"
#include "notation/inotationmidiinput.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationundostack.h"
#include "notation/internal/igetscore.h"

#include "notation/internal/notationmidiinput.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/tests/mocks/notationinteractionmock.h"
#include "notation/tests/mocks/notationnoteinputmock.h"
#include "notation/tests/mocks/notationselectionmock.h"
#include "notation/tests/mocks/notationundostackmock.h"
#include "notation/notationcommands.h"
#include "notation/notationtypes.h"

#include "playback/tests/mocks/playbackcontrollermock.h"
#include "rcommand/tests/mocks/commanddispatchermock.h"

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

using namespace muse;
using namespace mu;
using namespace mu::engraving;
using namespace mu::notation;

namespace {
const io::path_t TEST_SCORE_PATH("data/test.mscx");
const std::string TEST_MODULE("notation_midi_input_utests");

midi::Event midi10NoteOn(int pitch, int velocity)
{
    midi::Event event(midi::Event::Opcode::NoteOn, midi::Event::MessageType::ChannelVoice10);
    event.setChannel(0);
    event.setNote(static_cast<uint8_t>(pitch));
    event.setVelocity7(static_cast<uint8_t>(velocity));
    return event;
}

midi::Event midi10NoteOff(int pitch)
{
    midi::Event event(midi::Event::Opcode::NoteOff, midi::Event::MessageType::ChannelVoice10);
    event.setChannel(0);
    event.setNote(static_cast<uint8_t>(pitch));
    event.setVelocity7(64);
    return event;
}

midi::Event midi10ControlChange(int index, int data)
{
    midi::Event event(midi::Event::Opcode::ControlChange, midi::Event::MessageType::ChannelVoice10);
    event.setChannel(0);
    event.setIndex(static_cast<uint8_t>(index));
    event.setData(static_cast<uint32_t>(data));
    return event;
}

midi::Event midi10PitchBend(int data)
{
    midi::Event event(midi::Event::Opcode::PitchBend, midi::Event::MessageType::ChannelVoice10);
    event.setChannel(0);
    event.setData(static_cast<uint32_t>(data));
    return event;
}

midi::Event midi10ProgramChange(int program)
{
    midi::Event event(midi::Event::Opcode::ProgramChange, midi::Event::MessageType::ChannelVoice10);
    event.setChannel(0);
    event.setProgram(static_cast<uint8_t>(program));
    return event;
}

class GetScoreFake : public IGetScore
{
public:
    explicit GetScoreFake(const std::function<Score* ()>& scoreProvider)
        : m_scoreProvider(scoreProvider) {}

    Score* score() const override { return m_scoreProvider(); }
    async::Notification scoreInited() const override { return m_scoreInited; }

private:
    std::function<Score* ()> m_scoreProvider;
    mutable async::Notification m_scoreInited;
};

struct PlayElementsCall
{
    //! NOTE Pitches are snapshotted at call time: a released preview note is deleted
    //! by the caller right after playback, so the raw elements must not be read later.
    std::vector<int> pitches;
    std::vector<int> userVelocities;
    std::vector<int> staffIdxs;
    std::vector<const EngravingItem*> elements;
    playback::IPlaybackController::PlayParams params;
    bool isMidi = false;
};

struct PlayNotesCall
{
    NoteValList notes;
    staff_idx_t staffIdx = 0;
    const Segment* segment = nullptr;
    playback::IPlaybackController::PlayParams params;
};

std::vector<int> pitchesOf(const std::vector<const EngravingItem*>& elements)
{
    std::vector<int> pitches;
    for (const EngravingItem* element : elements) {
        if (element && element->isNote()) {
            pitches.push_back(toNote(element)->pitch());
        }
    }
    return pitches;
}

std::vector<int> pitchesOf(const NoteValList& notes)
{
    std::vector<int> pitches;
    for (const NoteVal& note : notes) {
        pitches.push_back(note.pitch);
    }
    return pitches;
}
}

class NotationMidiInputTests : public ::testing::Test, public muse::async::Asyncable
{
public:
    void SetUp() override
    {
        static modularity::IoCID nextContextId = 1000;
        m_iocCtx = std::make_shared<modularity::Context>(nextContextId++);

        m_configuration = std::make_shared<NiceMock<NotationConfigurationMock> >();
        modularity::globalIoc()->registerExport<INotationConfiguration>(TEST_MODULE, m_configuration);

        m_playbackController = std::make_shared<NiceMock<playback::PlaybackControllerMock> >();
        modularity::ioc(m_iocCtx)->registerExport<playback::IPlaybackController>(TEST_MODULE, m_playbackController);

        m_dispatcher = std::make_shared<NiceMock<rcommand::CommandDispatcherMock> >();
        modularity::ioc(m_iocCtx)->registerExport<rcommand::ICommandDispatcher>(TEST_MODULE, m_dispatcher);

        m_interaction = std::make_shared<NiceMock<NotationInteractionMock> >();
        m_noteInput = std::make_shared<NiceMock<NotationNoteInputMock> >();
        m_undoStack = std::make_shared<NiceMock<NotationUndoStackMock> >();
        m_selection = std::make_shared<NiceMock<NotationSelectionMock> >();

        ON_CALL(*m_interaction, noteInput()).WillByDefault(Return(m_noteInput));
        ON_CALL(*m_interaction, selection()).WillByDefault(Return(m_selection));
        ON_CALL(*m_noteInput, state()).WillByDefault(ReturnRef(m_inputState));
        ON_CALL(*m_noteInput, isNoteInputMode()).WillByDefault(Return(false));
        ON_CALL(*m_noteInput, setInputNotes(_)).WillByDefault([this](const NoteValList& notes) {
            m_inputNotesCalls.push_back(notes);
            m_inputState.setNotes(notes);
        });
        ON_CALL(*m_noteInput, setRestMode(_)).WillByDefault([this](bool rest) {
            m_restModeCalls.push_back(rest);
        });

        ON_CALL(*m_configuration, startNoteInputAtSelectedNoteRestWhenPressingMidiKey()).WillByDefault(Return(false));
        ON_CALL(*m_configuration, useMidiVelocityAndDurationDuringNoteInput()).WillByDefault(Return(false));
        ON_CALL(*m_configuration, isPlayPreviewNotesInInputByDuration()).WillByDefault(Return(false));
        ON_CALL(*m_configuration, isMetronomeEnabled()).WillByDefault(Return(true));
        ON_CALL(*m_configuration, delayBetweenNotesInRealTimeModeMilliseconds()).WillByDefault(Return(100));
        ON_CALL(*m_configuration, midiUseWrittenPitch()).WillByDefault([]() {
            muse::ValCh<bool> value;
            value.val = true;
            return value;
        });

        ON_CALL(*m_playbackController, playElements(_, _, _)).WillByDefault(
            [this](const std::vector<const EngravingItem*>& elements,
                   const playback::IPlaybackController::PlayParams& params, bool isMidi) {
            PlayElementsCall call;
            call.pitches = pitchesOf(elements);
            for (const EngravingItem* element : elements) {
                call.userVelocities.push_back(element && element->isNote() ? toNote(element)->userVelocity() : -1);
                call.staffIdxs.push_back(element && element->isNote() ? static_cast<int>(toNote(element)->staffIdx()) : -1);
            }
            call.elements = elements;
            call.params = params;
            call.isMidi = isMidi;
            m_playElementsCalls.push_back(call);
        });
        ON_CALL(*m_interaction, showItem(_, _)).WillByDefault([this](const EngravingItem* item, int staffIndex) {
            m_showItemCalls.push_back({ item, staffIndex });
        });
        ON_CALL(*m_interaction, showError(::testing::Matcher<const muse::Ret&>(::testing::_))).WillByDefault(
            [this](const muse::Ret& ret) { m_showErrorCalls.push_back(ret); });
        ON_CALL(*m_playbackController, playMetronome(_)).WillByDefault([this](int tick) {
            m_playMetronomeTicks.push_back(tick);
        });
        ON_CALL(*m_playbackController, seekElement(_, _)).WillByDefault([this](const EngravingItem* element, bool flushSound) {
            m_seekElementCalls.push_back({ element, flushSound });
        });
        ON_CALL(*m_playbackController, triggerControllers(_, _, _)).WillByDefault(
            [this](const muse::mpe::ControllerChangeEventList& list, staff_idx_t staffIdx, int tick) {
            m_triggerControllersCalls.push_back({ list, staffIdx, tick });
        });
        ON_CALL(*m_undoStack, commitChanges()).WillByDefault(Return(make_ok()));

        ON_CALL(*m_playbackController, playNotes(_, _, _, _)).WillByDefault(
            [this](const NoteValList& notes, staff_idx_t staffIdx, const Segment* segment,
                   const playback::IPlaybackController::PlayParams& params) {
            m_playNotesCalls.push_back({ notes, staffIdx, segment, params });
        });

        ON_CALL(*m_dispatcher, dispatch(_, _)).WillByDefault(
            [this](const rcommand::Request& request, bool maybeRedirect) {
            m_dispatchRequests.push_back(request);
            m_dispatchMaybeRedirect.push_back(maybeRedirect);
            return async::make_promise<rcommand::Response>([request](auto resolve) {
                return resolve(rcommand::make_response(request, make_ok()));
            });
        });

        m_score.reset(ScoreRW::readScore(TEST_SCORE_PATH));
        auto getScore = std::make_unique<GetScoreFake>([this]() { return m_score.get(); });
        m_midiInput = std::make_unique<NotationMidiInput>(getScore.get(), m_interaction, m_undoStack, m_iocCtx);
        m_getScore = std::move(getScore);
    }

    void TearDown() override
    {
        m_midiInput.reset();
        m_getScore.reset();
        m_score.reset();

        modularity::globalIoc()->unregister<INotationConfiguration>(TEST_MODULE);
        modularity::removeIoC(m_iocCtx);
    }

protected:
    void setNoteInputMode(bool enabled, NoteEntryMethod method = NoteEntryMethod::BY_NOTE_NAME)
    {
        ON_CALL(*m_noteInput, isNoteInputMode()).WillByDefault(Return(enabled));
        m_inputState.setNoteEntryMethod(method);
    }

    void setScoreInputPosition()
    {
        m_score->inputState().setTrack(0);
        m_score->inputState().setSegment(m_score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
        m_score->inputState().setDuration(DurationType::V_QUARTER);
        m_score->inputState().setNoteEntryMode(true);
    }

    void pumpTicker()
    {
        std::shared_ptr<ITickerProvider> ticker = modularity::globalIoc()->resolve<ITickerProvider>("");
        if (ticker) {
            ticker->process();
        }
        async::processMessages();
    }

    bool waitFor(const std::function<bool()>& predicate, int timeoutMs = 2000)
    {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
        while (std::chrono::steady_clock::now() < deadline) {
            if (predicate()) {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            pumpTicker();
        }
        return predicate();
    }

    void waitSomeTime(int ms = 80)
    {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while (std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            pumpTicker();
        }
    }

    bool sendNoteOnStream(int count, int intervalMs)
    {
        bool observed = false;
        for (int i = 0; i < count; ++i) {
            m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
            waitSomeTime(intervalMs);
            if (!m_playElementsCalls.empty()) {
                observed = true;
            }
        }
        return observed;
    }

    std::unique_ptr<NotationMidiInput> m_midiInput;
    std::unique_ptr<GetScoreFake> m_getScore;
    std::unique_ptr<MasterScore> m_score;
    modularity::ContextPtr m_iocCtx;

    std::shared_ptr<NiceMock<NotationConfigurationMock> > m_configuration;
    std::shared_ptr<NiceMock<NotationInteractionMock> > m_interaction;
    std::shared_ptr<NiceMock<NotationNoteInputMock> > m_noteInput;
    std::shared_ptr<NiceMock<NotationUndoStackMock> > m_undoStack;
    std::shared_ptr<NiceMock<NotationSelectionMock> > m_selection;
    std::shared_ptr<NiceMock<playback::PlaybackControllerMock> > m_playbackController;
    std::shared_ptr<NiceMock<rcommand::CommandDispatcherMock> > m_dispatcher;

    InputState m_inputState;
    std::vector<std::pair<const EngravingItem*, bool> > m_seekElementCalls;
    std::vector<std::tuple<muse::mpe::ControllerChangeEventList, staff_idx_t, int> > m_triggerControllersCalls;
    std::vector<int> m_playMetronomeTicks;
    std::vector<PlayElementsCall> m_playElementsCalls;
    std::vector<PlayNotesCall> m_playNotesCalls;
    std::vector<NoteValList> m_inputNotesCalls;
    std::vector<bool> m_restModeCalls;
    std::vector<rcommand::Request> m_dispatchRequests;
    std::vector<bool> m_dispatchMaybeRedirect;
    std::vector<std::pair<const EngravingItem*, int> > m_showItemCalls;
    std::vector<muse::Ret> m_showErrorCalls;
};

TEST_F(NotationMidiInputTests, UnacceptedOpcodeIsDroppedAndNothingIsPlayed)
{
    //! GIVEN A score with a staff and no note input
    //! WHEN An unaccepted program-change opcode arrives
    m_midiInput->onMidiEventReceived(midi10ProgramChange(5));
    waitSomeTime();

    //! THEN Nothing is played
    EXPECT_EQ(m_playElementsCalls.size(), 0u);

    //! WHEN An accepted note-on arrives afterwards
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));

    //! THEN Only the accepted note-on is played
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.size(), 1u);
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 60 }));
}

TEST_F(NotationMidiInputTests, PreviewNoteCarriesKeyVelocity)
{
    //! GIVEN A score with a staff and no note input
    //! WHEN A note-on with velocity 90 arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));

    //! THEN The preview note is played with the key velocity
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.size(), 1u);
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 60 }));
    EXPECT_EQ(m_playElementsCalls.front().userVelocities, std::vector<int>({ 90 }));
    EXPECT_FALSE(m_playElementsCalls.front().params.flushSound);
    ASSERT_TRUE(m_playElementsCalls.front().params.duration.has_value());
    EXPECT_EQ(m_playElementsCalls.front().params.duration.value(), muse::mpe::INFINITE_DURATION);
    EXPECT_TRUE(m_playElementsCalls.front().isMidi);
}

TEST_F(NotationMidiInputTests, SecondKeyWithinProcessIntervalJoinsBatchAsOneChord)
{
    //! GIVEN A score with a staff and no note input
    //! WHEN Two note-ons arrive before the process interval elapses
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    m_midiInput->onMidiEventReceived(midi10NoteOn(64, 90));

    //! THEN Both keys are played together in a single batch
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.size(), 1u);
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 60, 64 }));
}

TEST_F(NotationMidiInputTests, ScoreWithNoStavesDiscardsQueuedEvents)
{
    //! GIVEN A score with no staves
    m_score.reset(compat::ScoreAccess::createMasterScore(nullptr));
    ASSERT_TRUE(m_score->noStaves());

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    waitSomeTime();

    //! THEN Nothing is played for it
    EXPECT_EQ(m_playElementsCalls.size(), 0u);

    //! WHEN The score is replaced with one that has a staff and another note-on arrives
    m_score.reset(ScoreRW::readScore(TEST_SCORE_PATH));
    m_midiInput->onMidiEventReceived(midi10NoteOn(67, 90));

    //! THEN Only the second note-on is played
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.size(), 1u);
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 67 }));
}

TEST_F(NotationMidiInputTests, NoteOnWithSelectedNoteRestStartsNoteInputWhenOptionIsOn)
{
    //! GIVEN The option is on and a note/rest is selected, no note input yet
    ON_CALL(*m_configuration, startNoteInputAtSelectedNoteRestWhenPressingMidiKey()).WillByDefault(Return(true));
    ON_CALL(*m_selection, elementsSelected(_)).WillByDefault(Return(true));

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));

    //! THEN Note input is started through the dispatcher
    ASSERT_TRUE(waitFor([this]() { return !m_dispatchRequests.empty(); }));
    ASSERT_EQ(m_dispatchRequests.size(), 1u);
    EXPECT_EQ(m_dispatchRequests.front().command.toString(), "command://notation/toggle-note-input");
    EXPECT_FALSE(m_dispatchMaybeRedirect.front());
}

using NoteInputNotStartedParams = std::tuple<bool, bool, bool, std::vector<int> >; // option, note/rest selected, is note-on, expected played pitches

class NotationMidiInputNotStartedTests : public NotationMidiInputTests, public ::testing::WithParamInterface<NoteInputNotStartedParams>
{
};

TEST_P(NotationMidiInputNotStartedTests, NoteInputIsNotStartedAndKeyOnlyPreviews)
{
    const bool optionOn = std::get<0>(GetParam());
    const bool selected = std::get<1>(GetParam());
    const bool isNoteOn = std::get<2>(GetParam());

    //! GIVEN The given option and selection state, no note input yet
    ON_CALL(*m_configuration, startNoteInputAtSelectedNoteRestWhenPressingMidiKey()).WillByDefault(Return(optionOn));
    ON_CALL(*m_selection, elementsSelected(_)).WillByDefault(Return(selected));

    //! WHEN A key event arrives
    m_midiInput->onMidiEventReceived(isNoteOn ? midi10NoteOn(60, 90) : midi10NoteOff(60));

    //! THEN The batch is processed (a preview / release reaches playback) but note input is not started
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    EXPECT_EQ(m_dispatchRequests.size(), 0u);
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::get<3>(GetParam()));
}

INSTANTIATE_TEST_SUITE_P(NotStarted, NotationMidiInputNotStartedTests,
                         ::testing::Values(
                             std::make_tuple(false, true, true, std::vector<int>({ 60 })),  // option off
                             std::make_tuple(true, false, true, std::vector<int>({ 60 })),  // nothing selected
                             std::make_tuple(true, true, false, std::vector<int>({})))  // batch has no NoteOn
                         );

TEST_F(NotationMidiInputTests, ByDurationEventsGoToInputStateInsteadOfScore)
{
    //! GIVEN Note input by duration with preview notes at a valid score input position
    setNoteInputMode(true, NoteEntryMethod::BY_DURATION);
    setScoreInputPosition();
    ON_CALL(*m_configuration, isPlayPreviewNotesInInputByDuration()).WillByDefault(Return(true));

    //! WHEN A note-on for a pitch not in the score arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(67, 80));

    //! THEN The event goes to the input state and is previewed, nothing is entered into the score
    ASSERT_TRUE(waitFor([this]() { return !m_inputNotesCalls.empty(); }));
    EXPECT_EQ(pitchesOf(m_inputNotesCalls.front()), std::vector<int>({ 67 }));
    ASSERT_EQ(m_playNotesCalls.size(), 1u);
    EXPECT_EQ(pitchesOf(m_playNotesCalls.front().notes), std::vector<int>({ 67 }));
    EXPECT_EQ(m_playElementsCalls.size(), 0u);
    Chord* chord = m_score->firstMeasure()->findChord(Fraction(0, 1), 0);
    ASSERT_NE(chord, nullptr);
    ASSERT_EQ(chord->notes().size(), 1u);
    EXPECT_EQ(chord->notes().front()->pitch(), 60);
}

TEST_F(NotationMidiInputTests, ByDurationNoteOnSetsInputNoteWithVelocityAndTurnsOffRestMode)
{
    //! GIVEN Note input by duration with preview notes
    setNoteInputMode(true, NoteEntryMethod::BY_DURATION);
    ON_CALL(*m_configuration, isPlayPreviewNotesInInputByDuration()).WillByDefault(Return(true));

    //! WHEN A note-on with velocity 90 arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));

    //! THEN The input note carries pitch 60 and the key velocity, and rest mode is off
    ASSERT_TRUE(waitFor([this]() { return !m_inputNotesCalls.empty(); }));
    ASSERT_EQ(m_inputNotesCalls.front().size(), 1u);
    EXPECT_EQ(m_inputNotesCalls.front().front().pitch, 60);
    EXPECT_EQ(m_inputNotesCalls.front().front().velocityOverride, 90);
    ASSERT_FALSE(m_restModeCalls.empty());
    EXPECT_EQ(m_restModeCalls.front(), false);
}

TEST_F(NotationMidiInputTests, ByDurationSecondKeyWhileFirstHeldIsAddedToInputNotes)
{
    //! GIVEN Note input by duration with preview notes
    setNoteInputMode(true, NoteEntryMethod::BY_DURATION);
    ON_CALL(*m_configuration, isPlayPreviewNotesInInputByDuration()).WillByDefault(Return(true));

    //! WHEN The first key is pressed and processed
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    ASSERT_TRUE(waitFor([this]() { return m_inputNotesCalls.size() >= 1; }));
    ASSERT_EQ(pitchesOf(m_inputNotesCalls.front()), std::vector<int>({ 60 }));

    //! WHEN A second key is pressed while the first is still held
    m_midiInput->onMidiEventReceived(midi10NoteOn(64, 90));

    //! THEN Both pitches are in the input notes as a chord
    ASSERT_TRUE(waitFor([this]() { return m_inputNotesCalls.size() >= 2; }));
    EXPECT_EQ(pitchesOf(m_inputNotesCalls.back()), std::vector<int>({ 60, 64 }));
}

TEST_F(NotationMidiInputTests, ByDurationNoteOffPlaysNoteOffWhenVelocityAndDurationIsUsed)
{
    //! GIVEN Note input by duration, preview and use MIDI velocity and duration on
    setNoteInputMode(true, NoteEntryMethod::BY_DURATION);
    ON_CALL(*m_configuration, isPlayPreviewNotesInInputByDuration()).WillByDefault(Return(true));
    ON_CALL(*m_configuration, useMidiVelocityAndDurationDuringNoteInput()).WillByDefault(Return(true));

    //! WHEN A key is pressed and then released
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    ASSERT_TRUE(waitFor([this]() { return !m_inputNotesCalls.empty(); }));

    m_midiInput->onMidiEventReceived(midi10NoteOff(60));

    //! THEN A note-off sound is played for pitch 60
    ASSERT_TRUE(waitFor([this]() {
        return std::any_of(m_playNotesCalls.begin(), m_playNotesCalls.end(), [](const PlayNotesCall& call) {
            return call.params.duration.has_value() && call.params.duration.value() == 0;
        });
    }));
    const PlayNotesCall& noteOff = *std::find_if(m_playNotesCalls.begin(), m_playNotesCalls.end(),
                                                 [](const PlayNotesCall& call) {
        return call.params.duration.has_value() && call.params.duration.value() == 0;
    });
    EXPECT_EQ(pitchesOf(noteOff.notes), std::vector<int>({ 60 }));
    EXPECT_FALSE(noteOff.params.flushSound);
}

TEST_F(NotationMidiInputTests, ByDurationNoteOffWithoutVelocityAndDurationOnlyReleasesHold)
{
    //! GIVEN Note input by duration, preview on, use MIDI velocity and duration off
    setNoteInputMode(true, NoteEntryMethod::BY_DURATION);
    ON_CALL(*m_configuration, isPlayPreviewNotesInInputByDuration()).WillByDefault(Return(true));
    ON_CALL(*m_configuration, useMidiVelocityAndDurationDuringNoteInput()).WillByDefault(Return(false));

    //! WHEN A key is pressed and processed
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    ASSERT_TRUE(waitFor([this]() { return m_inputNotesCalls.size() >= 1; }));
    ASSERT_EQ(m_playNotesCalls.size(), 1u);

    //! WHEN The key is released
    m_midiInput->onMidiEventReceived(midi10NoteOff(60));
    waitSomeTime();

    //! THEN No note-off sound is played
    EXPECT_EQ(m_playNotesCalls.size(), 1u);

    //! WHEN Another key is pressed
    m_midiInput->onMidiEventReceived(midi10NoteOn(64, 90));

    //! THEN It starts a fresh input note instead of joining the released one
    ASSERT_TRUE(waitFor([this]() { return m_inputNotesCalls.size() >= 2; }));
    EXPECT_EQ(pitchesOf(m_inputNotesCalls.back()), std::vector<int>({ 64 }));
    EXPECT_EQ(m_playNotesCalls.size(), 2u);
}

TEST_F(NotationMidiInputTests, PreviewNoteOffReleasesPreviewNoteAndPlaysNoteOff)
{
    //! GIVEN A preview note is playing
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 60 }));

    //! WHEN The key is released
    m_midiInput->onMidiEventReceived(midi10NoteOff(60));

    //! THEN A note-off is played for the same pitch
    ASSERT_TRUE(waitFor([this]() {
        return m_playElementsCalls.size() >= 2 && m_playElementsCalls.back().params.duration.has_value()
               && m_playElementsCalls.back().params.duration.value() == 0;
    }));
    EXPECT_EQ(m_playElementsCalls.back().pitches, std::vector<int>({ 60 }));
    EXPECT_FALSE(m_playElementsCalls.back().params.flushSound);
    EXPECT_TRUE(m_playElementsCalls.back().isMidi);
}

TEST_F(NotationMidiInputTests, PreviewNoteOnWithZeroVelocityPlaysNothing)
{
    //! GIVEN A score with a staff and no note input
    //! WHEN A note-on with zero velocity arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 0));

    //! THEN No preview note is created; only an empty release reaches playback
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.size(), 1u);
    EXPECT_EQ(m_playElementsCalls.front().elements.size(), 0u);
    ASSERT_TRUE(m_playElementsCalls.front().params.duration.has_value());
    EXPECT_EQ(m_playElementsCalls.front().params.duration.value(), 0);
}

TEST_F(NotationMidiInputTests, PreviewControlChangeAndPitchBendTriggerControllers)
{
    //! GIVEN A score with a staff and no note input
    //! WHEN A mod-wheel control change and a pitch bend arrive together
    m_midiInput->onMidiEventReceived(midi10ControlChange(1, 100));
    m_midiInput->onMidiEventReceived(midi10PitchBend(8192));

    //! THEN Both are forwarded to playback as controller changes
    ASSERT_TRUE(waitFor([this]() { return !m_triggerControllersCalls.empty(); }));
    ASSERT_EQ(m_triggerControllersCalls.size(), 1u);
    const muse::mpe::ControllerChangeEventList& list = std::get<0>(m_triggerControllersCalls.front());
    ASSERT_EQ(list.size(), 2u);
    EXPECT_EQ(list[0].type, muse::mpe::ControllerChangeEvent::Modulation);
    EXPECT_FLOAT_EQ(list[0].val, 100.f / 127.f);
    EXPECT_EQ(list[0].layerIdx, 0);
    EXPECT_EQ(list[1].type, muse::mpe::ControllerChangeEvent::PitchBend);
    EXPECT_FLOAT_EQ(list[1].val, 8192.f / 16383.f);
    EXPECT_EQ(std::get<1>(m_triggerControllersCalls.front()), 0);
    EXPECT_EQ(std::get<2>(m_triggerControllersCalls.front()), 0);
}

TEST_F(NotationMidiInputTests, ByDurationControlChangeTriggersControllerWhenPreviewIsOn)
{
    //! GIVEN Note input by duration with preview notes
    setNoteInputMode(true, NoteEntryMethod::BY_DURATION);
    ON_CALL(*m_configuration, isPlayPreviewNotesInInputByDuration()).WillByDefault(Return(true));

    //! WHEN A sustain-pedal control change arrives
    m_midiInput->onMidiEventReceived(midi10ControlChange(64, 127));

    //! THEN It is forwarded to playback as a sustain controller change
    ASSERT_TRUE(waitFor([this]() { return !m_triggerControllersCalls.empty(); }));
    const muse::mpe::ControllerChangeEventList& list = std::get<0>(m_triggerControllersCalls.front());
    ASSERT_EQ(list.size(), 1u);
    EXPECT_EQ(list.front().type, muse::mpe::ControllerChangeEvent::SustainPedalOnOff);
    EXPECT_FLOAT_EQ(list.front().val, 1.f);
    EXPECT_EQ(m_inputNotesCalls.size(), 0u);
}

TEST_F(NotationMidiInputTests, PreviewNoteUsesStaffOfCurrentChordRest)
{
    //! GIVEN A two-staff score with the input position on track 4 (staff 1) at its first chord-rest
    m_score.reset(compat::ScoreAccess::createMasterScore(nullptr));
    m_score->startCmd(TranslatableString::untranslatable("Insert piano part"));
    EditPart::insertPart(m_score->transactionManager()->currentOrDummyTransaction(), m_score.get(), searchTemplate(u"piano"), 0);
    m_score->endCmd();
    m_score->appendMeasures(m_score->transactionManager()->currentOrDummyTransaction(), 1);
    m_score->inputState().setTrack(4);
    m_score->inputState().setSegment(m_score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    ASSERT_NE(m_score->inputState().cr(), nullptr);

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(65, 90));

    //! THEN The preview note for pitch 65 is played on staff 1
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 65 }));
    EXPECT_EQ(m_playElementsCalls.front().staffIdxs, std::vector<int>({ 1 }));
}

TEST_F(NotationMidiInputTests, NoteInputByNoteNameEntersNoteIntoScore)
{
    //! GIVEN Note input by note name at the first chord-rest, velocity/duration option off
    setNoteInputMode(true, NoteEntryMethod::BY_NOTE_NAME);
    setScoreInputPosition();
    ON_CALL(*m_configuration, useMidiVelocityAndDurationDuringNoteInput()).WillByDefault(Return(false));

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(62, 90));

    //! THEN The note is entered into the score, playback is seeked to it and it is played
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 62 }));
    EXPECT_TRUE(m_playElementsCalls.front().params.flushSound);
    ASSERT_FALSE(m_seekElementCalls.empty());
    EXPECT_TRUE(m_seekElementCalls.front().first->isNote());
    EXPECT_EQ(toNote(m_seekElementCalls.front().first)->pitch(), 62);
    EXPECT_TRUE(m_seekElementCalls.front().second);

    Chord* chord = m_score->firstMeasure()->findChord(Fraction(0, 1), 0);
    ASSERT_NE(chord, nullptr);
    ASSERT_EQ(chord->notes().size(), 1u);
    EXPECT_EQ(chord->notes().front()->pitch(), 62);
}

TEST_F(NotationMidiInputTests, RealtimeAdvanceOutsideNoteInputDoesNothing)
{
    //! GIVEN No note input mode and the metronome disabled
    setNoteInputMode(false, NoteEntryMethod::REALTIME_MANUAL);
    ON_CALL(*m_configuration, isMetronomeEnabled()).WillByDefault(Return(false));

    //! WHEN A real-time advance is requested
    m_midiInput->onRealtimeAdvance();
    waitSomeTime();

    //! THEN No metronome beat is played and the metronome is not toggled on
    EXPECT_EQ(m_playMetronomeTicks.size(), 0u);
    EXPECT_EQ(m_dispatchRequests.size(), 0u);
}

TEST_F(NotationMidiInputTests, RealtimeNoteOffRemovesEnteredNoteFromChord)
{
    //! GIVEN A note entered in real-time auto mode at the first chord-rest
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    setScoreInputPosition();

    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 60 }));

    //! WHEN The input position is put back on that chord and the key is released
    m_score->inputState().setSegment(m_score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    m_midiInput->onMidiEventReceived(midi10NoteOff(60));
    waitSomeTime();

    //! THEN The entered note is removed from the chord
    Chord* chord = m_score->firstMeasure()->findChord(Fraction(0, 1), 0);
    EXPECT_TRUE(!chord || chord->notes().empty());
}

TEST_F(NotationMidiInputTests, RealtimeAutoAdvanceStartsRealtimeTimerThatPlaysMetronome)
{
    //! GIVEN Real-time auto note input is active
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);

    //! WHEN A real-time advance is requested
    m_midiInput->onRealtimeAdvance();

    //! THEN The realtime timer fires and plays a metronome beat
    ASSERT_TRUE(waitFor([this]() { return !m_playMetronomeTicks.empty(); }, 2000));
    EXPECT_EQ(m_playMetronomeTicks.front(), 0);
}

TEST_F(NotationMidiInputTests, RealtimeManualAdvanceEnablesAndDisablesMetronomeWhenDisabled)
{
    //! GIVEN Real-time manual note input is active and the metronome is disabled
    setNoteInputMode(true, NoteEntryMethod::REALTIME_MANUAL);
    ON_CALL(*m_configuration, isMetronomeEnabled()).WillByDefault(Return(false));

    //! WHEN A real-time advance is requested
    m_midiInput->onRealtimeAdvance();

    //! THEN The metronome is toggled on through the dispatcher
    ASSERT_TRUE(waitFor([this]() { return !m_dispatchRequests.empty(); }));
    EXPECT_EQ(m_dispatchRequests.front().command.toString(), "command://playback/toggle-metronome");

    //! WHEN The disable delay elapses
    ASSERT_TRUE(waitFor([this]() { return m_dispatchRequests.size() >= 2; }, 2000));

    //! THEN The metronome is toggled off
    EXPECT_EQ(m_dispatchRequests.back().command.toString(), "command://playback/toggle-metronome");
}

TEST_F(NotationMidiInputTests, NoteInputByNoteNameWithVelocityAndDurationResetsUserVelocity)
{
    //! GIVEN Note input by note name with use MIDI velocity and duration on
    setNoteInputMode(true, NoteEntryMethod::BY_NOTE_NAME);
    setScoreInputPosition();
    ON_CALL(*m_configuration, useMidiVelocityAndDurationDuringNoteInput()).WillByDefault(Return(true));

    //! WHEN A note-on with velocity 90 arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(62, 90));

    //! THEN It is played without flushing and the entered note keeps no user velocity
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 62 }));
    EXPECT_FALSE(m_playElementsCalls.front().params.flushSound);
    ASSERT_TRUE(m_playElementsCalls.front().params.duration.has_value());
    EXPECT_EQ(m_playElementsCalls.front().params.duration.value(), muse::mpe::INFINITE_DURATION);
    ASSERT_FALSE(m_seekElementCalls.empty());
    EXPECT_FALSE(m_seekElementCalls.front().second);
    EXPECT_EQ(toNote(m_seekElementCalls.front().first)->userVelocity(), 0);
}

TEST_F(NotationMidiInputTests, RealtimeAutoNoteOnStartsExtendTimerAndPlaysMetronome)
{
    //! GIVEN Real-time auto note input at a valid input position
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    setScoreInputPosition();

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));

    //! THEN A metronome beat is played for the entered note (at the next input position)
    ASSERT_TRUE(waitFor([this]() { return !m_playMetronomeTicks.empty(); }));
    EXPECT_EQ(m_playMetronomeTicks.front(), 480);

    //! WHEN The extend-note delay elapses, long before the realtime timer can fire
    ON_CALL(*m_configuration, delayBetweenNotesInRealTimeModeMilliseconds()).WillByDefault(Return(1000));
    ASSERT_TRUE(waitFor([this]() { return m_playMetronomeTicks.size() >= 2; }, 600));

    //! THEN Another metronome beat is played for the extended note
    EXPECT_EQ(m_playMetronomeTicks.back(), 480);
}

TEST_F(NotationMidiInputTests, ByDurationControlChangeWithoutPreviewDoesNotTriggerControllers)
{
    //! GIVEN Note input by duration without preview notes
    setNoteInputMode(true, NoteEntryMethod::BY_DURATION);
    ON_CALL(*m_configuration, isPlayPreviewNotesInInputByDuration()).WillByDefault(Return(false));

    //! WHEN A control change arrives
    m_midiInput->onMidiEventReceived(midi10ControlChange(1, 100));
    waitSomeTime();

    //! THEN No controller change reaches playback
    EXPECT_EQ(m_triggerControllersCalls.size(), 0u);

    //! WHEN A note-on arrives afterwards
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));

    //! THEN The input note is set but nothing is previewed or triggered
    ASSERT_TRUE(waitFor([this]() { return !m_inputNotesCalls.empty(); }));
    EXPECT_EQ(m_playNotesCalls.size(), 0u);
    EXPECT_EQ(m_triggerControllersCalls.size(), 0u);
}

TEST_F(NotationMidiInputTests, ByDurationPitchBendTriggersControllerWhenPreviewIsOn)
{
    //! GIVEN Note input by duration with preview notes
    setNoteInputMode(true, NoteEntryMethod::BY_DURATION);
    ON_CALL(*m_configuration, isPlayPreviewNotesInInputByDuration()).WillByDefault(Return(true));

    //! WHEN A pitch bend arrives
    m_midiInput->onMidiEventReceived(midi10PitchBend(8192));

    //! THEN It is forwarded to playback as a pitch-bend controller change
    ASSERT_TRUE(waitFor([this]() { return !m_triggerControllersCalls.empty(); }));
    ASSERT_EQ(std::get<0>(m_triggerControllersCalls.front()).size(), 1u);
    EXPECT_EQ(std::get<0>(m_triggerControllersCalls.front()).front().type, muse::mpe::ControllerChangeEvent::PitchBend);
    EXPECT_FLOAT_EQ(std::get<0>(m_triggerControllersCalls.front()).front().val, 8192.f / 16383.f);
    EXPECT_EQ(m_inputNotesCalls.size(), 0u);
}

TEST_F(NotationMidiInputTests, PreviewUnmappedControlChangeTriggersNoControllerEvents)
{
    //! GIVEN A score with a staff and no note input
    //! WHEN A control change with an unmapped index arrives
    m_midiInput->onMidiEventReceived(midi10ControlChange(7, 100));

    //! THEN Playback is triggered with an empty controller list
    ASSERT_TRUE(waitFor([this]() { return !m_triggerControllersCalls.empty(); }));
    EXPECT_EQ(std::get<0>(m_triggerControllersCalls.front()).size(), 0u);
}

TEST_F(NotationMidiInputTests, NoteInputByNoteNameNoteOffReleasesEnteredNote)
{
    //! GIVEN A note entered by note name with use MIDI velocity and duration on
    setNoteInputMode(true, NoteEntryMethod::BY_NOTE_NAME);
    setScoreInputPosition();
    ON_CALL(*m_configuration, useMidiVelocityAndDurationDuringNoteInput()).WillByDefault(Return(true));

    m_midiInput->onMidiEventReceived(midi10NoteOn(62, 90));
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 62 }));

    //! WHEN The key is released
    m_midiInput->onMidiEventReceived(midi10NoteOff(62));

    //! THEN A note-off is played for the entered note
    ASSERT_TRUE(waitFor([this]() {
        return m_playElementsCalls.size() >= 2 && m_playElementsCalls.back().params.duration.has_value()
               && m_playElementsCalls.back().params.duration.value() == 0;
    }));
    EXPECT_EQ(m_playElementsCalls.back().pitches, std::vector<int>({ 62 }));
}

TEST_F(NotationMidiInputTests, NoteInputWithEntryModeOffDoesNotEnterNote)
{
    //! GIVEN Note input by note name at a valid input position but not in entry mode
    setNoteInputMode(true, NoteEntryMethod::BY_NOTE_NAME);
    m_score->inputState().setTrack(0);
    m_score->inputState().setSegment(m_score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    m_score->inputState().setDuration(DurationType::V_QUARTER);
    m_score->inputState().setNoteEntryMode(false);

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    waitSomeTime();

    //! THEN Nothing is played
    EXPECT_EQ(m_playElementsCalls.size(), 0u);

    //! WHEN Entry mode is enabled at a valid input position and another note-on arrives
    setScoreInputPosition();
    m_midiInput->onMidiEventReceived(midi10NoteOn(62, 90));

    //! THEN The second note is entered, playback is seeked to it and it is played
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 62 }));
    ASSERT_EQ(m_seekElementCalls.size(), 1u);
    ASSERT_TRUE(m_seekElementCalls.front().first->isNote());
    EXPECT_EQ(toNote(m_seekElementCalls.front().first)->pitch(), 62);
}

TEST_F(NotationMidiInputTests, NoteInputWithoutInputSegmentDoesNotEnterNote)
{
    //! GIVEN Note input by note name in entry mode but with no input segment
    setNoteInputMode(true, NoteEntryMethod::BY_NOTE_NAME);
    m_score->inputState().setDuration(DurationType::V_QUARTER);
    m_score->inputState().setNoteEntryMode(true);

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    waitSomeTime();

    //! THEN Nothing is played
    EXPECT_EQ(m_playElementsCalls.size(), 0u);

    //! WHEN An input segment is set and another note-on arrives
    m_score->inputState().setTrack(0);
    m_score->inputState().setSegment(m_score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    m_midiInput->onMidiEventReceived(midi10NoteOn(62, 90));

    //! THEN The second note is entered, playback is seeked to it and it is played
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 62 }));
    ASSERT_EQ(m_seekElementCalls.size(), 1u);
    ASSERT_TRUE(m_seekElementCalls.front().first->isNote());
    EXPECT_EQ(toNote(m_seekElementCalls.front().first)->pitch(), 62);
}

TEST_F(NotationMidiInputTests, RealtimeManualAdvanceWithMetronomeEnabledDoesNotToggleIt)
{
    //! GIVEN Real-time manual note input is active and the metronome is enabled
    setNoteInputMode(true, NoteEntryMethod::REALTIME_MANUAL);

    //! WHEN A real-time advance is requested and the disable delay elapses
    m_midiInput->onRealtimeAdvance();
    ASSERT_TRUE(waitFor([this]() { return !m_playMetronomeTicks.empty(); }));
    waitSomeTime(600);

    //! THEN A beat is played but the metronome is never toggled
    EXPECT_EQ(m_playMetronomeTicks.size(), 1u);
    EXPECT_EQ(m_dispatchRequests.size(), 0u);
}

TEST_F(NotationMidiInputTests, RealtimeAdvanceInNonRealtimeMethodDoesNothing)
{
    //! GIVEN Note input by note name and the metronome disabled
    setNoteInputMode(true, NoteEntryMethod::BY_NOTE_NAME);
    ON_CALL(*m_configuration, isMetronomeEnabled()).WillByDefault(Return(false));

    //! WHEN A real-time advance is requested
    m_midiInput->onRealtimeAdvance();
    waitSomeTime();

    //! THEN No beat is played and the metronome is not toggled on
    EXPECT_EQ(m_playMetronomeTicks.size(), 0u);
    EXPECT_EQ(m_dispatchRequests.size(), 0u);

    //! WHEN The method is switched to real-time manual and an advance is requested
    setNoteInputMode(true, NoteEntryMethod::REALTIME_MANUAL);
    ON_CALL(*m_configuration, isMetronomeEnabled()).WillByDefault(Return(true));
    m_midiInput->onRealtimeAdvance();

    //! THEN A beat is played
    ASSERT_TRUE(waitFor([this]() { return !m_playMetronomeTicks.empty(); }));
    EXPECT_EQ(m_playMetronomeTicks.front(), 0);
}

TEST_F(NotationMidiInputTests, NotesReceivedEmitsPlayedPreviewNotes)
{
    //! GIVEN A subscriber of the notes-received channel
    std::vector<std::vector<const Note*> > received;
    m_midiInput->notesReceived().onReceive(this, [&received](const std::vector<const Note*>& notes) {
        received.push_back(notes);
    });

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));

    //! THEN The played preview note is emitted on the channel
    ASSERT_TRUE(waitFor([&received]() { return !received.empty(); }));
    ASSERT_EQ(received.front().size(), 1u);
    EXPECT_EQ(received.front().front()->pitch(), 60);
}

TEST_F(NotationMidiInputTests, Midi20ControlChangeIsConvertedToMidi10Value)
{
    //! GIVEN A score with a staff and no note input
    //! WHEN A MIDI 2.0 mod-wheel control change with a 32-bit value of 100/127 arrives
    midi::Event event(midi::Event::Opcode::ControlChange, midi::Event::MessageType::ChannelVoice20);
    event.setChannel(0);
    event.setIndex(1);
    event.setData(100u << 25);

    m_midiInput->onMidiEventReceived(event);

    //! THEN It is converted and forwarded with the 7-bit value 100, not the raw 32-bit value
    ASSERT_TRUE(waitFor([this]() { return !m_triggerControllersCalls.empty(); }));
    ASSERT_EQ(std::get<0>(m_triggerControllersCalls.front()).size(), 1u);
    EXPECT_EQ(std::get<0>(m_triggerControllersCalls.front()).front().type, muse::mpe::ControllerChangeEvent::Modulation);
    EXPECT_FLOAT_EQ(std::get<0>(m_triggerControllersCalls.front()).front().val, 100.f / 127.f);
}

TEST_F(NotationMidiInputTests, NoteOnBatchDoesNotTriggerControllers)
{
    //! GIVEN A score with a staff and no note input
    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));

    //! THEN The note is played and no controller change reaches playback
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    EXPECT_EQ(m_triggerControllersCalls.size(), 0u);
}

TEST_F(NotationMidiInputTests, ByDurationUsesInputStateStaffIndexForPreview)
{
    //! GIVEN Note input by duration on track 4 (staff index 1)
    setNoteInputMode(true, NoteEntryMethod::BY_DURATION);
    ON_CALL(*m_configuration, isPlayPreviewNotesInInputByDuration()).WillByDefault(Return(true));
    m_inputState.setTrack(4);

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));

    //! THEN The preview is played for staff index 1
    ASSERT_TRUE(waitFor([this]() { return !m_playNotesCalls.empty(); }));
    EXPECT_EQ(m_playNotesCalls.front().staffIdx, 1);
    EXPECT_EQ(pitchesOf(m_playNotesCalls.front().notes), std::vector<int>({ 60 }));
}

TEST_F(NotationMidiInputTests, ByDurationSecondNoteOffDoesNotClearInputNotes)
{
    //! GIVEN Note input by duration, preview and velocity/duration on
    setNoteInputMode(true, NoteEntryMethod::BY_DURATION);
    ON_CALL(*m_configuration, isPlayPreviewNotesInInputByDuration()).WillByDefault(Return(true));
    ON_CALL(*m_configuration, useMidiVelocityAndDurationDuringNoteInput()).WillByDefault(Return(true));

    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    ASSERT_TRUE(waitFor([this]() { return !m_inputNotesCalls.empty(); }));
    ASSERT_EQ(m_inputNotesCalls.size(), 1u);

    //! WHEN The key is released twice
    m_midiInput->onMidiEventReceived(midi10NoteOff(60));
    ASSERT_TRUE(waitFor([this]() {
        return std::any_of(m_playNotesCalls.begin(), m_playNotesCalls.end(), [](const PlayNotesCall& call) {
            return call.params.duration.has_value() && call.params.duration.value() == 0;
        });
    }));
    m_playNotesCalls.clear();
    m_midiInput->onMidiEventReceived(midi10NoteOff(60));
    ASSERT_TRUE(waitFor([this]() {
        return std::any_of(m_playNotesCalls.begin(), m_playNotesCalls.end(), [](const PlayNotesCall& call) {
            return call.params.duration.has_value() && call.params.duration.value() == 0;
        });
    }));

    //! THEN The second release still plays a note-off but does not clear the input notes
    ASSERT_EQ(m_inputState.notes().size(), 1u);
    EXPECT_EQ(m_inputState.notes().front().pitch, 60);
}

TEST_F(NotationMidiInputTests, NoteOffAfterNoteOnDoesNotJoinReleasedPitchIntoChord)
{
    //! GIVEN Note input by note name at the first chord-rest, velocity/duration off
    setNoteInputMode(true, NoteEntryMethod::BY_NOTE_NAME);
    setScoreInputPosition();
    ON_CALL(*m_configuration, useMidiVelocityAndDurationDuringNoteInput()).WillByDefault(Return(false));

    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.size(), 1u);

    //! WHEN The key is released and another key is pressed
    m_midiInput->onMidiEventReceived(midi10NoteOff(60));
    waitSomeTime();
    m_midiInput->onMidiEventReceived(midi10NoteOn(64, 90));

    //! THEN The second note is a new chord at the next position, not added to the first chord
    ASSERT_TRUE(waitFor([this]() { return m_playElementsCalls.size() >= 2; }));
    Chord* first = m_score->firstMeasure()->findChord(Fraction(0, 1), 0);
    ASSERT_NE(first, nullptr);
    ASSERT_EQ(first->notes().size(), 1u);
    EXPECT_EQ(first->notes().front()->pitch(), 60);
    Chord* second = m_score->firstMeasure()->findChord(Fraction(1, 4), 0);
    ASSERT_NE(second, nullptr);
    ASSERT_EQ(second->notes().size(), 1u);
    EXPECT_EQ(second->notes().front()->pitch(), 64);
}

TEST_F(NotationMidiInputTests, EnteringNoteShowsItInTheInteraction)
{
    //! GIVEN Note input by note name at the first chord-rest
    setNoteInputMode(true, NoteEntryMethod::BY_NOTE_NAME);
    setScoreInputPosition();

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(62, 90));

    //! THEN The chord at the new input position is shown to the user
    ASSERT_TRUE(waitFor([this]() { return !m_showItemCalls.empty(); }));
    ASSERT_NE(m_showItemCalls.front().first, nullptr);
    EXPECT_EQ(m_showItemCalls.front().first->tick(), Fraction(1, 4));
}

TEST_F(NotationMidiInputTests, EnteredNoteIsPlayedWithMidiVelocityBeforeVelocityReset)
{
    //! GIVEN Note input by note name with velocity/duration on
    setNoteInputMode(true, NoteEntryMethod::BY_NOTE_NAME);
    setScoreInputPosition();
    ON_CALL(*m_configuration, useMidiVelocityAndDurationDuringNoteInput()).WillByDefault(Return(true));

    //! WHEN A note-on with velocity 90 arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(62, 90));

    //! THEN Playback receives the note with user velocity 90 at play time
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.front().userVelocities.size(), 1u);
    EXPECT_EQ(m_playElementsCalls.front().userVelocities.front(), 90);
}

TEST_F(NotationMidiInputTests, NoteInputModeAlreadyOnDoesNotDispatchToggleNoteInput)
{
    //! GIVEN Note input by note name already on, option on and a note/rest selected
    setNoteInputMode(true, NoteEntryMethod::BY_NOTE_NAME);
    setScoreInputPosition();
    ON_CALL(*m_configuration, startNoteInputAtSelectedNoteRestWhenPressingMidiKey()).WillByDefault(Return(true));
    ON_CALL(*m_selection, elementsSelected(_)).WillByDefault(Return(true));

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(62, 90));

    //! THEN The note is entered and no toggle-note-input command is dispatched
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 62 }));
    EXPECT_EQ(m_dispatchRequests.size(), 0u);
}

TEST_F(NotationMidiInputTests, ControllerChangeUsesCurrentTrackStaffAndTick)
{
    //! GIVEN The input position is track 4 (staff 1) at tick 480
    m_score->inputState().setTrack(4);
    m_score->inputState().setSegment(m_score->tick2segment(Fraction(1, 4), false, SegmentType::ChordRest));

    //! WHEN A mod-wheel control change arrives
    m_midiInput->onMidiEventReceived(midi10ControlChange(1, 100));

    //! THEN Playback receives it on layer 4, staff 1, at tick 480
    ASSERT_TRUE(waitFor([this]() { return !m_triggerControllersCalls.empty(); }));
    ASSERT_EQ(std::get<0>(m_triggerControllersCalls.front()).size(), 1u);
    EXPECT_EQ(std::get<0>(m_triggerControllersCalls.front()).front().layerIdx, 4);
    EXPECT_EQ(std::get<1>(m_triggerControllersCalls.front()), 1);
    EXPECT_EQ(std::get<2>(m_triggerControllersCalls.front()), 480);
}

TEST_F(NotationMidiInputTests, NullScoreDiscardsQueuedEvents)
{
    //! GIVEN No score is open
    m_score.reset();

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    waitSomeTime();

    //! THEN Nothing is played for it
    EXPECT_EQ(m_playElementsCalls.size(), 0u);

    //! WHEN A score is opened and another note-on arrives
    m_score.reset(ScoreRW::readScore(TEST_SCORE_PATH));
    ASSERT_TRUE(m_score);
    m_midiInput->onMidiEventReceived(midi10NoteOn(67, 90));

    //! THEN Only the second note-on is played
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.size(), 1u);
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 67 }));
}

TEST_F(NotationMidiInputTests, RealtimeNoteOffWithoutCurrentChordRestDoesNothing)
{
    //! GIVEN Real-time auto note input on a segment with no chord-rest for track 4
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    m_score->inputState().setTrack(4);
    m_score->inputState().setSegment(m_score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    m_score->inputState().setDuration(DurationType::V_QUARTER);
    m_score->inputState().setNoteEntryMode(true);
    ASSERT_EQ(m_score->inputState().cr(), nullptr);

    //! WHEN A note-off arrives
    m_midiInput->onMidiEventReceived(midi10NoteOff(60));
    waitSomeTime();

    //! THEN Nothing is played
    EXPECT_EQ(m_playElementsCalls.size(), 0u);

    //! WHEN A note-on arrives at a valid input position
    setScoreInputPosition();
    m_midiInput->onMidiEventReceived(midi10NoteOn(62, 90));

    //! THEN The note is entered and played
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 62 }));
}

TEST_F(NotationMidiInputTests, RealtimeNoteOffOnRestDoesNotDeleteAnything)
{
    //! GIVEN Real-time auto note input positioned on the initial rest of the second measure
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    m_score->inputState().setTrack(0);
    m_score->inputState().setSegment(m_score->tick2segment(Fraction(1, 1), false, SegmentType::ChordRest));
    m_score->inputState().setDuration(DurationType::V_QUARTER);
    m_score->inputState().setNoteEntryMode(true);
    ASSERT_TRUE(m_score->inputState().cr());
    ASSERT_FALSE(m_score->inputState().cr()->isChord());

    //! WHEN A note-off arrives
    m_midiInput->onMidiEventReceived(midi10NoteOff(60));
    waitSomeTime();

    //! THEN Nothing is played and the rest is still there
    EXPECT_EQ(m_playElementsCalls.size(), 0u);
    EXPECT_TRUE(m_score->firstMeasure()->nextMeasure()->findChordRest(Fraction(1, 1), 0)->isRest());

    //! WHEN A note-on arrives at a valid input position
    setScoreInputPosition();
    m_midiInput->onMidiEventReceived(midi10NoteOn(62, 90));

    //! THEN The note is entered and played
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 62 }));
}

TEST_F(NotationMidiInputTests, RealtimeNoteOffForOtherPitchKeepsEnteredNote)
{
    //! GIVEN A note entered in real-time auto mode at the first chord-rest
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    setScoreInputPosition();
    ON_CALL(*m_configuration, useMidiVelocityAndDurationDuringNoteInput()).WillByDefault(Return(false));

    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));

    //! WHEN The input position is put back on that chord and another pitch is released
    m_score->inputState().setSegment(m_score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    m_midiInput->onMidiEventReceived(midi10NoteOff(64));
    waitSomeTime();

    //! THEN The entered note is still in the chord
    Chord* chord = m_score->firstMeasure()->findChord(Fraction(0, 1), 0);
    ASSERT_NE(chord, nullptr);
    ASSERT_EQ(chord->notes().size(), 1u);
    EXPECT_EQ(chord->notes().front()->pitch(), 60);
}

TEST_F(NotationMidiInputTests, SecondNoteOnWhileHeldToRestPositionEntersNothing)
{
    //! GIVEN A note entered by note name and still held
    setNoteInputMode(true, NoteEntryMethod::BY_NOTE_NAME);
    setScoreInputPosition();
    ON_CALL(*m_configuration, useMidiVelocityAndDurationDuringNoteInput()).WillByDefault(Return(false));

    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.size(), 1u);

    //! WHEN The input position is moved onto the rest of the second measure and another key is pressed
    m_score->inputState().setTrack(0);
    m_score->inputState().setSegment(m_score->tick2segment(Fraction(1, 1), false, SegmentType::ChordRest));
    m_midiInput->onMidiEventReceived(midi10NoteOn(64, 90));
    waitSomeTime();

    //! THEN No second note is played

    EXPECT_EQ(m_playElementsCalls.size(), 1u);

    //! WHEN The input position is restored and another key is pressed
    setScoreInputPosition();
    m_midiInput->onMidiEventReceived(midi10NoteOn(67, 90));

    //! THEN That note is played
    ASSERT_TRUE(waitFor([this]() { return m_playElementsCalls.size() >= 2; }));
    EXPECT_EQ(m_playElementsCalls.back().pitches, std::vector<int>({ 67 }));
}

TEST_F(NotationMidiInputTests, RealtimeAutoNoteOnEnablesMetronomeWhenDisabled)
{
    //! GIVEN Real-time auto note input and the metronome disabled
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    setScoreInputPosition();
    ON_CALL(*m_configuration, isMetronomeEnabled()).WillByDefault(Return(false));

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));

    //! THEN A metronome beat is played and the metronome is toggled on
    ASSERT_TRUE(waitFor([this]() { return !m_playMetronomeTicks.empty(); }));
    ASSERT_TRUE(waitFor([this]() { return !m_dispatchRequests.empty(); }));
    EXPECT_EQ(m_dispatchRequests.front().command.toString(), "command://playback/toggle-metronome");
}

TEST_F(NotationMidiInputTests, SecondRealtimeAdvanceStopsTimerAndDisablesMetronome)
{
    //! GIVEN Real-time auto note input and the metronome disabled
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    ON_CALL(*m_configuration, isMetronomeEnabled()).WillByDefault(Return(false));

    m_midiInput->onRealtimeAdvance();
    ASSERT_TRUE(waitFor([this]() { return !m_dispatchRequests.empty(); }));

    //! WHEN A second advance is requested while the realtime timer is active
    m_midiInput->onRealtimeAdvance();
    waitSomeTime(250);

    //! THEN The metronome is toggled off and no beat is played
    ASSERT_EQ(m_dispatchRequests.size(), 2u);
    EXPECT_EQ(m_dispatchRequests.back().command.toString(), "command://playback/toggle-metronome");
    EXPECT_EQ(m_playMetronomeTicks.size(), 0u);
}

TEST_F(NotationMidiInputTests, RealtimeAutoChordBatchPlaysExactlyOneMetronomeBeat)
{
    //! GIVEN Real-time auto note input at a valid input position
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    setScoreInputPosition();

    //! WHEN Two note-ons arrive together in one batch
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    m_midiInput->onMidiEventReceived(midi10NoteOn(64, 90));

    //! THEN Both pitches are played together and exactly one metronome beat is played for the batch
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.size(), 1u);
    EXPECT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 60, 64 }));
    ASSERT_EQ(m_playMetronomeTicks.size(), 1u);
    EXPECT_EQ(m_playMetronomeTicks.front(), 480);
}

TEST_F(NotationMidiInputTests, ExtendTimerRestartUsesNewDelay)
{
    //! GIVEN Real-time auto note input with a long extend delay
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    setScoreInputPosition();
    ON_CALL(*m_configuration, delayBetweenNotesInRealTimeModeMilliseconds()).WillByDefault(Return(1000));

    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.size(), 1u);

    //! WHEN The delay is shortened and a second key is pressed before the first extend fires
    ON_CALL(*m_configuration, delayBetweenNotesInRealTimeModeMilliseconds()).WillByDefault(Return(100));
    m_midiInput->onMidiEventReceived(midi10NoteOn(64, 90));
    ASSERT_TRUE(waitFor([this]() { return m_playElementsCalls.size() >= 2; }));
    const size_t beatsAfterBatches = m_playMetronomeTicks.size();

    //! THEN The restarted extend timer fires soon and plays another beat
    ASSERT_TRUE(waitFor([this, beatsAfterBatches]() { return m_playMetronomeTicks.size() > beatsAfterBatches; }, 600));
}

TEST_F(NotationMidiInputTests, RealtimeAdvanceTimerAdvancesInputPositionOnce)
{
    //! GIVEN Real-time manual note input at the first chord-rest
    setNoteInputMode(true, NoteEntryMethod::REALTIME_MANUAL);
    setScoreInputPosition();
    ON_CALL(*m_undoStack, transaction(_, _)).WillByDefault([this](const muse::TranslatableString& actionName,
                                                                  std::function<void(Transaction&)> func) {
        return m_score->transactionManager()->transaction(actionName, func);
    });

    //! WHEN A real-time advance is requested
    m_midiInput->onRealtimeAdvance();
    ASSERT_TRUE(waitFor([this]() { return !m_playMetronomeTicks.empty(); }));

    //! THEN The advance transaction moves the input position to the next chord-rest, and no further
    waitSomeTime(350);
    EXPECT_EQ(m_score->inputState().tick(), Fraction(1, 4));
}

TEST_F(NotationMidiInputTests, ExtendRunsRealtimeTimerThatPlaysFurtherBeats)
{
    //! GIVEN Real-time auto note input at a valid input position
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    setScoreInputPosition();

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));

    //! THEN Beats come from the immediate advance, the extend, and the running realtime timer
    ASSERT_TRUE(waitFor([this]() { return m_playMetronomeTicks.size() >= 3; }, 2000));
}

TEST_F(NotationMidiInputTests, RealtimeTimerCallbackOutsideNoteInputStopsTimerAndDisablesMetronome)
{
    //! GIVEN Real-time auto note input and the metronome disabled
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    ON_CALL(*m_configuration, isMetronomeEnabled()).WillByDefault(Return(false));

    m_midiInput->onRealtimeAdvance();
    ASSERT_TRUE(waitFor([this]() { return !m_dispatchRequests.empty(); }));
    ASSERT_EQ(m_dispatchRequests.size(), 1u);

    //! WHEN Note input is turned off before the realtime timer fires
    setNoteInputMode(false, NoteEntryMethod::REALTIME_AUTO);
    waitSomeTime(300);

    //! THEN The timer callback plays no beat and toggles the metronome off
    EXPECT_EQ(m_playMetronomeTicks.size(), 0u);
    ASSERT_EQ(m_dispatchRequests.size(), 2u);
    EXPECT_EQ(m_dispatchRequests.back().command.toString(), "command://playback/toggle-metronome");

    //! WHEN Note input is turned back on and an advance is requested
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    m_midiInput->onRealtimeAdvance();

    //! THEN A beat is played, proving the old timer had been stopped
    ASSERT_TRUE(waitFor([this]() { return !m_playMetronomeTicks.empty(); }, 2000));
}

TEST_F(NotationMidiInputTests, ProcessTimerIsNotRestartedBySecondEventInBatch)
{
    //! GIVEN A score with a staff and no note input
    //! WHEN Note-ons keep arriving every 10 ms for about 200 ms
    const bool playedDuringStream = sendNoteOnStream(20, 10);

    //! THEN A batch is played while the stream is still running, not only after it stops
    EXPECT_TRUE(playedDuringStream);
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    EXPECT_FALSE(m_playElementsCalls.front().pitches.empty());
}

TEST_F(NotationMidiInputTests, EnteredNoteReportsCommitErrorThroughShowError)
{
    //! GIVEN Note input by note name at the first chord-rest, committing the change fails
    setNoteInputMode(true, NoteEntryMethod::BY_NOTE_NAME);
    setScoreInputPosition();
    ON_CALL(*m_undoStack, commitChanges()).WillByDefault(
        Return(muse::Ret(int(muse::Ret::Code::UnknownError), "Enter note failed")));

    //! WHEN A note-on arrives
    m_midiInput->onMidiEventReceived(midi10NoteOn(62, 90));

    //! THEN The note is entered and the commit error is shown to the user
    ASSERT_TRUE(waitFor([this]() { return !m_playElementsCalls.empty(); }));
    ASSERT_EQ(m_playElementsCalls.front().pitches, std::vector<int>({ 62 }));
    ASSERT_EQ(m_showErrorCalls.size(), 1u);
    EXPECT_EQ(m_showErrorCalls.front().code(), int(muse::Ret::Code::UnknownError));
}

TEST_F(NotationMidiInputTests, ExtendDoesNotAdvanceWhenRealtimeTimerIsActive)
{
    //! GIVEN Real-time auto note input at a valid input position
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    setScoreInputPosition();

    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    ASSERT_TRUE(waitFor([this]() { return !m_playMetronomeTicks.empty(); }));
    ASSERT_EQ(m_playMetronomeTicks.size(), 1u);

    //! WHEN The realtime timer is started with a long delay before the extend timer fires
    ON_CALL(*m_configuration, delayBetweenNotesInRealTimeModeMilliseconds()).WillByDefault(Return(1000));
    m_midiInput->onRealtimeAdvance();

    //! THEN The extend timer firing while the realtime timer is active plays no extra beat
    waitSomeTime(300);
    EXPECT_EQ(m_playMetronomeTicks.size(), 1u);

    //! WHEN The realtime timer eventually fires
    ASSERT_TRUE(waitFor([this]() { return m_playMetronomeTicks.size() >= 2; }, 2000));

    //! THEN A beat is played by the realtime timer
    EXPECT_EQ(m_playMetronomeTicks.size(), 2u);
}

TEST_F(NotationMidiInputTests, ExtendWithNoHeldPitchesPlaysNoBeat)
{
    //! GIVEN Real-time auto note input at a valid input position
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    setScoreInputPosition();

    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    ASSERT_TRUE(waitFor([this]() { return m_playMetronomeTicks.size() >= 2; }));

    //! WHEN The key is released while the realtime timer is running
    m_midiInput->onMidiEventReceived(midi10NoteOff(60));
    waitSomeTime(60);
    const size_t beatsAfterRelease = m_playMetronomeTicks.size();

    //! THEN The realtime timer stops instead of playing a beat for a pitch that is no longer held
    waitSomeTime(250);
    EXPECT_EQ(m_playMetronomeTicks.size(), beatsAfterRelease);

    //! WHEN Another key is pressed at a valid input position
    setScoreInputPosition();
    m_midiInput->onMidiEventReceived(midi10NoteOn(64, 90));

    //! THEN A beat is played for the new note
    ASSERT_TRUE(waitFor([this, beatsAfterRelease]() { return m_playMetronomeTicks.size() > beatsAfterRelease; }));
}

TEST_F(NotationMidiInputTests, NoteOnDoesNotAdvanceWhileRealtimeTimerIsActive)
{
    //! GIVEN Real-time auto note input at a valid input position with a long realtime delay
    setNoteInputMode(true, NoteEntryMethod::REALTIME_AUTO);
    setScoreInputPosition();
    ON_CALL(*m_configuration, delayBetweenNotesInRealTimeModeMilliseconds()).WillByDefault(Return(1000));

    //! WHEN The realtime timer is started and a note-on arrives
    m_midiInput->onRealtimeAdvance();
    m_midiInput->onMidiEventReceived(midi10NoteOn(60, 90));
    waitSomeTime(300);

    //! THEN No metronome beat is played immediately for the note-on
    EXPECT_EQ(m_playMetronomeTicks.size(), 0u);

    //! WHEN The realtime timer eventually fires
    ASSERT_TRUE(waitFor([this]() { return !m_playMetronomeTicks.empty(); }, 2000));

    //! THEN A beat is played by the realtime timer
    EXPECT_EQ(m_playMetronomeTicks.size(), 1u);
}
