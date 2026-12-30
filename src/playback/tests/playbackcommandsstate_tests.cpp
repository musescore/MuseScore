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
#include <gmock/gmock.h>

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "modularity/ioc.h"

#include "internal/playbackcommandsregister.h"
#include "internal/playbackcommandsstate.h"
#include "playbackcommands.h"
#include "playbackret.h"

#include "rcommand/tests/mocks/commandsregistermock.h"

#include "mocks/playbackcommandscontrollermock.h"

using ::testing::NiceMock;
using ::testing::Return;

using namespace muse;
using namespace muse::rcommand;

static const std::string TEST_MODULE("playback_commands_state_utests");
static const muse::modularity::IoCID TEST_CONTEXT_ID = 2;

namespace mu::playback {
template<typename T>
struct ControllerValue {
    T value;
    async::Notification changed;

    void set(const T& newValue)
    {
        value = newValue;
        changed.notify();
    }
};

class PlaybackCommandsStateTests : public ::testing::Test, public async::Asyncable
{
protected:
    void SetUp() override
    {
        m_commandsRegister = std::make_shared<NiceMock<CommandsRegisterMock> >();
        m_moduleRegister = std::make_shared<PlaybackCommandsRegister>();
        m_controller = std::make_shared<NiceMock<PlaybackCommandsControllerMock> >();

        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        modularity::globalIoc()->registerExport<ICommandsRegister>(TEST_MODULE, m_commandsRegister);
        modularity::ioc(m_iocCtx)->registerExport<IPlaybackCommandsController>(TEST_MODULE, m_controller);

        ON_CALL(*m_commandsRegister, moduleRegister("playback")).WillByDefault(Return(m_moduleRegister));

        ON_CALL(*m_controller, isPlayAllowed()).WillByDefault([this]() { return m_isPlayAllowed.value; });
        ON_CALL(*m_controller, isPlayAllowedChanged()).WillByDefault(Return(m_isPlayAllowed.changed));
        ON_CALL(*m_controller, isPlaySelectionAllowed()).WillByDefault([this]() { return m_isPlaySelectionAllowed.value; });
        ON_CALL(*m_controller, isPlaySelectionAllowedChanged()).WillByDefault(Return(m_isPlaySelectionAllowed.changed));
        ON_CALL(*m_controller, isPlaying()).WillByDefault([this]() { return m_isPlaying.value; });
        ON_CALL(*m_controller, isPlayingChanged()).WillByDefault(Return(m_isPlaying.changed));
        ON_CALL(*m_controller, isLoopEnabled()).WillByDefault([this]() { return m_isLoopEnabled.value; });
        ON_CALL(*m_controller, loopEnabledChanged()).WillByDefault(Return(m_isLoopEnabled.changed));
        ON_CALL(*m_controller, isMetronomeEnabled()).WillByDefault([this]() { return m_isMetronomeEnabled.value; });
        ON_CALL(*m_controller, isMetronomeEnabledChanged()).WillByDefault(Return(m_isMetronomeEnabled.changed));
        ON_CALL(*m_controller, isMidiInputEnabled()).WillByDefault([this]() { return m_isMidiInputEnabled.value; });
        ON_CALL(*m_controller, isMidiInputEnabledChanged()).WillByDefault(Return(m_isMidiInputEnabled.changed));
        ON_CALL(*m_controller, midiUseWrittenPitch()).WillByDefault([this]() { return m_midiUseWrittenPitch.value; });
        ON_CALL(*m_controller, midiUseWrittenPitchChanged()).WillByDefault(Return(m_midiUseWrittenPitch.changed));
        ON_CALL(*m_controller, isPlayRepeatsEnabled()).WillByDefault([this]() { return m_isPlayRepeatsEnabled.value; });
        ON_CALL(*m_controller, isPlayRepeatsChanged()).WillByDefault(Return(m_isPlayRepeatsEnabled.changed));
        ON_CALL(*m_controller, isPlayChordSymbolsEnabled()).WillByDefault([this]() { return m_isPlayChordSymbolsEnabled.value; });
        ON_CALL(*m_controller, isPlayChordSymbolsChanged()).WillByDefault(Return(m_isPlayChordSymbolsEnabled.changed));
        ON_CALL(*m_controller, playNotesWhenEditing()).WillByDefault([this]() { return m_playNotesWhenEditing.value; });
        ON_CALL(*m_controller, playNotesWhenEditingChanged()).WillByDefault(Return(m_playNotesWhenEditing.changed));
        ON_CALL(*m_controller, isAutomaticallyPanEnabled()).WillByDefault([this]() { return m_isAutomaticallyPanEnabled.value; });
        ON_CALL(*m_controller, isAutomaticallyPanEnabledChanged()).WillByDefault(Return(m_isAutomaticallyPanEnabled.changed));
        ON_CALL(*m_controller, isCountInEnabled()).WillByDefault([this]() { return m_isCountInEnabled.value; });
        ON_CALL(*m_controller, isCountInEnabledChanged()).WillByDefault(Return(m_isCountInEnabled.changed));
        ON_CALL(*m_controller, hasOnlineSounds()).WillByDefault([this]() { return m_hasOnlineSounds.value; });
        ON_CALL(*m_controller, onlineSoundsChanged()).WillByDefault(Return(m_hasOnlineSounds.changed));

        m_state = std::make_unique<PlaybackCommandsState>(m_iocCtx);
        m_state->commandStateChanged().onReceive(this, [this](const Command& command, const CommandState& state) {
            m_changes.emplace_back(command, state);
        });
    }

