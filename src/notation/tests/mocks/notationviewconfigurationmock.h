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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include <gmock/gmock.h>

#include "notation/view/inotationviewconfiguration.h"

namespace mu::notation {
class NotationViewConfigurationMock : public INotationViewConfiguration
{
public:
    MOCK_METHOD(int, doubleClickIntervalMs, (), (const, override));
    MOCK_METHOD(int, cursorFlashTimeMs, (), (const, override));
    MOCK_METHOD(bool, isSystemDragSupported, (), (const, override));
    MOCK_METHOD(std::string, iconsFontFamily, (), (const, override));

    MOCK_METHOD(muse::draw::Color, notationColor, (), (const, override));
    MOCK_METHOD(void, setNotationColor, (const muse::draw::Color&), (override));
    MOCK_METHOD(muse::async::Notification, notationColorChanged, (), (const, override));
    MOCK_METHOD(void, resetNotationColor, (), (override));

    MOCK_METHOD(muse::draw::Color, backgroundColor, (), (const, override));
    MOCK_METHOD(void, setBackgroundColor, (const muse::draw::Color&), (override));
    MOCK_METHOD(muse::io::path_t, backgroundWallpaperPath, (), (const, override));
    MOCK_METHOD(void, setBackgroundWallpaperPath, (const muse::io::path_t&), (override));
    MOCK_METHOD(bool, backgroundUseColor, (), (const, override));
    MOCK_METHOD(void, setBackgroundUseColor, (bool), (override));
    MOCK_METHOD(void, resetBackground, (), (override));
    MOCK_METHOD(muse::async::Notification, backgroundChanged, (), (const, override));

    MOCK_METHOD(muse::draw::Color, foregroundColor, (), (const, override));
    MOCK_METHOD(void, setForegroundColor, (const muse::draw::Color&), (override));
    MOCK_METHOD(muse::io::path_t, foregroundWallpaperPath, (), (const, override));
    MOCK_METHOD(void, setForegroundWallpaperPath, (const muse::io::path_t&), (override));
    MOCK_METHOD(bool, foregroundUseColor, (), (const, override));
    MOCK_METHOD(void, setForegroundUseColor, (bool), (override));
    MOCK_METHOD(void, resetForeground, (), (override));
    MOCK_METHOD(muse::async::Notification, foregroundChanged, (), (const, override));

    MOCK_METHOD(muse::io::path_t, wallpapersDefaultDirPath, (), (const, override));

    MOCK_METHOD(bool, shouldInvertScore, (), (const, override));
    MOCK_METHOD(bool, scoreInversionEnabled, (), (const, override));
    MOCK_METHOD(void, setScoreInversionEnabled, (bool), (override));
    MOCK_METHOD(muse::async::Notification, scoreInversionChanged, (), (const, override));
    MOCK_METHOD(bool, isOnlyInvertInDarkTheme, (), (const, override));
    MOCK_METHOD(void, setOnlyInvertInDarkTheme, (bool), (override));
    MOCK_METHOD(muse::async::Notification, isOnlyInvertInDarkThemeChanged, (), (const, override));

    MOCK_METHOD(muse::draw::Color, borderColor, (), (const, override));
    MOCK_METHOD(int, borderWidth, (), (const, override));

    MOCK_METHOD(muse::draw::Color, selectionColor, (engraving::voice_idx_t), (const, override));
    MOCK_METHOD(muse::draw::Color, highlightSelectionColor, (engraving::voice_idx_t), (const, override));
    MOCK_METHOD(muse::draw::Color, dropRectColor, (), (const, override));
    MOCK_METHOD(muse::draw::Color, noteInputPreviewColor, (), (const, override));

    MOCK_METHOD(muse::draw::Color, playbackCursorColor, (), (const, override));
    MOCK_METHOD(muse::draw::Color, loopMarkerColor, (), (const, override));
    MOCK_METHOD(int, cursorOpacity, (), (const, override));
    MOCK_METHOD(bool, thinNoteInputCursor, (), (const, override));

    MOCK_METHOD(std::string, fontFamily, (), (const, override));
    MOCK_METHOD(int, fontSize, (), (const, override));
};
}
