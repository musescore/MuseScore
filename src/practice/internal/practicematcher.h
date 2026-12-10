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

#include <chrono>
#include <cstdint>
#include <vector>

namespace mu::practice {
class PracticeMatcher
{
public:
    using TimePoint = std::chrono::steady_clock::time_point;

    enum class Result {
        InvalidTarget,
        UnexpectedPitch,
        DuplicatePitch,
        TooEarly,
        TooLate,
        Partial,
        Complete
    };

    void setTarget(std::vector<int> pitches, int64_t earlyTick, int64_t lateTick,
                   std::chrono::milliseconds chordWindow);
    Result observe(int pitch, int64_t inputTick, TimePoint arrivalTime);
    void reset();

    const std::vector<int>& receivedPitches() const;

private:
    std::vector<int> m_targetPitches;
    std::vector<int> m_receivedPitches;
    int64_t m_earlyTick = 0;
    int64_t m_lateTick = 0;
    std::chrono::milliseconds m_chordWindow { 0 };
    TimePoint m_firstPitchTime {};
};
}
