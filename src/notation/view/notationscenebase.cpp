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
#include "engraving/dom/shadownote.h"
#include "engraving/dom/textbase.h"
#include "engraving/dom/system.h"

#include "engraving/dom/masterscore.h"

#include "../inotationelements.h"
#include "../imasternotation.h"
#include "../inotationautomation.h"
#include "../inotationnoteinput.h"
#include "../inotationpainting.h"
#include "../inotationplayback.h"
#include "../inotationstyle.h"
#include "elementpopuptypes.h"
#include "controls/continuouspanel.h"
#include "controls/loopmarker.h"
#include "controls/notationruler.h"
#include "controls/noteinputcursor.h"
#include "controls/pendingtupletmarker.h"
#include "controls/playbackcursor.h"
#include "../inotationinteraction.h"
#include "../inotationviewstate.h"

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
    // The geometry of the loop markers is changed in the logical coordinates, the scene redraws the whole view
    m_loopInMarker.setOnChanged([this]() { scheduleRedraw(); });
    m_loopOutMarker.setOnChanged([this]() { scheduleRedraw(); });
    m_playbackCursor.setOnChanged([this]() { onPlaybackCursorChanged(); });
}

NotationSceneBase::NotationSceneBase(const muse::Contextable* contextSource)
    : muse::Contextable(contextSource),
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
    // The geometry of the loop markers is changed in the logical coordinates, the scene redraws the whole view
    m_loopInMarker.setOnChanged([this]() { scheduleRedraw(); });
    m_loopOutMarker.setOnChanged([this]() { scheduleRedraw(); });
    m_playbackCursor.setOnChanged([this]() { onPlaybackCursorChanged(); });
}

NotationSceneBase::~NotationSceneBase()
{
    if (m_viewController) {
        m_viewController->deinit();
    }
}

