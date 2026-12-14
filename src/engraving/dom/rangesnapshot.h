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

#include "../types/fraction.h"
#include "../types/types.h"

namespace mu::engraving {
//! The extent of a range selection, kept so that a list selection made from it can be turned back into the range
struct RangeSnapshot {
    Fraction tick1;
    Fraction tick2;
    staff_idx_t staffStart = 0;
    staff_idx_t staffEnd = 0;
    //! Set for the range of a list selection: where the listed elements started when it was stored
    std::optional<Fraction> listStart;
};
}
