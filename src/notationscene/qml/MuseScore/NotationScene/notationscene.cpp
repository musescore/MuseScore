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

#include "notationscene.h"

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
#include "draw/painter.h"

#include "engraving/dom/mscore.h"

#include "notation/imasternotation.h" // IWYU pragma: keep
#include "notation/inotationaccessibility.h" // IWYU pragma: keep
#include "notation/inotationautomation.h"
#include "notation/inotationelements.h"
#include "notation/inotationnoteinput.h"
#include "notation/inotationpainting.h" // IWYU pragma: keep
#include "notation/inotationselection.h"
#include "notation/inotationstyle.h"
#include "notation/view/inotationviewstate.h"
#include "notation/view/internal/notationsceneinputcontroller.h"
#include "notation/view/internal/notationviewinputcontroller.h"

#include "notationscene/internal/qt/qtconvert.h"

#include "ui/view/iconcodes.h"

#include "log.h"

using namespace mu::notation;
using namespace muse;
using namespace muse::ui;
using namespace muse::draw;

class NotationScene::View : public NotationViewBase
{
public:
    explicit View(NotationScene* scene)
        : NotationViewBase(muse::iocCtxForQmlObject(scene)), m_scene(scene)
    {
    }

    void scheduleRedraw(const RectF& rect = RectF()) override
    {
        m_scene->redraw(rect);
    }

    Pixmap foregroundWallpaper() const override
    {
        return m_scene->foregroundWallpaper();
    }

    void onNotationChanged(const RectF& logicRect) override
    {
        NotationViewBase::onNotationChanged(logicRect);
        m_scene->updateAutomationWidgetAnchorPositions();
    }

    void onScoreChanged() override
    {
        NotationViewBase::onScoreChanged();
        m_scene->updateAutomationWidgetAnchorPositions();
    }

private:
    NotationScene* m_scene = nullptr;
};

NotationScene::NotationScene(QQuickItem* parent)
    : muse::uicomponents::QuickPaintedView(parent), NotationSceneBase(muse::iocCtxForQmlObject(this))
{
    setView(std::make_unique<View>(this));

    setFlag(ItemHasContents, true);
    setFlag(ItemAcceptsDrops, true);
    setAcceptedMouseButtons(Qt::AllButtons);

    // Must be connected before the handlers of the size change, they use the size of the transform
    connect(this, &QQuickPaintedItem::widthChanged, this, [this]() {
        setSceneSize(SizeF(width(), height()));
        onViewSizeChanged();
    });
    connect(this, &QQuickPaintedItem::heightChanged, this, [this]() {
        setSceneSize(SizeF(width(), height()));
        onViewSizeChanged();
    });

    m_advanceTimer.setSingleShot(true);
    connect(&m_advanceTimer, &QTimer::timeout, this, [this]() {
        advance(Clock::now());
    });

    connect(this, &NotationScene::viewportChanged, this, &NotationScene::updateAutomationWidgetAnchorPositions);
    connect(this, &NotationScene::automationModeChanged, this, &NotationScene::updateAutomationWidgetAnchorPositions);

    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive) {
            onFocusLost();
        }
    });
}

NotationScene::~NotationScene()
{
    //! NOTE The base scene is destroyed before the item, so the item must not call it anymore
    disconnect(qGuiApp, &QGuiApplication::applicationStateChanged, this, nullptr);

    if (view()->notation() && isMainView()) {
        view()->notation()->accessibility()->setMapToScreenFunc(nullptr);
        view()->notation()->interaction()->setGetViewRectFunc(nullptr);

        if (m_notationAutomationController) {
            m_notationAutomationController->resetActionFuncs(notationAutomation());
        }
    }

    if (m_notationAutomationController) {
        m_notationAutomationController->editedPointDataChannel().disconnect(this);
        m_notationAutomationController->showRectRequested().disconnect(this);
    }
}

