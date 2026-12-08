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
#include "notationviewconfiguration.h"

#include <QColor>
#include <QGuiApplication>
#include <QStyleHints>

#include "settings.h"
#include "translation.h"

using namespace mu::notation;
using namespace muse;

static const std::string MODULE_NAME("notation");

static const Settings::Key LIGHT_SCORE_BACKGROUND_COLOR(MODULE_NAME, "ui/canvas/background/lightTheme_score_background_color");
static const Settings::Key DARK_SCORE_BACKGROUND_COLOR(MODULE_NAME, "ui/canvas/background/darkTheme_score_background_color");
static const Settings::Key HC_BLACK_SCORE_BACKGROUND_COLOR(MODULE_NAME, "ui/canvas/background/hc_black_score_background_color");
static const Settings::Key HC_WHITE_SCORE_BACKGROUND_COLOR(MODULE_NAME, "ui/canvas/background/hc_white_score_background_color");
static const Settings::Key BACKGROUND_WALLPAPER_PATH(MODULE_NAME, "ui/canvas/background/wallpaper");
static const Settings::Key BACKGROUND_USE_COLOR(MODULE_NAME, "ui/canvas/background/useColor");

static const Settings::Key FOREGROUND_COLOR(MODULE_NAME, "ui/canvas/foreground/color");
static const Settings::Key INVERTED_FOREGROUND_COLOR(MODULE_NAME, "ui/canvas/foreground/invertedColor");
static const Settings::Key FOREGROUND_WALLPAPER_PATH(MODULE_NAME, "ui/canvas/foreground/wallpaper");
static const Settings::Key FOREGROUND_USE_COLOR(MODULE_NAME, "ui/canvas/foreground/useColor");

// TODO(5.0): replace "engraving" with module_name
static const Settings::Key INVERT_SCORE_COLOR("engraving", "engraving/scoreColorInversion");
static const Settings::Key ONLY_INVERT_IN_DARK_THEME(MODULE_NAME, "ui/canvas/onlyInvertInDarkTheme");

static const Settings::Key NOTE_INPUT_PREVIEW_COLOR(MODULE_NAME, "ui/canvas/noteInputPreviewColor");
static const Settings::Key THIN_NOTE_INPUT_CURSOR(MODULE_NAME, "ui/canvas/thinNoteInputCursor");

