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

#pragma once

#include <gmock/gmock.h>

#include "notation/inotationcommandscontroller.h"

namespace mu::notation {
class NotationCommandsControllerMock : public INotationCommandsController
{
public:
    MOCK_METHOD(void, setSceneController, (std::shared_ptr<INotationSceneController>), (override));
    MOCK_METHOD(std::shared_ptr<INotationSceneController>, sceneController, (), (const, override));
    MOCK_METHOD(bool, hasNotation, (), (const, override));
    MOCK_METHOD(muse::async::Channel<bool>, hasNotationChanged, (), (const, override));
    MOCK_METHOD(bool, hasSelection, (), (const, override));
    MOCK_METHOD(bool, isSingleSelection, (), (const, override));
    MOCK_METHOD(bool, isRangeSelection, (), (const, override));
    MOCK_METHOD(muse::async::Notification, selectionChanged, (), (const, override));
    MOCK_METHOD(bool, selectionHasTie, (), (const, override));
    MOCK_METHOD(bool, selectionHasLaissezVib, (), (const, override));
    MOCK_METHOD(bool, selectionHasSlur, (), (const, override));
    MOCK_METHOD(bool, selectionIsOnSharedStave, (), (const, override));
    MOCK_METHOD(bool, canUndo, (), (const, override));
    MOCK_METHOD(bool, canRedo, (), (const, override));
    MOCK_METHOD(muse::async::Notification, stackChanged, (), (const, override));
    MOCK_METHOD(bool, isTextEditing, (), (const, override));
    MOCK_METHOD(bool, isLyricsEditing, (), (const, override));
    MOCK_METHOD(muse::async::Channel<bool>, textEditingChanged, (), (const, override));
    MOCK_METHOD(bool, isNoteInputAllowed, (), (const, override));
    MOCK_METHOD(muse::async::Channel<bool>, isNoteInputAllowedChanged, (), (const, override));
    MOCK_METHOD(muse::async::Notification, noteInputStateChanged, (), (const, override));
    MOCK_METHOD(bool, isNoteInputMode, (), (const, override));
    MOCK_METHOD(NoteInputMethod, noteInputMethod, (), (const, override));
    MOCK_METHOD(engraving::DurationType, currentDurationType, (), (const, override));
    MOCK_METHOD(int, currentDotCount, (), (const, override));
    MOCK_METHOD(bool, tupletPending, (), (const, override));
    MOCK_METHOD(bool, currentIsRest, (), (const, override));
    MOCK_METHOD(engraving::AccidentalType, currentAccidentalType, (), (const, override));
    MOCK_METHOD(std::set<engraving::SymId>, currentArticulations, (), (const, override));
    MOCK_METHOD(engraving::voice_idx_t, currentVoice, (), (const, override));
    MOCK_METHOD(bool, isNoteInputActionAllowed, (), (const, override));
    MOCK_METHOD(bool, isNoteOrRestSelected, (), (const, override));
    MOCK_METHOD(bool, isHairpinSelected, (), (const, override));
    MOCK_METHOD(bool, isSystemSelected, (), (const, override));
    MOCK_METHOD(bool, isMeasureSelected, (), (const, override));
    MOCK_METHOD(bool, hasMeasureBasesInSelection, (), (const, override));
    MOCK_METHOD(bool, isVBoxBaseSelected, (), (const, override));
    MOCK_METHOD(bool, isMakeIntoSystemAvailable, (), (const, override));
    MOCK_METHOD(bool, isMoveSelectionAvailable, (MoveSelectionType), (const, override));
    MOCK_METHOD(bool, isToggleLayoutBreakAvailable, (), (const, override));
    MOCK_METHOD(ViewMode, viewMode, (), (const, override));
    MOCK_METHOD(muse::async::Notification, viewModeChanged, (), (const, override));
    MOCK_METHOD(ScoreConfig, scoreConfig, (), (const, override));
    MOCK_METHOD(muse::async::Channel<ScoreConfigType>, scoreConfigChanged, (), (const, override));
    MOCK_METHOD(INotationStylePtr, notationStyle, (), (const, override));
    MOCK_METHOD(muse::async::Notification, notationStyleChanged, (), (const, override));
    MOCK_METHOD(bool, isTablatureStaff, (), (const, override));
    MOCK_METHOD(bool, isAutomationModeEnabled, (), (const, override));
    MOCK_METHOD(muse::async::Notification, automationModeEnabledChanged, (), (const, override));
    MOCK_METHOD(bool, isDebuggingCommandEnabled, (const muse::rcommand::Command&), (const, override));
    MOCK_METHOD(muse::async::Notification, debuggingOptionsChanged, (), (const, override));
};
}
