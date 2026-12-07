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

#include <qqmlintegration.h>

#include "uicomponents/qml/Muse/UiComponents/quickpaintedview.h"

#include "modularity/ioc.h"
#include "notation/view/inotationviewconfiguration.h"
#include "notation/view/notationviewbase.h"
#include "notationscene/inotationsceneconfiguration.h"
#include "notationscene/internal/wallpaperloader.h"
#include "project/iprojectsession.h"
#include "ui/iuiconfiguration.h"

namespace mu::notation {
//! NOTE The view of the notation on the desktop (QtQuick): the score without the controls and the editing
//! (e.g. the navigator, the preview of the template). It is scrolled and zoomed by the wheel, the pinch and the dragging of the canvas.
//! The main view of the notation is the scene (NotationScene)
class NotationView : public muse::uicomponents::QuickPaintedView, public NotationViewBase
{
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(qreal startHorizontalScrollPosition READ startHorizontalScrollPosition NOTIFY horizontalScrollChanged)
    Q_PROPERTY(qreal horizontalScrollbarSize READ horizontalScrollbarSize NOTIFY horizontalScrollChanged)
    Q_PROPERTY(qreal startVerticalScrollPosition READ startVerticalScrollPosition NOTIFY verticalScrollChanged)
    Q_PROPERTY(qreal verticalScrollbarSize READ verticalScrollbarSize NOTIFY verticalScrollChanged)

    Q_PROPERTY(QVariant matrix READ matrix NOTIFY matrixChanged)
    Q_PROPERTY(QRectF viewport READ viewport_property NOTIFY viewportChanged)

    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;
    muse::GlobalInject<INotationSceneConfiguration> configuration;
    muse::GlobalInject<muse::ui::IUiConfiguration> uiConfiguration;
    muse::ContextInject<project::IProjectSession> projectSession = { this };

public:
    explicit NotationView(QQuickItem* parent = nullptr);

    Q_INVOKABLE void load();

    Q_INVOKABLE void scrollHorizontal(qreal position);
    Q_INVOKABLE void scrollVertical(qreal position);

    Q_INVOKABLE void zoomIn();
    Q_INVOKABLE void zoomOut();

    Q_INVOKABLE bool moveCanvas(double dx, double dy) override;

    Q_INVOKABLE void pinchToZoom(qreal scaleFactor, const QPointF& pos);

    qreal startHorizontalScrollPosition() const;
    qreal horizontalScrollbarSize() const;
    qreal startVerticalScrollPosition() const;
    qreal verticalScrollbarSize() const;

    QVariant matrix() const;
    QRectF viewport_property() const;

    // NotationViewBase: the platform part
    void scheduleRedraw(const muse::RectF& rect = muse::RectF()) override;

signals:
    void horizontalScrollChanged();
    void verticalScrollChanged();

    void backgroundColorChanged(QColor color);
    void matrixChanged();
    void viewportChanged();

protected:
    void paint(QPainter* painter) override;

    //! NOTE By default the view shows the current notation of the project
    virtual void onNotationSetup();

    virtual void onLoadNotation(INotationPtr notation);
    virtual void onUnloadNotation(INotationPtr notation);

    bool isInited() const;

    // NotationViewBase
    //! NOTE The view keeps the zoom it has, the main view inits the zoom of the notation
    void initZoomAndPosition() override;
    void onMatrixChanged(const muse::draw::Transform& oldMatrix, const muse::draw::Transform& newMatrix, bool overrideZoomType) override;
    muse::draw::Pixmap foregroundWallpaper() const override;

    // Input: the canvas is dragged by the pointer, scrolled and zoomed by the wheel
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

protected slots:
    virtual void onViewSizeChanged();

private:
    void onCurrentNotationChanged();

    void initBackground();
    void paintBackground(const muse::RectF& rect, muse::draw::Painter* painter);

    muse::RectF correctDrawRect(const muse::RectF& rect) const;

    WallpaperLoader m_backgroundWallpaperLoader;
    mutable WallpaperLoader m_foregroundWallpaperLoader; // the cache, the view asks for the wallpaper in a const method

    qreal m_previousVerticalScrollPosition = 0;
    qreal m_previousHorizontalScrollPosition = 0;

    //! NOTE The dragging of the canvas: the logical point under the pointer stays under it
    bool m_isPointerPressed = false;
    bool m_isCanvasDragged = false;
    muse::PointF m_pressPosition;
    muse::PointF m_logicalPressPosition;
};
}
