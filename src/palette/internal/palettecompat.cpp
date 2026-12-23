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

#include <memory>

#include "palettecompat.h"

#include "engraving/dom/textline.h"
#include "engraving/rw/compat/compatutils.h"

#include "engraving/dom/actionicon.h"
#include "engraving/dom/arpeggio.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/boxline.h"
#include "engraving/dom/bracket.h"
#include "engraving/dom/bracketitem.h"
#include "engraving/dom/chordbracket.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/engravingitem.h"
#include "engraving/dom/expression.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/fret.h"
#include "engraving/dom/hammeronpulloff.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/ornament.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/parenthesis.h"
#include "engraving/dom/part.h"
#include "engraving/dom/pedal.h"
#include "engraving/dom/score.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/stringtunings.h"
#include "engraving/dom/capo.h"
#include "engraving/dom/marker.h"
#include "engraving/dom/tapping.h"
#include "engraving/dom/whammybar.h"
#include "engraving/editing/editstaffbrackets.h"
#include "engraving/types/symid.h"
#include "engraving/types/typesconv.h"
#include "engraving/dom/layoutbreak.h"

#include "palette.h"
#include "palettecell.h"

using namespace mu::palette;
using namespace mu::engraving;

static const qreal COMPAT_FRAME_MAG = 1.25;

static const std::unordered_set<ActionIconType> BENDS_ACTION_TYPES = {
    ActionIconType::STANDARD_BEND,
    ActionIconType::PRE_BEND,
    ActionIconType::GRACE_NOTE_BEND,
    ActionIconType::SLIGHT_BEND,
};

static const std::unordered_set<ActionIconType> DIVES_ACTION_TYPES = {
    ActionIconType::DIVE,
    ActionIconType::PRE_DIVE,
    ActionIconType::DIP,
    ActionIconType::SCOOP,
};

static const std::unordered_set<ActionIconType> BOXES_ACTION_TYPES = {
    ActionIconType::VFRAME,
    ActionIconType::HFRAME,
    ActionIconType::TFRAME,
    ActionIconType::FFRAME
};

static const std::unordered_map<String, String> FRET_DIAGRAMS_MIGRATION_MAP = {
    { u"X[3-O][2-O]O[1-O]O", u"C" },
    { u"X-[5-O][5-O][4-O]-;B3[1-5]", u"Cm" },
    { u"X[3-O][2-O][3-O][1-O]O", u"C7" },

    { u"XXO[2-O][3-O][2-O]", u"D" },
    { u"XXO[2-O][3-O][1-O]", u"Dm" },
    { u"XXO[2-O][1-O][2-O]", u"D7" },

    { u"O[2-O][2-O][1-O]OO", u"E" },
    { u"O[2-O][2-O]OOO", u"Em" },
    { u"O[2-O]O[1-O]OO", u"E7" },

    { u"-[3-O][3-O][2-O]--;B1[0-5]", u"F" },
    { u"-[3-O][3-O]---;B1[0-5]", u"Fm" },
    { u"-[3-O]-[2-O]--;B1[0-5]", u"F7" },

    { u"[3-O][2-O]OOO[3-O]", u"G" },
    { u"-[5-O][5-O]---;B3[0-5]", u"Gm" },
    { u"[3-O][2-O]OOO[1-O]", u"G7" },

    { u"XO[2-O][2-O][2-O]O", u"A" },
    { u"XO[2-O][2-O][1-O]O", u"Am" },
    { u"XO[2-O]O[2-O]O", u"A7" },

    { u"X-[4-O][4-O][4-O]-;B2[1-5]", u"B" },
    { u"X-[4-O][4-O][3-O]-;B2[1-5]", u"Bm" },
    { u"X[2-O][1-O][2-O]O[2-O]", u"B7" }
};