void NotationScene::load()
{
    TRACEFUNC;

    // The scene can be loaded again
    if (!m_loadCalled) {
        // The cursor of the playback is painted by a separate item, the view only moves it
        setPlaybackCursorControl(std::make_shared<QtPlaybackCursor>(iocContext()));
    }

    m_loadCalled = true;

    init();

    auto viewInputController = std::make_shared<NotationViewInputController>(view(), iocContext());
    viewInputController->init();

    m_inputController = std::make_shared<NotationSceneInputController>(this, viewInputController, iocContext());
    m_inputController->init();

    IF_ASSERT_FAILED(m_automationLinesContainer) {
        return;
    }

    if (m_notationAutomationController) {
        m_notationAutomationController->editedPointDataChannel().disconnect(this);
        m_notationAutomationController->showRectRequested().disconnect(this);
    }
    m_notationAutomationController = std::make_unique<NotationAutomationController>(m_automationLinesContainer, iocContext());
    m_notationAutomationController->editedPointDataChannel().onReceive(this, [this](const QPointF& viewPos, const QString& val) {
        if (val.isEmpty()) {
            emit hideAutomationTooltipRequested();
            return;
        }
        emit showAutomationTooltipRequested(viewPos, val);
    });
    m_notationAutomationController->showRectRequested().onReceive(this, [this](const muse::RectF& logicRect) {
        if (const std::shared_ptr<INotationViewController> viewController = m_view->controller()) {
            viewController->adjustCanvasPosition(logicRect);
        }
    });
    m_notationAutomationController->setAccessibleParent(m_accessibleParent);

    connect(this, &QQuickItem::focusChanged, this, [this](bool focused) {
        if (focused) {
            m_notationAutomationController->announceSelectedPoint();
        } else {
            m_notationAutomationController->releaseAccessibleFocus(/*restoreScoreFocus*/ false);
            m_notationAutomationController->hideValueTooltip();
        }
    });

    // Before the notation is loaded: the saved matrix is restored with the constraints of the scrollable area
    view()->setScrollAreaLimited(configuration()->isLimitCanvasScrollArea());

    onNotationSetup();

    initBackground();
    initNavigatorOrientation();

    configuration()->isLimitCanvasScrollAreaChanged().onNotify(this, [this]() {
        view()->setScrollAreaLimited(configuration()->isLimitCanvasScrollArea());
        view()->ensureViewportInsideScrollableArea();

        emit horizontalScrollChanged();
        emit verticalScrollChanged();
        emit viewportChanged();
    }, async::Asyncable::Mode::SetReplace);

    setSmoothPanning(configuration()->isSmoothPanning());
    configuration()->isSmoothPanningChanged().onNotify(this, [this]() {
        setSmoothPanning(configuration()->isSmoothPanning());
    }, async::Asyncable::Mode::SetReplace);

    view()->scheduleRedraw();
}

void NotationScene::initBackground()
{
    emit backgroundColorChanged(notationViewConfiguration()->backgroundColor().toQColor());

    notationViewConfiguration()->backgroundChanged().onNotify(this, [this]() {
        emit backgroundColorChanged(notationViewConfiguration()->backgroundColor().toQColor());
        view()->scheduleRedraw();
    }, async::Asyncable::Mode::SetReplace);
}

void NotationScene::initNavigatorOrientation()
{
    notationConfiguration()->canvasOrientation().ch.onReceive(this, [this](muse::Orientation) {
        view()->moveCanvasToPosition(PointF(0, 0));
    }, async::Asyncable::Mode::SetReplace);
}

void NotationScene::scrollHorizontal(qreal position)
{
    NotationSceneBase::scrollHorizontal(position);
}

void NotationScene::scrollVertical(qreal position)
{
    NotationSceneBase::scrollVertical(position);
}

void NotationScene::zoomIn()
{
    NotationSceneBase::zoomIn();
}

void NotationScene::zoomOut()
{
    NotationSceneBase::zoomOut();
}

void NotationScene::selectOnNavigationActive()
{
    TRACEFUNC;

    if (!view()->notation()) {
        return;
    }

    auto interaction = view()->notation()->interaction();
    if (!interaction->selection()->isNone()) {
        return;
    }

    interaction->select(SelectionTarget::FirstItem);
}

void NotationScene::onCurrentNotationChanged()
{
    TRACEFUNC;

    if (view()->notation()) {
        onUnloadNotation(view()->notation());
    }

    view()->setNotation(projectSession()->currentNotation());

    if (!view()->notation()) {
        return;
    }

    onLoadNotation(view()->notation());
}

