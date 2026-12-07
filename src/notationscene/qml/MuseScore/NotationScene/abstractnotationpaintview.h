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
#pragma once

#include <QDrag>
#include <QPointer>
#include <QTimer>
#include <QElapsedTimer>
#include <qqmlintegration.h>

#include "uicomponents/qml/Muse/UiComponents/quickpaintedview.h"

#include "async/asyncable.h"
#include "global/timer.h"

#include "modularity/ioc.h"
#include "notation/inotationconfiguration.h"
#include "notation/inotationcontextconfiguration.h"
#include "notation/view/inotationscene.h"
#include "notation/view/inotationview.h"
#include "notation/view/inotationviewconfiguration.h"
#include "notation/view/viewtransform.h"
#include "notation/view/outgoingdrag.h"
#include "notationscene/internal/wallpaperloader.h"
#include "project/iprojectsession.h"
#include "ui/idragcontroller.h"
#include "ui/imainwindow.h"
#include "ui/iuiconfiguration.h"
#include "playback/iplaybackcontroller.h"

#include "notationscene/inotationsceneconfiguration.h"
#include "notationviewinputcontroller.h"
#include "notationautomationcontroller.h"
#include "notation/view/controls/icontinuouspanelcontrol.h"
#include "notation/view/controls/iloopmarkercontrol.h"
#include "notation/view/controls/iplaybackcursorcontrol.h"
#include "notation/view/controls/notationscenecontrolslot.h"
#include "abstractelementpopupmodel.h"

namespace mu::notation {
class AbstractNotationPaintView : public muse::uicomponents::QuickPaintedView, public INotationView, public INotationScene,
    public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable as it is an abstract base class")

    Q_PROPERTY(qreal startHorizontalScrollPosition READ startHorizontalScrollPosition NOTIFY horizontalScrollChanged)
    Q_PROPERTY(qreal horizontalScrollbarSize READ horizontalScrollbarSize NOTIFY horizontalScrollChanged)
    Q_PROPERTY(qreal startVerticalScrollPosition READ startVerticalScrollPosition NOTIFY verticalScrollChanged)
    Q_PROPERTY(qreal verticalScrollbarSize READ verticalScrollbarSize NOTIFY verticalScrollChanged)

    Q_PROPERTY(QVariant matrix READ matrix NOTIFY matrixChanged)
    Q_PROPERTY(QRectF viewport READ viewport_property NOTIFY viewportChanged)

    Q_PROPERTY(bool publishMode READ publishMode WRITE setPublishMode NOTIFY publishModeChanged)
    Q_PROPERTY(bool automationMode READ automationMode NOTIFY automationModeChanged)

    Q_PROPERTY(bool isMainView READ isMainView WRITE setIsMainView NOTIFY isMainViewChanged)

    Q_PROPERTY(bool readOnly READ readonly WRITE setReadonly NOTIFY readonlyChanged)

    muse::GlobalInject<INotationConfiguration> notationConfiguration;
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;
    muse::GlobalInject<INotationSceneConfiguration> configuration;
    muse::GlobalInject<engraving::IEngravingConfiguration> engravingConfiguration;
    muse::GlobalInject<muse::ui::IUiConfiguration> uiConfiguration;
    muse::ContextInject<INotationContextConfiguration> notationContextConfiguration = { this };
    muse::ContextInject<project::IProjectSession> projectSession = { this };
    muse::ContextInject<muse::ui::IMainWindow> mainWindow = { this };
    muse::ContextInject<muse::ui::IDragController> dragController = { this };
    muse::ContextInject<playback::IPlaybackState> playbackState = { this };

public:
    explicit AbstractNotationPaintView(QQuickItem* parent = nullptr);
    ~AbstractNotationPaintView() override;

    Q_INVOKABLE void load();

    Q_INVOKABLE void scrollHorizontal(qreal position);
    Q_INVOKABLE void scrollVertical(qreal position);

    Q_INVOKABLE void zoomIn();
    Q_INVOKABLE void zoomOut();

    Q_INVOKABLE void selectOnNavigationActive();

    Q_INVOKABLE void forceFocusIn();

    Q_INVOKABLE void onContextMenuIsOpenChanged(bool open);
    Q_INVOKABLE void onElementPopupIsOpenChanged(const PopupModelType& popupType = PopupModelType::TYPE_UNDEFINED);

