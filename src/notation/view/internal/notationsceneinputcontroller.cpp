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

#include "notationsceneinputcontroller.h"

#include <set>

#ifndef NO_QT_SUPPORT
#include <QKeySequence>
#endif

#include "global/defer.h"
#include "global/types/ret.h"

#include "engraving/dom/drumset.h"
#include "engraving/dom/fret.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/parenthesis.h"
#include "engraving/dom/shadownote.h"
#include "engraving/dom/staff.h"

#include "notation/inotation.h"
#include "notation/inotationautomation.h"
#include "notation/imasternotation.h"
#include "notation/inotationelements.h" // IWYU pragma: keep
#include "notation/inotationnoteinput.h"
#include "notation/inotationpainting.h" // IWYU pragma: keep
#include "notation/inotationselection.h"
#include "notation/inotationstyle.h"
#include "notation/view/inotationviewstate.h" // IWYU pragma: keep
#include "notation/view/elementpopuptypes.h"
#include "notation/view/inotationscenecontroller.h"

#include "notation/view/internal/notationviewcontroller.h"

#include "notation/notationcommands.h"

#include "log.h"

using namespace muse;
using namespace muse::rcommand;
using namespace mu::notation;
using namespace mu::engraving;

static bool seekAllowed(const mu::engraving::EngravingItem* element)
{
    if (!element) {
        return false;
    }

    static const ElementTypeSet ALLOWED_TYPES {
        ElementType::NOTE,
        ElementType::REST,
        ElementType::MMREST,
        ElementType::MEASURE,
        ElementType::BAR_LINE
    };

    return muse::contains(ALLOWED_TYPES, element->type());
}

static auto relevantModifiers(const PointerEvent& event)
{
    return event.modifiers
           & (mu::notation::ShiftModifier | mu::notation::ControlModifier | mu::notation::AltModifier | mu::notation::MetaModifier);
}

static bool isAltOnlyLeftClick(const PointerEvent* event)
{
    return event && event->button == mu::notation::LeftButton && relevantModifiers(*event) == mu::notation::AltModifier;
}

static bool isCtrlAltLeftClick(const PointerEvent* event)
{
    return event && event->button == mu::notation::LeftButton
           && relevantModifiers(*event) == (mu::notation::ControlModifier | mu::notation::AltModifier);
}

static bool canIsolateParenthesis(const EngravingItem* item)
{
    if (!item || !item->isParenthesis()) {
        return false;
    }

    const Parenthesis* paren = toParenthesis(item);
    return paren->syncPair() && paren->matchingParenthesis() != nullptr;
}

NotationSceneInputController::NotationSceneInputController(INotationScene* scene,
                                                           std::shared_ptr<INotationViewInputController> viewInputController,
                                                           const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx), m_view(scene->view()), m_scene(scene), m_sceneController(scene->sceneController()),
    m_viewInputController(viewInputController)
{
    IF_ASSERT_FAILED(m_viewInputController) {
        return;
    }
}

NotationSceneInputController::~NotationSceneInputController()
{
}

void NotationSceneInputController::init()
{
    if (!m_readonly) {
        onNotationChanged();
        m_view->notationChanged().onNotify(this, [this]() {
            onNotationChanged();
        });
    }
}

void NotationSceneInputController::onNotationChanged()
{
    // The callbacks of the previous notation must not react to its changes anymore
    if (INotationInteractionPtr prevInteraction = m_subscribedInteraction.lock()) {
        // The action of the pointer is finished on the notation where it is started
        if (m_pressedButtons != notation::NoButton || m_mouseDownInfo.dragAction != MouseDownInfo::Nothing
            || prevInteraction->isDragStarted()) {
            endPointerAction(prevInteraction);
        }

        prevInteraction->selectionChanged().disconnect(this);
        prevInteraction->textEditingStarted().disconnect(this);
        prevInteraction->textEditingChanged().disconnect(this);
        prevInteraction->textEditingEnded().disconnect(this);
    }
    m_subscribedInteraction.reset();

    INotationPtr currNotation = currentNotation();
    if (!currNotation) {
        return;
    }

    m_subscribedInteraction = currNotation->interaction();

    currNotation->interaction()->selectionChanged().onNotify(this, [this]() {
        const INotationPtr notation = currentNotation();
        if (!notation) {
            return;
        }

        const EngravingItem* selectedItem = notation->interaction()->selection()->element();
        ElementType type = selectedItem ? selectedItem->type() : ElementType::INVALID;

        bool noChanges = selectedItem && m_prevSelectedElement == selectedItem;
        m_prevSelectedElement = selectedItem;

        if (noChanges) {
            return;
        }

        m_scene->hideContextMenu();
        m_scene->hideElementPopup();

        if (!(m_pressedButtons & notation::RightButton)
            && hasElementEditPopup(selectedItem)) {
            m_scene->showElementPopup(type);
        }
    }, Asyncable::Mode::SetReplace /* FIXME */);

    currNotation->interaction()->textEditingStarted().onNotify(this, [this] {
        const INotationPtr notation = currentNotation();
        if (!notation) {
            return;
        }

        m_scene->hideContextMenu();

        const TextBase* item = notation->interaction()->editedText();
        if (hasTextStylePopup(item) && item->selected()) {
            static const std::set<ElementType> TYPES_NEEDING_STAFF {
                ElementType::LYRICS,
                ElementType::FINGERING,
                ElementType::STICKING,
                ElementType::HARMONY,
                ElementType::FIGURED_BASS
            };
            const bool needToSeeStaffWhileEnteringText = muse::contains(TYPES_NEEDING_STAFF, item->type());
            if (!needToSeeStaffWhileEnteringText || !item->empty()) {
                m_scene->showElementPopup(item->type());
                return;
            }
        }

        if (item->isDynamic()) {
            m_scene->showElementPopup(item->type());
            return;
        }

        m_scene->hideElementPopup();
    }, Asyncable::Mode::SetReplace /* FIXME */);

    currNotation->interaction()->textEditingChanged().onNotify(this, [this] {
        const INotationPtr notation = currentNotation();
        if (!notation) {
            return;
        }

        if (!notation->interaction()->isTextEditingStarted()) {
            return;
        }

        const TextBase* item = notation->interaction()->editedText();
        if (hasTextStylePopup(item) && item->cursor()->hasSelection() && item->selected()) {
            m_scene->showElementPopup(item->type());
        }
    }, Asyncable::Mode::SetReplace /* FIXME */);

    currNotation->interaction()->textEditingEnded().onReceive(this, [this](const TextBase*) {
        m_scene->hideElementPopup(ElementPopupType::Text);
    }, Asyncable::Mode::SetReplace /* FIXME */);
}