void NotationViewConfiguration::init()
{
    engravingConfiguration()->displayedDefaultColorChanged().onReceive(this, [this](bool inverted, const muse::draw::Color&) {
        if (inverted == shouldInvertScore()) {
            m_notationColorChanged.notify();
        }
    });

    settings()->setDefaultValue(BACKGROUND_USE_COLOR, Val(true));
    settings()->valueChanged(BACKGROUND_USE_COLOR).onReceive(this, [this](const Val&) {
        m_backgroundChanged.notify();
    });

    uiConfiguration()->currentThemeChanged().onNotify(this, [this]() {
        m_backgroundChanged.notify();
        if (scoreInversionEnabled() && isOnlyInvertInDarkTheme()) {
            m_foregroundChanged.notify();
            m_notationColorChanged.notify();
        }
    });

    settings()->setDefaultValue(LIGHT_SCORE_BACKGROUND_COLOR, Val(QColor("#BCC1CC")));
    settings()->valueChanged(LIGHT_SCORE_BACKGROUND_COLOR).onReceive(this, [this](const Val&) {
        m_backgroundChanged.notify();
    });

    settings()->setDefaultValue(DARK_SCORE_BACKGROUND_COLOR, Val(QColor("#27272B")));
    settings()->valueChanged(DARK_SCORE_BACKGROUND_COLOR).onReceive(this, [this](const Val&) {
        m_backgroundChanged.notify();
    });

    settings()->setDefaultValue(HC_BLACK_SCORE_BACKGROUND_COLOR, Val(QColor("#000000")));
    settings()->valueChanged(HC_BLACK_SCORE_BACKGROUND_COLOR).onReceive(this, [this](const Val&) {
        m_backgroundChanged.notify();
    });

    settings()->setDefaultValue(HC_WHITE_SCORE_BACKGROUND_COLOR, Val(QColor("#000000")));
    settings()->valueChanged(HC_WHITE_SCORE_BACKGROUND_COLOR).onReceive(this, [this](const Val&) {
        m_backgroundChanged.notify();
    });

    settings()->setDefaultValue(BACKGROUND_WALLPAPER_PATH, Val());
    settings()->valueChanged(BACKGROUND_WALLPAPER_PATH).onReceive(this, [this](const Val&) {
        m_backgroundChanged.notify();
    });

    settings()->setDefaultValue(FOREGROUND_USE_COLOR, Val(true));
    settings()->valueChanged(FOREGROUND_USE_COLOR).onReceive(this, [this](const Val&) {
        m_foregroundChanged.notify();
    });

    settings()->setDefaultValue(FOREGROUND_COLOR, Val(QColor("#f9f9f9")));
    settings()->valueChanged(FOREGROUND_COLOR).onReceive(this, [this](const Val&) {
        m_foregroundChanged.notify();
    });

    settings()->setDefaultValue(INVERTED_FOREGROUND_COLOR, Val(QColor("#141416")));
    settings()->valueChanged(INVERTED_FOREGROUND_COLOR).onReceive(this, [this](const Val&) {
        m_foregroundChanged.notify();
    });

    settings()->setDefaultValue(FOREGROUND_WALLPAPER_PATH, Val());
    settings()->valueChanged(FOREGROUND_WALLPAPER_PATH).onReceive(this, [this](const Val&) {
        m_foregroundChanged.notify();
    });

    settings()->setDefaultValue(INVERT_SCORE_COLOR, Val(false));
    settings()->valueChanged(INVERT_SCORE_COLOR).onReceive(this, [this](const Val&) {
        m_scoreInversionChanged.notify();
        m_foregroundChanged.notify();
        m_notationColorChanged.notify();
    });

    settings()->setDefaultValue(ONLY_INVERT_IN_DARK_THEME, Val(false));
    settings()->valueChanged(ONLY_INVERT_IN_DARK_THEME).onReceive(this, [this](const Val&) {
        m_isOnlyInvertInDarkThemeChanged.notify();
        if (scoreInversionEnabled()) {
            m_foregroundChanged.notify();
            m_notationColorChanged.notify();
        }
    });

    settings()->setDefaultValue(NOTE_INPUT_PREVIEW_COLOR, Val(selectionColor().toQColor()));
    settings()->setCanBeManuallyEdited(NOTE_INPUT_PREVIEW_COLOR, true);
    settings()->setDescription(NOTE_INPUT_PREVIEW_COLOR, muse::trc("notation", "Note input preview note color"));

    settings()->setDefaultValue(THIN_NOTE_INPUT_CURSOR, Val(false)); // accessible via DevTools/Settings
}

int NotationViewConfiguration::doubleClickIntervalMs() const
{
    return QGuiApplication::styleHints()->mouseDoubleClickInterval();
}

int NotationViewConfiguration::cursorFlashTimeMs() const
{
    return QGuiApplication::styleHints()->cursorFlashTime();
}

bool NotationViewConfiguration::isSystemDragSupported() const
{
    return uiConfiguration()->isSystemDragSupported();
}

std::string NotationViewConfiguration::iconsFontFamily() const
{
    return uiConfiguration()->iconsFontFamily();
}

NotationViewConfiguration::Theme NotationViewConfiguration::theme() const
{
    const muse::ui::ThemeCode& code = uiConfiguration()->currentTheme().codeKey;

    if (code == muse::ui::DARK_THEME_CODE) {
        return Theme::Dark;
    } else if (code == muse::ui::HIGH_CONTRAST_WHITE_THEME_CODE) {
        return Theme::HighContrastWhite;
    } else if (code == muse::ui::HIGH_CONTRAST_BLACK_THEME_CODE) {
        return Theme::HighContrastBlack;
    }

    return Theme::Light;
}

bool NotationViewConfiguration::isDarkTheme() const
{
    const Theme t = theme();
    return t == Theme::Dark || t == Theme::HighContrastBlack;
}

bool NotationViewConfiguration::isHighContrastTheme() const
{
    const Theme t = theme();
    return t == Theme::HighContrastWhite || t == Theme::HighContrastBlack;
}

muse::draw::Color NotationViewConfiguration::notationColor() const
{
    return engravingConfiguration()->displayedDefaultColor(shouldInvertScore());
}

void NotationViewConfiguration::setNotationColor(const muse::draw::Color& color)
{
    engravingConfiguration()->setDisplayedDefaultColor(color, shouldInvertScore());
}

muse::async::Notification NotationViewConfiguration::notationColorChanged() const
{
    return m_notationColorChanged;
}

void NotationViewConfiguration::resetNotationColor()
{
    engravingConfiguration()->resetDisplayedDefaultColors();
}

