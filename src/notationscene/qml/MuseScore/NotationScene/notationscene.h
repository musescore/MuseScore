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

#include "modularity/ioc.h"
#include "notation/inotationconfiguration.h"
#include "notation/view/notationscenebase.h"
#include "notation/view/inotationviewconfiguration.h"
#include "notation/view/outgoingdrag.h"
#include "notationscene/internal/wallpaperloader.h"
#include "project/iprojectsession.h"
#include "ui/idragcontroller.h"
#include "ui/imainwindow.h"
#include "ui/iuiconfiguration.h"
#include "ui/qml/Muse/Ui/qmlaccessible.h"

#include "notationscene/inotationsceneconfiguration.h"
#include "notationautomationcontroller.h"
#include "abstractelementpopupmodel.h"

namespace mu::notation {
//! NOTE The scene of the notation on the desktop (QtQuick): the main view of the score with the controls and the editing.
//! It converts the events of Qt for the input controller, paints the background, shows the menus and the popups by QML.
//! Its view (NotationScene::View) redraws this item.
//! The views without the controls (e.g. the navigator, the preview of the template) are NotationView
class NotationSceneInputController;
class NotationScene : public muse::uicomponents::QuickPaintedView, public NotationSceneBase
{
    Q_OBJECT
    QML_ELEMENT;

    Q_PROPERTY(qreal startHorizontalScrollPosition READ startHorizontalScrollPosition NOTIFY horizontalScrollChanged)
    Q_PROPERTY(qreal horizontalScrollbarSize READ horizontalScrollbarSize NOTIFY horizontalScrollChanged)
    Q_PROPERTY(qreal startVerticalScrollPosition READ startVerticalScrollPosition NOTIFY verticalScrollChanged)
    Q_PROPERTY(qreal verticalScrollbarSize READ verticalScrollbarSize NOTIFY verticalScrollChanged)

    Q_PROPERTY(QVariant matrix READ matrix NOTIFY matrixChanged)
    Q_PROPERTY(QRectF viewport READ viewport_property NOTIFY viewportChanged)

    Q_PROPERTY(bool publishMode READ publishMode WRITE setPublishMode NOTIFY publishModeChanged)
    Q_PROPERTY(bool automationMode READ automationMode NOTIFY automationModeChanged)

    Q_PROPERTY(QQuickItem * automationLinesLayer READ automationLinesLayer WRITE setAutomationLinesLayer)
    Q_PROPERTY(QVariantList automationWidgetAnchorPositions READ automationWidgetAnchorPositions
               NOTIFY automationWidgetAnchorPositionsChanged)

    Q_PROPERTY(bool isMainView READ isMainView WRITE setIsMainView NOTIFY isMainViewChanged)

    Q_PROPERTY(muse::ui::AccessibleItem
               * accessibleParent READ accessibleParent WRITE setAccessibleParent NOTIFY accessibleParentChanged)

    Q_PROPERTY(bool readOnly READ readonly WRITE setReadonly NOTIFY readonlyChanged)

    //! NOTE The main view keeps its matrix in the view state of the notation, it is set once when the item is created
    Q_PROPERTY(bool syncMatrixWithViewState READ syncMatrixWithViewState WRITE setSyncMatrixWithViewState)

    muse::GlobalInject<INotationConfiguration> notationConfiguration;
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;
    muse::GlobalInject<INotationSceneConfiguration> configuration;
    muse::GlobalInject<muse::ui::IUiConfiguration> uiConfiguration;
    muse::ContextInject<project::IProjectSession> projectSession = { this };
    muse::ContextInject<muse::ui::IMainWindow> mainWindow = { this };
    muse::ContextInject<muse::ui::IDragController> dragController = { this };

public:
    explicit NotationScene(QQuickItem* parent = nullptr);
    ~NotationScene() override;

    Q_INVOKABLE void load();

    Q_INVOKABLE void zoomIn();
    Q_INVOKABLE void zoomOut();
    Q_INVOKABLE void scrollHorizontal(qreal position);
    Q_INVOKABLE void scrollVertical(qreal position);
    Q_INVOKABLE bool moveCanvas(double dx, double dy);

    Q_INVOKABLE void selectOnNavigationActive();

    Q_INVOKABLE void forceFocusIn();

    Q_INVOKABLE void onContextMenuIsOpenChanged(bool open);
    Q_INVOKABLE void onElementPopupIsOpenChanged(const PopupModelType& popupType = PopupModelType::TYPE_UNDEFINED);

    Q_INVOKABLE void setPlaybackCursorItem(QQuickItem* cursor);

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