bool NotationSceneInputController::readonly() const
{
    return m_readonly;
}

void NotationSceneInputController::setReadonly(bool readonly)
{
    m_readonly = readonly;
}

INotationPtr NotationSceneInputController::currentNotation() const
{
    return m_view->notation();
}

IMasterNotationPtr NotationSceneInputController::masterNotation() const
{
    return currentNotation() ? currentNotation()->masterNotation() : nullptr;
}

INotationInteractionPtr NotationSceneInputController::viewInteraction() const
{
    const INotationPtr notation = m_view->notation();
    return notation ? notation->interaction() : nullptr;
}

bool NotationSceneInputController::isNoteInputMode() const
{
    const INotationInteractionPtr interaction = viewInteraction();
    const INotationNoteInputPtr noteInput = interaction ? interaction->noteInput() : nullptr;
    return noteInput ? noteInput->isNoteInputMode() : false;
}

bool NotationSceneInputController::isAutomationMode() const
{
    const INotationAutomationPtr automation = masterNotation() ? masterNotation()->automation() : nullptr;
    return automation && automation->isAutomationModeEnabled();
}

const INotationInteraction::HitElementContext& NotationSceneInputController::hitElementContext() const
{
    return viewInteraction()->hitElementContext();
}

void NotationSceneInputController::wheelEvent(const WheelEvent& event)
{
    IF_ASSERT_FAILED(m_viewInputController) {
        return;
    }

    m_viewInputController->wheelEvent(event);
}

void NotationSceneInputController::pointerEvent(const PointerEvent& event)
{
    switch (event.type) {
    case PointerEvent::Type::Press:
        mousePressEvent(event);
        break;
    case PointerEvent::Type::Move:
        mouseMoveEvent(event);
        break;
    case PointerEvent::Type::Release:
        mouseReleaseEvent(event);
        break;
    case PointerEvent::Type::DoubleClick:
        mouseDoubleClickEvent(event);
        break;
    case PointerEvent::Type::Cancel:
        cancelPointerAction();
        break;
    }
}

void NotationSceneInputController::cancelPointerAction()
{
    endPointerAction(viewInteraction());
}

void NotationSceneInputController::endPointerAction(const INotationInteractionPtr& interaction)
{
    if (interaction && m_mouseDownInfo.dragAction == MouseDownInfo::PasteRangeOnRelease) {
        interaction->endDrop();
    }

    if (interaction && interaction->isDragStarted()) {
        interaction->endDrag();
    }

    if (m_scene->isOutgoingDragStarted()) {
        m_scene->endOutgoingDrag();
    }

    m_mouseDownInfo.dragAction = MouseDownInfo::Nothing;
    m_notesBeingDragged.clear();
    if (m_viewInputController) {
        m_viewInputController->endCanvasDrag();
    }
    m_pressedButtons = notation::NoButton;
    m_shouldSelectOnLeftClickRelease = false;
    m_shouldStartEditOnLeftClickRelease = false;

    m_scene->setViewCursor(ViewCursor::Default);
}

void NotationSceneInputController::pinchEvent(PinchEvent& event)
{
    IF_ASSERT_FAILED(m_viewInputController) {
        return;
    }

    m_viewInputController->pinchEvent(event);
}

void NotationSceneInputController::contextMenuEvent(ContextMenuEvent& event)
{
    event.accept();

    // The context menu of the right click in the note input is not shown (the click removes the note)
    if (event.reason == ContextMenuEvent::Reason::Mouse && m_ignoreNextMouseContextMenuEvent) {
        return;
    }

    auto viewController = m_sceneController->viewController();
    IF_ASSERT_FAILED(viewController) {
        return;
    }

    const std::optional<PointF> viewPos = event.position ? event.position : viewController->selectionElementViewPos();

    if (event.reason == ContextMenuEvent::Reason::Mouse && event.position && isAutomationMode()
        && m_scene->selectAutomationPointAt(*event.position)) {
        m_scene->showAutomationPointContextMenu(*event.position);
        return;
    }

    m_scene->showElementContextMenu(viewController->selectionType(), viewPos);
}

void NotationSceneInputController::keyEvent(KeyEvent& event)
{
    if (event.type == KeyEvent::Type::Release) {
        keyReleaseEvent(event);
    } else {
        keyPressEvent(event);
    }
}

void NotationSceneInputController::mousePressEvent(const PointerEvent& event)
{
    m_pressedButtons = event.buttons;
    PointF logicPos = m_view->toLogical(event.position);
    const notation::MouseButton button = event.button;

    m_mouseDownInfo = {
        /*.dragAction =*/ MouseDownInfo::Other,
        /*.physicalBeginPoint =*/ event.position,
        /*.logicalBeginPoint =*/ logicPos
    };

    m_shouldStartEditOnLeftClickRelease = false;
    m_ignoreNextMouseContextMenuEvent = false;

    // When using MiddleButton, just start moving the canvas
    if (button == notation::MiddleButton) {
        return;
    }

    EngravingItem* hitElement = nullptr;
    staff_idx_t hitStaffIndex = muse::nidx;

    if (!m_readonly) {
        INotationInteraction::HitElementContext context;
        context.element = viewInteraction()->hitElement(logicPos, hitWidth());
        context.staff = viewInteraction()->hitStaff(logicPos);
        viewInteraction()->setHitElementContext(context);

        hitElement = context.element;
        hitStaffIndex = context.staff ? context.staff->idx() : muse::nidx;
    }

    if (isAutomationMode()) {
        // dynamics and hairpins remain editable in automation mode...
        if (!hitElement || !(hitElement->isDynamic() || hitElement->isHairpinSegment())) {
            return;
        }
    }

    // note enter mode
    if (isNoteInputMode()) {
        handleClickInNoteInputMode(event);
        return;
    }

    // triple click
    if (isTripleClickPending()) {
        if (viewInteraction()->isTextEditingStarted()) {
            viewInteraction()->selectText(mu::engraving::SelectTextType::All);
            return;
        }
    }

    if (viewPlayback()->isPlaying()) {
        viewPlayback()->seekElement(hitElement);
        return;
    }

    ClickContext ctx;
    ctx.logicClickPos = logicPos;
    ctx.hitElement = hitElement;
    ctx.hitStaff = hitStaffIndex;
    ctx.isHitGrip = viewInteraction()->isHitGrip(logicPos);
    ctx.event = &event;

    // Grip
    bool consumed = mousePress_considerGrip(ctx);
    if (consumed) {
        return;
    }

    // End editing
    if (!ctx.hitElement) {
        viewInteraction()->endEditElement();
    }

    // Drag outgoing: element
    consumed = mousePress_considerDragOutgoingElement(ctx);
    if (consumed) {
        return;
    }

    // Drag outgoing: range
    consumed = mousePress_considerDragOutgoingRange(ctx);
    if (consumed) {
        return;
    }

    // Alt+click to paste range
    consumed = mousePress_considerStartPasteRangeOnRelease(ctx);
    if (consumed) {
        return;
    }

    // Select
    mousePress_considerSelect(ctx);

    // Seek
    mousePress_seekSelection(ctx);

    // Misc
    if (button == notation::LeftButton) {
        handleLeftClick(ctx);
    } else if (button == notation::RightButton) {
        handleRightClick();
    }
}

