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
#include "practicecontrollerstub.h"

using namespace mu::practice;

PracticeSessionState PracticeControllerStub::sessionState() const
{
    return m_sessionState;
}

muse::async::Notification PracticeControllerStub::sessionStateChanged() const
{
    return m_sessionStateChanged;
}

muse::midi::tick_t PracticeControllerStub::practicePositionTick() const
{
    return 0;
}

muse::audio::secs_t PracticeControllerStub::practicePositionSeconds() const
{
    return 0;
}

muse::async::Notification PracticeControllerStub::practicePositionChanged() const
{
    return m_practicePositionChanged;
}

void PracticeControllerStub::startSession(const std::string& selectedPartId)
{
    m_sessionState = {};
    m_sessionState.state = PracticeState::Aborted;
    m_sessionState.selectedPartId = selectedPartId;
    setUnavailable("Practice support is disabled in this build.");
}

void PracticeControllerStub::pauseSession()
{
}

void PracticeControllerStub::resumeSession()
{
}

void PracticeControllerStub::stopSession()
{
    m_sessionState = {};
    m_feedback = { FeedbackKind::Waiting, "No active practice session", std::nullopt, std::nullopt };
    m_sessionStateChanged.notify();
    m_feedbackChanged.notify();
}

void PracticeControllerStub::abortSession(const std::string& reason)
{
    m_sessionState.state = PracticeState::Aborted;
    m_sessionState.isActive = false;
    setUnavailable(reason.empty() ? "Practice session aborted." : reason);
}

void PracticeControllerStub::setStartPositionTick(int)
{
}

std::vector<PracticePlaybackOccurrence> PracticeControllerStub::startPositionOccurrences(int) const
{
    return {};
}

void PracticeControllerStub::setStartPositionOccurrence(int, int)
{
}

uint64_t PracticeControllerStub::midiObservationSessionToken() const
{
    return 0;
}

void PracticeControllerStub::addMidiObservationForSession(uint64_t, const MidiNoteObservation&)
{
}

bool PracticeControllerStub::setTimingTolerance(double quarterNotes)
{
    (void)quarterNotes;
    setUnavailable("Practice support is disabled in this build.");
    return false;
}

void PracticeControllerStub::setUnavailable(const std::string& message)
{
    m_sessionState.statusText = message;
    m_feedback = { FeedbackKind::Error, message, std::nullopt, std::nullopt };
    m_sessionStateChanged.notify();
    m_feedbackChanged.notify();
}


PracticeFeedback PracticeControllerStub::feedback() const
{
    return m_feedback;
}

muse::async::Notification PracticeControllerStub::feedbackChanged() const
{
    return m_feedbackChanged;
}

std::vector<muse::audio::TrackId> PracticeControllerStub::practiceTrackIds() const
{
    return {};
}

muse::async::Notification PracticeControllerStub::practiceTracksChanged() const
{
    return m_practiceTracksChanged;
}

bool PracticeControllerStub::isPracticeModeEnabled() const
{
    return false;
}

bool PracticeControllerStub::setPracticeModeEnabled(bool, const std::string&)
{
    return false;
}

muse::async::Notification PracticeControllerStub::practiceModeChanged() const
{
    return m_practiceModeChanged;
}

int PracticeControllerStub::countInBars() const
{
    return 0;
}

void PracticeControllerStub::setCountInBars(int)
{
}
