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
#pragma once

#include "engraving/types/types.h"

namespace mu::engraving {
class EngravingItem;
}

//! NOTE The popups that edit the elements of the score. The view decides when a popup is open,
//! the platform shows it. The values are the same as in AbstractElementPopupModel::PopupModelType
namespace mu::notation {
enum class ElementPopupType {
    Undefined = -1,
    HarpDiagram,
    Capo,
    StringTunings,
    SoundFlag,
    StaffVisibility,
    Dynamic,
    Text,
    PartialTie,
    ShadowNote,
    StaveSharingChange
};

ElementPopupType elementPopupType(engraving::ElementType elementType);

//! NOTE The first element type (in the order of ElementType) that has the popup, INVALID if there is no one
engraving::ElementType firstElementTypeOfPopup(ElementPopupType popupType);

//! NOTE The popup that opens when the element is selected
bool hasElementEditPopup(const engraving::EngravingItem* element);

//! NOTE The popup that opens when a text is selected during the text editing
bool hasTextStylePopup(const engraving::EngravingItem* element);

bool canOpenPartialTiePopup(const engraving::EngravingItem* element);
bool canOpenShadowNotePopup(const engraving::EngravingItem* element);
}