void PaletteCompat::migrateOldPaletteCellIfNeeded(PaletteCell* cell, Score* paletteScore)
{
    EngravingItem* item = cell->element.get();

    if (item->isArticulation()) {
        const std::set<SymId>& ornamentIds = compat::CompatUtils::ORNAMENT_IDS;
        bool isOldOrnament = ornamentIds.find(toArticulation(item)->symId()) != ornamentIds.end();

        if (!isOldOrnament) {
            return;
        }

        Articulation* oldOrnament = toArticulation(item);
        Ornament* newOrnament = Factory::createOrnament(paletteScore->dummy());
        newOrnament->setSymId(oldOrnament->symId());
        cell->element.reset(newOrnament);
        return;
    }

    if (item->isStaffText() && toStaffText(item)->textStyleType() == TextStyleType::EXPRESSION) {
        StaffText* oldExpression = toStaffText(item);
        Expression* newExpression = Factory::createExpression(paletteScore->dummy());
        if (oldExpression->xmlText() == "Expression") {
            newExpression->setXmlText("expression");
        } else {
            newExpression->setXmlText(oldExpression->xmlText());
        }
        cell->element.reset(newExpression);
        return;
    }

    if (item->isPedal() && !toPedal(item)->segmentsEmpty()) {
        Pedal* newPedal = Factory::createPedal(paletteScore->dummy());
        Pedal* oldPedal = toPedal(item);

        newPedal->setLineVisible(oldPedal->lineVisible());
        newPedal->setBeginHookType(oldPedal->beginHookType());
        newPedal->setEndHookType(oldPedal->endHookType());

        newPedal->setBeginText(newPedal->propertyDefault(Pid::BEGIN_TEXT).value<String>());
        newPedal->setContinueText(newPedal->propertyDefault(Pid::CONTINUE_TEXT).value<String>());
        newPedal->setEndText(newPedal->propertyDefault(Pid::END_TEXT).value<String>());

        cell->element.reset(newPedal);
        return;
    }

    if (item->isMarker() && paletteScore->mscVersion() < 470) {
        Marker* marker = toMarker(item);

        if (marker->markerType() == MarkerType::TOCODASYM) {
            return;
        }

        Marker* newMarker = marker->clone();

        std::string label = newMarker->label().toStdString();
        MarkerType mt = TConv::fromXml(label, MarkerType::USER);
        newMarker->setMarkerType(mt);

        cell->element.reset(newMarker);
        return;
    }

    if (item->isFretDiagram()) {
        FretDiagram* oldFretDiagram = toFretDiagram(item);
        String oldFretDiagramPattern = oldFretDiagram->patternFromDiagram();
        std::vector<String> oldFretDiagramPatternHarmonies = oldFretDiagram->harmoniesFromPattern(oldFretDiagramPattern);

        String harmonyName = muse::value(FRET_DIAGRAMS_MIGRATION_MAP, oldFretDiagramPattern);
        if (harmonyName.empty() || muse::contains(oldFretDiagramPatternHarmonies, harmonyName)) {
            return;
        }

        FretDiagram* newFretDiagram = Factory::createFretDiagram(paletteScore->dummy());

        if (harmonyName.empty()) {
            newFretDiagram->clear();
        } else {
            newFretDiagram->setHarmony(harmonyName);
            newFretDiagram->updateDiagram(harmonyName);
        }

        cell->element.reset(newFretDiagram);
        return;
    }

    if (item->isActionIcon() && muse::contains(BOXES_ACTION_TYPES, toActionIcon(item)->actionType())) {
        cell->mag = COMPAT_FRAME_MAG;
    }

    if (item->isInstrumentChange()) {
        InstrumentChange* newInstrumentChange = Factory::createInstrumentChange(paletteScore->dummy());
        newInstrumentChange->setXmlText(QT_TRANSLATE_NOOP("palette", "Change instr."));

        cell->element.reset(newInstrumentChange);
        return;
    }
}

