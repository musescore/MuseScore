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

#include <gtest/gtest.h>

#include "engraving/editing/editerror.h"

using namespace mu::engraving;

TEST(Engraving_EditErrorTests, MakeOkWithWarning_IsSuccessfulAndCarriesTheWarning)
{
    const muse::Ret ret = make_ok_with_warning(TransposeNoFretDiagramCode);

    EXPECT_TRUE(ret);
    EXPECT_EQ(warningFromRet(ret), TransposeNoFretDiagramCode);
}

TEST(Engraving_EditErrorTests, WarningFromRet_OtherRet_HasNoWarning)
{
    EXPECT_EQ(warningFromRet(muse::make_ok()), std::nullopt);
    EXPECT_EQ(warningFromRet(muse::Ret(NoNoteSelectedCode)), std::nullopt);
}
