/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "abstractnotationpaintview.h"

#include "qtplaybackcursor.h"

#include <QCursor>
#include <QDrag>
#include <QGuiApplication>
#include <QMimeData>
#include <QPainter>
#include <QPixmap>
#include <QScreen>
#include <QtMath>

#include "async/async.h"

#include "engraving/dom/mscore.h"
#include "engraving/dom/page.h"
#include "engraving/dom/score.h"
#include "engraving/dom/shadownote.h"
#include "engraving/dom/system.h"

#include "notation/imasternotation.h" // IWYU pragma: keep
#include "notation/inotationaccessibility.h" // IWYU pragma: keep
#include "notation/inotationautomation.h"
#include "notation/inotationelements.h"
#include "notation/inotationnoteinput.h"
#include "notation/inotationpainting.h" // IWYU pragma: keep
#include "notation/inotationselection.h"
#include "notation/inotationstyle.h"
#include "notation/inotationviewstate.h"
#include "notation/view/controls/continuouspanel.h"
#include "notation/view/controls/loopmarker.h"
#include "notation/view/controls/notationruler.h"
#include "notation/view/controls/noteinputcursor.h"
#include "notation/view/controls/pendingtupletmarker.h"

#include "notationscene/internal/qt/qtconvert.h"

#include "log.h"

using namespace mu::notation;
using namespace muse;
using namespace muse::ui;
using namespace muse::draw;

AbstractNotationPaintView::AbstractNotationPaintView(QQuickItem* parent)
    : muse::uicomponents::QuickPaintedView(parent), NotationViewBase(muse::iocCtxForQmlObject(this)),
    m_noteInputCursor([this]() {
    return std::make_shared<NoteInputCursor>(iocContext(), notationViewConfiguration()->thinNoteInputCursor());
}),
    m_ruler([this]() { return std::make_shared<NotationRuler>(iocContext()); }),
    m_pendingTupletMarker([this]() { return std::make_shared<PendingTupletMarker>(iocContext()); }),
    m_loopInMarker([this]() { return std::make_shared<LoopMarker>(engraving::LoopBoundaryType::LoopIn, iocContext()); }),
    m_loopOutMarker([this]() { return std::make_shared<LoopMarker>(engraving::LoopBoundaryType::LoopOut, iocContext()); }),
    m_playbackCursor([this]() { return std::make_shared<PlaybackCursor>(iocContext()); }),
    m_continuousPanel([]() { return std::make_shared<ContinuousPanel>(); })
{
    initControlSlots();

    setFlag(ItemHasContents, true);
    setFlag(ItemAcceptsDrops, true);
    setAcceptedMouseButtons(Qt::AllButtons);

    // Must be connected before the handlers of the size change, they use the size of the transform
    connect(this, &QQuickPaintedItem::widthChanged, this, [this]() {
        setViewSize(SizeF(width(), height()));
    });
    connect(this, &QQuickPaintedItem::heightChanged, this, [this]() {
        setViewSize(SizeF(width(), height()));
    });

    connect(this, &QQuickPaintedItem::widthChanged, this, &AbstractNotationPaintView::onViewSizeChanged);
    connect(this, &QQuickPaintedItem::heightChanged, this, &AbstractNotationPaintView::onViewSizeChanged);

    // The published view doesn't continue the note input of the notation
    notationChanged().onNotify(this, [this]() {
        if (publishMode() && isNoteEnterMode()) {
            notationNoteInput()->endNoteInput(true);
        }
    });

    connect(this, &AbstractNotationPaintView::horizontalScrollChanged, [this]() {
        m_previousHorizontalScrollPosition = startHorizontalScrollPosition();
    });

    connect(this, &AbstractNotationPaintView::verticalScrollChanged, [this]() {
        m_previousVerticalScrollPosition = startVerticalScrollPosition();
    });

    m_textCursorBlinkTimer.onTimeout(this, [this]() {
        if (notation()) {
            notation()->interaction()->blinkTextCursor();
        }
    });

    m_enableAutoScrollTimer.setSingleShot(true);
    connect(&m_enableAutoScrollTimer, &QTimer::timeout, this, [this]() {
        m_autoScrollEnabled = true;
    });

    connect(&m_updatePlaybackCursorInterpolatedTimer, &QTimer::timeout, this, [this]() {
        updatePlaybackCursorInterpolated();
    });
}

AbstractNotationPaintView::~AbstractNotationPaintView()
{
    if (notation() && isMainView()) {
        notation()->accessibility()->setMapToScreenFunc(nullptr);
        notation()->interaction()->setGetViewRectFunc(nullptr);
    }

    if (m_notationAutomationController) {
        m_notationAutomationController->editedPointDataChannel().disconnect(this);
    }
}

