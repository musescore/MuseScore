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

#include "global/timer.h"

#include "modularity/ioc.h"
#include "notation/inotationconfiguration.h"
#include "notation/view/inotationscene.h"
#include "notation/view/notationviewbase.h"
#include "notation/view/inotationviewconfiguration.h"
#include "notation/view/outgoingdrag.h"
#include "notation/view/controls/icontinuouspanelcontrol.h"
#include "notation/view/controls/iloopmarkercontrol.h"
#include "notation/view/controls/iplaybackcursorcontrol.h"
#include "notation/view/controls/notationscenecontrolslot.h"
#include "notationscene/internal/wallpaperloader.h"
#include "project/iprojectsession.h"
#include "ui/idragcontroller.h"
#include "ui/imainwindow.h"
#include "ui/iuiconfiguration.h"
#include "playback/iplaybackcontroller.h"

#include "notationscene/inotationsceneconfiguration.h"
#include "notationviewinputcontroller.h"
#include "notationautomationcontroller.h"
#include "abstractelementpopupmodel.h"

namespace mu::notation {
class AbstractNotationPaintView : public muse::uicomponents::QuickPaintedView, public NotationViewBase, public INotationScene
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
    muse::GlobalInject<muse::ui::IUiConfiguration> uiConfiguration;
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

    Q_INVOKABLE bool moveCanvas(double dx, double dy) override;

    Q_INVOKABLE void pinchToZoom(qreal scaleFactor, const QPointF& pos);

    bool isNoteEnterMode() const;

    INotationInteractionPtr notationInteraction() const;
    INotationPlaybackPtr notationPlayback() const;

    qreal startHorizontalScrollPosition() const;
    qreal horizontalScrollbarSize() const;
    qreal startVerticalScrollPosition() const;
    qreal verticalScrollbarSize() const;

    QVariant matrix() const;
    QRectF viewport_property() const;

    bool automationMode() const;

    bool isMainView() const;
    void setIsMainView(bool isMainView);

    // NotationViewBase: the platform part
    void scheduleRedraw(const muse::RectF& rect = muse::RectF()) override;

    // INotationView
    void paintView(muse::draw::Painter* painter, const muse::RectF& viewRect) override;
    void setScaling(double scaling, const muse::PointF& pos, bool overrideZoomType = true) override;

    // INotationScene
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
    // Draw
    void paint(QPainter* painter) override;

    virtual void onNotationSetup();

    virtual void onLoadNotation(INotationPtr notation);
    virtual void onUnloadNotation(INotationPtr notation);

    //! NOTE The navigator and the preview of the template don't init the zoom, the main view does
    void initZoomAndPosition() override;
    void onNotationSet() override;
    void subscribeToNotation() override;
    void unsubscribeFromNotation() override;
    void onMatrixChanged(const muse::draw::Transform& oldMatrix, const muse::draw::Transform& newMatrix, bool overrideZoomType) override;
    void onCanvasMoved() override;
    void onNotationChanged(const muse::RectF& logicRect) override;
    void onScoreChanged() override;
    double continuousPanelWidth() override;
    void onReadonlyChanged() override;
    void onPublishModeChanged() override;
    muse::draw::Pixmap foregroundWallpaper() const override;

protected slots:
    virtual void onViewSizeChanged();

private:
    NotationViewInputController* inputController() const;

    INotationNoteInputPtr notationNoteInput() const;
    INotationElementsPtr notationElements() const;
    INotationStylePtr notationStyle() const;
    INotationSelectionPtr notationSelection() const;
    INotationAutomationPtr notationAutomation() const;

    void initBackground();
    void initNavigatorOrientation();

    void onCurrentNotationChanged();
    bool isInited() const;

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

    void onNoteInputStateChanged();

    void initControlSlots();
    void updateLoopMarkers();

    void paintInteraction(muse::draw::Painter* painter);
    void paintControls(muse::draw::Painter* painter);

    void updateTextCursorBlinking();

    void onPlayingChanged();
    void updatePlaybackCursorInterpolated();
    void movePlaybackCursor(muse::midi::tick_t tick);

    void onPlaybackCursorRectChanged();

    //! NOTE Keeps the logical rect (e.g. the playback cursor) in the middle of the view
    bool adjustCanvasPositionSmoothPan(const muse::RectF& logicRect);

    //! NOTE Whether the playback follows the cursor vertically: only if the page has more than one system, or the cursor is not visible
    bool shouldAdjustCanvasVerticallyDuringPlayback(const muse::RectF& cursorRect);

    void updateShadowNoteVisibility();

    void paintBackground(const muse::RectF& rect, muse::draw::Painter* painter);

    bool m_loadCalled = false;
    QQuickItem* m_automationLinesContainer = nullptr;
    std::unique_ptr<NotationViewInputController> m_inputController;

    ElementPopupType m_currentElementPopupType = ElementPopupType::Undefined;
    bool m_isContextMenuOpen = false;

    std::unique_ptr<NotationAutomationController> m_notationAutomationController;
    WallpaperLoader m_backgroundWallpaperLoader;
    mutable WallpaperLoader m_foregroundWallpaperLoader; // the cache, the scene asks for the wallpaper in a const method

    qreal m_previousVerticalScrollPosition = 0;
    qreal m_previousHorizontalScrollPosition = 0;

    int m_lastAcceptedKey = -1;

    QPointer<QDrag> m_outgoingDrag;
    bool m_isMainView = false;

    bool m_autoScrollEnabled = true;
    bool m_isAutomaticallyPanEnabled = false;
    bool m_isSmoothPanningEnabled = false;
    muse::Timer m_textCursorBlinkTimer { std::chrono::milliseconds(500) };
    QTimer m_enableAutoScrollTimer;

    muse::RectF m_shadowNoteRect;
    muse::RectF m_previewMeasureRect;
    QQuickItem* m_playbackCursorItem = nullptr;

    muse::secs_t m_lastPlaybackPosition = 0.;
    qint64 m_lastPlaybackPositionUpdateTimeNs = 0;
    QTimer m_updatePlaybackCursorInterpolatedTimer;
    QElapsedTimer m_elapsedTimer;

    //! NOTE The slots of the controls, temporarily here, until the base scene takes them
    NotationSceneControlSlot<INotationSceneControl> m_noteInputCursor;
    NotationSceneControlSlot<INotationSceneControl> m_ruler;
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