void PaletteCompat::addNewItemsIfNeeded(Palette& palette, Score* paletteScore)
{
    if (palette.type() == Palette::Type::Guitar) {
        addNewGuitarItems(palette, paletteScore);
        return;
    }

    if (palette.type() == Palette::Type::Bracket) {
        addNewBracketItems(palette, paletteScore);
        return;
    }

    if (palette.type() == Palette::Type::Line) {
        addNewLineItems(palette, paletteScore);
        return;
    }

    if (palette.type() == Palette::Type::FretboardDiagram) {
        addNewFretboardDiagramItems(palette, paletteScore);
        return;
    }

    if (palette.type() == Palette::Type::Repeat) {
        addNewRepeatItems(palette, paletteScore);
        return;
    }

    if (palette.type() == Palette::Type::Layout) {
        addNewLayoutItems(palette, paletteScore);
        return;
    }

    if (palette.type() == Palette::Type::Keyboard) {
        addNewKeyboardItems(palette, paletteScore);
        return;
    }

    if (palette.type() == Palette::Type::NoteHead || palette.type() == Palette::Type::Accidental) {
        migrateLegacyParenthesisActionIcons(palette, paletteScore);
        return;
    }
}

void PaletteCompat::removeOldItemsIfNeeded(Palette& palette)
{
    if (palette.type() == Palette::Type::Articulation
        || palette.type() == Palette::Type::Guitar
        || palette.type() == Palette::Type::Arpeggio
        || palette.type() == Palette::Type::Line) {
        removeOldItems(palette);
    }
}

void PaletteCompat::addNewGuitarItems(Palette& guitarPalette, Score* paletteScore)
{
    bool containsCapo = false;
    bool containsStringTunings = false;
    bool containsGuitarBends = false;
    bool containsFFrame = false;
    bool containsTapping = false;
    bool containsHammerOnPullOff = false;
    bool containsGuitarDives = false;
    bool containsWhammyBar = false;

    for (const PaletteCellPtr& cell : guitarPalette.cells()) {
        const ElementPtr element = cell->element;
        if (!element) {
            continue;
        }

        if (element->isCapo()) {
            containsCapo = true;
        } else if (element->isStringTunings()) {
            containsStringTunings = true;
        } else if (element->isActionIcon()) {
            const ActionIcon* icon = toActionIcon(element.get());
            if (muse::contains(BENDS_ACTION_TYPES, icon->actionType())) {
                containsGuitarBends = true;
            }
            if (muse::contains(DIVES_ACTION_TYPES, icon->actionType())) {
                containsGuitarDives = true;
            }
            if (icon->actionType() == ActionIconType::FFRAME) {
                containsFFrame = true;
            }
        } else if (element->isTapping()) {
            containsTapping = true;
        } else if (element->isHammerOnPullOff()) {
            containsHammerOnPullOff = true;
        } else if (element->isWhammyBar()) {
            containsWhammyBar = true;
        }
    }

    if (!containsWhammyBar) {
        auto whammyBar = Factory::makeWhammyBar(paletteScore->dummy());
        int defaultPosition = std::min(3, guitarPalette.cellsCount());
        guitarPalette.insertElement(defaultPosition, whammyBar, QT_TRANSLATE_NOOP("palette", "Whammy bar"),
                                    0.8)->setElementTranslated(true);
    }

    if (!containsGuitarDives) {
        int defaultPosition = std::min(6, guitarPalette.cellsCount());
        guitarPalette.insertActionIcon(defaultPosition, ActionIconType::SCOOP, 1.5);
        guitarPalette.insertActionIcon(defaultPosition, ActionIconType::DIP, 1.4);
        guitarPalette.insertActionIcon(defaultPosition, ActionIconType::PRE_DIVE, 1.5);
        guitarPalette.insertActionIcon(defaultPosition, ActionIconType::DIVE, 1.5);
    }

    if (!containsGuitarBends) {
        int defaultPosition = std::min(10, guitarPalette.cellsCount());
        guitarPalette.insertActionIcon(defaultPosition, ActionIconType::SLIGHT_BEND, 1.5);
        guitarPalette.insertActionIcon(defaultPosition, ActionIconType::GRACE_NOTE_BEND, 1.4);
        guitarPalette.insertActionIcon(defaultPosition, ActionIconType::PRE_BEND, 1.5);
        guitarPalette.insertActionIcon(defaultPosition, ActionIconType::STANDARD_BEND, 1.5);
    }

    if (!containsTapping) {
        int defaultPosition = std::min(30, guitarPalette.cellsCount());
        auto lhTapping = Factory::makeTapping(paletteScore->dummy());
        lhTapping->setHand(TappingHand::LEFT);
        guitarPalette.insertElement(defaultPosition, lhTapping, QT_TRANSLATE_NOOP("palette", "Left-hand tapping"), 1.0);

        auto rhTapping = Factory::makeTapping(paletteScore->dummy());
        rhTapping->setHand(TappingHand::RIGHT);
        guitarPalette.insertElement(defaultPosition + 1, rhTapping, QT_TRANSLATE_NOOP("palette", "Right-hand tapping"), 1.0);
    }

    if (!containsHammerOnPullOff) {
        int defaultPosition = std::min(32, guitarPalette.cellsCount());
        auto hopo = Factory::makeHammerOnPullOff(paletteScore->dummy());
        guitarPalette.insertElement(defaultPosition, hopo, QT_TRANSLATE_NOOP("palette", "Hammer-on / pull-off"), 0.8);
    }

    if (!containsCapo) {
        auto capo = Factory::makeCapo(paletteScore->dummy());
        capo->setXmlText(String::fromAscii(QT_TRANSLATE_NOOP("palette", "Capo")));
        int defaultPosition = std::min(40, guitarPalette.cellsCount());
        guitarPalette.insertElement(defaultPosition, capo, QT_TRANSLATE_NOOP("palette", "Capo"), 0.9)->setElementTranslated(true);
    }

    if (!containsStringTunings) {
        auto stringTunings = Factory::makeStringTunings(paletteScore->dummy());
        stringTunings->setXmlText(u"<sym>guitarString6</sym> - D");
        stringTunings->initTextStyleType(TextStyleType::STRING_TUNINGS);
        int defaultPosition = std::min(41, guitarPalette.cellsCount());
        guitarPalette.insertElement(defaultPosition, stringTunings, QT_TRANSLATE_NOOP("palette", "String tunings"),
                                    0.9)->setElementTranslated(true);
    }

    if (!containsFFrame) {
        guitarPalette.appendActionIcon(ActionIconType::FFRAME, COMPAT_FRAME_MAG);
    }
}

