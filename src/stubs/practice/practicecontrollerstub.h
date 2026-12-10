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

#include "practice/ipracticecontroller.h"

namespace mu::practice {
class PracticeControllerStub : public IPracticeController
{
public:
    PracticeSessionState sessionState() const override;
    muse::async::Notification sessionStateChanged() const override;
    muse::midi::tick_t practicePositionTick() const override;
    muse::audio::secs_t practicePositionSeconds() const override;
    muse::async::Notification practicePositionChanged() const override;

    void startSession(const std::string& selectedPartId = {}) override;
    void pauseSession() override;
    void resumeSession() override;
    void stopSession() override;
    void abortSession(const std::string& reason) override;

    void setStartPositionTick(int rawTick) override;
    std::vector<PracticePlaybackOccurrence> startPositionOccurrences(int rawTick) const override;
    void setStartPositionOccurrence(int rawTick, int occurrenceIndex) override;
    uint64_t midiObservationSessionToken() const override;
    void addMidiObservationForSession(uint64_t token, const MidiNoteObservation& observation) override;
    bool setTimingTolerance(double quarterNotes) override;

    PracticeFeedback feedback() const override;
    muse::async::Notification feedbackChanged() const override;

    std::vector<muse::audio::TrackId> practiceTrackIds() const override;
    muse::async::Notification practiceTracksChanged() const override;

    bool isPracticeModeEnabled() const override;
    bool setPracticeModeEnabled(bool enabled, const std::string& partId = {}) override;
    muse::async::Notification practiceModeChanged() const override;

    int countInBars() const override;
    void setCountInBars(int bars) override;

private:
    muse::async::Notification m_practiceModeChanged;
    muse::async::Notification m_practiceTracksChanged;
    PracticeSessionState m_sessionState;
    PracticeFeedback m_feedback;
    muse::async::Notification m_sessionStateChanged;
    muse::async::Notification m_practicePositionChanged;
    muse::async::Notification m_feedbackChanged;

    void setUnavailable(const std::string& message);
};
}