void NotationSceneInputController::handleClickInNoteInputMode(const PointerEvent& event)
{
    const PointF logicPos = m_view->toLogical(event.position);

    if (event.button == notation::RightButton) {
        m_ignoreNextMouseContextMenuEvent = true;
        commandDispatcher()->dispatch(ScreenRemoveNoteCommand { logicPos.x(), logicPos.y() });
    } else {
        const notation::KeyboardModifiers keyState = event.modifiers;
        const bool replace = keyState & notation::ShiftModifier;
        const bool insert = keyState & notation::ControlModifier;

        commandDispatcher()->dispatch(ScreenPutNoteCommand {
            logicPos.x(),
            logicPos.y(),
            replace,
            insert
        });
    }
}

bool NotationSceneInputController::mousePress_considerGrip(const ClickContext& ctx)
{
    if (ctx.isHitGrip && ctx.event->button == notation::LeftButton) {
        if (const INotationSelectionPtr selection = viewInteraction()->selection()) {
            EngravingItem* selectedEl = selection->element();
            if (isAltOnlyLeftClick(ctx.event) && canIsolateParenthesis(selectedEl)) {
                selection->setParenthesisIsolated(toParenthesis(selectedEl), true);
            } else if (isCtrlAltLeftClick(ctx.event) && canIsolateParenthesis(selectedEl)) {
                const Parenthesis* paren = toParenthesis(selectedEl);
                if (selection->isParenthesisIsolated(paren)) {
                    // Let mousePress_considerSelect deselect the already-isolated parenthesis
                    viewInteraction()->endEditGrip();
                    return false;
                }
                selection->setParenthesisIsolated(paren, true);
            }
        }
        viewInteraction()->startEditGrip(ctx.logicClickPos);
        return true;
    } else if (viewInteraction()->isGripEditStarted()) {
        viewInteraction()->endEditGrip();
    }

    return false;
}

bool NotationSceneInputController::mousePress_considerDragOutgoingElement(const ClickContext& ctx)
{
    if (ctx.event->button != notation::LeftButton
        || ctx.event->modifiers != (notation::ShiftModifier | notation::ControlModifier)) {
        return false;
    }

    if (!ctx.hitElement || !viewInteraction()->isOutgoingDragElementAllowed(ctx.hitElement)) {
        return false;
    }

    viewInteraction()->select({ ctx.hitElement }, SelectType::SINGLE, ctx.hitStaff);
    viewPlayback()->seekElement(ctx.hitElement);
    m_mouseDownInfo.dragAction = MouseDownInfo::DragOutgoingElement;

    return true;
}

bool NotationSceneInputController::mousePress_considerStartPasteRangeOnRelease(const ClickContext& ctx)
{
    // Check if this is a left click with Alt modifier
    if (ctx.event->button != notation::LeftButton || !(ctx.event->modifiers & notation::AltModifier)) {
        return false;
    }

    // Check if we have a range selection that can be copied
    const INotationSelectionPtr selection = viewInteraction()->selection();
    if (!selection->isRange() || !selection->canCopy()) {
        return false;
    }

    const INotationSelectionRangePtr range = selection->range();
    const Fraction sourceTick = range->startTick();
    const Fraction tickLength = range->endTick() - range->startTick();
    const engraving::staff_idx_t sourceStaffIdx = range->startStaffIndex();
    const size_t numStaves = range->endStaffIndex() - range->startStaffIndex();

    const bool started = viewInteraction()->startDropRange(sourceTick, tickLength, sourceStaffIdx, numStaves,
                                                           /*preserveMeasureAlignment=*/ true);
    if (!started) {
        return false;
    }

    m_mouseDownInfo.dragAction = MouseDownInfo::PasteRangeOnRelease;

    const bool canDrop = viewInteraction()->updateDropRange(ctx.logicClickPos);
    m_scene->setViewCursor(canDrop ? ViewCursor::DragCopy : ViewCursor::Forbidden);

    return true;
}