muse::draw::Color NotationViewConfiguration::backgroundColor() const
{
    switch (theme()) {
    case Theme::Light: return settings()->value(LIGHT_SCORE_BACKGROUND_COLOR).toQColor();
    case Theme::Dark: return settings()->value(DARK_SCORE_BACKGROUND_COLOR).toQColor();
    case Theme::HighContrastBlack: return settings()->value(HC_BLACK_SCORE_BACKGROUND_COLOR).toQColor();
    case Theme::HighContrastWhite: return settings()->value(HC_WHITE_SCORE_BACKGROUND_COLOR).toQColor();
    }

    return muse::draw::Color();
}

void NotationViewConfiguration::setBackgroundColor(const muse::draw::Color& color)
{
    switch (theme()) {
    case Theme::Light: settings()->setSharedValue(LIGHT_SCORE_BACKGROUND_COLOR, Val(color.toQColor()));
        break;
    case Theme::Dark: settings()->setSharedValue(DARK_SCORE_BACKGROUND_COLOR, Val(color.toQColor()));
        break;
    case Theme::HighContrastBlack: settings()->setSharedValue(HC_BLACK_SCORE_BACKGROUND_COLOR, Val(color.toQColor()));
        break;
    case Theme::HighContrastWhite: settings()->setSharedValue(HC_WHITE_SCORE_BACKGROUND_COLOR, Val(color.toQColor()));
        break;
    }
}

muse::io::path_t NotationViewConfiguration::backgroundWallpaperPath() const
{
    return settings()->value(BACKGROUND_WALLPAPER_PATH).toString();
}

void NotationViewConfiguration::setBackgroundWallpaperPath(const muse::io::path_t& path)
{
    settings()->setSharedValue(BACKGROUND_WALLPAPER_PATH, Val(path.toStdString()));
}

bool NotationViewConfiguration::backgroundUseColor() const
{
    return settings()->value(BACKGROUND_USE_COLOR).toBool();
}

void NotationViewConfiguration::setBackgroundUseColor(bool value)
{
    settings()->setSharedValue(BACKGROUND_USE_COLOR, Val(value));
}

void NotationViewConfiguration::resetBackground()
{
    settings()->setSharedValue(LIGHT_SCORE_BACKGROUND_COLOR, settings()->defaultValue(LIGHT_SCORE_BACKGROUND_COLOR));
    settings()->setSharedValue(DARK_SCORE_BACKGROUND_COLOR, settings()->defaultValue(DARK_SCORE_BACKGROUND_COLOR));
    settings()->setSharedValue(HC_BLACK_SCORE_BACKGROUND_COLOR, settings()->defaultValue(HC_BLACK_SCORE_BACKGROUND_COLOR));
    settings()->setSharedValue(HC_WHITE_SCORE_BACKGROUND_COLOR, settings()->defaultValue(HC_WHITE_SCORE_BACKGROUND_COLOR));

    settings()->setSharedValue(BACKGROUND_USE_COLOR, settings()->defaultValue(BACKGROUND_USE_COLOR));

    settings()->setSharedValue(BACKGROUND_WALLPAPER_PATH, settings()->defaultValue(BACKGROUND_WALLPAPER_PATH));
}

muse::async::Notification NotationViewConfiguration::backgroundChanged() const
{
    return m_backgroundChanged;
}

muse::draw::Color NotationViewConfiguration::foregroundColor() const
{
    if (shouldInvertScore()) {
        return settings()->value(INVERTED_FOREGROUND_COLOR).toQColor();
    }

    return settings()->value(FOREGROUND_COLOR).toQColor();
}

void NotationViewConfiguration::setForegroundColor(const muse::draw::Color& color)
{
    if (shouldInvertScore()) {
        settings()->setSharedValue(INVERTED_FOREGROUND_COLOR, Val(color.toQColor()));
    } else {
        settings()->setSharedValue(FOREGROUND_COLOR, Val(color.toQColor()));
    }
}

muse::io::path_t NotationViewConfiguration::foregroundWallpaperPath() const
{
    return settings()->value(FOREGROUND_WALLPAPER_PATH).toString();
}

void NotationViewConfiguration::setForegroundWallpaperPath(const muse::io::path_t& path)
{
    settings()->setSharedValue(FOREGROUND_WALLPAPER_PATH, Val(path.toStdString()));
}

bool NotationViewConfiguration::foregroundUseColor() const
{
    return settings()->value(FOREGROUND_USE_COLOR).toBool();
}

