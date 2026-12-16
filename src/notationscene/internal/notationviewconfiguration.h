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

#include "async/asyncable.h"
#include "modularity/ioc.h"
#include "iglobalconfiguration.h"
#include "ui/iuiconfiguration.h"
#include "engraving/iengravingconfiguration.h"

#include "notation/view/inotationviewconfiguration.h"

namespace mu::notation {
class NotationViewConfiguration : public INotationViewConfiguration, public muse::async::Asyncable
{
    muse::GlobalInject<muse::IGlobalConfiguration> globalConfiguration;
    muse::GlobalInject<muse::ui::IUiConfiguration> uiConfiguration;
    muse::GlobalInject<engraving::IEngravingConfiguration> engravingConfiguration;

public:
    void init();

    int doubleClickIntervalMs() const override;
    int cursorFlashTimeMs() const override;
    bool isSystemDragSupported() const override;
    std::string iconsFontFamily() const override;

    muse::draw::Color notationColor() const override;
    void setNotationColor(const muse::draw::Color& color) override;
    muse::async::Notification notationColorChanged() const override;
    void resetNotationColor() override;

    muse::draw::Color backgroundColor() const override;
    void setBackgroundColor(const muse::draw::Color& color) override;

    muse::io::path_t backgroundWallpaperPath() const override;
    void setBackgroundWallpaperPath(const muse::io::path_t& path) override;

    bool backgroundUseColor() const override;
    void setBackgroundUseColor(bool value) override;

    void resetBackground() override;

    muse::async::Notification backgroundChanged() const override;

    muse::draw::Color foregroundColor() const override;
    void setForegroundColor(const muse::draw::Color& color) override;

    muse::io::path_t foregroundWallpaperPath() const override;
    void setForegroundWallpaperPath(const muse::io::path_t& path) override;

    bool foregroundUseColor() const override;
    void setForegroundUseColor(bool value) override;

    void resetForeground() override;

    muse::async::Notification foregroundChanged() const override;

    muse::io::path_t wallpapersDefaultDirPath() const override;

    bool shouldInvertScore() const override;

    bool scoreInversionEnabled() const override;
    void setScoreInversionEnabled(bool value) override;
    muse::async::Notification scoreInversionChanged() const override;

    bool isOnlyInvertInDarkTheme() const override;
    void setOnlyInvertInDarkTheme(bool value) override;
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

private:
    enum class Theme {
        Light,
        Dark,
        HighContrastWhite,
        HighContrastBlack
    };

    Theme theme() const;
    bool isDarkTheme() const;
    bool isHighContrastTheme() const;

    muse::async::Notification m_backgroundChanged;
    muse::async::Notification m_foregroundChanged;
    muse::async::Notification m_notationColorChanged;
    muse::async::Notification m_scoreInversionChanged;
    muse::async::Notification m_isOnlyInvertInDarkThemeChanged;
};
}
