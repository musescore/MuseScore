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

#include "modularity/imoduleinterface.h"

namespace mu::notation {
//! NOTE The settings of the platform that the notation view depends on.
class IPlatformUiSettings : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(IPlatformUiSettings)

public:
    virtual ~IPlatformUiSettings() = default;

    virtual int doubleClickIntervalMs() const = 0;

    //! NOTE The full period of the text cursor blinking, 0 if the blinking is disabled
    virtual int cursorFlashTimeMs() const = 0;
};
}
