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

#include <memory>
#include <optional>

#include "draw/types/pixmap.h"

#include "../inotationcontextconfiguration.h"
#include "../inotationinteraction.h"
#include "inotationview.h"
#include "inotationviewconfiguration.h"
#include "inotationviewinputcontroller.h"
#include "internal/notationviewcontroller.h"
#include "engraving/iengravingconfiguration.h"
#include "viewtransform.h"

namespace mu::engraving {
class Page;
}

namespace mu::notation {
class NotationViewInputController;
//! NOTE The view of the notation, without a toolkit: the score on the screen.
//! It keeps the notation, the matrix of the view and its geometry, the zoom and the scrolling,
//! shows the requested elements and paints the score.
//! The scene (NotationSceneBase) has the view as its member and adds the controls and the overlays over it:
//! they are painted in the matrix of the view, so the zoom and the scrolling of the view are the ones of the whole scene.
//! The scene follows the view by its notifications.
//! The host overrides the virtual methods where it needs its own behavior (e.g. the redraw).
//! By default they do nothing, so the view works without a host (e.g. in the tests)
class NotationViewBase : public INotationView, public muse::Contextable, public muse::async::Asyncable
{
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;
    muse::ContextInject<INotationContextConfiguration> notationContextConfiguration = { this };
    muse::GlobalInject<engraving::IEngravingConfiguration> engravingConfiguration;

public:
    explicit NotationViewBase(const muse::modularity::ContextPtr& iocCtx);

    //! NOTE The context is taken when it is needed (e.g. the QML item gets its context after its constructor)
    explicit NotationViewBase(const muse::Contextable::GetContext& getContext);
    ~NotationViewBase() override;

    //! NOTE Creates the controllers of the view and follows the settings of the look.
    //! The host calls it when the context is available (e.g. the QML item after it is created), the next calls do nothing
    void init();

    // INotationView
    INotationViewController* viewController() const override;
    //! NOTE The input of the view: the scroll, the zoom gesture and the dragging of the canvas
    INotationViewInputController* viewInputController() const;

    INotationPtr notation() const override;
    muse::async::Notification notationChanged() const override;

    //! NOTE The size of the view
    void setViewSize(const muse::SizeF& size) override;
    muse::SizeF viewSize() const override;

    muse::PointF viewportTopLeft() const override;
    muse::RectF notationContentRect() const override;

    muse::PointF toLogical(const muse::PointF& point) const override;
    muse::PointF fromLogical(const muse::PointF& point) const override;
    muse::RectF fromLogical(const muse::RectF& rect) const override;

    void zoomIn();
    void zoomOut();
    double currentScaling() const override;
    void setScaling(double scaling, const muse::PointF& pos, bool overrideZoomType = true) override;
    //! NOTE Scales the view by the factor at the position of the view (e.g. pinch or wheel with Ctrl), within the possible zoom
    void scaleBy(double factor, const muse::PointF& viewPos) override;

    void scrollHorizontal(double position);
    void scrollVertical(double position);

    bool moveCanvas(double dx, double dy) override;
    void moveCanvasHorizontal(double dx) override;
    void moveCanvasVertical(double dy) override;

    //! NOTE Paints the view in its matrix (without the background, it is the host's).
    //! The view paints the score, the scene extends it with the interaction and the controls
    void paintView(muse::draw::Painter* painter, const muse::RectF& viewRect) override;
    void scheduleRedraw(const muse::RectF& viewRect = muse::RectF()) override;
    // -----------------------

    muse::RectF toLogical(const muse::RectF& rect) const;
    muse::RectF viewport() const;

    const ViewTransform& viewTransform() const;

    //! NOTE Sets the notation and follows its changes: the content, the view mode, the selection
    void setNotation(INotationPtr notation);

    //! NOTE The matrix of the view is kept in the view state of the notation (e.g. the main view, not the navigator):
    //! it is restored when the notation is set, and the other views of the notation follow it
    bool syncMatrixWithViewState() const;
    void setSyncMatrixWithViewState(bool sync);

    //! NOTE The view is resized: the first time the zoom and the position are inited, then the zoom of the type
    //! (e.g. the page width) is kept, and the viewport stays inside the scrollable area
    void adjustToViewSize();

