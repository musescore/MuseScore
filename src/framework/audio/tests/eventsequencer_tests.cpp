/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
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

#include <gtest/gtest.h>

#include "audio/engine/internal/abstracteventsequencer.h"

using namespace muse::audio;
using namespace muse::audio::engine;

namespace {
class TestSequencer : public AbstractEventSequencer<int>
{
public:
    void addMainEvent(msecs_t position, int value)
    {
        m_mainStreamEvents[position].emplace_back(value);
        updateMainSequenceIterator();
    }

    void addOffStreamEvent(msecs_t position, int value)
    {
        m_offStreamEvents[position].emplace_back(value);
        updateOffSequenceIterator();
    }

    msecs_t offStreamPosition() const
    {
        return m_offstreamPosition;
    }

    void addTimedOffStreamEvent(msecs_t delay, int value)
    {
        EventSequenceMap events;
        events[delay].emplace_back(value);
        appendTimedOffStreamEventSequences(events);
    }

private:
    void updateOffStreamEvents(const muse::mpe::PlaybackEventsMap&, const muse::mpe::DynamicLevelLayers&) override {}
    void appendTimedOffStreamEvents(const muse::mpe::PlaybackEventsMap&,
                                    const muse::mpe::DynamicLevelLayers&) override
    {
    }
    void updateMainStreamEvents(const muse::mpe::PlaybackEventsMap&, const muse::mpe::DynamicLevelLayers&) override {}
};

int eventValue(const TestSequencer::EventSequenceMap& events, msecs_t position)
{
    return std::get<int>(events.at(position).at(0));
}
}

TEST(Audio_EventSequencerTests, DefaultModePreservesInclusiveEndEvents)
{
    TestSequencer sequencer;
    sequencer.addMainEvent(100, 1);
    sequencer.setActive(true);

    EXPECT_EQ(eventValue(sequencer.movePlaybackForward(100), 100), 1);
}

TEST(Audio_EventSequencerTests, InactiveOffStreamAdvancesButNewEventsResetItsRelativePosition)
{
    TestSequencer sequencer;
    sequencer.setActive(false);
    sequencer.addOffStreamEvent(100, 1);

    EXPECT_EQ(sequencer.movePlaybackForward(50).count(100), 0);
    EXPECT_EQ(sequencer.offStreamPosition(), 50);

    sequencer.addOffStreamEvent(100, 2);
    EXPECT_EQ(sequencer.offStreamPosition(), 0);
    EXPECT_EQ(sequencer.movePlaybackForward(50).count(100), 0);

    const auto events = sequencer.movePlaybackForward(50);
    EXPECT_EQ(events.count(100), 1);
    EXPECT_EQ(events.at(100).size(), 2);
}

TEST(Audio_EventSequencerTests, TimedOffStreamAppendsRelativeToCurrentRenderPosition)
{
    TestSequencer sequencer;
    sequencer.setActive(false);
    sequencer.addOffStreamEvent(100, 1);
    sequencer.movePlaybackForward(50);

    sequencer.addTimedOffStreamEvent(0, 2);
    sequencer.addTimedOffStreamEvent(25, 3);
    EXPECT_EQ(sequencer.offStreamPosition(), 50);

    const auto currentBlock = sequencer.movePlaybackForward(25);
    ASSERT_EQ(currentBlock.count(50), 1);
    EXPECT_EQ(std::get<int>(currentBlock.at(50).at(0)), 2);
    ASSERT_EQ(currentBlock.count(75), 1);
    EXPECT_EQ(std::get<int>(currentBlock.at(75).at(0)), 3);

    const auto pendingBlock = sequencer.movePlaybackForward(25);
    EXPECT_EQ(eventValue(pendingBlock, 100), 1);
}