void NotationSceneInputController::mousePress_considerSelect(const ClickContext& ctx)
{
    if (!ctx.hitElement) {
        return;
    }

    const INotationSelectionPtr selection = viewInteraction()->selection();
    m_hitElementWasAlreadySingleSelected = ctx.hitElement == selection->element();

    if (isAltOnlyLeftClick(ctx.event) && canIsolateParenthesis(ctx.hitElement)) {
        viewInteraction()->select({ ctx.hitElement }, SelectType::SINGLE, ctx.hitStaff, ctx.event->modifiers);
        selection->setParenthesisIsolated(toParenthesis(ctx.hitElement), true);
        return;
    }

    const bool ctrlAltClick = isCtrlAltLeftClick(ctx.event);
    if (ctrlAltClick && !selection->isRange() && ctx.hitElement->selected() && canIsolateParenthesis(ctx.hitElement)) {
        const Parenthesis* paren = toParenthesis(ctx.hitElement);
        const Parenthesis* partner = paren->matchingParenthesis();
        if (!selection->isParenthesisIsolated(paren) && partner && !partner->selected()) {
            selection->setParenthesisIsolated(paren, true);
            return;
        }
    }

    if (ctx.event->button == notation::LeftButton) {
        if (ctx.event->modifiers & notation::ControlModifier) {
            const std::vector<EngravingItem*> overlappingHitElements = viewInteraction()->hitElements(ctx.logicClickPos, hitWidth());
            if (overlappingHitElements.size() > 1) {
                std::vector<const EngravingItem*> previouslySelected;
                if (ctrlAltClick) {
                    for (const EngravingItem* el : overlappingHitElements) {
                        if (el && el->selected()) {
                            previouslySelected.push_back(el);
                        }
                    }
                }
                cycleOverlappingHitElements(overlappingHitElements, ctx.hitStaff, ctx.event->modifiers);
                if (ctrlAltClick) {
                    for (const EngravingItem* el : overlappingHitElements) {
                        if (el && el->selected() && !muse::contains(previouslySelected, el) && canIsolateParenthesis(el)) {
                            selection->setParenthesisIsolated(toParenthesis(el), true);
                            break;
                        }
                    }
                }
                return;
            }
        }
    } else if (ctx.event->button == notation::RightButton) {
        if (ctx.hitElement->selected()) {
            return;
        }
    }

    SelectType selectType = SelectType::SINGLE;
    if (ctx.event->modifiers & notation::ShiftModifier) {
        selectType = SelectType::RANGE;
    } else if (ctx.event->modifiers & notation::ControlModifier) {
        selectType = SelectType::ADD;
    } else {
        if (selection->isRange()
            && (selection->range()->containsItem(ctx.hitElement, ctx.hitStaff)
                || selection->range()->containsPoint(ctx.logicClickPos))) {
            m_shouldSelectOnLeftClickRelease = true;
            return;
        } else if (ctx.hitElement->selected()) {
            if (selection->elements().size() > 1) {
                m_shouldSelectOnLeftClickRelease = true;
            }
            return;
        }
    }

    const bool wasSelected = ctx.hitElement->selected();
    viewInteraction()->select({ ctx.hitElement }, selectType, ctx.hitStaff, ctx.event->modifiers);

    if (ctrlAltClick && !wasSelected && ctx.hitElement->selected() && canIsolateParenthesis(ctx.hitElement)) {
        selection->setParenthesisIsolated(toParenthesis(ctx.hitElement), true);
    }
}

void NotationSceneInputController::mousePress_seekSelection(const ClickContext& ctx)
{
    const INotationSelectionPtr selection = viewInteraction()->selection();
    const std::vector<EngravingItem*>& elements = selection->elements();
    if (elements.empty()) {
        return;
    }

    if (!selection->isRange()) {
        viewPlayback()->seekElement(elements.back());
        return;
    }

    EngravingItem* elementToSeek = ctx.hitElement;

    for (EngravingItem* element: elements) {
        if (!element || element == elementToSeek) {
            continue;
        }

        if (!seekAllowed(element)) {
            continue;
        }

        if (elementToSeek && elementToSeek->tick() <= element->tick()) {
            continue;
        }

        elementToSeek = element;
    }

    viewPlayback()->seekElement(elementToSeek);
}

void NotationSceneInputController::cycleOverlappingHitElements(const std::vector<EngravingItem*>& hitElements,
                                                               staff_idx_t hitStaffIndex, notation::KeyboardModifiers modifiers)
{
    const size_t numHitElements = hitElements.size();
    size_t currTop = numHitElements - 1;
    EngravingItem* e = hitElements[currTop];
    std::set<EngravingItem*> selectedAtPosition;
    bool found = false;

    // e is the topmost element in stacking order,
    // but we want to replace it with "first non-measure element after a selected element"
    // (if such an element exists)
    for (size_t i = 0; i <= numHitElements; ++i) {
        if (found) {
            e = hitElements[currTop];
            if (!e->isMeasure()) {
                break;
            }
        } else if (hitElements[currTop]->selected()) {
            found = true;
            selectedAtPosition.emplace(hitElements[currTop]);
            e = nullptr;
        }
        currTop = (currTop + 1) % numHitElements;
    }

    if (e && !e->selected()) {
        for (EngravingItem* selectedElem : selectedAtPosition) {
            selectedElem->score()->deselect(selectedElem);
        }
        viewInteraction()->select({ e }, SelectType::ADD, hitStaffIndex, modifiers);
    }
}

bool NotationSceneInputController::mousePress_considerDragOutgoingRange(const ClickContext& ctx)
{
    if (ctx.event->button != notation::LeftButton) {
        return false;
    }

    if (!ctx.hitElement || ctx.hitElement->isMeasure()) {
        const INotationSelectionPtr selection = viewInteraction()->selection();

        if (selection->isRange() && selection->range()->containsPoint(ctx.logicClickPos)) {
            m_mouseDownInfo.dragAction = MouseDownInfo::DragOutgoingRange;
            return true;
        }
    }

    return false;
}

void NotationSceneInputController::handleLeftClick(const ClickContext& ctx)
{
    if (!ctx.hitElement || !ctx.hitElement->selected()) {
        return;
    }

    // If it is the only selected element, start editing if needed
    if (ctx.hitElement == viewInteraction()->selection()->element()
        && ctx.hitElement->needStartEditingAfterSelecting()) {
        viewInteraction()->startEditElement(ctx.hitElement);
    }

    if (ctx.hitElement->isPlayable()) {
        viewPlayback()->playElements({ ctx.hitElement });
    }

    if (viewInteraction()->isTextSelected()) {
        updateTextCursorPosition();
    }
}

void NotationSceneInputController::handleRightClick()
{
    m_mouseDownInfo.dragAction = MouseDownInfo::Nothing;

    // The context menu is shown by contextMenuEvent
}

bool NotationSceneInputController::startTextEditingAllowed() const
{
    INotationInteractionPtr interaction = viewInteraction();
    return interaction->isTextSelected() && !interaction->isTextEditingStarted();
}

void NotationSceneInputController::updateTextCursorPosition()
{
    if (viewInteraction()->isTextEditingStarted()) {
        viewInteraction()->changeTextCursorPosition(m_mouseDownInfo.logicalBeginPoint);

        // Show text style popup
        const TextBase* item = viewInteraction()->editedText();
        if (hasTextStylePopup(item)
            && (!item->isLyrics() || !item->empty()) && item->selected()) {
            m_scene->showElementPopup(item->type());
        }
    }
}

