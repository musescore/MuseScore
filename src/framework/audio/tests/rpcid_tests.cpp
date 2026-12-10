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

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <thread>
#include <vector>

#include "audio/common/rpc/irpcchannel.h"

using namespace muse::audio::rpc;

namespace {
template<typename Id, typename Generator>
void expectUniqueConcurrentIds(Generator generate)
{
    constexpr std::size_t threadCount = 8;
    constexpr std::size_t idsPerThread = 1000;
    std::vector<Id> ids(threadCount * idsPerThread);
    std::vector<std::thread> threads;
    std::atomic<bool> start { false };

    for (std::size_t threadIndex = 0; threadIndex < threadCount; ++threadIndex) {
        threads.emplace_back([&, threadIndex]() {
            while (!start.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }
            for (std::size_t i = 0; i < idsPerThread; ++i) {
                ids[threadIndex * idsPerThread + i] = generate();
            }
        });
    }

    start.store(true, std::memory_order_release);
    for (auto& thread : threads) {
        thread.join();
    }

    std::sort(ids.begin(), ids.end());
    EXPECT_NE(ids.front(), Id(0));
    EXPECT_EQ(std::adjacent_find(ids.begin(), ids.end()), ids.end());
}
}

TEST(Audio_RpcIdTests, ConcurrentStreamIdsAreUnique)
{
    expectUniqueConcurrentIds<StreamId>([]() { return new_stream_id(); });
}

TEST(Audio_RpcIdTests, ConcurrentCallIdsAreUnique)
{
    expectUniqueConcurrentIds<CallId>([]() { return new_call_id(); });
}
