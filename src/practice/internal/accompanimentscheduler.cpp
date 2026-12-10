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
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#include "accompanimentscheduler.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace mu::practice;

bool AccompanimentScheduler::setEvents(std::vector<Event> events)
{
    if (std::any_of(events.begin(), events.end(), [](const Event& event) {
        return !std::isfinite(event.onsetSeconds) || event.onsetSeconds < 0.0;
    })) {
        return false;
    }

    std::stable_sort(events.begin(), events.end(), [](const Event& lhs, const Event& rhs) {
        return lhs.onsetSeconds < rhs.onsetSeconds;
    });
    m_events = std::move(events);
    m_nextEvent = 0;
    return true;
}

void AccompanimentScheduler::reset()
{
    m_nextEvent = 0;
}

std::vector<std::size_t> AccompanimentScheduler::releaseBefore(double exclusiveStopSeconds)
{
    std::vector<std::size_t> released;
    if (!std::isfinite(exclusiveStopSeconds)) {
        return released;
    }

    while (m_nextEvent < m_events.size() && m_events[m_nextEvent].onsetSeconds < exclusiveStopSeconds) {
        released.push_back(m_events[m_nextEvent].id);
        ++m_nextEvent;
    }
    return released;
}

bool AccompanimentScheduler::empty() const
{
    return m_nextEvent >= m_events.size();
}