bool NotationSceneInputController::tryPercussionShortcut(const KeyEvent& event)
{
    INotationNoteInputPtr noteInput = viewInteraction()->noteInput();
    const mu::engraving::Drumset* drumset = noteInput ? noteInput->state().drumset() : nullptr;
    if (!drumset) {
        return false;
    }

#ifndef NO_QT_SUPPORT
    const QKeyCombination noModifiers(Qt::Key(event.key));
    const int pitchToWrite = drumset->pitchForShortcut(QKeySequence(noModifiers).toString());
#else
    //! TODO The percussion shortcuts don't work without Qt yet
    const int pitchToWrite = -1;
#endif
    if (pitchToWrite < 0) {
        return false;
    }

    const notation::KeyboardModifiers mods = event.modifiers;
    NoteAddingMode addingMode = NoteAddingMode::NextChord;

    if (mods & notation::ShiftModifier
        && (mods & notation::ControlModifier || mods & notation::MetaModifier)) {
        addingMode = NoteAddingMode::InsertChord;
    } else if (mods & notation::ShiftModifier) {
        addingMode = NoteAddingMode::CurrentChord;
    } else if (mods & ~notation::NoModifier) {
        // Not a supported modifier combination...
        return false;
    }

    commandDispatcher()->dispatch(AddDrumNoteCommand { pitchToWrite, addingMode });

    return true;
}

void NotationSceneInputController::mouseMoveEvent(const PointerEvent& event)
{
    m_pressedButtons = event.buttons;
    if (m_mouseDownInfo.dragAction == MouseDownInfo::Nothing) {
        return;
    }

    const PointF physicalDragDelta = event.position - m_mouseDownInfo.physicalBeginPoint;

    const bool isDragStarted = (m_viewInputController && m_viewInputController->isCanvasDragged())
                               || viewInteraction()->isDragStarted()
                               || m_scene->isOutgoingDragStarted();
    if (!isDragStarted) {
        // only start drag operations after a minimum of movement:
        const bool canStartDrag = physicalDragDelta.manhattanLength() > 4;
        if (!canStartDrag) {
            return;
        }
    }

    switch (m_mouseDownInfo.dragAction) {
    case MouseDownInfo::DragOutgoingElement: {
        if (!isDragStarted) {
            const EngravingItem* element = viewInteraction()->hitElementContext().element;
            const PointF hotSpot = m_mouseDownInfo.logicalBeginPoint - element->canvasBoundingRect().topLeft();

            if (const std::optional<OutgoingDrag> drag = viewInteraction()->outgoingDragElement(element)) {
                m_scene->startOutgoingDrag(*drag, hotSpot);
            }
        }
        return;
    }
    case MouseDownInfo::DragOutgoingRange: {
        if (!isDragStarted) {
            if (const std::optional<OutgoingDrag> drag = viewInteraction()->outgoingDragRange()) {
                m_scene->startOutgoingDrag(*drag, PointF());
            }
        }
        return;
    }
    case MouseDownInfo::PasteRangeOnRelease: {
        const PointF logicPos = m_view->toLogical(event.position);

        std::optional<bool> preserveMeasureAlignment;
        if (physicalDragDelta.manhattanLength() > 4) {
            preserveMeasureAlignment = false;
        }

        const bool canDrop = viewInteraction()->updateDropRange(logicPos, preserveMeasureAlignment);
        m_scene->setViewCursor(canDrop ? ViewCursor::DragCopy : ViewCursor::Forbidden);
        return;
    }
    case MouseDownInfo::Nothing:
        return;
    case MouseDownInfo::Other:
        break;
    }

    const notation::KeyboardModifiers keyState = event.modifiers;

    m_scene->hideContextMenu();
    if (!viewInteraction()->isTextEditingStarted()) {
        m_scene->hideElementPopup();
    }

    const PointF logicPos = m_view->toLogical(event.position);

    const bool isNoteEnterMode = isNoteInputMode();
    const bool isMiddleButton  = (event.buttons & notation::MiddleButton);
    const bool isDragObjectsAllowed = !(readonly() || isNoteEnterMode || viewPlayback()->isPlaying() || isMiddleButton);
    if (isDragObjectsAllowed) {
        const EngravingItem* hitElement = hitElementContext().element;

        // drag element
        if ((hitElement && (hitElement->isMovable() || viewInteraction()->isEditingElement()))
            || viewInteraction()->isGripEditStarted()) {
            if (hitElement && !viewInteraction()->isDragStarted()) {
                startDragElements(hitElement->type(), hitElement->offset(), keyState);
            }

            if (viewInteraction()->isGripEditStarted() && !viewInteraction()->isDragStarted()) {
                const EngravingItem* selectedElement = viewInteraction()->selection()->element();
                ElementType type = selectedElement ? selectedElement->type() : ElementType::INVALID;
                startDragElements(type, selectedElement->offset(), keyState);
            }

            DragMode mode = DragMode::BothXY;
            if (keyState & notation::ShiftModifier) {
                mode = DragMode::OnlyY;
            } else if (keyState & notation::ControlModifier) {
                mode = DragMode::OnlyX;
            }

            const std::vector<int> oldPitches = pitchesBeingDragged();
            viewInteraction()->drag(m_mouseDownInfo.logicalBeginPoint, logicPos, mode, keyState);

            if (!oldPitches.empty() && oldPitches != pitchesBeingDragged()) {
                viewPlayback()->playElements(m_notesBeingDragged);
            }

            return;
        } else if (hitElement == nullptr && (keyState & notation::ShiftModifier)) {
            if (!viewInteraction()->isDragStarted()) {
                viewInteraction()->startDrag(std::vector<EngravingItem*>(), PointF(), [](const EngravingItem*) { return false; }, keyState);
            }
            viewInteraction()->drag(m_mouseDownInfo.logicalBeginPoint, logicPos, DragMode::BothXY, keyState);

            return;
        }
    }

    // move canvas
    if (!isNoteEnterMode || isMiddleButton) {
        IF_ASSERT_FAILED(m_viewInputController) {
            return;
        }
        m_viewInputController->dragCanvas(m_mouseDownInfo.logicalBeginPoint, event.position);
    }
}

void NotationSceneInputController::startDragElements(ElementType elementsType, const PointF& elementsOffset,
                                                     notation::KeyboardModifiers modifiers)
{
    if (elementsType == ElementType::INVALID) {
        return;
    }

    const std::vector<EngravingItem*>& elements = viewInteraction()->selection()->elements();
    if (elements.empty()) {
        return;
    }

    bool isFilterType = viewInteraction()->selection()->isRange();
    auto isDraggable = [isFilterType, elementsType](const EngravingItem* element) {
        return element && element->selected() && (!isFilterType || elementsType == element->type());
    };

    viewInteraction()->startDrag(elements, elementsOffset, isDraggable, modifiers);

    if (!viewInteraction()->isDragStarted()) {
        return;
    }

    for (const EngravingItem* item : elements) {
        if (item->isNote()) {
            m_notesBeingDragged.push_back(item);
        }
    }
}

