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

#include "notationcontextmenumodel.h"

#include "types/translatablestring.h"

#include "ui/view/iconcodes.h"

#include "engraving/dom/fret.h"
#include "engraving/dom/gradualtempochange.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"

#include "notation/imasternotation.h"
#include "notation/inotation.h"
#include "notation/inotationselection.h"
#include "notation/notationcommands.h"

#include "notationscene/notationmenus.h"

#include "palette/palettecommands.h"
#include "instrumentsscene/instrumentscommands.h"

#include "widgets/editstyleutils.h"

using namespace mu::notation;
using namespace mu::palette;
using namespace mu::instrumentsscene;
using namespace muse;
using namespace muse::uicomponents;

void NotationContextMenuModel::loadElementItems(int elementType)
{
    AbstractMenuModel::load();

    MenuItemList items = makeItemsByElementType(static_cast<ElementType>(elementType));
    appendAutomationLaneItemsIfNeed(items);
    setItems(items);
}

void NotationContextMenuModel::loadAutomationPointItems()
{
    AbstractMenuModel::load();

    MenuItemList items = makeAutomationPointItems();
    appendAutomationLaneItemsIfNeed(items);
    setItems(items);
}

void NotationContextMenuModel::appendAutomationLaneItemsIfNeed(MenuItemList& items)
{
    const INotationAutomationPtr automation = this->automation();
    if (!automation || !automation->isAutomationModeEnabled()) {
        return;
    }
    items << makeSeparator();
    items << makeMenu(TranslatableString("notation/automation", "Automation type"), makeAutomationLaneItems());
}

MenuItemList NotationContextMenuModel::makeAutomationPointItems()
{
    MenuItemList items;

    const AutomationDeleteCommand command { HorizontalDirection::Right };

    MenuItem* item = makeMenuItem(command, TranslatableString("notation/automation", "Delete node"));
    IF_ASSERT_FAILED(item) {
        return items;
    }

    items << item;

    return items;
}

MenuItemList NotationContextMenuModel::makeItemsByElementType(ElementType elementType)
{
    switch (elementType) {
    case ElementType::MEASURE:
        return makeMeasureItems();
    case ElementType::PAGE:
        return makePageItems();
    case ElementType::STAFF_TEXT:
        return makeStaffTextItems();
    case ElementType::SYSTEM_TEXT:
    case ElementType::TRIPLET_FEEL:
        return makeSystemTextItems();
    case ElementType::TIMESIG:
        return makeTimeSignatureItems();
    case ElementType::INSTRUMENT_NAME:
        return makeInstrumentNameItems();
    case ElementType::HARMONY:
        return makeHarmonyItems();
    case ElementType::FRET_DIAGRAM:
        return makeFretboardDiagramItems();
    case ElementType::INSTRUMENT_CHANGE:
        return makeChangeInstrumentItems();
    case ElementType::VBOX:
        return makeVerticalBoxItems();
    case ElementType::HBOX:
        return makeHorizontalBoxItems();
    case ElementType::HAIRPIN_SEGMENT:
        return makeHairpinItems();
    case ElementType::GRADUAL_TEMPO_CHANGE_SEGMENT:
        return makeGradualTempoChangeItems();
    case ElementType::TEXT:
        return makeTextItems();
    default:
        break;
    }

    return makeElementItems();
}

MenuItemList NotationContextMenuModel::makePageItems()
{
    MenuItemList items {
        makeMenuItem(OpenEditStyleCommand::id),
        makeMenuItem(OpenPageSettingsCommand::id),
        makeMenuItem(LoadStyleCommand::id),
    };

    return items;
}

MenuItemList NotationContextMenuModel::makeDefaultCopyPasteItems()
{
    MenuItemList items {
        makeMenuItem(CutCommand::id),
        makeMenuItem(CopyCommand::id),
        makeMenuItem(PasteDefaultCommand::id),
        makeMenuItem(CopyPasteSwapCommand::id),
        makeMenuItem(DeleteCommand::id),
    };

    return items;
}

