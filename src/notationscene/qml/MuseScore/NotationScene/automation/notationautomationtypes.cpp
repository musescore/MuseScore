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

#include "notationautomationtypes.h"

#include "engraving/dom/measure.h"
#include "engraving/dom/system.h"

#include "log.h"

using namespace mu::notation;

bool PolylineKey::isValid() const
{
    return system && !system->measures().empty() && staffIdx != muse::nidx && startTick != -1;
}

bool PolylineKey::operator==(const PolylineKey& k) const
{
    IF_ASSERT_FAILED(isValid() && k.isValid()) {
        return false;
    }
    return system == k.system && staffIdx == k.staffIdx && startTick == k.startTick;
}

bool PolylineKey::operator<(const PolylineKey& k) const
{
    IF_ASSERT_FAILED(isValid() && k.isValid()) {
        return false;
    }
    if (system != k.system) {
        // On different systems...
        return system->first()->measureBaseIndex() < k.system->first()->measureBaseIndex();
    }
    if (staffIdx != k.staffIdx) {
        // On different staves...
        return staffIdx < k.staffIdx;
    }
    // On same staff...
    return startTick < k.startTick;
}
