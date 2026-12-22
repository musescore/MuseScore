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

#include <array>
#include <cstddef>
#include <vector>

#include "mpe/events.h"

#include "../../dom/pitchspelling.h"

namespace mu::engraving {
class SoundingPitchesCache
{
public:
    void clear();
    void add(const muse::mpe::PlaybackEventsMap& events);
    void finalize();

    PitchSet pitchesAt(muse::mpe::timestamp_t timestamp) const;

private:
    struct Interval
    {
        muse::mpe::timestamp_t start = 0;
        muse::mpe::timestamp_t end = 0;
        bool openEnded = false;
    };

    struct ChangePoint
    {
        muse::mpe::timestamp_t time = 0;
        PitchSet pitches;
    };

    std::array<std::vector<Interval>, MAX_PITCH + 1> m_intervals;
    std::vector<ChangePoint> m_timeline;
};
}
