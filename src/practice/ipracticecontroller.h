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

#include "modularity/imoduleinterface.h"
#include "async/notification.h"

#include <vector>

#include "audio/common/audiotypes.h"

#include "practicetypes.h"
#include "midi/miditypes.h"

namespace mu::practice {
class IPracticeController : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(IPracticeController)

public:
    virtual ~IPracticeController() = default;

    virtual PracticeSessionState sessionState() const = 0;
    virtual muse::async::Notification sessionStateChanged() const = 0;
    virtual muse::midi::tick_t practicePositionTick() const = 0;
    virtual muse::audio::secs_t practicePositionSeconds() const = 0;
    virtual muse::async::Notification practicePositionChanged() const = 0;

    virtual void startSession(const std::string& selectedPartId = {}) = 0;
    virtual void pauseSession() = 0;
    virtual void resumeSession() = 0;
    virtual void stopSession() = 0;
    virtual void abortSession(const std::string& reason) = 0;

    virtual void setStartPositionTick(int rawTick) = 0;
    virtual std::vector<PracticePlaybackOccurrence> startPositionOccurrences(int rawTick) const = 0;
    virtual void setStartPositionOccurrence(int rawTick, int occurrenceIndex) = 0;
    // Safe to capture on the MIDI thread. Zero means observations are disabled.
    // Submit on the controller thread with the captured token; stale tokens are rejected.
    virtual uint64_t midiObservationSessionToken() const = 0;
    virtual void addMidiObservationForSession(uint64_t token, const MidiNoteObservation& observation) = 0;
    virtual bool setTimingTolerance(double quarterNotes) = 0;

    virtual PracticeFeedback feedback() const = 0;
    virtual muse::async::Notification feedbackChanged() const = 0;

    // Local practice audio tracks (performance input, wrong-note feedback) that the mixer should display
    virtual std::vector<muse::audio::TrackId> practiceTrackIds() const = 0;
    virtual muse::async::Notification practiceTracksChanged() const = 0;

    // Thread-safe: plays the student's note on the practice performance channel without going through scoring

    // Practice mode gates the practice-only UI/audio (currently the practice mixer channels).
    // Disabling it stops any running session.
    virtual bool isPracticeModeEnabled() const = 0;
    virtual bool setPracticeModeEnabled(bool enabled, const std::string& partId = {}) = 0;
    virtual muse::async::Notification practiceModeChanged() const = 0;

    // Count-in length in bars applied by startSession (0 = none); not persisted
    virtual int countInBars() const = 0;
    virtual void setCountInBars(int bars) = 0;
};
}
