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

#include <optional>

#include "draw/types/geometry.h"
#include "engraving/types/types.h"

#include "elementpopuptypes.h"
#include "inotationview.h"
#include "outgoingdrag.h"
#include "viewcursor.h"

namespace mu::notation {
//! NOTE The scene of the notation: it has the view (INotationView) and the UI of the host for the editing
//! (the cursor, the dragging out of the view, the context menu, the search, the popups of the elements).
class INotationSceneController;
class INotationScene
{
public:
    virtual ~INotationScene() = default;

    virtual INotationSceneController* sceneController() const = 0;
    //! NOTE The view of the scene: the score on the screen, its matrix and its painting
    virtual INotationView* view() const = 0;

    virtual void setSceneSize(const muse::SizeF& size) = 0;
    virtual muse::SizeF sceneSize() const = 0;

    virtual void setViewCursor(ViewCursor cursor) = 0;

    //! NOTE The position of the pointer in the view
    virtual muse::PointF pointerPosition() const = 0;
    //! NOTE The view receives the hover events also outside the note input (e.g. while scrubbing)
    virtual void setHoverTrackingEnabled(bool enabled) = 0;

    virtual void startOutgoingDrag(const OutgoingDrag& drag, const muse::PointF& hotSpot) = 0;
    virtual bool isOutgoingDragStarted() const = 0;
    virtual void endOutgoingDrag() = 0;

    //! NOTE No position: the scene chooses it (the center of the view)
    virtual void showElementContextMenu(engraving::ElementType elementType, const std::optional<muse::PointF>& viewPos) = 0;
    virtual bool selectAutomationPointAt(const muse::PointF& viewPos) = 0;
    virtual void showAutomationPointContextMenu(const muse::PointF& viewPos) = 0;
    virtual void hideContextMenu() = 0;

    virtual void showSearch() = 0;

    virtual void showElementPopup(engraving::ElementType elementType) = 0;
    //! NOTE Hides the open popup if it has the type, or any open popup if the type is Undefined
    virtual void hideElementPopup(ElementPopupType popupType = ElementPopupType::Undefined) = 0;
    virtual void toggleElementPopup(engraving::ElementType elementType) = 0;
    virtual bool isElementPopupOpen(ElementPopupType popupType) const = 0;
};
}
