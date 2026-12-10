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

#include <cstdint>
#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace mu::engraving {
class EngravingItem;
class Note;
}

namespace mu::practice {
enum class PracticeState {
    Idle,
    CountIn,
    Running,
    Waiting,
    Paused,
    Complete,
    Aborted
};

enum class FeedbackKind {
    Waiting,
    Correct,
    Incorrect,
    Error
};

struct PracticeSessionState {
    PracticeState state = PracticeState::Idle;
    std::string selectedPartId;
    std::string statusText;
    bool isActive = false;
    double toleranceQuarterNotes = 1.0 / 16.0;
    int correctTargets = 0;
    int incorrectNotes = 0;
    int startPositionTick = 0;
    int startOccurrenceIndex = 0;
    int startOccurrenceCount = 1;
};

struct MidiNoteObservation {
    int pitch = 0;
    int channel = 0;
    bool noteOn = true;
    double timestampSeconds = 0.0;
    std::string source;
    std::chrono::steady_clock::time_point arrivalTime {};
};

struct ExpectedTarget {
    std::string partId;
    std::vector<int> pitches;
    double onsetSeconds = 0.0;
    int rawOnsetTick = 0;
    int playbackOnsetTick = 0;
    int playbackOccurrence = 0;
    int playbackOccurrenceCount = 1;
    std::optional<double> earlyWindowStartSeconds;
    std::optional<double> lateWindowEndSeconds;
    std::vector<const mu::engraving::Note*> notes;
};

struct PracticePlaybackOccurrence {
    int rawTick = 0;
    int playbackTick = 0;
    int repeatSegmentIndex = 0;
    int occurrenceIndex = 0;
    int occurrenceCount = 1;
};

struct WrongNoteMark {
    int pitch = 0;
    long long timestampMs = 0; // steady_clock, milliseconds since its epoch
};

constexpr long long WRONG_NOTE_MARK_DURATION_MS = 700;

struct PracticeFeedback {
    FeedbackKind kind = FeedbackKind::Waiting;
    std::string message;
    std::optional<int> expectedPitch;
    std::optional<std::vector<int>> expectedPitches;
    std::vector<const mu::engraving::Note*> expectedNotes;
    std::vector<int> matchedPitches;
    std::vector<WrongNoteMark> wrongMarks;
};
}
