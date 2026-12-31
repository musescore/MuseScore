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

#include "notation/view/inotationviewplayback.h"

namespace mu::notation {
class NotationViewPlaybackMock : public INotationViewPlayback
{
public:
    MOCK_METHOD(bool, isPlaying, (), (const, override));
    MOCK_METHOD(muse::async::Channel<bool>, isPlayingChanged, (), (const, override));

    MOCK_METHOD(muse::secs_t, playbackPosition, (), (const, override));
    MOCK_METHOD(muse::async::Channel<muse::secs_t>, playbackPositionChanged, (), (const, override));

    MOCK_METHOD(void, seekElement, (const engraving::EngravingItem*), (override));
    MOCK_METHOD(void, playElements, (const std::vector<const engraving::EngravingItem*>&), (override));

    MOCK_METHOD(bool, isScrubbing, (), (const, override));
    MOCK_METHOD(muse::async::Notification, isScrubbingChanged, (), (const, override));
    MOCK_METHOD(void, scrubAt, (const engraving::Fraction&), (override));
    MOCK_METHOD(void, stopScrub, (), (override));
    MOCK_METHOD(ScrubShortcut, scrubShortcut, (), (const, override));
};
}
