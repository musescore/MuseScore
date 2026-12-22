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

#include "soundingpitchescache.h"

#include <algorithm>
#include <iterator>
#include <limits>

#include "realfn.h"

using namespace mu::engraving;
using namespace muse::mpe;

void SoundingPitchesCache::clear()
{
    for (std::vector<Interval>& intervals : m_intervals) {
        intervals.clear();
    }

    m_timeline.clear();
}

void SoundingPitchesCache::add(const PlaybackEventsMap& events)
{
    constexpr timestamp_t MAX_TIMESTAMP = std::numeric_limits<timestamp_t>::max();

    for (const auto& pair : events) {
        for (const PlaybackEvent& event : pair.second) {
            const muse::mpe::NoteEvent* noteEvent = std::get_if<muse::mpe::NoteEvent>(&event);
            if (!noteEvent) {
                continue;
            }

            const ArrangementContext& arrangement = noteEvent->arrangementCtx();
            if (arrangement.actualDuration <= 0) {
                continue;
            }

            const float pitchSteps = ZERO_PITCH_LEVEL_MIDI_EQUIVALENT
                                     + noteEvent->pitchCtx().nominalPitchLevel / static_cast<float>(PITCH_LEVEL_STEP);
            // nearest key, as MuseSampler picks it
            const int pitch = muse::RealRound(pitchSteps, 0);
            if (!pitchIsValid(pitch)) {
                continue;
            }

            const bool openEnded = arrangement.actualDuration == INFINITE_DURATION;
            const timestamp_t end = arrangement.actualTimestamp > MAX_TIMESTAMP - arrangement.actualDuration
                                    ? MAX_TIMESTAMP
                                    : arrangement.actualTimestamp + arrangement.actualDuration;

            m_intervals[static_cast<size_t>(pitch)].push_back({
                arrangement.actualTimestamp,
                end,
                openEnded
            });
        }
    }
}

void SoundingPitchesCache::finalize()
{
    struct Boundary
    {
        timestamp_t time = 0;
        size_t pitch = 0;
        bool isStart = false;
    };

    size_t intervalCount = 0;
    for (const std::vector<Interval>& intervals : m_intervals) {
        intervalCount += intervals.size();
    }

    std::vector<Boundary> boundaries;
    boundaries.reserve(intervalCount * 2);

    for (size_t pitch = 0; pitch < m_intervals.size(); ++pitch) {
        std::vector<Interval>& intervals = m_intervals[pitch];
        if (intervals.empty()) {
            continue;
        }

        std::sort(intervals.begin(), intervals.end(), [](const Interval& left, const Interval& right) {
            return left.start < right.start;
        });

        size_t mergedSize = 1;
        for (size_t i = 1; i < intervals.size(); ++i) {
            Interval& merged = intervals[mergedSize - 1];
            const Interval& current = intervals[i];

            if (merged.openEnded || current.start <= merged.end) {
                merged.end = std::max(merged.end, current.end);
                merged.openEnded = merged.openEnded || current.openEnded;
                continue;
            }

            intervals[mergedSize++] = current;
        }

        intervals.resize(mergedSize);

        for (const Interval& interval : intervals) {
            boundaries.push_back({ interval.start, pitch, true });
            if (!interval.openEnded) {
                boundaries.push_back({ interval.end, pitch, false });
            }
        }
    }

    // starts first, so an empty interval at MAX_TIMESTAMP stays silent
    std::sort(boundaries.begin(), boundaries.end(), [](const Boundary& left, const Boundary& right) {
        if (left.time != right.time) {
            return left.time < right.time;
        }

        return left.isStart && !right.isStart;
    });

    m_timeline.clear();
    m_timeline.reserve(boundaries.size());

    PitchSet pitches;
    for (const Boundary& boundary : boundaries) {
        pitches.set(boundary.pitch, boundary.isStart);

        if (!m_timeline.empty() && m_timeline.back().time == boundary.time) {
            m_timeline.back().pitches = pitches;
        } else {
            m_timeline.push_back({ boundary.time, pitches });
        }
    }
}

PitchSet SoundingPitchesCache::pitchesAt(timestamp_t timestamp) const
{
    const auto upperBound = std::upper_bound(m_timeline.cbegin(), m_timeline.cend(), timestamp,
                                             [](timestamp_t value, const ChangePoint& point) {
        return value < point.time;
    });

    if (upperBound == m_timeline.cbegin()) {
        return {};
    }

    return std::prev(upperBound)->pitches;
}
