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
#include "notationviewbase.h"

#include "global/realfn.h"

#include "engraving/dom/masterscore.h"
#include "engraving/dom/page.h"

#include "../imasternotation.h"
#include "../inotationautomation.h"
#include "../inotationelements.h"
#include "../inotationpainting.h"
#include "../inotationstyle.h"
#include "inotationviewstate.h"
#include "internal/notationviewinputcontroller.h"

#include "log.h"

using namespace muse;
using namespace muse::draw;
using namespace mu::notation;
using namespace mu::engraving;

NotationViewBase::NotationViewBase(const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx)
{
}

NotationViewBase::NotationViewBase(const muse::Contextable::GetContext& getContext)
    : muse::Contextable(getContext)
{
}

NotationViewBase::~NotationViewBase()
{
    if (m_viewInputController) {
        m_viewInputController->deinit();
    }

    if (m_viewController) {
        m_viewController->deinit();
    }

    setNotation(nullptr);
}

void NotationViewBase::init()
{
    if (m_viewController) {
        return;
    }

    m_viewController = std::make_unique<NotationViewController>(this, iocContext());
    m_viewController->setReadonly(m_readonly);
    m_viewController->init();

    m_viewInputController = std::make_unique<NotationViewInputController>(this, m_viewController.get(), iocContext());
    m_viewInputController->init();

    // The look of the notation
    notationViewConfiguration()->foregroundChanged().onNotify(this, [this]() {
        scheduleRedraw();
    });

    notationViewConfiguration()->notationColorChanged().onNotify(this, [this]() {
        scheduleRedraw();
    });

    engravingConfiguration()->selectionColorChanged().onReceive(this, [this](voice_idx_t, const Color&) {
        scheduleRedraw();
    });

    engravingConfiguration()->formattingColorChanged().onReceive(this, [this](const Color&) {
        scheduleRedraw();
    });

    engravingConfiguration()->invisibleColorChanged().onReceive(this, [this](const Color&) {
        scheduleRedraw();
    });

    engravingConfiguration()->unlinkedColorChanged().onReceive(this, [this](const Color&) {
        scheduleRedraw();
    });

    engravingConfiguration()->debuggingOptionsChanged().onNotify(this, [this]() {
        scheduleRedraw();
    });
}

NotationViewController* NotationViewBase::viewController() const
{
    return m_viewController.get();
}

NotationViewInputController* NotationViewBase::viewInputController() const
{
    return m_viewInputController.get();
}

INotationPtr NotationViewBase::notation() const
{
    return m_notation;
}

void NotationViewBase::setNotation(INotationPtr notation)
{
    if (m_notation) {
        unsubscribeFromNotation();
        if (!readonly()) {
            m_notation->interaction()->setGetViewRectFunc(nullptr);
        }
    }

    m_notation = notation;
    updateContent();

    onNotationSet();

    if (m_notation) {
        subscribeToNotation();

        if (viewport().isValid() && !m_notation->viewState()->isMatrixInited()) {
            initZoomAndCanvasPosition();
        }

        if (publishMode()) {
            m_notation->painting()->setViewMode(ViewMode::PAGE);
        } else {
            m_notation->painting()->setViewMode(m_notation->viewState()->viewMode());
        }

        if (!readonly()) {
            m_notation->interaction()->setGetViewRectFunc([this]() -> RectF {
                return viewport();
            });
        }

        // The view mode changes the layout, and the subscriptions below that keep the content up to date are not installed yet
        updateContent();
    }

    updatePreviousScrollPositions();

    m_notationChanged.notify();
}

muse::async::Notification NotationViewBase::notationChanged() const
{
    return m_notationChanged;
}

bool NotationViewBase::syncMatrixWithViewState() const
{
    return m_syncMatrixWithViewState;
}

void NotationViewBase::setSyncMatrixWithViewState(bool sync)
{
    if (m_syncMatrixWithViewState == sync) {
        return;
    }

    m_syncMatrixWithViewState = sync;

    if (!m_notation) {
        return;
    }

    if (sync) {
        subscribeToViewStateMatrix();
    } else {
        m_notation->viewState()->matrixChanged().disconnect(this);
    }
}