MenuItemList NotationContextMenuModel::makeMeasureItems()
{
    MenuItemList items = {
        makeMenuItem(CutCommand::id),
        makeMenuItem(CopyCommand::id),
        makeMenuItem(PasteDefaultCommand::id),
        makeMenuItem(CopyPasteSwapCommand::id),
    };

    items << makeSeparator();

    MenuItem* clearItem = makeMenuItem(DeleteCommand::id);
    clearItem->setTitle(TranslatableString("notation", "Clear measures"));
    clearItem->setIcon(ui::IconCode::Code::ERASER);
    MenuItem* deleteItem = makeMenuItem(RemoveSelectedRangeCommand::id);
    deleteItem->setTitle(TranslatableString("notation", "Delete measures"));
    items << clearItem;
    items << deleteItem;

    items << makeSeparator();

    items << makeMenu(TranslatableString("notation", "Insert measures"), makeInsertMeasuresItems());

    items << makeMenu(TranslatableString("notation", "System && page layout"), makeSystemAndPageLayoutItems());
    items << makeSeparator();

    items << makeMenuItem(OpenMeasurePropertiesCommand::id);
    items << makeMenuItem(OpenStaffPropertiesCommand::id);

    if (isDrumsetStaff()) {
        items << makeSeparator();
        items << makeMenuItem(OpenCustomizeKitCommand::id);
    }

    return items;
}

MenuItemList NotationContextMenuModel::makeStaffTextItems()
{
    MenuItemList items = makeElementItems();
    items << makeSeparator();
    items << makeMenuItem(OpenStaffTextPropertiesCommand::id);

    return items;
}

MenuItemList NotationContextMenuModel::makeSystemTextItems()
{
    MenuItemList items = makeElementItems();
    items << makeSeparator();
    items << makeMenuItem(OpenSystemTextPropertiesCommand::id);

    return items;
}

MenuItemList NotationContextMenuModel::makeTimeSignatureItems()
{
    MenuItemList items = makeElementItems();
    items << makeSeparator();
    items << makeMenuItem(OpenTimeSignaturePropertiesCommand::id);

    return items;
}

MenuItemList NotationContextMenuModel::makeInstrumentNameItems()
{
    MenuItemList items = makeElementItems();
    items << makeSeparator();
    items << makeMenuItem(OpenStaffPropertiesCommand::id);

    return items;
}

MenuItemList NotationContextMenuModel::makeHarmonyItems()
{
    const EngravingItem* element = currentElement();
    if (element && engraving::toHarmony(element)->isInFretBox()) {
        return makeElementInFretBoxItems();
    }

    MenuItemList items = makeElementItems();
    items << makeSeparator();

    if (element) {
        engraving::EngravingObject* parent = element->isHarmony() ? element->ownershipParent() : nullptr;
        bool hasLinkedFretboardDiagram = parent && parent->isFretDiagram();
        if (!hasLinkedFretboardDiagram) {
            items << makeMenuItem(AddFretboardDiagramCommand::id);
        }
    }

    items << makeMenuItem(OpenRealizeChordSymbolsCommand::id);

    return items;
}

MenuItemList NotationContextMenuModel::makeFretboardDiagramItems()
{
    const EngravingItem* element = currentElement();
    if (element && engraving::toFretDiagram(element)->isInFretBox()) {
        return makeElementInFretBoxItems();
    }

    MenuItemList items = makeElementItems();

    const engraving::FretDiagram* fretDiagram = engraving::toFretDiagram(element);
    if (!fretDiagram->harmony()) {
        items << makeSeparator();
        items << makeMenuItem(AddChordTextCommand::id, TranslatableString("notation", "Add c&hord symbol"));
    }

    return items;
}

MenuItemList NotationContextMenuModel::makeElementInFretBoxItems()
{
    MenuItemList items {
        makeMenuItem(CopyCommand::id)
    };

    MenuItem* hideItem = makeMenuItem(DeleteCommand::id);
    hideItem->setTitle(TranslatableString("notation", "Hide"));
    hideItem->setIcon(ui::IconCode::Code::NONE);

    items << hideItem
          << makeSeparator();

    MenuItemList selectItems = makeSelectItems();

    if (!selectItems.isEmpty()) {
        items << makeMenu(TranslatableString("notation", "Select"), selectItems)
              << makeSeparator();
    }

    const EngravingItem* element = currentElement();
    items << makeEditStyle(element);

    return items;
}