void PaletteCompat::addNewBracketItems(Palette& bracketsPalette, Score* paletteScore)
{
    if (bracketsPalette.name() == QLatin1String("Brackets")) {
        bracketsPalette.setName(QT_TRANSLATE_NOOP("palette", "Staff brackets"));
    }

    bool containsGroupBracket = false;
    staff_idx_t bracketStaffIdx = muse::nidx;

    for (const PaletteCellPtr& cell : bracketsPalette.cells()) {
        const ElementPtr element = cell->element;
        if (!element || !element->isBracket()) {
            continue;
        }

        BracketItem* bracketItem = toBracket(element.get())->bracketItem();
        if (bracketStaffIdx == muse::nidx) {
            bracketStaffIdx = bracketItem->startStaffIdx();
        }

        if (bracketItem->bracketType() == BracketType::GROUP) {
            containsGroupBracket = true;
        }
    }

    if (containsGroupBracket) {
        return;
    }

    if (bracketStaffIdx == muse::nidx) {
        Part* bracketItemOwnerPart = new Part(paletteScore);
        Staff* bracketItemOwner = Factory::createStaff(bracketItemOwnerPart);
        paletteScore->appendStaff(bracketItemOwner);
        bracketStaffIdx = bracketItemOwner->idx();
    }

    size_t groupBracketIdx = paletteScore->brackets(bracketStaffIdx).size();
    EditStaffBrackets::setBracketType(paletteScore, bracketStaffIdx, groupBracketIdx, BracketType::GROUP);
    BracketItem* groupBracketItem = paletteScore->brackets(bracketStaffIdx)[groupBracketIdx];

    auto groupBracket = Factory::makeBracket(paletteScore->dummy());
    groupBracket->setBracketItem(groupBracketItem);
    bracketsPalette.appendElement(groupBracket, QT_TRANSLATE_NOOP("palette", "Group bracket"));
}

