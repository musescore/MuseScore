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

#pragma once

#include <vector>
#include <algorithm>

#include "engraving/types/fraction.h"
#include "engraving/types/types.h"

namespace mu::engraving {
class Score;
class Chord;
class Segment;

struct RecordedNote {
    int pitch = 60;
    int velocity = 80;
    int startTick = 0;
    int durationTicks = 0;

    int endTick() const { return startTick + durationTicks; }
};

struct QuantizedChord {
    int startTick = 0;
    int durationTicks = 0;
    int voice = 0;
    std::vector<int> pitches;
    std::vector<int> velocities;

    int endTick() const { return startTick + durationTicks; }
};

enum class VoiceSeparationMode {
    AutoPolyphony = 0,
    SingleVoice = 1,
    OverdubVoice2 = 2,
    OverdubVoice3 = 3
};

class MidiRecorder
{
public:
    static std::vector<QuantizedChord> analyzeAndQuantize(
        const std::vector<RecordedNote>& rawNotes, int gridTicks, int measureTicks = 1920, bool allowTriplets = false,
        VoiceSeparationMode voiceMode = VoiceSeparationMode::AutoPolyphony, bool isDrumStaff = false, bool deSwing = false);

    static void writeToScore(
        Score* score, staff_idx_t staffIdx, int recordingStartTick, const std::vector<QuantizedChord>& chords, bool isDrumStaff = false,
        bool preserveVelocity = false, bool generateDynamics = false);
};
} // namespace mu::engraving