MenuItemList NotationContextMenuModel::makeSelectItems()
{
    if (isSingleSelection()) {
        return MenuItemList { makeMenuItem(SelectSimilarCommand {}),
                              makeMenuItem(SelectSimilarInStaffCommand {}),
                              makeMenuItem(OpenSelectionOptionsCommand {}) };
    } else if (canSelectSimilarInRange()) {
        return MenuItemList { makeMenuItem(SelectSimilarInRangeCommand {}),
                              makeMenuItem(OpenSelectionOptionsCommand {}) };
    } else if (canSelectSimilar()) {
        return MenuItemList{ makeMenuItem(OpenSelectionOptionsCommand {}) };
    }

    return MenuItemList();
}

MenuItemList NotationContextMenuModel::makeElementItems()
{
    MenuItemList items = makeDefaultCopyPasteItems();

    if (interaction()->isTextEditingStarted()) {
        return items;
    }

    MenuItemList selectItems = makeSelectItems();

    if (!selectItems.isEmpty()) {
        items << makeMenu(TranslatableString("notation", "Select"), selectItems);
    }

    const EngravingItem* element = currentElement();

    if (element && element->isEditable()) {
        items << makeSeparator();
        items << makeMenuItem(EditElementCommand::id);
    }

    items << makeSeparator()
          << makeEditStyle(element);

    return items;
}

MenuItemList NotationContextMenuModel::makeInsertMeasuresItems()
{
    return makeItems(MEASURES_MENU_COMMANDS);
}

MenuItemList NotationContextMenuModel::makeSystemAndPageLayoutItems()
{
    MenuItemList items;

    INotationSelectionPtr sel = selection();
    if (!sel) {
        return items;
    }

    std::vector<engraving::System*> systems = sel->selectedSystems();
    std::vector<engraving::Page*> pages = sel->pagesContainingSelection();
    int nSystems = static_cast<int>(systems.size());
    int nMeasures = static_cast<int>(sel->measureBasesInSelection().size());
    int nPages = static_cast<int>(pages.size());
    bool systemslocked = System::allLocked(systems);
    bool pageslocked = Page::allLocked(pages);

    items << makeSystemLayoutItems(systemslocked, nSystems, nMeasures);
    items << makeSeparator();
    items << makePageLayoutItems(pageslocked, nPages, nSystems);
    items << makeSeparator();
    items << makeMenuItem(OpenBreaksCommand::id);

    return items;
}

MenuItemList NotationContextMenuModel::makeSystemLayoutItems(bool locked, int nSystems, int nMeasures)
{
    TranslatableString lockLabel = locked ? TranslatableString("notation", "Unlock selected system(s)", nullptr, nSystems)
                                   : TranslatableString("notation", "Lock selected system(s)", nullptr, nSystems);
    MenuItem* systemLockMenuItem = makeMenuItem(ToggleSystemLockCommand::id, lockLabel);
    systemLockMenuItem->setIcon(locked ? ui::IconCode::Code::LOCK_CLOSED : ui::IconCode::Code::LOCK_OPEN);

    return {
        systemLockMenuItem,
        makeMenuItem(MoveMeasureToPrevSystemCommand::id,
                     TranslatableString("notation", "Move measure(s) to previous system", nullptr, nMeasures)),
        makeMenuItem(MoveMeasureToNextSystemCommand::id,
                     TranslatableString("notation", "Move measure(s) to next system", nullptr, nMeasures)),
        makeMenuItem(MakeIntoSystemCommand::id)
    };
}