    void TearDown() override
    {
        m_state = nullptr;

        modularity::globalIoc()->unregister<ICommandsRegister>(TEST_MODULE);
        modularity::removeIoC(m_iocCtx);
    }

    void initState()
    {
        m_state->init();
        m_changes.clear();
    }

    std::vector<std::pair<Command, ControllerValue<bool>*> > checkableCommands()
    {
        return {
            { PlayCommand::id, &m_isPlaying },
            { ToggleLoopCommand::id, &m_isLoopEnabled },
            { ToggleMetronomeCommand::id, &m_isMetronomeEnabled },
            { ToggleMidiCommand::id, &m_isMidiInputEnabled },
            { MidiInputWrittenPitchCommand::id, &m_midiUseWrittenPitch },
            { ToggleRepeatsCommand::id, &m_isPlayRepeatsEnabled },
            { ToggleChordSymbolsCommand::id, &m_isPlayChordSymbolsEnabled },
            { ToggleHearPlaybackWhenEditingCommand::id, &m_playNotesWhenEditing },
            { TogglePanCommand::id, &m_isAutomaticallyPanEnabled },
            { ToggleCountInCommand::id, &m_isCountInEnabled },
            { ClearOnlineSoundsCacheCommand::id, &m_hasOnlineSounds },
        };
    }

    std::map<Command, CommandState> changesByCommand() const
    {
        return std::map<Command, CommandState>(m_changes.begin(), m_changes.end());
    }

    modularity::ContextPtr m_iocCtx;
    std::shared_ptr<CommandsRegisterMock> m_commandsRegister;
    IModuleCommandsRegisterPtr m_moduleRegister;
    std::shared_ptr<PlaybackCommandsControllerMock> m_controller;
    std::unique_ptr<PlaybackCommandsState> m_state;

    std::vector<std::pair<Command, CommandState> > m_changes;