void AbstractNotationPaintView::load()
{
    TRACEFUNC;

    // The view can be loaded again (e.g. the preview of another template)
    if (!m_loadCalled) {
        // The cursor of the playback is painted by a separate item, the view only moves it
        m_playbackCursor.setControl(std::make_shared<QtPlaybackCursor>(iocContext()));
    }

    m_loadCalled = true;

    init();

    // The commands of the UI (the context menu of the selection, the search, the popups) are the view's
    viewController()->setScene(this);

    if (!m_inputController) {
        m_inputController = std::make_unique<NotationViewInputController>(this, this, viewController(), iocContext());
        inputController()->setReadonly(readonly());
        inputController()->init();
    }

    // Clip automation lines to the view bounds
    m_automationLinesContainer = new QQuickItem(this);
    m_automationLinesContainer->setClip(true);
    m_automationLinesContainer->setWidth(width());
    m_automationLinesContainer->setHeight(height());
    connect(this, &QQuickItem::widthChanged, m_automationLinesContainer, [this]() {
        m_automationLinesContainer->setWidth(width());
    });
    connect(this, &QQuickItem::heightChanged, m_automationLinesContainer, [this]() {
        m_automationLinesContainer->setHeight(height());
    });

    if (m_notationAutomationController) {
        m_notationAutomationController->editedPointDataChannel().disconnect(this);
    }
    m_notationAutomationController = std::make_unique<NotationAutomationController>(m_automationLinesContainer, iocContext());
    m_notationAutomationController->editedPointDataChannel().onReceive(this, [this](const QPointF& viewPos, const QString& val) {
        if (val.isEmpty()) {
            emit hideAutomationTooltipRequested();
            return;
        }
        emit showAutomationTooltipRequested(viewPos, val);
    });

    m_elapsedTimer.start();

    // Before the notation is loaded: the saved matrix is restored with the constraints of the scrollable area
    setScrollAreaLimited(configuration()->isLimitCanvasScrollArea());

    onNotationSetup();

    initBackground();
    initNavigatorOrientation();

    configuration()->isLimitCanvasScrollAreaChanged().onNotify(this, [this]() {
        setScrollAreaLimited(configuration()->isLimitCanvasScrollArea());
        ensureViewportInsideScrollableArea();

        emit horizontalScrollChanged();
        emit verticalScrollChanged();
        emit viewportChanged();
    }, async::Asyncable::Mode::SetReplace);

    m_isAutomaticallyPanEnabled = notationConfiguration()->isAutomaticallyPanEnabled();
    notationConfiguration()->isAutomaticallyPanEnabledChanged().onNotify(this, [this]() {
        m_isAutomaticallyPanEnabled = notationConfiguration()->isAutomaticallyPanEnabled();
    }, async::Asyncable::Mode::SetReplace);

    m_isSmoothPanningEnabled = configuration()->isSmoothPanning();
    configuration()->isSmoothPanningChanged().onNotify(this, [this]() {
        m_isSmoothPanningEnabled = configuration()->isSmoothPanning();
    }, async::Asyncable::Mode::SetReplace);

    playbackState()->playbackPositionChanged().onReceive(this, [this](secs_t secs) {
        m_lastPlaybackPosition = secs;
        m_lastPlaybackPositionUpdateTimeNs = m_elapsedTimer.nsecsElapsed();
    }, async::Asyncable::Mode::SetReplace);

    playbackState()->isPlayingChanged().onReceive(this, [this](bool) {
        onPlayingChanged();
    }, async::Asyncable::Mode::SetReplace);

    scheduleRedraw();
}

void AbstractNotationPaintView::initBackground()
{
    emit backgroundColorChanged(notationViewConfiguration()->backgroundColor().toQColor());

    notationViewConfiguration()->backgroundChanged().onNotify(this, [this]() {
        emit backgroundColorChanged(notationViewConfiguration()->backgroundColor().toQColor());
        scheduleRedraw();
    }, async::Asyncable::Mode::SetReplace);
}

void AbstractNotationPaintView::initNavigatorOrientation()
{
    notationConfiguration()->canvasOrientation().ch.onReceive(this, [this](muse::Orientation) {
        moveCanvasToPosition(PointF(0, 0));
    }, async::Asyncable::Mode::SetReplace);
}

void AbstractNotationPaintView::scrollHorizontal(qreal position)
{
    TRACEFUNC;

    qreal scrollStep = position - m_previousHorizontalScrollPosition;
    if (qFuzzyIsNull(scrollStep)) {
        return;
    }

    qreal dx = viewTransform().horizontalScrollableSize() * scrollStep;
    moveCanvasHorizontal(-dx);
}

void AbstractNotationPaintView::scrollVertical(qreal position)
{
    TRACEFUNC;

    qreal scrollStep = position - m_previousVerticalScrollPosition;
    if (qFuzzyIsNull(scrollStep)) {
        return;
    }

    qreal dy = viewTransform().verticalScrollableSize() * scrollStep;
    moveCanvasVertical(-dy);
}

void AbstractNotationPaintView::zoomIn()
{
    viewController()->zoomIn();
}

void AbstractNotationPaintView::zoomOut()
{
    viewController()->zoomOut();
}

void AbstractNotationPaintView::selectOnNavigationActive()
{
    TRACEFUNC;

    if (!notation()) {
        return;
    }

    auto interaction = notation()->interaction();
    if (!interaction->selection()->isNone()) {
        return;
    }

    interaction->select(SelectionTarget::FirstItem);
}

void AbstractNotationPaintView::onCurrentNotationChanged()
{
    TRACEFUNC;

    if (notation()) {
        onUnloadNotation(notation());
    }

    setNotation(projectSession()->currentNotation());

    if (!notation()) {
        return;
    }

    onLoadNotation(notation());
}

