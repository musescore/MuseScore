/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) MuseScore Limited and others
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

//! NOTE Serialization and deserialization of command parameter enums – a command contract

#include "rcommand/enumcontract.h"
#include "playback/playbacktypes.h"

namespace mu::playback {
template<typename E, std::size_t N>
using EnumTable = muse::rcommand::EnumTable<E, N>;

struct MidiInputPitchContract {
    static constexpr EnumTable<MidiInputPitch, 2> table { {
        { "written", MidiInputPitch::Written, "input written pitch" },
        { "sounding", MidiInputPitch::Sounding, "input sounding pitch" },
    } };
};

struct LoopBoundaryTypeContract {
    static constexpr EnumTable<LoopBoundaryType, 2> table { {
        { "loop-in", LoopBoundaryType::LoopIn, "set loop marker left" },
        { "loop-out", LoopBoundaryType::LoopOut, "set loop marker right" },
    } };
};

struct MixerSectionTypeContract {
    static constexpr EnumTable<MixerSectionType, 8> table { {
        { "labels", MixerSectionType::Labels, "labels" },
        { "sound", MixerSectionType::Sound, "sound" },
        { "audio-fx", MixerSectionType::AudioFX, "audio fx" },
        { "balance", MixerSectionType::Balance, "balance" },
        { "volume", MixerSectionType::Volume, "volume" },
        { "fader", MixerSectionType::Fader, "fader" },
        { "mute-and-solo", MixerSectionType::MuteAndSolo, "mute and solo" },
        { "title", MixerSectionType::Title, "title" },
    } };
};
}

namespace muse::rcommand {
DECLARE_ENUM_CONTRACT(mu::playback::MidiInputPitchContract);
DECLARE_ENUM_CONTRACT(mu::playback::LoopBoundaryTypeContract);
DECLARE_ENUM_CONTRACT(mu::playback::MixerSectionTypeContract);
}
