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

namespace mu::practice {
class PracticeClock
{
public:
    using TimePoint = std::chrono::steady_clock::time_point;

    enum class State {
        Stopped,
        Running,
        Waiting,
        Paused
    };

    bool start(double positionSeconds, TimePoint now);
    double advance(TimePoint now);
    double positionAt(TimePoint now) const;
    bool advanceTo(double positionSeconds, TimePoint now);
    bool holdAt(double positionSeconds, TimePoint now);
    bool release(TimePoint now);
    bool pause(TimePoint now);
    bool resume(TimePoint now);
    bool stop();
    bool setSpeed(double speed, TimePoint now);

    State state() const;
    double positionSeconds() const;
    double speed() const;

private:
    State m_state = State::Stopped;
    State m_stateBeforePause = State::Running;
    double m_positionSeconds = 0.0;
    double m_speed = 1.0;
    TimePoint m_lastUpdate;
};
}