void NotationScene::onLoadNotation(INotationPtr)
{
    if (isNoteEnterMode()) {
        emit activeFocusRequested();
    }

    INotationInteractionPtr interaction = notationInteraction();

    interaction->dropChanged().onNotify(this, [this]() {
        if (!hasActiveFocus()) {
            forceFocusIn(); // grab keyboard focus after element added from palette
        }
    });

    // FIXME: only un-/re-subscribe when master notation changes
    m_notationAutomationController->init();
    notationAutomation()->automationModeEnabledChanged().onNotify(this, [this]() {
        view()->scheduleRedraw();
        emit automationModeChanged();
        updateAutomationWidgetAnchorPositions();
    });

    if (isMainView()) {
        connect(this, &QQuickPaintedItem::focusChanged, this, [this](bool focused) {
            if (view()->notation()) {
                view()->notation()->accessibility()->setEnabled(focused);
            }
        });

        view()->notation()->accessibility()->setMapToScreenFunc([this](const RectF& elementRect) {
            if (elementRect.isEmpty()) {
                return RectF(PointF::fromQPointF(mapToGlobal({ 0, 0 })), SizeF(width(), height()));
            }

            auto res = view()->fromLogical(elementRect);
            res = RectF(PointF::fromQPointF(mapToGlobal(res.topLeft().toQPointF())), SizeF(res.width(), res.height()));

            return res;
        });

        m_notationAutomationController->setActionFuncs(notationAutomation());
    }

    async::Async::call(this, [this](){
        forceFocusIn();
    });

    view()->scheduleRedraw();

    emit horizontalScrollChanged();
    emit verticalScrollChanged();
    emit viewportChanged();
    emit automationModeChanged();
    updateAutomationWidgetAnchorPositions();
}

void NotationScene::onUnloadNotation(INotationPtr)
{
    INotationInteractionPtr interaction = view()->notation()->interaction();
    interaction->dropChanged().disconnect(this);
    notationAutomation()->automationModeEnabledChanged().disconnect(this);

    if (isMainView()) {
        disconnect(this, &QQuickPaintedItem::focusChanged, this, nullptr);
        view()->notation()->accessibility()->setMapToScreenFunc(nullptr);
        m_notationAutomationController->resetActionFuncs(notationAutomation());
    }
}

void NotationScene::onViewMatrixChanged(const Transform& newMatrix)
{
    NotationSceneBase::onViewMatrixChanged(newMatrix);

    if (m_notationAutomationController) {
        m_notationAutomationController->setViewMatrix(newMatrix);
    }

    emit horizontalScrollChanged();
    emit verticalScrollChanged();
    emit matrixChanged();
    emit viewportChanged();
    updateAutomationWidgetAnchorPositions();

    onPlaybackCursorRectChanged();
}

void NotationScene::onViewSizeChanged()
{
    TRACEFUNC;

    emit horizontalScrollChanged();
    emit verticalScrollChanged();
    emit viewportChanged();

    onPlaybackCursorRectChanged();
}

INotationInteractionPtr NotationScene::notationInteraction() const
{
    return view()->notation() ? view()->notation()->interaction() : nullptr;
}

INotationPlaybackPtr NotationScene::notationPlayback() const
{
    return view()->notation() ? view()->notation()->masterNotation()->playback() : nullptr;
}

void NotationScene::setViewCursor(ViewCursor cursor)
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
    case ViewCursor::Scrub:
        QQuickItem::setCursor(scrubCursor());
        break;
    }
}

void NotationScene::focusOutEvent(QFocusEvent* event)
{
    onFocusLost();
    muse::uicomponents::QuickPaintedView::focusOutEvent(event);
}

QCursor NotationScene::scrubCursor() const
{
    static constexpr int SIZE = 32;
    static constexpr int ICON_SIZE = 24;

    QPixmap pixmap(SIZE, SIZE);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    QFont font(QString::fromStdString(uiConfiguration()->iconsFontFamily()));
    font.setPixelSize(ICON_SIZE);
    painter.setFont(font);

    const QString icon = QChar(static_cast<char16_t>(muse::ui::IconCode::Code::AUDIO));

    //! NOTE A white outline keeps the icon visible on the dark parts of the score
    painter.setPen(Qt::white);
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dy = -1; dy <= 1; ++dy) {
            if (dx != 0 || dy != 0) {
                painter.drawText(pixmap.rect().translated(dx, dy), Qt::AlignCenter, icon);
            }
        }
    }

    painter.setPen(Qt::black);
    painter.drawText(pixmap.rect(), Qt::AlignCenter, icon);
    painter.end();

    return QCursor(pixmap, SIZE / 2, SIZE / 2);
}