void NotationViewBase::subscribeToViewStateMatrix()
{
    m_isLocalMatrixUpdate = true;
    setMatrix(m_notation->viewState()->matrix());
    m_isLocalMatrixUpdate = false;

    m_notation->viewState()->matrixChanged().onReceive(this, [this](const Transform& matrix, const void* sender) {
        if (sender != this) {
            m_isLocalMatrixUpdate = true;
            setMatrix(matrix);
            m_isLocalMatrixUpdate = false;
        }
    });
}

void NotationViewBase::onNotationSet()
{
}

void NotationViewBase::subscribeToNotation()
{
    if (m_syncMatrixWithViewState) {
        subscribeToViewStateMatrix();
    }

    m_notation->notationChanged().onReceive(this, [this](const RectF& logicRect) {
        updateContent();
        m_cachedPage = nullptr;
        onNotationChanged(logicRect);
    });

    // Layout may delete the cached page before notationChanged is sent
    m_notation->elements()->msScore()->changesChannel().onReceive(this, [this](const ScoreChanges&) {
        updateContent();
        m_cachedPage = nullptr;
        onScoreChanged();
    });

    m_notation->interaction()->selectionChanged().onNotify(this, [this]() {
        scheduleRedraw();
    });

    m_notation->interaction()->showItemRequested().onReceive(this, [this](const INotationInteraction::ShowItemRequest& request) {
        onShowItemRequested(request);
    });

    m_notation->viewModeChanged().onNotify(this, [this]() {
        ensureViewportInsideScrollableArea();
    });
}

void NotationViewBase::unsubscribeFromNotation()
{
    m_cachedPage = nullptr;

    m_notation->viewState()->matrixChanged().disconnect(this);
    m_notation->notationChanged().disconnect(this);
    m_notation->elements()->msScore()->changesChannel().disconnect(this);
    m_notation->interaction()->selectionChanged().disconnect(this);
    m_notation->interaction()->showItemRequested().disconnect(this);
    m_notation->viewModeChanged().disconnect(this);
    m_notation->interaction()->setGetViewRectFunc(nullptr);
}

void NotationViewBase::onNotationChanged(const RectF& logicRect)
{
    scheduleRedraw(logicRect.isValid() ? fromLogical(logicRect) : RectF());
}

void NotationViewBase::onScoreChanged()
{
}

Pixmap NotationViewBase::foregroundWallpaper() const
{
    return Pixmap();
}

bool NotationViewBase::readonly() const
{
    return m_readonly;
}

void NotationViewBase::setReadonly(bool readonly)
{
    if (m_readonly == readonly) {
        return;
    }

    m_readonly = readonly;

    if (m_viewController) {
        m_viewController->setReadonly(readonly);
    }

    onReadonlyChanged();
}

void NotationViewBase::onReadonlyChanged()
{
}

bool NotationViewBase::publishMode() const
{
    return m_publishMode;
}

void NotationViewBase::setPublishMode(bool publishMode)
{
    if (m_publishMode == publishMode) {
        return;
    }

    m_publishMode = publishMode;
    onPublishModeChanged();
}

void NotationViewBase::onPublishModeChanged()
{
}

// Paint

void NotationViewBase::paintView(Painter* painter, const RectF& viewRect)
{
    TRACEFUNC;

    if (!m_notation || isViewSizeEmpty()) {
        return;
    }

    const double guiScaling = notationContextConfiguration()->guiScaling();
    Transform guiScalingCompensation;
    guiScalingCompensation.scale(guiScaling, guiScaling);

    painter->setWorldTransform(m_transform.matrix() * guiScalingCompensation);

    paintNotation(painter, viewRect);
}

void NotationViewBase::paintNotation(Painter* painter, const RectF& viewRect)
{
    if (!m_notation) {
        return;
    }

    INotationPainting::ViewOptions viewOpt;
    viewOpt.frameRect = toLogical(viewRect);
    viewOpt.isPrinting = m_publishMode || m_readonly;
    viewOpt.isAutomation = m_notation->masterNotation()->automation()->isAutomationModeEnabled();
    viewOpt.pageWallpaper = foregroundWallpaper();
    viewOpt.isPaintInteraction = false;
    m_notation->painting()->paintView(painter, viewOpt);
}

