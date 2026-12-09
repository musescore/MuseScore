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

#include "engraving/dom/page.h"
#include "engraving/dom/shadownote.h"
#include "engraving/dom/system.h"
#include "engraving/dom/textbase.h"

#include "../imasternotation.h"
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
}

NotationSceneBase::~NotationSceneBase()
{
    if (m_view) {
        m_view->setClient(nullptr);
    }
}

void NotationSceneBase::setView(NotationViewBase* view)
{
    if (m_view) {
        m_view->setClient(nullptr);
    }

    m_view.reset(view);

    if (m_view) {
        m_view->setClient(this);
    }
}

INotationView* NotationSceneBase::view() const
{
    return m_view.get();
}

NotationViewBase* NotationSceneBase::notationView() const
{
    return m_view.get();
}

void NotationSceneBase::initControlSlots()
{
    // The geometry of the loop markers is changed in the logical coordinates, the scene redraws the whole view
    m_loopInMarker.setOnChanged([this]() { scheduleRedraw(); });
    m_loopOutMarker.setOnChanged([this]() { scheduleRedraw(); });
    m_playbackCursor.setOnChanged([this]() { onPlaybackCursorChanged(); });

    // The controls of the host may change their look by themselves
    m_noteInputCursor.setOnChanged([this]() { scheduleRedraw(); });
    m_noteInputRuler.setOnChanged([this]() { scheduleRedraw(); });
    m_pendingTupletMarker.setOnChanged([this]() { scheduleRedraw(); });
    m_continuousPanel.setOnChanged([this]() { scheduleRedraw(); });
}

void NotationSceneBase::init()
{
    if (m_inputController) {
        return;
    }

    m_view->init();

    // The commands of the UI (the context menu of the selection, the search, the popups) are the scene's
    m_view->viewController()->setScene(this);

    m_inputController = createInputController();
    m_inputController->setReadonly(m_view->readonly());
    m_inputController->init();
}

std::unique_ptr<NotationSceneInputController> NotationSceneBase::createInputController()
{
    return std::make_unique<NotationSceneInputController>(m_view.get(), this, m_view->viewController(), iocContext());
}

NotationSceneInputController* NotationSceneBase::inputController() const
{
    return m_inputController.get();
}

void NotationSceneBase::setReadonly(bool readonly)
{
    if (m_inputController) {
        m_inputController->setReadonly(readonly);
    }

    if (m_view) {
        m_view->setReadonly(readonly);
    }
}

void NotationSceneBase::onNotationSet()
{
    const INotationPtr notation = this->notation();
    m_noteInputCursor.setNotation(notation);
    m_noteInputRuler.setNotation(notation);
    m_pendingTupletMarker.setNotation(notation);
    m_loopInMarker.setNotation(notation);
    m_loopOutMarker.setNotation(notation);
    m_playbackCursor.setNotation(notation);
    m_continuousPanel.setNotation(notation);
}

void NotationSceneBase::onNotationSubscribed()
{
    const INotationPtr notation = this->notation();

    subscribeToPlayback();

    notation->interaction()->noteInput()->stateChanged().onNotify(this, [this]() {
        onNoteInputStateChanged();
    });

    notation->interaction()->shadowNoteChanged().onReceive(this, [this](bool visible) {
        onShadowNoteChanged(visible);
    });

    notation->interaction()->textCursorBlinkingChanged().onNotify(this, [this]() {
        updateTextCursorBlinking();
    });

    notation->interaction()->textEditingStarted().onNotify(this, [this]() {
        updateTextCursorBlinking();
        setTextInputActive(true);
    });

    notation->interaction()->textEditingEnded().onReceive(this, [this](const TextBase*) {
        updateTextCursorBlinking();
        setTextInputActive(false);
    });

    notation->interaction()->noteInput()->noteInputStarted().onReceive(this, [this](bool focusNotation) {
        if (focusNotation) {
            requestFocus();
        }
    });

    onNoteInputStateChanged();
    updateTextCursorBlinking();
    updatePlayingState();

    updateLoopMarkers();
    // FIXME: only un-/re-subscribe when master notation changes
    notation->masterNotation()->playback()->loopBoundariesChanged().onNotify(this, [this]() {
        updateLoopMarkers();
        scheduleRedraw();
    });
}

void NotationSceneBase::onNotationUnsubscribing()
{
    const INotationPtr notation = this->notation();

    m_playbackPageCache = PlaybackPageCache();

    // The end of the editing of the text is not received after the unsubscription
    if (notation->interaction()->isTextEditingStarted()) {
        setTextInputActive(false);
    }

    notation->interaction()->noteInput()->stateChanged().disconnect(this);
    notation->interaction()->shadowNoteChanged().disconnect(this);
    notation->interaction()->textCursorBlinkingChanged().disconnect(this);
    notation->interaction()->textEditingStarted().disconnect(this);
    notation->interaction()->textEditingEnded().disconnect(this);
    notation->interaction()->noteInput()->noteInputStarted().disconnect(this);

    m_nextTextCursorBlink.reset();
    notation->masterNotation()->playback()->loopBoundariesChanged().disconnect(this);
}