void NotationSceneInputController::mouseReleaseEvent(const PointerEvent& event)
{
    m_pressedButtons = event.buttons;
    if (m_mouseDownInfo.dragAction == MouseDownInfo::Nothing) {
        return;
    }

    INotationInteractionPtr interaction = viewInteraction();
    INotationNoteInputPtr noteInput = interaction->noteInput();
    const EngravingItem* hitElement = hitElementContext().element;

    DEFER {
        m_mouseDownInfo.dragAction = MouseDownInfo::Nothing;
        m_scene->setViewCursor(ViewCursor::Default);
    };

    if (m_mouseDownInfo.dragAction == MouseDownInfo::PasteRangeOnRelease) {
        INotationSelectionPtr selection = interaction->selection();
        if (!selection->isRange() || !selection->canCopy()) {
            viewInteraction()->endDrop();
            return;
        }
        muse::ByteArray rangeData = selection->mimeData();
        if (rangeData.empty()) {
            viewInteraction()->endDrop();
            return;
        }
        PointF logicPos = m_view->toLogical(event.position);
        viewInteraction()->dropRange(rangeData, logicPos, false);
        return;
    }

    const bool canvasDragged = m_viewInputController && m_viewInputController->isCanvasDragged();
    const auto mods = relevantModifiers(event);
    if (mods != notation::ControlModifier && mods != notation::ShiftModifier
        && mods != (notation::ControlModifier | notation::AltModifier)) {
        if (!hitElement && !canvasDragged && !interaction->isGripEditStarted()
            && !interaction->isDragStarted() && !noteInput->isNoteInputMode()) {
            interaction->clearSelection();
        }
    }

    if (event.button == notation::LeftButton && event.modifiers == notation::NoModifier) {
        handleLeftClickRelease(event.position);
    }

    if (m_viewInputController) {
        m_viewInputController->endCanvasDrag();
    }

    if (interaction->isDragStarted()) {
        bool isDraggingHairpinSegmentStartEndGrip
            = interaction->isGripEditStarted()
              && interaction->selection()->element()
              && interaction->selection()->element()->isHairpinSegment()
              && interaction->isStartEndGripSelected();

        interaction->endDrag();

        // When dragging start or end of hairpin to a note or rest, open dynamic popup
        // Check for note or rest happens in Score::addText which is called through addTextToItem in toggleDynamicPopup
        if (isDraggingHairpinSegmentStartEndGrip) {
            interaction->toggleDynamicPopup();
        }
    }

    if (m_scene->isOutgoingDragStarted()) {
        m_scene->endOutgoingDrag();
    }

    m_notesBeingDragged.clear();
}

void NotationSceneInputController::handleLeftClickRelease(const PointF& releasePoint)
{
    if (isNoteInputMode() || viewPlayback()->isPlaying()) {
        return;
    }

    if (m_shouldStartEditOnLeftClickRelease) {
        commandDispatcher()->dispatch(ScreenEditElementCommand::id, muse::rcommand::toInputParams(ScreenEditElementCommand {
            static_cast<float>(m_mouseDownInfo.logicalBeginPoint.x()),
            static_cast<float>(m_mouseDownInfo.logicalBeginPoint.y()),
        }));
        m_shouldStartEditOnLeftClickRelease = false;
        return;
    }

    const INotationInteraction::HitElementContext& ctx = hitElementContext();
    if (!ctx.element) {
        return;
    }

    if (releasePoint != m_mouseDownInfo.physicalBeginPoint) {
        return;
    }

    if (m_shouldSelectOnLeftClickRelease) {
        m_shouldSelectOnLeftClickRelease = false;
        engraving::staff_idx_t staffIndex = ctx.staff ? ctx.staff->idx() : muse::nidx;

        INotationInteractionPtr interaction = viewInteraction();
        interaction->select({ ctx.element }, SelectType::SINGLE, staffIndex);

        if (ctx.element->needStartEditingAfterSelecting()) {
            viewInteraction()->startEditElement(ctx.element);
            return;
        }
    }

    if (!m_hitElementWasAlreadySingleSelected) {
        return;
    }

    // Same element clicked again while it was already selected.
    // Either toggle popup or start text editing.

    if (viewInteraction()->textEditingAllowed(ctx.element)) {
        if (!viewInteraction()->isTextEditingStarted()) {
            viewInteraction()->startEditText(ctx.element, m_mouseDownInfo.logicalBeginPoint);
        }
    } else {
        m_sceneController->togglePopupForItemIfSupports(ctx.element);
    }
}

void NotationSceneInputController::mouseDoubleClickEvent(const PointerEvent& event)
{
    if (isNoteInputMode()) {
        return;
    }

    m_lastDoubleClickTime = std::chrono::steady_clock::now();

    if (viewInteraction()->isTextEditingStarted()) {
        viewInteraction()->selectText(mu::engraving::SelectTextType::Word);
        return;
    }

    EngravingItem* hitElement = hitElementContext().element;
    if (!hitElement) {
        return;
    }

    if (viewInteraction()->textEditingAllowed(hitElement) && !viewPlayback()->isPlaying()) {
        viewInteraction()->startEditText(hitElement, m_mouseDownInfo.logicalBeginPoint);
        return;
    }

    const notation::KeyboardModifiers modifiers = event.modifiers;

    std::optional<SelectType> selectType;
    switch (modifiers) {
    case notation::NoModifier: {
        selectType = SelectType::REPLACE;
        break;
    }
    case notation::ControlModifier: {
        selectType = SelectType::ADD;
        break;
    }
    default: {
        selectType = std::nullopt;
        break;
    }
    }

    switch (hitElement->type()) {
    case ElementType::INSTRUMENT_NAME: {
        if (modifiers != notation::NoModifier) {
            break;     // Doesn't support modifiers...
        }
        m_shouldStartEditOnLeftClickRelease = true;
        break;
    }
    case ElementType::MEASURE: {
        if (modifiers != notation::NoModifier) {
            break;     // Doesn't support modifiers...
        }
        commandDispatcher()->dispatch(ToggleNoteInputDefaultCommand {});
        break;
    }
    case ElementType::NOTE: {
        if (!selectType.has_value()) {
            break;     // Unsupported modifier(s)...
        }
        const Chord* chord = toNote(hitElement)->chord();
        IF_ASSERT_FAILED(chord) {
            break;
        }
        const std::vector<Note*>& notes = chord->notes();
        if (selectType.value() == SelectType::ADD && std::all_of(notes.begin(), notes.end(), [](Note* n){ return n->selected(); })) {
            for (Note* n : notes) {
                n->score()->deselect(n);
            }
        } else {
            viewInteraction()->select({ notes.begin(), notes.end() }, selectType.value(), 0, modifiers);
        }
        break;
    }
    case ElementType::FRET_DIAGRAM: {
        if (!selectType.has_value()) {
            return;     // Unsupported modifier(s)...
        }
        if (Harmony* harmony = toFretDiagram(hitElement)->harmony()) {
            viewInteraction()->select({ hitElement, harmony }, selectType.value(), 0, modifiers);
        }
        break;
    }
    default: break;
    }
}

