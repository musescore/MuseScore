/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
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

#include <QFont>
#include <QPainter>
#include <QProxyStyle>

#include <qqmlintegration.h>

#include "global/api/apiobject.h"
#include "modularity/ioc.h"
#include "ui/iuiconfiguration.h"
#include "async/asyncable.h"

namespace muse::api {
class ProxyStyle;
/** APIDOC
 * Access to the theme
 * @namespace Theme
 */
class ThemeApi : public api::ApiObject, public async::Asyncable
{
    Q_OBJECT

    QML_NAMED_ELEMENT(QmlTheme)
    QML_UNCREATABLE("Must be created in C++ only")

    /** APIDOC
     * @readonly
     * @q_property {Boolean}
     */
    Q_PROPERTY(bool isDark READ isDark NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Color}
     */
    Q_PROPERTY(QColor backgroundPrimaryColor READ backgroundPrimaryColor NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Color}
     */
    Q_PROPERTY(QColor backgroundSecondaryColor READ backgroundSecondaryColor NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Color}
     */
    Q_PROPERTY(QColor backgroundTertiaryColor READ backgroundTertiaryColor NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Color}
     */
    Q_PROPERTY(QColor backgroundQuarternaryColor READ backgroundQuarternaryColor NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Color}
     */
    Q_PROPERTY(QColor popupBackgroundColor READ popupBackgroundColor NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Color}
     */
    Q_PROPERTY(QColor textFieldColor READ textFieldColor NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Color}
     */
    Q_PROPERTY(QColor strokeColor READ strokeColor NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Color}
     */
    Q_PROPERTY(QColor accentColor READ accentColor NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Color}
     */
    Q_PROPERTY(QColor buttonColor READ buttonColor NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Color}
     */
    Q_PROPERTY(QColor fontPrimaryColor READ fontPrimaryColor NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Color}
     */
    Q_PROPERTY(QColor fontSecondaryColor READ fontSecondaryColor NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Color}
     */
    Q_PROPERTY(QColor linkColor READ linkColor NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Color}
     */
    Q_PROPERTY(QColor focusColor READ focusColor NOTIFY themeChanged)

    // internal
    Q_PROPERTY(QVariantMap extra READ extra NOTIFY themeChanged FINAL)

    /** APIDOC
     * @readonly
     * @q_property {Number}
     */
    Q_PROPERTY(qreal borderWidth READ borderWidth NOTIFY themeChanged)

    // internal
    Q_PROPERTY(qreal navCtrlBorderWidth READ navCtrlBorderWidth NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Number}
     */
    Q_PROPERTY(qreal accentOpacityNormal READ accentOpacityNormal NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Number}
     */
    Q_PROPERTY(qreal accentOpacityHit READ accentOpacityHit NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Number}
     */
    Q_PROPERTY(qreal accentOpacityHover READ accentOpacityHover NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Number}
     */
    Q_PROPERTY(qreal buttonOpacityNormal READ buttonOpacityNormal NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Number}
     */
    Q_PROPERTY(qreal buttonOpacityHover READ buttonOpacityHover NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Number}
     */
    Q_PROPERTY(qreal buttonOpacityHit READ buttonOpacityHit NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Number}
     */
    Q_PROPERTY(qreal itemOpacityDisabled READ itemOpacityDisabled NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Font}
     */
    Q_PROPERTY(QFont bodyFont READ bodyFont NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Font}
     */
    Q_PROPERTY(QFont bodyBoldFont READ bodyBoldFont NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Font}
     */
    Q_PROPERTY(QFont largeBodyFont READ largeBodyFont NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Font}
     */
    Q_PROPERTY(QFont largeBodyBoldFont READ largeBodyBoldFont NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Font}
     */
    Q_PROPERTY(QFont tabFont READ tabFont NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Font}
     */
    Q_PROPERTY(QFont tabBoldFont READ tabBoldFont NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Font}
     */
    Q_PROPERTY(QFont headerFont READ headerFont NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Font}
     */
    Q_PROPERTY(QFont headerBoldFont READ headerBoldFont NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Font}
     */
    Q_PROPERTY(QFont titleBoldFont READ titleBoldFont NOTIFY themeChanged)

    // internal
    Q_PROPERTY(QFont iconsFont READ iconsFont NOTIFY themeChanged)
    Q_PROPERTY(QFont toolbarIconsFont READ toolbarIconsFont NOTIFY themeChanged)

    Q_PROPERTY(QFont musicalFont READ musicalFont NOTIFY themeChanged)
    Q_PROPERTY(QFont musicalTextFont READ musicalTextFont NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Font}
     */
    Q_PROPERTY(QFont defaultFont READ defaultFont CONSTANT)

    /** APIDOC
     * @readonly
     * @q_property {Number}
     */
    Q_PROPERTY(qreal defaultButtonSize READ defaultButtonSize NOTIFY themeChanged)

    /** APIDOC
     * @readonly
     * @q_property {Number}
     */
    // Local patch (web/android): frame scale factor of the UI controls
    // (1.25 on the mobile/wasm build where the base font is 15px, 1.0 desktop)
    Q_PROPERTY(qreal uiScale READ uiScale NOTIFY themeChanged)

    // internal
    Q_PROPERTY(int flickableMaxVelocity READ flickableMaxVelocity CONSTANT)

    Q_PROPERTY(int tooltipDelay READ tooltipDelay CONSTANT)

public:

    GlobalInject<ui::IUiConfiguration> configuration;

public:
    ThemeApi(IApiEngine* e);
    ~ThemeApi();

    void init();
    void update();

    bool isDark() const;

