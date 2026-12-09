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

#include <chrono>
#include <memory>
#include <optional>

#include "../inotationconfiguration.h"
#include "controls/icontinuouspanelcontrol.h"
#include "controls/iloopmarkercontrol.h"
#include "controls/iplaybackcursorcontrol.h"
#include "controls/notationscenecontrolslot.h"
#include "async/asyncable.h"

#include "inotationscene.h"
#include "inotationviewclient.h"
#include "inotationviewconfiguration.h"
#include "inotationviewplayback.h"
#include "notationviewbase.h"
#include "notationsceneinputcontroller.h"

namespace mu::notation {
//! NOTE The base scene of the notation, without a toolkit. It keeps the view (NotationViewBase)
//! and adds the controls (the playback cursor, the loop markers, the note input cursor...) and the overlays
//! of the interaction (the selection, the grips, the shadow note, the lasso...). They are painted in the matrix of the view,
//! so the zoom and the scrolling of the view are the ones of the scene.
//! The scene does not extend the view: the host creates the view of its platform and gives it with setView.
//! The scene is the client of the view, so it is told when the notation, the matrix or the canvas changes.
//! The scene also follows the playback, goes on in time and creates the input controller.
//! The host (e.g. the QtQuick item of the desktop, the GL scene of the web) inherits it and overrides
//! the virtual methods where it needs its own behavior: the cursor, the menus, the popups, the focus...
//! By default they do nothing, so the scene works without a host (e.g. in the tests)
class NotationSceneBase : public INotationScene, public INotationViewClient, public muse::Contextable, public muse::async::Asyncable
{
    muse::GlobalInject<INotationConfiguration> notationConfiguration;
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;
    muse::ContextInject<INotationViewPlayback> viewPlayback = { this };

public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    explicit NotationSceneBase(const muse::modularity::ContextPtr& iocCtx);

    //! NOTE The context is taken when it is needed (e.g. the QML item gets its context after its constructor)
    explicit NotationSceneBase(const muse::Contextable::GetContext& getContext);
    ~NotationSceneBase() override;

    //! NOTE Takes the ownership of the view. The host calls it before init
    //! (e.g. the platform scene creates the view of its platform)
    void setView(NotationViewBase* view);

    //! NOTE The view of the scene, as the implementation (the matrix, the notation, the controller of the view)
    NotationViewBase* notationView() const;

    //! NOTE Creates the controller of the input and follows the settings of the look.
    //! The view is already given (setView). The host calls it when the context is available
    //! (e.g. the QML item after it is created), the next calls do nothing
    void init();

    //! NOTE The host passes the events of its platform to it
    NotationSceneInputController* inputController() const;

    // INotationScene
    INotationView* view() const override;

    void setViewCursor(ViewCursor cursor) override;

    void startOutgoingDrag(const OutgoingDrag& drag, const muse::PointF& hotSpot) override;
    bool isOutgoingDragStarted() const override;
    void endOutgoingDrag() override;

    void showContextMenu(engraving::ElementType elementType, const std::optional<muse::PointF>& viewPos) override;
    void hideContextMenu() override;

    void showSearch() override;

    void showElementPopup(engraving::ElementType elementType) override;
    void hideElementPopup(ElementPopupType popupType = ElementPopupType::Undefined) override;
    void toggleElementPopup(engraving::ElementType elementType) override;
    bool isElementPopupOpen(ElementPopupType popupType) const override;
    // -----------------------

    //! NOTE The host tells whether its context menu is open, and which popup is open (e.g. the user closed it)
    void setContextMenuOpen(bool open);
    void setElementPopupOpen(ElementPopupType popupType);

    void setReadonly(bool readonly);

    //! NOTE The main view drives the blinking of the text cursor (not e.g. the navigator)
    bool isMainView() const;
    void setIsMainView(bool isMainView);

    //! NOTE The continuous view follows the playback smoothly, keeping the cursor in the middle
    void setSmoothPanning(bool smooth);