void PaletteCompat::addNewLineItems(Palette& linesPalette, Score* paletteScore)
{
    bool containsNoteAnchoredLine = false;
    bool containsLeftArrowHead = false;
    bool containsRightArrowHead = false;
    bool containsChordBrackets = false;
    bool containsBoxLine = false;
    for (const PaletteCellPtr& cell : linesPalette.cells()) {
        const ElementPtr element = cell->element;
        if (!element) {
            continue;
        }

        if (element->isActionIcon() && toActionIcon(element.get())->actionType() == ActionIconType::NOTE_ANCHORED_LINE) {
            containsNoteAnchoredLine = true;
        }

        if (element->isTextLineBase() && toTextLineBase(element.get())->endHookType() == HookType::ARROW) {
            containsRightArrowHead = true;
        }

        if (element->isTextLineBase() && toTextLineBase(element.get())->beginHookType() == HookType::ARROW) {
            containsLeftArrowHead = true;
        }

        if (element->isChordBracket()) {
            containsChordBrackets = true;
        }

        if (element->isBoxLine()) {
            containsBoxLine = true;
        }
    }

    if (!containsRightArrowHead) {
        int defaultPosition = std::min(20, linesPalette.cellsCount());
        auto rightArrowLine = Factory::makeTextLine(paletteScore->dummy());
        rightArrowLine->setDiagonal(true);
        rightArrowLine->setEndHookType(HookType::ARROW);
        linesPalette.insertElement(defaultPosition, rightArrowLine, QT_TRANSLATE_NOOP("palette", "Line (right arrowhead)"));
    }

    if (!containsLeftArrowHead) {
        int defaultPosition = std::min(21, linesPalette.cellsCount());
        auto leftArrowLine = Factory::makeTextLine(paletteScore->dummy());
        leftArrowLine->setDiagonal(true);
        leftArrowLine->setBeginHookType(HookType::ARROW);
        linesPalette.insertElement(defaultPosition, leftArrowLine, QT_TRANSLATE_NOOP("palette", "Line (left arrowhead)"));
    }

    if (!containsNoteAnchoredLine) {
        int defaultPosition = std::min(22, linesPalette.cellsCount());
        linesPalette.insertActionIcon(defaultPosition, ActionIconType::NOTE_ANCHORED_LINE, 2);
    }

    if (!containsChordBrackets) {
        int defaultPosition = std::min(27, linesPalette.cellsCount());
        addChordBrackets(linesPalette, paletteScore, defaultPosition);
    }

    if (!containsBoxLine) {
        auto boxLine = Factory::makeBoxLine(paletteScore->dummy());
        linesPalette.appendElement(boxLine, QT_TRANSLATE_NOOP("palette", "Box (staff-attached)"));
    }
}

void PaletteCompat::addNewFretboardDiagramItems(Palette& fretboardDiagramPalette, engraving::Score* paletteScore)
{
    bool containsBlankItem = false;
    for (const PaletteCellPtr& cell : fretboardDiagramPalette.cells()) {
        const ElementPtr element = cell->element;
        if (!element || !element->isFretDiagram()) {
            continue;
        }

        FretDiagram* fretDiagram = toFretDiagram(element.get());
        if (!fretDiagram->harmony() || fretDiagram->harmony()->harmonyName().empty()) {
            containsBlankItem = true;
            break;
        }
    }

    if (!containsBlankItem) {
        auto fret = Factory::makeFretDiagram(paletteScore->dummy());
        fret->clear();
        fretboardDiagramPalette.insertElement(0, fret, muse::TranslatableString("palette", "Blank"));
    }
}

