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
#include "midiinputoutputcontroller.h"

#include "midi/miditypes.h"

#include <chrono>
#include <cmath>
#include <limits>
#include <optional>

#include "async/async.h"
#include "log.h"
#include "runtime.h"

using namespace mu::notation;
using namespace muse;
using namespace muse::midi;

void MidiInputOutputController::init()
{
    const auto midiConfig = midiConfiguration();
    const auto inputPort = midiInPort();
    const auto outputPort = midiOutPort();
    if (!midiConfig || !inputPort || !outputPort || !configuration()) {
        LOGE() << "Could not initialize MIDI input/output: required services are unavailable.";
        return;
    }

    if (!midiConfig->midiPortIsAvalaible()) {
        return;
    }

    inputPort->eventReceived().onReceive(this, [this](const muse::midi::tick_t tick, const muse::midi::Event& event) {
        const auto notationConfig = configuration();
        if (!notationConfig || !notationConfig->isMidiInputEnabled()) {
            return;
        }

        onMidiEventReceived(tick, event);
    });

    inputPort->availableDevicesChanged().onNotify(this, [this]() {
        checkInputConnection();
    });

    midiConfig->midiInputDeviceIdChanged().onNotify(this, [this]() {
        MidiDeviceID deviceId = midiConfiguration()->midiInputDeviceId();
        Ret ret = midiInPort()->connect(deviceId);
        if (!ret) {
            LOGW() << "failed connect to input device, deviceID: " << deviceId << ", err: " << ret.text();
        }
    });

    outputPort->availableDevicesChanged().onNotify(this, [this]() {
        checkOutputConnection();
    });

    midiConfig->midiOutputDeviceIdChanged().onNotify(this, [this]() {
        MidiDeviceID deviceId = midiConfiguration()->midiOutputDeviceId();
        Ret ret = midiOutPort()->connect(deviceId);
        if (!ret) {
            LOGW() << "failed connect to output device, deviceID: " << deviceId << ", err: " << ret.text();
        }
    });

    checkInputConnection();
    checkOutputConnection();
}

void MidiInputOutputController::checkInputConnection()
{
    checkConnection(midiConfiguration()->midiInputDeviceId(),
                    midiInPort()->deviceID(),
                    midiInPort()->availableDevices(),
                    [this](const muse::midi::MidiDeviceID& deviceId) {
        return midiInPort()->connect(deviceId);
    });
}

void MidiInputOutputController::checkOutputConnection()
{
    checkConnection(midiConfiguration()->midiOutputDeviceId(),
                    midiOutPort()->deviceID(),
                    midiOutPort()->availableDevices(),
                    [this](const muse::midi::MidiDeviceID& deviceId) {
        return midiOutPort()->connect(deviceId);
    });
}

void MidiInputOutputController::checkConnection(const muse::midi::MidiDeviceID& preferredDeviceId,
                                                const muse::midi::MidiDeviceID& currentDeviceId,
                                                const muse::midi::MidiDeviceList& availableDevices,
                                                const std::function<Ret(const muse::midi::MidiDeviceID&)>& connectCallback)
{
    auto containsDevice = [](const MidiDeviceList& devices, const MidiDeviceID& deviceId) {
        for (const MidiDevice& device : devices) {
            if (device.id == deviceId) {
                return true;
            }
        }

        return false;
    };

    if (!preferredDeviceId.empty() && preferredDeviceId != currentDeviceId && containsDevice(availableDevices, preferredDeviceId)) {
        Ret ret = connectCallback(preferredDeviceId);
        if (!ret) {
            LOGW() << "failed connect to device, deviceID: " << preferredDeviceId << ", err: " << ret.text();
        }

        return;
    }

    if (containsDevice(availableDevices, currentDeviceId)) {
        return;
    }

    MidiDeviceID deviceId = firstAvailableDeviceId(availableDevices);
    if (deviceId.empty()) {
        deviceId = NONE_DEVICE_ID;
    }

    Ret ret = connectCallback(deviceId);
    if (!ret) {
        LOGW() << "failed connect to device, deviceID: " << deviceId << ", err: " << ret.text();
    }
}

void MidiInputOutputController::onMidiEventReceived(const muse::midi::tick_t tick, const muse::midi::Event& event)
{
    UNUSED(tick)
    const auto eventArrivalTime = std::chrono::steady_clock::now();

    const auto remote = midiRemote();
    if (!remote) {
        LOGE() << "Could not process MIDI input: MIDI remote service is unavailable.";
        return;
    }

    Ret ret = remote->process(event);
    if (check_ret(ret, Ret::Code::Undefined)) {
        //! NOTE Event not command, pass further
        // pass
    } else if (!ret) {
        LOGE() << "failed midi remote process, err: " << ret.toString();
        // pass
    } else {
        //! NOTE Success midi remote process (the event is command)
        return;
    }

    if (event.isChannelVoice()
        && (event.opcode() == Event::Opcode::NoteOn || event.opcode() == Event::Opcode::NoteOff)) {
        const auto practice = practiceController();
        const auto sessionToken = practice ? practice->midiObservationSessionToken() : 0;
        if (sessionToken != 0) {
            // Sound goes through the default input path below; the practice controller only scores
            muse::async::Async::call(this, [this, event, sessionToken, eventArrivalTime]() {
                const auto practice = practiceController();
                if (!practice) {
                    return;
                }

                const auto playback = playbackController();
                const std::optional<muse::audio::secs_t> playbackPosition = playback
                                                                            ? playback->currentPlaybackPosition()
                                                                            : std::optional<muse::audio::secs_t>();
                const double timestampSeconds = playbackPosition && std::isfinite(*playbackPosition)
                                                ? static_cast<double>(*playbackPosition)
                                                : std::numeric_limits<double>::quiet_NaN();

                const bool noteOn = event.opcode() == Event::Opcode::NoteOn && event.velocity16() != 0;
                practice->addMidiObservationForSession(
                    sessionToken,
                    { event.pitchNote(), event.channel(), noteOn, timestampSeconds, "MIDI", eventArrivalTime });
            }, muse::runtime::mainThreadId());
        }
    }

    muse::async::Async::call(this, [this, event]() {
        const auto context = globalContext();
        auto notation = context ? context->currentNotation() : nullptr;
        if (notation) {
            notation->midiInput()->onMidiEventReceived(event);
        }
    }, muse::runtime::mainThreadId());
}

muse::midi::MidiDeviceID MidiInputOutputController::firstAvailableDeviceId(const muse::midi::MidiDeviceList& devices) const
{
    for (const muse::midi::MidiDevice& device : devices) {
        if (device.id == muse::midi::NONE_DEVICE_ID) {
            continue;
        }

        return device.id;
    }

    return muse::midi::MidiDeviceID();
}
