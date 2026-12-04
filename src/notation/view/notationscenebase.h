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

#include <chrono>
#include <optional>

#include "draw/types/pixmap.h"

#include "../inotationconfiguration.h"
#include "../inotationcontextconfiguration.h"
#include "../inotationinteraction.h"
#include "controls/icontinuouspanelcontrol.h"
#include "controls/iloopmarkercontrol.h"
#include "controls/iplaybackcursorcontrol.h"
#include "controls/notationscenecontrolslot.h"
#include "inotationview.h"
#include "inotationviewconfiguration.h"
#include "inotationviewplayback.h"
#include "notationviewcontroller.h"
#include "notationviewinputcontroller.h"
#include "engraving/iengravingconfiguration.h"
#include "viewtransform.h"

namespace mu::notation {
//! NOTE The base scene of the notation, without a toolkit: the notation, the matrix of the view and its geometry.
//! The host (e.g. the QtQuick item of the desktop, the GL scene of the web) inherits it and overrides
//! the virtual methods where it needs its own behavior: the redraw, the cursor, the menus, the popups...
//! By default they do nothing, so the scene works without a host (e.g. in the tests)
class NotationSceneBase : public INotationView, public muse::Contextable, public muse::async::Asyncable
{
    muse::GlobalInject<INotationConfiguration> notationConfiguration;
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;
    muse::ContextInject<INotationContextConfiguration> notationContextConfiguration = { this };
    muse::ContextInject<INotationViewPlayback> viewPlayback = { this };
    muse::GlobalInject<engraving::IEngravingConfiguration> engravingConfiguration;

public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    explicit NotationSceneBase(const muse::modularity::ContextPtr& iocCtx);

    //! NOTE The context is taken from the source when it is needed (e.g. the QML item gets its context after its constructor)
    explicit NotationSceneBase(const muse::Contextable* contextSource);
    ~NotationSceneBase() override;

    //! NOTE Creates the controllers of the view and follows the settings of the look.
    //! The host calls it when the context is available (e.g. the QML item after it is created), the next calls do nothing
    void init();

    //! NOTE The zoom and the navigation of the view, it receives the commands of the view (if not readonly)
    NotationViewController* viewController() const;

    //! NOTE The host passes the events of its platform to it
    NotationViewInputController* inputController() const;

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

    //! NOTE Sets the notation and follows its changes: the content, the view mode, the selection
    void setNotation(INotationPtr notation);

    //! NOTE The matrix of the view is kept in the view state of the notation (e.g. the main view, not the navigator):
    //! it is restored when the notation is set, and the other views of the notation follow it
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

    //! NOTE The main view drives the blinking of the text cursor (not e.g. the navigator)
    bool isMainView() const;
    void setIsMainView(bool isMainView);

    //! NOTE The continuous view follows the playback smoothly, keeping the cursor in the middle
    void setSmoothPanning(bool smooth);

    bool isPlaying() const;

    //! NOTE The host tells whether its context menu is open, and which popup is open (e.g. the user closed it)
    void setContextMenuOpen(bool open);
    void setElementPopupOpen(ElementPopupType popupType);

    //! NOTE The time goes on: the cursor of the playback moves, the canvas follows it, the text cursor blinks.
    //! The host calls it from its loop (e.g. every frame), or at nextAdvanceTime() (see scheduleAdvance)
    void advance(TimePoint now);

    //! NOTE When the scene needs advance() next time, nothing if it doesn't need it
    std::optional<TimePoint> nextAdvanceTime() const;

    //! NOTE The readonly or published view paints the notation as printed, the published one doesn't show the note input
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

    //! NOTE Keeps the logical rect (e.g. the playback cursor) in the middle of the view
    bool adjustCanvasPositionSmoothPan(const muse::RectF& logicRect);

    //! NOTE Whether the playback follows the cursor vertically: only if the page has more than one system, or the cursor is not visible
    bool shouldAdjustCanvasVerticallyDuringPlayback(const muse::RectF& cursorRect);

    muse::async::Notification matrixChanged() const;

    // Paint, the painter is in the coordinates of the view

    //! NOTE Paints the notation, its interaction and the controls (without the background, it is the host's)
    void paint(muse::draw::Painter* painter, const muse::RectF& viewRect);
    void paintNotation(muse::draw::Painter* painter, const muse::RectF& viewRect);
    void paintInteraction(muse::draw::Painter* painter);
    void paintControls(muse::draw::Painter* painter);

    //! NOTE The loop markers follow the loop of the playback of the notation
    void updateLoopMarkers();

    //! NOTE The last position of the pointer over the view (e.g. the shadow note is shown there after the layout)
    void setLastPointerPosition(const muse::PointF& viewPos);

    // The slots of the controls: nullptr puts the base control back (D7)
    void setNoteInputCursorControl(INotationSceneControlPtr control);
    void setNoteInputRulerControl(INotationSceneControlPtr control);
    void setPendingTupletMarkerControl(INotationSceneControlPtr control);
    void setLoopMarkerControl(engraving::LoopBoundaryType type, ILoopMarkerControlPtr control);
    void setPlaybackCursorControl(IPlaybackCursorControlPtr control);
    void setContinuousPanelControl(IContinuousPanelControlPtr control);

    INotationSceneControlPtr noteInputCursorControl();
    INotationSceneControlPtr noteInputRulerControl();
    INotationSceneControlPtr pendingTupletMarkerControl();
    ILoopMarkerControlPtr loopMarkerControl(engraving::LoopBoundaryType type);
    IPlaybackCursorControlPtr playbackCursorControl();
    IContinuousPanelControlPtr continuousPanelControl();

