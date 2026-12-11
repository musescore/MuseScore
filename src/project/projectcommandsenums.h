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

#include "rcommand/enumcontract.h"

namespace mu::project {
template<typename E, std::size_t N>
using EnumTable = muse::rcommand::EnumTable<E, N>;

enum class SaveKind {
    Save,
    As,
    At,
    Copy,
    Selection,
    Cloud,
};

struct SaveKindContract {
    static constexpr EnumTable<SaveKind, 6> table { {
        { "save", SaveKind::Save, "save" },
        { "as", SaveKind::As, "save as" },
        { "at", SaveKind::At, "save at" },
        { "copy", SaveKind::Copy, "save a copy" },
        { "selection", SaveKind::Selection, "save selection" },
        { "cloud", SaveKind::Cloud, "save to cloud" },
    } };
};
}

namespace muse::rcommand {
DECLARE_ENUM_CONTRACT(mu::project::SaveKindContract);
}