// Showing the elements

void NotationViewBase::onShowItemRequested(const INotationInteraction::ShowItemRequest& request)
{
    IF_ASSERT_FAILED(request.item) {
        return;
    }

    RectF viewRect = viewport();

    RectF showRect = request.showRect;
    RectF itemBoundingRect = request.item->canvasBoundingRect();

    if (viewRect.width() < showRect.width()) {
        showRect.setLeft(itemBoundingRect.x());
        showRect.setWidth(itemBoundingRect.width());
    }

    if (viewRect.height() < showRect.height()) {
        showRect.setTop(itemBoundingRect.y());
        showRect.setHeight(itemBoundingRect.height());
    }

    adjustCanvasPosition(showRect);
}

bool NotationViewBase::adjustCanvasPosition(const RectF& logicRect, bool adjustVertically)
{
    TRACEFUNC;

    if (!m_notation) {
        return false;
    }

    RectF viewRect = viewport();
    PointF pos = viewRect.topLeft();

    // The left side covered by the scene (e.g. the continuous panel) is not visible
    const double panelWidth = m_leftInset;
    viewRect.adjust(panelWidth, 0, 0, 0);

    double viewArea = viewRect.width() * viewRect.height();
    double logicRectArea = logicRect.width() * logicRect.height();

    if (viewArea < logicRectArea) {
        return false;
    }

    if (viewRect.contains(logicRect)) {
        return false;
    }

    constexpr int BORDER_SPACING_RATIO = 3;

    double _spatium = m_notation->style()->styleValue(StyleId::spatium).toDouble();
    double border = _spatium * BORDER_SPACING_RATIO;
    double _scale = currentScaling();
    if (muse::RealIsNull(_scale)) {
        _scale = 1;
    }

    PointF oldPos = pos;

    RectF showRect = logicRect;
    const SizeF viewSize = this->viewSize();

    if (showRect.left() < viewRect.left()) {
        pos.setX(showRect.left() - border - panelWidth);
    } else if (showRect.left() > viewRect.right()) {
        pos.setX(showRect.right() - viewSize.width() / _scale + border);
    } else if (viewRect.width() >= showRect.width() && showRect.right() > viewRect.right()) {
        pos.setX(showRect.left() - border - panelWidth);
    }

    if (adjustVertically) {
        if (showRect.top() < viewRect.top() && showRect.bottom() < viewRect.bottom()) {
            pos.setY(showRect.top() - border);
        } else if (showRect.top() > viewRect.bottom()) {
            pos.setY(showRect.bottom() - viewSize.height() / _scale + border);
        } else if (viewRect.height() >= showRect.height() && showRect.bottom() > viewRect.bottom()) {
            pos.setY(showRect.top() - border);
        }
    }

    pos = alignToCurrentPageBorder(showRect, pos);

    if (pos == oldPos) {
        return false;
    }

    return moveCanvasToPosition(pos);
}

double NotationViewBase::leftInset() const
{
    return m_leftInset;
}

void NotationViewBase::setLeftInset(double inset)
{
    m_leftInset = inset;
}

const Page* NotationViewBase::pageByPoint(const PointF& point) const
{
    if (m_cachedPage) {
        const RectF r = m_cachedPage->ldata()->bbox().translated(m_cachedPage->pos());
        if (r.contains(point)) {
            return m_cachedPage;
        }
    }

    m_cachedPage = m_notation ? m_notation->elements()->pageByPoint(point) : nullptr;

    return m_cachedPage;
}

PointF NotationViewBase::alignToCurrentPageBorder(const RectF& showRect, const PointF& pos) const
{
    TRACEFUNC;

    PointF result = pos;
    const Page* page = pageByPoint(showRect.topLeft());
    if (!page) {
        return result;
    }

    RectF viewRect = viewport();

    if (result.x() < page->x() || viewRect.width() >= page->width()) {
        result.setX(page->x());
    } else if (viewRect.width() < page->width() && viewRect.width() + pos.x() > page->width() + page->x()) {
        result.setX((page->width() + page->x()) - viewRect.width());
    }
    if (result.y() < page->y() || viewRect.height() >= page->height()) {
        result.setY(page->y());
    } else if (viewRect.height() < page->height() && viewRect.height() + pos.y() > page->height() + page->y()) {
        result.setY((page->height() + page->y()) - viewRect.height());
    }

    return result;
}

