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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include <optional>

#include "draw/types/geometry.h"

#include "viewtypes.h"

namespace mu::notation {
//! NOTE The input of the scene: what a click, a drag, a key, a drop... means for the notation.
//! The host converts the events of its platform and passes them here
class INotationSceneInputController
{
public:
    virtual ~INotationSceneInputController() = default;

    virtual bool readonly() const = 0;
    virtual void setReadonly(bool readonly) = 0;

    //! NOTE Passes the event to the handler of its type, Cancel stops the current action
    virtual void pointerEvent(const PointerEvent& event) = 0;
    virtual void mousePressEvent(const PointerEvent& event) = 0;
    virtual void mouseMoveEvent(const PointerEvent& event) = 0;
    virtual void mouseReleaseEvent(const PointerEvent& event) = 0;
    virtual void mouseDoubleClickEvent(const PointerEvent& event) = 0;
    virtual void hoverMoveEvent(const HoverEvent& event) = 0;
    virtual void hoverLeaveEvent(const HoverEvent& event) = 0;
    virtual void wheelEvent(const WheelEvent& event) = 0;
    virtual void pinchEvent(PinchEvent& event) = 0;
    virtual bool shortcutOverrideEvent(const KeyEvent& event) = 0;
    virtual void keyEvent(KeyEvent& event) = 0;
    virtual void keyPressEvent(KeyEvent& event) = 0;
    virtual void keyReleaseEvent(KeyEvent& event) = 0;
    virtual void inputMethodEvent(InputMethodEvent& event) = 0;
    virtual void contextMenuEvent(ContextMenuEvent& event) = 0;
    virtual void dragEnterEvent(DragDropEvent& event) = 0;
    virtual void dragLeaveEvent() = 0;
    virtual void dragMoveEvent(DragDropEvent& event) = 0;
    virtual void dropEvent(DragDropEvent& event) = 0;

    //! The cursor of the edited text in the view coordinates, if the text is being edited
    virtual std::optional<muse::RectF> textCursorRect() const = 0;
};
}
