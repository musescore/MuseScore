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

#include "engraving/dom/masterscore.h"
#include "engraving/dom/page.h"
#include "engraving/dom/shadownote.h"
#include "engraving/dom/system.h"
#include "engraving/dom/textbase.h"

#include "../imasternotation.h"
#include "../inotationelements.h"
#include "../inotationinteraction.h"
#include "../inotationnoteinput.h"
#include "../inotationpainting.h"
#include "../inotationplayback.h"
#include "elementpopuptypes.h"
#include "controls/continuouspanel.h"
#include "controls/loopmarker.h"
#include "controls/notationruler.h"
#include "controls/noteinputcursor.h"
#include "controls/pendingtupletmarker.h"
#include "controls/playbackcursor.h"

#include "internal/notationscenecontroller.h"

#include "log.h"

using namespace muse;
using namespace muse::draw;
using namespace mu::notation;
using namespace mu::engraving;

NotationSceneBase::NotationSceneBase(const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx),
    m_noteInputCursor([this]() {
    return std::make_shared<NoteInputCursor>(iocContext(), notationViewConfiguration()->thinNoteInputCursor());
}),
    m_noteInputRuler([this]() { return std::make_shared<NotationRuler>(iocContext()); }),
    m_pendingTupletMarker([this]() { return std::make_shared<PendingTupletMarker>(iocContext()); }),
    m_loopInMarker([this]() { return std::make_shared<LoopMarker>(LoopBoundaryType::LoopIn, iocContext()); }),
    m_loopOutMarker([this]() { return std::make_shared<LoopMarker>(LoopBoundaryType::LoopOut, iocContext()); }),
    m_playbackCursor([this]() { return std::make_shared<PlaybackCursor>(iocContext()); }),
    m_continuousPanel([]() { return std::make_shared<ContinuousPanel>(); })
{
    initControlSlots();
    setView(std::make_unique<NotationViewBase>(iocCtx));
}

NotationSceneBase::NotationSceneBase(const muse::Contextable::GetContext& getContext)
    : muse::Contextable(getContext),
    m_noteInputCursor([this]() {
    return std::make_shared<NoteInputCursor>(iocContext(), notationViewConfiguration()->thinNoteInputCursor());
}),
    m_noteInputRuler([this]() { return std::make_shared<NotationRuler>(iocContext()); }),
    m_pendingTupletMarker([this]() { return std::make_shared<PendingTupletMarker>(iocContext()); }),
    m_loopInMarker([this]() { return std::make_shared<LoopMarker>(LoopBoundaryType::LoopIn, iocContext()); }),
    m_loopOutMarker([this]() { return std::make_shared<LoopMarker>(LoopBoundaryType::LoopOut, iocContext()); }),
    m_playbackCursor([this]() { return std::make_shared<PlaybackCursor>(iocContext()); }),
    m_continuousPanel([]() { return std::make_shared<ContinuousPanel>(); })
{
    initControlSlots();
    setView(std::make_unique<NotationViewBase>(getContext));
}

NotationSceneBase::~NotationSceneBase()
{
    unsubscribeFromView();

    if (m_sceneController) {
        m_sceneController->deinit();
        m_sceneController = nullptr;
    }
}

void NotationSceneBase::setSceneSize(const muse::SizeF& size)
{
    IF_ASSERT_FAILED(m_view) {
        return;
    }

    //! NOTE The size of the scene is the size of the view
    m_view->setViewSize(size);
}

muse::SizeF NotationSceneBase::sceneSize() const
{
    IF_ASSERT_FAILED(m_view) {
        return SizeF();
    }

    return m_view->viewSize();
}

void NotationSceneBase::initControlSlots()
{
    // The geometry of the loop markers is changed in the logical coordinates, the scene redraws the whole view
    m_loopInMarker.setOnChanged([this]() { m_view->scheduleRedraw(); });
    m_loopOutMarker.setOnChanged([this]() { m_view->scheduleRedraw(); });
    m_playbackCursor.setOnChanged([this]() { onPlaybackCursorChanged(); });

    // The controls of the host may change their look by themselves
    m_noteInputCursor.setOnChanged([this]() { m_view->scheduleRedraw(); });
    m_noteInputRuler.setOnChanged([this]() { m_view->scheduleRedraw(); });
    m_pendingTupletMarker.setOnChanged([this]() { m_view->scheduleRedraw(); });
    m_continuousPanel.setOnChanged([this]() { m_view->scheduleRedraw(); });
}

