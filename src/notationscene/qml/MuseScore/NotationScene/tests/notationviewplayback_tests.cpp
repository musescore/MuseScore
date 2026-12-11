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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */
#include <gmock/gmock.h>

#include <optional>

#include "async/asyncable.h"
#include "modularity/ioc.h"

#include "playback/tests/mocks/playbackcontrollermock.h"

#include "notationscene/internal/notationviewplayback.h"

using namespace ::testing;
using namespace muse;
using namespace mu::notation;
using namespace mu::playback;

namespace {
const std::string TEST_MODULE("notationscene_qml_tests");
const modularity::IoCID TEST_CONTEXT_ID = 1;

const mu::engraving::EngravingItem* fakeElement(uintptr_t id)
{
    return reinterpret_cast<const mu::engraving::EngravingItem*>(id);
}
}

class NotationScene_NotationViewPlaybackTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        m_playbackController = std::make_shared<NiceMock<PlaybackControllerMock> >();
        modularity::ioc(m_iocCtx)->registerExport<IPlaybackController>(TEST_MODULE, m_playbackController);

        m_playback = std::make_shared<NotationViewPlayback>(m_iocCtx);
    }

    void TearDown() override
    {
        m_playback.reset();
        modularity::removeIoC(m_iocCtx);
    }

    modularity::ContextPtr m_iocCtx;
    std::shared_ptr<PlaybackControllerMock> m_playbackController;
    std::shared_ptr<NotationViewPlayback> m_playback;
};

TEST_F(NotationScene_NotationViewPlaybackTests, IsPlaying_IsTheStateOfThePlaybackController)
{
    //! [GIVEN] The playback controller plays
    ON_CALL(*m_playbackController, isPlaying()).WillByDefault(Return(true));

    //! [THEN] The view playback plays
    EXPECT_TRUE(m_playback->isPlaying());
}

TEST_F(NotationScene_NotationViewPlaybackTests, IsPlayingChanged_IsTheChannelOfThePlaybackController)
{
    //! [GIVEN] The channel of the playback controller
    async::Channel<bool> isPlayingChanged;
    ON_CALL(*m_playbackController, isPlayingChanged()).WillByDefault(Return(isPlayingChanged));

    std::optional<bool> received;
    async::Asyncable receiver;
    m_playback->isPlayingChanged().onReceive(&receiver, [&received](bool isPlaying) {
        received = isPlaying;
    });

    //! [WHEN] The playback controller starts playing
    isPlayingChanged.send(true);

    //! [THEN] The view playback notifies about it
    ASSERT_TRUE(received.has_value());
    EXPECT_TRUE(received.value());
}

TEST_F(NotationScene_NotationViewPlaybackTests, PlaybackPosition_IsThePositionOfThePlaybackController)
{
    //! [GIVEN] The playback controller is at 5 seconds
    ON_CALL(*m_playbackController, playbackPosition()).WillByDefault(Return(secs_t(5.0)));

    //! [THEN] The view playback is at 5 seconds
    EXPECT_EQ(m_playback->playbackPosition(), secs_t(5.0));
}

TEST_F(NotationScene_NotationViewPlaybackTests, PlaybackPositionChanged_IsTheChannelOfThePlaybackController)
{
    //! [GIVEN] The channel of the playback controller
    async::Channel<secs_t> positionChanged;
    ON_CALL(*m_playbackController, playbackPositionChanged()).WillByDefault(Return(positionChanged));

    std::optional<secs_t> received;
    async::Asyncable receiver;
    m_playback->playbackPositionChanged().onReceive(&receiver, [&received](secs_t position) {
        received = position;
    });

    //! [WHEN] The playback controller moves to 2 seconds
    positionChanged.send(secs_t(2.0));

    //! [THEN] The view playback notifies about it
    ASSERT_TRUE(received.has_value());
    EXPECT_EQ(received.value(), secs_t(2.0));
}

TEST_F(NotationScene_NotationViewPlaybackTests, SeekElement_SeeksWithFlushingTheSound)
{
    //! [THEN] The playback controller seeks the element and flushes the sound, as the input controller did before
    const mu::engraving::EngravingItem* element = fakeElement(1);
    EXPECT_CALL(*m_playbackController, seekElement(element, /*flushSound*/ true))
    .Times(1);

    //! [WHEN] The view seeks the element
    m_playback->seekElement(element);
}

TEST_F(NotationScene_NotationViewPlaybackTests, PlayElements_PlaysWithTheDefaultParams)
{
    //! [THEN] The playback controller plays the elements with the default duration, flushing the sound, not as MIDI,
    //! as the input controller did before
    const std::vector<const mu::engraving::EngravingItem*> elements = { fakeElement(1), fakeElement(2) };
    EXPECT_CALL(*m_playbackController, playElements(elements,
                                                    AllOf(Field(&IPlaybackController::PlayParams::duration, Eq(std::nullopt)),
                                                          Field(&IPlaybackController::PlayParams::flushSound, true)),
                                                    /*isMidi*/ false))
    .Times(1);

    //! [WHEN] The view plays the elements
    m_playback->playElements(elements);
}