    Q_INVOKABLE void setPlaybackCursorItem(QQuickItem* cursor);

    INotationPtr notation() const override;

    double viewWidth() const override;
    double viewHeight() const override;

    muse::PointF toLogical(const muse::PointF& point) const override;
    muse::PointF toLogical(const QPointF& point) const;
    muse::RectF toLogical(const muse::RectF& rect) const;

    muse::PointF fromLogical(const muse::PointF& point) const override;
    muse::RectF fromLogical(const muse::RectF& rect) const override;

    Q_INVOKABLE bool moveCanvas(double dx, double dy) override;
    void moveCanvasVertical(double dy) override;
    void moveCanvasHorizontal(double dx) override;

    double currentScaling() const override;
    void setScaling(double scaling, const muse::PointF& pos, bool overrideZoomType = true) override;
    void scale(qreal factor, const muse::PointF& pos, bool overrideZoomType = true);

    Q_INVOKABLE void pinchToZoom(qreal scaleFactor, const QPointF& pos);

    bool isNoteEnterMode() const;

    void showContextMenu(ElementType elementType, const muse::PointF& pos) override;
    void hideContextMenu() override;

    void showSearch() override;

    void showElementPopup(ElementType elementType) override;
    void hideElementPopup(ElementPopupType popupType = ElementPopupType::Undefined) override;
    void toggleElementPopup(ElementType elementType) override;
    bool isElementPopupOpen(ElementPopupType popupType) const override;

    INotationInteractionPtr notationInteraction() const;
    INotationPlaybackPtr notationPlayback() const;

    void setViewCursor(ViewCursor cursor) override;

    void startOutgoingDrag(const OutgoingDrag& drag, const muse::PointF& hotSpot) override;
    bool isOutgoingDragStarted() const override;
    void endOutgoingDrag() override;

    void scheduleRedraw(const muse::RectF& rect = muse::RectF()) override;

    qreal startHorizontalScrollPosition() const;
    qreal horizontalScrollbarSize() const;
    qreal startVerticalScrollPosition() const;
    qreal verticalScrollbarSize() const;

    QVariant matrix() const;

    muse::PointF viewportTopLeft() const override;
    muse::RectF viewport() const;
    QRectF viewport_property() const;

    bool publishMode() const;
    void setPublishMode(bool arg);

    bool automationMode() const;

    bool isMainView() const;
    void setIsMainView(bool isMainView);

    bool readonly() const;
    void setReadonly(bool readonly);

signals:
    void showContextMenuRequested(int elementType, const QPointF& viewPos);
    void hideContextMenuRequested();

    void showSearchRequested();

    void showElementPopupRequested(mu::notation::AbstractElementPopupModel::PopupModelType modelType);
    void hideElementPopupRequested();
    void isPopupOpenChanged(bool isPopupOpen);

    void showAutomationTooltipRequested(const QPointF& viewPos, const QString& val);
    void hideAutomationTooltipRequested();

    void horizontalScrollChanged();
    void verticalScrollChanged();

    void backgroundColorChanged(QColor color);
    void matrixChanged();
    void viewportChanged();
    void publishModeChanged();
    void automationModeChanged();

    void activeFocusRequested();

    void isMainViewChanged(bool isMainView);

    void readonlyChanged();

protected:
    void setNotation(INotationPtr notation);

    NotationViewController* viewController() const;
    NotationViewInputController* inputController() const;

    void setMatrix(const muse::draw::Transform& matrix);

    void moveCanvasToCenter();
    bool moveCanvasToPosition(const muse::PointF& logicPos);

    muse::RectF notationContentRect() const override;

    // Draw
    void paint(QPainter* painter) override;

    virtual void onNotationSetup();

    virtual void onLoadNotation(INotationPtr notation);
    virtual void onUnloadNotation(INotationPtr notation);

    virtual void initZoomAndPosition();

    virtual void onMatrixChanged(const muse::draw::Transform& oldMatrix, const muse::draw::Transform& newMatrix, bool overrideZoomType);

protected slots:
    virtual void onViewSizeChanged();

private:
    INotationNoteInputPtr notationNoteInput() const;
    INotationElementsPtr notationElements() const;
    INotationStylePtr notationStyle() const;
    INotationSelectionPtr notationSelection() const;
    INotationAutomationPtr notationAutomation() const;