void PaletteCompat::addNewRepeatItems(Palette& repeatPalette, engraving::Score* paletteScore)
{
    bool containsToCodaSym = false;
    for (const PaletteCellPtr& cell : repeatPalette.cells()) {
        const ElementPtr element = cell->element;
        if (!element) {
            continue;
        }

        if (element->isMarker() && toMarker(element.get())->markerType() == MarkerType::TOCODASYM) {
            containsToCodaSym = true;
        }
    }

    if (!containsToCodaSym) {
        auto marker = Factory::makeMarker(paletteScore->dummy());
        marker->setMarkerType(MarkerType::TOCODASYM);
        marker->styleChanged();
        repeatPalette.insertElement(5, marker, TConv::userName(MarkerType::TOCODASYM));
    }
}

void PaletteCompat::addNewLayoutItems(Palette& layoutPalette, engraving::Score* paletteScore)
{
    bool containsFFrame = false;
    bool containsLock = false;
    bool containsNoBreak = false;
    bool containsStaveSharingChange = false;
    bool containsResetStaveSharingChange = false;
    for (const PaletteCellPtr& cell : layoutPalette.cells()) {
        const ElementPtr element = cell->element;
        if (!element) {
            continue;
        }

        if (element->isActionIcon() && toActionIcon(element.get())->actionType() == ActionIconType::FFRAME) {
            containsFFrame = true;
        }
        if (element->isActionIcon() && toActionIcon(element.get())->actionType() == ActionIconType::PAGE_LOCK) {
            containsLock = true;
        }
        if (element->isLayoutBreak() && toLayoutBreak(element.get())->layoutBreakType() == LayoutBreakType::NOBREAK) {
            containsNoBreak = true;
        }
        if (element->isActionIcon() && toActionIcon(element.get())->actionType() == ActionIconType::STAVE_SHARING_CHANGE) {
            containsStaveSharingChange = true;
        }
        if (element->isActionIcon() && toActionIcon(element.get())->actionType() == ActionIconType::RESET_STAVE_SHARING_CHANGE) {
            containsResetStaveSharingChange = true;
        }
    }

    if (!containsFFrame) {
        int defaultPosition = std::min(10, layoutPalette.cellsCount());
        layoutPalette.insertActionIcon(defaultPosition, ActionIconType::FFRAME, COMPAT_FRAME_MAG);
    }

    if (!containsNoBreak) {
        int defaultPosition = std::min(3, layoutPalette.cellsCount());
        auto lb = Factory::makeLayoutBreak(paletteScore->dummy());
        lb->setLayoutBreakType(LayoutBreakType::NOBREAK);
        layoutPalette.insertElement(defaultPosition, lb, TConv::userName(LayoutBreakType::NOBREAK));
    }

    if (!containsLock) {
        int defaultPosition = std::min(5, layoutPalette.cellsCount());
        layoutPalette.insertActionIcon(defaultPosition, ActionIconType::PAGE_LOCK);
    }

    if (!containsStaveSharingChange) {
        int defaultPosition = std::min(15, layoutPalette.cellsCount());
        layoutPalette.insertActionIcon(defaultPosition, ActionIconType::STAVE_SHARING_CHANGE);
    }

    if (!containsResetStaveSharingChange) {
        int defaultPosition = std::min(16, layoutPalette.cellsCount());
        layoutPalette.insertActionIcon(defaultPosition, ActionIconType::RESET_STAVE_SHARING_CHANGE);
    }
}

void PaletteCompat::addNewKeyboardItems(Palette& keyPalette, engraving::Score* paletteScore)
{
    bool containsChordBrackets = false;
    for (const PaletteCellPtr& cell : keyPalette.cells()) {
        if (cell->element && cell->element->isChordBracket()) {
            containsChordBrackets = true;
        }
    }

    if (!containsChordBrackets) {
        addChordBrackets(keyPalette, paletteScore);
    }
}

