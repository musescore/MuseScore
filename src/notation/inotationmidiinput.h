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

#include "async/channel.h"
#include "async/notification.h"

#include "notationtypes.h"

namespace muse::midi {
struct Event;
}

namespace mu::notation {
class INotationMidiInput
{
public:
    virtual ~INotationMidiInput() = default;

    virtual void onMidiEventReceived(const muse::midi::Event& event) = 0;
    virtual muse::async::Channel<std::vector<const engraving::Note*> > notesReceived() const = 0;

    virtual void onRealtimeAdvance() = 0;

    struct MidiQuantizeDialogRequest {
        int tsNum = 4;
        int tsDenom = 4;
        int gridIndex = 2;
        bool allowTriplets = false;
        bool regroupRhythms = true;
        bool deSwing = false;
        bool preserveVelocity = false;
        bool generateDynamics = false;
        int latencyMs = 20;
        int bufSize = 0;
        int smpRate = 0;
        bool showSplitOption = false;
        int splitIndex = 0;
        int voiceModeIndex = 1;
    };

    virtual muse::async::Channel<MidiQuantizeDialogRequest> quantizeDialogRequested() const { return {}; }
    virtual void applyQuantizationResult(const QString&) {}
    virtual void cancelQuantization() {}

    virtual void armRecording() {}
    virtual void stopRecording() {}
    virtual bool isRecording() const { return false; }
    virtual bool isRecordingArmed() const { return false; }
    virtual muse::async::Notification recordingStateChanged() const { return {}; }
};

using INotationMidiInputPtr = std::shared_ptr<INotationMidiInput>;
}
