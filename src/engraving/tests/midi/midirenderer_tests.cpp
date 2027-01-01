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

#include <gtest/gtest.h>

#include <algorithm>
#include <tuple>
#include <vector>

#include "utils/scorerw.h"
#include "engraving/compat/midi/compatmidirender.h"
#include "engraving/rw/mscloader.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/bend.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/noteevent.h"
#include "engraving/dom/ornament.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/tie.h"

using namespace mu::engraving;

class MidiRenderer_Tests : public ::testing::Test
{
};

static const muse::io::path_t MIDIRENDERER_TESTS_DIR("midi/midirenderer_data/");
static constexpr int DEFAULT_CHANNEL = 0;
static constexpr int NOTE_OFF_VOLUME = 0;

static NPlayEvent noteEvent(int pitch, int volume, int channel)
{
    return NPlayEvent(EventType::ME_NOTEON, channel, pitch, volume);
}

/// The first event at `tick`. (`std::multimap::find` may return any of the events with an equal tick.)
static std::multimap<int, NPlayEvent>::iterator findFirstEventAt(std::multimap<int, NPlayEvent>& events, int tick)
{
    auto it = events.lower_bound(tick);
    return it != events.end() && it->first == tick ? it : events.end();
}

static void checkEventInterval(EventsHolder& events, int tickStart, int tickEnd, int pitch, int volume,
                               MidiInstrumentEffect effect = MidiInstrumentEffect::NONE,
                               int channel = DEFAULT_CHANNEL)
{
    auto it = findFirstEventAt(events[channel], tickStart);
    EXPECT_NE(it, events[channel].end());
    if (it == events[channel].end()) {
        return;
    }

    EXPECT_EQ(it->second.pitch(), pitch);
    EXPECT_EQ(it->second.velo(), volume);
    EXPECT_EQ(it->second.channel(), channel);
    EXPECT_EQ(it->second.effect(), effect);

    events[channel].erase(it);

    it = findFirstEventAt(events[channel], tickEnd);
    EXPECT_NE(it, events[channel].end());
    if (it == events[channel].end()) {
        return;
    }

    EXPECT_EQ(it->second.pitch(), pitch);
    EXPECT_EQ(it->second.velo(), NOTE_OFF_VOLUME);
    EXPECT_EQ(it->second.channel(), channel);
    EXPECT_EQ(it->second.effect(), effect);

    events[channel].erase(it);
}

static void checkPitchBend(EventsHolder& events, int tick, int pitchValue, MidiInstrumentEffect effect = MidiInstrumentEffect::NONE,
                           int channel = DEFAULT_CHANNEL)
{
    auto it = findFirstEventAt(events[channel], tick);
    EXPECT_NE(it, events[channel].end());
    if (it == events[channel].end()) {
        return;
    }

    int dataA = pitchValue % 128;
    int dataB = pitchValue / 128;
    EXPECT_EQ(it->second.dataA(), dataA);
    EXPECT_EQ(it->second.dataB(), dataB);
    EXPECT_EQ(it->second.channel(), channel);
    EXPECT_EQ(it->second.effect(), effect);

    events[channel].erase(it);
}

static EventsHolder renderMidiEvents(const muse::io::path_t& fileName, bool eachStringHasChannel = false,
                                     bool instrumentsHaveEffects = false)
{
    MasterScore* score = ScoreRW::readScore(MIDIRENDERER_TESTS_DIR + fileName);
    if (!score) {
        ADD_FAILURE() << "score is null";
        return {};
    }

    EventsHolder events;
    CompatMidiRendererInternal::Context ctx;

    ctx.eachStringHasChannel = eachStringHasChannel;
    ctx.instrumentsHaveEffects = instrumentsHaveEffects;
    CompatMidiRender::renderScore(score, events, ctx, true);

    return events;
}

static EventsHolder renderMidiEventsWithPause(const muse::io::path_t& fileName,
                                              CompatMidiRendererInternal::Context& ctx)
{
    MasterScore* score = ScoreRW::readScore(MIDIRENDERER_TESTS_DIR + fileName);
    if (!score) {
        ADD_FAILURE() << "score is null";
        return {};
    }

    EventsHolder events;
    ctx.applyCaesuras = true;

    CompatMidiRender::renderScore(score, events, ctx, true);

    return events;
}

static EventsHolder getNoteOnEvents(const EventsHolder& events)
{
    EventsHolder filteredEventMap;
    for (size_t i = 0; i < events.size(); ++i) {
        for (auto ev: events[i]) {
            if (ev.second.type() != EventType::ME_NOTEON) {
                continue;
            }
            filteredEventMap[i].insert({ ev.first, ev.second });
        }
    }

    return filteredEventMap;
}

static EventsHolder getControllerEvents(const EventsHolder& events)
{
    EventsHolder filteredEventMap;
    for (size_t i = 0; i < events.size(); ++i) {
        for (auto ev: events[i]) {
            if (ev.second.type() != EventType::ME_CONTROLLER) {
                continue;
            }
            filteredEventMap[i].insert({ ev.first, ev.second });
        }
    }

    return filteredEventMap;
}

TEST_F(MidiRenderer_Tests, mergePitchWheelEvents)
{
    PitchWheelSpecs wheelSpec;
    PitchWheelRenderer render(wheelSpec);

    PitchWheelRenderer::PitchWheelFunction func;
    func.mStartTick = 0;
    func.mEndTick = 100;
    //! y = ax + b
    int a = 1;
    int b = 0;

    auto linearFunc = [ startTick = func.mStartTick, a, b] (uint32_t tick) {
        float x = (float)(tick - startTick);
        float y = a * x + b;
        return (int)y;
    };
    func.func = linearFunc;
    render.addPitchWheelFunction(func, 0, 0, MidiInstrumentEffect::NONE);

    EventsHolder pitchWheelEvents = render.renderPitchWheel();
    EventsHolder noteEvents;
    NPlayEvent note1_ON{ 144, 0, 59, 96 };
    NPlayEvent note1_OFF{ 144, 0, 59, 0 };
    NPlayEvent note2_ON{ 144, 0, 61, 96 };
    NPlayEvent note2_OFF{ 144, 0, 61, 0 };
    noteEvents[DEFAULT_CHANNEL].insert(std::make_pair(0, note1_ON));
    noteEvents[DEFAULT_CHANNEL].insert(std::make_pair(90, note1_OFF));
    noteEvents[DEFAULT_CHANNEL].insert(std::make_pair(200, note2_ON));
    noteEvents[DEFAULT_CHANNEL].insert(std::make_pair(300, note2_OFF));
    noteEvents.mergePitchWheelEvents(pitchWheelEvents);
    EXPECT_NE(noteEvents[DEFAULT_CHANNEL].find(190), noteEvents[DEFAULT_CHANNEL].end());
}

