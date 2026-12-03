/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */
#include "elementpopuptypes.h"

#include <unordered_map>

#include "engraving/dom/engravingitem.h"
#include "engraving/dom/partialtie.h"
#include "engraving/dom/shadownote.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/tie.h"
#include "engraving/dom/tiejumppointlist.h"

using namespace mu::engraving;

namespace mu::notation {
static const std::unordered_map<ElementType, ElementPopupType> ELEMENT_POPUP_TYPES = {
    { ElementType::HARP_DIAGRAM, ElementPopupType::HarpDiagram },
    { ElementType::CAPO, ElementPopupType::Capo },
    { ElementType::STRING_TUNINGS, ElementPopupType::StringTunings },
    { ElementType::SOUND_FLAG, ElementPopupType::SoundFlag },
    { ElementType::STAFF_VISIBILITY_INDICATOR, ElementPopupType::StaffVisibility },
    { ElementType::DYNAMIC, ElementPopupType::Dynamic },
    { ElementType::TEXT, ElementPopupType::Text },
    { ElementType::STAFF_TEXT, ElementPopupType::Text },
    { ElementType::SYSTEM_TEXT, ElementPopupType::Text },
    { ElementType::EXPRESSION, ElementPopupType::Text },
    { ElementType::PLAYTECH_ANNOTATION, ElementPopupType::Text },
    { ElementType::REHEARSAL_MARK, ElementPopupType::Text },
    { ElementType::INSTRUMENT_CHANGE, ElementPopupType::Text },
    { ElementType::FINGERING, ElementPopupType::Text },
    { ElementType::STICKING, ElementPopupType::Text },
    { ElementType::LYRICS, ElementPopupType::Text },
    { ElementType::FIGURED_BASS, ElementPopupType::Text },
    { ElementType::TEMPO_TEXT, ElementPopupType::Text },
    { ElementType::PLAY_COUNT_TEXT, ElementPopupType::Text },
    { ElementType::TIE_SEGMENT, ElementPopupType::PartialTie },
    { ElementType::PARTIAL_TIE_SEGMENT, ElementPopupType::PartialTie },
    { ElementType::SHADOW_NOTE, ElementPopupType::ShadowNote },
    { ElementType::STAVE_SHARING_CHANGE, ElementPopupType::StaveSharingChange },
};

ElementPopupType elementPopupType(ElementType elementType)
{
    auto it = ELEMENT_POPUP_TYPES.find(elementType);
    return it != ELEMENT_POPUP_TYPES.end() ? it->second : ElementPopupType::Undefined;
}

ElementType firstElementTypeOfPopup(ElementPopupType popupType)
{
    ElementType result = ElementType::INVALID;
    for (const auto& [elementType, type] : ELEMENT_POPUP_TYPES) {
        if (type == popupType && (result == ElementType::INVALID || elementType < result)) {
            result = elementType;
        }
    }

    return result;
}

bool hasElementEditPopup(const EngravingItem* element)
{
    if (!element) {
        return false;
    }

    const ElementPopupType type = elementPopupType(element->type());
    if (type == ElementPopupType::Undefined) {
        return false;
    }

    if (type == ElementPopupType::Text) {
        // Text style popup is only opened when making a selection during text editing
        return false;
    }

    switch (type) {
    case ElementPopupType::PartialTie:
        return canOpenPartialTiePopup(element);
    case ElementPopupType::ShadowNote:
        return canOpenShadowNotePopup(element);
    default:
        return true;
    }
}

bool hasTextStylePopup(const EngravingItem* element)
{
    if (!element) {
        return false;
    }

    return elementPopupType(element->type()) == ElementPopupType::Text;
}

bool canOpenPartialTiePopup(const EngravingItem* element)
{
    if (!element->isTieSegment()) {
        return false;
    }

    Tie* tieItem = toTieSegment(element)->tie();
    if (!tieItem) {
        return false;
    }
    tieItem->updatePossibleJumpPoints();
    if (!tieItem->tieJumpPoints()) {
        return false;
    }

    if (tieItem->tieJumpPoints()->size() < 2) {
        return false;
    }

    return tieItem->isPartialTie() ? toPartialTie(tieItem)->isOutgoing() : true;
}

bool canOpenShadowNotePopup(const EngravingItem* element)
{
    if (!element || !element->isShadowNote() || !element->visible()) {
        return false;
    }

    if (element->staff() && element->staff()->isDrumStaff(element->tick())) {
        // Can open with PERCUSSON_CONTENT type
        return true;
    }

    return false;
}
}
