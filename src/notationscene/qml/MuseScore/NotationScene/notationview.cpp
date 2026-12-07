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

#include "notationview.h"

#include <QPainter>

#include "notation/inotationpainting.h"
#include "notation/inotationviewstate.h"

#include "notationscene/internal/qt/qtconvert.h"

#include "log.h"

using namespace mu::notation;
using namespace muse;
using namespace muse::draw;

NotationView::NotationView(QQuickItem* parent)
    : muse::uicomponents::QuickPaintedView(parent), NotationViewBase(muse::iocCtxForQmlObject(this))
{
    setFlag(ItemHasContents, true);
    setAcceptedMouseButtons(Qt::AllButtons);

    // Must be connected before the handlers of the size change, they use the size of the transform
    connect(this, &QQuickPaintedItem::widthChanged, this, [this]() {
        setViewSize(SizeF(width(), height()));
    });
    connect(this, &QQuickPaintedItem::heightChanged, this, [this]() {
        setViewSize(SizeF(width(), height()));
    });

    connect(this, &QQuickPaintedItem::widthChanged, this, &NotationView::onViewSizeChanged);
    connect(this, &QQuickPaintedItem::heightChanged, this, &NotationView::onViewSizeChanged);

    connect(this, &NotationView::horizontalScrollChanged, [this]() {
        m_previousHorizontalScrollPosition = startHorizontalScrollPosition();
    });

    connect(this, &NotationView::verticalScrollChanged, [this]() {
        m_previousVerticalScrollPosition = startVerticalScrollPosition();
    });
}

void NotationView::load()
{
    TRACEFUNC;

    init();

    // Before the notation is loaded: the matrix is set with the constraints of the scrollable area
    setScrollAreaLimited(configuration()->isLimitCanvasScrollArea());

    onNotationSetup();

    initBackground();

    configuration()->isLimitCanvasScrollAreaChanged().onNotify(this, [this]() {
        setScrollAreaLimited(configuration()->isLimitCanvasScrollArea());
        ensureViewportInsideScrollableArea();

        emit horizontalScrollChanged();
        emit verticalScrollChanged();
        emit viewportChanged();
    }, async::Asyncable::Mode::SetReplace);

    uiConfiguration()->currentThemeChanged().onNotify(this, [this]() {
        scheduleRedraw();
    }, async::Asyncable::Mode::SetReplace);

    scheduleRedraw();
}

void NotationView::initBackground()
{
    emit backgroundColorChanged(notationViewConfiguration()->backgroundColor().toQColor());

    notationViewConfiguration()->backgroundChanged().onNotify(this, [this]() {
        emit backgroundColorChanged(notationViewConfiguration()->backgroundColor().toQColor());
        scheduleRedraw();
    }, async::Asyncable::Mode::SetReplace);
}

void NotationView::onNotationSetup()
{
    TRACEFUNC;

    onCurrentNotationChanged();

    projectSession()->currentNotationChanged().onNotify(this, [this]() {
        onCurrentNotationChanged();
    }, async::Asyncable::Mode::SetReplace);
}

void NotationView::onCurrentNotationChanged()
{
    TRACEFUNC;

    if (notation()) {
        onUnloadNotation(notation());
    }

    setNotation(projectSession()->currentNotation());

    if (!notation()) {
        return;
    }

    onLoadNotation(notation());
}

void NotationView::onLoadNotation(INotationPtr)
{
    if (viewport().isValid() && !notation()->viewState()->isMatrixInited()) {
        initZoomAndPosition();
    }

    notation()->painting()->setViewMode(notation()->viewState()->viewMode());

    // The view mode changes the layout
    updateContent();

    scheduleRedraw();

    emit horizontalScrollChanged();
    emit verticalScrollChanged();
    emit viewportChanged();
}

void NotationView::onUnloadNotation(INotationPtr)
{
}

void NotationView::initZoomAndPosition()
{
}

void NotationView::onMatrixChanged(const Transform& oldMatrix, const Transform& newMatrix, bool overrideZoomType)
{
    NotationViewBase::onMatrixChanged(oldMatrix, newMatrix, overrideZoomType);

    emit horizontalScrollChanged();
    emit verticalScrollChanged();
    emit matrixChanged();
    emit viewportChanged();
}

void NotationView::onViewSizeChanged()
{
    TRACEFUNC;

    if (!notation()) {
        return;
    }

    adjustToViewSize();

    emit horizontalScrollChanged();
    emit verticalScrollChanged();
    emit viewportChanged();
}

bool NotationView::isInited() const
{
    if (qFuzzyIsNull(width()) || qFuzzyIsNull(height())) {
        return false;
    }

    return notation() != nullptr;
}

// Scrolling and zoom

void NotationView::scrollHorizontal(qreal position)
{
    TRACEFUNC;

    qreal scrollStep = position - m_previousHorizontalScrollPosition;
    if (qFuzzyIsNull(scrollStep)) {
        return;
    }

    qreal dx = viewTransform().horizontalScrollableSize() * scrollStep;
    moveCanvasHorizontal(-dx);
}

