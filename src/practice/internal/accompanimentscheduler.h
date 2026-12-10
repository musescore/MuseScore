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

#include <cstddef>
#include <vector>

namespace mu::practice {
class AccompanimentScheduler
{
public:
    struct Event {
        double onsetSeconds = 0.0;
        std::size_t id = 0;
    };

    bool setEvents(std::vector<Event> events);
    void reset();
    std::vector<std::size_t> releaseBefore(double exclusiveStopSeconds);
    bool empty() const;

private:
    std::vector<Event> m_events;
    std::size_t m_nextEvent = 0;
};
}