MenuItemList NotationContextMenuModel::makePageLayoutItems(bool locked, int nPages, int nSystems)
{
    TranslatableString lockLabel = locked ? TranslatableString("notation", "Unlock selected page(s)", nullptr, nPages)
                                   : TranslatableString("notation", "Lock selected page(s)", nullptr, nPages);
    MenuItem* pageLockMenuItem = makeMenuItem(TogglePageLockCommand::id, lockLabel);
    pageLockMenuItem->setIcon(locked ? ui::IconCode::Code::LOCK_CLOSED : ui::IconCode::Code::LOCK_OPEN);

    return {
        pageLockMenuItem,
        makeMenuItem(MoveSystemToPrevPageCommand::id,
                     TranslatableString("notation", "Move system(s) to previous page", nullptr, nSystems)),
        makeMenuItem(MoveSystemToNextPageCommand::id,
                     TranslatableString("notation", "Move system(s) to next page", nullptr, nSystems)),
        makeMenuItem(MakeIntoPageCommand::id)
    };
}

MenuItemList NotationContextMenuModel::makeChangeInstrumentItems()
{
    MenuItemList items = makeElementItems();
    items << makeSeparator();
    items << makeMenuItem(ChangeInstrumentCommand::id);

    return items;
}

MenuItemList NotationContextMenuModel::makeVerticalBoxItems()
{
    MenuItemList addMenuItems;
    addMenuItems << makeMenuItem(AddFrameTextCommand::id);
    addMenuItems << makeMenuItem(AddTitleTextCommand::id);
    addMenuItems << makeMenuItem(AddSubtitleTextCommand::id);
    addMenuItems << makeMenuItem(AddComposerTextCommand::id);
    addMenuItems << makeMenuItem(AddLyricistTextCommand::id);
    addMenuItems << makeMenuItem(AddPartTextCommand::id);
    addMenuItems << makeMenuItem(AddImageCommand::id);

    MenuItemList items = makeElementItems();
    items << makeSeparator();
    items << makeMenu(TranslatableString("notation", "Add"), addMenuItems);

    return items;
}

MenuItemList NotationContextMenuModel::makeHorizontalBoxItems()
{
    MenuItemList addMenuItems;
    addMenuItems << makeMenuItem(AddFrameTextCommand::id);
    addMenuItems << makeMenuItem(AddImageCommand::id);

    MenuItemList items = makeElementItems();
    items << makeSeparator();
    items << makeMenu(TranslatableString("notation", "Add"), addMenuItems);

    return items;
}

MenuItemList NotationContextMenuModel::makeHairpinItems()
{
    MenuItemList items = makeElementItems();

    const EngravingItem* element = currentElement();
    if (!element || !element->isHairpinSegment() || !isSingleSelection()) {
        return items;
    }

    items << makeSeparator();

    const engraving::Hairpin* h = toHairpinSegment(element)->hairpin();

    MenuItem* snapPrev = makeMenuItem(ToggleSnapToPrevCommand::id);
    snapPrev->setChecked(h->snapToItemBefore());
    items << snapPrev;

    MenuItem* snapNext = makeMenuItem(ToggleSnapToNextCommand::id);
    snapNext->setChecked(h->snapToItemAfter());
    items << snapNext;

    return items;
}

MenuItemList NotationContextMenuModel::makeGradualTempoChangeItems()
{
    MenuItemList items = makeElementItems();

    const EngravingItem* element = currentElement();
    if (!element || !element->isGradualTempoChangeSegment() || !isSingleSelection()) {
        return items;
    }

    items << makeSeparator();

    const engraving::GradualTempoChange* gtc = toGradualTempoChangeSegment(element)->tempoChange();

    MenuItem* snapNext = makeMenuItem(ToggleSnapToNextCommand::id);
    snapNext->setChecked(gtc->snapToItemAfter());
    items << snapNext;

    return items;
}

MenuItemList NotationContextMenuModel::makeTextItems()
{
    const EngravingItem* element = currentElement();
    if (!(element->ownershipParent() && element->ownershipParent()->isBarLine())) {
        // Regular text
        return makeElementItems();
    }

    // Play count text
    MenuItemList items;

    if (interaction()->isTextEditingStarted()) {
        return items;
    }

    MenuItemList selectItems = makeSelectItems();

    if (!selectItems.isEmpty()) {
        items << makeMenu(TranslatableString("notation", "Select"), selectItems);
    }

    items << makeSeparator()
          << makeEditStyle(element);

    return items;
}

