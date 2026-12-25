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

#include "notationautomationutils.h"

#include "translation.h"

using namespace muse;

namespace mu::notation {
TranslatableString NotationAutomationUtils::laneTitle(AutomationLane lane)
{
    switch (lane) {
    case AutomationLane::Dynamics: return TranslatableString("notation/automation", "Dynamics");
    case AutomationLane::Tempo: return TranslatableString("notation/automation", "Tempo");
    case AutomationLane::Volume: return TranslatableString("notation/automation", "Volume");
    case AutomationLane::Pan: return TranslatableString("notation/automation", "Pan");
    case AutomationLane::MasterVolume: return TranslatableString("notation/automation", "Master volume");
    case AutomationLane::MasterPan: return TranslatableString("notation/automation", "Master pan");
    }
    return TranslatableString();
}
}
