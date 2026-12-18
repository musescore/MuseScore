/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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

#include "notation/inotationconfiguration.h"

namespace mu::notation {
class NotationConfigurationMock : public INotationConfiguration
{
public:

    MOCK_METHOD(bool, enableJianpu, (), (const, override));

    MOCK_METHOD(bool, useNoteInputCursorInInputByDuration, (), (const, override));
    MOCK_METHOD(void, setUseNoteInputCursorInInputByDuration, (bool), (override));
    MOCK_METHOD(muse::async::Notification, useNoteInputCursorInInputByDurationChanged, (), (const, override));

    MOCK_METHOD(int, selectionProximity, (), (const, override));
    MOCK_METHOD(void, setSelectionProximity, (int), (override));
    MOCK_METHOD(muse::async::Channel<int>, selectionProximityChanged, (), (const, override));

    MOCK_METHOD(ZoomType, defaultZoomType, (), (const, override));
    MOCK_METHOD(void, setDefaultZoomType, (ZoomType), (override));

    MOCK_METHOD(int, defaultZoom, (), (const, override));
    MOCK_METHOD(void, setDefaultZoom, (int), (override));
    MOCK_METHOD(muse::async::Notification, defaultZoomChanged, (), (const, override));

    MOCK_METHOD(std::vector<int>, possibleZoomPercentageList, (), (const, override));

    MOCK_METHOD(AutomationLane, currentAutomationLane, (), (const, override));
    MOCK_METHOD(void, setCurrentAutomationLane, (AutomationLane), (override));
    MOCK_METHOD(muse::async::Notification, currentAutomationLaneChanged, (), (const, override));

    MOCK_METHOD(int, mouseZoomPrecision, (), (const, override));
    MOCK_METHOD(void, setMouseZoomPrecision, (int), (override));
    MOCK_METHOD(muse::async::Notification, mouseZoomPrecisionChanged, (), (const, override));

    MOCK_METHOD(muse::io::path_t, userStylesPath, (), (const, override));
    MOCK_METHOD(void, setUserStylesPath, (const muse::io::path_t&), (override));
    MOCK_METHOD(muse::async::Channel<muse::io::path_t>, userStylesPathChanged, (), (const, override));

    MOCK_METHOD(muse::io::path_t, defaultStyleFilePath, (), (const, override));
    MOCK_METHOD(void, setDefaultStyleFilePath, (const muse::io::path_t&), (override));
    MOCK_METHOD(muse::async::Channel<muse::io::path_t>, defaultStyleFilePathChanged, (), (const, override));

    MOCK_METHOD(muse::io::path_t, partStyleFilePath, (), (const, override));
    MOCK_METHOD(void, setPartStyleFilePath, (const muse::io::path_t&), (override));
    MOCK_METHOD(muse::async::Channel<muse::io::path_t>, partStyleFilePathChanged, (), (const, override));

    MOCK_METHOD(NoteInputMethod, defaultNoteInputMethod, (), (const, override));
    MOCK_METHOD(void, setDefaultNoteInputMethod, (NoteInputMethod), (override));
    MOCK_METHOD(muse::async::Notification, defaultNoteInputMethodChanged, (), (const, override));

    MOCK_METHOD(bool, addAccidentalDotsArticulationsToNextNoteEntered, (), (const, override));
    MOCK_METHOD(void, setAddAccidentalDotsArticulationsToNextNoteEntered, (bool), (override));
    MOCK_METHOD(muse::async::Notification, addAccidentalDotsArticulationsToNextNoteEnteredChanged, (), (const, override));

    MOCK_METHOD(engraving::TupletSelectedDuration, tupletCommandsSelectedDurationAs, (), (const, override));
    MOCK_METHOD(void, setTupletCommandsSelectedDurationAs, (engraving::TupletSelectedDuration), (override));
    MOCK_METHOD(muse::async::Notification, tupletCommandsSelectedDurationAsChanged, (), (const, override));

    MOCK_METHOD(muse::io::path_t, userMusicFontsPath, (), (const, override));
    MOCK_METHOD(void, setUserMusicFontsPath, (const muse::io::path_t&), (override));
    MOCK_METHOD(muse::async::Channel<muse::io::path_t>, userMusicFontsPathChanged, (), (const, override));

    MOCK_METHOD(bool, isMidiInputEnabled, (), (const, override));
    MOCK_METHOD(void, setIsMidiInputEnabled, (bool), (override));
    MOCK_METHOD(muse::async::Notification, isMidiInputEnabledChanged, (), (const, override));

    MOCK_METHOD(bool, startNoteInputAtSelectedNoteRestWhenPressingMidiKey, (), (const, override));
    MOCK_METHOD(void, setStartNoteInputAtSelectedNoteRestWhenPressingMidiKey, (bool), (override));
    MOCK_METHOD(muse::async::Notification, startNoteInputAtSelectedNoteRestWhenPressingMidiKeyChanged, (), (const, override));

    MOCK_METHOD(bool, isAutomaticallyPanEnabled, (), (const, override));
    MOCK_METHOD(void, setIsAutomaticallyPanEnabled, (bool), (override));
    MOCK_METHOD(muse::async::Notification, isAutomaticallyPanEnabledChanged, (), (const, override));

    MOCK_METHOD(bool, isPlayRepeatsEnabled, (), (const, override));
    MOCK_METHOD(void, setIsPlayRepeatsEnabled, (bool), (override));
    MOCK_METHOD(muse::async::Notification, isPlayRepeatsChanged, (), (const, override));

