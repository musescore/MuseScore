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

#include <chrono>
#include <optional>
#include <set>

#include <QtEvents>

#include "notation/inotationviewcontroller.h"

#include "modularity/ioc.h"
#include "interactive/iinteractive.h"

#include "async/asyncable.h"

#include "project/iprojectsession.h"

#include "notation/inotationinteraction.h"
#include "notation/inotationplayback.h"
#include "notation/inotationconfiguration.h"
#include "notation/inotationcontextconfiguration.h"
#include "notation/view/viewtypes.h"
#include "notation/view/iplatformuisettings.h"
#include "notation/types/outgoingdrag.h"
#include "notation/types/viewcursor.h"
#include "notation/types/viewmode.h"

#include "notation/inotationcommandscontroller.h"
#include "notationscene/iselectinstrumentscenario.h"

#include "playback/iplaybackcontroller.h"
#include "shortcuts_v2/icommandshortcutsregister.h"

#include "global/iglobalconfiguration.h"
#include "ui/iuiconfiguration.h"
#include "rcommand/icommanddispatcher.h"

#include "abstractelementpopupmodel.h"

namespace mu::notation {
class IControlledView
{
public:
    virtual ~IControlledView() = default;

    virtual qreal width() const = 0;
    virtual qreal height() const = 0;

    virtual muse::PointF viewportTopLeft() const = 0;

    //! muse::Returns true if the canvas has been moved
    virtual bool moveCanvas(qreal dx, qreal dy) = 0;
    virtual void moveCanvasHorizontal(qreal dx) = 0;
    virtual void moveCanvasVertical(qreal dy) = 0;

    virtual muse::RectF notationContentRect() const = 0;
    virtual qreal currentScaling() const = 0;
    virtual void setScaling(qreal scaling, const muse::PointF& pos, bool overrideZoomType = true) = 0;

    virtual muse::PointF toLogical(const muse::PointF& p) const = 0;
    virtual muse::PointF fromLogical(const muse::PointF& r) const = 0;
    virtual muse::RectF fromLogical(const muse::RectF& r) const = 0;

    virtual bool isNoteEnterMode() const = 0;

    virtual void showContextMenu(const ElementType& elementType, const muse::PointF& pos) = 0;
    virtual void hideContextMenu() = 0;

    virtual void showSearch() = 0;

    virtual void showElementPopup(const ElementType& elementType) = 0;
    virtual void hideElementPopup(const ElementType& elementType) = 0;
    virtual void hideElementPopup(PopupModelType modelType = PopupModelType::TYPE_UNDEFINED) = 0;
    virtual void toggleElementPopup(const ElementType& elementType) = 0;

    virtual bool elementPopupIsOpen(const ElementType& elementType) const = 0;

    virtual INotationInteractionPtr notationInteraction() const = 0;
    virtual INotationPlaybackPtr notationPlayback() const = 0;

    virtual void setViewCursor(ViewCursor cursor) = 0;

    //! The position of the mouse pointer in the view coordinates, if the pointer is over the view
    virtual std::optional<muse::PointF> pointerPosition() const = 0;

    //! Receive the hover events also outside the note input mode
    virtual void setHoverTrackingEnabled(bool enabled) = 0;

    //! The keyboard modifiers held now
    virtual engraving::KeyboardModifiers keyboardModifiers() const = 0;

    virtual void startOutgoingDrag(const OutgoingDrag& drag, const muse::PointF& hotSpot) = 0;
    virtual bool isOutgoingDragStarted() const = 0;
    virtual void endOutgoingDrag() = 0;

    virtual void scheduleRedraw(const muse::RectF& rect = muse::RectF()) = 0;
};

class NotationViewInputController : public INotationViewController, public muse::Contextable, public muse::async::Asyncable
{
public:
    muse::GlobalInject<muse::IGlobalConfiguration> globalConfiguration;
    muse::GlobalInject<INotationConfiguration> configuration;
    muse::GlobalInject<IPlatformUiSettings> platformUiSettings;
    muse::GlobalInject<muse::ui::IUiConfiguration> uiConfiguration;
    muse::GlobalInject<muse::shortcuts::ICommandShortcutsRegister> commandShortcutsRegister;
    muse::ContextInject<INotationContextConfiguration> contextConfiguration = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::ContextInject<playback::IPlaybackController> playbackController = { this };
    muse::ContextInject<project::IProjectSession> projectSession = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::ContextInject<INotationCommandsController> commandsController = { this };
    muse::ContextInject<ISelectInstrumentsScenario> selectInstrumentScenario = { this };

public:
    NotationViewInputController(IControlledView* view, const muse::modularity::ContextPtr& iocCtx);
    ~NotationViewInputController();

    void init();
    void deinit();

    // INotationViewController
    void zoomIn() override;
    void zoomOut() override;
    void zoomToPageWidth() override;
    void zoomToWholePage() override;
    void zoomToTwoPages() override;
    void setZoom(int zoomPercentage) override;

    void setViewMode(ViewMode viewMode) override;

    void nextScreen() override;
    void previousScreen() override;
    void nextPage() override;
    void previousPage() override;
    void startOfScore() override;
    void endOfScore() override;

    void openContextMenuOfSelection() override;

    void togglePopupForItemIfSupports(const EngravingItem* item) override;
    bool elementHasEditPopup(const EngravingItem* item) const override;

    void showSearch() override;

    void redrawView() override;
    // -----------------------

    void initZoom();
    void updateZoomAfterSizeChange();

    void initCanvasPos();

    bool readonly() const;
    void setReadonly(bool readonly);