void NotationSceneInputController::hoverMoveEvent(const HoverEvent& event)
{
    if (!isNoteInputMode()) {
        return;
    }

    // Hover events are also sent on redraw, when the mouse hasn't moved
    const bool moved = !m_lastHoverPos.isNull() && m_lastHoverPos != event.position;
    m_lastHoverPos = event.position;
    if (!moved) {
        return;
    }

    PointF pos = m_view->toLogical(event.position);

    const ShadowNote* shadowNote = viewInteraction()->shadowNote();
    if (shadowNote && m_scene->isElementPopupOpen(elementPopupType(shadowNote->type()))) {
        // Lock the X position to the shadow note X (prevents the popup from jumping horizontally to other input positions)
        pos.setX(shadowNote->canvasX());
    }

    viewInteraction()->showShadowNoteForPosition(pos);

    if (event.modifiers == notation::ShiftModifier) {
        updateShadowNotePopupVisibility();
    }
}

void NotationSceneInputController::hoverLeaveEvent(const HoverEvent&)
{
    m_lastHoverPos = PointF();
    viewInteraction()->hideShadowNote();
}

bool NotationSceneInputController::isAnchorEditingEvent(const KeyEvent& event) const
{
    bool anchorEditingKeyCombo = (event.key == engraving::Key_Left || event.key == engraving::Key_Right)
                                 && event.modifiers & notation::ShiftModifier;
    EngravingItem* selectedItem = viewInteraction()->selection()->element();
    return selectedItem && selectedItem->allowTimeAnchor() && anchorEditingKeyCombo;
}

static EditKeyInput toEditKeyInput(const KeyEvent& event)
{
    EditKeyInput input;
    input.key = event.key;
    input.modifiers = event.modifiers;
    input.text = event.text;
    input.isRelease = event.type == KeyEvent::Type::Release;
    return input;
}

bool NotationSceneInputController::shortcutOverrideEvent(const KeyEvent& event)
{
    auto key = event.key;

    const bool editTextKeysFound = key == engraving::Key_Return || key == engraving::Key_Enter;
    if (editTextKeysFound && startTextEditingAllowed()) {
        return true;
    }

    if (key == engraving::Key_Escape && m_mouseDownInfo.dragAction == MouseDownInfo::PasteRangeOnRelease) {
        return true;
    }

    if (viewInteraction()->isEditingElement()) {
        return viewInteraction()->isEditAllowed(toEditKeyInput(event));
    }

    if (isAnchorEditingEvent(event)) {
        return true;
    }

    return tryPercussionShortcut(event);
}

void NotationSceneInputController::keyPressEvent(KeyEvent& event)
{
    auto key = event.key;

    if (startTextEditingAllowed() && (event.key == engraving::Key_Return || event.key == engraving::Key_Enter)) {
        commandDispatcher()->dispatch(ScreenEditTextCommand {});
        event.accept();
    } else if (event.key == engraving::Key_Escape && m_mouseDownInfo.dragAction == MouseDownInfo::PasteRangeOnRelease) {
        // Cancel "Alt+click to paste range"
        viewInteraction()->endDrop();
        m_mouseDownInfo.dragAction = MouseDownInfo::Nothing;
        m_scene->setViewCursor(ViewCursor::Default);
        event.accept();
    } else if (viewInteraction()->isEditingElement()) {
        if (viewInteraction()->editElement(toEditKeyInput(event))) {
            event.accept();
        }
        if (key == engraving::Key_Shift) {
            viewInteraction()->updateTimeTickAnchors(toEditKeyInput(event));
        }
    } else if (key == engraving::Key_Shift) {
        viewInteraction()->updateTimeTickAnchors(toEditKeyInput(event));
        updateShadowNotePopupVisibility();
        return;
    } else if (isAnchorEditingEvent(event)) {
        viewInteraction()->moveElementAnchors(toEditKeyInput(event));
    }

    updateShadowNotePopupVisibility(/*forceHide*/ true);
}

void NotationSceneInputController::keyReleaseEvent(KeyEvent& event)
{
    if (event.key != engraving::Key_Shift) {
        return;
    }

    const EditKeyInput input = toEditKeyInput(event);
    if (viewInteraction()->editElement(input)) {
        event.accept();
    }
    updateShadowNotePopupVisibility(/*forceHide*/ true);
    viewInteraction()->updateTimeTickAnchors(input);
}

void NotationSceneInputController::inputMethodEvent(InputMethodEvent& event)
{
    if (viewInteraction()->isTextEditingStarted()) {
        EditTextInput input;
        input.commitString = event.commitString;
        input.preeditString = event.preeditString;
        if (viewInteraction()->editText(input)) {
            event.accept();
        }
    }
}

//! NOTE: Copied from ScoreView::inputMethodQuery
std::optional<RectF> NotationSceneInputController::textCursorRect() const
{
    if (!viewInteraction()->isTextEditingStarted()) {
        return std::nullopt;
    }

    const TextBase* editedText = viewInteraction()->editedText();
    RectF cursorRect = editedText->cursor()->cursorRect().translated(editedText->canvasPos());

    return m_view->fromLogical(cursorRect);
}

bool NotationSceneInputController::isTripleClickPending() const
{
    const auto elapsed = std::chrono::steady_clock::now() - m_lastDoubleClickTime;
    return elapsed < std::chrono::milliseconds(notationViewConfiguration()->doubleClickIntervalMs());
}