    ControllerValue<Ret> m_isPlayAllowed { Ret(SuccessCode), {} };
    ControllerValue<Ret> m_isPlaySelectionAllowed { Ret(SuccessCode), {} };
    ControllerValue<bool> m_isPlaying { false, {} };
    ControllerValue<bool> m_isLoopEnabled { false, {} };
    ControllerValue<bool> m_isMetronomeEnabled { false, {} };
    ControllerValue<bool> m_isMidiInputEnabled { false, {} };
    ControllerValue<bool> m_midiUseWrittenPitch { false, {} };
    ControllerValue<bool> m_isPlayRepeatsEnabled { false, {} };
    ControllerValue<bool> m_isPlayChordSymbolsEnabled { false, {} };
    ControllerValue<bool> m_playNotesWhenEditing { false, {} };
    ControllerValue<bool> m_isAutomaticallyPanEnabled { false, {} };
    ControllerValue<bool> m_isCountInEnabled { false, {} };
    ControllerValue<bool> m_hasOnlineSounds { false, {} };
};

TEST_F(PlaybackCommandsStateTests, ModuleNameIsPlayback)
{
    EXPECT_EQ(m_state->moduleName(), "playback");
}

TEST_F(PlaybackCommandsStateTests, InitReportsStateOfEveryCommand)
{
    // [WHEN] The commands state is inited
    m_state->init();

    // [THEN] The state of every registered command is reported
    const auto changes = changesByCommand();
    ASSERT_EQ(changes.size(), m_moduleRegister->commandList().size());
    for (const Command& command : m_moduleRegister->commandList()) {
        ASSERT_TRUE(changes.count(command));
        EXPECT_TRUE(changes.at(command).enabled());
    }
}

TEST_F(PlaybackCommandsStateTests, AllCommandsAreDisabledWhenPlayIsNotAllowed)
{
    // [GIVEN] Playback is not allowed and a toggle is on
    m_isPlayAllowed.value = Ret(NotProjectOpenedCode, "Project is not opened");
    m_isLoopEnabled.value = true;

    // [WHEN] The state of every command is requested
    for (const Command& command : m_moduleRegister->commandList()) {
        const CommandState state = m_state->commandState(command);

        // [THEN] The command is disabled with the reason from the controller
        EXPECT_FALSE(state.enabled());
        EXPECT_EQ(state.ret.code(), NotProjectOpenedCode);
        EXPECT_FALSE(state.checked);
    }
}

TEST_F(PlaybackCommandsStateTests, PlaySelectionFollowsSelectionAllowance)
{
    // [GIVEN] Nothing is selected
    m_isPlaySelectionAllowed.value = Ret(NoSelectionCode, "Nothing is selected");

    // [WHEN] The state of the play selection command is requested
    CommandState state = m_state->commandState(PlaySelectionCommand::id);

    // [THEN] The command is disabled with the reason from the controller
    EXPECT_FALSE(state.enabled());
    EXPECT_EQ(state.ret.code(), NoSelectionCode);
    EXPECT_FALSE(state.checked);

    // [THEN] Other commands stay enabled
    EXPECT_TRUE(m_state->commandState(PlayCommand::id).enabled());

    // [WHEN] Selection playback becomes allowed
    m_isPlaySelectionAllowed.value = Ret(SuccessCode);
    state = m_state->commandState(PlaySelectionCommand::id);

    // [THEN] The command is enabled
    EXPECT_TRUE(state.enabled());
    EXPECT_FALSE(state.checked);
}

TEST_F(PlaybackCommandsStateTests, CheckableCommandsReflectControllerValues)
{
    for (const auto& [command, value] : checkableCommands()) {
        // [GIVEN] The controller value is off
        value->value = false;

        // [THEN] The command is enabled and unchecked
        CommandState state = m_state->commandState(command);
        EXPECT_TRUE(state.enabled());
        EXPECT_FALSE(state.checked);

        // [WHEN] The controller value is turned on
        value->value = true;
        state = m_state->commandState(command);

        // [THEN] The command is enabled and checked
        EXPECT_TRUE(state.enabled());
        EXPECT_TRUE(state.checked);

        value->value = false;
    }
}

TEST_F(PlaybackCommandsStateTests, SoundingPitchIsInverseOfWrittenPitch)
{
    // [GIVEN] MIDI input uses sounding pitch
    m_midiUseWrittenPitch.value = false;

    // [THEN] The sounding pitch command is checked
    EXPECT_TRUE(m_state->commandState(MidiInputSoundingPitchCommand::id).checked);

    // [WHEN] MIDI input switches to written pitch
    m_midiUseWrittenPitch.value = true;

    // [THEN] The sounding pitch command is unchecked
    EXPECT_FALSE(m_state->commandState(MidiInputSoundingPitchCommand::id).checked);
}

TEST_F(PlaybackCommandsStateTests, OtherCommandsAreEnabledAndUnchecked)
{
    // [GIVEN] Playback is allowed
    for (const Command& command : { StopCommand::id, PauseCommand::id, RewindCommand::id, TogglePlayCommand::id }) {
        // [WHEN] The state of a command without a dedicated rule is requested
        const CommandState state = m_state->commandState(command);

        // [THEN] The command is enabled and unchecked
        EXPECT_TRUE(state.enabled());
        EXPECT_FALSE(state.checked);
    }
}

TEST_F(PlaybackCommandsStateTests, PlayAllowanceChangeUpdatesEveryCommand)
{
    // [GIVEN] The commands state is inited with playback allowed
    initState();

    // [WHEN] Playback becomes disallowed
    m_isPlayAllowed.set(Ret(ProjectIsEmptyCode, "Project is empty"));

    // [THEN] Every command is reported as disabled
    auto changes = changesByCommand();
    ASSERT_EQ(changes.size(), m_moduleRegister->commandList().size());
    for (const auto& [command, state] : changes) {
        EXPECT_FALSE(state.enabled());
        EXPECT_EQ(state.ret.code(), ProjectIsEmptyCode);
    }

    // [WHEN] Playback becomes allowed again
    m_changes.clear();
    m_isPlayAllowed.set(Ret(SuccessCode));

    // [THEN] Every command is reported as enabled
    changes = changesByCommand();
    ASSERT_EQ(changes.size(), m_moduleRegister->commandList().size());
    for (const auto& [command, state] : changes) {
        EXPECT_TRUE(state.enabled());
    }
}

TEST_F(PlaybackCommandsStateTests, SelectionAllowanceChangeUpdatesPlaySelection)
{
    // [GIVEN] The commands state is inited
    initState();

    // [WHEN] Selection playback becomes disallowed
    m_isPlaySelectionAllowed.set(Ret(EditingElementCode, "Finish editing the element first"));

    // [THEN] Only the play selection command is updated
    ASSERT_EQ(m_changes.size(), 1u);
    EXPECT_EQ(m_changes.front().first, PlaySelectionCommand::id);
    EXPECT_FALSE(m_changes.front().second.enabled());
    EXPECT_EQ(m_changes.front().second.ret.code(), EditingElementCode);
}

TEST_F(PlaybackCommandsStateTests, ControllerChangesUpdateCheckableCommands)
{
    // [GIVEN] The commands state is inited
    initState();

    for (const auto& [command, value] : checkableCommands()) {
        m_changes.clear();

        // [WHEN] The controller value changes
        value->set(true);

        // [THEN] The matching command is reported as checked
        const auto changes = changesByCommand();
        ASSERT_TRUE(changes.count(command));
        EXPECT_TRUE(changes.at(command).enabled());
        EXPECT_TRUE(changes.at(command).checked);

        if (command != MidiInputWrittenPitchCommand::id) {
            EXPECT_EQ(changes.size(), 1u);
        }
    }
}

TEST_F(PlaybackCommandsStateTests, MidiPitchChangeUpdatesBothPitchCommands)
{
    // [GIVEN] The commands state is inited with sounding pitch
    initState();

    // [WHEN] MIDI input switches to written pitch
    m_midiUseWrittenPitch.set(true);

    // [THEN] Both pitch commands are updated
    const auto changes = changesByCommand();
    ASSERT_EQ(changes.size(), 2u);
    ASSERT_TRUE(changes.count(MidiInputWrittenPitchCommand::id));
    ASSERT_TRUE(changes.count(MidiInputSoundingPitchCommand::id));
    EXPECT_TRUE(changes.at(MidiInputWrittenPitchCommand::id).checked);
    EXPECT_FALSE(changes.at(MidiInputSoundingPitchCommand::id).checked);
}

TEST_F(PlaybackCommandsStateTests, UnchangedStateIsNotReported)
{
    // [GIVEN] The commands state is inited
    initState();

    // [WHEN] Notifications arrive without any value change
    m_isPlayAllowed.changed.notify();
    m_isPlaySelectionAllowed.changed.notify();
    for (const auto& [command, value] : checkableCommands()) {
        value->changed.notify();
    }

    // [THEN] No state changes are reported
    EXPECT_TRUE(m_changes.empty());
}

TEST_F(PlaybackCommandsStateTests, DeinitStopsReportingChanges)
{
    // [GIVEN] The commands state is inited and then deinited
    initState();
    m_state->deinit();

    // [WHEN] The controller values change
    m_isPlaySelectionAllowed.set(Ret(NoSelectionCode, "Nothing is selected"));
    for (const auto& [command, value] : checkableCommands()) {
        value->set(true);
    }
    m_isPlayAllowed.set(Ret(NotProjectOpenedCode, "Project is not opened"));

    // [THEN] No state changes are reported
    EXPECT_TRUE(m_changes.empty());
}
}
