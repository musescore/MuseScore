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

#include "types/string.h"

#include "engraving/editing/editdata.h"

namespace mu::notation {
//! NOTE The key input of editing an element. It is the data of the domain,
//! the view converts its key events to it
struct EditKeyInput {
    int key = 0; // engraving::KeyboardKey or a character code
    engraving::KeyboardModifiers modifiers;
    muse::String text;
    bool isRelease = false;
};

//! NOTE The input of editing a text: the text that is being composed and the text to be committed
struct EditTextInput {
    muse::String commitString;
    muse::String preeditString;
};
}