void NotationSceneBase::setView(std::unique_ptr<NotationViewBase> view)
{
    IF_ASSERT_FAILED(view) {
        return;
    }

    // The controllers work through the view they were created with
    IF_ASSERT_FAILED(!m_inputController) {
        return;
    }

    if (m_view) {
        unsubscribeFromView();
    }

    m_view = std::move(view);
    subscribeToView();

    // The scene follows the notation of the new view
    onViewNotationChanged();
}

NotationViewBase* NotationSceneBase::view() const
{
    return m_view.get();
}

INotationPtr NotationSceneBase::viewNotation() const
{
    return m_view->notation();
}

void NotationSceneBase::subscribeToView()
{
    m_view->notationChanged().onNotify(this, [this]() {
        onViewNotationChanged();
    });

    m_view->canvasMoved().onNotify(this, [this]() {
        onCanvasMoved();
    });

    // The popup stays at its element, it is hidden when the view is zoomed or moved
    m_view->scalingChanged().onNotify(this, [this]() {
        hideElementPopup();
    });

    m_view->viewMatrixChanged().onNotify(this, [this]() {
        onViewMatrixChanged(m_view->viewTransform().matrix());
    });
}

void NotationSceneBase::unsubscribeFromView()
{
    m_view->notationChanged().disconnect(this);
    m_view->canvasMoved().disconnect(this);
    m_view->scalingChanged().disconnect(this);
}

void NotationSceneBase::init()
{
    if (m_inputController) {
        return;
    }

    m_view->init();

    m_sceneController = std::make_shared<NotationSceneController>(this, m_view->viewController(), iocContext());
    m_sceneController->init();

    m_inputController = createInputController();
    m_inputController->setReadonly(view()->readonly());
    m_inputController->init();
}

std::unique_ptr<NotationSceneInputController> NotationSceneBase::createInputController()
{
    return std::make_unique<NotationSceneInputController>(
        m_view.get(),
        this,
        m_sceneController.get(),
        iocContext());
}

NotationSceneInputController* NotationSceneBase::inputController() const
{
    return m_inputController.get();
}

NotationSceneController* NotationSceneBase::sceneController() const
{
    return m_sceneController.get();
}

void NotationSceneBase::onViewNotationChanged()
{
    unsubscribeFromNotation();

    const INotationPtr notation = viewNotation();

    m_noteInputCursor.setNotation(notation);
    m_noteInputRuler.setNotation(notation);
    m_pendingTupletMarker.setNotation(notation);
    m_loopInMarker.setNotation(notation);
    m_loopOutMarker.setNotation(notation);
    m_playbackCursor.setNotation(notation);
    m_continuousPanel.setNotation(notation);

    if (notation) {
        subscribeToNotation();
    }

    updateViewLeftInset();

    onNotationSet();
}

void NotationSceneBase::onNotationSet()
{
}

void NotationSceneBase::onViewMatrixChanged(const muse::draw::Transform&)
{
}

