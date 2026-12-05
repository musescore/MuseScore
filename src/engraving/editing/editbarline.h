/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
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

#include "../types/types.h"

namespace mu::engraving {
class BarLine;
class Score;
class Transaction;

class EditBarLine
{
public:
    /// Changes the type of bl, or of the barlines at its position in all staves. Repeat types become the repeat
    /// properties of the measures around the barline; with replace, the opposite repeat there is removed
    static void undoChangeBarLineType(Transaction& tx, Score* score, BarLine* bl, BarLineType barType, bool allStaves,
                                      bool replace = false);
};
}