void NotationSceneBase::init()
{
    if (m_viewController) {
        return;
    }

    m_viewController = std::make_unique<NotationViewController>(this, iocContext());
    m_viewController->setReadonly(m_readonly);
    m_viewController->init();

    m_inputController = createInputController();
    m_inputController->setReadonly(m_readonly);
    m_inputController->init();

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

std::unique_ptr<NotationViewInputController> NotationSceneBase::createInputController()
{
    return std::make_unique<NotationViewInputController>(this, m_viewController.get(), iocContext());
}

NotationViewController* NotationSceneBase::viewController() const
{
    return m_viewController.get();
}

NotationViewInputController* NotationSceneBase::inputController() const
{
    return m_inputController.get();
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

    m_noteInputCursor.setNotation(notation);
    m_noteInputRuler.setNotation(notation);
    m_pendingTupletMarker.setNotation(notation);
    m_loopInMarker.setNotation(notation);
    m_loopOutMarker.setNotation(notation);
    m_playbackCursor.setNotation(notation);
    m_continuousPanel.setNotation(notation);

    if (m_notation) {
        subscribeToPlayback();
        subscribeToNotation();
    }

    m_notationChanged.notify();
}

muse::async::Notification NotationSceneBase::notationChanged() const
{
    return m_notationChanged;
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
        m_pageCache.clear();
        onNotationChanged(logicRect);
    });

    // Layout may delete the cached page before notationChanged is sent
    m_notation->elements()->msScore()->changesChannel().onReceive(this, [this](const ScoreChanges&) {
        updateContent();
        m_pageCache.clear();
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

    m_notation->interaction()->noteInput()->stateChanged().onNotify(this, [this]() {
        onNoteInputStateChanged();
    });

    m_notation->interaction()->shadowNoteChanged().onReceive(this, [this](bool visible) {
        onShadowNoteChanged(visible);
    });

    m_notation->interaction()->textCursorBlinkingChanged().onNotify(this, [this]() {
        updateTextCursorBlinking();
    });

    m_notation->interaction()->textEditingStarted().onNotify(this, [this]() {
        updateTextCursorBlinking();
        setTextInputActive(true);
    });

    m_notation->interaction()->textEditingEnded().onReceive(this, [this](const TextBase*) {
        updateTextCursorBlinking();
        setTextInputActive(false);
    });

    m_notation->interaction()->noteInput()->noteInputStarted().onReceive(this, [this](bool focusNotation) {
        if (focusNotation) {
            requestFocus();
        }
    });

    onNoteInputStateChanged();
    updateTextCursorBlinking();
    updatePlayingState();

    updateLoopMarkers();
    // FIXME: only un-/re-subscribe when master notation changes
    m_notation->masterNotation()->playback()->loopBoundariesChanged().onNotify(this, [this]() {
        updateLoopMarkers();
        scheduleRedraw();
    });
}

void NotationSceneBase::unsubscribeFromNotation()
{
    m_pageCache.clear();

    m_notation->viewState()->matrixChanged().disconnect(this);
    m_notation->notationChanged().disconnect(this);
    m_notation->elements()->msScore()->changesChannel().disconnect(this);
    m_notation->interaction()->selectionChanged().disconnect(this);
    m_notation->interaction()->showItemRequested().disconnect(this);
    m_notation->viewModeChanged().disconnect(this);
    m_notation->interaction()->noteInput()->stateChanged().disconnect(this);
    m_notation->interaction()->shadowNoteChanged().disconnect(this);
    m_notation->interaction()->textCursorBlinkingChanged().disconnect(this);
    m_notation->interaction()->textEditingStarted().disconnect(this);
    m_notation->interaction()->textEditingEnded().disconnect(this);
    m_notation->interaction()->noteInput()->noteInputStarted().disconnect(this);

    m_nextTextCursorBlink.reset();
    m_notation->masterNotation()->playback()->loopBoundariesChanged().disconnect(this);
}

void NotationSceneBase::onNotationChanged(const RectF& logicRect)
{
    updateLoopMarkers();
    updateShadowNoteVisibility();
    scheduleRedraw(logicRect.isValid() ? fromLogical(logicRect) : RectF());
}

void NotationSceneBase::onScoreChanged()
{
}

void NotationSceneBase::updateLoopMarkers()
{
    TRACEFUNC;

    if (!m_notation) {
        return;
    }

    const LoopBoundaries& loop = m_notation->masterNotation()->playback()->loopBoundaries();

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
    INotationInteractionPtr interaction = m_notation ? m_notation->interaction() : nullptr;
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

    INotationInteractionPtr interaction = m_notation->interaction();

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
    m_isMainView = isMainView;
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
        if (m_notation) {
            m_notation->interaction()->blinkTextCursor();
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
    if (!m_notation) {
        return;
    }

    const INotationPlaybackPtr playback = m_notation->masterNotation()->playback();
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

    IPlaybackCursorControl* playbackCursor = m_playbackCursor.control();
    playbackCursor->move(tick);
    const RectF cursorRect = playbackCursor->geometry();

    if (!playbackCursor->visible() || cursorRect.isNull()) {
        return;
    }

    if (!notationConfiguration()->isAutomaticallyPanEnabled()) {
        return;
    }

    if ((m_notation->viewMode() == engraving::LayoutMode::LINE) && m_isSmoothPanningEnabled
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
    const int halfPeriodMs = notationViewConfiguration()->cursorFlashTimeMs() / 2;
    const bool blinking = m_isMainView && m_notation && m_notation->interaction()->isTextCursorBlinking() && halfPeriodMs > 0;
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

Pixmap NotationSceneBase::foregroundWallpaper() const
{
    return Pixmap();
}

bool NotationSceneBase::readonly() const
{
    return m_readonly;
}

void NotationSceneBase::setReadonly(bool readonly)
{
    m_readonly = readonly;

    if (m_viewController) {
        m_viewController->setReadonly(readonly);
    }

    if (m_inputController) {
        m_inputController->setReadonly(readonly);
    }
}

bool NotationSceneBase::publishMode() const
{
    return m_publishMode;
}

void NotationSceneBase::setPublishMode(bool publishMode)
{
    m_publishMode = publishMode;
}

// Paint

void NotationSceneBase::paint(Painter* painter, const RectF& viewRect)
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
    paintInteraction(painter);
    paintControls(painter);
}

void NotationSceneBase::paintNotation(Painter* painter, const RectF& viewRect)
{
    INotationPainting::ViewOptions viewOpt;
    viewOpt.frameRect = toLogical(viewRect);
    viewOpt.isPrinting = m_publishMode || m_readonly;
    viewOpt.isAutomation = m_notation->masterNotation()->automation()->isAutomationModeEnabled();
    viewOpt.pageWallpaper = foregroundWallpaper();
    viewOpt.isPaintInteraction = false;
    m_notation->painting()->paintView(painter, viewOpt);
}

void NotationSceneBase::paintInteraction(Painter* painter)
{
    if (m_publishMode || m_readonly) {
        return;
    }

    m_notation->painting()->paintInteraction(painter);
}

void NotationSceneBase::paintControls(Painter* painter)
{
    const INotationNoteInputPtr noteInput = m_notation->interaction()->noteInput();
    const bool isNoteInput = noteInput->isNoteInputMode() && !m_publishMode;
    const bool isRuler = isNoteInput && noteInput->usingNoteInputMethod(NoteInputMethod::BY_DURATION)
                         && !notationConfiguration()->useNoteInputCursorInInputByDuration();
    m_noteInputRuler.setVisible(isRuler);
    m_noteInputCursor.setVisible(isNoteInput && !isRuler);
    m_pendingTupletMarker.setVisible(isNoteInput);

    const bool isContinuousView = m_notation->viewMode() == engraving::LayoutMode::LINE;
    m_continuousPanel.setVisible(isContinuousView);

    SceneControlContext ctx;
    ctx.transform = &m_transform;
    ctx.paintOptions.invertColors = notationViewConfiguration()->shouldInvertScore();
    if (isContinuousView) {
        ctx.foregroundWallpaper = foregroundWallpaper();
    }

    for (INotationSceneControl* control : controlsInPaintOrder()) {
        control->paint(painter, ctx);
    }
}

std::vector<INotationSceneControl*> NotationSceneBase::controlsInPaintOrder()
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

std::vector<INotationSceneControl*> NotationSceneBase::visibleControls()
{
    std::vector<INotationSceneControl*> result;
    for (INotationSceneControl* control : controlsInPaintOrder()) {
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
    return m_noteInputCursor.sharedControl();
}

INotationSceneControlPtr NotationSceneBase::noteInputRulerControl()
{
    return m_noteInputRuler.sharedControl();
}

INotationSceneControlPtr NotationSceneBase::pendingTupletMarkerControl()
{
    return m_pendingTupletMarker.sharedControl();
}

ILoopMarkerControlPtr NotationSceneBase::loopMarkerControl(LoopBoundaryType type)
{
    return type == LoopBoundaryType::LoopOut ? m_loopOutMarker.sharedControl() : m_loopInMarker.sharedControl();
}

IPlaybackCursorControlPtr NotationSceneBase::playbackCursorControl()
{
    return m_playbackCursor.sharedControl();
}

IContinuousPanelControlPtr NotationSceneBase::continuousPanelControl()
{
    return m_continuousPanel.sharedControl();
}

void NotationSceneBase::onShowItemRequested(const INotationInteraction::ShowItemRequest& request)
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

bool NotationSceneBase::adjustCanvasPosition(const RectF& logicRect, bool adjustVertically)
{
    TRACEFUNC;

    if (!m_notation) {
        return false;
    }

    RectF viewRect = viewport();
    PointF pos = viewRect.topLeft();

    // Account for continuous panel if panning in continuous view
    double panelWidth = 0;
    if (m_notation->viewMode() == engraving::LayoutMode::LINE) {
        panelWidth = m_continuousPanel->width();
    }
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

    if (showRect.left() < viewRect.left()) {
        pos.setX(showRect.left() - border - panelWidth);
    } else if (showRect.left() > viewRect.right()) {
        pos.setX(showRect.right() - viewWidth() / _scale + border);
    } else if (viewRect.width() >= showRect.width() && showRect.right() > viewRect.right()) {
        pos.setX(showRect.left() - border - panelWidth);
    }

    if (adjustVertically) {
        if (showRect.top() < viewRect.top() && showRect.bottom() < viewRect.bottom()) {
            pos.setY(showRect.top() - border);
        } else if (showRect.top() > viewRect.bottom()) {
            pos.setY(showRect.bottom() - viewHeight() / _scale + border);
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

    if (m_pageCache.adjustVerticallyDuringPlayback.has_value()) {
        return m_pageCache.adjustVerticallyDuringPlayback.value();
    }

    int nonEmptySystemCount = 0;
    m_pageCache.adjustVerticallyDuringPlayback = false;

    for (const System* system : page->systems()) {
        if (!system->staves().empty()) {
            nonEmptySystemCount++;
        }

        if (nonEmptySystemCount > 1) {
            m_pageCache.adjustVerticallyDuringPlayback = true;
            break;
        }
    }

    return m_pageCache.adjustVerticallyDuringPlayback.value();
}

const Page* NotationSceneBase::pageByPoint(const PointF& point) const
{
    if (m_pageCache.page) {
        const RectF r = m_pageCache.page->ldata()->bbox().translated(m_pageCache.page->pos());
        if (r.contains(point)) {
            return m_pageCache.page;
        }
    }

    m_pageCache.clear();

    m_pageCache.page = m_notation ? m_notation->elements()->pageByPoint(point) : nullptr;

    return m_pageCache.page;
}

PointF NotationSceneBase::alignToCurrentPageBorder(const RectF& showRect, const PointF& pos) const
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

void NotationSceneBase::adjustToViewSize()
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

void NotationSceneBase::initZoomAndPosition()
{
    initZoomAndCanvasPosition();
}

void NotationSceneBase::initZoomAndCanvasPosition()
{
    if (m_notation && m_viewController && !m_notation->viewState()->isMatrixInited()) {
        m_viewController->initZoom();
        m_viewController->initCanvasPos();
    }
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
    m_shadowNoteRect = RectF();
    m_previewMeasureRect = RectF();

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

void NotationSceneBase::onMatrixChanged(const Transform& oldMatrix, const Transform& newMatrix, bool overrideZoomType)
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

    if (m_syncMatrixWithViewState && !m_isLocalMatrixUpdate && m_notation) {
        m_notation->viewState()->setMatrix(newMatrix, this);

        if (overrideZoomType) {
            m_notation->viewState()->setZoomType(ZoomType::Percentage);
        }
    }

    scheduleRedraw();

    m_matrixChanged.notify();
}

void NotationSceneBase::onCanvasMoved()
{
    m_autoScrollSuppressedUntil = currentTime() + std::chrono::seconds(2);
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

void NotationSceneBase::showContextMenu(ElementType elementType, const PointF& viewPos)
{
    TRACEFUNC;

    if (m_readonly) {
        return;
    }

    PointF pos = viewPos;
    if (pos.isNull()) {
        pos = PointF(viewWidth() / 2, viewHeight() / 2);
    }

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

void NotationSceneBase::requestFocus()
{
}

void NotationSceneBase::setTextInputActive(bool)
{
}