    MOCK_METHOD(bool, isPlayChordSymbolsEnabled, (), (const, override));
    MOCK_METHOD(void, setIsPlayChordSymbolsEnabled, (bool), (override));
    MOCK_METHOD(muse::async::Notification, isPlayChordSymbolsChanged, (), (const, override));

    MOCK_METHOD(bool, isPlayPreviewNotesInInputByDuration, (), (const, override));
    MOCK_METHOD(void, setIsPlayPreviewNotesInInputByDuration, (bool), (override));
    MOCK_METHOD(muse::async::Notification, isPlayPreviewNotesInInputByDurationChanged, (), (const, override));

    MOCK_METHOD(bool, playPreviewNotesWithScoreDynamics, (), (const, override));
    MOCK_METHOD(void, setPlayPreviewNotesWithScoreDynamics, (bool), (override));
    MOCK_METHOD(muse::async::Notification, playPreviewNotesWithScoreDynamicsChanged, (), (const, override));

    MOCK_METHOD(bool, isMetronomeEnabled, (), (const, override));
    MOCK_METHOD(void, setIsMetronomeEnabled, (bool), (override));
    MOCK_METHOD(muse::async::Notification, isMetronomeEnabledChanged, (), (const, override));

    MOCK_METHOD(bool, isCountInEnabled, (), (const, override));
    MOCK_METHOD(void, setIsCountInEnabled, (bool), (override));
    MOCK_METHOD(muse::async::Notification, isCountInEnabledChanged, (), (const, override));

    MOCK_METHOD(muse::ValCh<muse::Orientation>, canvasOrientation, (), (const, override));
    MOCK_METHOD(void, setCanvasOrientation, (muse::Orientation), (override));

    MOCK_METHOD(bool, colorNotesOutsideOfUsablePitchRange, (), (const, override));
    MOCK_METHOD(void, setColorNotesOutsideOfUsablePitchRange, (bool), (override));
    MOCK_METHOD((muse::async::Channel<bool>), colorNotesOutsideOfUsablePitchRangeChanged, (), (const, override));

    MOCK_METHOD(bool, warnGuitarBends, (), (const, override));
    MOCK_METHOD(void, setWarnGuitarBends, (bool), (override));
    MOCK_METHOD((muse::async::Channel<bool>), warnGuitarBendsChanged, (), (const, override));

    MOCK_METHOD(int, delayBetweenNotesInRealTimeModeMilliseconds, (), (const, override));
    MOCK_METHOD(void, setDelayBetweenNotesInRealTimeModeMilliseconds, (int), (override));
    MOCK_METHOD((muse::async::Channel<int>), delayBetweenNotesInRealTimeModeMillisecondsChanged, (), (const, override));

    MOCK_METHOD(bool, useMidiVelocityAndDurationDuringNoteInput, (), (const, override));
    MOCK_METHOD(void, setUseMidiVelocityAndDurationDuringNoteInput, (bool), (override));
    MOCK_METHOD(muse::async::Channel<bool>, useMidiVelocityAndDurationDuringNoteInputChanged, (), (const, override));

    MOCK_METHOD(int, notePlayDurationMilliseconds, (), (const, override));
    MOCK_METHOD(void, setNotePlayDurationMilliseconds, (int), (override));
    MOCK_METHOD((muse::async::Channel<int>), notePlayDurationMillisecondsChanged, (), (const, override));

    MOCK_METHOD(int, pedalReleaseGapMs, (), (const, override));
    MOCK_METHOD(void, setPedalReleaseGapMs, (int), (override));
    MOCK_METHOD((muse::async::Channel<int>), pedalReleaseGapMsChanged, (), (const, override));

    MOCK_METHOD(void, setTemplateModeEnabled, (std::optional<bool>), (override));
    MOCK_METHOD(void, setTestModeEnabled, (std::optional<bool>), (override));

    MOCK_METHOD(muse::io::path_t, instrumentsXmlPath, (), (const, override));
    MOCK_METHOD(muse::io::path_t, scoreOrdersXmlPath, (), (const, override));

    MOCK_METHOD(muse::io::path_t, userInstrumentsFolder, (), (const, override));
    MOCK_METHOD(muse::io::paths_t, userInstrumentsAndScoreOrdersPaths, (), (const, override));
    MOCK_METHOD(void, setUserInstrumentsFolder, (const muse::io::path_t&), (override));
    MOCK_METHOD(muse::async::Channel<muse::io::path_t>, userInstrumentsFolderChanged, (), (const, override));

    MOCK_METHOD(muse::io::path_t, stringTuningsPresetsPath, (), (const, override));

    MOCK_METHOD(bool, isSnappedToGrid, (muse::Orientation), (const, override));
    MOCK_METHOD(void, setIsSnappedToGrid, (muse::Orientation, bool), (override));

    MOCK_METHOD(int, gridSizeSpatium, (muse::Orientation), (const, override));
    MOCK_METHOD(void, setGridSize, (muse::Orientation, int), (override));

    MOCK_METHOD(bool, needToShowMScoreError, (const std::string&), (const, override));
    MOCK_METHOD(void, setNeedToShowMScoreError, (const std::string&, bool), (override));

    MOCK_METHOD(muse::ValCh<bool>, midiUseWrittenPitch, (), (const, override));
    MOCK_METHOD(void, setMidiUseWrittenPitch, (bool), (override));

    MOCK_METHOD(muse::io::path_t, styleFileImportPath, (), (const, override));
    MOCK_METHOD(void, setStyleFileImportPath, (const muse::io::path_t&), (override));
    MOCK_METHOD((muse::async::Channel<std::string>), styleFileImportPathChanged, (), (const, override));
};
}