void NotationSceneBase::subscribeToNotation()
{
    const INotationPtr notation = viewNotation();

    subscribeToPlayback();

    //! NOTE The subscriptions to the notation have their own receiver:
    //! the scene drops them without the notation (the view has already the next one when the scene unsubscribes)
    muse::async::Asyncable* receiver = &m_notationReceiver;

    // The view is subscribed before: it has updated its content when the scene receives the change
    notation->notationChanged().onReceive(receiver, [this](const RectF&) {
        onNotationChanged();
    });

    // Layout may delete the cached page before notationChanged is sent
    notation->elements()->msScore()->changesChannel().onReceive(receiver, [this](const ScoreChanges&) {
        m_playbackPageCache = PlaybackPageCache();
    });

    notation->interaction()->noteInput()->stateChanged().onNotify(receiver, [this]() {
        onNoteInputStateChanged();
    });

    notation->interaction()->shadowNoteChanged().onReceive(receiver, [this](bool visible) {
        onShadowNoteChanged(visible);
    });

    notation->interaction()->textCursorBlinkingChanged().onNotify(receiver, [this]() {
        updateTextCursorBlinking();
    });

    notation->interaction()->textEditingStarted().onNotify(receiver, [this]() {
        updateTextCursorBlinking();
        m_isTextInputActive = true;
        setTextInputActive(true);
    });

    notation->interaction()->textEditingEnded().onReceive(receiver, [this](const TextBase*) {
        updateTextCursorBlinking();
        m_isTextInputActive = false;
        setTextInputActive(false);
    });

    notation->interaction()->noteInput()->noteInputStarted().onReceive(receiver, [this](bool focusNotation) {
        if (focusNotation) {
            requestFocus();
        }
    });

    onNoteInputStateChanged();
    updateTextCursorBlinking();
    updatePlayingState();

    updateLoopMarkers();
    // FIXME: only un-/re-subscribe when master notation changes
    notation->masterNotation()->playback()->loopBoundariesChanged().onNotify(receiver, [this]() {
        updateLoopMarkers();
        m_view->scheduleRedraw();
    });

    // The panel covers the view only in the continuous view
    notation->viewModeChanged().onNotify(receiver, [this]() {
        updateViewLeftInset();
    });
}

void NotationSceneBase::unsubscribeFromNotation()
{
    m_notationReceiver.async_disconnectAll();

    m_playbackPageCache = PlaybackPageCache();
    m_shadowNoteLogicRect = RectF();
    m_previewMeasureLogicRect = RectF();
    m_nextTextCursorBlink.reset();

    // The end of the editing of the text is not received after the unsubscription
    if (m_isTextInputActive) {
        m_isTextInputActive = false;
        setTextInputActive(false);
    }
}

void NotationSceneBase::onNotationChanged()
{
    m_playbackPageCache = PlaybackPageCache();

    updateLoopMarkers();
    updateShadowNoteVisibility();
}

void NotationSceneBase::updateLoopMarkers()
{
    TRACEFUNC;

    const INotationPtr notation = viewNotation();
    if (!notation) {
        return;
    }

    const LoopBoundaries& loop = notation->masterNotation()->playback()->loopBoundaries();

    m_loopInMarker.setVisible(loop.enabled);
    m_loopOutMarker.setVisible(loop.enabled);

    if (loop.enabled) {
        m_loopInMarker->updatePosition(loop.loopInTick);
        m_loopOutMarker->updatePosition(loop.loopOutTick);
    }
}

void NotationSceneBase::setLastPointerPosition(const PointF& viewPos)
{
    m_lastPointerPosition = viewPos;
}

PointF NotationSceneBase::pointerPosition() const
{
    return m_lastPointerPosition;
}

void NotationSceneBase::onNoteInputStateChanged()
{
    TRACEFUNC;

    updateLoopMarkers();
    updateShadowNoteVisibility();
    m_view->scheduleRedraw();
}

void NotationSceneBase::updateShadowNoteVisibility()
{
    const INotationPtr notation = viewNotation();
    INotationInteractionPtr interaction = notation ? notation->interaction() : nullptr;
    const ShadowNote* shadowNote = interaction ? interaction->shadowNote() : nullptr;
    if (!shadowNote || !shadowNote->visible()) {
        m_shadowNoteLogicRect = RectF();
        m_previewMeasureLogicRect = RectF();
        return;
    }

    if (interaction->noteInput()->isNoteInputMode()) {
        //! NOTE: The following may actually hide the shadow note
        //! if the position is no longer valid...
        interaction->showShadowNoteForPosition(m_view->toLogical(pointerPosition()));
    } else {
        interaction->hideShadowNote();
        m_shadowNoteLogicRect = RectF();
        m_previewMeasureLogicRect = RectF();
    }
}

