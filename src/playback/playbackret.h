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

#include "global/types/ret.h"

namespace mu::playback {
ret_decl NotInitedRet = muse::Ret(muse::RetCode("playback/not-inited"),
                                  muse::TranslatableString("playback", "Not initialized, try again later"));

ret_decl NotProjectOpenedRet = muse::Ret(muse::RetCode("playback/project-not-opened"),
                                         muse::TranslatableString("playback", "Project is not opened"));

ret_decl ProjectIsEmptyRet = muse::Ret(muse::RetCode("playback/project-is-empty"),
                                       muse::TranslatableString("playback", "Project is empty"));

ret_decl ProjectIsNotLoadedRet = muse::Ret(muse::RetCode("playback/project-is-not-loaded"),
                                           muse::TranslatableString("playback", "Project is not loaded, try again later"));

ret_decl EditingElementRet = muse::Ret(muse::RetCode("playback/editing-element"),
                                       muse::TranslatableString("playback", "Finish editing the element first"));

ret_decl NoSelectionRet = muse::Ret(muse::RetCode("playback/no-selection"),
                                    muse::TranslatableString("playback", "Nothing is selected"));
}
