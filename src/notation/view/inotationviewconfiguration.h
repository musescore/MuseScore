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

#include <string>

#include "async/notification.h"
#include "io/path.h"
#include "types/color.h"
#include "engraving/types/types.h"

#include "modularity/imoduleinterface.h"

namespace mu::notation {
class INotationViewConfiguration : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(INotationViewConfiguration)

public:
    virtual ~INotationViewConfiguration() = default;

    virtual int doubleClickIntervalMs() const = 0;

    //! NOTE The full period of the text cursor blinking, 0 if the blinking is disabled
    virtual int cursorFlashTimeMs() const = 0;

    //! NOTE Whether the platform drags between the views and the applications by itself.
    //! If not, the view finishes the drag of an element when it leaves the view
    virtual bool isSystemDragSupported() const = 0;

    //! NOTE The font of the icons of the UI, e.g. the ruler of the note input draws its lines with it
    virtual std::string iconsFontFamily() const = 0;

    //! NOTE The default color of the notation elements (depends on whether the score is inverted)
    virtual muse::Color notationColor() const = 0;
    virtual void setNotationColor(const muse::Color& color) = 0;
    virtual muse::async::Notification notationColorChanged() const = 0;
    virtual void resetNotationColor() = 0;

    virtual muse::Color backgroundColor() const = 0;
    virtual void setBackgroundColor(const muse::Color& color) = 0;

    virtual muse::io::path_t backgroundWallpaperPath() const = 0;
    virtual void setBackgroundWallpaperPath(const muse::io::path_t& path) = 0;

    virtual bool backgroundUseColor() const = 0;
    virtual void setBackgroundUseColor(bool value) = 0;

    virtual void resetBackground() = 0;

    virtual muse::async::Notification backgroundChanged() const = 0;

    virtual muse::Color foregroundColor() const = 0;
    virtual void setForegroundColor(const muse::Color& color) = 0;

    virtual muse::io::path_t foregroundWallpaperPath() const = 0;
    virtual void setForegroundWallpaperPath(const muse::io::path_t& path) = 0;

    virtual bool foregroundUseColor() const = 0;
    virtual void setForegroundUseColor(bool value) = 0;

    virtual void resetForeground() = 0;

    virtual muse::async::Notification foregroundChanged() const = 0;

    virtual muse::io::path_t wallpapersDefaultDirPath() const = 0;

    virtual bool shouldInvertScore() const = 0;  // Whether score should be inverted now, based on theme.

    virtual bool scoreInversionEnabled() const = 0;
    virtual void setScoreInversionEnabled(bool value) = 0;
    virtual muse::async::Notification scoreInversionChanged() const = 0;

    virtual bool isOnlyInvertInDarkTheme() const = 0;
    virtual void setOnlyInvertInDarkTheme(bool value) = 0;
    virtual muse::async::Notification isOnlyInvertInDarkThemeChanged() const = 0;

    virtual muse::Color borderColor() const = 0;
    virtual int borderWidth() const = 0;

    virtual muse::draw::Color selectionColor(engraving::voice_idx_t voiceIndex = 0) const = 0;
    virtual muse::draw::Color highlightSelectionColor(engraving::voice_idx_t voiceIndex = 0) const = 0;
    virtual muse::draw::Color dropRectColor() const = 0;
    virtual muse::draw::Color noteInputPreviewColor() const = 0;

    virtual muse::draw::Color playbackCursorColor() const = 0;
    virtual muse::draw::Color loopMarkerColor() const = 0;
    virtual int cursorOpacity() const = 0;
    virtual bool thinNoteInputCursor() const = 0;

    virtual std::string fontFamily() const = 0;
    virtual int fontSize() const = 0;
};
}