void NotationSceneBase::onShadowNoteChanged(bool visible)
{
    if (m_shadowNoteLogicRect.isValid()) {
        m_view->scheduleRedraw(m_view->fromLogical(m_shadowNoteLogicRect));
    }

    if (m_previewMeasureLogicRect.isValid()) {
        m_view->scheduleRedraw(m_view->fromLogical(m_previewMeasureLogicRect));
    }

    if (!visible) {
        m_shadowNoteLogicRect = RectF();
        m_previewMeasureLogicRect = RectF();
        return;
    }

    INotationInteractionPtr interaction = viewNotation()->interaction();

    const RectF shadowNoteLogicRect = interaction->shadowNoteRect();

    if (shadowNoteLogicRect.isValid()) {
        m_view->scheduleRedraw(m_view->fromLogical(shadowNoteLogicRect));
    }

    m_shadowNoteLogicRect = shadowNoteLogicRect;

    const RectF previewMeasureLogicRect = interaction->previewMeasureRect();

    if (previewMeasureLogicRect.isValid()) {
        m_view->scheduleRedraw(m_view->fromLogical(previewMeasureLogicRect));
    }

    m_previewMeasureLogicRect = previewMeasureLogicRect;
}

// Time

static constexpr std::chrono::milliseconds PLAYBACK_CURSOR_UPDATE_INTERVAL(23); // ~43 FPS (1024 buffer + 44100)

void NotationSceneBase::setSmoothPanning(bool smooth)
{
    m_isSmoothPanningEnabled = smooth;
}

bool NotationSceneBase::isPlaying() const
{
    return m_isPlaying;
}

NotationSceneBase::TimePoint NotationSceneBase::currentTime() const
{
    return Clock::now();
}

void NotationSceneBase::scheduleAdvance()
{
}

void NotationSceneBase::onPlayingChanged(bool)
{
}

void NotationSceneBase::onPlaybackCursorChanged()
{
    m_view->scheduleRedraw();
}

void NotationSceneBase::advance(TimePoint now)
{
    if (m_isPlaying) {
        updatePlaybackCursorInterpolated(now);
        m_nextPlaybackCursorUpdate = now + PLAYBACK_CURSOR_UPDATE_INTERVAL;
    }

    if (m_nextTextCursorBlink && now >= *m_nextTextCursorBlink) {
        if (const INotationPtr notation = viewNotation()) {
            notation->interaction()->blinkTextCursor();
        }
        m_nextTextCursorBlink = now + m_textCursorBlinkHalfPeriod;
    }

    scheduleAdvance();
}

std::optional<NotationSceneBase::TimePoint> NotationSceneBase::nextAdvanceTime() const
{
    std::optional<TimePoint> result;

    if (m_isPlaying) {
        result = m_nextPlaybackCursorUpdate;
    }

    if (m_nextTextCursorBlink && (!result || *m_nextTextCursorBlink < *result)) {
        result = m_nextTextCursorBlink;
    }

    return result;
}

void NotationSceneBase::subscribeToPlayback()
{
    if (m_isPlaybackSubscribed || !viewPlayback()) {
        return;
    }

    m_isPlaybackSubscribed = true;

    viewPlayback()->playbackPositionChanged().onReceive(this, [this](secs_t secs) {
        m_lastPlaybackPosition = secs;
        m_lastPlaybackPositionTime = currentTime();
    });

    viewPlayback()->isPlayingChanged().onReceive(this, [this](bool) {
        updatePlayingState();
    });
}

void NotationSceneBase::updatePlayingState()
{
    TRACEFUNC;

    m_isPlaying = viewPlayback() ? viewPlayback()->isPlaying() : false;
    m_playbackCursor.setVisible(m_isPlaying);

    m_autoScrollSuppressedUntil = TimePoint();

    onPlayingChanged(m_isPlaying);

    if (m_isPlaying) {
        const TimePoint now = currentTime();
        m_lastPlaybackPosition = viewPlayback()->playbackPosition();
        m_lastPlaybackPositionTime = now;
        updatePlaybackCursorInterpolated(now);
        m_nextPlaybackCursorUpdate = now + PLAYBACK_CURSOR_UPDATE_INTERVAL;
    } else {
        m_view->scheduleRedraw();
    }

    scheduleAdvance();
}