void NotationSceneBase::onNotationChanged(const RectF&)
{
    m_playbackPageCache = PlaybackPageCache();

    updateLoopMarkers();
    updateShadowNoteVisibility();
}

void NotationSceneBase::onScoreChanged()
{
    // The layout may delete the cached page
    m_playbackPageCache = PlaybackPageCache();
}

void NotationSceneBase::updateLoopMarkers()
{
    TRACEFUNC;

    const INotationPtr notation = this->notation();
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
    scheduleRedraw();
}

void NotationSceneBase::updateShadowNoteVisibility()
{
    const INotationPtr notation = this->notation();
    INotationInteractionPtr interaction = notation ? notation->interaction() : nullptr;
    const ShadowNote* shadowNote = interaction ? interaction->shadowNote() : nullptr;
    if (!shadowNote || !shadowNote->visible()) {
        m_shadowNoteRect = RectF();
        m_previewMeasureRect = RectF();
        return;
    }

    if (interaction->noteInput()->isNoteInputMode()) {
        //! NOTE: The following may actually hide the shadow note
        //! if the position is no longer valid...
        interaction->showShadowNoteForPosition(toLogical(pointerPosition()));
    } else {
        interaction->hideShadowNote();
        m_shadowNoteRect = RectF();
        m_previewMeasureRect = RectF();
    }
}

void NotationSceneBase::onShadowNoteChanged(bool visible)
{
    if (m_shadowNoteRect.isValid()) {
        scheduleRedraw(m_shadowNoteRect);
    }

    if (m_previewMeasureRect.isValid()) {
        scheduleRedraw(m_previewMeasureRect);
    }

    if (!visible) {
        m_shadowNoteRect = RectF();
        m_previewMeasureRect = RectF();
        return;
    }

    INotationInteractionPtr interaction = notation()->interaction();

    RectF shadowNoteRect = fromLogical(interaction->shadowNoteRect());

    if (shadowNoteRect.isValid()) {
        scheduleRedraw(shadowNoteRect);
    }

    m_shadowNoteRect = shadowNoteRect;

    RectF previewMeasureRect = fromLogical(interaction->previewMeasureRect());

    if (previewMeasureRect.isValid()) {
        scheduleRedraw(previewMeasureRect);
    }

    m_previewMeasureRect = previewMeasureRect;
}

// Time

static constexpr std::chrono::milliseconds PLAYBACK_CURSOR_UPDATE_INTERVAL(23); // ~43 FPS (1024 buffer + 44100)

bool NotationSceneBase::isMainView() const
{
    return m_isMainView;
}

void NotationSceneBase::setIsMainView(bool isMainView)
{
    if (m_isMainView == isMainView) {
        return;
    }

    m_isMainView = isMainView;
    onIsMainViewChanged();
}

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

void NotationSceneBase::onIsMainViewChanged()
{
}

void NotationSceneBase::onPlaybackCursorChanged()
{
    scheduleRedraw();
}