void NotationScene::setHoverTrackingEnabled(bool enabled)
{
    NotationSceneBase::setHoverTrackingEnabled(enabled);
    setAcceptHoverEvents(isHoverTrackingEnabled() || isNoteEnterMode());
}

INotationNoteInputPtr NotationScene::notationNoteInput() const
{
    return notationInteraction() ? notationInteraction()->noteInput() : nullptr;
}

INotationAutomationPtr NotationScene::notationAutomation() const
{
    return view()->notation() ? view()->notation()->masterNotation()->automation() : nullptr;
}

void NotationScene::onNotationSet()
{
    // The published view doesn't continue the note input of the notation
    if (publishMode() && isNoteEnterMode()) {
        notationNoteInput()->endNoteInput(true);
    }
}

void NotationScene::onNoteInputStateChanged()
{
    setAcceptHoverEvents(isHoverTrackingEnabled() || isNoteEnterMode());
    NotationSceneBase::onNoteInputStateChanged();
}

bool NotationScene::isNoteEnterMode() const
{
    return notationNoteInput() ? notationNoteInput()->isNoteInputMode() : false;
}

void NotationScene::startOutgoingDrag(const OutgoingDrag& drag, const PointF& hotSpot)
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

bool NotationScene::isOutgoingDragStarted() const
{
    return m_outgoingDrag != nullptr;
}

void NotationScene::endOutgoingDrag()
{
    if (m_outgoingDrag) {
        delete m_outgoingDrag;
    }
}

void NotationScene::paint(QPainter* qp)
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

    paintScene(painter, rect);
}

void NotationScene::onNotationSetup()
{
    TRACEFUNC;
    onCurrentNotationChanged();

    projectSession()->currentNotationChanged().onNotify(this, [this]() {
        onCurrentNotationChanged();
    });

    uiConfiguration()->currentThemeChanged().onNotify(this, [this]() {
        view()->scheduleRedraw();
    }, async::Asyncable::Mode::SetReplace);
}

void NotationScene::paintBackground(const RectF& rect, muse::draw::Painter* painter)
{
    TRACEFUNC;

    const muse::draw::Pixmap wallpaper = m_backgroundWallpaperLoader.pixmap(notationViewConfiguration()->backgroundWallpaperPath());

    if (notationViewConfiguration()->backgroundUseColor() || wallpaper.isNull()) {
        painter->fillRect(rect, notationViewConfiguration()->backgroundColor().toQColor());
    } else {
        painter->drawTiledPixmap(rect, wallpaper,
                                 rect.topLeft() - PointF(view()->viewTransform().matrix().m31(), view()->viewTransform().matrix().m32()));
    }
}

QVariant NotationScene::matrix() const
{
    return Transform::toQTransform(view()->viewTransform().matrix());
}

QRectF NotationScene::viewport_property() const
{
    return view()->viewport().toQRectF();
}

qreal NotationScene::horizontalScrollbarSize() const
{
    return view()->viewTransform().horizontalScrollbarSize();
}

qreal NotationScene::verticalScrollbarSize() const
{
    return view()->viewTransform().verticalScrollbarSize();
}

qreal NotationScene::startHorizontalScrollPosition() const
{
    return view()->viewTransform().startHorizontalScrollPosition();
}

qreal NotationScene::startVerticalScrollPosition() const
{
    return view()->viewTransform().startVerticalScrollPosition();
}

bool NotationScene::moveCanvas(double dx, double dy)
{
    return NotationSceneBase::moveCanvas(dx, dy);
}

bool NotationScene::syncMatrixWithViewState() const
{
    return view()->syncMatrixWithViewState();
}

void NotationScene::setSyncMatrixWithViewState(bool sync)
{
    view()->setSyncMatrixWithViewState(sync);
}