void NotationSceneBase::updatePlaybackCursorInterpolated(TimePoint now)
{
    const INotationPtr notation = viewNotation();
    if (!notation) {
        return;
    }

    const INotationPlaybackPtr playback = notation->masterNotation()->playback();
    if (!playback) {
        return;
    }

    const secs_t deltaSecs = std::chrono::duration<double>(now - m_lastPlaybackPositionTime).count();
    const secs_t estimatedSecs = m_lastPlaybackPosition + deltaSecs;
    const muse::midi::tick_t estimatedTick = playback->secToTick(estimatedSecs);

    movePlaybackCursor(estimatedTick, now);
}

void NotationSceneBase::movePlaybackCursor(muse::midi::tick_t tick, TimePoint now)
{
    TRACEFUNC;

    const IPlaybackCursorControlPtr& playbackCursor = m_playbackCursor.control();
    playbackCursor->move(tick);
    const RectF cursorRect = playbackCursor->geometry();

    if (!playbackCursor->visible() || cursorRect.isNull()) {
        return;
    }

    if (!notationConfiguration()->isAutomaticallyPanEnabled()) {
        return;
    }

    if ((viewNotation()->viewMode() == engraving::LayoutMode::LINE) && m_isSmoothPanningEnabled
        && adjustCanvasPositionSmoothPan(cursorRect)) {
        return;
    }

    if (now >= m_autoScrollSuppressedUntil) {
        bool adjustVertically = shouldAdjustCanvasVerticallyDuringPlayback(cursorRect);
        m_view->adjustCanvasPosition(cursorRect, adjustVertically);
    }
}

void NotationSceneBase::updateTextCursorBlinking()
{
    const INotationPtr notation = viewNotation();
    const int halfPeriodMs = notationViewConfiguration()->cursorFlashTimeMs() / 2;
    const bool blinking = notation && notation->interaction()->isTextCursorBlinking() && halfPeriodMs > 0;
    if (!blinking) {
        if (m_nextTextCursorBlink) {
            m_nextTextCursorBlink.reset();
            scheduleAdvance();
        }
        return;
    }

    // This is called on every change of the edited text, so the cursor is shown for the whole period after it was moved
    m_textCursorBlinkHalfPeriod = std::chrono::milliseconds(halfPeriodMs);
    m_nextTextCursorBlink = currentTime() + m_textCursorBlinkHalfPeriod;
    scheduleAdvance();
}

// Following the playback

bool NotationSceneBase::adjustCanvasPositionSmoothPan(const RectF& logicRect)
{
    RectF viewRect = m_view->viewport();
    PointF pos(logicRect.x() - (viewRect.width() / 2), viewRect.y());

    if (!viewRect.intersects(logicRect)) {
        pos.setY(logicRect.y() - (viewRect.height() / 2));
    }

    return m_view->moveCanvasToPosition(pos);
}

bool NotationSceneBase::shouldAdjustCanvasVerticallyDuringPlayback(const RectF& cursorRect)
{
    if (!m_view->viewport().intersects(cursorRect)) {
        return true;
    }

    const Page* page = m_view->pageByPoint(cursorRect.topRight());
    if (!page) {
        return false;
    }

    if (m_playbackPageCache.page == page) {
        return m_playbackPageCache.adjustVertically;
    }

    int nonEmptySystemCount = 0;
    bool adjustVertically = false;

    for (const System* system : page->systems()) {
        if (!system->staves().empty()) {
            nonEmptySystemCount++;
        }

        if (nonEmptySystemCount > 1) {
            adjustVertically = true;
            break;
        }
    }

    m_playbackPageCache.page = page;
    m_playbackPageCache.adjustVertically = adjustVertically;

    return adjustVertically;
}

// The view

void NotationSceneBase::onCanvasMoved()
{
    m_autoScrollSuppressedUntil = currentTime() + std::chrono::seconds(2);

    // The popup stays at its element, it is hidden when the view is zoomed or moved
    hideElementPopup();
}

// Paint

