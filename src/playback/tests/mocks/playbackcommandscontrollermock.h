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

#include "playback/internal/iplaybackcommandscontroller.h"

namespace mu::playback {
class PlaybackCommandsControllerMock : public IPlaybackCommandsController
{
public:
    MOCK_METHOD(muse::Ret, isPlayAllowed, (), (const, override));
    MOCK_METHOD(muse::async::Notification, isPlayAllowedChanged, (), (const, override));

    MOCK_METHOD(muse::Ret, isPlaySelectionAllowed, (), (const, override));
    MOCK_METHOD(muse::async::Notification, isPlaySelectionAllowedChanged, (), (const, override));

    MOCK_METHOD(bool, isPlaying, (), (const, override));
    MOCK_METHOD(muse::async::Notification, isPlayingChanged, (), (const, override));

    MOCK_METHOD(bool, isLoopEnabled, (), (const, override));
    MOCK_METHOD(muse::async::Notification, loopEnabledChanged, (), (const, override));

    MOCK_METHOD(bool, isMetronomeEnabled, (), (const, override));
    MOCK_METHOD(muse::async::Notification, isMetronomeEnabledChanged, (), (const, override));

    MOCK_METHOD(bool, isMidiInputEnabled, (), (const, override));
    MOCK_METHOD(muse::async::Notification, isMidiInputEnabledChanged, (), (const, override));

    MOCK_METHOD(bool, midiUseWrittenPitch, (), (const, override));
    MOCK_METHOD(muse::async::Notification, midiUseWrittenPitchChanged, (), (const, override));

    MOCK_METHOD(bool, isPlayRepeatsEnabled, (), (const, override));
    MOCK_METHOD(muse::async::Notification, isPlayRepeatsChanged, (), (const, override));

    MOCK_METHOD(bool, isPlayChordSymbolsEnabled, (), (const, override));
    MOCK_METHOD(muse::async::Notification, isPlayChordSymbolsChanged, (), (const, override));

    MOCK_METHOD(bool, playNotesWhenEditing, (), (const, override));
    MOCK_METHOD(muse::async::Notification, playNotesWhenEditingChanged, (), (const, override));

    MOCK_METHOD(bool, isAutomaticallyPanEnabled, (), (const, override));
    MOCK_METHOD(muse::async::Notification, isAutomaticallyPanEnabledChanged, (), (const, override));

    MOCK_METHOD(bool, isCountInEnabled, (), (const, override));
    MOCK_METHOD(muse::async::Notification, isCountInEnabledChanged, (), (const, override));

    MOCK_METHOD(bool, hasOnlineSounds, (), (const, override));
    MOCK_METHOD(muse::async::Notification, onlineSoundsChanged, (), (const, override));
};
}