void NotationView::scrollVertical(qreal position)
{
    TRACEFUNC;

    qreal scrollStep = position - m_previousVerticalScrollPosition;
    if (qFuzzyIsNull(scrollStep)) {
        return;
    }

    qreal dy = viewTransform().verticalScrollableSize() * scrollStep;
    moveCanvasVertical(-dy);
}

void NotationView::zoomIn()
{
    if (viewController()) {
        viewController()->zoomIn();
    }
}

void NotationView::zoomOut()
{
    if (viewController()) {
        viewController()->zoomOut();
    }
}

bool NotationView::moveCanvas(double dx, double dy)
{
    return NotationViewBase::moveCanvas(dx, dy);
}

void NotationView::pinchToZoom(qreal scaleFactor, const QPointF& pos)
{
    if (isInited() && viewController()) {
        viewController()->scaleBy(scaleFactor, PointF::fromQPointF(pos));
    }
}

qreal NotationView::startHorizontalScrollPosition() const
{
    return viewTransform().startHorizontalScrollPosition();
}

qreal NotationView::horizontalScrollbarSize() const
{
    return viewTransform().horizontalScrollbarSize();
}

qreal NotationView::startVerticalScrollPosition() const
{
    return viewTransform().startVerticalScrollPosition();
}

qreal NotationView::verticalScrollbarSize() const
{
    return viewTransform().verticalScrollbarSize();
}

QVariant NotationView::matrix() const
{
    return Transform::toQTransform(viewTransform().matrix());
}

QRectF NotationView::viewport_property() const
{
    return viewport().toQRectF();
}

// Paint

void NotationView::paint(QPainter* qp)
{
    TRACEFUNC;

    RectF rect = RectF::fromQRectF(qp->clipBoundingRect());
    rect = correctDrawRect(rect);

    muse::draw::Painter mup(qp, objectName().toStdString());
    muse::draw::Painter* painter = &mup;

    paintBackground(rect, painter);

    if (!isInited()) {
        return;
    }

    paintView(painter, rect);
}

void NotationView::paintBackground(const RectF& rect, muse::draw::Painter* painter)
{
    TRACEFUNC;

    const muse::draw::Pixmap wallpaper = m_backgroundWallpaperLoader.pixmap(notationViewConfiguration()->backgroundWallpaperPath());

    if (notationViewConfiguration()->backgroundUseColor() || wallpaper.isNull()) {
        painter->fillRect(rect, notationViewConfiguration()->backgroundColor().toQColor());
    } else {
        painter->drawTiledPixmap(rect, wallpaper,
                                 rect.topLeft() - PointF(viewTransform().matrix().m31(), viewTransform().matrix().m32()));
    }
}

Pixmap NotationView::foregroundWallpaper() const
{
    return m_foregroundWallpaperLoader.pixmap(notationViewConfiguration()->foregroundWallpaperPath());
}

void NotationView::scheduleRedraw(const muse::RectF& rect)
{
    muse::RectF redrawRect = correctDrawRect(rect);

    // Convert the floating-point rectangle to an integer QRect for the update() call,
    // ensuring that we cover the entire area of the original rect.
    int left = floor(redrawRect.left());
    int right = ceil(redrawRect.right());
    int top = floor(redrawRect.top());
    int bottom = ceil(redrawRect.bottom());
    QRect updateRect = QRect(left, top, right - left, bottom - top);

    update(updateRect);
}

RectF NotationView::correctDrawRect(const RectF& rect) const
{
    if (!rect.isValid() || rect.isNull()) {
        return RectF(0, 0, width(), height());
    }

    // Compensate for floating point precision issues resulting in occasional
    // thin unpainted lines at the edges of the update rectangle.
    return rect.padded(1);
}

// Input

void NotationView::wheelEvent(QWheelEvent* event)
{
    TRACEFUNC;

    if (isInited() && viewController()) {
        viewController()->wheelEvent(fromQtWheelEvent(event));
    }
}

void NotationView::mousePressEvent(QMouseEvent* event)
{
    if (!isInited()) {
        return;
    }

    m_isPointerPressed = true;
    m_isCanvasDragged = false;
    m_pressPosition = PointF::fromQPointF(event->position());
    m_logicalPressPosition = toLogical(m_pressPosition);
}

void NotationView::mouseMoveEvent(QMouseEvent* event)
{
    if (!isInited() || !m_isPointerPressed) {
        return;
    }

    const PointF position = PointF::fromQPointF(event->position());

    // The canvas is dragged only after a minimum of movement
    if (!m_isCanvasDragged && (position - m_pressPosition).manhattanLength() <= 4) {
        return;
    }

    m_isCanvasDragged = true;

    const PointF logicalDelta = toLogical(position) - m_logicalPressPosition;
    moveCanvas(logicalDelta.x(), logicalDelta.y());
}

void NotationView::mouseReleaseEvent(QMouseEvent*)
{
    m_isPointerPressed = false;
    m_isCanvasDragged = false;
}
