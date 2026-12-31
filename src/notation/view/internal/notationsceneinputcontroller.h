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

#include "modularity/ioc.h"
#include "interactive/iinteractive.h"

#include "async/asyncable.h"

#include "notation/inotationinteraction.h"
#include "notation/inotationplayback.h"
#include "notation/inotationconfiguration.h"
#include "notation/view/viewtypes.h"
#include "notation/view/inotationscene.h"
#include "notation/view/inotationsceneinputcontroller.h"
#include "notation/view/inotationview.h"
#include "notation/view/inotationscenecontroller.h"
#include "notation/view/inotationviewconfiguration.h"
#include "notation/view/inotationviewinputcontroller.h"
#include "notation/view/inotationviewplayback.h"
#include "notation/types/viewmode.h"

#include "notation/iselectinstrumentscenario.h"

#include "rcommand/icommanddispatcher.h"

namespace mu::notation {
//! NOTE The base controller of the input of the view: what a click, a drag, a key, a drop... means for the notation.
//! The host converts the events of its platform and passes them here. A product can change the policy by inheritance:
//! the inputs and the steps of the handling of a click are virtual
class NotationSceneInputController : public INotationSceneInputController, public muse::Contextable, public muse::async::Asyncable
{
public:
    muse::GlobalInject<INotationConfiguration> configuration;
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::ContextInject<INotationViewPlayback> viewPlayback = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::ContextInject<ISelectInstrumentsScenario> selectInstrumentScenario = { this };

public:
    NotationSceneInputController(INotationScene* scene, std::shared_ptr<INotationViewInputController> viewInputController,
                                 const muse::modularity::ContextPtr& iocCtx);
    ~NotationSceneInputController() override;

    void init();

    bool readonly() const override;
    void setReadonly(bool readonly) override;

    // The inputs

    //! NOTE Passes the event to the handler of its type, Cancel stops the current action (see cancelPointerAction)
    void pointerEvent(const PointerEvent& event) override;
    void mousePressEvent(const PointerEvent& event) override;
    void mouseMoveEvent(const PointerEvent& event) override;
    void mouseReleaseEvent(const PointerEvent& event) override;
    void mouseDoubleClickEvent(const PointerEvent& event) override;
    void hoverMoveEvent(const HoverEvent& event) override;
    void hoverLeaveEvent(const HoverEvent& event) override;
    void wheelEvent(const WheelEvent& event) override;
    void pinchEvent(PinchEvent& event) override;
    bool shortcutOverrideEvent(const KeyEvent& event) override;
    void keyEvent(KeyEvent& event) override;
    void keyPressEvent(KeyEvent& event) override;
    void keyReleaseEvent(KeyEvent& event) override;
    void inputMethodEvent(InputMethodEvent& event) override;
    void contextMenuEvent(ContextMenuEvent& event) override;
    void dragEnterEvent(DragDropEvent& event) override;
    void dragLeaveEvent() override;
    void dragMoveEvent(DragDropEvent& event) override;
    void dropEvent(DragDropEvent& event) override;

    //! The cursor of the edited text in the view coordinates, if the text is being edited
    std::optional<muse::RectF> textCursorRect() const override;

protected:
    struct ClickContext {
        muse::PointF logicClickPos;
        const PointerEvent* event = nullptr;
        mu::engraving::EngravingItem* hitElement = nullptr;
        mu::engraving::staff_idx_t hitStaff = muse::nidx;
        bool isHitGrip = false;
    };

    // The steps of the handling, a product can change them

    virtual void handleClickInNoteInputMode(const PointerEvent& event);
    virtual bool mousePress_considerGrip(const ClickContext& ctx); // returns true if event is consumed
    virtual bool mousePress_considerDragOutgoingElement(const ClickContext& ctx);
    virtual void mousePress_considerSelect(const ClickContext& ctx);
    virtual void handleLeftClick(const ClickContext& ctx);
    virtual void handleLeftClickRelease(const muse::PointF& releasePoint);
    virtual bool tryPercussionShortcut(const KeyEvent& event);

    //! NOTE The platform took the pointer away (e.g. a touch became a system gesture): the current action is stopped
    //! without the handling of the click. The started drag is finished as it is (as on the release), it can be undone
    virtual void cancelPointerAction();

private:
    INotationPtr currentNotation() const;
    IMasterNotationPtr masterNotation() const;
    INotationInteractionPtr viewInteraction() const;
    bool isNoteInputMode() const;
    bool isAutomationMode() const;
    const INotationInteraction::HitElementContext& hitElementContext() const;

    void onNotationChanged();

    void onScrubbingChanged();
    void scrubAtPosition(const muse::PointF& logicalPos);
    bool isScrubShortcutKeyReleased(const KeyEvent& event) const;
    bool isScrubbing() const;

    void endPointerAction(const INotationInteractionPtr& interaction);

    void startDragElements(ElementType elementsType, const muse::PointF& elementsOffset, KeyboardModifiers modifiers);

    void updateShadowNotePopupVisibility(bool forceHide = false);

    float hitWidth() const;

    void mousePress_seekSelection(const ClickContext& ctx);
    void cycleOverlappingHitElements(const std::vector<EngravingItem*>& hitElements, staff_idx_t hitStaffIndex,
                                     KeyboardModifiers modifiers);
    bool mousePress_considerDragOutgoingRange(const ClickContext& ctx);
    bool mousePress_considerStartPasteRangeOnRelease(const ClickContext& ctx);
    void handleRightClick();

    bool startTextEditingAllowed() const;
    void updateTextCursorPosition();

    bool isAnchorEditingEvent(const KeyEvent& event) const;

    INotationView* m_view = nullptr;
    INotationScene* m_scene = nullptr;
    INotationSceneController* m_sceneController = nullptr;
    std::shared_ptr<INotationViewInputController> m_viewInputController = nullptr;

    bool m_readonly = false;

    //! NOTE The shortcut that started the scrub
    INotationViewPlayback::ScrubShortcut m_scrubShortcut;

    bool isTripleClickPending() const;
    std::chrono::steady_clock::time_point m_lastDoubleClickTime;
    MouseButtons m_pressedButtons;
    muse::PointF m_lastHoverPos;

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
    bool dropSingle(const muse::PointF& pos, KeyboardModifiers modifiers);
    void selectInstrumentForPendingDrop();
    void finishPendingDrop(bool drop, const std::optional<InstrumentTemplate>& instrument = std::nullopt);

    std::vector<int> pitchesBeingDragged() const;

    DragDropEvent m_lastDragMoveEvent;

    //! NOTE The drop that waits for the user's answer
    struct PendingDrop {
        std::weak_ptr<INotationInteraction> interaction; // the notation may be closed while the user is asked
        muse::PointF pos;
        KeyboardModifiers modifiers;
    };
    std::optional<PendingDrop> m_pendingDrop;

    std::weak_ptr<INotationInteraction> m_subscribedInteraction;

    const mu::engraving::EngravingItem* m_prevSelectedElement = nullptr;
    std::vector<const mu::engraving::EngravingItem*> m_notesBeingDragged;

    bool m_hitElementWasAlreadySingleSelected = false;
    bool m_shouldSelectOnLeftClickRelease = false;
    bool m_shouldStartEditOnLeftClickRelease = false;
    bool m_ignoreNextMouseContextMenuEvent = false;
};
}