void AbstractNotationPaintView::onLoadNotation(INotationPtr)
{
    if (viewport().isValid() && !notation()->viewState()->isMatrixInited()) {
        initZoomAndPosition();
    }

    if (publishMode()) {
        notation()->painting()->setViewMode(ViewMode::PAGE);
    } else {
        notation()->painting()->setViewMode(notation()->viewState()->viewMode());
    }

    // The view mode changes the layout, and the subscriptions below that keep the content up to date are not installed yet
    updateContent();

    onNoteInputStateChanged();
    if (isNoteEnterMode()) {
        emit activeFocusRequested();
    }

    INotationInteractionPtr interaction = notationInteraction();

    interaction->noteInput()->stateChanged().onNotify(this, [this]() {
        onNoteInputStateChanged();
    });

    interaction->noteInput()->noteInputStarted().onReceive(this, [this](bool focusNotation) {
        if (focusNotation) {
            emit activeFocusRequested();
        }
    });

    updateTextCursorBlinking();

    interaction->textCursorBlinkingChanged().onNotify(this, [this]() {
        updateTextCursorBlinking();
    });

    interaction->textEditingStarted().onNotify(this, [this]() {
        updateTextCursorBlinking();

        setFlag(ItemAcceptsInputMethod, true);
        setFocus(false); // Remove focus once so that the IME reloads the state
        forceFocusIn();
    });

    interaction->textEditingEnded().onReceive(this, [this](const engraving::TextBase*) {
        updateTextCursorBlinking();

        setFlag(ItemAcceptsInputMethod, false);
        setFocus(false); // Remove focus once so that the IME reloads the state
        forceFocusIn();
    });

    interaction->dropChanged().onNotify(this, [this]() {
        if (!hasActiveFocus()) {
            forceFocusIn(); // grab keyboard focus after element added from palette
        }
    });

    interaction->shadowNoteChanged().onReceive(this, [this](bool visible) {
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

        RectF shadowNoteRect = fromLogical(notationInteraction()->shadowNoteRect());

        if (shadowNoteRect.isValid()) {
            scheduleRedraw(shadowNoteRect);
        }

        m_shadowNoteRect = shadowNoteRect;

        RectF previewMeasureRect = fromLogical(notationInteraction()->previewMeasureRect());

        if (previewMeasureRect.isValid()) {
            scheduleRedraw(previewMeasureRect);
        }

        m_previewMeasureRect = previewMeasureRect;
    });

    // FIXME: only un-/re-subscribe when master notation changes
    m_notationAutomationController->init();
    notationAutomation()->automationModeEnabledChanged().onNotify(this, [this]() {
        scheduleRedraw();
        emit automationModeChanged();
    });

    if (isMainView()) {
        connect(this, &QQuickPaintedItem::focusChanged, this, [this](bool focused) {
            if (notation()) {
                notation()->accessibility()->setEnabled(focused);
            }
        });

        notation()->accessibility()->setMapToScreenFunc([this](const RectF& elementRect) {
            if (elementRect.isEmpty()) {
                return RectF(PointF::fromQPointF(mapToGlobal({ 0, 0 })), SizeF(width(), height()));
            }

            auto res = fromLogical(elementRect);
            res = RectF(PointF::fromQPointF(mapToGlobal(res.topLeft().toQPointF())), SizeF(res.width(), res.height()));

            return res;
        });

        notation()->interaction()->setGetViewRectFunc([this]() {
            return viewport();
        });
    }

    async::Async::call(this, [this](){
        forceFocusIn();
    });

    scheduleRedraw();

    emit horizontalScrollChanged();
    emit verticalScrollChanged();
    emit viewportChanged();
    emit automationModeChanged();
}

void AbstractNotationPaintView::updateTextCursorBlinking()
{
    // Only the main view drives the blinking, otherwise every view of the notation (e.g. the navigator) would toggle the cursor
    const int halfPeriodMs = notationViewConfiguration()->cursorFlashTimeMs() / 2;
    const bool blinking = isMainView() && notation() && notation()->interaction()->isTextCursorBlinking() && halfPeriodMs > 0;
    if (!blinking) {
        m_textCursorBlinkTimer.stop();
        return;
    }

    // This is called on every change of the edited text, so the timer is not stopped and started again:
    // setInterval restarts the active timer (the cursor is shown for the whole period after it was moved)
    m_textCursorBlinkTimer.setInterval(std::chrono::milliseconds(halfPeriodMs));
    m_textCursorBlinkTimer.start();
}

void AbstractNotationPaintView::onUnloadNotation(INotationPtr)
{
    m_textCursorBlinkTimer.stop();

    INotationInteractionPtr interaction = notation()->interaction();
    interaction->noteInput()->stateChanged().disconnect(this);
    interaction->noteInput()->noteInputStarted().disconnect(this);
    interaction->textCursorBlinkingChanged().disconnect(this);
    interaction->textEditingStarted().disconnect(this);
    interaction->textEditingEnded().disconnect(this);
    interaction->dropChanged().disconnect(this);
    interaction->shadowNoteChanged().disconnect(this);
    notationAutomation()->automationModeEnabledChanged().disconnect(this);

    if (isMainView()) {
        disconnect(this, &QQuickPaintedItem::focusChanged, this, nullptr);
        notation()->accessibility()->setMapToScreenFunc(nullptr);
        notation()->interaction()->setGetViewRectFunc(nullptr);
    }
}

void AbstractNotationPaintView::initZoomAndPosition()
{
}

void AbstractNotationPaintView::onNotationChanged(const RectF& logicRect)
{
    m_playbackPageCache = PlaybackPageCache();

    updateLoopMarkers();
    updateShadowNoteVisibility();
    NotationViewBase::onNotationChanged(logicRect);
}

void AbstractNotationPaintView::onScoreChanged()
{
    // The layout may delete the cached page
    m_playbackPageCache = PlaybackPageCache();

    NotationViewBase::onScoreChanged();
}

void AbstractNotationPaintView::onMatrixChanged(const Transform& oldMatrix, const Transform& newMatrix, bool overrideZoomType)
{
    NotationViewBase::onMatrixChanged(oldMatrix, newMatrix, overrideZoomType);

    Transform oldMatrixInverted = oldMatrix.inverted();

    if (m_shadowNoteRect.isValid()) {
        RectF logicRect = oldMatrixInverted.map(m_shadowNoteRect);
        m_shadowNoteRect = newMatrix.map(logicRect);
    }

    if (m_previewMeasureRect.isValid()) {
        RectF logicRect = oldMatrixInverted.map(m_previewMeasureRect);
        m_previewMeasureRect = newMatrix.map(logicRect);
    }

    if (m_notationAutomationController) {
        m_notationAutomationController->setViewMatrix(newMatrix);
    }

    emit horizontalScrollChanged();
    emit verticalScrollChanged();
    emit matrixChanged();
    emit viewportChanged();

    onPlaybackCursorRectChanged();
}