TEST_F(MidiRenderer_Tests, subscriptOperator)
{
    EventsHolder events;
    events[0];
    EXPECT_EQ(events.size(), 1);
    events[1];
    EXPECT_EQ(events.size(), 2);
    events[3];
    EXPECT_EQ(events.size(), 4);
    events[50];
    EXPECT_EQ(events.size(), 51);
    EventsHolder events2;
    events2[10];
    EXPECT_EQ(events2.size(), 11);
    events2[192];
    EXPECT_EQ(events2.size(), 193);
}

TEST_F(MidiRenderer_Tests, oneGuitarNote)
{
    constexpr int defVol = 96; // f

    EventsHolder events = renderMidiEvents("one_guitar_note.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 2);

    checkEventInterval(events, 0, 479, 59, defVol);
}

TEST_F(MidiRenderer_Tests, onePercussionNote)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = renderMidiEvents("one_percussion_note.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 2);

    EXPECT_EQ(findFirstEventAt(events[DEFAULT_CHANNEL], 0)->second, noteEvent(41, defVol, DEFAULT_CHANNEL));
}

TEST_F(MidiRenderer_Tests, graceBeforeBeat)
{
    constexpr int defVol = 96; // f

    EventsHolder events = renderMidiEvents("grace_before_beat.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 6);

    checkEventInterval(events, 0, 239, 59, defVol);
    checkEventInterval(events, 240, 479, 55, defVol);
    checkEventInterval(events, 480, 959, 57, defVol);
}

TEST_F(MidiRenderer_Tests, graceOnBeat)
{
    constexpr int defVol = 96; // f

    EventsHolder events = renderMidiEvents("grace_on_beat.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 6);

    checkEventInterval(events, 0, 479, 59, defVol);
    checkEventInterval(events, 480, 719, 55, defVol);
    checkEventInterval(events, 720, 959, 57, defVol);
}

TEST_F(MidiRenderer_Tests, graceAfter)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = renderMidiEvents("grace_after.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 4);

    checkEventInterval(events, 0, 239, 60, defVol);
    checkEventInterval(events, 240, 479, 62, defVol);
}

TEST_F(MidiRenderer_Tests, graceBeforeBeatGroup)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = renderMidiEvents("grace_before_beat_group.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 8);

    checkEventInterval(events, 0, 359, 60, defVol);
    checkEventInterval(events, 360, 419, 62, defVol);
    checkEventInterval(events, 420, 479, 63, defVol);
    checkEventInterval(events, 480, 959, 64, defVol);
}

TEST_F(MidiRenderer_Tests, graceOnBeatGroup)
{
    constexpr int defVol = 80; // f

    EventsHolder events = renderMidiEvents("grace_on_beat_group.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 8);

    checkEventInterval(events, 0, 479, 60, defVol);
    checkEventInterval(events, 480, 539, 62, defVol);
    checkEventInterval(events, 540, 599, 63, defVol);
    checkEventInterval(events, 600, 959, 64, defVol);
}

TEST_F(MidiRenderer_Tests, graceOnBeatAndGlissando)
{
    constexpr int defVol = 80; // f

    EventsHolder events = renderMidiEvents("grace_on_beat_and_glissando.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 14);

    checkEventInterval(events, 960, 1199, 64, defVol);
    checkEventInterval(events, 1200, 1359, 60, defVol);
    checkEventInterval(events, 1360, 1378, 61, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1380, 1398, 62, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1400, 1418, 63, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1419, 1437, 64, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1440, 1919, 65, defVol);
}

TEST_F(MidiRenderer_Tests, graceBeforeBeatShortNote)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = renderMidiEvents("grace_before_beat_short_note.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 8);

    checkEventInterval(events, 0, 1799, 63, defVol);
    checkEventInterval(events, 1800, 1859, 58, defVol);
    checkEventInterval(events, 1860, 1919, 67, defVol);
    checkEventInterval(events, 1920, 2399, 69, defVol);
}

TEST_F(MidiRenderer_Tests, ghostNote)
{
    constexpr int defVol = 96; // f
    constexpr int ghostVol = defVol * NoteEvent::GHOST_VELOCITY_MULTIPLIER;

    EventsHolder events = renderMidiEvents("ghost_note.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 4);

    checkEventInterval(events, 0, 479, 59, defVol);
    checkEventInterval(events, 480, 959, 57, ghostVol);
}

TEST_F(MidiRenderer_Tests, simpleTremolo)
{
    constexpr int defVol = 96; // f

    EventsHolder events = renderMidiEvents("simple_tremolo.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 8);

    checkEventInterval(events, 0, 239, 59, defVol);
    checkEventInterval(events, 240, 479, 59, defVol);
    checkEventInterval(events, 480, 719, 59, defVol);
    checkEventInterval(events, 720, 959, 59, defVol);
}

TEST_F(MidiRenderer_Tests, legatoGlissando)
{
    constexpr int defVol = 96; // forte

    EventsHolder events = getNoteOnEvents(renderMidiEvents("simple_glissando_legato.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 10);

    checkEventInterval(events, 0, 642, 59, defVol);
    checkEventInterval(events, 643, 747, 58, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 748, 852, 57, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 854, 958, 56, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 960, 1439, 55, defVol, MidiInstrumentEffect::SLIDE);
}

TEST_F(MidiRenderer_Tests, invalidGlissando)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("invalid_glissando.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 4);

    /// glissando is not played because of different start/end note strings
    checkEventInterval(events, 480, 959, 60, defVol);
    checkEventInterval(events, 960, 1439, 57, defVol);
}

TEST_F(MidiRenderer_Tests, sameStringNoEffects)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("channels.mscx", false, false));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 6);

    checkEventInterval(events, 0, 959, 60, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 480, 1439, 64, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 960, 1919, 60, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
}

TEST_F(MidiRenderer_Tests, sameStringWithEffects)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("channels.mscx", false, true));

    EXPECT_EQ(events.size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 4);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 1].size(), 2);

    checkEventInterval(events, 0, 959, 60, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 480, 1439, 64, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 960, 1919, 60, defVol, MidiInstrumentEffect::PALM_MUTE, DEFAULT_CHANNEL + 1);
}

TEST_F(MidiRenderer_Tests, diffStringNoEffects)
{
    constexpr int defVol = 80; // mf

    auto midievents = renderMidiEvents("channels.mscx", true, false);
    EventsHolder events = getNoteOnEvents(midievents);

    EXPECT_EQ(events.size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 4);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 1].size(), 2);

    checkEventInterval(events, 0, 959, 60, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 480, 1439, 64, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 960, 1919, 60, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
}

TEST_F(MidiRenderer_Tests, diffStringWithEffects)
{
    constexpr int defVol = 80; // mf

    auto midiEvents = renderMidiEvents("channels.mscx", true, true);
    EventsHolder events = getNoteOnEvents(midiEvents);

    EXPECT_EQ(events.size(), 3);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 1].size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 2].size(), 2);

    checkEventInterval(events, 0, 959, 60, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 480, 1439, 64, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 960, 1919, 60, defVol, MidiInstrumentEffect::PALM_MUTE, DEFAULT_CHANNEL + 2);
}

