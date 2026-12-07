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
    : NotationViewBase(iocCtx),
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
    : NotationViewBase(getContext),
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

NotationSceneBase::~NotationSceneBase() = default;

void NotationSceneBase::initControlSlots()
{
    // The geometry of the loop markers is changed in the logical coordinates, the scene redraws the whole view
    m_loopInMarker.setOnChanged([this]() { scheduleRedraw(); });
    m_loopOutMarker.setOnChanged([this]() { scheduleRedraw(); });

    // The controls of the host may change their look by themselves
    m_noteInputCursor.setOnChanged([this]() { scheduleRedraw(); });
    m_noteInputRuler.setOnChanged([this]() { scheduleRedraw(); });
    m_pendingTupletMarker.setOnChanged([this]() { scheduleRedraw(); });
    m_continuousPanel.setOnChanged([this]() { scheduleRedraw(); });
}

void NotationSceneBase::onNotationSet()
{
    NotationViewBase::onNotationSet();

    const INotationPtr notation = this->notation();
    m_noteInputCursor.setNotation(notation);
    m_noteInputRuler.setNotation(notation);
    m_pendingTupletMarker.setNotation(notation);
    m_loopInMarker.setNotation(notation);
    m_loopOutMarker.setNotation(notation);
    m_playbackCursor.setNotation(notation);
    m_continuousPanel.setNotation(notation);
}

void NotationSceneBase::subscribeToNotation()
{
    const INotationPtr notation = this->notation();

    NotationViewBase::subscribeToNotation();

    notation->interaction()->noteInput()->stateChanged().onNotify(this, [this]() {
        onNoteInputStateChanged();
    });

    notation->interaction()->shadowNoteChanged().onReceive(this, [this](bool visible) {
        onShadowNoteChanged(visible);
    });

    onNoteInputStateChanged();

    updateLoopMarkers();
    // FIXME: only un-/re-subscribe when master notation changes
    notation->masterNotation()->playback()->loopBoundariesChanged().onNotify(this, [this]() {
        updateLoopMarkers();
        scheduleRedraw();
    });
}

void NotationSceneBase::unsubscribeFromNotation()
{
    const INotationPtr notation = this->notation();

    m_playbackPageCache = PlaybackPageCache();

    NotationViewBase::unsubscribeFromNotation();

    notation->interaction()->noteInput()->stateChanged().disconnect(this);
    notation->interaction()->shadowNoteChanged().disconnect(this);

    notation->masterNotation()->playback()->loopBoundariesChanged().disconnect(this);
}

void NotationSceneBase::onNotationChanged(const RectF& logicRect)
{
    m_playbackPageCache = PlaybackPageCache();

    updateLoopMarkers();
    updateShadowNoteVisibility();
    NotationViewBase::onNotationChanged(logicRect);
}

void NotationSceneBase::onScoreChanged()
{
    // The layout may delete the cached page
    m_playbackPageCache = PlaybackPageCache();

    NotationViewBase::onScoreChanged();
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

void NotationSceneBase::resetMatrix()
{
    m_shadowNoteRect = RectF();
    m_previewMeasureRect = RectF();

    NotationViewBase::resetMatrix();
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

    NotationViewBase::onMatrixChanged(oldMatrix, newMatrix, overrideZoomType);
}

double NotationSceneBase::continuousPanelWidth()
{
    return m_continuousPanel->width();
}

// Paint

void NotationSceneBase::paintView(Painter* painter, const RectF& viewRect)
{
    TRACEFUNC;

    if (!notation() || isViewSizeEmpty()) {
        return;
    }

    NotationViewBase::paintView(painter, viewRect);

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
