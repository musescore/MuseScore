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
#include "practiceclock.h"

#include <algorithm>
#include <cmath>

using namespace mu::practice;

bool PracticeClock::start(double positionSeconds, TimePoint now)
{
    if (!std::isfinite(positionSeconds) || positionSeconds < 0.0) {
        return false;
    }

    m_positionSeconds = positionSeconds;
    m_lastUpdate = now;
    m_state = State::Running;
    return true;
}

double PracticeClock::advance(TimePoint now)
{
    if (m_state == State::Running && now > m_lastUpdate) {
        m_positionSeconds = positionAt(now);
        m_lastUpdate = now;
    }

    return m_positionSeconds;
}

bool PracticeClock::advanceTo(double positionSeconds, TimePoint now)
{
    if ((m_state != State::Running && m_state != State::Waiting)
        || !std::isfinite(positionSeconds) || positionSeconds < 0.0) {
        return false;
    }

    if (m_state == State::Running) {
        m_positionSeconds = positionAt(now);
    }
    m_positionSeconds = std::max(m_positionSeconds, positionSeconds);
    m_lastUpdate = now;
    return true;
}

bool PracticeClock::holdAt(double positionSeconds, TimePoint now)
{
    if (m_state != State::Running || !std::isfinite(positionSeconds) || positionSeconds < 0.0) {
        return false;
    }

    m_positionSeconds = std::min(positionAt(now), positionSeconds);
    m_lastUpdate = now;
    m_state = State::Waiting;
    return true;
}

bool PracticeClock::release(TimePoint now)
{
    if (m_state != State::Waiting) {
        return false;
    }

    m_lastUpdate = now;
    m_state = State::Running;
    return true;
}

bool PracticeClock::pause(TimePoint now)
{
    if (m_state != State::Running && m_state != State::Waiting) {
        return false;
    }

    m_stateBeforePause = m_state;
    if (m_state == State::Running) {
        m_positionSeconds = positionAt(now);
    }
    m_lastUpdate = now;
    m_state = State::Paused;
    return true;
}

bool PracticeClock::resume(TimePoint now)
{
    if (m_state != State::Paused) {
        return false;
    }

    m_lastUpdate = now;
    m_state = m_stateBeforePause;
    return true;
}

bool PracticeClock::stop()
{
    if (m_state == State::Stopped) {
        return false;
    }

    m_state = State::Stopped;
    m_positionSeconds = 0.0;
    return true;
}

bool PracticeClock::setSpeed(double speed, TimePoint now)
{
    if (!std::isfinite(speed) || speed <= 0.0) {
        return false;
    }

    if (m_state == State::Running) {
        m_positionSeconds = positionAt(now);
        m_lastUpdate = now;
    }
    m_speed = speed;
    return true;
}

PracticeClock::State PracticeClock::state() const
{
    return m_state;
}

double PracticeClock::positionSeconds() const
{
    return m_positionSeconds;
}

double PracticeClock::speed() const
{
    return m_speed;
}

double PracticeClock::positionAt(TimePoint now) const
{
    if (m_state != State::Running) {
        return m_positionSeconds;
    }

    const double elapsedSeconds = std::chrono::duration<double>(now - m_lastUpdate).count();
    return std::max(0.0, m_positionSeconds + elapsedSeconds * m_speed);
}