void AbstractNotationPaintView::onViewSizeChanged()
{
    TRACEFUNC;

    if (!notation()) {
        return;
    }

    adjustToViewSize();

    emit horizontalScrollChanged();
    emit verticalScrollChanged();
    emit viewportChanged();

    onPlaybackCursorRectChanged();
}

void AbstractNotationPaintView::updateShadowNoteVisibility()
{
    INotationInteractionPtr interaction = notationInteraction();
    const engraving::ShadowNote* shadowNote = interaction ? interaction->shadowNote() : nullptr;
    if (!shadowNote || !shadowNote->visible()) {
        m_shadowNoteRect = RectF();
        m_previewMeasureRect = RectF();
        return;
    }

    if (isNoteEnterMode()) {
        //! NOTE: The following may actually hide the shadow note
        //! if cursorPos is no longer valid...
        const QPointF cursorPos = mapFromGlobal(QCursor::pos());
        interaction->showShadowNoteForPosition(toLogical(PointF::fromQPointF(cursorPos)));
    } else {
        interaction->hideShadowNote();
        m_shadowNoteRect = RectF();
        m_previewMeasureRect = RectF();
        return;
    }
}

INotationInteractionPtr AbstractNotationPaintView::notationInteraction() const
{
    return notation() ? notation()->interaction() : nullptr;
}

INotationPlaybackPtr AbstractNotationPaintView::notationPlayback() const
{
    return notation() ? notation()->masterNotation()->playback() : nullptr;
}

void AbstractNotationPaintView::setViewCursor(ViewCursor cursor)
{
    switch (cursor) {
    case ViewCursor::Default:
        QQuickItem::setCursor(QCursor());
        break;
    case ViewCursor::DragCopy:
        QQuickItem::setCursor(Qt::DragCopyCursor);
        break;
    case ViewCursor::Forbidden:
        QQuickItem::setCursor(Qt::ForbiddenCursor);
        break;
    }
}

INotationNoteInputPtr AbstractNotationPaintView::notationNoteInput() const
{
    return notationInteraction() ? notationInteraction()->noteInput() : nullptr;
}

INotationElementsPtr AbstractNotationPaintView::notationElements() const
{
    return notation() ? notation()->elements() : nullptr;
}

INotationStylePtr AbstractNotationPaintView::notationStyle() const
{
    return notation() ? notation()->style() : nullptr;
}

INotationSelectionPtr AbstractNotationPaintView::notationSelection() const
{
    return notationInteraction() ? notationInteraction()->selection() : nullptr;
}

INotationAutomationPtr AbstractNotationPaintView::notationAutomation() const
{
    return notation() ? notation()->masterNotation()->automation() : nullptr;
}

void AbstractNotationPaintView::onNoteInputStateChanged()
{
    TRACEFUNC;

    setAcceptHoverEvents(isNoteEnterMode());
    updateLoopMarkers();
    updateShadowNoteVisibility();
    scheduleRedraw();
}

bool AbstractNotationPaintView::isNoteEnterMode() const
{
    return notationNoteInput() ? notationNoteInput()->isNoteInputMode() : false;
}

void AbstractNotationPaintView::startOutgoingDrag(const OutgoingDrag& drag, const PointF& hotSpot)
{
    endOutgoingDrag();

    QMimeData* mimeData = toQtMimeData(*drag.mimeData);

    m_outgoingDrag = new QDrag(this);
    m_outgoingDrag->setMimeData(mimeData);

    QPixmap pixmap(1, 1);
    pixmap.fill(Qt::transparent);

    if (drag.paintPreview && drag.previewRect.isValid()) {
        const QScreen* screen = QGuiApplication::primaryScreen();
        const qreal physDpiRatio = screen->physicalDotsPerInch() / mu::engraving::DPI;
        const qreal devicePixelRatio = screen->devicePixelRatio();

        const RectF& bbox = drag.previewRect;
        const double scaledWidth = bbox.width() * physDpiRatio;
        const double scaledHeight = bbox.height() * physDpiRatio;

        pixmap = QPixmap(qCeil(scaledWidth * devicePixelRatio), qCeil(scaledHeight * devicePixelRatio));
        pixmap.setDevicePixelRatio(devicePixelRatio);
        pixmap.fill(Qt::transparent);

        QPainter qp(&pixmap);

        Painter p(&qp, "startOutgoingDrag");
        p.setAntialiasing(true);

        p.scale(physDpiRatio, physDpiRatio);
        p.translate(qAbs(bbox.x()), qAbs(bbox.y()));

        drag.paintPreview(&p);

        m_outgoingDrag->setHotSpot((hotSpot * physDpiRatio).toQPoint());
    }

    m_outgoingDrag->setPixmap(pixmap);

    m_outgoingDrag->exec(drag.isMoveAllowed ? (Qt::MoveAction | Qt::CopyAction) : Qt::CopyAction);
}

bool AbstractNotationPaintView::isOutgoingDragStarted() const
{
    return m_outgoingDrag != nullptr;
}

void AbstractNotationPaintView::endOutgoingDrag()
{
    if (m_outgoingDrag) {
        delete m_outgoingDrag;
    }
}

void AbstractNotationPaintView::paint(QPainter* qp)
{
    TRACEFUNC;

    RectF rect = RectF::fromQRectF(qp->clipBoundingRect());
    rect = correctDrawRect(rect);

    muse::draw::Painter mup(qp, objectName().toStdString());
    muse::draw::Painter* painter = &mup;

    paintBackground(rect, painter);

    if (!isInited()) {
        return;
    }

    paintView(painter, rect);
}

// The controls and the painting of the scene