    //! NOTE The visible controls in the order of the painting, without the ownership (only for the time of the call)
    std::vector<INotationSceneControl*> visibleControls();

protected:
    //! NOTE Called on every change of the matrix
    virtual void onMatrixChanged(const muse::draw::Transform& oldMatrix, const muse::draw::Transform& newMatrix, bool overrideZoomType);

    //! NOTE The canvas is moved by the user (not by the scene itself, e.g. by the automatic scrolling)
    virtual void onCanvasMoved();

    //! NOTE The notation is changed (the logical rect of the change, or an invalid rect for the whole notation).
    //! By default it schedules the redraw of the changed area
    virtual void onNotationChanged(const muse::RectF& logicRect);

    //! NOTE The score is changed, before the notation is changed (e.g. the layout may delete the pages)
    virtual void onScoreChanged();

    // The host: the menus, the popups, the focus

    //! NOTE Shows the context menu of the element at the position of the view
    virtual void openContextMenu(engraving::ElementType elementType, const muse::PointF& viewPos);
    virtual void closeContextMenu();

    //! NOTE Shows or hides the popup, the scene decides when (e.g. it doesn't open the same popup again)
    virtual void openElementPopup(ElementPopupType popupType);
    virtual void closeElementPopup();

    //! NOTE The view takes the keyboard focus (e.g. the note input is started)
    virtual void requestFocus();

    //! NOTE The text is edited: the view accepts the input of the text (e.g. IME, the keyboard on the screen)
    virtual void setTextInputActive(bool active);

    //! NOTE The view gets the notation or the size the first time. By default it inits the zoom and the position
    virtual void initZoomAndPosition();

    //! NOTE A product can change the policy of the input by its own controller
    virtual std::unique_ptr<NotationViewInputController> createInputController();

    //! NOTE The wallpaper of the pages, if the host has one
    virtual muse::draw::Pixmap foregroundWallpaper() const;

    //! NOTE The position of the pointer in the view, the last one set by default
    virtual muse::PointF pointerPosition() const;

    //! NOTE The state of the note input is changed. By default it updates the loop markers, the shadow note and redraws
    virtual void onNoteInputStateChanged();

    //! NOTE The current time, for the moments when the scene starts to wait (e.g. the canvas is moved by the user)
    virtual TimePoint currentTime() const;

    //! NOTE nextAdvanceTime() is changed. The host that doesn't call advance() every frame calls it at that time
    virtual void scheduleAdvance();

    //! NOTE The playback is started or stopped
    virtual void onPlayingChanged(bool isPlaying);

    //! NOTE The geometry of the cursor of the playback is changed. By default it redraws the view
    virtual void onPlaybackCursorChanged();

    //! NOTE The slots in the order of the painting
    std::vector<INotationSceneControl*> controlsInPaintOrder();

private:
    void subscribeToNotation();
    void unsubscribeFromNotation();

    void onShowItemRequested(const INotationInteraction::ShowItemRequest& request);

    void updateShadowNoteVisibility();
    void onShadowNoteChanged(bool visible);

    void subscribeToPlayback();
    void updatePlayingState();
    void updatePlaybackCursorInterpolated(TimePoint now);
    void movePlaybackCursor(muse::midi::tick_t tick, TimePoint now);

    void updateTextCursorBlinking();

    const engraving::Page* pageByPoint(const muse::PointF& point) const;
    muse::PointF alignToCurrentPageBorder(const muse::RectF& showRect, const muse::PointF& pos) const;

    INotationPtr m_notation;
    ViewTransform m_transform;

    //! NOTE The input controller uses the view controller, so it is destroyed first
    std::unique_ptr<NotationViewController> m_viewController;
    std::unique_ptr<NotationViewInputController> m_inputController;

    bool m_syncMatrixWithViewState = false;
    bool m_isLocalMatrixUpdate = false;
    bool m_readonly = false;
    bool m_publishMode = false;

    muse::PointF m_lastPointerPosition;

    bool m_isContextMenuOpen = false;
    ElementPopupType m_currentElementPopupType = ElementPopupType::Undefined;

    bool m_isMainView = false;
    bool m_isSmoothPanningEnabled = false;

    bool m_isPlaybackSubscribed = false;
    bool m_isPlaying = false;
    muse::secs_t m_lastPlaybackPosition = 0.0;
    TimePoint m_lastPlaybackPositionTime;
    TimePoint m_nextPlaybackCursorUpdate;

    //! NOTE The canvas doesn't follow the playback for a while after the user moved it
    TimePoint m_autoScrollSuppressedUntil;

    std::optional<TimePoint> m_nextTextCursorBlink;
    std::chrono::milliseconds m_textCursorBlinkHalfPeriod { 0 };

    //! NOTE The areas of the view to redraw when the shadow note is moved
    muse::RectF m_shadowNoteRect;
    muse::RectF m_previewMeasureRect;

    NotationSceneControlSlot<INotationSceneControl> m_noteInputCursor;
    NotationSceneControlSlot<INotationSceneControl> m_noteInputRuler;
    NotationSceneControlSlot<INotationSceneControl> m_pendingTupletMarker;
    NotationSceneControlSlot<ILoopMarkerControl> m_loopInMarker;
    NotationSceneControlSlot<ILoopMarkerControl> m_loopOutMarker;
    NotationSceneControlSlot<IPlaybackCursorControl> m_playbackCursor;
    NotationSceneControlSlot<IContinuousPanelControl> m_continuousPanel;

    struct PageCache {
        const engraving::Page* page = nullptr;
        std::optional<bool> adjustVerticallyDuringPlayback;

        void clear()
        {
            *this = PageCache();
        }
    } mutable m_pageCache;

    muse::async::Notification m_matrixChanged;
    muse::async::Notification m_notationChanged;
};
}
