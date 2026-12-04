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
#include "async/notification.h"
#include "modularity/ioc.h"

#include "inotationview.h"
#include "viewtransform.h"

namespace mu::notation {
//! NOTE The base scene of the notation, without a toolkit: the notation, the matrix of the view and its geometry.
//! The host (e.g. the QtQuick item of the desktop, the GL scene of the web) inherits it and overrides
//! the virtual methods where it needs its own behavior: the redraw, the cursor, the menus, the popups...
//! By default they do nothing, so the scene works without a host (e.g. in the tests)
class NotationSceneBase : public INotationView, public muse::Contextable, public muse::async::Asyncable
{
public:
    explicit NotationSceneBase(const muse::modularity::ContextPtr& iocCtx);
    ~NotationSceneBase() override;

    // INotationView
    INotationPtr notation() const override;

    double viewWidth() const override;
    double viewHeight() const override;

    muse::PointF viewportTopLeft() const override;
    muse::RectF notationContentRect() const override;

    muse::PointF toLogical(const muse::PointF& point) const override;
    muse::PointF fromLogical(const muse::PointF& point) const override;
    muse::RectF fromLogical(const muse::RectF& rect) const override;

    double currentScaling() const override;
    void setScaling(double scaling, const muse::PointF& pos, bool overrideZoomType = true) override;

    bool moveCanvas(double dx, double dy) override;
    void moveCanvasHorizontal(double dx) override;
    void moveCanvasVertical(double dy) override;

    void scheduleRedraw(const muse::RectF& viewRect = muse::RectF()) override;

    void setViewCursor(ViewCursor cursor) override;

    void startOutgoingDrag(const OutgoingDrag& drag, const muse::PointF& hotSpot) override;
    bool isOutgoingDragStarted() const override;
    void endOutgoingDrag() override;

    void showContextMenu(engraving::ElementType elementType, const muse::PointF& viewPos) override;
    void hideContextMenu() override;

    void showSearch() override;

    void showElementPopup(engraving::ElementType elementType) override;
    void hideElementPopup(ElementPopupType popupType = ElementPopupType::Undefined) override;
    void toggleElementPopup(engraving::ElementType elementType) override;
    bool isElementPopupOpen(ElementPopupType popupType) const override;
    // -----------------------

    muse::RectF toLogical(const muse::RectF& rect) const;
    muse::RectF viewport() const;

    const ViewTransform& transform() const;

    void setNotation(INotationPtr notation);

    //! NOTE The size of the view, the host sets it
    void setViewSize(const muse::SizeF& size);
    bool isViewSizeEmpty() const;

    void setScrollAreaLimited(bool limited);

    //! NOTE The content of the notation is changed (e.g. after the layout), so the scrollable area is updated
    void updateContent();

    void setMatrix(const muse::draw::Transform& matrix);
    void resetMatrix();
    bool moveCanvasToPosition(const muse::PointF& logicPos);
    void moveCanvasToCenter();
    bool ensureViewportInsideScrollableArea();

    muse::async::Notification matrixChanged() const;

protected:
    //! NOTE Called on every change of the matrix
    virtual void onMatrixChanged(const muse::draw::Transform& oldMatrix, const muse::draw::Transform& newMatrix, bool overrideZoomType);

    //! NOTE The canvas is moved by the user (not by the scene itself, e.g. by the automatic scrolling)
    virtual void onCanvasMoved();

private:
    INotationPtr m_notation;
    ViewTransform m_transform;

    muse::async::Notification m_matrixChanged;
};
}