    QColor backgroundPrimaryColor() const;
    QColor backgroundSecondaryColor() const;
    QColor backgroundTertiaryColor() const;
    QColor backgroundQuarternaryColor() const;
    QColor popupBackgroundColor() const;
    QColor textFieldColor() const;
    QColor accentColor() const;
    QColor strokeColor() const;
    QColor buttonColor() const;
    QColor fontPrimaryColor() const;
    QColor fontSecondaryColor() const;
    QColor linkColor() const;
    QColor focusColor() const;

    QFont bodyFont() const;
    QFont bodyBoldFont() const;
    QFont largeBodyFont() const;
    QFont largeBodyBoldFont() const;
    QFont tabFont() const;
    QFont tabBoldFont() const;
    QFont headerFont() const;
    QFont headerBoldFont() const;
    QFont titleBoldFont() const;

    QFont iconsFont() const;
    QFont toolbarIconsFont() const;
    QFont musicalFont() const;
    QFont musicalTextFont() const;

    QFont defaultFont() const;

    qreal defaultButtonSize() const;
    qreal uiScale() const;
    qreal borderWidth() const;
    qreal navCtrlBorderWidth() const;
    qreal accentOpacityNormal() const;
    qreal accentOpacityHover() const;
    qreal accentOpacityHit() const;

    qreal buttonOpacityNormal() const;
    qreal buttonOpacityHover() const;
    qreal buttonOpacityHit() const;

    qreal itemOpacityDisabled() const;

    int flickableMaxVelocity() const;

    int tooltipDelay() const;

    QVariantMap extra() const;

signals:
    void themeChanged();

private:

    void initThemeValues();

    void initUiFonts();
    void initIconsFont();
    void initMusicalFont();
    void initMusicalTextFont();

    void setupUiFonts();
    void setupIconsFont();
    void setupMusicFont();
    void setupMusicTextFont();

    void calculateDefaultButtonSize();

    void setupWidgetTheme();

    void notifyAboutThemeChanged();

    QFont m_bodyFont;
    QFont m_bodyBoldFont;
    QFont m_largeBodyFont;
    QFont m_largeBodyBoldFont;
    QFont m_tabFont;
    QFont m_tabBoldFont;
    QFont m_headerFont;
    QFont m_headerBoldFont;
    QFont m_titleBoldFont;
    QFont m_iconsFont;
    QFont m_toolbarIconsFont;
    QFont m_musicalFont;
    QFont m_musicalTextFont;
    QFont m_defaultFont;

    QColor m_backgroundPrimaryColor;
    QColor m_backgroundSecondaryColor;
    QColor m_backgroundTertiaryColor;
    QColor m_backgroundQuarternaryColor;
    QColor m_popupBackgroundColor;
    QColor m_textFieldColor;
    QColor m_accentColor;
    QColor m_strokeColor;
    QColor m_buttonColor;
    QColor m_fontPrimaryColor;
    QColor m_fontSecondaryColor;
    QColor m_linkColor;
    QColor m_focusColor;

    QVariantMap m_extra;

    qreal m_defaultButtonSize = 0;
    qreal m_borderWidth = 0;
    qreal m_navCtrlBorderWidth = 0;
    qreal m_accentOpacityNormal = 0;
    qreal m_accentOpacityHover = 0;
    qreal m_accentOpacityHit = 0;
    qreal m_buttonOpacityNormal = 0;
    qreal m_buttonOpacityHover = 0;
    qreal m_buttonOpacityHit = 0;
    qreal m_itemOpacityDisabled = 0;

    ProxyStyle* m_style = nullptr;
};

class ProxyStyle : public QProxyStyle
{
public:
    ProxyStyle(ThemeApi* t);

    void polish(QWidget* widget) override;
    void unpolish(QWidget* widget) override;

    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const override;
    void drawComplexControl(ComplexControl control, const QStyleOptionComplex* option, QPainter* painter,
                            const QWidget* widget = nullptr) const override;
    QRect subControlRect(QStyle::ComplexControl control, const QStyleOptionComplex* option, QStyle::SubControl subControl,
                         const QWidget* widget = nullptr) const override;
    int pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const override;
    QSize sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& contentsSize,
                           const QWidget* widget = nullptr) const override;
    QIcon standardIcon(QStyle::StandardPixmap standardIcon, const QStyleOption* option = nullptr,
                       const QWidget* widget = nullptr) const override;
    int styleHint(StyleHint hint, const QStyleOption* option = nullptr, const QWidget* widget = nullptr,
                  QStyleHintReturn* returnData = nullptr) const override;
private:
    struct StyleState {
        bool enabled = false;
        bool hovered = false;
        bool pressed = false;
        bool focused = false;
    };

    void drawButtonBackground(QPainter* painter, const QRect& rect, const StyleState& styleState, bool accentButton, bool flat,
                              const QColor& defaultBackground) const;
    void drawCheckboxIndicator(QPainter* painter, const QRect& rect, const StyleState& styleState, bool checked, bool indeterminate,
                               bool inMenu) const;
    void drawRadioButtonIndicator(QPainter* painter, const QRect& rect, const StyleState& styleState, bool selected) const;
    void drawLineEditBackground(QPainter* painter, const QRect& rect, const StyleState& styleState, bool editing) const;
    void drawIndicatorIcon(QPainter* painter, const QRect& rect, const StyleState& styleState, QStyle::PrimitiveElement element) const;
    void drawViewItemBackground(QPainter* painter, const QRect& rect, const StyleState& styleState, bool selected) const;
    void drawToolbarGrip(QPainter* painter, const QRect& rect, bool horizontal) const;

    ThemeApi* m_theme = nullptr;
};
}