void AbstractNotationPaintView::initControlSlots()
{
    // The geometry of the loop markers is changed in the logical coordinates, the scene redraws the whole view
    m_loopInMarker.setOnChanged([this]() { scheduleRedraw(); });
    m_loopOutMarker.setOnChanged([this]() { scheduleRedraw(); });

    // The controls of the host may change their look by themselves
    m_noteInputCursor.setOnChanged([this]() { scheduleRedraw(); });
    m_ruler.setOnChanged([this]() { scheduleRedraw(); });
    m_pendingTupletMarker.setOnChanged([this]() { scheduleRedraw(); });
    m_continuousPanel.setOnChanged([this]() { scheduleRedraw(); });
}

void AbstractNotationPaintView::onNotationSet()
{
    NotationViewBase::onNotationSet();

    const INotationPtr notation = this->notation();
    m_noteInputCursor.setNotation(notation);
    m_ruler.setNotation(notation);
    m_pendingTupletMarker.setNotation(notation);
    m_loopInMarker.setNotation(notation);
    m_loopOutMarker.setNotation(notation);
    m_playbackCursor.setNotation(notation);
    m_continuousPanel.setNotation(notation);
}

void AbstractNotationPaintView::subscribeToNotation()
{
    NotationViewBase::subscribeToNotation();

    updateLoopMarkers();
    // FIXME: only un-/re-subscribe when master notation changes
    notationPlayback()->loopBoundariesChanged().onNotify(this, [this]() {
        updateLoopMarkers();
        scheduleRedraw();
    });
}

void AbstractNotationPaintView::unsubscribeFromNotation()
{
    m_playbackPageCache = PlaybackPageCache();

    NotationViewBase::unsubscribeFromNotation();

    notationPlayback()->loopBoundariesChanged().disconnect(this);
}

void AbstractNotationPaintView::updateLoopMarkers()
{
    TRACEFUNC;

    const INotationPlaybackPtr playback = notationPlayback();
    if (!playback) {
        return;
    }

    const LoopBoundaries& loop = playback->loopBoundaries();

    m_loopInMarker.setVisible(loop.enabled);
    m_loopOutMarker.setVisible(loop.enabled);

    if (loop.enabled) {
        m_loopInMarker->updatePosition(loop.loopInTick);
        m_loopOutMarker->updatePosition(loop.loopOutTick);
    }
}

double AbstractNotationPaintView::continuousPanelWidth()
{
    return m_continuousPanel->width();
}

void AbstractNotationPaintView::paintView(Painter* painter, const RectF& viewRect)
{
    TRACEFUNC;

    if (!notation() || isViewSizeEmpty()) {
        return;
    }

    NotationViewBase::paintView(painter, viewRect);

    paintInteraction(painter);
    paintControls(painter);
}

void AbstractNotationPaintView::paintInteraction(Painter* painter)
{
    if (publishMode() || readonly()) {
        return;
    }

    notation()->painting()->paintInteraction(painter);
}

void AbstractNotationPaintView::paintControls(Painter* painter)
{
    const INotationNoteInputPtr noteInput = notationNoteInput();
    const bool isNoteInput = noteInput->isNoteInputMode() && !publishMode();
    const bool isRuler = isNoteInput && noteInput->usingNoteInputMethod(NoteInputMethod::BY_DURATION)
                         && !notationConfiguration()->useNoteInputCursorInInputByDuration();
    m_ruler.setVisible(isRuler);
    m_noteInputCursor.setVisible(isNoteInput && !isRuler);
    m_pendingTupletMarker.setVisible(isNoteInput);

    const bool isContinuousView = notation()->viewMode() == engraving::LayoutMode::LINE;
    m_continuousPanel.setVisible(isContinuousView);

    SceneControlContext ctx;
    ctx.transform = &viewTransform();
    ctx.paintOptions.invertColors = notationViewConfiguration()->shouldInvertScore();
    if (isContinuousView) {
        ctx.foregroundWallpaper = foregroundWallpaper();
    }

    // The order of the slots
    m_ruler->paint(painter, ctx);
    m_noteInputCursor->paint(painter, ctx);
    m_pendingTupletMarker->paint(painter, ctx);
    m_loopInMarker->paint(painter, ctx);
    m_loopOutMarker->paint(painter, ctx);
    m_playbackCursor->paint(painter, ctx);
    m_continuousPanel->paint(painter, ctx);
}

void AbstractNotationPaintView::onNotationSetup()
{
    TRACEFUNC;
    onCurrentNotationChanged();
    onPlayingChanged();

    projectSession()->currentNotationChanged().onNotify(this, [this]() {
        onCurrentNotationChanged();
    });

    uiConfiguration()->currentThemeChanged().onNotify(this, [this]() {
        scheduleRedraw();
    }, async::Asyncable::Mode::SetReplace);
}

void AbstractNotationPaintView::paintBackground(const RectF& rect, muse::draw::Painter* painter)
{
    TRACEFUNC;

    const muse::draw::Pixmap wallpaper = m_backgroundWallpaperLoader.pixmap(notationViewConfiguration()->backgroundWallpaperPath());

    if (notationViewConfiguration()->backgroundUseColor() || wallpaper.isNull()) {
        painter->fillRect(rect, notationViewConfiguration()->backgroundColor().toQColor());
    } else {
        painter->drawTiledPixmap(rect, wallpaper,
                                 rect.topLeft() - PointF(viewTransform().matrix().m31(), viewTransform().matrix().m32()));
    }
}

QVariant AbstractNotationPaintView::matrix() const
{
    return Transform::toQTransform(viewTransform().matrix());
}

QRectF AbstractNotationPaintView::viewport_property() const
{
    return viewport().toQRectF();
}

qreal AbstractNotationPaintView::horizontalScrollbarSize() const
{
    return viewTransform().horizontalScrollbarSize();
}

qreal AbstractNotationPaintView::verticalScrollbarSize() const
{
    return viewTransform().verticalScrollbarSize();
}

qreal AbstractNotationPaintView::startHorizontalScrollPosition() const
{
    return viewTransform().startHorizontalScrollPosition();
}