    bool isPlaying() const;

    //! NOTE The time goes on: the cursor of the playback moves, the canvas follows it, the text cursor blinks.
    //! The host calls it from its loop (e.g. every frame), or at nextAdvanceTime() (see scheduleAdvance)
    void advance(TimePoint now);

    //! NOTE When the scene needs advance() next time, nothing if it doesn't need it
    std::optional<TimePoint> nextAdvanceTime() const;

    //! NOTE Keeps the logical rect (e.g. the playback cursor) in the middle of the view
    bool adjustCanvasPositionSmoothPan(const muse::RectF& logicRect);

    //! NOTE Whether the playback follows the cursor vertically: only if the page has more than one system, or the cursor is not visible
    bool shouldAdjustCanvasVerticallyDuringPlayback(const muse::RectF& cursorRect);

    // Paint, the painter is in the coordinates of the view

    //! NOTE Paints the view (the score), then the interaction and the controls over it
    void paint(muse::draw::Painter* painter, const muse::RectF& viewRect);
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

    //! NOTE The visible controls in the order of the painting
    std::vector<INotationSceneControlPtr> visibleControls();

protected:
    // INotationViewClient
    void onCanvasMoved() override;

    // The host: the menus, the popups, the focus, the input of the text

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

    //! NOTE A product can change the policy of the input by its own controller
    virtual std::unique_ptr<NotationSceneInputController> createInputController();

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

    //! NOTE The state of the scene is changed by its setter (e.g. the host tells its UI)
    virtual void onIsMainViewChanged();

    //! NOTE The geometry of the cursor of the playback is changed. By default it redraws the view
    virtual void onPlaybackCursorChanged();

    //! NOTE The slots in the order of the painting
    std::vector<INotationSceneControlPtr> controlsInPaintOrder();

private:
    // INotationViewClient
    void onNotationSet() override;
    void onNotationSubscribed() override;
    void onNotationUnsubscribing() override;
    void onNotationChanged(const muse::RectF& logicRect) override;
    void onScoreChanged() override;
    void onMatrixChanged(const muse::draw::Transform& oldMatrix, const muse::draw::Transform& newMatrix, bool overrideZoomType) override;
    void onBeforeScaling() override;
    void onBeforeResetMatrix() override;
    double continuousPanelWidth() override;

    INotationPtr notation() const;
    void scheduleRedraw(const muse::RectF& viewRect = muse::RectF());
    muse::PointF toLogical(const muse::PointF& point) const;
    muse::RectF fromLogical(const muse::RectF& rect) const;
    muse::RectF viewport() const;
    const ViewTransform& viewTransform() const;
    bool readonly() const;
    bool publishMode() const;
    double viewWidth() const;
    double viewHeight() const;
    const engraving::Page* pageByPoint(const muse::PointF& point) const;
    bool moveCanvasToPosition(const muse::PointF& logicPos);
    bool adjustCanvasPosition(const muse::RectF& logicRect, bool adjustVertically = true);
    bool isViewSizeEmpty() const;
    muse::draw::Pixmap foregroundWallpaper() const;

    void initControlSlots();

    void updateShadowNoteVisibility();
    void onShadowNoteChanged(bool visible);

    void subscribeToPlayback();
    void updatePlayingState();
    void updatePlaybackCursorInterpolated(TimePoint now);
    void movePlaybackCursor(muse::midi::tick_t tick, TimePoint now);

    void updateTextCursorBlinking();

    //! NOTE Destroyed after the input controller (it keeps the pointer of the view)
    std::unique_ptr<NotationViewBase> m_view;
    std::unique_ptr<NotationSceneInputController> m_inputController;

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

    //! NOTE Whether the playback follows the cursor vertically on the page, cached until the notation is changed
    struct PlaybackPageCache {
        const engraving::Page* page = nullptr;
        bool adjustVertically = false;
    } m_playbackPageCache;
};
}
