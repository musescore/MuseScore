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

#include <memory>
#include <optional>
#include <vector>

#include "draw/types/geometry.h"
#include "global/io/path.h"
#include "global/types/flags.h"
#include "global/types/string.h"

#include "engraving/editing/editdata.h"
#include "engraving/infrastructure/imimedata.h"

//! NOTE The events of the notation view. The view of the platform (Qt, web, ...) converts its native events to these ones,
//! so the logic of the view does not depend on the toolkit. The values of keys, modifiers and buttons are the same as in Qt.
//! The positions are in the view coordinates (pixels)
namespace mu::notation {
using MouseButton = engraving::MouseButton;
using MouseButtons = engraving::MouseButtons;
using KeyboardModifiers = engraving::KeyboardModifiers;
using KeyboardKey = engraving::KeyboardKey;

using enum engraving::MouseButton;
using enum engraving::KeyboardModifier;
using engraving::TextEditingControlModifier;

class ViewEvent
{
public:
    bool isAccepted() const { return m_accepted; }
    void setAccepted(bool accepted) { m_accepted = accepted; }
    void accept() { m_accepted = true; }
    void ignore() { m_accepted = false; }

private:
    bool m_accepted = false;
};

struct KeyEvent : public ViewEvent
{
    enum class Type {
        Press,
        Release
    };

    Type type = Type::Press;
    int key = 0; // KeyboardKey or a character code
    KeyboardModifiers modifiers;
    muse::String text;
    bool isAutoRepeat = false;
};

//! NOTE Input method (IME) event: the text being composed and the text to be committed
struct InputMethodEvent : public ViewEvent
{
    muse::String commitString;
    muse::String preeditString;

    //! The part of the text around the cursor that is replaced by the commit string:
    //! the start is relative to the cursor (may be negative), the zero length means the insertion
    int replacementStart = 0;
    int replacementLength = 0;
};

struct PointerEvent : public ViewEvent
{
    enum class Type {
        Press,
        Move,
        Release,
        DoubleClick,
        Cancel // the platform took the pointer away (e.g. a touch became a system gesture): stop the current action
    };

    enum class Device {
        Mouse,
        Touch,
        Pen
    };

    Type type = Type::Press;
    Device device = Device::Mouse;
    int pointerId = 0;
    muse::PointF position;
    MouseButton button = NoButton; // the button that caused the event
    MouseButtons buttons; // the buttons that are pressed
    KeyboardModifiers modifiers;
};

struct HoverEvent : public ViewEvent
{
    muse::PointF position;
    muse::PointF oldPosition;
    KeyboardModifiers modifiers;
};

struct WheelEvent : public ViewEvent
{
    //! NOTE The same as in Qt: the delta of a mouse wheel is 120 per step
    static constexpr int DefaultDeltasPerStep = 120;

    muse::PointF position;
    muse::Point pixelDelta; // zero if the device doesn't provide it
    muse::Point angleDelta; // in the eighths of a degree
    KeyboardModifiers modifiers;
};

//! NOTE Zoom gesture (pinch on a touch screen or a touchpad).
//! The platform recognizes the gesture, the view only applies it
struct PinchEvent : public ViewEvent
{
    enum class Type {
        Begin,
        Update,
        End
    };

    Type type = Type::Update;
    muse::PointF position; // the center of the gesture
    double scaleFactor = 1.0; // relative to the previous event of the gesture
    KeyboardModifiers modifiers;
};

struct ContextMenuEvent : public ViewEvent
{
    enum class Reason {
        Mouse,
        Keyboard,
        Other
    };

    Reason reason = Reason::Mouse;
    std::optional<muse::PointF> position; // empty: the receiver chooses the position (e.g. at the selection)
    KeyboardModifiers modifiers;
};

//! NOTE The values are the same as in Qt
enum class DropAction {
    Ignore = 0,
    Copy = 1,
    Move = 2
};
DECLARE_FLAGS(DropActions, DropAction)
DECLARE_OPERATORS_FOR_FLAGS(DropActions)

//! NOTE The event of a drag that is over the view, and of the drop.
//! The receiver accepts or ignores the event and sets the drop action.
struct DragDropEvent : public ViewEvent
{
    muse::PointF position;
    KeyboardModifiers modifiers;

    std::shared_ptr<engraving::IMimeData> mimeData; // the formats that the receiver asked for
    std::vector<muse::io::path_t> localFiles;

    DropActions possibleActions = DropActions(DropAction::Copy) | DropAction::Move;
    DropAction dropAction = DropAction::Copy;
    bool isFromThisView = false;

    void setDropAction(DropAction action)
    {
        //! NOTE Ignore is always possible, it is not a flag of possibleActions
        if (action == DropAction::Ignore || (possibleActions & action)) {
            dropAction = action;
        }
    }
};
}