qreal AbstractNotationPaintView::startVerticalScrollPosition() const
{
    return viewTransform().startVerticalScrollPosition();
}

void AbstractNotationPaintView::setScaling(double scaling, const PointF& pos, bool overrideZoomType)
{
    hideElementPopup();

    NotationViewBase::setScaling(scaling, pos, overrideZoomType);
}

bool AbstractNotationPaintView::moveCanvas(double dx, double dy)
{
    if (!NotationViewBase::moveCanvas(dx, dy)) {
        return false;
    }

    hideElementPopup();

    return true;
}

void AbstractNotationPaintView::onCanvasMoved()
{
    m_autoScrollEnabled = false;
    m_enableAutoScrollTimer.start(2000);
}

void AbstractNotationPaintView::scheduleRedraw(const muse::RectF& rect)
{
    muse::RectF redrawRect = correctDrawRect(rect);

    // Convert the floating-point rectangle to an integer QRect for the update() call,
    // ensuring that we cover the entire area of the original rect.
    int left = floor(redrawRect.left());
    int right = ceil(redrawRect.right());
    int top = floor(redrawRect.top());
    int bottom = ceil(redrawRect.bottom());
    QRect updateRect = QRect(left, top, right - left, bottom - top);

    update(updateRect);
}

RectF AbstractNotationPaintView::correctDrawRect(const RectF& rect) const
{
    if (!rect.isValid() || rect.isNull()) {
        return RectF(0, 0, width(), height());
    }

    // Compensate for floating point precision issues resulting in occasional
    // thin unpainted lines at the edges of the update rectangle.
    return rect.padded(1);
}

void AbstractNotationPaintView::pinchToZoom(qreal scaleFactor, const QPointF& pos)
{
    if (isInited()) {
        viewController()->scaleBy(scaleFactor, PointF::fromQPointF(pos));
    }
}

void AbstractNotationPaintView::wheelEvent(QWheelEvent* event)
{
    TRACEFUNC;
    if (isInited()) {
        inputController()->wheelEvent(fromQtWheelEvent(event));
    }
}

void AbstractNotationPaintView::forceFocusIn()
{
    TRACEFUNC;
    setFocus(true);
    emit activeFocusRequested();
    forceActiveFocus();
}

void AbstractNotationPaintView::onContextMenuIsOpenChanged(bool open)
{
    m_isContextMenuOpen = open;
}

void AbstractNotationPaintView::onElementPopupIsOpenChanged(const PopupModelType& popupType)
{
    m_currentElementPopupType = static_cast<ElementPopupType>(popupType);
}

void AbstractNotationPaintView::mousePressEvent(QMouseEvent* event)
{
    TRACEFUNC;
    forceFocusIn();

    if (isInited()) {
        inputController()->mousePressEvent(fromQtMouseEvent(event));
    }
}

void AbstractNotationPaintView::mouseMoveEvent(QMouseEvent* event)
{
    TRACEFUNC;
    if (isInited()) {
        inputController()->mouseMoveEvent(fromQtMouseEvent(event));
    }
}

void AbstractNotationPaintView::mouseDoubleClickEvent(QMouseEvent* event)
{
    TRACEFUNC;
    forceFocusIn();

    if (isInited()) {
        inputController()->mouseDoubleClickEvent(fromQtMouseEvent(event));
    }
}

void AbstractNotationPaintView::mouseReleaseEvent(QMouseEvent* event)
{
    if (isInited()) {
        inputController()->mouseReleaseEvent(fromQtMouseEvent(event));
    }
}

void AbstractNotationPaintView::hoverMoveEvent(QHoverEvent* event)
{
    if (isInited()) {
        inputController()->hoverMoveEvent(fromQtHoverEvent(event));
    }
}

void AbstractNotationPaintView::hoverLeaveEvent(QHoverEvent* event)
{
    if (isInited()) {
        inputController()->hoverLeaveEvent(fromQtHoverEvent(event));
    }
}

bool AbstractNotationPaintView::shortcutOverride(QKeyEvent* event)
{
    if (isInited()) {
        return inputController()->shortcutOverrideEvent(fromQtKeyEvent(event));
    }

    return false;
}

void AbstractNotationPaintView::keyPressEvent(QKeyEvent* event)
{
    if (isInited()) {
        KeyEvent keyEvent = fromQtKeyEvent(event);
        inputController()->keyPressEvent(keyEvent);
        event->setAccepted(keyEvent.isAccepted());
    }

    if (event->key() == m_lastAcceptedKey) {
        // required to prevent Qt-Quick from changing focus on tab
        m_lastAcceptedKey = -1;
    }

    return;
}

void AbstractNotationPaintView::keyReleaseEvent(QKeyEvent* event)
{
    if (isInited()) {
        KeyEvent keyEvent = fromQtKeyEvent(event);
        inputController()->keyReleaseEvent(keyEvent);
        event->setAccepted(keyEvent.isAccepted());
    }
}

bool AbstractNotationPaintView::event(QEvent* event)
{
    if (!isInited()) {
        return QQuickPaintedItem::event(event);
    }

    QEvent::Type eventType = event->type();
    auto keyEvent = dynamic_cast<QKeyEvent*>(event);

    bool isContextMenuEvent = ((eventType == QEvent::ShortcutOverride && keyEvent->key() == Qt::Key_Menu)
                               || eventType == QEvent::Type::ContextMenu) && hasFocus();

    if (isContextMenuEvent) {
        QContextMenuEvent* contextMenuEvent = dynamic_cast<QContextMenuEvent*>(event);
        if (contextMenuEvent && contextMenuEvent->reason() == QContextMenuEvent::Mouse
            && inputController()->ignoreNextMouseContextMenuEvent()) {
            return true;
        }
        PointF pos = contextMenuEvent && !contextMenuEvent->pos().isNull()
                     ? PointF::fromQPointF(mapFromGlobal(contextMenuEvent->globalPos()))
                     : fromLogical(viewController()->selectionElementPos());
        showContextMenu(viewController()->selectionType(), pos);
        return true;
    } else if (eventType == QEvent::Type::ShortcutOverride) {
        bool shouldOverrideShortcut = shortcutOverride(keyEvent);

        if (shouldOverrideShortcut) {
            m_lastAcceptedKey = keyEvent->key();
            keyEvent->accept();
            return true;
        }
    }

    return QQuickPaintedItem::event(event);
}