void NotationScene::scheduleAdvance()
{
    const std::optional<TimePoint> next = nextAdvanceTime();
    if (!next) {
        m_advanceTimer.stop();
        return;
    }

    const auto delay = std::chrono::duration_cast<std::chrono::milliseconds>(*next - Clock::now());
    m_advanceTimer.start(std::max(0, static_cast<int>(delay.count())));
}

void NotationScene::redraw(const muse::RectF& rect)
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

RectF NotationScene::correctDrawRect(const RectF& rect) const
{
    if (!rect.isValid() || rect.isNull()) {
        return RectF(0, 0, width(), height());
    }

    // Compensate for floating point precision issues resulting in occasional
    // thin unpainted lines at the edges of the update rectangle.
    return rect.padded(1);
}

void NotationScene::pinchToZoom(qreal scaleFactor, const QPointF& pos)
{
    if (isInited()) {
        PinchEvent pinchEvent;
        pinchEvent.position = PointF::fromQPointF(pos);
        pinchEvent.scaleFactor = scaleFactor;
        inputController()->pinchEvent(pinchEvent);
    }
}

INotationSceneInputController* NotationScene::inputController() const
{
    return m_inputController.get();
}

void NotationScene::wheelEvent(QWheelEvent* event)
{
    TRACEFUNC;
    if (isInited()) {
        inputController()->wheelEvent(fromQtWheelEvent(event));
    }
}

void NotationScene::forceFocusIn()
{
    TRACEFUNC;
    setFocus(true);
    emit activeFocusRequested();
    forceActiveFocus();
}

void NotationScene::onContextMenuIsOpenChanged(bool open)
{
    setContextMenuOpen(open);
}

void NotationScene::onElementPopupIsOpenChanged(const PopupModelType& popupType)
{
    setElementPopupOpen(static_cast<ElementPopupType>(popupType));
}

void NotationScene::mousePressEvent(QMouseEvent* event)
{
    TRACEFUNC;
    forceFocusIn();

    if (isInited()) {
        m_isMousePressed = true;
        inputController()->pointerEvent(fromQtMouseEvent(event));
    }
}

void NotationScene::mouseMoveEvent(QMouseEvent* event)
{
    TRACEFUNC;
    if (isInited()) {
        inputController()->pointerEvent(fromQtMouseEvent(event));
    }
}

void NotationScene::mouseDoubleClickEvent(QMouseEvent* event)
{
    TRACEFUNC;
    forceFocusIn();

    if (isInited()) {
        m_isMousePressed = true;
        inputController()->pointerEvent(fromQtMouseEvent(event));
    }
}

void NotationScene::mouseReleaseEvent(QMouseEvent* event)
{
    m_isMousePressed = false;

    if (isInited()) {
        inputController()->pointerEvent(fromQtMouseEvent(event));
    }
}

void NotationScene::mouseUngrabEvent()
{
    // Qt also takes the grab away after the release: only the press in progress is cancelled
    if (!m_isMousePressed) {
        return;
    }

    m_isMousePressed = false;

    if (isInited()) {
        PointerEvent event;
        event.type = PointerEvent::Type::Cancel;
        event.device = PointerEvent::Device::Mouse;
        inputController()->pointerEvent(event);
    }
}

void NotationScene::hoverMoveEvent(QHoverEvent* event)
{
    if (isInited()) {
        inputController()->hoverMoveEvent(fromQtHoverEvent(event));
    }
}

void NotationScene::hoverLeaveEvent(QHoverEvent* event)
{
    if (isInited()) {
        inputController()->hoverLeaveEvent(fromQtHoverEvent(event));
    }
}

bool NotationScene::shortcutOverride(QKeyEvent* event)
{
    if (isInited()) {
        return inputController()->shortcutOverrideEvent(fromQtKeyEvent(event));
    }

    return false;
}

void NotationScene::keyPressEvent(QKeyEvent* event)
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

void NotationScene::keyReleaseEvent(QKeyEvent* event)
{
    if (isInited()) {
        KeyEvent keyEvent = fromQtKeyEvent(event);
        inputController()->keyReleaseEvent(keyEvent);
        event->setAccepted(keyEvent.isAccepted());
    }
}

