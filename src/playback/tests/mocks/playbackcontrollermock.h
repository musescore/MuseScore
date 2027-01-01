/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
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
#ifndef MU_PLAYBACK_PLAYBACKCONTROLLERMOCK_H
#define MU_PLAYBACK_PLAYBACKCONTROLLERMOCK_H

#include <gmock/gmock.h>

#include "playback/iplaybackcontroller.h"

namespace mu::playback {
class PlaybackControllerMock : public IPlaybackController
{
public:

    MOCK_METHOD(bool, isPlaying, (), (const, override));
    MOCK_METHOD(muse::async::Channel<bool>, isPlayingChanged, (), (const, override));

    MOCK_METHOD(muse::audio::secs_t, playbackPosition, (), (const, override));
    MOCK_METHOD(muse::async::Channel<muse::audio::secs_t>, playbackPositionChanged, (), (const, override));

    MOCK_METHOD(bool, isPlaybackInited, (), (const, override));
    MOCK_METHOD(muse::async::Channel<bool>, playbackInitedChanged, (), (const, override));

    MOCK_METHOD(muse::RetCode, isPlayAllowed, (), (const, override));
    MOCK_METHOD(muse::async::Channel<muse::RetCode>, isPlayAllowedChanged, (), (const, override));

    MOCK_METHOD(muse::RetCode, togglePlay, (bool), (override));
    MOCK_METHOD(muse::RetCode, play, (bool), (override));
    MOCK_METHOD(muse::RetCode, playFromSelection, (bool), (override));
    MOCK_METHOD(muse::RetCode, pause, (bool), (override));
    MOCK_METHOD(muse::RetCode, stop, (), (override));
    MOCK_METHOD(muse::RetCode, rewind, (muse::secs_t), (override));

    MOCK_METHOD(bool, isLoopEnabled, (), (const, override));
    MOCK_METHOD(muse::async::Channel<bool>, loopEnabledChanged, (), (const, override));
    MOCK_METHOD(muse::RetCode, toggleLoopPlayback, (), (override));
    MOCK_METHOD(muse::RetCode, addLoopBoundary, (LoopBoundaryType), (override));

    MOCK_METHOD(muse::RetCode, toggleMetronome, (), (override));

    MOCK_METHOD(muse::RetCode, toggleMidiInput, (), (override));
    MOCK_METHOD(muse::RetCode, setMidiUseWrittenPitch, (bool), (override));

    MOCK_METHOD(muse::RetCode, togglePlayRepeats, (), (override));
    MOCK_METHOD(muse::RetCode, togglePlayChordSymbols, (), (override));
    MOCK_METHOD(muse::RetCode, toggleAutomaticallyPan, (), (override));
    MOCK_METHOD(muse::RetCode, toggleCountIn, (), (override));
    MOCK_METHOD(muse::RetCode, toggleHearPlaybackWhenEditing, (), (override));

    MOCK_METHOD(muse::RetCode, reloadPlaybackCache, (), (override));

    MOCK_METHOD(const InstrumentTrackIdMap&, instrumentTrackIdMap, (), (const, override));
    MOCK_METHOD(const engraving::InstrumentTrackIdSet&, audibleInstrumentTrackIds, (), (const, override));
    MOCK_METHOD(muse::async::Notification, audibleInstrumentTrackIdsChanged, (), (const, override));

    MOCK_METHOD(const AuxTrackIdMap&, auxTrackIdMap, (), (const, override));

    MOCK_METHOD(muse::async::Channel<muse::audio::TrackId>, trackAdded, (), (const, override));
    MOCK_METHOD(muse::async::Channel<muse::audio::TrackId>, trackRemoved, (), (const, override));

    MOCK_METHOD(std::string, auxChannelName, (muse::audio::aux_channel_idx_t), (const, override));
    MOCK_METHOD((muse::async::Channel<muse::audio::aux_channel_idx_t, std::string>), auxChannelNameChanged, (), (const, override));

    MOCK_METHOD(muse::async::Promise<muse::audio::SoundPresetList>, availableSoundPresets, (const engraving::InstrumentTrackId&), (const,
                                                                                                                                   override));

    MOCK_METHOD(const SoloMuteState&, trackSoloMuteState, (const engraving::InstrumentTrackId&),
                (const, override));
    MOCK_METHOD(void, setTrackSoloMuteState, (const engraving::InstrumentTrackId&, const SoloMuteState&),
                (override));

    MOCK_METHOD(muse::audio::ControlParams, currentTrackControlParams, (const engraving::InstrumentTrackId&), (const, override));
    MOCK_METHOD(muse::audio::ControlParams, currentMasterControlParams, (), (const, override));

    MOCK_METHOD(void, playElements, (const std::vector<const engraving::EngravingItem*>&, const PlayParams&, bool), (override));
    MOCK_METHOD(void, playNotes, (const engraving::NoteValList&, engraving::staff_idx_t, const engraving::Segment*, const PlayParams&),
                (override));
    MOCK_METHOD(void, playMetronome, (int), (override));

    MOCK_METHOD(void, triggerControllers, (const muse::mpe::ControllerChangeEventList&, engraving::staff_idx_t, int), (override));

    MOCK_METHOD(void, seekElement, (const engraving::EngravingItem*, bool), (override));
    MOCK_METHOD(void, seekBeat, (int, int, bool), (override));

    MOCK_METHOD(muse::secs_t, totalPlayTime, (), (const, override));
    MOCK_METHOD(muse::async::Notification, totalPlayTimeChanged, (), (const, override));

    MOCK_METHOD(const notation::Tempo&, currentTempo, (), (const, override));
    MOCK_METHOD(muse::async::Notification, currentTempoChanged, (), (const, override));

    MOCK_METHOD(engraving::MeasureBeat, currentBeat, (), (const, override));
    MOCK_METHOD(muse::audio::secs_t, beatToSecs, (int, int), (const, override));

    MOCK_METHOD(double, tempoMultiplier, (), (const, override));
    MOCK_METHOD(void, setTempoMultiplier, (double), (override));

    MOCK_METHOD(muse::Progress, loadingProgress, (), (const, override));

    MOCK_METHOD(void, applyProfile, (const SoundProfileName&), (override));

    MOCK_METHOD(void, setNotation, (notation::INotationPtr), (override));
    MOCK_METHOD(void, setIsExportingAudio, (bool), (override));

    MOCK_METHOD((const std::map<muse::audio::TrackId, muse::audio::AudioResourceMeta>&), onlineSounds, (), (const, override));
    MOCK_METHOD(muse::async::Notification, onlineSoundsChanged, (), (const, override));
    MOCK_METHOD(muse::Progress, onlineSoundsProcessingProgress, (), (const, override));
};
}

#endif // MU_PLAYBACK_PLAYBACKCONTROLLERMOCK_H