void NotationViewConfiguration::setForegroundUseColor(bool value)
{
    settings()->setSharedValue(FOREGROUND_USE_COLOR, Val(value));
}

void NotationViewConfiguration::resetForeground()
{
    settings()->setSharedValue(FOREGROUND_COLOR, settings()->defaultValue(FOREGROUND_COLOR));
    settings()->setSharedValue(INVERTED_FOREGROUND_COLOR, settings()->defaultValue(INVERTED_FOREGROUND_COLOR));
    settings()->setSharedValue(FOREGROUND_USE_COLOR, settings()->defaultValue(FOREGROUND_USE_COLOR));
    settings()->setSharedValue(FOREGROUND_WALLPAPER_PATH, settings()->defaultValue(FOREGROUND_WALLPAPER_PATH));
    settings()->setSharedValue(INVERT_SCORE_COLOR, settings()->defaultValue(INVERT_SCORE_COLOR));
    settings()->setSharedValue(ONLY_INVERT_IN_DARK_THEME, settings()->defaultValue(ONLY_INVERT_IN_DARK_THEME));
}

muse::async::Notification NotationViewConfiguration::foregroundChanged() const
{
    return m_foregroundChanged;
}

muse::io::path_t NotationViewConfiguration::wallpapersDefaultDirPath() const
{
    return globalConfiguration()->appDataPath() + "/wallpapers";
}

bool NotationViewConfiguration::shouldInvertScore() const
{
    if (scoreInversionEnabled()) {
        return !isOnlyInvertInDarkTheme() || isDarkTheme();
    }
    return false;
}

bool NotationViewConfiguration::scoreInversionEnabled() const
{
    return settings()->value(INVERT_SCORE_COLOR).toBool();
}

void NotationViewConfiguration::setScoreInversionEnabled(bool value)
{
    settings()->setSharedValue(INVERT_SCORE_COLOR, Val(value));
}

muse::async::Notification NotationViewConfiguration::scoreInversionChanged() const
{
    return m_scoreInversionChanged;
}

bool NotationViewConfiguration::isOnlyInvertInDarkTheme() const
{
    return settings()->value(ONLY_INVERT_IN_DARK_THEME).toBool();
}

void NotationViewConfiguration::setOnlyInvertInDarkTheme(bool value)
{
    settings()->setSharedValue(ONLY_INVERT_IN_DARK_THEME, Val(value));
}

muse::async::Notification NotationViewConfiguration::isOnlyInvertInDarkThemeChanged() const
{
    return m_isOnlyInvertInDarkThemeChanged;
}

muse::draw::Color NotationViewConfiguration::borderColor() const
{
    if (isHighContrastTheme()) {
        return muse::draw::Color::WHITE;
    }

    return muse::draw::Color(0, 0, 0, 102);
}

int NotationViewConfiguration::borderWidth() const
{
    return isHighContrastTheme() ? 10 : 1;
}

std::string NotationViewConfiguration::fontFamily() const
{
    return uiConfiguration()->fontFamily();
}

int NotationViewConfiguration::fontSize() const
{
    return uiConfiguration()->fontSize(muse::ui::FontSizeType::BODY);
}

muse::draw::Color NotationViewConfiguration::selectionColor(engraving::voice_idx_t voiceIndex) const
{
    return engravingConfiguration()->selectionColor(voiceIndex);
}

muse::draw::Color NotationViewConfiguration::highlightSelectionColor(engraving::voice_idx_t voiceIndex) const
{
    return engravingConfiguration()->highlightSelectionColor(voiceIndex);
}

muse::draw::Color NotationViewConfiguration::dropRectColor() const
{
    muse::draw::Color color = selectionColor();
    color.setAlpha(80);
    return color;
}

muse::draw::Color NotationViewConfiguration::noteInputPreviewColor() const
{
    return settings()->value(NOTE_INPUT_PREVIEW_COLOR).toQColor();
}

muse::draw::Color NotationViewConfiguration::playbackCursorColor() const
{
    muse::draw::Color color = selectionColor();
    color.setAlpha(178);
    return color;
}

muse::draw::Color NotationViewConfiguration::loopMarkerColor() const
{
    return muse::draw::Color(0x24, 0x56, 0xAA);
}

int NotationViewConfiguration::cursorOpacity() const
{
    return 50;
}

bool NotationViewConfiguration::thinNoteInputCursor() const
{
    return settings()->value(THIN_NOTE_INPUT_CURSOR).toBool();
}
