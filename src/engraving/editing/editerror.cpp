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

#include "editerror.h"

using namespace mu::engraving;

static const std::string WARNING_KEY = "editWarning";

muse::Ret mu::engraving::make_ok_with_warning(const muse::RetCode& warning)
{
    muse::Ret ret = muse::make_ok();
    ret.setData(WARNING_KEY, std::optional<muse::RetCode>(warning));
    return ret;
}

std::optional<muse::RetCode> mu::engraving::warningFromRet(const muse::Ret& ret)
{
    return ret.data<std::optional<muse::RetCode> >(WARNING_KEY, std::nullopt);
}