void PaletteCompat::migrateLegacyParenthesisActionIcons(Palette& palette, engraving::Score* paletteScore)
{
    const ElementType targetType = Palette::parenthesisTargetTypeForPaletteType(palette.type());
    if (targetType == ElementType::INVALID) {
        return;
    }

    const char* parenName = PaletteCell::parenthesisCellName(targetType, ParenthesisStyle::PARENTHESIS, ParenthesesMode::BOTH);
    const char* bracketName = PaletteCell::parenthesisCellName(targetType, ParenthesisStyle::BRACKET, ParenthesesMode::BOTH);

    bool replacedLegacyIcon = false;
    bool hasBracketProto = false;

    for (const PaletteCellPtr& cell : palette.cells()) {
        const ElementPtr element = cell ? cell->element : nullptr;
        if (!element) {
            continue;
        }
        if (element->isParenthesis() && toParenthesis(element.get())->parenthesisStyle() == ParenthesisStyle::BRACKET) {
            hasBracketProto = true;
            continue;
        }
        if (!element->isActionIcon()) {
            continue;
        }

        const ActionIconType actionType = toActionIcon(element.get())->actionType();
        if (actionType == ActionIconType::PARENTHESES) {
            cell->element = PaletteCell::makeParenthesisPrototype(paletteScore, ParenthesisStyle::PARENTHESIS, ParenthesesMode::BOTH,
                                                                  targetType);
            cell->name = parenName;
            replacedLegacyIcon = true;
        } else if (actionType == ActionIconType::BRACKETS) {
            cell->element = PaletteCell::makeParenthesisPrototype(paletteScore, ParenthesisStyle::BRACKET, ParenthesesMode::BOTH,
                                                                  targetType);
            cell->name = bracketName;
            replacedLegacyIcon = true;
            hasBracketProto = true;
        }
    }

    // Legacy Noteheads palette only had a parentheses action icon; append the matching square-bracket prototype
    if (replacedLegacyIcon && !hasBracketProto) {
        palette.appendElement(
            PaletteCell::makeParenthesisPrototype(paletteScore, ParenthesisStyle::BRACKET, ParenthesesMode::BOTH, targetType),
            bracketName);
    }
}

void PaletteCompat::addChordBrackets(Palette& palette, engraving::Score* paletteScore, size_t position)
{
    std::array<QString, 3> names = { QT_TRANSLATE_NOOP("palette", "Chord bracket"),
                                     QT_TRANSLATE_NOOP("palette", "Chord bracket (play with left hand)"),
                                     QT_TRANSLATE_NOOP("palette", "Chord bracket (play with right hand)") };
    for (int i = 0; i < 3; ++i) {
        DirectionV hookPos = DirectionV(i);
        auto c = Factory::makeChordBracket(paletteScore->dummy());
        c->setProperty(Pid::BRACKET_HOOK_POS, hookPos);
        if (position != muse::nidx) {
            palette.insertElement(position + i, c, names[i]);
        } else {
            palette.appendElement(c, names[i]);
        }
    }
}

void PaletteCompat::removeOldItems(Palette& palette)
{
    std::vector<PaletteCellPtr> cellsToRemove;

    for (const PaletteCellPtr& cell : palette.cells()) {
        const ElementPtr element = cell->element;
        if (!element) {
            continue;
        }

        if (element->isBend()) {
            cellsToRemove.emplace_back(cell);
        }

        if (element->isTremoloBar()) {
            cellsToRemove.emplace_back(cell);
        }

        if (element->isArticulation() && toArticulation(element.get())->isLaissezVib()) {
            cellsToRemove.emplace_back(cell);
        }

        if (element->isArpeggio() && toArpeggio(element.get())->arpeggioType() == ArpeggioType::BRACKET) {
            cellsToRemove.emplace_back(cell);
        }

        if (element->isHairpin() && toHairpin(element.get())->beginText() == u"<sym>dynamicMezzo</sym><sym>dynamicForte</sym>") {
            cellsToRemove.emplace_back(cell);
        }
        if (element->isCapo()) {
            cellsToRemove.emplace_back(cell);
        }
        if (element->isStringTunings()) {
            cellsToRemove.emplace_back(cell);
        }
    }

    palette.removeCells(cellsToRemove);
}