void NotationSceneBase::paintScene(Painter* painter, const RectF& viewRect)
{
    TRACEFUNC;

    if (!viewNotation() || m_view->isViewSizeEmpty()) {
        return;
    }

    m_view->paintView(painter, viewRect);

    paintInteraction(painter, viewRect);
    paintControls(painter);
}

void NotationSceneBase::paintInteraction(Painter* painter, const RectF& viewRect)
{
    const INotationPtr notation = viewNotation();
    if (!notation || m_view->publishMode() || m_view->readonly()) {
        return;
    }

    notation->painting()->paintInteraction(painter, viewRect.isNull() ? RectF() : m_view->viewTransform().toLogical(viewRect));
}

void NotationSceneBase::paintControls(Painter* painter)
{
    const INotationPtr notation = viewNotation();
    if (!notation) {
        return;
    }

    const INotationNoteInputPtr noteInput = notation->interaction()->noteInput();
    const bool isNoteInput = noteInput->isNoteInputMode() && !m_view->publishMode();
    const bool isRuler = isNoteInput && noteInput->usingNoteInputMethod(NoteInputMethod::BY_DURATION)
                         && !notationConfiguration()->useNoteInputCursorInInputByDuration();
    m_noteInputRuler.setVisible(isRuler);
    m_noteInputCursor.setVisible(isNoteInput && !isRuler);
    m_pendingTupletMarker.setVisible(isNoteInput);

    const bool isContinuousView = notation->viewMode() == engraving::LayoutMode::LINE;
    m_continuousPanel.setVisible(isContinuousView);

    SceneControlContext ctx;
    ctx.transform = &m_view->viewTransform();
    ctx.paintOptions.invertColors = notationViewConfiguration()->shouldInvertScore();
    if (isContinuousView) {
        ctx.foregroundWallpaper = m_view->foregroundWallpaper();
    }

    for (const INotationSceneControlPtr& control : controlsInPaintOrder()) {
        control->paint(painter, ctx);
    }

    updateViewLeftInset();
}

std::vector<INotationSceneControlPtr> NotationSceneBase::controlsInPaintOrder()
{
    return {
        m_noteInputRuler.control(),
        m_noteInputCursor.control(),
        m_pendingTupletMarker.control(),
        m_loopInMarker.control(),
        m_loopOutMarker.control(),
        m_playbackCursor.control(),
        m_continuousPanel.control(),
    };
}

std::vector<INotationSceneControlPtr> NotationSceneBase::visibleControls()
{
    std::vector<INotationSceneControlPtr> result;
    for (const INotationSceneControlPtr& control : controlsInPaintOrder()) {
        if (control->visible()) {
            result.push_back(control);
        }
    }

    return result;
}

// The slots of the controls

void NotationSceneBase::setNoteInputCursorControl(INotationSceneControlPtr control)
{
    m_noteInputCursor.setControl(control);
}

void NotationSceneBase::setNoteInputRulerControl(INotationSceneControlPtr control)
{
    m_noteInputRuler.setControl(control);
}

void NotationSceneBase::setPendingTupletMarkerControl(INotationSceneControlPtr control)
{
    m_pendingTupletMarker.setControl(control);
}

void NotationSceneBase::setLoopMarkerControl(LoopBoundaryType type, ILoopMarkerControlPtr control)
{
    if (type == LoopBoundaryType::LoopIn) {
        m_loopInMarker.setControl(control);
    } else if (type == LoopBoundaryType::LoopOut) {
        m_loopOutMarker.setControl(control);
    }

    updateLoopMarkers();
}

void NotationSceneBase::setPlaybackCursorControl(IPlaybackCursorControlPtr control)
{
    m_playbackCursor.setControl(control);
}

void NotationSceneBase::setContinuousPanelControl(IContinuousPanelControlPtr control)
{
    m_continuousPanel.setControl(control);
    updateViewLeftInset();
}

void NotationSceneBase::updateViewLeftInset()
{
    // The panel covers the left side of the view only in the continuous view.
    // Its width is calculated when it is painted, so the scene updates the inset after the painting
    const INotationPtr notation = viewNotation();
    const bool isContinuousView = notation && notation->viewMode() == engraving::LayoutMode::LINE;
    m_view->setLeftInset(isContinuousView ? m_continuousPanel->width() : 0.0);
}