void NotationSceneInputController::dragEnterEvent(DragDropEvent& event)
{
    //! NOTE Another drop would replace the one that waits for the user's answer
    if (m_readonly || m_pendingDrop) {
        event.ignore();
        return;
    }

    const engraving::IMimeData* mimeData = event.mimeData.get();
    if (!mimeData) {
        event.ignore();
        return;
    }

    if (mimeData->hasFormat(mimeSymbolFormat)) {
        event.setDropAction(DropAction::Copy);
        if (event.dropAction != DropAction::Copy) {
            event.ignore();
            return;
        }

        if (viewInteraction()->startDropSingle(mimeData->data(mimeSymbolFormat))) {
            event.accept();
            return;
        }

        event.ignore();
        return;
    }

    if (mimeData->hasFormat(mimeStaffListFormat)) {
        bool isInternal = event.isFromThisView;
        if (!isInternal || event.modifiers & notation::AltModifier) {
            event.setDropAction(DropAction::Copy);
            if (event.dropAction != DropAction::Copy) {
                event.ignore();
                return;
            }
        } else {
            event.setDropAction(DropAction::Move);
            if (event.dropAction != DropAction::Move) {
                event.ignore();
                return;
            }
        }

        if (viewInteraction()->startDropRange(mimeData->data(mimeStaffListFormat))) {
            event.accept();
            return;
        }

        event.ignore();
        return;
    }

    for (const muse::io::path_t& path : event.localFiles) {
        if (viewInteraction()->startDropImage(path)) {
            event.accept();
            return;
        }
    }

    event.ignore();
}

void NotationSceneInputController::dragMoveEvent(DragDropEvent& event)
{
    PointF pos = m_view->toLogical(event.position);
    const notation::KeyboardModifiers modifiers = event.modifiers;

    bool isAccepted = false;
    if (event.mimeData->hasFormat(mimeStaffListFormat)) {
        bool isInternal = event.isFromThisView;
        if (!isInternal || modifiers & notation::AltModifier) {
            event.setDropAction(DropAction::Copy);
        } else {
            event.setDropAction(DropAction::Move);
        }

        isAccepted = viewInteraction()->updateDropRange(pos);
    } else {
        event.setDropAction(DropAction::Copy);

        isAccepted = viewInteraction()->updateDropSingle(pos, modifiers);
    }

    event.setAccepted(isAccepted);

    if (!notationViewConfiguration()->isSystemDragSupported()) {
        m_lastDragMoveEvent = event;
    }
}

void NotationSceneInputController::dragLeaveEvent()
{
    if (!notationViewConfiguration()->isSystemDragSupported()) {
        doDrop(m_lastDragMoveEvent);
    }

    //! NOTE The drop that waits for the user's answer is ended after the answer
    if (!m_pendingDrop) {
        viewInteraction()->endDrop();
    }
    m_mouseDownInfo.dragAction = MouseDownInfo::Nothing;
}

void NotationSceneInputController::dropEvent(DragDropEvent& event)
{
    if (!notationViewConfiguration()->isSystemDragSupported()) {
        event.setAccepted(false);
        return;
    }

    event.setAccepted(doDrop(event));
}

bool NotationSceneInputController::doDrop(const DragDropEvent& event)
{
    if (m_readonly) {
        return false;
    }

    PointF pos = m_view->toLogical(event.position);

    bool isAccepted = false;
    if (event.mimeData->hasFormat(mimeStaffListFormat)) {
        bool isInternal = event.isFromThisView;
        bool isMove = isInternal && event.dropAction == DropAction::Move;
        isAccepted = viewInteraction()->dropRange(event.mimeData->data(mimeStaffListFormat), pos, isMove);
    } else {
        isAccepted = dropSingle(pos, event.modifiers);
    }

    return isAccepted;
}

bool NotationSceneInputController::dropSingle(const PointF& pos, notation::KeyboardModifiers modifiers)
{
    INotationInteractionPtr interaction = viewInteraction();
    const Ret canDrop = interaction->canDropSingle(pos);
    const bool needsInstrument = interaction->isDroppingInstrumentChange();

    if (canDrop && !needsInstrument) {
        return interaction->dropSingle(pos, modifiers);
    }

    //! NOTE The element is dropped once the user confirms the drop and/or chooses the instrument,
    //! and the drop is kept until then
    m_pendingDrop = PendingDrop { interaction, pos, modifiers };

    if (canDrop) {
        selectInstrumentForPendingDrop();
        return true;
    }

    interactive()->askToContinue(canDrop).onResolve(this, [this, needsInstrument](bool proceed) {
        if (proceed && needsInstrument) {
            selectInstrumentForPendingDrop();
        } else {
            finishPendingDrop(proceed);
        }
    });

    return true;
}

void NotationSceneInputController::selectInstrumentForPendingDrop()
{
    //! NOTE The notation may be closed while the user confirms the drop
    if (m_pendingDrop->interaction.expired()) {
        finishPendingDrop(false);
        return;
    }

    selectInstrumentScenario()->selectInstrument()
    .onResolve(this, [this](const InstrumentTemplate& instrument) {
        finishPendingDrop(true, instrument);
    })
    .onReject(this, [this](int, const std::string&) {
        finishPendingDrop(false);
    });
}

void NotationSceneInputController::finishPendingDrop(bool drop, const std::optional<InstrumentTemplate>& instrument)
{
    IF_ASSERT_FAILED(m_pendingDrop) {
        return;
    }

    const PendingDrop pendingDrop = *m_pendingDrop;
    m_pendingDrop.reset();

    INotationInteractionPtr interaction = pendingDrop.interaction.lock();
    if (!interaction) {
        return;
    }

    if (drop) {
        interaction->dropSingle(pendingDrop.pos, pendingDrop.modifiers, instrument);
    }

    interaction->endDrop();
}

std::vector<int> NotationSceneInputController::pitchesBeingDragged() const
{
    std::vector<int> pitches;
    pitches.reserve(m_notesBeingDragged.size());

    for (const EngravingItem* item : m_notesBeingDragged) {
        pitches.push_back(toNote(item)->pitch());
    }

    return pitches;
}

float NotationSceneInputController::hitWidth() const
{
    return configuration()->selectionProximity() * 0.5 / m_view->currentScaling();
}

void NotationSceneInputController::updateShadowNotePopupVisibility(bool forceHide)
{
    const mu::engraving::ShadowNote* shadowNote = viewInteraction()->shadowNote();
    if (forceHide || !shadowNote || !hasElementEditPopup(shadowNote)) {
        m_scene->hideElementPopup(ElementPopupType::ShadowNote);
        return;
    }

    m_scene->showElementPopup(ElementType::SHADOW_NOTE);
}