void NotationSceneBase::advance(TimePoint now)
{
    if (m_isPlaying) {
        updatePlaybackCursorInterpolated(now);
        m_nextPlaybackCursorUpdate = now + PLAYBACK_CURSOR_UPDATE_INTERVAL;
    }

    if (m_nextTextCursorBlink && now >= *m_nextTextCursorBlink) {
        if (const INotationPtr notation = this->notation()) {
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
        scheduleRedraw();
    }

    scheduleAdvance();
}

void NotationSceneBase::updatePlaybackCursorInterpolated(TimePoint now)
{
    const INotationPtr notation = this->notation();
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

    if ((notation()->viewMode() == engraving::LayoutMode::LINE) && m_isSmoothPanningEnabled
        && adjustCanvasPositionSmoothPan(cursorRect)) {
        return;
    }

    if (now >= m_autoScrollSuppressedUntil) {
        bool adjustVertically = shouldAdjustCanvasVerticallyDuringPlayback(cursorRect);
        adjustCanvasPosition(cursorRect, adjustVertically);
    }
}

void NotationSceneBase::updateTextCursorBlinking()
{
    // Only the main view drives the blinking, otherwise every view of the notation (e.g. the navigator) would toggle the cursor
    const INotationPtr notation = this->notation();
    const int halfPeriodMs = notationViewConfiguration()->cursorFlashTimeMs() / 2;
    const bool blinking = m_isMainView && notation && notation->interaction()->isTextCursorBlinking() && halfPeriodMs > 0;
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
    RectF viewRect = viewport();
    PointF pos(logicRect.x() - (viewRect.width() / 2), viewRect.y());

    if (!viewport().intersects(logicRect)) {
        pos.setY(logicRect.y() - (viewRect.height() / 2));
    }

    return moveCanvasToPosition(pos);
}

bool NotationSceneBase::shouldAdjustCanvasVerticallyDuringPlayback(const RectF& cursorRect)
{
    if (!viewport().intersects(cursorRect)) {
        return true;
    }

    const Page* page = pageByPoint(cursorRect.topRight());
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

// The matrix

void NotationSceneBase::onBeforeScaling()
{
    hideElementPopup();
}

void NotationSceneBase::onBeforeResetMatrix()
{
    m_shadowNoteRect = RectF();
    m_previewMeasureRect = RectF();
}

void NotationSceneBase::onMatrixChanged(const Transform& oldMatrix, const Transform& newMatrix, bool)
{
    Transform oldMatrixInverted = oldMatrix.inverted();

    if (m_shadowNoteRect.isValid()) {
        RectF logicRect = oldMatrixInverted.map(m_shadowNoteRect);
        m_shadowNoteRect = newMatrix.map(logicRect);
    }

    if (m_previewMeasureRect.isValid()) {
        RectF logicRect = oldMatrixInverted.map(m_previewMeasureRect);
        m_previewMeasureRect = newMatrix.map(logicRect);
    }
}

void NotationSceneBase::onCanvasMoved()
{
    m_autoScrollSuppressedUntil = currentTime() + std::chrono::seconds(2);

    hideElementPopup();
}

double NotationSceneBase::continuousPanelWidth()
{
    return m_continuousPanel->width();
}

// Paint

void NotationSceneBase::paint(Painter* painter, const RectF& viewRect)
{
    TRACEFUNC;

    if (!notation() || isViewSizeEmpty()) {
        return;
    }

    m_view->paintView(painter, viewRect);

    paintInteraction(painter);
    paintControls(painter);
}

void NotationSceneBase::paintInteraction(Painter* painter)
{
    const INotationPtr notation = this->notation();
    if (!notation || publishMode() || readonly()) {
        return;
    }

    notation->painting()->paintInteraction(painter);
}

void NotationSceneBase::paintControls(Painter* painter)
{
    const INotationPtr notation = this->notation();
    if (!notation) {
        return;
    }

    const INotationNoteInputPtr noteInput = notation->interaction()->noteInput();
    const bool isNoteInput = noteInput->isNoteInputMode() && !publishMode();
    const bool isRuler = isNoteInput && noteInput->usingNoteInputMethod(NoteInputMethod::BY_DURATION)
                         && !notationConfiguration()->useNoteInputCursorInInputByDuration();
    m_noteInputRuler.setVisible(isRuler);
    m_noteInputCursor.setVisible(isNoteInput && !isRuler);
    m_pendingTupletMarker.setVisible(isNoteInput);

    const bool isContinuousView = notation->viewMode() == engraving::LayoutMode::LINE;
    m_continuousPanel.setVisible(isContinuousView);

    SceneControlContext ctx;
    ctx.transform = &viewTransform();
    ctx.paintOptions.invertColors = notationViewConfiguration()->shouldInvertScore();
    if (isContinuousView) {
        ctx.foregroundWallpaper = foregroundWallpaper();
    }

    for (const INotationSceneControlPtr& control : controlsInPaintOrder()) {
        control->paint(painter, ctx);
    }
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

    if (readonly()) {
        return;
    }

    const PointF pos = viewPos ? *viewPos : PointF(viewWidth() / 2, viewHeight() / 2);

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

// The view

INotationPtr NotationSceneBase::notation() const
{
    return m_view ? m_view->notation() : nullptr;
}

void NotationSceneBase::scheduleRedraw(const RectF& viewRect)
{
    if (m_view) {
        m_view->scheduleRedraw(viewRect);
    }
}

PointF NotationSceneBase::toLogical(const PointF& point) const
{
    return m_view->toLogical(point);
}

RectF NotationSceneBase::fromLogical(const RectF& rect) const
{
    return m_view->fromLogical(rect);
}

RectF NotationSceneBase::viewport() const
{
    return m_view->viewport();
}

const ViewTransform& NotationSceneBase::viewTransform() const
{
    return m_view->viewTransform();
}

bool NotationSceneBase::readonly() const
{
    return m_view && m_view->readonly();
}

bool NotationSceneBase::publishMode() const
{
    return m_view && m_view->publishMode();
}

double NotationSceneBase::viewWidth() const
{
    return m_view ? m_view->viewWidth() : 0.0;
}

double NotationSceneBase::viewHeight() const
{
    return m_view ? m_view->viewHeight() : 0.0;
}

const Page* NotationSceneBase::pageByPoint(const PointF& point) const
{
    return m_view->pageByPoint(point);
}

bool NotationSceneBase::moveCanvasToPosition(const PointF& logicPos)
{
    return m_view->moveCanvasToPosition(logicPos);
}

bool NotationSceneBase::adjustCanvasPosition(const RectF& logicRect, bool adjustVertically)
{
    return m_view->adjustCanvasPosition(logicRect, adjustVertically);
}

bool NotationSceneBase::isViewSizeEmpty() const
{
    return !m_view || m_view->isViewSizeEmpty();
}

Pixmap NotationSceneBase::foregroundWallpaper() const
{
    return m_view ? m_view->foregroundWallpaper() : Pixmap();
}