    void pinchToZoom(qreal scaleFactor, const muse::PointF& pos);
    void wheelEvent(const WheelEvent& event);
    void mousePressEvent(const PointerEvent& event);
    void mouseMoveEvent(const PointerEvent& event);
    void mouseReleaseEvent(const PointerEvent& event);
    void mouseDoubleClickEvent(const PointerEvent& event);
    void hoverMoveEvent(const HoverEvent& event);
    void hoverLeaveEvent(const HoverEvent& event);
    bool shortcutOverrideEvent(const KeyEvent& event);
    void keyPressEvent(KeyEvent& event);
    void keyReleaseEvent(KeyEvent& event);
    void inputMethodEvent(InputMethodEvent& event);

    //! The cursor of the edited text in the view coordinates, if the text is being edited
    std::optional<muse::RectF> textCursorRect() const;

    //! The view has lost the focus, or the application is no longer active
    void viewDeactivated();

    bool ignoreNextMouseContextMenuEvent() const { return m_ignoreNextMouseContextMenuEvent; }

    void dragEnterEvent(DragDropEvent& event);
    void dragLeaveEvent();
    void dragMoveEvent(DragDropEvent& event);
    void dropEvent(DragDropEvent& event);

    ElementType selectionType() const;
    muse::PointF selectionElementPos() const;

private:
    INotationPtr currentNotation() const;
    INotationStylePtr notationStyle() const;
    INotationInteractionPtr viewInteraction() const;
    const INotationInteraction::HitElementContext& hitElementContext() const;

    void onNotationChanged();

    void doZoomToPageWidth();
    void doZoomToWholePage();
    void doZoomToTwoPages();
    int currentZoomIndex() const;
    int currentZoomPercentage() const;
    muse::PointF findZoomFocusPoint() const;
    void doSetZoom(int zoomPercentage, const muse::PointF& pos);
    qreal scalingFromZoomPercentage(int zoomPercentage) const;
    int zoomPercentageFromScaling(qreal scaling) const;

    void moveScreen(int direction);
    void movePage(int direction);

    void setScaling(qreal scaling, const muse::PointF& pos = muse::PointF(), bool overrideZoomType = true);

    void startDragElements(ElementType elementsType, const muse::PointF& elementsOffset, engraving::KeyboardModifiers modifiers);

    void updateShadowNotePopupVisibility(bool forceHide = false);

    void onScrubbingChanged();
    void scrubAtPosition(const muse::PointF& logicalPos);
    bool isScrubShortcutKeyReleased(const KeyEvent& event) const;

    float hitWidth() const;

    struct ClickContext {
        muse::PointF logicClickPos;
        const PointerEvent* event = nullptr;
        mu::engraving::EngravingItem* hitElement = nullptr;
        mu::engraving::staff_idx_t hitStaff = muse::nidx;
        bool isHitGrip = false;
    };

    void handleClickInNoteInputMode(const PointerEvent& event);
    bool mousePress_considerGrip(const ClickContext& ctx); // returns true if event is consumed
    bool mousePress_considerDragOutgoingElement(const ClickContext& ctx);
    void mousePress_considerSelect(const ClickContext& ctx);
    void mousePress_seekSelection(const ClickContext& ctx);
    void cycleOverlappingHitElements(const std::vector<EngravingItem*>& hitElements, staff_idx_t hitStaffIndex,
                                     engraving::KeyboardModifiers modifiers);
    bool mousePress_considerDragOutgoingRange(const ClickContext& ctx);
    bool mousePress_considerStartPasteRangeOnRelease(const ClickContext& ctx);
    void handleLeftClick(const ClickContext& ctx);
    void handleRightClick();
    void handleLeftClickRelease(const muse::PointF& releasePoint);

    bool startTextEditingAllowed() const;
    void updateTextCursorPosition();

    bool isAnchorEditingEvent(const KeyEvent& event) const;

    bool tryPercussionShortcut(const KeyEvent& event);

    IControlledView* m_view = nullptr;

    QList<int> m_possibleZoomPercentages;

    bool m_readonly = false;

    //! NOTE The keys and the modifiers of the scrub shortcut
    std::set<int> m_scrubShortcutKeys;
    engraving::KeyboardModifiers m_scrubShortcutModifiers;

    bool m_isCanvasDragged = false;
    bool isTripleClickPending() const;
    std::chrono::steady_clock::time_point m_lastDoubleClickTime;
    engraving::MouseButtons m_pressedButtons;

    struct MouseDownInfo {
        enum DragAction {
            DragOutgoingElement,
            DragOutgoingRange,
            PasteRangeOnRelease,
            Other,
            Nothing
        } dragAction = Other;

        muse::PointF physicalBeginPoint;
        muse::PointF logicalBeginPoint;
    } m_mouseDownInfo;

    bool doDrop(const DragDropEvent& event);
    bool dropSingle(const muse::PointF& pos, engraving::KeyboardModifiers modifiers);
    void selectInstrumentForPendingDrop();
    void finishPendingDrop(bool drop, const std::optional<InstrumentTemplate>& instrument = std::nullopt);

    std::vector<int> pitchesBeingDragged() const;

    DragDropEvent m_lastDragMoveEvent;

    //! NOTE The drop that waits for the user's answer
    struct PendingDrop {
        std::weak_ptr<INotationInteraction> interaction; // the notation may be closed while the user is asked
        muse::PointF pos;
        engraving::KeyboardModifiers modifiers;
    };
    std::optional<PendingDrop> m_pendingDrop;

    const mu::engraving::EngravingItem* m_prevSelectedElement = nullptr;
    std::vector<const mu::engraving::EngravingItem*> m_notesBeingDragged;

    bool m_hitElementWasAlreadySingleSelected = false;
    bool m_shouldSelectOnLeftClickRelease = false;
    bool m_shouldStartEditOnLeftClickRelease = false;
    bool m_ignoreNextMouseContextMenuEvent = false;
};
}
