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
#pragma once

#include "notation/view/inotationviewconfiguration.h"

namespace mu::notation {
class NotationViewConfigurationStub : public INotationViewConfiguration
{
public:
    int doubleClickIntervalMs() const override;
    int cursorFlashTimeMs() const override;
    bool isSystemDragSupported() const override;
    std::string iconsFontFamily() const override;

    muse::draw::Color notationColor() const override;
    void setNotationColor(const muse::draw::Color&) override;
    muse::async::Notification notationColorChanged() const override;
    void resetNotationColor() override;

    muse::draw::Color backgroundColor() const override;
    void setBackgroundColor(const muse::draw::Color&) override;
    muse::io::path_t backgroundWallpaperPath() const override;
    void setBackgroundWallpaperPath(const muse::io::path_t&) override;
    bool backgroundUseColor() const override;
    void setBackgroundUseColor(bool) override;
    void resetBackground() override;
    muse::async::Notification backgroundChanged() const override;
    muse::draw::Color foregroundColor() const override;
    void setForegroundColor(const muse::draw::Color&) override;
    muse::io::path_t foregroundWallpaperPath() const override;
    void setForegroundWallpaperPath(const muse::io::path_t&) override;
    bool foregroundUseColor() const override;
    void setForegroundUseColor(bool) override;
    void resetForeground() override;
    muse::async::Notification foregroundChanged() const override;
    muse::io::path_t wallpapersDefaultDirPath() const override;
    bool shouldInvertScore() const override;
    bool scoreInversionEnabled() const override;
    void setScoreInversionEnabled(bool) override;
    muse::async::Notification scoreInversionChanged() const override;
    bool isOnlyInvertInDarkTheme() const override;
    void setOnlyInvertInDarkTheme(bool) override;
    muse::async::Notification isOnlyInvertInDarkThemeChanged() const override;
    muse::draw::Color borderColor() const override;
    int borderWidth() const override;

    muse::draw::Color selectionColor(engraving::voice_idx_t voiceIndex = 0) const override;
    muse::draw::Color highlightSelectionColor(engraving::voice_idx_t voiceIndex = 0) const override;
    muse::draw::Color dropRectColor() const override;
    muse::draw::Color noteInputPreviewColor() const override;

    muse::draw::Color playbackCursorColor() const override;
    muse::draw::Color loopMarkerColor() const override;
    int cursorOpacity() const override;
    bool thinNoteInputCursor() const override;

    std::string fontFamily() const override;
    int fontSize() const override;
};
}
