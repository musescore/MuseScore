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

#include <qqmlintegration.h>

#include <QObject>

#include "modularity/ioc.h"
#include "ui/iuiconfiguration.h"
#include "notation/view/inotationviewconfiguration.h"
#include "async/asyncable.h"

namespace mu::preferences {
class AppearancePreferencesModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT
    QML_ELEMENT;

    Q_PROPERTY(bool isFollowSystemThemeAvailable READ isFollowSystemThemeAvailable CONSTANT)
    Q_PROPERTY(bool isFollowSystemTheme READ isFollowSystemTheme WRITE setFollowSystemTheme NOTIFY isFollowSystemThemeChanged)

    Q_PROPERTY(QStringList generalThemeCodes READ generalThemeCodes CONSTANT)
    Q_PROPERTY(QStringList highContrastThemeCodes READ highContrastThemeCodes CONSTANT)

    Q_PROPERTY(bool highContrastEnabled READ highContrastEnabled WRITE setHighContrastEnabled NOTIFY highContrastEnabledChanged)

    Q_PROPERTY(QVariantList generalThemes READ generalThemes NOTIFY themesChanged)
    Q_PROPERTY(QVariantList highContrastThemes READ highContrastThemes NOTIFY themesChanged)
    Q_PROPERTY(QStringList accentColors READ accentColors NOTIFY themesChanged)

    Q_PROPERTY(QString currentThemeCode READ currentThemeCode WRITE setCurrentThemeCode NOTIFY themesChanged)
    Q_PROPERTY(int currentAccentColorIndex READ currentAccentColorIndex WRITE setCurrentAccentColorIndex NOTIFY themesChanged)

    Q_PROPERTY(int currentFontIndex READ currentFontIndex WRITE setCurrentFontIndex NOTIFY currentFontIndexChanged)
    Q_PROPERTY(int bodyTextSize READ bodyTextSize WRITE setBodyTextSize NOTIFY bodyTextSizeChanged)

    Q_PROPERTY(bool backgroundUseColor READ backgroundUseColor WRITE setBackgroundUseColor NOTIFY backgroundUseColorChanged)
    Q_PROPERTY(QColor backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY backgroundColorChanged)
    Q_PROPERTY(
        QString backgroundWallpaperPath READ backgroundWallpaperPath WRITE setBackgroundWallpaperPath NOTIFY backgroundWallpaperPathChanged)

    Q_PROPERTY(bool foregroundUseColor READ foregroundUseColor WRITE setForegroundUseColor NOTIFY foregroundUseColorChanged)
    Q_PROPERTY(QColor foregroundColor READ foregroundColor WRITE setForegroundColor NOTIFY foregroundColorChanged)
    Q_PROPERTY(
        QString foregroundWallpaperPath READ foregroundWallpaperPath WRITE setForegroundWallpaperPath NOTIFY foregroundWallpaperPathChanged)

    Q_PROPERTY(bool scoreInversionEnabled READ scoreInversionEnabled WRITE setScoreInversionEnabled NOTIFY invertScoreColorChanged)
    Q_PROPERTY(
        bool isOnlyInvertInDarkTheme READ isOnlyInvertInDarkTheme WRITE setOnlyInvertInDarkTheme NOTIFY isOnlyInvertInDarkThemeChanged)

    Q_PROPERTY(QColor engravingColor READ engravingColor WRITE setEngravingColor NOTIFY engravingColorChanged)

    muse::GlobalInject<muse::ui::IUiConfiguration> uiConfiguration;
    muse::GlobalInject<notation::INotationViewConfiguration> notationViewConfiguration;

public:
    explicit AppearancePreferencesModel(QObject* parent = nullptr);

    Q_INVOKABLE void init();

    enum ColorType {
        AccentColor,
        TextAndIconsColor,
        DisabledColor,
        BorderColor
    };
    Q_ENUM(ColorType)

    bool isFollowSystemThemeAvailable() const;
    bool isFollowSystemTheme() const;

    bool highContrastEnabled() const;
    QStringList generalThemeCodes() const;
    QStringList highContrastThemeCodes() const;
    QVariantList generalThemes() const;
    QVariantList highContrastThemes() const;

    QStringList accentColors() const;

    QString currentThemeCode() const;
    int currentAccentColorIndex() const;

    int currentFontIndex() const;
    int bodyTextSize() const;

    bool backgroundUseColor() const;
    QColor backgroundColor() const;
    QString backgroundWallpaperPath() const;

    bool foregroundUseColor() const;
    QColor foregroundColor() const;
    QString foregroundWallpaperPath() const;

    bool scoreInversionEnabled() const;
    bool isOnlyInvertInDarkTheme() const;

    QColor engravingColor() const;

    Q_INVOKABLE void resetAppearancePreferencesToDefault();
    Q_INVOKABLE void setNewColor(const QColor& newColor, ColorType colorType);
    Q_INVOKABLE QStringList allFonts() const;
    Q_INVOKABLE QStringList wallpaperPathFilter() const;
    Q_INVOKABLE QString wallpapersDir() const;

public slots:
    void setFollowSystemTheme(bool enabled);
    void setHighContrastEnabled(bool enabled);
    void setCurrentThemeCode(const QString& themeCode);
    void setCurrentAccentColorIndex(int index);
    void setCurrentFontIndex(int index);
    void setBodyTextSize(int size);
    void setBackgroundUseColor(bool value);
    void setBackgroundColor(const QColor& color);
    void setBackgroundWallpaperPath(const QString& path);
    void setForegroundUseColor(bool value);
    void setForegroundColor(const QColor& color);
    void setForegroundWallpaperPath(const QString& path);
    void setScoreInversionEnabled(bool value);
    void setOnlyInvertInDarkTheme(bool value);
    void setEngravingColor(const QColor& color);

signals:
    void isFollowSystemThemeChanged();
    void highContrastEnabledChanged();
    void themesChanged();
    void currentFontIndexChanged();
    void bodyTextSizeChanged();
    void backgroundUseColorChanged();
    void backgroundColorChanged();
    void backgroundWallpaperPathChanged();
    void foregroundUseColorChanged();
    void foregroundColorChanged();
    void foregroundWallpaperPathChanged();
    void invertScoreColorChanged();
    void isOnlyInvertInDarkThemeChanged();
    void engravingColorChanged();

private:
    muse::ui::ThemeInfo currentTheme() const;
    muse::ui::ThemeList allThemes() const;

    bool m_lastHighContrast = false;
};
}
