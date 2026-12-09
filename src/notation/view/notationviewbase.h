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
#include "inotationviewclient.h"
#include "inotationviewconfiguration.h"
#include "notationviewcontroller.h"
#include "engraving/iengravingconfiguration.h"
#include "viewtransform.h"

namespace mu::engraving {
class Page;
}

namespace mu::notation {
//! NOTE The view of the notation, without a toolkit: the score on the screen.
//! It keeps the notation, the matrix of the view and its geometry, the zoom and the scrolling,
//! shows the requested elements and paints the score.
//! The scene (NotationSceneBase) keeps the view and paints the controls and the overlays in the same matrix,
//! so the zoom and the scrolling of the view are the ones of the whole scene.
//! The scene does not extend the view: it is the client of the view (INotationViewClient) and is told about its changes.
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

    //! NOTE Creates the controller of the view and follows the settings of the look.
    //! The host calls it when the context is available (e.g. the QML item after it is created), the next calls do nothing
    virtual void init();

    //! NOTE The zoom and the navigation of the view, it receives the commands of the view (if not readonly)
    NotationViewController* viewController() const;

    // INotationView
    INotationPtr notation() const override;
    muse::async::Notification notationChanged() const override;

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

    //! NOTE Paints the view in its matrix (without the background, it is the host's): the score.
    //! The scene paints the interaction and the controls over it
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

    //! NOTE The size of the view, the host sets it (and calls adjustToViewSize when the size is settled)
    void setViewSize(const muse::SizeF& size);

    //! NOTE The view is resized: the first time the zoom and the position are inited, then the zoom of the type
    //! (e.g. the page width) is kept, and the viewport stays inside the scrollable area
    void adjustToViewSize();

    //! NOTE Inits the zoom by the default zoom and moves the canvas to the start, if the matrix of the notation is not inited yet
    void initZoomAndCanvasPosition();
    bool isViewSizeEmpty() const;

    void setScrollAreaLimited(bool limited);

    //! NOTE The readonly or published view paints the notation as printed
    bool readonly() const;
    virtual void setReadonly(bool readonly);
    bool publishMode() const;
    void setPublishMode(bool publishMode);

    //! NOTE The content of the notation is changed (e.g. after the layout), so the scrollable area is updated
    void updateContent();

    void setMatrix(const muse::draw::Transform& matrix);
    virtual void resetMatrix();
    bool moveCanvasToPosition(const muse::PointF& logicPos);
    void moveCanvasToCenter();
    bool ensureViewportInsideScrollableArea();

    //! NOTE Moves the canvas so that the logical rect is visible (aligned to the border of its page), returns true if moved
    bool adjustCanvasPosition(const muse::RectF& logicRect, bool adjustVertically = true);

    muse::async::Notification viewMatrixChanged() const;

    //! NOTE Paints the score, the painter is in the logical coordinates
    void paintNotation(muse::draw::Painter* painter, const muse::RectF& viewRect);

    //! NOTE The scene follows the view. nullptr stops telling it
    void setClient(INotationViewClient* client);

    muse::async::Notification readonlyChanged() const;
    muse::async::Notification publishModeChanged() const;

    //! NOTE The wallpaper of the pages, if the host has one
    virtual muse::draw::Pixmap foregroundWallpaper() const;

    //! NOTE The page at the logical point, cached until the notation is changed
    const engraving::Page* pageByPoint(const muse::PointF& point) const;

    //! NOTE The view gets the notation or the size the first time. By default it inits the zoom and the position
    virtual void initZoomAndPosition();

protected:
    //! NOTE The notation is set (or reset), before the view follows it. The override calls the base.
    //! The client is told after it
    virtual void onNotationSet();

    //! NOTE Follows the notation, it is set. The client (the scene) is told after it,
    //! and follows also the note input, the text editing, the playback.
    //! The override calls the base
    virtual void subscribeToNotation();
    virtual void unsubscribeFromNotation();

    //! NOTE Called on every change of the matrix
    virtual void onMatrixChanged(const muse::draw::Transform& oldMatrix, const muse::draw::Transform& newMatrix, bool overrideZoomType);

    //! NOTE The canvas is moved by the user (not by the view itself, e.g. by the automatic scrolling)
    virtual void onCanvasMoved();

    //! NOTE The notation is changed (the logical rect of the change, or an invalid rect for the whole notation).
    //! By default it schedules the redraw of the changed area
    virtual void onNotationChanged(const muse::RectF& logicRect);

    //! NOTE The score is changed, before the notation is changed (e.g. the layout may delete the pages)
    virtual void onScoreChanged();

    //! NOTE The state of the view is changed by its setter (e.g. the host tells its UI)
    virtual void onReadonlyChanged();
    virtual void onPublishModeChanged();

    //! NOTE The width of the panel over the left side of the view in the continuous view (the client has it), the area under it is not visible
    double continuousPanelWidth();

private:
    void subscribeToViewStateMatrix();

    void onShowItemRequested(const INotationInteraction::ShowItemRequest& request);

    muse::PointF alignToCurrentPageBorder(const muse::RectF& showRect, const muse::PointF& pos) const;

    INotationPtr m_notation;
    ViewTransform m_transform;
    INotationViewClient* m_client = nullptr;

    std::unique_ptr<NotationViewController> m_viewController;

    bool m_syncMatrixWithViewState = false;
    bool m_isLocalMatrixUpdate = false;
    bool m_readonly = false;
    bool m_publishMode = false;

    mutable const engraving::Page* m_cachedPage = nullptr;

    muse::async::Notification m_matrixChanged;
    muse::async::Notification m_notationChanged;
    muse::async::Notification m_readonlyChanged;
    muse::async::Notification m_publishModeChanged;
};
}