// The geometry and the matrix
void NotationViewBase::setViewSize(const SizeF& size)
{
    m_transform.setViewSize(size);

    if (!notation()) {
        return;
    }

    adjustToViewSize();
}

SizeF NotationViewBase::viewSize() const
{
    return m_transform.viewSize();
}

void NotationViewBase::adjustToViewSize()
{
    TRACEFUNC;

    if (!m_notation) {
        return;
    }

    if (viewport().isValid()) {
        if (!m_notation->viewState()->isMatrixInited()) {
            initZoomAndPosition();
        } else if (m_viewController) {
            m_viewController->updateZoomAfterSizeChange();
        }
    }

    ensureViewportInsideScrollableArea();

    scheduleRedraw();
}

void NotationViewBase::initZoomAndPosition()
{
    initZoomAndCanvasPosition();
}

void NotationViewBase::initZoomAndCanvasPosition()
{
    if (m_notation && m_viewController && !m_notation->viewState()->isMatrixInited()) {
        m_viewController->initZoom();
        m_viewController->initCanvasPos();
    }
}

bool NotationViewBase::isViewSizeEmpty() const
{
    const SizeF viewSize = this->viewSize();
    return viewSize.isNull();
}

void NotationViewBase::setScrollAreaLimited(bool limited)
{
    m_transform.setScrollAreaLimited(limited);
    updatePreviousScrollPositions();
}

PointF NotationViewBase::viewportTopLeft() const
{
    return m_transform.viewportTopLeft();
}

RectF NotationViewBase::viewport() const
{
    return m_transform.viewport();
}

const ViewTransform& NotationViewBase::viewTransform() const
{
    return m_transform;
}

RectF NotationViewBase::notationContentRect() const
{
    TRACEFUNC;

    if (!m_notation) {
        return RectF();
    }

    RectF result;
    for (const Page* page: m_notation->elements()->pages()) {
        result.unite(page->ldata()->bbox().translated(page->pos()));
    }

    return result;
}

void NotationViewBase::updateContent()
{
    m_transform.setContentRect(notationContentRect());
    updatePreviousScrollPositions();
}

PointF NotationViewBase::toLogical(const PointF& point) const
{
    return m_transform.toLogical(point);
}

RectF NotationViewBase::toLogical(const RectF& rect) const
{
    return m_transform.toLogical(rect);
}

PointF NotationViewBase::fromLogical(const PointF& point) const
{
    return m_transform.fromLogical(point);
}

RectF NotationViewBase::fromLogical(const RectF& rect) const
{
    return m_transform.fromLogical(rect);
}

void NotationViewBase::zoomIn()
{
    if (m_viewController) {
        m_viewController->zoomIn();
    }
}

void NotationViewBase::zoomOut()
{
    if (m_viewController) {
        m_viewController->zoomOut();
    }
}

double NotationViewBase::currentScaling() const
{
    return m_transform.scaling();
}

void NotationViewBase::setScaling(double scaling, const PointF& pos, bool overrideZoomType)
{
    TRACEFUNC;

    if (!m_notation) {
        return;
    }

    Transform oldMatrix = m_transform.matrix();
    if (m_transform.setScaling(scaling, pos)) {
        onMatrixChanged(oldMatrix, m_transform.matrix(), overrideZoomType);
        m_scalingChanged.notify();
    }
}

void NotationViewBase::scrollHorizontal(double position)
{
    TRACEFUNC;

    double scrollStep = position - m_previousHorizontalScrollPosition;
    if (RealIsNull(scrollStep)) {
        return;
    }

    double dx = m_transform.horizontalScrollableSize() * scrollStep;
    moveCanvasHorizontal(-dx);
}