MenuItem* NotationContextMenuModel::makeEditStyle(const EngravingItem* element)
{
    MenuItem* item = makeMenuItem(OpenEditStyleCommand::id);

    if (element) {
        std::string pageCode = EditStyleUtils::pageCodeForElement(element).toStdString();
        if (!pageCode.empty()) {
            rcommand::CommandQuery query(OpenEditStyleCommand::id);
            query.addParam("page_code", Val(pageCode));

            std::string subPageCode = EditStyleUtils::subPageCodeForElement(element).toStdString();
            if (!subPageCode.empty()) {
                query.addParam("sub_page_code", Val(subPageCode));
            }

            item->setCommandQuery(query);
        }
    }

    return item;
}

bool NotationContextMenuModel::isSingleSelection() const
{
    INotationSelectionPtr selection = this->selection();
    return selection ? selection->element() != nullptr : false;
}

bool NotationContextMenuModel::canSelectSimilar() const
{
    return currentElement() != nullptr;
}

bool NotationContextMenuModel::canSelectSimilarInRange() const
{
    return canSelectSimilar() && selection()->isRange();
}

bool NotationContextMenuModel::isDrumsetStaff() const
{
    const INotationInteraction::HitElementContext& ctx = hitElementContext();
    if (!ctx.staff) {
        return false;
    }

    Fraction tick = ctx.element ? ctx.element->tick() : Fraction { -1, 1 };
    return ctx.staff->part()->instrument(tick)->drumset() != nullptr;
}

MenuItemList NotationContextMenuModel::makeAutomationLaneItems()
{
    return {
        makeAutomationLaneItem(AutomationLane::Dynamics, TranslatableString("notation/automation", "Dynamics")),
        makeAutomationLaneItem(AutomationLane::Volume, TranslatableString("notation/automation", "Volume")),
        makeAutomationLaneItem(AutomationLane::Pan, TranslatableString("notation/automation", "Pan")),
        makeSeparator(),
        makeAutomationLaneItem(AutomationLane::MasterVolume, TranslatableString("notation/automation", "Master volume")),
        makeAutomationLaneItem(AutomationLane::MasterPan, TranslatableString("notation/automation", "Master pan")),
        makeSeparator(),
        makeAutomationLaneItem(AutomationLane::Tempo, TranslatableString("notation/automation", "Tempo")),
    };
}

MenuItem* NotationContextMenuModel::makeAutomationLaneItem(AutomationLane lane, const TranslatableString& title)
{
    MenuItem* item = makeMenuItem(SelectAutomationTypeCommand::id, title);
    if (!item) {
        return item;
    }

    item->setCommandQuery(rcommand::make_query(SelectAutomationTypeCommand::id,
                                               rcommand::toInputParams(SelectAutomationTypeCommand { lane })));

    item->setChecked(notationConfiguration()->currentAutomationLane() == lane);

    return item;
}

INotationInteractionPtr NotationContextMenuModel::interaction() const
{
    INotationPtr notation = projectSession()->currentNotation();
    return notation ? notation->interaction() : nullptr;
}

INotationSelectionPtr NotationContextMenuModel::selection() const
{
    INotationPtr notation = projectSession()->currentNotation();
    return notation ? notation->interaction()->selection() : nullptr;
}

INotationAutomationPtr NotationContextMenuModel::automation() const
{
    IMasterNotationPtr masterNotation = projectSession()->masterNotation();
    return masterNotation ? masterNotation->automation() : nullptr;
}

const EngravingItem* NotationContextMenuModel::currentElement() const
{
    const EngravingItem* element = hitElementContext().element;
    if (element) {
        return element;
    }

    auto selection = this->selection();
    return selection && selection->element() ? selection->element() : nullptr;
}

const INotationInteraction::HitElementContext& NotationContextMenuModel::hitElementContext() const
{
    if (INotationInteractionPtr interaction = this->interaction()) {
        return interaction->hitElementContext();
    }

    static INotationInteraction::HitElementContext dummy;
    return dummy;
}
