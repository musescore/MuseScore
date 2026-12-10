/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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

#ifndef MUSE_AUDIO_PLAYER_H
#define MUSE_AUDIO_PLAYER_H

#include "../iplayer.h"

#include "global/async/asyncable.h"

#include "modularity/ioc.h"
#include "audio/common/rpc/irpcchannel.h"

namespace muse::audio {
class Player : public IPlayer, public async::Asyncable, public Contextable, public std::enable_shared_from_this<Player>
{
    ContextInject<rpc::IRpcChannel> channel = { this };

public:
    Player(const TrackSequenceId sequenceId, const muse::modularity::ContextPtr& iocCtx);
    ~Player() override;

    void init();

    TrackSequenceId sequenceId() const override;

    async::Promise<Ret> prepareToPlay() override;

    void play(const secs_t delay = 0) override;
    void seek(const secs_t newPosition, const bool flushSound = true) override;
    void stop() override;
    void pause() override;
    void resume(const secs_t delay = 0) override;
    PlaybackStatus playbackStatus() const override;
    async::Channel<PlaybackStatus> playbackStatusChanged() const override;
    void setDuration(const msecs_t durationMsec) override;
    async::Promise<bool> setLoop(const msecs_t fromMsec, const msecs_t toMsec) override;
    void resetLoop() override;

    secs_t playbackPosition() const override;
    async::Channel<secs_t> playbackPositionChanged() const override;

private:

    TrackSequenceId m_sequenceId = -1;
    PlaybackStatus m_playbackStatus = PlaybackStatus::Stopped;
    async::Channel<PlaybackStatus> m_playbackStatusChanged;
    rpc::StreamId m_playbackStatusStreamId = 0;

    secs_t m_playbackPosition = 0.0;
    async::Channel<secs_t> m_playbackPositionChanged;
    rpc::StreamId m_playbackPositionStreamId = 0;
};
}

#endif // MUSE_AUDIO_PLAYER_H