TEST_F(MidiRenderer_Tests, tremoloAndGlissando)
{
    constexpr int defVol = 96; // f

    EventsHolder events = getNoteOnEvents(renderMidiEvents("tremolo_and_glissando.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 14);

    checkEventInterval(events, 0, 239, 59, defVol);
    checkEventInterval(events, 240, 479, 59, defVol);
    checkEventInterval(events, 480, 642, 59, defVol);
    checkEventInterval(events, 643, 747, 58, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 748, 852, 57, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 854, 958, 56, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 960, 1439, 55, defVol, MidiInstrumentEffect::SLIDE);
}

TEST_F(MidiRenderer_Tests, slideInFromBelow)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("slide_in_from_below.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 10);

    checkEventInterval(events, 0, 419, 60, defVol);
    checkEventInterval(events, 420, 438, 60, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 440, 458, 61, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 460, 478, 62, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 480, 959, 63, defVol);
}

TEST_F(MidiRenderer_Tests, slideInFromAbove)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("slide_in_from_above.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 10);

    checkEventInterval(events, 0, 419, 60, defVol);
    checkEventInterval(events, 420, 438, 66, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 440, 458, 65, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 460, 478, 64, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 480, 959, 63, defVol);
}

TEST_F(MidiRenderer_Tests, slideOutFromAbove)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("slide_out_from_above.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 10);

    checkEventInterval(events, 0, 419, 60, defVol);
    checkEventInterval(events, 420, 438, 59, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 439, 457, 58, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 459, 477, 57, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 480, 959, 60, defVol);
}

TEST_F(MidiRenderer_Tests, slideOutFromBelow)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("slide_out_from_below.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 10);

    checkEventInterval(events, 0, 419, 60, defVol);
    checkEventInterval(events, 420, 438, 61, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 439, 457, 62, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 459, 477, 63, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 480, 959, 60, defVol);
}

TEST_F(MidiRenderer_Tests, tremoloSlideIn)
{
    constexpr int defVol = 96; // f

    EventsHolder events = getNoteOnEvents(renderMidiEvents("tremolo_and_slide_in.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 14);

    checkEventInterval(events, 0, 298, 59, defVol);
    checkEventInterval(events, 299, 597, 59, defVol);
    checkEventInterval(events, 599, 897, 59, defVol);
    checkEventInterval(events, 901, 919, 56, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 921, 939, 57, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 940, 958, 58, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 960, 1439, 59, defVol);
}

TEST_F(MidiRenderer_Tests, tremoloSlideOut)
{
    constexpr int defVol = 96; // f

    EventsHolder events = getNoteOnEvents(renderMidiEvents("tremolo_and_slide_out.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 20);

    checkEventInterval(events, 0, 263, 59, defVol);
    checkEventInterval(events, 264, 527, 59, defVol);
    checkEventInterval(events, 529, 792, 59, defVol);
    checkEventInterval(events, 794, 1057, 59, defVol);
    checkEventInterval(events, 1059, 1322, 59, defVol);
    checkEventInterval(events, 1324, 1587, 59, defVol);
    checkEventInterval(events, 1589, 1852, 59, defVol);
    checkEventInterval(events, 1860, 1878, 58, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1879, 1897, 57, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1898, 1916, 56, defVol, MidiInstrumentEffect::SLIDE);
}

TEST_F(MidiRenderer_Tests, slideInAndOut)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("slide_in_and_out.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 14);

    checkEventInterval(events, 420, 438, 64, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 440, 458, 65, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 460, 478, 66, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 480, 899, 67, defVol);
    checkEventInterval(events, 900, 918, 68, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 919, 937, 69, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 939, 957, 70, defVol, MidiInstrumentEffect::SLIDE);
}

TEST_F(MidiRenderer_Tests, sameStringDifferentStaves)
{
    constexpr int defVol = 80; // mf

    auto midiEvents = renderMidiEvents("same_string_diff_staves.mscx", true);
    EventsHolder events = getNoteOnEvents(midiEvents);

    EXPECT_EQ(events.size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 4);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 1].size(), 2);

    checkEventInterval(events, 0, 239, 62, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 240, 479, 62, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 0, 1919, 35, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
}

TEST_F(MidiRenderer_Tests, trillOnHiddenStaff)
{
    constexpr int mfVol = 80;
    constexpr int fVol = 96;

    auto midiEvents = renderMidiEvents("trill_on_hidden_staff.mscx");
    EventsHolder events = getNoteOnEvents(midiEvents);

    EXPECT_EQ(events.size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 1].size(), 16);

    checkEventInterval(events, 0, 1919, 60, mfVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 1920, 1979, 79, fVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 1980, 2039, 81, fVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 2040, 2099, 79, fVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 2100, 2159, 81, fVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 2160, 2219, 79, fVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 2220, 2279, 81, fVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 2280, 2339, 79, fVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 2340, 2399, 81, fVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
}

TEST_F(MidiRenderer_Tests, letRingRepeat)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("let_ring_repeat.mscx", true, false));

    EXPECT_EQ(events.size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 4);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 1].size(), 4);

    checkEventInterval(events, 1920, 3840, 60, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 2880, 3840, 64, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 5760, 7680, 60, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 6720, 7680, 64, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
}

TEST_F(MidiRenderer_Tests, letRingLong)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("letring_long.mscx", true, true));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 2);

    checkEventInterval(events, 0, 7680, 69, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
}

TEST_F(MidiRenderer_Tests, slideInLetRing)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("slide_in_letring.mscx", true, true));

    EXPECT_EQ(events.size(), 4);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 1].size(), 6);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 2].size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 3].size(), 2);

    checkEventInterval(events, 420, 438, 72, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 440, 458, 71, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 460, 478, 70, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 480, 1920, 69, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 960, 1920, 67, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 2);
    checkEventInterval(events, 1440, 1920, 62, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 3);
}

