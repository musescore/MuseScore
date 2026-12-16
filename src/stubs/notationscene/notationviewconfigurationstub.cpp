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
#include "notationviewconfigurationstub.h"

using namespace mu::notation;

int NotationViewConfigurationStub::doubleClickIntervalMs() const
{
    return 400;
}

int NotationViewConfigurationStub::cursorFlashTimeMs() const
{
    return 0;
}

bool NotationViewConfigurationStub::isSystemDragSupported() const
{
    return false;
}

std::string NotationViewConfigurationStub::iconsFontFamily() const
{
    return {};
}

muse::draw::Color NotationViewConfigurationStub::notationColor() const
{
    return muse::draw::Color();
}

void NotationViewConfigurationStub::setNotationColor(const muse::draw::Color&)
{
}

muse::async::Notification NotationViewConfigurationStub::notationColorChanged() const
{
    static muse::async::Notification n;
    return n;
}

void NotationViewConfigurationStub::resetNotationColor()
{
}

muse::draw::Color NotationViewConfigurationStub::backgroundColor() const
{
    return muse::draw::Color();
}

void NotationViewConfigurationStub::setBackgroundColor(const muse::draw::Color&)
{
}

muse::io::path_t NotationViewConfigurationStub::backgroundWallpaperPath() const
{
    return muse::io::path_t();
}

void NotationViewConfigurationStub::setBackgroundWallpaperPath(const muse::io::path_t&)
{
}

bool NotationViewConfigurationStub::backgroundUseColor() const
{
    return false;
}

void NotationViewConfigurationStub::setBackgroundUseColor(bool)
{
}

void NotationViewConfigurationStub::resetBackground()
{
}

muse::async::Notification NotationViewConfigurationStub::backgroundChanged() const
{
    static muse::async::Notification n;
    return n;
}

muse::draw::Color NotationViewConfigurationStub::foregroundColor() const
{
    return muse::draw::Color();
}

void NotationViewConfigurationStub::setForegroundColor(const muse::draw::Color&)
{
}

muse::io::path_t NotationViewConfigurationStub::foregroundWallpaperPath() const
{
    return muse::io::path_t();
}

void NotationViewConfigurationStub::setForegroundWallpaperPath(const muse::io::path_t&)
{
}

bool NotationViewConfigurationStub::foregroundUseColor() const
{
    return false;
}

void NotationViewConfigurationStub::setForegroundUseColor(bool)
{
}

void NotationViewConfigurationStub::resetForeground()
{
}

muse::async::Notification NotationViewConfigurationStub::foregroundChanged() const
{
    static muse::async::Notification n;
    return n;
}

muse::io::path_t NotationViewConfigurationStub::wallpapersDefaultDirPath() const
{
    return muse::io::path_t();
}

bool NotationViewConfigurationStub::shouldInvertScore() const
{
    return false;
}

bool NotationViewConfigurationStub::scoreInversionEnabled() const
{
    return false;
}

void NotationViewConfigurationStub::setScoreInversionEnabled(bool)
{
}

muse::async::Notification NotationViewConfigurationStub::scoreInversionChanged() const
{
    static muse::async::Notification n;
    return n;
}

bool NotationViewConfigurationStub::isOnlyInvertInDarkTheme() const
{
    return false;
}

void NotationViewConfigurationStub::setOnlyInvertInDarkTheme(bool)
{
}

muse::async::Notification NotationViewConfigurationStub::isOnlyInvertInDarkThemeChanged() const
{
    static muse::async::Notification n;
    return n;
}

muse::draw::Color NotationViewConfigurationStub::borderColor() const
{
    return muse::draw::Color();
}

int NotationViewConfigurationStub::borderWidth() const
{
    return 1;
}

std::string NotationViewConfigurationStub::fontFamily() const
{
    return std::string();
}

int NotationViewConfigurationStub::fontSize() const
{
    return 12;
}

muse::draw::Color NotationViewConfigurationStub::loopMarkerColor() const
{
    return muse::draw::Color();
}

int NotationViewConfigurationStub::cursorOpacity() const
{
    return 1;
}

bool NotationViewConfigurationStub::thinNoteInputCursor() const
{
    return false;
}

muse::draw::Color NotationViewConfigurationStub::selectionColor(engraving::voice_idx_t) const
{
    return muse::draw::Color();
}

muse::draw::Color NotationViewConfigurationStub::highlightSelectionColor(engraving::voice_idx_t) const
{
    return muse::draw::Color();
}

muse::draw::Color NotationViewConfigurationStub::dropRectColor() const
{
    return muse::draw::Color();
}

muse::draw::Color NotationViewConfigurationStub::noteInputPreviewColor() const
{
    return muse::draw::Color();
}

muse::draw::Color NotationViewConfigurationStub::playbackCursorColor() const
{
    return muse::draw::Color();
}
