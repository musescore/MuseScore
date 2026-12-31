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

#include "global/types/retcode.h"

namespace mu::playback {
inline constexpr muse::RetCode NotInitedCode("playback/not-inited");
inline constexpr muse::RetCode NotProjectOpenedCode("playback/project-not-opened");
inline constexpr muse::RetCode ProjectIsEmptyCode("playback/project-is-empty");
inline constexpr muse::RetCode ProjectIsNotLoadedCode("playback/project-is-not-loaded");
inline constexpr muse::RetCode EditingElementCode("playback/editing-element");
inline constexpr muse::RetCode NoSelectionCode("playback/no-selection");
inline constexpr muse::RetCode OnlineSoundsProcessingErrorCode("playback/online-sounds-processing-error");
}