TEST_F(MidiRenderer_Tests, slideOutLetRing)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("slide_out_letring.mscx", true, true));

    EXPECT_EQ(events.size(), 4);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 1].size(), 6);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 2].size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 3].size(), 2);

    checkEventInterval(events, 0, 419, 69, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 420, 438, 68, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 439, 457, 67, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 459, 477, 66, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 480, 1440, 52, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 2);
    checkEventInterval(events, 960, 1440, 50, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 3);
}

TEST_F(MidiRenderer_Tests, glissandoLetRing)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("glissando_letring.mscx", true, true));

    EXPECT_EQ(events.size(), 3);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 1].size(), 6);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 2].size(), 2);

    checkEventInterval(events, 0, 320, 69, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 321, 399, 68, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 400, 478, 67, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 480, 1440, 66, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 960, 1440, 60, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 2);
}

TEST_F(MidiRenderer_Tests, slideToTiedNote)
{
    constexpr int defVol = 96; // f

    EventsHolder events = getNoteOnEvents(renderMidiEvents("slide_to_tied_note.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 8);

    checkEventInterval(events, 420, 438, 66, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 440, 458, 67, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 460, 478, 68, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 480, 1919, 69, defVol);
}

TEST_F(MidiRenderer_Tests, twoSlides)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("two_slides.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 16);

    checkEventInterval(events, 1860, 1878, 56, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1880, 1898, 57, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1900, 1918, 58, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1920, 2339, 59, defVol);
    checkEventInterval(events, 2340, 2358, 60, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 2360, 2378, 61, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 2380, 2398, 62, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 2400, 2879, 63, defVol);
}

TEST_F(MidiRenderer_Tests, reducedSlides)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("reduced_slides.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 42);

    /// fret 0: no slides
    checkEventInterval(events, 0, 959, 60, defVol);
    checkEventInterval(events, 960, 1919, 64, defVol);

    /// fret 1: no slides
    checkEventInterval(events, 1920, 2879, 60, defVol);
    checkEventInterval(events, 2880, 3839, 65, defVol);

    /// fret 2: 1 slide
    checkEventInterval(events, 3840, 4739, 60, defVol);
    checkEventInterval(events, 4741, 4799, 65, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 4800, 5759, 66, defVol);

    /// fret 3: 2 slides
    checkEventInterval(events, 5760, 6659, 60, defVol);
    checkEventInterval(events, 6661, 6689, 65, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 6691, 6719, 66, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 6720, 7679, 67, defVol);

    /// fret 4 (or more): 3 slides
    checkEventInterval(events, 7680, 8579, 60, defVol);
    checkEventInterval(events, 8581, 8599, 65, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 8600, 8618, 66, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 8619, 8637, 67, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 8640, 9599, 68, defVol);

    /// fret 0 (but slide in from above) : 3 slides
    checkEventInterval(events, 9600, 10499, 60, defVol);
    checkEventInterval(events, 10501, 10519, 67, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 10520, 10538, 66, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 10539, 10557, 65, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 10560, 11519, 64, defVol);
}

TEST_F(MidiRenderer_Tests, shortNoteBeforeSlide)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("short_note_before_slide.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 20);

    /// 32th note before slide
    checkEventInterval(events, 0, 29, 62, defVol);
    checkEventInterval(events, 31, 39, 72, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 40, 48, 71, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 50, 58, 70, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 60, 539, 69, defVol);

    /// 64th note before slide
    checkEventInterval(events, 1920, 1934, 62, defVol);
    checkEventInterval(events, 1936, 1939, 72, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1940, 1943, 71, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1945, 1948, 70, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1950, 2429, 69, defVol);
}

TEST_F(MidiRenderer_Tests, shortNoteWithSlide)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("short_note_with_slide.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 16);

    /// 32th note with slide
    checkEventInterval(events, 0, 29, 69, defVol);
    checkEventInterval(events, 30, 38, 68, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 39, 47, 67, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 49, 57, 66, defVol, MidiInstrumentEffect::SLIDE);

    /// 64th note with slide
    checkEventInterval(events, 1920, 1934, 69, defVol);
    checkEventInterval(events, 1935, 1938, 68, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1939, 1942, 67, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 1944, 1947, 66, defVol, MidiInstrumentEffect::SLIDE);
}

TEST_F(MidiRenderer_Tests, slideInAfterRest)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = getNoteOnEvents(renderMidiEvents("slide_in_after_rest.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 8);

    checkEventInterval(events, 420, 438, 60, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 440, 458, 61, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 460, 478, 62, defVol, MidiInstrumentEffect::SLIDE);
    checkEventInterval(events, 480, 959, 63, defVol);
}

TEST_F(MidiRenderer_Tests, breathController)
{
    EventsHolder events = getControllerEvents(renderMidiEvents("breath_controller.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 111);

    int prevBreathControllerVal = -1;

    for (auto& ev : events[DEFAULT_CHANNEL]) {
        EXPECT_EQ(ev.second.dataA(), CTRL_BREATH);
        int breathControllerVal = ev.second.dataB();
        EXPECT_TRUE(breathControllerVal > prevBreathControllerVal);
        prevBreathControllerVal = breathControllerVal;
    }
}

TEST_F(MidiRenderer_Tests, caesura)
{
    constexpr int defVol = 80; // mf
    CompatMidiRendererInternal::Context context;

    EventsHolder events = getNoteOnEvents(renderMidiEventsWithPause("caesura.mscx", context));
    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 4);

    // caesuras check
    EXPECT_EQ(CompatMidiRender::tick(context, 0), 0);
    EXPECT_EQ(CompatMidiRender::tick(context, 911), 911);
    EXPECT_EQ(CompatMidiRender::tick(context, 960), 2880);
    EXPECT_EQ(CompatMidiRender::tick(context, 1871), 3791);

    checkEventInterval(events, 0, 911, 64, defVol);
    checkEventInterval(events, 960, 1871, 67, defVol);
}

/*****************************************************************************

   Hairpin + dynamic tests

*****************************************************************************/

TEST_F(MidiRenderer_Tests, hairpinSimple)
{
    EventsHolder events = getNoteOnEvents(renderMidiEvents("hairpin_simple.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 8);

    checkEventInterval(events, 0, 479, 59, 49);
    checkEventInterval(events, 480, 959, 60, 64);
    checkEventInterval(events, 960, 1439, 62, 80);
    checkEventInterval(events, 1440, 1919, 64, 96);
}

TEST_F(MidiRenderer_Tests, hairpinStartDynamicAway)
{
    EventsHolder events = getNoteOnEvents(renderMidiEvents("hairpin_start_dynamic_away.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 12);

    checkEventInterval(events, 0, 479, 60, 112);
    checkEventInterval(events, 480, 959, 59, 112);
    checkEventInterval(events, 960, 1439, 55, 112);
    checkEventInterval(events, 1440, 1919, 52, 91);
    checkEventInterval(events, 1920, 2399, 50, 70);
    checkEventInterval(events, 2400, 2879, 48, 49);
}

TEST_F(MidiRenderer_Tests, hairpinEndDynamicAway)
{
    EventsHolder events = getNoteOnEvents(renderMidiEvents("hairpin_end_dynamic_away.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 10);

    checkEventInterval(events, 0, 479, 60, 112);
    checkEventInterval(events, 480, 959, 59, 104);
    checkEventInterval(events, 960, 1439, 55, 96);
    checkEventInterval(events, 1440, 1919, 52, 96);
    checkEventInterval(events, 1920, 2399, 48, 49);
}

TEST_F(MidiRenderer_Tests, hairpinDynamicJump)
{
    EventsHolder events = getNoteOnEvents(renderMidiEvents("hairpin_dynamic_jump.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 20);

    checkEventInterval(events, 0, 479, 55, 96);
    checkEventInterval(events, 480, 959, 57, 100);
    checkEventInterval(events, 960, 1439, 60, 104);
    checkEventInterval(events, 1440, 1919, 62, 108);
    checkEventInterval(events, 1920, 3839, 60, 80);
    checkEventInterval(events, 3840, 4319, 55, 96);
    checkEventInterval(events, 4320, 4799, 57, 92);
    checkEventInterval(events, 4800, 5279, 60, 88);
    checkEventInterval(events, 5280, 5759, 62, 84);
    checkEventInterval(events, 5760, 7679, 60, 112);
}

TEST_F(MidiRenderer_Tests, hairpinDynamicInside)
{
    EventsHolder events = getNoteOnEvents(renderMidiEvents("hairpin_dynamic_inside.mscx"));

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 14);

    checkEventInterval(events, 0, 479, 60, 80);
    checkEventInterval(events, 480, 959, 62, 85);
    checkEventInterval(events, 960, 1439, 64, 90);
    checkEventInterval(events, 1440, 1919, 65, 49);
    checkEventInterval(events, 1920, 2399, 67, 49);
    checkEventInterval(events, 2400, 2879, 69, 96);
    checkEventInterval(events, 2880, 3359, 71, 96);
}

TEST_F(MidiRenderer_Tests, hairpinTwoInstruments)
{
    EventsHolder events = getNoteOnEvents(renderMidiEvents("hairpin_two_instruments.mscx"));

    EXPECT_EQ(events.size(), 2);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 8);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 1].size(), 8);

    checkEventInterval(events, 0, 479, 60, 80, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 480, 959, 64, 84, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 960, 1439, 67, 88, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 1440, 1919, 72, 92, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);

    checkEventInterval(events, 0, 479, 55, 80, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 480, 959, 55, 80, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 960, 1439, 55, 80, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 1440, 1919, 55, 80, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
}

TEST_F(MidiRenderer_Tests, hammerOnPullOff)
{
    EventsHolder events = getNoteOnEvents(renderMidiEvents("hammer_on_pull_off.mscx", false, true));

    EXPECT_EQ(events.size(), 2);

    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 4);
    EXPECT_EQ(events[DEFAULT_CHANNEL + 1].size(), 8);

    checkEventInterval(events, 0, 479, 52, 80, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 480, 959, 53, 80, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);

    checkEventInterval(events, 960, 1199, 52, 80, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL);
    checkEventInterval(events, 1200, 1439, 53, 80, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 1440, 1679, 55, 80, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 1680, 1919, 53, 80, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
}

TEST_F(MidiRenderer_Tests, vibrato)
{
    constexpr int defVol = 80; // mf
    constexpr int pwReset = 8192;
    EventsHolder events = renderMidiEvents("vibrato.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[DEFAULT_CHANNEL].size(), 68);

    // smallest vibrato
    checkEventInterval(events, 0, 239, 52, defVol);
    checkPitchBend(events,    0, 8192);
    checkPitchBend(events,   10, 8226);
    checkPitchBend(events,   20, 8260);
    checkPitchBend(events,   30, 8294);
    checkPitchBend(events,   40, 8328);
    checkPitchBend(events,   50, 8294);
    checkPitchBend(events,   60, 8260);
    checkPitchBend(events,   70, 8226);
    checkPitchBend(events,   80, 8192);
    checkPitchBend(events,   90, 8158);
    checkPitchBend(events,  100, 8124);
    checkPitchBend(events,  110, 8090);
    checkPitchBend(events,  120, 8056);
    checkPitchBend(events,  130, 8090);
    checkPitchBend(events,  140, 8124);
    checkPitchBend(events,  150, 8158);

    // average vibrato
    checkPitchBend(events, 470, pwReset);
    checkEventInterval(events, 480, 719, 52, defVol);
    checkPitchBend(events,  480, 8192);
    checkPitchBend(events,  490, 8248);
    checkPitchBend(events,  500, 8305);
    checkPitchBend(events,  510, 8362);
    checkPitchBend(events,  520, 8419);
    checkPitchBend(events,  530, 8453);
    checkPitchBend(events,  540, 8396);
    checkPitchBend(events,  550, 8339);
    checkPitchBend(events,  560, 8283);
    checkPitchBend(events,  570, 8226);
    checkPitchBend(events,  580, 8170);
    checkPitchBend(events,  590, 8113);
    checkPitchBend(events,  600, 8056);
    checkPitchBend(events,  610, 7999);
    checkPitchBend(events,  620, 7942);
    checkPitchBend(events,  630, 7954);
    checkPitchBend(events,  640, 8010);
    checkPitchBend(events,  650, 8067);
    checkPitchBend(events,  660, 8124);
    checkPitchBend(events,  670, 8181);

    // wide vibrato
    checkPitchBend(events, 950, pwReset);
    checkEventInterval(events, 960, 1439, 52, defVol);
    checkPitchBend(events,  960, 8029);
    checkPitchBend(events,  970, 8083);
    checkPitchBend(events,  980, 8138);
    checkPitchBend(events,  990, 8192);
    checkPitchBend(events, 1000, 8246);
    checkPitchBend(events, 1010, 8301);
    checkPitchBend(events, 1020, 8355);
    checkPitchBend(events, 1030, 8301);
    checkPitchBend(events, 1040, 8246);
    checkPitchBend(events, 1050, 8192);
    checkPitchBend(events, 1060, 8138);
    checkPitchBend(events, 1070, 8083);
    checkPitchBend(events, 1080, 8029);
    checkPitchBend(events, 1090, 7974);
    checkPitchBend(events, 1100, 7919);
    checkPitchBend(events, 1110, 7865);
    checkPitchBend(events, 1120, 7810);
    checkPitchBend(events, 1130, 7756);
    checkPitchBend(events, 1140, 7701);
    checkPitchBend(events, 1150, 7756);
    checkPitchBend(events, 1160, 7810);
    checkPitchBend(events, 1170, 7865);
    checkPitchBend(events, 1180, 7919);
    checkPitchBend(events, 1190, 7974);

    EXPECT_TRUE(events[DEFAULT_CHANNEL].empty());
}

//! A trill on the first of three tied notes covers the whole tie. If that note is excluded, the next one is struck by itself
TEST_F(MidiRenderer_Tests, playOnPasses_tiedToExcludedTrill)
{
    MasterScore* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-ties.mscx"));
    ASSERT_TRUE(score);

    Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    ASSERT_TRUE(chord);

    Ornament* trill = Factory::createOrnament(chord);
    trill->setSymId(SymId::ornamentTrill);
    chord->add(trill);
    chord->notes().front()->setPlayOnPasses({ 2 });

    EventsHolder events;
    CompatMidiRendererInternal::Context ctx;
    CompatMidiRender::renderScore(score, events, ctx, true);

    std::vector<int> firstPassOnTicks;
    for (const auto& [tick, event] : events[0]) {
        if (tick < 1920 && event.type() == ME_NOTEON && event.velo() > 0) {
            firstPassOnTicks.push_back(tick);
        }
    }

    EXPECT_EQ(firstPassOnTicks, std::vector<int> { 480 });

    delete score;
}

//! A trill on the first of three tied notes covers the whole tie, but only as long as the notes are played
TEST_F(MidiRenderer_Tests, playOnPasses_trillEndsWithTie)
{
    // The index of the note that is played on the second pass only
    for (int restricted : { 0, 1, 2 }) {
        MasterScore* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-ties.mscx"));
        ASSERT_TRUE(score);

        const Measure* measure = score->firstMeasure();
        Chord* chord = measure->findChord(Fraction(0, 1), 0);
        Ornament* trill = Factory::createOrnament(chord);
        trill->setSymId(SymId::ornamentTrill);
        chord->add(trill);
        measure->findChord(Fraction(restricted, 4), 0)->notes().front()->setPlayOnPasses({ 2 });

        EventsHolder events;
        CompatMidiRendererInternal::Context ctx;
        CompatMidiRender::renderScore(score, events, ctx, true);

        const int silentFrom = restricted * 480;
        const int silentTo = silentFrom + 479;
        int sounding = 0;
        int lastTick = 0;
        for (const auto& [tick, event] : events[0]) {
            if (event.type() != ME_NOTEON) {
                continue;
            }

            // [THEN] No trill note is struck while the excluded note would be played
            if (event.velo() > 0) {
                EXPECT_FALSE(tick >= silentFrom && tick <= silentTo) << restricted << " " << tick;
            }

            // [THEN] Notes don't overlap
            sounding += event.velo() > 0 ? 1 : -1;
            EXPECT_LE(sounding, 1) << restricted << " " << tick;
            lastTick = tick;
        }

        // [THEN] Nothing sounds longer than the tied notes
        EXPECT_LE(lastTick, 3840 + 3 * 480) << restricted;

        delete score;
    }
}

//! Three tied quarter notes in a repeated measure. One of them is restricted to the second pass
TEST_F(MidiRenderer_Tests, playOnPasses_tieChain)
{
    using Notes = std::vector<std::pair<int, int> >; // note on and off ticks

    const std::vector<Notes> firstPass = {
        { { 480, 1439 } },
        { { 0, 479 }, { 960, 1439 } },
        { { 0, 959 } },
    };

    for (size_t restricted = 0; restricted < firstPass.size(); ++restricted) {
        MasterScore* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-ties.mscx"));
        ASSERT_TRUE(score);

        Chord* chord = score->firstMeasure()->findChord(Fraction(static_cast<int>(restricted), 4), 0);
        ASSERT_TRUE(chord);
        chord->notes().front()->setPlayOnPasses({ 2 });

        EventsHolder events;
        CompatMidiRendererInternal::Context ctx;
        CompatMidiRender::renderScore(score, events, ctx, true);

        Notes notes;
        int onTick = -1;
        for (const auto& [tick, event] : events[0]) {
            if (event.type() != ME_NOTEON) {
                continue;
            }
            if (event.velo() > 0) {
                onTick = tick;
            } else {
                notes.emplace_back(onTick, tick);
            }
        }

        // The second pass, starting after two measures, plays the whole tie
        Notes expected = firstPass[restricted];
        expected.emplace_back(3840, 5279);

        EXPECT_EQ(notes, expected) << "restricted note " << restricted;

        delete score;
    }
}

//! Quarter notes A, B tied to C, and D, with bends from A to B and from C to D. C is played on the second pass only
TEST_F(MidiRenderer_Tests, playOnPasses_bendOnExcludedTiedNote)
{
    int bendOfB[2] = { 0, 0 };

    for (bool restricted : { false, true }) {
        MasterScore* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-bends.mscx"));
        ASSERT_TRUE(score);

        Measure* measure = score->firstMeasure();
        score->startCmd(TranslatableString::untranslatable("MIDI renderer tests"));
        for (int i : { 0, 2 }) {
            Note* start = measure->findChord(Fraction(i, 4), 0)->notes().front();
            Note* end = measure->findChord(Fraction(i + 1, 4), 0)->notes().front();
            ASSERT_TRUE(score->addGuitarBend(GuitarBendType::BEND, start, end));
        }
        score->endCmd();
        if (restricted) {
            measure->findChord(Fraction(2, 4), 0)->notes().front()->setPlayOnPasses({ 2 });
        }

        EventsHolder events;
        CompatMidiRendererInternal::Context ctx;
        CompatMidiRender::renderScore(score, events, ctx, true);

        for (const auto& [tick, event] : events[0]) {
            if (event.type() != ME_PITCHBEND) {
                continue;
            }
            const int value = event.dataA() + 128 * event.dataB();
            if (tick >= 480 && tick < 960) {
                bendOfB[restricted] = std::max(bendOfB[restricted], value);
            }
            // [THEN] On the first pass C isn't bent towards D
            if (restricted && tick >= 960 && tick < 1440) {
                EXPECT_EQ(value, 8192) << "tick " << tick;
            }
        }

        delete score;
    }

    // [THEN] Excluding C doesn't change how far B is bent
    EXPECT_GT(bendOfB[0], 8192);
    EXPECT_EQ(bendOfB[1], bendOfB[0]);
}

//! A note before two endings, tied into both of them: the tie into the second ending is a partial tie
TEST_F(MidiRenderer_Tests, playOnPasses_partialTieFromExcludedNote)
{
    for (bool restricted : { false, true }) {
        MasterScore* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-volta.mscx"));
        ASSERT_TRUE(score);

        // [GIVEN] The outgoing note is played on the first pass only
        if (restricted) {
            Chord* chord = score->firstMeasure()->findChord(Fraction(3, 4), 0);
            ASSERT_TRUE(chord);
            chord->notes().front()->setPlayOnPasses({ 1 });
        }

        EventsHolder events;
        CompatMidiRendererInternal::Context ctx;
        CompatMidiRender::renderScore(score, events, ctx, true);

        // The second ending is played at the fourth measure of the unrolled score
        bool struck = false;
        for (const auto& [tick, event] : events[0]) {
            struck |= tick == 5760 && event.type() == ME_NOTEON && event.velo() > 0;
        }
        EXPECT_EQ(struck, restricted);

        delete score;
    }
}

static bool isStruckAt(const EventsHolder& events, int tick, int pitch)
{
    for (size_t channel = 0; channel < events.size(); ++channel) {
        for (const auto& [eventTick, event] : events[channel]) {
            if (eventTick == tick && event.type() == ME_NOTEON && event.pitch() == pitch && event.velo() > 0) {
                return true;
            }
        }
    }

    return false;
}

//! Whole notes: A tied into the repeated section B, C, with C partially tied back to B and played on the second pass only
TEST_F(MidiRenderer_Tests, playOnPasses_tieIntoRepeatFromExcludedNote)
{
    MasterScore* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-tie-into-repeat.mscx"));
    ASSERT_TRUE(score);

    const Measure* measure = score->firstMeasure()->nextMeasure()->nextMeasure();
    measure->findChord(measure->tick(), 0)->notes().front()->setPlayOnPasses({ 2 });

    EventsHolder events;
    CompatMidiRendererInternal::Context ctx;
    CompatMidiRender::renderScore(score, events, ctx, true);

    // [THEN] B is held from A on the first pass, and struck by itself after the jump back
    EXPECT_FALSE(isStruckAt(events, 1920, 69));
    EXPECT_TRUE(isStruckAt(events, 3 * 1920, 69));

    delete score;
}

//! The same pitch twice in a chord, where the longer note is played on the second pass only
TEST_F(MidiRenderer_Tests, playOnPasses_unisonWithExcludedNote)
{
    MasterScore* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-ties.mscx"));
    ASSERT_TRUE(score);

    Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    Note* longNote = chord->notes().front();
    longNote->setPlayOnPasses({ 2 });

    Note* shortNote = Factory::createNote(chord);
    shortNote->setTrack(chord->track());
    shortNote->setPitch(longNote->pitch());
    shortNote->setTpcFromPitch();
    chord->add(shortNote);

    EventsHolder events;
    CompatMidiRendererInternal::Context ctx;
    CompatMidiRender::renderScore(score, events, ctx, true);

    // [THEN] On the first pass the other note is still struck, on the second one only the longer note is
    EXPECT_TRUE(isStruckAt(events, 0, 72));
    EXPECT_EQ(std::count_if(events[0].begin(), events[0].end(), [](const auto& pair) {
        return pair.first == 3840 && pair.second.type() == ME_NOTEON && pair.second.velo() > 0;
    }), 1);

    delete score;
}

//! Adds two tied notes, each with the same pitch as the first two of three tied quarter notes
static void addShorterTiedUnison(const Measure* measure)
{
    std::vector<Note*> shortNotes;
    for (int quarter : { 0, 1 }) {
        Chord* chord = measure->findChord(Fraction(quarter, 4), 0);
        Note* note = Factory::createNote(chord);
        note->setTrack(chord->track());
        note->setPitch(72);
        note->setTpcFromPitch();
        chord->add(note);
        shortNotes.push_back(note);
    }

    Tie* tie = Factory::createTie(shortNotes[0]);
    tie->setTrack(shortNotes[0]->track());
    tie->setStartNote(shortNotes[0]);
    tie->setEndNote(shortNotes[1]);
    tie->setTick(shortNotes[0]->tick());
    tie->setTick2(shortNotes[1]->tick());
    shortNotes[0]->setTieFor(tie);
    shortNotes[1]->setTieBack(tie);
}

//! Two tied notes, each with the same pitch as the first two of three tied quarter notes. The second one
//! of the longer tie is played on the second pass only
TEST_F(MidiRenderer_Tests, playOnPasses_tiedUnisonWithExcludedNote)
{
    MasterScore* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-ties.mscx"));
    ASSERT_TRUE(score);

    const Measure* measure = score->firstMeasure();
    measure->findChord(Fraction(1, 4), 0)->notes().front()->setPlayOnPasses({ 2 });

    addShorterTiedUnison(measure);

    EventsHolder events;
    CompatMidiRendererInternal::Context ctx;
    CompatMidiRender::renderScore(score, events, ctx, true);

    // [THEN] On the first pass the shorter tie continues by itself while the longer one is silent
    EXPECT_TRUE(isStruckAt(events, 0, 72));
    EXPECT_TRUE(isStruckAt(events, 480, 72));
    EXPECT_TRUE(isStruckAt(events, 960, 72));

    // [THEN] On the second pass the longer tie is held
    EXPECT_TRUE(isStruckAt(events, 3840, 72));
    EXPECT_FALSE(isStruckAt(events, 3840 + 480, 72));
    EXPECT_FALSE(isStruckAt(events, 3840 + 960, 72));

    delete score;
}

//! Like above, but the first note of the longer tie is played on the first pass only
TEST_F(MidiRenderer_Tests, playOnPasses_tiedUnisonReplacedOnOnePass)
{
    MasterScore* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-ties.mscx"));
    ASSERT_TRUE(score);

    const Measure* measure = score->firstMeasure();
    measure->findChord(Fraction(0, 4), 0)->notes().front()->setPlayOnPasses({ 1 });
    measure->findChord(Fraction(1, 4), 0)->notes().front()->setPlayOnPasses({ 2 });
    addShorterTiedUnison(measure);

    EventsHolder events;
    CompatMidiRendererInternal::Context ctx;
    CompatMidiRender::renderScore(score, events, ctx, true);

    // [THEN] On the first pass the longer tie ends after its first note, so the shorter one continues by itself
    EXPECT_TRUE(isStruckAt(events, 0, 72));
    EXPECT_TRUE(isStruckAt(events, 480, 72));
    EXPECT_TRUE(isStruckAt(events, 960, 72));

    delete score;
}

//! Three tied quarter notes with a trill on the second one, which is played on the second pass only
TEST_F(MidiRenderer_Tests, playOnPasses_trillOnExcludedTiedNote)
{
    using Notes = std::vector<std::tuple<int, int, int> >; // tick, pitch, velocity
    Notes expected;

    for (bool restricted : { false, true }) {
        MasterScore* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-ties.mscx"));
        ASSERT_TRUE(score);

        Chord* chord = score->firstMeasure()->findChord(Fraction(1, 4), 0);
        Ornament* trill = Factory::createOrnament(chord);
        trill->setSymId(SymId::ornamentTrill);
        chord->add(trill);
        if (restricted) {
            chord->notes().front()->setPlayOnPasses({ 2 });
        }

        EventsHolder events;
        CompatMidiRendererInternal::Context ctx;
        CompatMidiRender::renderScore(score, events, ctx, true);

        Notes secondPass;
        for (const auto& [tick, event] : events[0]) {
            if (event.type() == ME_NOTEON && tick >= 3840) {
                secondPass.emplace_back(tick, event.pitch(), event.velo());
            }
        }

        // [THEN] The second pass sounds the same as without the restriction
        if (restricted) {
            EXPECT_EQ(secondPass, expected);
        } else {
            ASSERT_FALSE(secondPass.empty());
            expected = secondPass;
        }

        delete score;
    }
}

//! Three tied quarter notes with an old-style bend on the first. The second one is played on the second pass only
TEST_F(MidiRenderer_Tests, playOnPasses_oldBendOnExcludedTiedNote)
{
    MasterScore* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-ties.mscx"));
    ASSERT_TRUE(score);

    const Measure* measure = score->firstMeasure();
    Note* note = measure->findChord(Fraction(0, 1), 0)->notes().front();
    Bend* bend = Factory::createBend(note);
    bend->setTrack(note->track());
    bend->points() = { PitchValue(0, 0), PitchValue(60, 100) };
    note->add(bend);
    measure->findChord(Fraction(1, 4), 0)->notes().front()->setPlayOnPasses({ 2 });

    EventsHolder events;
    CompatMidiRendererInternal::Context ctx;
    CompatMidiRender::renderScore(score, events, ctx, true);

    // [THEN] On the first pass the pitch wheel is only moved while the first note sounds
    bool bent = false;
    for (const auto& [tick, event] : events[0]) {
        if (event.type() == ME_PITCHBEND && tick < 1920) {
            const int value = event.dataB() * 128 + event.dataA();
            bent |= value != 8192;
            EXPECT_TRUE(tick <= 480 || value == 8192) << tick << " " << value;
        }
    }
    EXPECT_TRUE(bent);

    delete score;
}

//! The events of a two-note tremolo belong to its first chord. A restriction to the pass being played doesn't shorten them
TEST_F(MidiRenderer_Tests, playOnPasses_twoNoteTremolo)
{
    std::vector<std::tuple<int, int, int> > expected; // tick, pitch, velocity

    for (bool restricted : { false, true }) {
        MasterScore* score = ScoreRW::readScore(muse::io::path_t("compat114_data/tremolo2notes-ref.mscx"));
        ASSERT_TRUE(score);

        int tremoloCount = 0;
        for (Segment* seg = score->firstSegment(SegmentType::ChordRest); seg; seg = seg->next1(SegmentType::ChordRest)) {
            EngravingItem* item = seg->element(0);
            if (item && item->isChord() && toChord(item)->tremoloTwoChord()) {
                ++tremoloCount;
                if (restricted) {
                    toChord(item)->notes().front()->setPlayOnPasses({ 1 });
                }
            }
        }
        ASSERT_GT(tremoloCount, 0);

        EventsHolder events;
        CompatMidiRendererInternal::Context ctx;
        CompatMidiRender::renderScore(score, events, ctx, true);

        std::vector<std::tuple<int, int, int> > notes;
        for (const auto& [tick, event] : events[0]) {
            if (event.type() == ME_NOTEON) {
                notes.emplace_back(tick, event.pitch(), event.velo());
            }
        }

        if (restricted) {
            EXPECT_EQ(notes, expected);
        } else {
            ASSERT_FALSE(notes.empty());
            expected = notes;
        }

        delete score;
    }
}

//! Quarter notes A, B tied to C, and D, with a glissando from C to D. B is played on the second pass only
TEST_F(MidiRenderer_Tests, playOnPasses_glissandoOnStruckTiedNote)
{
    MasterScore* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-glissando.mscx"));
    ASSERT_TRUE(score);

    Chord* chord = score->firstMeasure()->findChord(Fraction(1, 4), 0);
    ASSERT_TRUE(chord);
    chord->notes().front()->setPlayOnPasses({ 2 });

    EventsHolder events;
    CompatMidiRendererInternal::Context ctx;
    CompatMidiRender::renderScore(score, events, ctx, true);

    // [THEN] On the first pass C is struck by itself, on the second one it is held from B
    EXPECT_TRUE(isStruckAt(events, 960, 74));
    EXPECT_FALSE(isStruckAt(events, 3840 + 960, 74));

    delete score;
}

//! Three tied quarter notes, the last one with a slide out. The second one is played on the second pass only
TEST_F(MidiRenderer_Tests, playOnPasses_slideOutOnStruckTiedNote)
{
    MasterScore* score = ScoreRW::readScore(muse::io::path_t("unrollrepeats_data/play-on-passes-ties.mscx"));
    ASSERT_TRUE(score);

    const Measure* measure = score->firstMeasure();
    measure->findChord(Fraction(1, 4), 0)->notes().front()->setPlayOnPasses({ 2 });
    measure->findChord(Fraction(2, 4), 0)->notes().front()->attachSlide(Note::SlideType::DownFromNote);

    EventsHolder events;
    CompatMidiRendererInternal::Context ctx;
    CompatMidiRender::renderScore(score, events, ctx, true);

    // [THEN] On the first pass the last note is struck by itself, on the second one it is held from the one before
    EXPECT_TRUE(isStruckAt(events, 960, 72));
    EXPECT_FALSE(isStruckAt(events, 3840 + 960, 72));

    delete score;
}