void AbstractNotationPaintView::inputMethodEvent(QInputMethodEvent* event)
{
    if (isInited()) {
        InputMethodEvent textEvent = fromQtInputMethodEvent(event);
        inputController()->inputMethodEvent(textEvent);
        event->setAccepted(textEvent.isAccepted());
    }
}

QVariant AbstractNotationPaintView::inputMethodQuery(Qt::InputMethodQuery query) const
{
    if (isInited()) {
        if (const std::optional<RectF> cursorRect = inputController()->textCursorRect()) {
            switch (query) {
            case Qt::ImCursorRectangle: {
                QRectF rect = cursorRect->toQRectF();
                rect.setWidth(1); // InputMethod doesn't display properly if width left at 0
                rect.setHeight(rect.height() + 10); // add a little margin under the cursor
                return rect;
            }
            case Qt::ImEnabled:
                return true; // TextBase will always accept input method input
            case Qt::ImHints:
                return Qt::ImhNone; // No hints for now, but maybe in future will give hints
            default:
                break;
            }
        }
    }

    return QQuickPaintedItem::inputMethodQuery(query);
}

static const std::vector<std::string>& dragFormats()
{
    static const std::vector<std::string> formats { mu::engraving::mimeSymbolFormat, mu::engraving::mimeStaffListFormat };
    return formats;
}

void AbstractNotationPaintView::dragEnterEvent(QDragEnterEvent* event)
{
    if (isInited()) {
        const QMimeData* mimeData = dragController()->mimeData(event);
        IF_ASSERT_FAILED(mimeData) {
            return;
        }

        DragDropEvent dragEvent = fromQtDragEvent(event, mimeData, this, dragFormats());
        inputController()->dragEnterEvent(dragEvent);
        applyToQtDragEvent(dragEvent, event);
    }
}

void AbstractNotationPaintView::dragLeaveEvent(QDragLeaveEvent*)
{
    if (isInited()) {
        inputController()->dragLeaveEvent();
    }
}

void AbstractNotationPaintView::dragMoveEvent(QDragMoveEvent* event)
{
    if (isInited()) {
        const QMimeData* mimeData = dragController()->mimeData(event);
        IF_ASSERT_FAILED(mimeData) {
            return;
        }

        DragDropEvent dragEvent = fromQtDragEvent(event, mimeData, this, dragFormats());
        inputController()->dragMoveEvent(dragEvent);
        applyToQtDragEvent(dragEvent, event);
    }
}

void AbstractNotationPaintView::dropEvent(QDropEvent* event)
{
    if (isInited()) {
        DragDropEvent dragEvent = fromQtDragEvent(event, event->mimeData(), this, dragFormats());
        inputController()->dropEvent(dragEvent);
        applyToQtDragEvent(dragEvent, event);
    }
}

bool AbstractNotationPaintView::isInited() const
{
    if (qFuzzyIsNull(width()) || qFuzzyIsNull(height())) {
        return false;
    }

    return notation() != nullptr;
}

void AbstractNotationPaintView::onPlayingChanged()
{
    TRACEFUNC;

    bool isPlaying = playbackState()->isPlaying();
    m_playbackCursor.setVisible(isPlaying);

    if (m_playbackCursorItem) {
        m_playbackCursorItem->setVisible(isPlaying);
    }

    m_autoScrollEnabled = true;
    m_enableAutoScrollTimer.stop();

    if (isPlaying) {
        m_lastPlaybackPosition = playbackState()->playbackPosition();
        m_lastPlaybackPositionUpdateTimeNs = m_elapsedTimer.nsecsElapsed();
        updatePlaybackCursorInterpolated();
        m_updatePlaybackCursorInterpolatedTimer.start(23); // ~43 FPS (1024 buffer + 44100)
    } else {
        m_updatePlaybackCursorInterpolatedTimer.stop();
        scheduleRedraw();
    }
}

void AbstractNotationPaintView::updatePlaybackCursorInterpolated()
{
    const INotationPlaybackPtr playback = notationPlayback();
    if (!playback) {
        return;
    }

    const qint64 elapsed = m_elapsedTimer.nsecsElapsed();
    const secs_t deltaSecs = (elapsed - m_lastPlaybackPositionUpdateTimeNs) / 1e9;
    const secs_t estimatedSecs = m_lastPlaybackPosition + deltaSecs;
    const midi::tick_t estimatedTick = playback->secToTick(estimatedSecs);

    movePlaybackCursor(estimatedTick);
}

void AbstractNotationPaintView::movePlaybackCursor(muse::midi::tick_t tick)
{
    TRACEFUNC;

    const IPlaybackCursorControlPtr& playbackCursor = m_playbackCursor.control();
    RectF oldCursorRect = playbackCursor->geometry();
    playbackCursor->move(tick);
    const RectF newCursorRect = playbackCursor->geometry();

    if (newCursorRect != oldCursorRect) {
        onPlaybackCursorRectChanged();
    }

    if (!playbackCursor->visible() || newCursorRect.isNull()) {
        return;
    }

    if (m_isAutomaticallyPanEnabled) {
        if ((notation()->viewMode() == engraving::LayoutMode::LINE) && m_isSmoothPanningEnabled
            && adjustCanvasPositionSmoothPan(newCursorRect)) {
            return;
        }

        if (m_autoScrollEnabled) {
            bool adjustVertically = shouldAdjustCanvasVerticallyDuringPlayback(newCursorRect);
            if (adjustCanvasPosition(newCursorRect, adjustVertically)) {
                return;
            }
        }
    }
}