    void clear();
    void initBackground();
    void initNavigatorOrientation();

    void onCurrentNotationChanged();
    bool isInited() const;

    bool doMoveCanvas(qreal dx, qreal dy);

    muse::RectF correctDrawRect(const muse::RectF& rect) const;

    // Input
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void hoverMoveEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    bool event(QEvent* event) override;
    bool shortcutOverride(QKeyEvent* event);
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void inputMethodEvent(QInputMethodEvent* event) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;

    bool ensureViewportInsideScrollableArea();

    bool adjustCanvasPosition(const muse::RectF& logicRect, bool adjustVertically = true);
    bool adjustCanvasPositionSmoothPan(const muse::RectF& cursorRect);

    void onNoteInputStateChanged();

    void onShowItemRequested(const INotationInteraction::ShowItemRequest& request);
    void updateTextCursorBlinking();

    void onPlayingChanged();
    void updatePlaybackCursorInterpolated();
    void movePlaybackCursor(muse::midi::tick_t tick);
    bool shouldAdjustCanvasVerticallyDuringPlayback(const muse::RectF& cursorRect);

    void onPlaybackCursorRectChanged();

    void updateLoopMarkers();
    void updateShadowNoteVisibility();

    const Page* pageByPoint(const muse::PointF& point) const;
    muse::PointF alignToCurrentPageBorder(const muse::RectF& showRect, const muse::PointF& pos) const;

    void paintBackground(const muse::RectF& rect, muse::draw::Painter* painter);

    void updateTransformContent();

    INotationPtr m_notation;
    ViewTransform m_transform;

    bool m_loadCalled = false;
    std::unique_ptr<NotationViewController> m_viewController;
    std::unique_ptr<NotationViewInputController> m_inputController;
    QQuickItem* m_automationLinesContainer = nullptr;
    std::unique_ptr<NotationAutomationController> m_notationAutomationController;
    //! NOTE The slots of the controls, temporarily here, until the base scene takes them
    NotationSceneControlSlot<INotationSceneControl> m_noteInputCursor;
    NotationSceneControlSlot<INotationSceneControl> m_ruler;
    NotationSceneControlSlot<INotationSceneControl> m_pendingTupletMarker;
    NotationSceneControlSlot<ILoopMarkerControl> m_loopInMarker;
    NotationSceneControlSlot<ILoopMarkerControl> m_loopOutMarker;
    NotationSceneControlSlot<IPlaybackCursorControl> m_playbackCursor;
    NotationSceneControlSlot<IContinuousPanelControl> m_continuousPanel;
    WallpaperLoader m_backgroundWallpaperLoader;
    WallpaperLoader m_foregroundWallpaperLoader;

    qreal m_previousVerticalScrollPosition = 0;
    qreal m_previousHorizontalScrollPosition = 0;

    bool m_readonly = false;
    bool m_publishMode = false;
    int m_lastAcceptedKey = -1;

    QPointer<QDrag> m_outgoingDrag;
    bool m_isMainView = false;

    bool m_autoScrollEnabled = true;
    bool m_isAutomaticallyPanEnabled = false;
    bool m_isSmoothPanningEnabled = false;
    muse::Timer m_textCursorBlinkTimer { std::chrono::milliseconds(500) };
    QTimer m_enableAutoScrollTimer;

    ElementPopupType m_currentElementPopupType = ElementPopupType::Undefined;
    bool m_isContextMenuOpen = false;

    muse::RectF m_shadowNoteRect;
    muse::RectF m_previewMeasureRect;

    struct PageCache {
        const Page* page = nullptr;
        std::optional<bool> adjustVerticallyDuringPlayback;

        void clear()
        {
            *this = PageCache();
        }
    } mutable m_pageCache;

    QQuickItem* m_playbackCursorItem = nullptr;

    muse::secs_t m_lastPlaybackPosition = 0.;
    qint64 m_lastPlaybackPositionUpdateTimeNs = 0;
    QTimer m_updatePlaybackCursorInterpolatedTimer;
    QElapsedTimer m_elapsedTimer;
};
}
