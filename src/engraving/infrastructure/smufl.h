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
#pragma once

#include <array>
#include <map>
#include <utility>

#include "types/string.h"

#include "../types/symid.h"

namespace mu::engraving {
class Smufl
{
public:

    static bool init();

    struct Code {
        char32_t smuflCode = 0;
        char32_t musicSymBlockCode = 0;

        bool isValid() const { return smuflCode != 0 || musicSymBlockCode != 0; }
    };

    static const Code code(SymId id);
    static char32_t smuflCode(SymId id);

    static const std::map<muse::String, std::vector<SymId> >& smuflRanges();
    static constexpr const char* SMUFL_ALL_SYMBOLS = "All symbols";

    // Regular noteheads and their oversized alternates
    static constexpr std::array<std::pair<SymId, SymId>, 5> OVERSIZED_NOTEHEADS { {
        { SymId::noteheadBlack, SymId::noteheadBlackOversized },
        { SymId::noteheadHalf, SymId::noteheadHalfOversized },
        { SymId::noteheadWhole, SymId::noteheadWholeOversized },
        { SymId::noteheadDoubleWhole, SymId::noteheadDoubleWholeOversized },
        { SymId::noteheadDoubleWholeSquare, SymId::noteheadDoubleWholeSquareOversized },
    } };

private:

    static bool loadGlyphNamesJson();
    static std::map<muse::String, std::vector<SymId> > readSmuflRangesJson();

    static std::array<Code, size_t(SymId::lastSym) + 1> s_symIdCodes;
};
}