INotationSceneControlPtr NotationSceneBase::noteInputCursorControl()
{
    return m_noteInputCursor.control();
}

INotationSceneControlPtr NotationSceneBase::noteInputRulerControl()
{
    return m_noteInputRuler.control();
}

INotationSceneControlPtr NotationSceneBase::pendingTupletMarkerControl()
{
    return m_pendingTupletMarker.control();
}

ILoopMarkerControlPtr NotationSceneBase::loopMarkerControl(LoopBoundaryType type)
{
    return type == LoopBoundaryType::LoopOut ? m_loopOutMarker.control() : m_loopInMarker.control();
}

IPlaybackCursorControlPtr NotationSceneBase::playbackCursorControl()
{
    return m_playbackCursor.control();
}

IContinuousPanelControlPtr NotationSceneBase::continuousPanelControl()
{
    return m_continuousPanel.control();
}

// The host

void NotationSceneBase::requestFocus()
{
}

void NotationSceneBase::setTextInputActive(bool)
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

void NotationSceneBase::showContextMenu(ElementType elementType, const std::optional<PointF>& viewPos)
{
    TRACEFUNC;

    if (view()->readonly()) {
        return;
    }

    const SizeF viewSize = m_view->viewSize();
    const PointF pos = viewPos ? *viewPos : PointF(viewSize.width() / 2.0, viewSize.height() / 2.0);

    openContextMenu(elementType, pos);
}

void NotationSceneBase::hideContextMenu()
{
    TRACEFUNC;

    if (m_isContextMenuOpen) {
        closeContextMenu();
    }
}

void NotationSceneBase::setContextMenuOpen(bool open)
{
    m_isContextMenuOpen = open;
}

void NotationSceneBase::showSearch()
{
}

void NotationSceneBase::showElementPopup(ElementType elementType)
{
    TRACEFUNC;

    const ElementPopupType popupType = elementPopupType(elementType);
    if (m_currentElementPopupType == popupType) {
        // Don't do anything if a popup of this type is already open...
        return;
    }

    m_currentElementPopupType = popupType;
    openElementPopup(popupType);
}

void NotationSceneBase::hideElementPopup(ElementPopupType popupType)
{
    TRACEFUNC;

    if (m_currentElementPopupType == ElementPopupType::Undefined) {
        // Popup is already hidden...
        return;
    }

    // Hide the popup if the type matches the currently open type, or if no type was specified
    if (popupType == m_currentElementPopupType || popupType == ElementPopupType::Undefined) {
        m_currentElementPopupType = ElementPopupType::Undefined;
        closeElementPopup();
    }
}

void NotationSceneBase::toggleElementPopup(ElementType elementType)
{
    if (m_currentElementPopupType != ElementPopupType::Undefined) {
        hideElementPopup(elementPopupType(elementType));
        return;
    }

    showElementPopup(elementType);
}

bool NotationSceneBase::isElementPopupOpen(ElementPopupType popupType) const
{
    return m_currentElementPopupType == popupType;
}

void NotationSceneBase::setElementPopupOpen(ElementPopupType popupType)
{
    m_currentElementPopupType = popupType;
}

void NotationSceneBase::zoomIn()
{
    m_view->zoomIn();
}

void NotationSceneBase::zoomOut()
{
    m_view->zoomOut();
}

void NotationSceneBase::scrollHorizontal(double position)
{
    m_view->scrollHorizontal(position);
}

void NotationSceneBase::scrollVertical(double position)
{
    m_view->scrollVertical(position);
}

bool NotationSceneBase::moveCanvas(double dx, double dy)
{
    return m_view->moveCanvas(dx, dy);
}

void NotationSceneBase::openContextMenu(ElementType, const PointF&)
{
}

void NotationSceneBase::closeContextMenu()
{
}

void NotationSceneBase::openElementPopup(ElementPopupType)
{
}

void NotationSceneBase::closeElementPopup()
{
}
