/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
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

#pragma once

#include <optional>
#include <string>

#include "types/retval.h"
#include "midi/miditypes.h"
#include "audio/common/audiotypes.h"
#include "async/channel.h"
#include "mpe/events.h"
#include "engraving/types/types.h"
#include "notationtypes.h"

#include "types/loopboundaries.h"
#include "types/tempo.h"

namespace mu::engraving {
class EngravingItem;
class StaffText;
}

namespace mu::notation {
class INotationPlayback
{
public:
    virtual ~INotationPlayback() = default;

    virtual void init() = 0;
    virtual void reload() = 0;

    virtual void setSendEventsOnScoreChange(const engraving::InstrumentTrackId& trackId, bool send) = 0;
    virtual void sendEventsForChangedTracks() = 0;

    virtual muse::async::Channel<engraving::InstrumentTrackIdSet> tracksDataChanged() const = 0;

    virtual const engraving::InstrumentTrackId& metronomeTrackId() const = 0;
    virtual engraving::InstrumentTrackId chordSymbolsTrackId(const muse::ID& partId) const = 0;
    virtual bool isChordSymbolsTrack(const engraving::InstrumentTrackId& trackId) const = 0;

    //! NOTE nullopt for an unknown track
    virtual std::optional<std::string> trackName(const engraving::InstrumentTrackId& trackId) const = 0;

    virtual const muse::mpe::PlaybackData& trackPlaybackData(const engraving::InstrumentTrackId& trackId) const = 0;
    virtual PitchSet soundingPitches(muse::audio::secs_t position, const engraving::InstrumentTrackIdSet& tracks) const = 0;

    virtual void triggerEventsForItems(const std::vector<const engraving::EngravingItem*>& items, muse::mpe::duration_t duration,
                                       bool flushSound) = 0;
    virtual void flushOffStreamEvents(const engraving::InstrumentTrackIdSet& trackIds) = 0;
    virtual void triggerMetronome(muse::midi::tick_t tick) = 0;
    virtual void triggerCountIn(muse::midi::tick_t tick, muse::secs_t& countInDuration) = 0;
    virtual void triggerControllers(const muse::mpe::ControllerChangeEventList& list, engraving::staff_idx_t staffIdx, int tick) = 0;

    virtual engraving::InstrumentTrackIdSet existingTrackIdSet() const = 0;
    virtual muse::async::Channel<engraving::InstrumentTrackId> trackAdded() const = 0;
    virtual muse::async::Channel<engraving::InstrumentTrackId> trackRemoved() const = 0;

    virtual muse::audio::secs_t totalPlayTime() const = 0;
    virtual muse::async::Channel<muse::audio::secs_t> totalPlayTimeChanged() const = 0;

    virtual muse::audio::secs_t playedTickToSec(muse::midi::tick_t tick) const = 0;
    //! NOTE: utick is always in expanded repeat space (e.g. automation curves)
    virtual muse::audio::secs_t utickToSec(muse::midi::tick_t utick) const = 0;
    virtual muse::midi::tick_t secToPlayedTick(muse::audio::secs_t sec) const = 0;
    virtual muse::midi::tick_t secToTick(muse::audio::secs_t sec) const = 0;

    virtual muse::RetVal<muse::midi::tick_t> playPositionTickByRawTick(muse::midi::tick_t tick) const = 0;
    virtual muse::RetVal<muse::midi::tick_t> playPositionTickByElement(const engraving::EngravingItem* element) const = 0;

    enum BoundaryTick {
        FirstScoreTick = 0,
        SelectedNoteTick,
        LastScoreTick
    };

    virtual void addLoopBoundary(LoopBoundaryType boundaryType, muse::midi::tick_t tick) = 0;
    virtual void setLoopBoundariesEnabled(bool enabled) = 0;
    virtual bool isLoopEnabled() const = 0;
    virtual muse::async::Channel<bool> loopEnabledChanged() const = 0;
    virtual const LoopBoundaries& loopBoundaries() const = 0;
    virtual muse::async::Notification loopBoundariesChanged() const = 0;

    virtual const Tempo& multipliedTempo(muse::midi::tick_t tick) const = 0;
    virtual engraving::MeasureBeat beat(muse::midi::tick_t tick) const = 0;
    virtual muse::midi::tick_t beatToRawTick(int measureIndex, int beatIndex) const = 0;

    virtual double tempoMultiplier() const = 0;
    virtual void setTempoMultiplier(double multiplier) = 0;

    virtual void addSoundFlags(const std::vector<mu::engraving::StaffText*>& staffTextList) = 0;
    virtual void removeSoundFlags(const engraving::InstrumentTrackIdSet& trackIdSet) = 0;
    virtual bool hasSoundFlags(const engraving::InstrumentTrackIdSet& trackIdSet) = 0;
};

using INotationPlaybackPtr = std::shared_ptr<INotationPlayback>;
}