void AbstractNotationPaintView::onPlaybackCursorRectChanged()
{
    if (!m_loadCalled || !m_playbackCursorItem) {
        return;
    }

    QRectF cursorRect = fromLogical(m_playbackCursor->geometry()).toQRectF();
    cursorRect.setWidth(std::max(std::round(cursorRect.width()), 1.0)); // makes it move more smoothly

    QRectF viewRect(0.0, 0.0, width(), height());
    QRectF newRect = cursorRect.intersected(viewRect);

    m_playbackCursorItem->setX(newRect.x());
    m_playbackCursorItem->setY(newRect.y());
    m_playbackCursorItem->setSize(newRect.size());
}

bool AbstractNotationPaintView::adjustCanvasPositionSmoothPan(const RectF& logicRect)
{
    RectF viewRect = viewport();
    PointF pos(logicRect.x() - (viewRect.width() / 2), viewRect.y());

    if (!viewport().intersects(logicRect)) {
        pos.setY(logicRect.y() - (viewRect.height() / 2));
    }

    return moveCanvasToPosition(pos);
}

bool AbstractNotationPaintView::shouldAdjustCanvasVerticallyDuringPlayback(const RectF& cursorRect)
{
    if (!viewport().intersects(cursorRect)) {
        return true;
    }

    const engraving::Page* page = pageByPoint(cursorRect.topRight());
    if (!page) {
        return false;
    }

    if (m_playbackPageCache.page == page) {
        return m_playbackPageCache.adjustVertically;
    }

    int nonEmptySystemCount = 0;
    bool adjustVertically = false;

    for (const engraving::System* system : page->systems()) {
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

bool AbstractNotationPaintView::automationMode() const
{
    return notationAutomation() ? notationAutomation()->isAutomationModeEnabled() : false;
}

bool AbstractNotationPaintView::isMainView() const
{
    return m_isMainView;
}

void AbstractNotationPaintView::setIsMainView(bool isMainView)
{
    if (m_isMainView == isMainView) {
        return;
    }

    m_isMainView = isMainView;
    emit isMainViewChanged(m_isMainView);
}

void AbstractNotationPaintView::setPlaybackCursorItem(QQuickItem* cursor)
{
    if (m_playbackCursorItem == cursor) {
        return;
    }

    m_playbackCursorItem = cursor;

    if (m_playbackCursorItem) {
        m_playbackCursorItem->setVisible(playbackState()->isPlaying());
        m_playbackCursorItem->setEnabled(false); // ignore mouse & keyboard events
        m_playbackCursorItem->setProperty("color", notationViewConfiguration()->playbackCursorColor().toQColor());

        connect(m_playbackCursorItem, &QObject::destroyed, this, [this]() {
            m_playbackCursorItem = nullptr;
        });
    }
}

// The UI of the scene

void AbstractNotationPaintView::showSearch()
{
    emit showSearchRequested();
}

void AbstractNotationPaintView::showContextMenu(ElementType elementType, const PointF& viewPos)
{
    TRACEFUNC;

    if (readonly()) {
        return;
    }

    PointF pos = viewPos;
    if (pos.isNull()) {
        pos = PointF(width() / 2, height() / 2);
    }

    emit showContextMenuRequested(static_cast<int>(elementType), pos.toQPointF());
}

void AbstractNotationPaintView::hideContextMenu()
{
    TRACEFUNC;

    if (m_isContextMenuOpen) {
        emit hideContextMenuRequested();
    }
}

void AbstractNotationPaintView::showElementPopup(ElementType elementType)
{
    TRACEFUNC;

    const ElementPopupType popupType = elementPopupType(elementType);
    if (m_currentElementPopupType == popupType) {
        // Don't do anything if a popup of this type is already open...
        return;
    }

    m_currentElementPopupType = popupType;
    emit showElementPopupRequested(static_cast<AbstractElementPopupModel::PopupModelType>(popupType));
}

void AbstractNotationPaintView::hideElementPopup(ElementPopupType popupType)
{
    TRACEFUNC;

    if (m_currentElementPopupType == ElementPopupType::Undefined) {
        // Popup is already hidden...
        return;
    }

    // Hide the popup if the type matches the currently open type, or if no type was specified
    if (popupType == m_currentElementPopupType || popupType == ElementPopupType::Undefined) {
        m_currentElementPopupType = ElementPopupType::Undefined;
        emit hideElementPopupRequested();
    }
}

void AbstractNotationPaintView::toggleElementPopup(ElementType elementType)
{
    if (m_currentElementPopupType != ElementPopupType::Undefined) {
        hideElementPopup(elementPopupType(elementType));
        return;
    }

    showElementPopup(elementType);
}

bool AbstractNotationPaintView::isElementPopupOpen(ElementPopupType popupType) const
{
    return m_currentElementPopupType == popupType;
}

NotationViewInputController* AbstractNotationPaintView::inputController() const
{
    return m_inputController.get();
}

void AbstractNotationPaintView::onReadonlyChanged()
{
    if (m_inputController) {
        inputController()->setReadonly(readonly());
    }

    emit readonlyChanged();
}

void AbstractNotationPaintView::onPublishModeChanged()
{
    // The published view is readonly
    if (publishMode()) {
        setReadonly(true);
    }

    emit publishModeChanged();
}

Pixmap AbstractNotationPaintView::foregroundWallpaper() const
{
    return m_foregroundWallpaperLoader.pixmap(notationViewConfiguration()->foregroundWallpaperPath());
}