    QVariantList automationWidgetAnchorPositions() const;
    void updateAutomationWidgetAnchorPositions();

    QQuickItem* automationLinesLayer() const;
    void setAutomationLinesLayer(QQuickItem* layer);

    bool syncMatrixWithViewState() const;
    void setSyncMatrixWithViewState(bool sync);

    //! NOTE The main view drives the blinking of the text cursor (not e.g. the navigator)
    bool isMainView() const;
    void setIsMainView(bool isMainView);
    //! NOTE The readonly or published view paints the notation as printed
    bool readonly() const;
    void setReadonly(bool readonly);
    bool publishMode() const;
    void setPublishMode(bool publishMode);

    muse::ui::AccessibleItem* accessibleParent() const;
    void setAccessibleParent(muse::ui::AccessibleItem* parent);

    // NotationSceneBase: the platform part
    void setViewCursor(ViewCursor cursor) override;
    muse::PointF pointerPosition() const override;
    void setHoverTrackingEnabled(bool enabled) override;
    void startOutgoingDrag(const OutgoingDrag& drag, const muse::PointF& hotSpot) override;
    bool isOutgoingDragStarted() const override;
    void endOutgoingDrag() override;
    void showSearch() override;

signals:
    void showElementContextMenuRequested(int elementType, const QPointF& viewPos);
    void showAutomationPointContextMenuRequested(const QPointF& viewPos);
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
    void automationWidgetAnchorPositionsChanged();

    void activeFocusRequested();

    void isMainViewChanged(bool isMainView);

    void accessibleParentChanged();

    void readonlyChanged();

protected:
    // Draw
    void paint(QPainter* painter) override;

    virtual void onNotationSetup();

    virtual void onLoadNotation(INotationPtr notation);
    virtual void onUnloadNotation(INotationPtr notation);

    // NotationSceneBase: the platform part
    bool selectAutomationPointAt(const muse::PointF& viewPos) override;
    void showAutomationPointContextMenu(const muse::PointF& viewPos) override;

    void openElementContextMenu(engraving::ElementType elementType, const muse::PointF& viewPos) override;
    void closeContextMenu() override;
    void openElementPopup(ElementPopupType popupType) override;
    void closeElementPopup() override;
    void requestFocus() override;
    void setTextInputActive(bool active) override;

    void scheduleAdvance() override;
    void onPlayingChanged(bool isPlaying) override;
    void onPlaybackCursorChanged() override;
    void onNotationSet() override;
    void onNoteInputStateChanged() override;

protected slots:
    virtual void onViewSizeChanged();

private:
    //! NOTE The view of the scene: it redraws this item and tells it about the changes of the view
    class View;

    // The view of the scene
    void redraw(const muse::RectF& rect);
    muse::draw::Pixmap foregroundWallpaper() const;
    void onViewMatrixChanged(const muse::draw::Transform& newMatrix) override;
    void onPublishModeChanged();
    void onReadonlyChanged();

    INotationNoteInputPtr notationNoteInput() const;
    INotationAutomationPtr notationAutomation() const;

    void initBackground();
    void initNavigatorOrientation();

    void onCurrentNotationChanged();
    bool isInited() const;

    muse::RectF correctDrawRect(const muse::RectF& rect) const;

    INotationSceneInputController* inputController() const;

    QCursor scrubCursor() const;

    // Input
    //! NOTE A virtual of the item, not its signal: it is not called on the base scene while the item is destroyed
    void focusOutEvent(QFocusEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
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

    void onPlaybackCursorRectChanged();

    void paintBackground(const muse::RectF& rect, muse::draw::Painter* painter);

    bool m_loadCalled = false;
    QVariantList m_automationWidgetAnchorPositions;
    bool m_isMainView = false;
    std::shared_ptr<NotationSceneInputController> m_inputController;
    QPointer<muse::ui::AccessibleItem> m_accessibleParent;
    QQuickItem* m_automationLinesContainer = nullptr;
    std::unique_ptr<NotationAutomationController> m_notationAutomationController;
    WallpaperLoader m_backgroundWallpaperLoader;
    mutable WallpaperLoader m_foregroundWallpaperLoader; // the cache, the scene asks for the wallpaper in a const method

    bool m_isMousePressed = false; // the press is not released yet: the loss of the grab cancels it
    int m_lastAcceptedKey = -1;

    QPointer<QDrag> m_outgoingDrag;

    QTimer m_advanceTimer;

    QQuickItem* m_playbackCursorItem = nullptr;
};
}