bool NotationScene::event(QEvent* event)
{
    if (!isInited()) {
        return QQuickPaintedItem::event(event);
    }

    QEvent::Type eventType = event->type();
    auto keyEvent = dynamic_cast<QKeyEvent*>(event);

    bool isContextMenuEvent = ((eventType == QEvent::ShortcutOverride && keyEvent->key() == Qt::Key_Menu)
                               || eventType == QEvent::Type::ContextMenu) && hasFocus();

    if (isContextMenuEvent) {
        ContextMenuEvent contextMenuEvent;
        if (const QContextMenuEvent* qtEvent = dynamic_cast<QContextMenuEvent*>(event)) {
            contextMenuEvent = fromQtContextMenuEvent(qtEvent, mapFromGlobal(qtEvent->globalPos()));
        } else {
            // The menu key: the menu is at the selection
            contextMenuEvent.reason = ContextMenuEvent::Reason::Keyboard;
        }

        inputController()->contextMenuEvent(contextMenuEvent);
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

void NotationScene::inputMethodEvent(QInputMethodEvent* event)
{
    if (isInited()) {
        InputMethodEvent textEvent = fromQtInputMethodEvent(event);
        inputController()->inputMethodEvent(textEvent);
        event->setAccepted(textEvent.isAccepted());
    }
}

QVariant NotationScene::inputMethodQuery(Qt::InputMethodQuery query) const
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

void NotationScene::dragEnterEvent(QDragEnterEvent* event)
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

void NotationScene::dragLeaveEvent(QDragLeaveEvent*)
{
    if (isInited()) {
        inputController()->dragLeaveEvent();
    }
}

void NotationScene::dragMoveEvent(QDragMoveEvent* event)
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

void NotationScene::dropEvent(QDropEvent* event)
{
    if (isInited()) {
        DragDropEvent dragEvent = fromQtDragEvent(event, event->mimeData(), this, dragFormats());
        inputController()->dropEvent(dragEvent);
        applyToQtDragEvent(dragEvent, event);
    }
}

bool NotationScene::isInited() const
{
    if (qFuzzyIsNull(width()) || qFuzzyIsNull(height())) {
        return false;
    }

    return view()->notation() != nullptr;
}

void NotationScene::onPlayingChanged(bool isPlaying)
{
    if (m_playbackCursorItem) {
        m_playbackCursorItem->setVisible(isPlaying);
    }
}

void NotationScene::onPlaybackCursorRectChanged()
{
    if (!m_loadCalled || !m_playbackCursorItem) {
        return;
    }

    QRectF cursorRect = view()->fromLogical(playbackCursorControl()->geometry()).toQRectF();
    cursorRect.setWidth(std::max(std::round(cursorRect.width()), 1.0)); // makes it move more smoothly

    QRectF viewRect(0.0, 0.0, width(), height());
    QRectF newRect = cursorRect.intersected(viewRect);

    m_playbackCursorItem->setX(newRect.x());
    m_playbackCursorItem->setY(newRect.y());
    m_playbackCursorItem->setSize(newRect.size());
}

bool NotationScene::automationMode() const
{
    return notationAutomation() ? notationAutomation()->isAutomationModeEnabled() : false;
}

QVariantList NotationScene::automationWidgetAnchorPositions() const
{
    return m_automationWidgetAnchorPositions;
}

QQuickItem* NotationScene::automationLinesLayer() const
{
    return m_automationLinesContainer;
}

void NotationScene::setAutomationLinesLayer(QQuickItem* layer)
{
    if (m_automationLinesContainer == layer) {
        return;
    }
    m_automationLinesContainer = layer;
}

void NotationScene::updateAutomationWidgetAnchorPositions()
{
    QVariantList positionsVariantList;

    if (automationMode() && m_notationAutomationController) {
        const RectF& viewport = view()->viewport();
        const std::vector<muse::PointF> positions = m_notationAutomationController->automationWidgetAnchorPositions(viewport);
        positionsVariantList.reserve(positions.size());
        for (const PointF& position : positions) {
            positionsVariantList << QVariantMap { { "x", position.x() }, { "y", position.y() }, };
        }
    }

    if (positionsVariantList != m_automationWidgetAnchorPositions) {
        m_automationWidgetAnchorPositions = positionsVariantList;
        emit automationWidgetAnchorPositionsChanged();
    }
}

muse::ui::AccessibleItem* NotationScene::accessibleParent() const
{
    return m_accessibleParent;
}

void NotationScene::setAccessibleParent(muse::ui::AccessibleItem* parent)
{
    if (m_accessibleParent == parent) {
        return;
    }

    m_accessibleParent = parent;

    if (m_notationAutomationController) {
        m_notationAutomationController->setAccessibleParent(parent);
    }

    emit accessibleParentChanged();
}

void NotationScene::setPlaybackCursorItem(QQuickItem* cursor)
{
    if (m_playbackCursorItem == cursor) {
        return;
    }

    m_playbackCursorItem = cursor;

    if (m_playbackCursorItem) {
        m_playbackCursorItem->setVisible(isPlaying());
        m_playbackCursorItem->setEnabled(false); // ignore mouse & keyboard events
        m_playbackCursorItem->setProperty("color", notationViewConfiguration()->playbackCursorColor().toQColor());

        connect(m_playbackCursorItem, &QObject::destroyed, this, [this]() {
            m_playbackCursorItem = nullptr;
        });
    }
}

// The platform part of the scene

void NotationScene::showSearch()
{
    emit showSearchRequested();
}

bool NotationScene::selectAutomationPointAt(const PointF& viewPos)
{
    if (!m_notationAutomationController || !m_automationLinesContainer) {
        return false;
    }

    const QPointF linesParentPos = m_automationLinesContainer->mapFromItem(this, viewPos.toQPointF());
    return m_notationAutomationController->selectPointAtPosition(linesParentPos);
}

void NotationScene::showAutomationPointContextMenu(const PointF& viewPos)
{
    emit showAutomationPointContextMenuRequested(viewPos.toQPointF());
}

void NotationScene::openElementContextMenu(engraving::ElementType elementType, const PointF& viewPos)
{
    emit showElementContextMenuRequested(static_cast<int>(elementType), viewPos.toQPointF());
}

void NotationScene::closeContextMenu()
{
    emit hideContextMenuRequested();
}

void NotationScene::openElementPopup(ElementPopupType popupType)
{
    emit showElementPopupRequested(static_cast<AbstractElementPopupModel::PopupModelType>(popupType));
}

void NotationScene::closeElementPopup()
{
    emit hideElementPopupRequested();
}

void NotationScene::requestFocus()
{
    emit activeFocusRequested();
}

void NotationScene::setTextInputActive(bool active)
{
    setFlag(QQuickItem::ItemAcceptsInputMethod, active);
    setFocus(false); // Remove focus once so that the IME reloads the state
    forceFocusIn();
}

bool NotationScene::isMainView() const
{
    return m_isMainView;
}

void NotationScene::setIsMainView(bool isMainView)
{
    if (m_isMainView == isMainView) {
        return;
    }

    m_isMainView = isMainView;
    emit isMainViewChanged(m_isMainView);
}

bool NotationScene::readonly() const
{
    return view()->readonly();
}

void NotationScene::setReadonly(bool readonly)
{
    if (view()->readonly() == readonly) {
        return;
    }

    if (inputController()) {
        inputController()->setReadonly(readonly);
    }

    view()->setReadonly(readonly);

    onReadonlyChanged();
}

void NotationScene::onReadonlyChanged()
{
    emit readonlyChanged();
}

bool NotationScene::publishMode() const
{
    return view()->publishMode();
}

void NotationScene::setPublishMode(bool publishMode)
{
    view()->setPublishMode(publishMode);
    onPublishModeChanged();
}

void NotationScene::onPublishModeChanged()
{
    // The published view is readonly
    if (publishMode()) {
        setReadonly(true);
    }

    emit publishModeChanged();
}

void NotationScene::onPlaybackCursorChanged()
{
    // The cursor is a separate item, it is moved without the redraw of the view
    onPlaybackCursorRectChanged();
}

PointF NotationScene::pointerPosition() const
{
    return PointF::fromQPointF(mapFromGlobal(QCursor::pos()));
}

Pixmap NotationScene::foregroundWallpaper() const
{
    return m_foregroundWallpaperLoader.pixmap(notationViewConfiguration()->foregroundWallpaperPath());
}
