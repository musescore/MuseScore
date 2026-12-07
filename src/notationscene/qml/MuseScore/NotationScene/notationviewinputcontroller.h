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
#include <vector>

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
#include "notation/view/inotationscene.h"
#include "notation/view/inotationview.h"
#include "notation/view/inotationviewconfiguration.h"
#include "notation/types/viewmode.h"

#include "notation/inotationcommandscontroller.h"
#include "notation/iselectinstrumentscenario.h"

#include "playback/iplaybackcontroller.h"

#include "global/iglobalconfiguration.h"
#include "rcommand/icommanddispatcher.h"

namespace mu::notation {
class NotationViewInputController : public INotationViewController, public muse::Contextable, public muse::async::Asyncable
{
public:
    muse::GlobalInject<muse::IGlobalConfiguration> globalConfiguration;
    muse::GlobalInject<INotationConfiguration> configuration;
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;
    muse::ContextInject<INotationContextConfiguration> contextConfiguration = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::ContextInject<playback::IPlaybackController> playbackController = { this };
    muse::ContextInject<project::IProjectSession> projectSession = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::ContextInject<INotationCommandsController> commandsController = { this };
    muse::ContextInject<ISelectInstrumentsScenario> selectInstrumentScenario = { this };

public:
    NotationViewInputController(INotationView* view, INotationScene* scene, const muse::modularity::ContextPtr& iocCtx);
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
    bool isNoteInputMode() const;
    const INotationInteraction::HitElementContext& hitElementContext() const;

    void onNotationChanged();

    void doZoomToPageWidth();
    void doZoomToWholePage();
    void doZoomToTwoPages();
    size_t currentZoomIndex() const;
    int currentZoomPercentage() const;
    muse::PointF findZoomFocusPoint() const;
    void doSetZoom(int zoomPercentage, const muse::PointF& pos);
    double scalingFromZoomPercentage(int zoomPercentage) const;
    int zoomPercentageFromScaling(double scaling) const;

    void moveScreen(int direction);
    void movePage(int direction);

    void setScaling(qreal scaling, const muse::PointF& pos = muse::PointF(), bool overrideZoomType = true);

    void startDragElements(ElementType elementsType, const muse::PointF& elementsOffset, engraving::KeyboardModifiers modifiers);

    void updateShadowNotePopupVisibility(bool forceHide = false);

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

    INotationView* m_view = nullptr;
    INotationScene* m_scene = nullptr;

    std::vector<int> m_possibleZoomPercentages;

    bool m_readonly = false;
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
