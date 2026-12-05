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

#include "event.h"

#include <algorithm>

#include "dom/note.h"
#include "dom/sig.h"

namespace mu::engraving {
//---------------------------------------------------------
//   Event::Event
//---------------------------------------------------------

Event::Event()
{
    _type            = 0;
    _ontime          = -1;
    _noquantOntime   = 0;
    _noquantDuration = 0;
    _channel         = 0;
    _a               = 0;
    _b               = 0;
    _duration        = 0;
    _tpc             = 0;
    _voice           = 0;
    _edata           = 0;
    _len             = 0;
    _metaType        = 0;
    _note            = 0;
    _tuning          = 0.0;
}

Event::Event(int t)
{
    _type            = t;
    _ontime          = -1;
    _noquantOntime   = 0;
    _noquantDuration = 0;
    _channel         = 0;
    _a               = 0;
    _b               = 0;
    _duration        = 0;
    _tpc             = 0;
    _voice           = 0;
    _edata           = 0;
    _len             = 0;
    _metaType        = 0;
    _note            = 0;
    _tuning          = 0.0;
}

Event::Event(const Event& e)
    : PlayEvent(e)
{
    _type       = e._type;
    _ontime     = e._ontime;
    _noquantOntime   = e._noquantOntime;
    _noquantDuration = e._noquantDuration;
    _channel    = e._channel;
    _a          = e._a;
    _b          = e._b;
    _duration   = e._duration;
    _tpc        = e._tpc;
    _voice      = e._voice;
    _notes      = e._notes;
    if (e._edata) {
        _edata = new unsigned char[e._len + 1];      // don’t forget trailing zero
        memcpy(_edata, e._edata, e._len + 1);
    } else {
        _edata = 0;
    }
    _len        = e._len;
    _metaType   = e._metaType;
    _note       = e._note;
    _tuning     = e._tuning;
}

Event::~Event()
{
    delete[] _edata;
}

//---------------------------------------------------------
//   NPlayEvent::NPlayEvent (beatType2metronomeEvent)
//---------------------------------------------------------

NPlayEvent::NPlayEvent(BeatType beatType)
{
    setType(ME_TICK2);
    setVelo(127);
    switch (beatType) {
    case BeatType::DOWNBEAT:
        setType(ME_TICK1);
        break;
    case BeatType::SIMPLE_STRESSED:
    case BeatType::COMPOUND_STRESSED:
        // use defaults
        break;
    case BeatType::SIMPLE_UNSTRESSED:
    case BeatType::COMPOUND_UNSTRESSED:
        setVelo(80);
        break;
    case BeatType::COMPOUND_SUBBEAT:
        setVelo(25);
        break;
    case BeatType::SUBBEAT:
        setVelo(15);
        break;
    }
}

//---------------------------------------------------------
//   isMuted
//---------------------------------------------------------

bool NPlayEvent::isMuted() const
{
    //! TODO

//    const Note* n = note();
//    if (n) {
//        MasterScore* cs = n->masterScore();
//        Staff* staff = n->staff();
//        Instrument* instr = staff->part()->instrument(n->tick());
//        const Channel* a = instr->playbackChannel(n->subchannel(), cs);
//        return a->mute() || a->soloMute() || !staff->playbackVoice(n->voice());
//    }

//    const Harmony* h = harmony();
//    if (h) {
//        const Channel* hCh = h->part()->harmonyChannel();
//        if (hCh) { //if there is a harmony channel
//            const Channel* pCh = h->masterScore()->playbackChannel(hCh);
//            return pCh->mute() || pCh->soloMute();
//        }
//    }

    return false;
}

//---------------------------------------------------------
//   dump
//---------------------------------------------------------

void Event::dump() const
{
    printf("event ");
    switch (_type) {
    case ME_NOTEON:     printf("noteon    ");
        break;
    case ME_CONTROLLER: printf("controller");
        break;
    case ME_PROGRAM:    printf("program   ");
        break;
    default:            printf("0x%02x    ", _type);
        break;
    }
    printf(" 0x%02x 0x%02x\n", _a, _b);
}

bool Event::operator==(const Event&) const
{
    return false;             // TODO
}

//---------------------------------------------------------
// insert
//---------------------------------------------------------

void EventList::insert(const Event& e)
{
    int ontime = e.ontime();
    if (!empty() && back().ontime() > ontime) {
        for (auto i = begin(); i != end(); ++i) {
            if (i->ontime() > ontime) {
                std::vector<Event>::insert(i, e);
                return;
            }
        }
    }
    push_back(e);
}

EventsHolder::events_multimap_t& EventsHolder::operator[](std::size_t idx)
{
    if (size() == 0) {
        _channels.emplace_back();
    }
    if (idx >= size()) {
        auto diff = idx - size();
        do {
            _channels.emplace_back();
        } while (diff-- != 0);
    }
    return _channels[idx];
}

const EventsHolder::events_multimap_t& EventsHolder::operator[](std::size_t idx) const
{
    // Since EventsHolder acts more like a vector
    // Using const subscript operator for a nonexistent element is UB
    /*
     * cppreference.com
     * Unlike std::map::operator[], this operator never inserts a new element into the container.
     * Accessing a nonexistent element through this operator is undefined behavior.
     */
    assert(idx < size());
    return _channels[idx];
}

void EventsHolder::mergePitchWheelEvents(EventsHolder& pitchWheelEvents)
{
    for (size_t i = 0; i < size(); ++i) {
        for (const auto& eventPair : _channels[i]) {
            const auto& event = eventPair.second;
            const auto& tick = eventPair.first;
            if (event.type() == ME_NOTEON && event.velo() != 0) {
                const auto& pwEvent = muse::findLess(pitchWheelEvents[i], tick);
                if (pwEvent != pitchWheelEvents[i].end()
                    && pwEvent->second.type() == ME_PITCHBEND) {
                    PitchWheelSpecs specs;
                    NPlayEvent pwReset(ME_PITCHBEND, (uint8_t)i, specs.mLimit % 128, specs.mLimit / 128);
                    pwReset.setOriginatingStaff(pwEvent->second.getOriginatingStaff());

                    int tickForPwReset = 0;
                    if (tick - specs.mStep > pwEvent->first) {
                        tickForPwReset = tick - specs.mStep;
                    } else {
                        tickForPwReset = (tick + pwEvent->first) / 2;
                    }

                    _channels[i].insert(std::pair<int, NPlayEvent>(tickForPwReset, pwReset));
                }
            }
        }
        _channels[i].merge(pitchWheelEvents[i]);
    }
}

//---------------------------------------------------------
//   class EventsHolder::fixupMIDI
//---------------------------------------------------------

void EventsHolder::fixupMIDI()
{
    using TimedEvent = events_multimap_t::value_type;
    struct PitchState {
        // The first attack can be restruck. Simultaneous voices keep their own releases.
        std::vector<const TimedEvent*> sounding;
        size_t restrikes = 0;
    };

    for (auto& channel : _channels) {
        PitchState pitches[128];
        for (auto& item : channel) {
            auto& [tick, event] = item;
            if (event.type() != ME_NOTEON) {
                continue;
            }

            PitchState& pitch = pitches[event.pitch()];
            auto& sounding = pitch.sounding;
            if (event.velo() > 0) {
                if (sounding.empty() || sounding.front()->first == tick) {
                    sounding.push_back(&item);
                } else {
                    event.setDiscard(sounding.front()->second.getOriginatingStaff() + 1);
                    sounding.front() = &item;
                    ++pitch.restrikes;
                }
                continue;
            }

            if (sounding.empty()) {
                event.setDiscard(1);
                continue;
            }
            auto unison = std::find_if(sounding.begin() + 1, sounding.end(), [&](const TimedEvent* on) {
                const NPlayEvent& attack = on->second;
                return attack.note() == event.note() && attack.harmony() == event.harmony()
                       && attack.getOriginatingStaff() == event.getOriginatingStaff();
            });
            if (unison != sounding.end()) {
                sounding.erase(unison);
            } else if (pitch.restrikes > 0) {
                // The exporter already supplies a note-off for each restrike.
                event.setDiscard(1);
                --pitch.restrikes;
            } else {
                event.setOriginatingStaff(sounding.front()->second.getOriginatingStaff());
                sounding.front() = sounding.back();
                sounding.pop_back();
            }
        }
    }
}
}
