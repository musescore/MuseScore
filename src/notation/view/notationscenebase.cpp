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
#include "notationscenebase.h"

#include "global/realfn.h"

#include "engraving/dom/page.h"

#include "engraving/dom/masterscore.h"

#include "../inotationelements.h"
#include "../inotationinteraction.h"
#include "../inotationviewstate.h"

#include "log.h"

using namespace muse;
using namespace muse::draw;
using namespace mu::notation;
using namespace mu::engraving;

NotationSceneBase::NotationSceneBase(const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx)
{
}

NotationSceneBase::~NotationSceneBase()
{
}

INotationPtr NotationSceneBase::notation() const
{
    return m_notation;
}

void NotationSceneBase::setNotation(INotationPtr notation)
{
    if (m_notation) {
        unsubscribeFromNotation();
    }

    m_notation = notation;
    updateContent();

    if (m_notation) {
        subscribeToNotation();
    }
}

void NotationSceneBase::setSyncMatrixWithViewState(bool sync)
{
    m_syncMatrixWithViewState = sync;
}

void NotationSceneBase::subscribeToNotation()
{
    if (m_syncMatrixWithViewState) {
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

    m_notation->notationChanged().onReceive(this, [this](const RectF& logicRect) {
        updateContent();
        onNotationChanged(logicRect);
    });

    // Layout may delete the cached page before notationChanged is sent
    m_notation->elements()->msScore()->changesChannel().onReceive(this, [this](const ScoreChanges&) {
        updateContent();
        onScoreChanged();
    });

    m_notation->interaction()->selectionChanged().onNotify(this, [this]() {
        scheduleRedraw();
    });

    m_notation->viewModeChanged().onNotify(this, [this]() {
        ensureViewportInsideScrollableArea();
    });
}

void NotationSceneBase::unsubscribeFromNotation()
{
    m_notation->viewState()->matrixChanged().disconnect(this);
    m_notation->notationChanged().disconnect(this);
    m_notation->elements()->msScore()->changesChannel().disconnect(this);
    m_notation->interaction()->selectionChanged().disconnect(this);
    m_notation->viewModeChanged().disconnect(this);
}

void NotationSceneBase::onNotationChanged(const RectF& logicRect)
{
    scheduleRedraw(logicRect.isValid() ? fromLogical(logicRect) : RectF());
}

void NotationSceneBase::onScoreChanged()
{
}

double NotationSceneBase::viewWidth() const
{
    return m_transform.viewSize().width();
}

double NotationSceneBase::viewHeight() const
{
    return m_transform.viewSize().height();
}

void NotationSceneBase::setViewSize(const SizeF& size)
{
    m_transform.setViewSize(size);
}

bool NotationSceneBase::isViewSizeEmpty() const
{
    return muse::RealIsNull(viewWidth()) || muse::RealIsNull(viewHeight());
}

void NotationSceneBase::setScrollAreaLimited(bool limited)
{
    m_transform.setScrollAreaLimited(limited);
}

PointF NotationSceneBase::viewportTopLeft() const
{
    return m_transform.viewportTopLeft();
}

RectF NotationSceneBase::viewport() const
{
    return m_transform.viewport();
}

const ViewTransform& NotationSceneBase::transform() const
{
    return m_transform;
}

RectF NotationSceneBase::notationContentRect() const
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

void NotationSceneBase::updateContent()
{
    m_transform.setContentRect(notationContentRect());
}

PointF NotationSceneBase::toLogical(const PointF& point) const
{
    return m_transform.toLogical(point);
}

RectF NotationSceneBase::toLogical(const RectF& rect) const
{
    return m_transform.toLogical(rect);
}

PointF NotationSceneBase::fromLogical(const PointF& point) const
{
    return m_transform.fromLogical(point);
}

RectF NotationSceneBase::fromLogical(const RectF& rect) const
{
    return m_transform.fromLogical(rect);
}

double NotationSceneBase::currentScaling() const
{
    return m_transform.scaling();
}

void NotationSceneBase::setScaling(double scaling, const PointF& pos, bool overrideZoomType)
{
    TRACEFUNC;

    if (!m_notation) {
        return;
    }

    hideElementPopup();

    Transform oldMatrix = m_transform.matrix();
    if (m_transform.setScaling(scaling, pos)) {
        onMatrixChanged(oldMatrix, m_transform.matrix(), overrideZoomType);
    }
}

bool NotationSceneBase::moveCanvas(double dx, double dy)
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

    hideElementPopup();

    return true;
}

void NotationSceneBase::moveCanvasHorizontal(double dx)
{
    moveCanvas(dx, 0);
}

void NotationSceneBase::moveCanvasVertical(double dy)
{
    moveCanvas(0, dy);
}

void NotationSceneBase::setMatrix(const Transform& matrix)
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

void NotationSceneBase::resetMatrix()
{
    Transform oldMatrix = m_transform.matrix();
    m_transform.reset();
    onMatrixChanged(oldMatrix, m_transform.matrix(), false);
}

bool NotationSceneBase::moveCanvasToPosition(const PointF& logicPos)
{
    TRACEFUNC;

    Transform oldMatrix = m_transform.matrix();
    if (m_notation && m_transform.moveCanvasToPosition(logicPos)) {
        onMatrixChanged(oldMatrix, m_transform.matrix(), false);
        return true;
    }

    return false;
}

void NotationSceneBase::moveCanvasToCenter()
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

bool NotationSceneBase::ensureViewportInsideScrollableArea()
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

muse::async::Notification NotationSceneBase::matrixChanged() const
{
    return m_matrixChanged;
}

void NotationSceneBase::onMatrixChanged(const Transform&, const Transform& newMatrix, bool overrideZoomType)
{
    if (m_syncMatrixWithViewState && !m_isLocalMatrixUpdate && m_notation) {
        m_notation->viewState()->setMatrix(newMatrix, this);

        if (overrideZoomType) {
            m_notation->viewState()->setZoomType(ZoomType::Percentage);
        }
    }

    m_matrixChanged.notify();
}

void NotationSceneBase::onCanvasMoved()
{
}

// The host

void NotationSceneBase::scheduleRedraw(const RectF&)
{
}

void NotationSceneBase::setViewCursor(ViewCursor)
{
}

void NotationSceneBase::startOutgoingDrag(const OutgoingDrag&, const PointF&)
{
}

bool NotationSceneBase::isOutgoingDragStarted() const
{
    return false;
}

void NotationSceneBase::endOutgoingDrag()
{
}

void NotationSceneBase::showContextMenu(ElementType, const PointF&)
{
}

void NotationSceneBase::hideContextMenu()
{
}

void NotationSceneBase::showSearch()
{
}

void NotationSceneBase::showElementPopup(ElementType)
{
}

void NotationSceneBase::hideElementPopup(ElementPopupType)
{
}

void NotationSceneBase::toggleElementPopup(ElementType)
{
}

bool NotationSceneBase::isElementPopupOpen(ElementPopupType) const
{
    return false;
}