void NotationViewBase::scrollVertical(double position)
{
    TRACEFUNC;

    double scrollStep = position - m_previousVerticalScrollPosition;
    if (RealIsNull(scrollStep)) {
        return;
    }

    double dy = m_transform.verticalScrollableSize() * scrollStep;
    moveCanvasVertical(-dy);
}

void NotationViewBase::updatePreviousScrollPositions()
{
    m_previousHorizontalScrollPosition = m_transform.startHorizontalScrollPosition();
    m_previousVerticalScrollPosition = m_transform.startVerticalScrollPosition();
}

bool NotationViewBase::moveCanvas(double dx, double dy)
{
    TRACEFUNC;

    if (!m_notation) {
        return false;
    }

    Transform oldMatrix = m_transform.matrix();
    if (!m_transform.moveCanvas(dx, dy)) {
        return false;
    }

    onMatrixChanged(oldMatrix, m_transform.matrix(), false);
    onCanvasMoved();
    m_canvasMoved.notify();

    return true;
}

void NotationViewBase::moveCanvasHorizontal(double dx)
{
    moveCanvas(dx, 0);
}

void NotationViewBase::moveCanvasVertical(double dy)
{
    moveCanvas(0, dy);
}

void NotationViewBase::setMatrix(const Transform& matrix)
{
    if (m_transform.matrix() == matrix) {
        return;
    }

    Transform oldMatrix = m_transform.matrix();
    m_transform.setMatrix(matrix);

    // If `ensureViewportInsideScrollableArea` returns true, it has already
    // notified about matrix changed, so no need to do it again.
    if (ensureViewportInsideScrollableArea()) {
        return;
    }

    onMatrixChanged(oldMatrix, m_transform.matrix(), false);
}

void NotationViewBase::resetMatrix()
{
    // The reset is local to the view (e.g. its teardown): the saved matrix of the notation is kept
    Transform oldMatrix = m_transform.matrix();
    m_transform.reset();
    m_isLocalMatrixUpdate = true;
    onMatrixChanged(oldMatrix, m_transform.matrix(), false);
    m_isLocalMatrixUpdate = false;
}

bool NotationViewBase::moveCanvasToPosition(const PointF& logicPos)
{
    TRACEFUNC;

    Transform oldMatrix = m_transform.matrix();
    if (m_notation && m_transform.moveCanvasToPosition(logicPos)) {
        onMatrixChanged(oldMatrix, m_transform.matrix(), false);
        return true;
    }

    return false;
}

void NotationViewBase::moveCanvasToCenter()
{
    TRACEFUNC;

    if (isViewSizeEmpty() || !m_notation) {
        return;
    }

    Transform oldMatrix = m_transform.matrix();
    if (m_transform.moveCanvasToCenter()) {
        onMatrixChanged(oldMatrix, m_transform.matrix(), false);
    }
}

bool NotationViewBase::ensureViewportInsideScrollableArea()
{
    TRACEFUNC;

    if (!m_notation) {
        return false;
    }

    Transform oldMatrix = m_transform.matrix();
    if (!m_transform.ensureViewportInsideScrollableArea()) {
        return false;
    }

    onMatrixChanged(oldMatrix, m_transform.matrix(), false);
    return true;
}

muse::async::Notification NotationViewBase::viewMatrixChanged() const
{
    return m_matrixChanged;
}

muse::async::Notification NotationViewBase::canvasMoved() const
{
    return m_canvasMoved;
}

muse::async::Notification NotationViewBase::scalingChanged() const
{
    return m_scalingChanged;
}

void NotationViewBase::onMatrixChanged(const Transform&, const Transform& newMatrix, bool overrideZoomType)
{
    if (m_syncMatrixWithViewState && !m_isLocalMatrixUpdate && m_notation) {
        m_notation->viewState()->setMatrix(newMatrix, this);

        if (overrideZoomType) {
            m_notation->viewState()->setZoomType(ZoomType::Percentage);
        }
    }

    updatePreviousScrollPositions();

    scheduleRedraw();

    m_matrixChanged.notify();
}

void NotationViewBase::onCanvasMoved()
{
}

// The host

void NotationViewBase::scheduleRedraw(const RectF&)
{
}
