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
#include "practicematcher.h"

#include <algorithm>
#include <utility>

using namespace mu::practice;

void PracticeMatcher::setTarget(std::vector<int> pitches, int64_t earlyTick, int64_t lateTick,
                                std::chrono::milliseconds chordWindow)
{
    m_targetPitches = std::move(pitches);
    std::sort(m_targetPitches.begin(), m_targetPitches.end());
    m_targetPitches.erase(std::unique(m_targetPitches.begin(), m_targetPitches.end()), m_targetPitches.end());
    m_earlyTick = earlyTick;
    m_lateTick = lateTick;
    m_chordWindow = chordWindow;
    reset();
}

PracticeMatcher::Result PracticeMatcher::observe(int pitch, int64_t inputTick, TimePoint arrivalTime)
{
    if (m_targetPitches.empty() || m_earlyTick > m_lateTick || m_chordWindow.count() < 0) {
        return Result::InvalidTarget;
    }
    if (inputTick < m_earlyTick) {
        return Result::TooEarly;
    }
    if (inputTick > m_lateTick) {
        return Result::TooLate;
    }
    if (!std::binary_search(m_targetPitches.begin(), m_targetPitches.end(), pitch)) {
        return Result::UnexpectedPitch;
    }

    if (!m_receivedPitches.empty() && arrivalTime - m_firstPitchTime > m_chordWindow) {
        m_receivedPitches.clear();
    }
    if (std::find(m_receivedPitches.begin(), m_receivedPitches.end(), pitch) != m_receivedPitches.end()) {
        return Result::DuplicatePitch;
    }

    if (m_receivedPitches.empty()) {
        m_firstPitchTime = arrivalTime;
    }
    m_receivedPitches.push_back(pitch);

    const bool complete = std::all_of(m_targetPitches.begin(), m_targetPitches.end(), [this](int targetPitch) {
        return std::find(m_receivedPitches.begin(), m_receivedPitches.end(), targetPitch) != m_receivedPitches.end();
    });
    return complete ? Result::Complete : Result::Partial;
}

void PracticeMatcher::reset()
{
    m_receivedPitches.clear();
    m_firstPitchTime = {};
}

const std::vector<int>& PracticeMatcher::receivedPitches() const
{
    return m_receivedPitches;
}
