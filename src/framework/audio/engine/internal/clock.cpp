/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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
#include "clock.h"

#include <utility>

#include "common/audioerrors.h"

using namespace muse;
using namespace muse::audio;
using namespace muse::audio::engine;

Clock::Clock()
    : m_timeChangedInSecs(async::makeOpt()
                          .name("audio::clock::timeChangedInSecs")
                          .disableWaitPendingsOnSend())
{
    m_status.set(PlaybackStatus::Stopped);
}

msecs_t Clock::currentTime() const
{
    return m_currentTime;
}

void Clock::forward(const msecs_t nextMsecs)
{
    if (!isRunning()) {
        return;
    }

    if (m_countDown > nextMsecs) {
        m_countDown -= nextMsecs;
        return;
    } else if (m_countDown != 0) {
        m_countDown = 0;
        if (m_onCountDownEndedFunc) {
            m_onCountDownEndedFunc();
        }
        m_countDownEnded.notify();
    }

    msecs_t newTime = m_currentTime + nextMsecs;

    if (m_timeLoopStart < m_timeLoopEnd && newTime >= m_timeLoopEnd) {
        setCurrentTime(m_timeLoopStart);
        onAction(ActionType::LoopEndReached, newTime);

        //!Note No matter of the time loop boundaries, the current frame still should be handled
        setCurrentTime(m_timeLoopStart + nextMsecs);
        return;
    }

    if (newTime >= m_timeDuration) {
        setCurrentTime(m_timeDuration);
        pause();
        return;
    }

    setCurrentTime(newTime);
}

void Clock::setCurrentTime(msecs_t time)
{
    if (m_currentTime == time) {
        return;
    }

    m_currentTime = time;
    m_timeChangedInSecs.send(microsecsToSecs(m_currentTime));
}

void Clock::start()
{
    setStatus(PlaybackStatus::Running);
}

void Clock::reset()
{
    seek(0);
    resetTimeLoop();
    m_countDown = 0;
}

void Clock::stop()
{
    setStatus(PlaybackStatus::Stopped);
    seek(0);
    m_countDown = 0;
}

void Clock::pause()
{
    setStatus(PlaybackStatus::Paused);
}

void Clock::resume()
{
    setStatus(PlaybackStatus::Running);
    seek(m_currentTime);
}

void Clock::seek(const msecs_t msecs)
{
    if (m_currentTime == msecs) {
        return;
    }

    setCurrentTime(msecs);
    onAction(ActionType::Seek, m_currentTime);
}

msecs_t Clock::timeDuration() const
{
    return m_timeDuration;
}

void Clock::setTimeDuration(const msecs_t duration)
{
    m_timeDuration = duration;
}

Ret Clock::setTimeLoop(const msecs_t fromMsec, const msecs_t toMsec)
{
    if (fromMsec >= toMsec) {
        return make_ret(Err::InvalidTimeLoop);
    }

    m_timeLoopStart = fromMsec;
    m_timeLoopEnd = toMsec;

    return Ret(Ret::Code::Ok);
}

void Clock::resetTimeLoop()
{
    m_timeLoopStart = 0;
    m_timeLoopEnd = 0;
}

void Clock::setCountDown(const msecs_t duration)
{
    m_countDown = duration;
}

async::Notification Clock::countDownEnded() const
{
    return m_countDownEnded;
}

bool Clock::isRunning() const
{
    return m_status.val == PlaybackStatus::Running;
}

async::Channel<secs_t> Clock::timeChanged() const
{
    return m_timeChangedInSecs;
}

PlaybackStatus Clock::status() const
{
    return m_status.val;
}

async::Channel<PlaybackStatus> Clock::statusChanged() const
{
    return m_status.ch;
}

void Clock::setStatus(PlaybackStatus status)
{
    m_status.val = status;
    if (m_onStatusChangedFunc) {
        m_onStatusChangedFunc(status);
    }
    m_status.ch.send(status);
}

void Clock::setOnStatusChanged(OnStatusChangedFunc func)
{
    m_onStatusChangedFunc = std::move(func);
}

void Clock::setOnCountDownEnded(OnCountDownEndedFunc func)
{
    m_onCountDownEndedFunc = std::move(func);
}

void Clock::setOnAction(OnActionFunc func)
{
    m_onActionFunc = func;
}

void Clock::onAction(ActionType type, msecs_t time)
{
    if (m_onActionFunc) {
        m_onActionFunc(type, time);
    }
}
