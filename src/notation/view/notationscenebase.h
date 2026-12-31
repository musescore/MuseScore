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
#include "inotationscene.h"
#include "inotationsceneinputcontroller.h"
#include "inotationviewconfiguration.h"
#include "inotationviewplayback.h"
#include "notationviewbase.h"

namespace mu::notation {
//! NOTE The base scene of the notation, without a toolkit. It has the view of the notation (NotationViewBase) as its member
//! and adds over it the controls (the playback cursor, the loop markers, the note input cursor...) and the overlays
//! of the interaction (the selection, the grips, the shadow note, the lasso...). They are painted in the matrix of the view,
//! so the zoom and the scrolling of the view are the ones of the scene. The scene follows the view by its notifications.
//! The scene also follows the playback, goes on in time and creates the input controller.
//! The host (e.g. the QtQuick item of the desktop, the GL scene of the web) inherits it, sets its own view (setView),
//! which does the redraw, and overrides the virtual methods where it needs its own behavior: the cursor, the menus,
//! the popups, the focus... By default they do nothing, and the scene has the base view, so the scene works without a host
//! (e.g. in the tests)
class NotationSceneController;
class NotationSceneInputController;
class NotationSceneBase : public INotationScene, public muse::Contextable, public muse::async::Asyncable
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

    //! NOTE The size of the scene
    void setSceneSize(const muse::SizeF& size) override;
    muse::SizeF sceneSize() const override;

    //! NOTE The host sets its own view (e.g. the one that redraws its item) before init()
    void setView(std::unique_ptr<NotationViewBase> view);

    //! NOTE Creates the controllers of the view and of the input and follows the settings of the look.
    //! The host calls it when the context is available (e.g. the QML item after it is created), the next calls do nothing
    void init();

    // INotationScene
    INotationSceneController* sceneController() const override;
    NotationViewBase* view() const override;

    void setViewCursor(ViewCursor cursor) override;
    //! NOTE The last position set by default
    muse::PointF pointerPosition() const override;
    void setHoverTrackingEnabled(bool enabled) override;

    void startOutgoingDrag(const OutgoingDrag& drag, const muse::PointF& hotSpot) override;
    bool isOutgoingDragStarted() const override;
    void endOutgoingDrag() override;

    void showElementContextMenu(engraving::ElementType elementType, const std::optional<muse::PointF>& viewPos) override;
    bool selectAutomationPointAt(const muse::PointF& viewPos) override;
    void showAutomationPointContextMenu(const muse::PointF& viewPos) override;
    void hideContextMenu() override;

    void showSearch() override;

    void showElementPopup(engraving::ElementType elementType) override;
    void hideElementPopup(ElementPopupType popupType = ElementPopupType::Undefined) override;
    void toggleElementPopup(engraving::ElementType elementType) override;
    bool isElementPopupOpen(ElementPopupType popupType) const override;
    // -----------------------

    void zoomIn();
    void zoomOut();
    void scrollHorizontal(double position);
    void scrollVertical(double position);
    bool moveCanvas(double dx, double dy);

    //! NOTE The host tells whether its context menu is open, and which popup is open (e.g. the user closed it)
    void setContextMenuOpen(bool open);
    void setElementPopupOpen(ElementPopupType popupType);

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

    //! NOTE The scene paints the view (the score), then the interaction and the controls over it
    void paintScene(muse::draw::Painter* painter, const muse::RectF& viewRect);
    void paintInteraction(muse::draw::Painter* painter);
    void paintControls(muse::draw::Painter* painter);

    //! NOTE The loop markers follow the loop of the playback of the notation
    void updateLoopMarkers();

    //! NOTE The last position of the pointer over the view (e.g. the shadow note is shown there after the layout)
    void setLastPointerPosition(const muse::PointF& viewPos);

    bool isHoverTrackingEnabled() const;

    //! NOTE The host lost the keyboard focus, or the application is no longer active: the release of the keys
    //! is not received, so what is held by a key (the scrub) is stopped
    void onFocusLost();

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
    //! NOTE The notation of the view
    INotationPtr viewNotation() const;

    //! NOTE The view got another notation (or none), the scene already follows it
    virtual void onNotationSet();

    //! NOTE The matrix of the scene (view) is changed
    virtual void onViewMatrixChanged(const muse::draw::Transform& newMatrix);

    // The host: the menus, the popups, the focus, the input of the text

    //! NOTE Shows the context menu of the element at the position of the view
    virtual void openElementContextMenu(engraving::ElementType elementType, const muse::PointF& viewPos);
    virtual void closeContextMenu();

    //! NOTE Shows or hides the popup, the scene decides when (e.g. it doesn't open the same popup again)
    virtual void openElementPopup(ElementPopupType popupType);
    virtual void closeElementPopup();

    //! NOTE The view takes the keyboard focus (e.g. the note input is started)
    virtual void requestFocus();

    //! NOTE The text is edited: the view accepts the input of the text (e.g. IME, the keyboard on the screen)
    virtual void setTextInputActive(bool active);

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
    std::vector<INotationSceneControlPtr> controlsInPaintOrder();

protected:
    std::shared_ptr<NotationViewBase> m_view;
    std::shared_ptr<NotationSceneController> m_sceneController;

private:
    void initControlSlots();

    void subscribeToView();
    void unsubscribeFromView();

    //! NOTE The view got another notation: the scene follows it instead of the previous one
    void onViewNotationChanged();
    void subscribeToNotation();
    void unsubscribeFromNotation();
    void onNotationChanged();
    void onCanvasMoved();

    //! NOTE The view knows the width of its left side covered by the continuous panel
    void updateViewLeftInset();

    void updateShadowNoteVisibility();
    void onShadowNoteChanged(bool visible);

    void subscribeToPlayback();
    void updatePlayingState();
    void updatePlaybackCursorInterpolated(TimePoint now);
    void movePlaybackCursor(muse::midi::tick_t tick, TimePoint now);

    void updateTextCursorBlinking();

    //! NOTE The receiver of the subscriptions to the notation of the view
    muse::async::Asyncable m_notationReceiver;

    muse::PointF m_lastPointerPosition;
    bool m_isHoverTrackingEnabled = false;

    //! NOTE The text input of the host is active (setTextInputActive), while the text of the notation is edited
    bool m_isTextInputActive = false;

    bool m_isContextMenuOpen = false;
    ElementPopupType m_currentElementPopupType = ElementPopupType::Undefined;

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

    //! NOTE The areas to redraw when the shadow note is moved, in the logical coordinates (they don't depend on the matrix)
    muse::RectF m_shadowNoteLogicRect;
    muse::RectF m_previewMeasureLogicRect;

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