    //! NOTE Inits the zoom by the default zoom and moves the canvas to the start, if the matrix of the notation is not inited yet
    void initZoomAndCanvasPosition();
    bool isViewSizeEmpty() const;

    void setScrollAreaLimited(bool limited);

    //! NOTE The readonly or published view paints the notation as printed
    bool readonly() const;
    void setReadonly(bool readonly);
    bool publishMode() const;
    void setPublishMode(bool publishMode);

    //! NOTE The content of the notation is changed (e.g. after the layout), so the scrollable area is updated
    void updateContent();

    void setMatrix(const muse::draw::Transform& matrix);
    void resetMatrix();
    bool moveCanvasToPosition(const muse::PointF& logicPos);
    void moveCanvasToCenter();
    bool ensureViewportInsideScrollableArea();

    //! NOTE Moves the canvas so that the logical rect is visible (aligned to the border of its page), returns true if moved
    bool adjustCanvasPosition(const muse::RectF& logicRect, bool adjustVertically = true);

    muse::async::Notification viewMatrixChanged() const;

    //! NOTE The canvas is moved by the user (not by the view itself, e.g. by the automatic scrolling)
    muse::async::Notification canvasMoved() const;

    //! NOTE The scaling is changed by setScaling (e.g. the zoom of the user)
    muse::async::Notification scalingChanged() const;

    //! NOTE The width of the left side of the view covered by the scene (e.g. the continuous panel), in the logical coordinates.
    //! The area under it is not visible, the canvas is moved so that the shown rect is to the right of it
    double leftInset() const;
    void setLeftInset(double inset);

    //! NOTE The wallpaper of the pages, if the host has one
    virtual muse::draw::Pixmap foregroundWallpaper() const;

    //! NOTE The page at the logical point, cached until the notation is changed
    const engraving::Page* pageByPoint(const muse::PointF& point) const;

    //! NOTE Paints the score, the painter is in the logical coordinates
    void paintNotation(muse::draw::Painter* painter, const muse::RectF& viewRect);

protected:
    //! NOTE The notation is set (or reset), before the view follows it. The override calls the base
    virtual void onNotationSet();

    //! NOTE Follows the notation, it is set. The override calls the base
    virtual void subscribeToNotation();
    virtual void unsubscribeFromNotation();

    //! NOTE Called on every change of the matrix
    virtual void onMatrixChanged(const muse::draw::Transform& oldMatrix, const muse::draw::Transform& newMatrix, bool overrideZoomType);

    //! NOTE The canvas is moved by the user (not by the view itself, e.g. by the automatic scrolling), before canvasMoved is notified
    virtual void onCanvasMoved();

    //! NOTE The notation is changed (the logical rect of the change, or an invalid rect for the whole notation).
    //! By default it schedules the redraw of the changed area
    virtual void onNotationChanged(const muse::RectF& logicRect);

    //! NOTE The score is changed, before the notation is changed (e.g. the layout may delete the pages)
    virtual void onScoreChanged();

    //! NOTE The view gets the notation or the size the first time. By default it inits the zoom and the position
    virtual void initZoomAndPosition();

    //! NOTE The state of the view is changed by its setter (e.g. the host tells its UI)
    virtual void onReadonlyChanged();
    virtual void onPublishModeChanged();

private:
    void subscribeToViewStateMatrix();

    void onShowItemRequested(const INotationInteraction::ShowItemRequest& request);

    muse::PointF alignToCurrentPageBorder(const muse::RectF& showRect, const muse::PointF& pos) const;

    void updatePreviousScrollPositions();

    INotationPtr m_notation;
    ViewTransform m_transform;

    std::shared_ptr<NotationViewController> m_viewController;
    std::shared_ptr<NotationViewInputController> m_viewInputController;

    bool m_syncMatrixWithViewState = false;
    bool m_isLocalMatrixUpdate = false;
    bool m_readonly = false;
    bool m_publishMode = false;
    double m_previousVerticalScrollPosition = 0.0;
    double m_previousHorizontalScrollPosition = 0.0;

    mutable const engraving::Page* m_cachedPage = nullptr;

    double m_leftInset = 0.0;

    muse::async::Notification m_matrixChanged;
    muse::async::Notification m_notationChanged;
    muse::async::Notification m_canvasMoved;
    muse::async::Notification m_scalingChanged;
};
}
