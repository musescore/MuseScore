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

#include "utils/scorerw.h"
#include "engraving/compat/midi/compatmidirender.h"
#include "engraving/rw/mscloader.h"

using namespace mu::engraving;

class MidiRendererBend_Tests : public ::testing::Test
{
};

static const muse::io::path_t MIDIRENDERER_BEND_TESTS_DIR("midi/midirenderer_bend_data/");
static constexpr int DEFAULT_CHANNEL = 0;
static constexpr int NOTE_OFF_VOLUME = 0;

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

static void checkPitchBendInterval(EventsHolder& events, int startTick, int endTick, int step, int pitchValue,
                                   MidiInstrumentEffect effect = MidiInstrumentEffect::NONE,
                                   int channel = DEFAULT_CHANNEL)
{
    for (int tick = startTick; tick <= endTick; tick += step) {
        checkPitchBend(events, tick, pitchValue, effect, channel);
    }
}

static EventsHolder renderMidiEvents(const muse::io::path_t& fileName, bool eachStringHasChannel = false,
                                     bool instrumentsHaveEffects = false)
{
    MasterScore* score = ScoreRW::readScore(MIDIRENDERER_BEND_TESTS_DIR + fileName);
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

TEST_F(MidiRendererBend_Tests, simple)
{
    constexpr int defVol = 80; // mf
    constexpr int pwReset = 8192;

    EventsHolder events = renderMidiEvents("simple.mscx", true, true);

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 79);

    /// bend with startFactor 0, endFactor 1
    checkEventInterval(events, 0, 239, 52, defVol);
    checkPitchBend(events, 0, 8192);
    checkPitchBend(events, 10, 8201);
    checkPitchBend(events, 20, 8229);
    checkPitchBend(events, 30, 8277);
    checkPitchBend(events, 40, 8343);
    checkPitchBend(events, 50, 8429);
    checkPitchBend(events, 60, 8533);
    checkPitchBend(events, 70, 8656);
    checkPitchBend(events, 80, 8798);
    checkPitchBend(events, 90, 8960);
    checkPitchBend(events, 100, 9140);
    checkPitchBend(events, 110, 9339);

    checkPitchBendInterval(events, 120, 230, 10, 9557);

    /// bend with startFactor 0.25, endFactor 0.75
    checkPitchBend(events, 470, pwReset);
    checkEventInterval(events, 480, 719, 52, defVol);
    checkPitchBend(events, 510, 8192);
    checkPitchBend(events, 520, 8229);
    checkPitchBend(events, 530, 8343);
    checkPitchBend(events, 540, 8533);
    checkPitchBend(events, 550, 8798);
    checkPitchBend(events, 560, 9140);

    checkPitchBendInterval(events, 570, 710, 10, 9557);

    /// bend with 2+1/4 tones
    checkPitchBend(events, 950, pwReset);
    checkEventInterval(events, 960, 1199, 52, defVol);
    checkPitchBend(events, 960, 8192);
    checkPitchBend(events, 970, 8213);
    checkPitchBend(events, 980, 8277);
    checkPitchBend(events, 990, 8384);
    checkPitchBend(events, 1000, 8533);
    checkPitchBend(events, 1010, 8725);
    checkPitchBend(events, 1020, 8960);
    checkPitchBend(events, 1030, 9237);
    checkPitchBend(events, 1040, 9557);
    checkPitchBend(events, 1050, 9920);
    checkPitchBend(events, 1060, 10325);
    checkPitchBend(events, 1070, 10773);
    checkPitchBendInterval(events, 1080, 1190, 10, 11264);

    EXPECT_EQ(events[0].size(), 2);
}

TEST_F(MidiRendererBend_Tests, combined)
{
    constexpr int defVol = 80; // mf
    constexpr int pwReset = 8192;

    EventsHolder events = renderMidiEvents("combined.mscx", true, true);

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 131);

    /// bend+bend
    checkEventInterval(events, 0, 479, 52, defVol);
    checkPitchBend(events, 0, 8192);
    checkPitchBend(events, 10, 8201);
    checkPitchBend(events, 20, 8229);
    checkPitchBend(events, 30, 8277);
    checkPitchBend(events, 40, 8343);
    checkPitchBend(events, 50, 8429);
    checkPitchBend(events, 60, 8533);
    checkPitchBend(events, 70, 8656);
    checkPitchBend(events, 80, 8798);
    checkPitchBend(events, 90, 8960);
    checkPitchBend(events, 100, 9140);
    checkPitchBend(events, 110, 9339);
    checkPitchBend(events, 120, 9557); /// 1 tone up
    checkPitchBend(events, 130, 9566);
    checkPitchBend(events, 140, 9595);
    checkPitchBend(events, 150, 9642);
    checkPitchBend(events, 160, 9709);
    checkPitchBend(events, 170, 9794);
    checkPitchBend(events, 180, 9898);
    checkPitchBend(events, 190, 10021);
    checkPitchBend(events, 200, 10164);
    checkPitchBend(events, 210, 10325);
    checkPitchBend(events, 220, 10505);
    checkPitchBend(events, 230, 10704);
    checkPitchBendInterval(events, 240, 470, 10, 10922); /// 2 tones up

    /// bend+release
    checkPitchBend(events, 710, pwReset);
    checkEventInterval(events, 720, 1199, 52, defVol);
    checkPitchBend(events, 750, 8192);
    checkPitchBend(events, 760, 8258);
    checkPitchBend(events, 770, 8457);
    checkPitchBend(events, 780, 8789);
    checkPitchBend(events, 790, 9253);
    checkPitchBend(events, 800, 9851);
    checkPitchBendInterval(events, 810, 840, 10, 10581);
    checkPitchBend(events, 850, 10576);
    checkPitchBend(events, 860, 10562);
    checkPitchBend(events, 870, 10538);
    checkPitchBend(events, 880, 10505);
    checkPitchBend(events, 890, 10462);
    checkPitchBend(events, 900, 10410);
    checkPitchBend(events, 910, 10349);
    checkPitchBend(events, 920, 10277);
    checkPitchBend(events, 930, 10197);
    checkPitchBend(events, 940, 10107);
    checkPitchBend(events, 950, 10007);
    checkPitchBendInterval(events, 960, 1190, 10, 9898);

    /// bend+note
    checkPitchBend(events, 1430, pwReset);
    checkEventInterval(events, 1440, 1679, 52, defVol);
    checkPitchBend(events, 1440, 8192);
    checkPitchBend(events, 1450, 8201);
    checkPitchBend(events, 1460, 8229);
    checkPitchBend(events, 1470, 8277);
    checkPitchBend(events, 1480, 8343);
    checkPitchBend(events, 1490, 8429);
    checkPitchBend(events, 1500, 8533);
    checkPitchBend(events, 1510, 8656);
    checkPitchBend(events, 1520, 8798);
    checkPitchBend(events, 1530, 8960);
    checkPitchBend(events, 1540, 9140);
    checkPitchBend(events, 1550, 9339);
    checkPitchBendInterval(events, 1560, 1670, 10, 9557);

    checkPitchBend(events, 1675, pwReset);
    checkEventInterval(events, 1680, 1919, 52, defVol);

    EXPECT_EQ(events[0].size(), 3);
}

TEST_F(MidiRendererBend_Tests, tied)
{
    constexpr int defVol = 80; // mf
    EventsHolder events = renderMidiEvents("tied.mscx", true, true);

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 75);

    checkEventInterval(events, 0, 1919, 52, defVol);
    checkPitchBend(events, 0, 8192);
    checkPitchBend(events, 10, 8196);
    checkPitchBend(events, 20, 8210);
    checkPitchBend(events, 30, 8234);
    checkPitchBend(events, 40, 8267);
    checkPitchBend(events, 50, 8310);
    checkPitchBend(events, 60, 8362);
    checkPitchBend(events, 70, 8424);
    checkPitchBend(events, 80, 8495);
    checkPitchBend(events, 90, 8576);

    checkPitchBend(events, 100, 8666);
    checkPitchBend(events, 110, 8765);
    checkPitchBend(events, 120, 8874);
    checkPitchBend(events, 130, 8993);
    checkPitchBend(events, 140, 9121);
    checkPitchBend(events, 150, 9258);
    checkPitchBend(events, 160, 9405);
    checkPitchBend(events, 170, 9562);
    checkPitchBend(events, 180, 9728);
    checkPitchBend(events, 190, 9903);

    checkPitchBend(events, 200, 10088);
    checkPitchBend(events, 210, 10282);
    checkPitchBend(events, 220, 10486);
    checkPitchBend(events, 230, 10699);
    checkPitchBendInterval(events, 240, 470, 10, 10922);

    checkPitchBend(events, 480, 10922);
    checkPitchBend(events, 490, 10917);
    checkPitchBend(events, 500, 10903);
    checkPitchBend(events, 510, 10880);
    checkPitchBend(events, 520, 10846);
    checkPitchBend(events, 530, 10804);
    checkPitchBend(events, 540, 10752);
    checkPitchBend(events, 550, 10690);
    checkPitchBend(events, 560, 10619);
    checkPitchBend(events, 570, 10538);
    checkPitchBend(events, 580, 10448);
    checkPitchBend(events, 590, 10349);

    checkPitchBend(events, 600, 10240);
    checkPitchBend(events, 610, 10121);
    checkPitchBend(events, 620, 9993);
    checkPitchBend(events, 630, 9856);
    checkPitchBend(events, 640, 9709);
    checkPitchBend(events, 650, 9552);
    checkPitchBend(events, 660, 9386);
    checkPitchBend(events, 670, 9211);
    checkPitchBend(events, 680, 9026);
    checkPitchBend(events, 690, 8832);

    checkPitchBend(events, 700, 8628);
    checkPitchBend(events, 710, 8414);
    checkPitchBend(events, 720, 8192);

    EXPECT_EQ(events[0].size(), 0);
}

TEST_F(MidiRendererBend_Tests, prebend)
{
    constexpr int defVol = 80; // mf
    constexpr int pwReset = 8192;

    EventsHolder events = renderMidiEvents("prebend.mscx", true, true);

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 57);

    /// prebend only
    checkEventInterval(events, 0, 239, 52, defVol);

    /// prebend+bend
    checkEventInterval(events, 480, 719, 52, defVol);
    checkPitchBend(events, 480, 8192);
    checkPitchBend(events, 490, 8201);
    checkPitchBend(events, 500, 8229);
    checkPitchBend(events, 510, 8277);
    checkPitchBend(events, 520, 8343);
    checkPitchBend(events, 530, 8429);
    checkPitchBend(events, 540, 8533);
    checkPitchBend(events, 550, 8656);
    checkPitchBend(events, 560, 8798);
    checkPitchBend(events, 570, 8960);
    checkPitchBend(events, 580, 9140);
    checkPitchBend(events, 590, 9339);
    checkPitchBendInterval(events, 600, 710, 10, 9557);

    /// prebend+tie+bend
    checkPitchBend(events, 950, pwReset);
    checkEventInterval(events, 960, 1319, 52, defVol);
    checkPitchBend(events, 1080, 8192);
    checkPitchBend(events, 1090, 8201);
    checkPitchBend(events, 1100, 8229);
    checkPitchBend(events, 1110, 8277);
    checkPitchBend(events, 1120, 8343);
    checkPitchBend(events, 1130, 8429);
    checkPitchBend(events, 1140, 8533);
    checkPitchBend(events, 1150, 8656);
    checkPitchBend(events, 1160, 8798);
    checkPitchBend(events, 1170, 8960);
    checkPitchBend(events, 1180, 9140);
    checkPitchBend(events, 1190, 9339);
    checkPitchBendInterval(events, 1200, 1319, 10, 9557);

    EXPECT_EQ(events[0].size(), 2);
}

TEST_F(MidiRendererBend_Tests, slightbend)
{
    constexpr int defVol = 80; // mf
    constexpr int pwReset = 8192;

    EventsHolder events = renderMidiEvents("slightbend.mscx", true, true);

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 47);

    /// slight bend 0 -> 1
    checkEventInterval(events, 0, 119, 52, defVol);
    checkPitchBend(events, 0, 8192);
    checkPitchBend(events, 10, 8194);
    checkPitchBend(events, 20, 8201);
    checkPitchBend(events, 30, 8213);
    checkPitchBend(events, 40, 8229);
    checkPitchBend(events, 50, 8251);
    checkPitchBend(events, 60, 8277);
    checkPitchBend(events, 70, 8308);
    checkPitchBend(events, 80, 8343);
    checkPitchBend(events, 90, 8384);
    checkPitchBend(events, 100, 8429);
    checkPitchBend(events, 110, 8478);

    /// slight bend 0.25 -> 0.75
    checkPitchBend(events, 230, pwReset);
    checkEventInterval(events, 240, 359, 52, defVol);
    checkPitchBend(events, 270, 8192);
    checkPitchBend(events, 280, 8201);
    checkPitchBend(events, 290, 8229);
    checkPitchBend(events, 300, 8277);
    checkPitchBend(events, 310, 8343);
    checkPitchBend(events, 320, 8429);
    checkPitchBendInterval(events, 330, 350, 10, 8533);

    /// slight bend + note
    checkPitchBend(events, 470, pwReset);
    checkEventInterval(events, 480, 599, 52, defVol);
    checkPitchBend(events, 480, 8192);
    checkPitchBend(events, 490, 8194);
    checkPitchBend(events, 500, 8201);
    checkPitchBend(events, 510, 8213);
    checkPitchBend(events, 520, 8229);
    checkPitchBend(events, 530, 8251);
    checkPitchBend(events, 540, 8277);
    checkPitchBend(events, 550, 8308);
    checkPitchBend(events, 560, 8343);
    checkPitchBend(events, 570, 8384);
    checkPitchBend(events, 580, 8429);
    checkPitchBend(events, 590, 8478);
    checkPitchBend(events, 595, pwReset);
    checkEventInterval(events, 600, 719, 52, defVol);
    EXPECT_EQ(events[0].size(), 3);
}

TEST_F(MidiRendererBend_Tests, slides)
{
    constexpr int defVol = 80; // mf
    constexpr int pwReset = 8192;

    EventsHolder events = renderMidiEvents("slides.mscx", true, true);

    EXPECT_EQ(events.size(), 4);
    EXPECT_EQ(events[0].size(), 51);
    EXPECT_EQ(events[1].size(), 18);
    EXPECT_EQ(events[2].size(), 3);
    EXPECT_EQ(events[3].size(), 9);

    checkEventInterval(events, 0, 179, 52, defVol);
    checkPitchBend(events, 0, 8192);
    checkPitchBend(events, 10, 8201);
    checkPitchBend(events, 20, 8229);
    checkPitchBend(events, 30, 8277);
    checkPitchBend(events, 40, 8343);
    checkPitchBend(events, 50, 8429);
    checkPitchBend(events, 60, 8533);
    checkPitchBend(events, 70, 8656);
    checkPitchBend(events, 80, 8798);
    checkPitchBend(events, 90, 8960);
    checkPitchBend(events, 100, 9140);
    checkPitchBend(events, 110, 9339);
    checkPitchBendInterval(events, 120, 230, 10, 9557);
    checkEventInterval(events, 180, 198, 53, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 199, 217, 52, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 219, 237, 51, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);

    checkEventInterval(events, 420, 438, 55, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 440, 458, 54, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkEventInterval(events, 460, 478, 53, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 470, pwReset);
    checkEventInterval(events, 480, 719, 52, defVol);
    checkPitchBend(events, 510, 8192);
    checkPitchBend(events, 520, 8229);
    checkPitchBend(events, 530, 8343);
    checkPitchBend(events, 540, 8533);
    checkPitchBend(events, 550, 8798);
    checkPitchBend(events, 560, 9140);
    checkPitchBendInterval(events, 570, 710, 10, 9557);

    checkEventInterval(events, 960, 1019, 52, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 2);
    checkEventInterval(events, 1020, 1038, 53, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 3);
    checkEventInterval(events, 1039, 1057, 54, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 3);
    checkEventInterval(events, 1059, 1077, 55, defVol, MidiInstrumentEffect::SLIDE, DEFAULT_CHANNEL + 3);

    EXPECT_EQ(events[0].size(), 1);
    EXPECT_EQ(events[1].size(), 6);
    EXPECT_EQ(events[2].size(), 1);
    EXPECT_EQ(events[3].size(), 3);
}

TEST_F(MidiRendererBend_Tests, gracebend)
{
    constexpr int defVol = 80; // mf
    constexpr int pwReset = 8192;

    EventsHolder events = renderMidiEvents("gracebend.mscx", true, true);

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 192);

    /// time factor: 0->1
    checkEventInterval(events, 360, 959, 52, defVol);
    checkPitchBend(events, 360, 8192);
    checkPitchBend(events, 370, 8201);
    checkPitchBend(events, 380, 8229);
    checkPitchBend(events, 390, 8277);
    checkPitchBend(events, 400, 8343);
    checkPitchBend(events, 410, 8429);
    checkPitchBend(events, 420, 8533);
    checkPitchBend(events, 430, 8656);
    checkPitchBend(events, 440, 8798);
    checkPitchBend(events, 450, 8960);
    checkPitchBend(events, 460, 9140);
    checkPitchBend(events, 470, 9339);
    checkPitchBendInterval(events, 480, 950, 10, 9557);

    /// time factor: 0.25->0.75 (ignoring factor)
    checkPitchBend(events, 1310, pwReset);
    checkEventInterval(events, 1320, 1919, 52, defVol);
    checkPitchBend(events, 1320, 8192);
    checkPitchBend(events, 1330, 8201);
    checkPitchBend(events, 1340, 8229);
    checkPitchBend(events, 1350, 8277);
    checkPitchBend(events, 1360, 8343);
    checkPitchBend(events, 1370, 8429);
    checkPitchBend(events, 1380, 8533);
    checkPitchBend(events, 1390, 8656);
    checkPitchBend(events, 1400, 8798);
    checkPitchBend(events, 1410, 8960);
    checkPitchBend(events, 1420, 9140);
    checkPitchBend(events, 1430, 9339);
    checkPitchBendInterval(events, 1440, 1910, 10, 9557);

    /// note + gracebend
    checkPitchBend(events, 1915, pwReset);
    checkEventInterval(events, 1920, 2279, 54, defVol);
    checkPitchBend(events, 2270, pwReset);
    checkEventInterval(events, 2280, 2879, 52, defVol);
    checkPitchBend(events, 2280, 8192);
    checkPitchBend(events, 2290, 8201);
    checkPitchBend(events, 2300, 8229);
    checkPitchBend(events, 2310, 8277);
    checkPitchBend(events, 2320, 8343);
    checkPitchBend(events, 2330, 8429);
    checkPitchBend(events, 2340, 8533);
    checkPitchBend(events, 2350, 8656);
    checkPitchBend(events, 2360, 8798);
    checkPitchBend(events, 2370, 8960);
    checkPitchBend(events, 2380, 9140);
    checkPitchBend(events, 2390, 9339);
    checkPitchBendInterval(events, 2400, 2870, 10, 9557);

    EXPECT_EQ(events[0].size(), 1);
}

TEST_F(MidiRendererBend_Tests, bendGraceAfter)
{
    constexpr int defVol = 80; // mf
    constexpr int pwReset = 8192;

    EventsHolder events = renderMidiEvents("bend-grace-after.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 123);

    checkEventInterval(events, 0, 479, 60, defVol);

    checkPitchBend(events, 111, 8192);
    checkPitchBend(events, 121, 8202);
    checkPitchBend(events, 131, 8235);
    checkPitchBend(events, 141, 8289);
    checkPitchBend(events, 151, 8366);
    checkPitchBend(events, 161, 8464);
    checkPitchBend(events, 171, 8583);
    checkPitchBend(events, 181, 8725);
    checkPitchBend(events, 191, 8888);
    checkPitchBend(events, 201, 9073);
    checkPitchBend(events, 211, 9280);
    checkPitchBend(events, 221, 9508);
    checkPitchBendInterval(events, 231, 471, 10, 9557);

    checkPitchBend(events, 1910, pwReset);
    checkEventInterval(events, 1920, 2399, 60, defVol);

    checkPitchBend(events, 1988, 8192);
    checkPitchBend(events, 1998, 8229);
    checkPitchBend(events, 2008, 8343);
    checkPitchBend(events, 2018, 8533);
    checkPitchBend(events, 2028, 8798);
    checkPitchBend(events, 2038, 9140);
    checkPitchBendInterval(events, 2048, 2158, 10, 9557);
    checkPitchBend(events, 2168, 9550);
    checkPitchBend(events, 2178, 9522);
    checkPitchBend(events, 2188, 9472);
    checkPitchBend(events, 2198, 9401);
    checkPitchBend(events, 2208, 9308);
    checkPitchBend(events, 2218, 9194);
    checkPitchBend(events, 2228, 9058);
    checkPitchBend(events, 2238, 8901);
    checkPitchBend(events, 2248, 8721);
    checkPitchBend(events, 2258, 8521);
    checkPitchBend(events, 2268, 8299);
    checkPitchBend(events, 2278, 8192);

    checkPitchBend(events, 3830, pwReset);
    checkEventInterval(events, 3840, 4319, 64, defVol);

    checkPitchBend(events, 3840, 8192);
    checkPitchBend(events, 3850, 8199);
    checkPitchBend(events, 3860, 8221);
    checkPitchBend(events, 3870, 8258);
    checkPitchBend(events, 3880, 8310);
    checkPitchBend(events, 3890, 8377);
    checkPitchBend(events, 3900, 8458);
    checkPitchBend(events, 3910, 8554);
    checkPitchBend(events, 3920, 8666);
    checkPitchBend(events, 3930, 8792);
    checkPitchBendInterval(events, 3940, 4310, 10, 8874);

    EXPECT_TRUE(events[0].empty());
}

TEST_F(MidiRendererBend_Tests, bendGraceAfter2)
{
    constexpr int defVol  = 80;   // mf
    constexpr int pwReset = 8192;
    constexpr int pitch   = 52;

    EventsHolder events = renderMidiEvents("bend-grace-after-2.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 104);

    checkEventInterval(events, 0, 239, pitch, defVol);
    checkPitchBend(events, 0, pwReset);
    checkPitchBend(events, 10, 8194);
    checkPitchBend(events, 20, 8201);
    checkPitchBend(events, 30, 8213);
    checkPitchBend(events, 40, 8229);
    checkPitchBend(events, 50, 8251);
    checkPitchBend(events, 60, 8277);
    checkPitchBend(events, 70, 8308);
    checkPitchBend(events, 80, 8343);
    checkPitchBend(events, 90, 8384);
    checkPitchBend(events, 100, 8429);
    checkPitchBend(events, 110, 8478);
    checkPitchBend(events, 120, 8533);
    checkPitchBend(events, 130, 8592);
    checkPitchBend(events, 140, 8656);
    checkPitchBend(events, 150, 8725);
    checkPitchBend(events, 160, 8798);
    checkPitchBend(events, 170, 8877);
    checkPitchBend(events, 180, 8960);
    checkPitchBend(events, 190, 9047);
    checkPitchBend(events, 200, 9140);
    checkPitchBend(events, 210, 9237);
    checkPitchBend(events, 220, 9339);
    checkPitchBend(events, 230, 9445);

    checkPitchBend(events, 235, pwReset);
    checkEventInterval(events, 240, 719, pitch, defVol);
    checkPitchBend(events, 240, 8192);
    checkPitchBend(events, 250, 8194);
    checkPitchBend(events, 260, 8201);
    checkPitchBend(events, 270, 8213);
    checkPitchBend(events, 280, 8229);
    checkPitchBend(events, 290, 8251);
    checkPitchBend(events, 300, 8277);
    checkPitchBend(events, 310, 8308);
    checkPitchBend(events, 320, 8343);
    checkPitchBend(events, 330, 8384);
    checkPitchBend(events, 340, 8429);
    checkPitchBend(events, 350, 8478);
    checkPitchBend(events, 360, 8533);
    checkPitchBend(events, 370, 8592);
    checkPitchBend(events, 380, 8656);
    checkPitchBend(events, 390, 8725);
    checkPitchBend(events, 400, 8798);
    checkPitchBend(events, 410, 8877);
    checkPitchBend(events, 420, 8960);
    checkPitchBend(events, 430, 9047);
    checkPitchBend(events, 440, 9140);
    checkPitchBend(events, 450, 9237);
    checkPitchBend(events, 460, 9339);
    checkPitchBend(events, 470, 9445);
    checkPitchBend(events, 480, 9557);
    checkPitchBend(events, 490, 9559);
    checkPitchBend(events, 500, 9566);
    checkPitchBend(events, 510, 9578);
    checkPitchBend(events, 520, 9595);
    checkPitchBend(events, 530, 9616);
    checkPitchBend(events, 540, 9642);
    checkPitchBend(events, 550, 9673);
    checkPitchBend(events, 560, 9709);
    checkPitchBend(events, 570, 9749);
    checkPitchBend(events, 580, 9794);
    checkPitchBend(events, 590, 9844);
    checkPitchBend(events, 600, 9898);
    checkPitchBend(events, 610, 9957);
    checkPitchBend(events, 620, 10021);
    checkPitchBend(events, 630, 10090);
    checkPitchBend(events, 640, 10164);
    checkPitchBend(events, 650, 10242);
    checkPitchBend(events, 660, 10325);
    checkPitchBend(events, 670, 10413);
    checkPitchBend(events, 680, 10505);
    checkPitchBend(events, 690, 10602);
    checkPitchBend(events, 700, 10704);
    checkPitchBend(events, 710, 10811);

    checkPitchBend(events, 715, pwReset);
    checkEventInterval(events, 720, 959, pitch, defVol);
    checkPitchBend(events, 720, 8192);
    checkPitchBend(events, 730, 8201);
    checkPitchBend(events, 740, 8229);
    checkPitchBend(events, 750, 8277);
    checkPitchBend(events, 760, 8343);
    checkPitchBend(events, 770, 8429);
    checkPitchBend(events, 780, 8533);
    checkPitchBend(events, 790, 8656);
    checkPitchBend(events, 800, 8798);
    checkPitchBend(events, 810, 8960);
    checkPitchBend(events, 820, 9140);
    checkPitchBend(events, 830, 9339);
    checkPitchBend(events, 840, 9557);
    checkPitchBend(events, 850, 9709);
    checkPitchBend(events, 860, 10164);
    checkPitchBendInterval(events, 870, 950, 10, 10922);

    EXPECT_TRUE(events[0].empty());
}

TEST_F(MidiRendererBend_Tests, bendAfterHammer)
{
    constexpr int defVol = 80; // mf
    constexpr int pwReset = 8192;

    EventsHolder events = renderMidiEvents("bend_after_hammer.mscx", true, true);

    EXPECT_EQ(events.size(), 2);
    EXPECT_EQ(events[0].size(), 2);
    EXPECT_EQ(events[1].size(), 51);

    checkEventInterval(events, 0, 479, 62, defVol);
    checkEventInterval(events, 480, 1439, 66, defVol, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 960, pwReset, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 970, 8201, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 980, 8229, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 990, 8277, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1000, 8343, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1010, 8429, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1020, 8533, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1030, 8656, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1040, 8798, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1050, 8960, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1060, 9140, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1070, 9339, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBendInterval(events, 1080, 1430, 10, 9557, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);

    EXPECT_EQ(events[0].size(), 0);
    EXPECT_EQ(events[1].size(), 1);
}

TEST_F(MidiRendererBend_Tests, bendAfterHammer2)
{
    constexpr int defVol = 80; // mf
    constexpr int pwReset = 8192;

    EventsHolder events = renderMidiEvents("bend_after_hammer_2.mscx", true, true);

    EXPECT_EQ(events.size(), 2);
    EXPECT_EQ(events[0].size(), 2);
    EXPECT_EQ(events[1].size(), 15);

    checkEventInterval(events, 0, 479, 47, defVol);

    checkEventInterval(events, 480, 599, 44, defVol, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 480, pwReset, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 490, 8595, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 500, 9807, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);
    checkPitchBendInterval(events, 510, 590, 10, 10922, MidiInstrumentEffect::HAMMER_PULL, DEFAULT_CHANNEL + 1);

    EXPECT_EQ(events[0].size(), 0);
    EXPECT_EQ(events[1].size(), 1);
}

TEST_F(MidiRendererBend_Tests, bendOnHiddenStaff)
{
    constexpr int defVol = 80; // mf
    constexpr int pwReset = 8192;

    EventsHolder events = renderMidiEvents("bend_on_hidden_staff.mscx", true, true);

    EXPECT_EQ(events.size(), 2);
    EXPECT_EQ(events[0].size(), 3);
    EXPECT_EQ(events[1].size(), 27);

    checkEventInterval(events, 480, 599, 67, defVol);

    checkEventInterval(events, 1440, 1679, 60, defVol, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1440, pwReset, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1450, 8220, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1460, 8305, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1470, 8448, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1480, 8647, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1490, 8903, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1500, 9216, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1510, 9585, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1520, 10012, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1530, 10496, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1540, 11036, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1550, 11633, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1560, 12288, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1570, 12259, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1580, 12174, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1590, 12032, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1600, 11832, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1610, 11576, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1620, 11264, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1630, 10894, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1640, 10467, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1650, 9984, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1660, 9443, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);
    checkPitchBend(events, 1670, 8846, MidiInstrumentEffect::NONE, DEFAULT_CHANNEL + 1);

    EXPECT_EQ(events[0].size(), 1);
    EXPECT_EQ(events[1].size(), 1);
}

TEST_F(MidiRendererBend_Tests, bendAndVibrato)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = renderMidiEvents("bend_and_vibrato.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 98);

    checkEventInterval(events, 0, 959, 52, defVol);
    checkPitchBend(events,   0, 8029);
    checkPitchBend(events,  10, 8084);
    checkPitchBend(events,  20, 8142);
    checkPitchBend(events,  30, 8202);
    checkPitchBend(events,  40, 8264);
    checkPitchBend(events,  50, 8330);
    checkPitchBend(events,  60, 8397);
    checkPitchBend(events,  70, 8359);
    checkPitchBend(events,  80, 8321);
    checkPitchBend(events,  90, 8288);
    checkPitchBend(events, 100, 8256);
    checkPitchBend(events, 110, 8226);
    checkPitchBend(events, 120, 8199);
    checkPitchBend(events, 130, 8174);
    checkPitchBend(events, 140, 8151);
    checkPitchBend(events, 150, 8131);
    checkPitchBend(events, 160, 8113);
    checkPitchBend(events, 170, 8098);
    checkPitchBend(events, 180, 8085);
    checkPitchBend(events, 190, 8183);
    checkPitchBend(events, 200, 8284);
    checkPitchBend(events, 210, 8387);
    checkPitchBend(events, 220, 8492);
    checkPitchBend(events, 230, 8600);
    checkPitchBend(events, 240, 8711);
    checkPitchBend(events, 250, 8768);
    checkPitchBend(events, 260, 8830);
    checkPitchBend(events, 270, 8896);
    checkPitchBend(events, 280, 8966);
    checkPitchBend(events, 290, 9042);
    checkPitchBend(events, 300, 9123);
    checkPitchBend(events, 310, 9099);
    checkPitchBend(events, 320, 9080);
    checkPitchBend(events, 330, 9066);
    checkPitchBend(events, 340, 9057);
    checkPitchBend(events, 350, 9052);
    checkPitchBend(events, 360, 9053);
    checkPitchBend(events, 370, 9057);
    checkPitchBend(events, 380, 9066);
    checkPitchBend(events, 390, 9081);
    checkPitchBend(events, 400, 9099);
    checkPitchBend(events, 410, 9123);
    checkPitchBend(events, 420, 9151);
    checkPitchBend(events, 430, 9294);
    checkPitchBend(events, 440, 9440);
    checkPitchBend(events, 450, 9593);
    checkPitchBend(events, 460, 9748);
    checkPitchBend(events, 470, 9910);
    checkPitchBend(events, 480, 10077);
    checkPitchBend(events, 490, 10131);
    checkPitchBend(events, 500, 10186);
    checkPitchBend(events, 510, 10240);
    checkPitchBend(events, 520, 10294);
    checkPitchBend(events, 530, 10349);
    checkPitchBend(events, 540, 10403);
    checkPitchBend(events, 550, 10349);
    checkPitchBend(events, 560, 10294);
    checkPitchBend(events, 570, 10240);
    checkPitchBend(events, 580, 10186);
    checkPitchBend(events, 590, 10131);
    checkPitchBend(events, 600, 10077);
    checkPitchBend(events, 610, 10022);
    checkPitchBend(events, 620, 9967);
    checkPitchBend(events, 630, 9913);
    checkPitchBend(events, 640, 9858);
    checkPitchBend(events, 650, 9804);
    checkPitchBend(events, 660, 9749);
    checkPitchBend(events, 670, 9804);
    checkPitchBend(events, 680, 9858);
    checkPitchBend(events, 690, 9913);
    checkPitchBend(events, 700, 9967);
    checkPitchBend(events, 710, 10022);
    checkPitchBend(events, 720, 10077);
    checkPitchBend(events, 730, 10131);
    checkPitchBend(events, 740, 10186);
    checkPitchBend(events, 750, 10240);
    checkPitchBend(events, 760, 10294);
    checkPitchBend(events, 770, 10349);
    checkPitchBend(events, 780, 10403);
    checkPitchBend(events, 790, 10349);
    checkPitchBend(events, 800, 10294);
    checkPitchBend(events, 810, 10240);
    checkPitchBend(events, 820, 10186);
    checkPitchBend(events, 830, 10131);
    checkPitchBend(events, 840, 10077);
    checkPitchBend(events, 850, 10022);
    checkPitchBend(events, 860, 9967);
    checkPitchBend(events, 870, 9913);
    checkPitchBend(events, 880, 9858);
    checkPitchBend(events, 890, 9804);
    checkPitchBend(events, 900, 9749);
    checkPitchBend(events, 910, 9804);
    checkPitchBend(events, 920, 9858);
    checkPitchBend(events, 930, 9913);
    checkPitchBend(events, 940, 9967);
    checkPitchBend(events, 950, 10022);

    EXPECT_TRUE(events[0].empty());
}

TEST_F(MidiRendererBend_Tests, bendReleaseTwice)
{
    constexpr int defVol = 80; // mf

    EventsHolder events = renderMidiEvents("bend_release_twice.mscx");

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 81);

    checkEventInterval(events, 0, 959, 60, defVol);

    /// ---- first bend ----
    checkPitchBend(events, 0, 8192);
    checkPitchBend(events, 10, 8194);
    checkPitchBend(events, 20, 8201);
    checkPitchBend(events, 30, 8213);
    checkPitchBend(events, 40, 8229);
    checkPitchBend(events, 50, 8251);
    checkPitchBend(events, 60, 8277);
    checkPitchBend(events, 70, 8308);
    checkPitchBend(events, 80, 8343);
    checkPitchBend(events, 90, 8384);
    checkPitchBend(events, 100, 8429);
    checkPitchBend(events, 110, 8478);
    checkPitchBend(events, 120, 8533);
    checkPitchBend(events, 130, 8592);
    checkPitchBend(events, 140, 8656);
    checkPitchBend(events, 150, 8725);
    checkPitchBend(events, 160, 8798);
    checkPitchBend(events, 170, 8877);
    checkPitchBend(events, 180, 8960);
    checkPitchBend(events, 190, 9047);
    checkPitchBend(events, 200, 9140);
    checkPitchBend(events, 210, 9237);
    checkPitchBend(events, 220, 9339);
    checkPitchBend(events, 230, 9445);
    checkPitchBend(events, 240, 9557);
    checkPitchBend(events, 250, 9554);
    checkPitchBend(events, 260, 9547);
    checkPitchBend(events, 270, 9536);
    checkPitchBend(events, 280, 9519);
    checkPitchBend(events, 290, 9498);
    checkPitchBend(events, 300, 9472);
    checkPitchBend(events, 310, 9441);
    checkPitchBend(events, 320, 9405);
    checkPitchBend(events, 330, 9365);
    checkPitchBend(events, 340, 9320);
    checkPitchBend(events, 350, 9270);
    checkPitchBend(events, 360, 9216);
    checkPitchBend(events, 370, 9156);
    checkPitchBend(events, 380, 9092);
    checkPitchBend(events, 390, 9024);
    checkPitchBend(events, 400, 8950);
    checkPitchBend(events, 410, 8872);
    checkPitchBend(events, 420, 8789);
    checkPitchBend(events, 430, 8701);
    checkPitchBend(events, 440, 8609);
    checkPitchBend(events, 450, 8512);
    checkPitchBend(events, 460, 8410);
    checkPitchBend(events, 470, 8303);

    /// ---- second bend (startFactor=0.25, endFactor=0.75) ----
    checkPitchBend(events, 540, 8192);
    checkPitchBend(events, 550, 8201);
    checkPitchBend(events, 560, 8229);
    checkPitchBend(events, 570, 8277);
    checkPitchBend(events, 580, 8343);
    checkPitchBend(events, 590, 8429);
    checkPitchBend(events, 600, 8533);
    checkPitchBend(events, 610, 8656);
    checkPitchBend(events, 620, 8798);
    checkPitchBend(events, 630, 8960);
    checkPitchBend(events, 640, 9140);
    checkPitchBend(events, 650, 9339);
    checkPitchBend(events, 660, 9557);
    checkPitchBendInterval(events, 670, 720, 10, 9557);
    checkPitchBend(events, 730, 9547);
    checkPitchBend(events, 740, 9519);
    checkPitchBend(events, 750, 9472);
    checkPitchBend(events, 760, 9405);
    checkPitchBend(events, 770, 9320);
    checkPitchBend(events, 780, 9216);
    checkPitchBend(events, 790, 9092);
    checkPitchBend(events, 800, 8950);
    checkPitchBend(events, 810, 8789);
    checkPitchBend(events, 820, 8609);
    checkPitchBend(events, 830, 8410);
    checkPitchBend(events, 840, 8192);

    EXPECT_EQ(events[0].size(), 0);
}

TEST_F(MidiRendererBend_Tests, simpleDive)
{
    constexpr int defVol = 80;

    EventsHolder events = renderMidiEvents("dive_simple.mscx", true, true);

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 41);

    checkEventInterval(events, 0, 479, 60, defVol);

    /// dive parabola
    checkPitchBend(events, 96, 8192);
    checkPitchBend(events, 106, 8203);
    checkPitchBend(events, 116, 8236);
    checkPitchBend(events, 126, 8291);
    checkPitchBend(events, 136, 8369);
    checkPitchBend(events, 146, 8469);
    checkPitchBend(events, 156, 8591);
    checkPitchBend(events, 166, 8736);
    checkPitchBend(events, 176, 8903);
    checkPitchBend(events, 186, 9091);
    checkPitchBend(events, 196, 9303);
    checkPitchBend(events, 206, 9536);
    checkPitchBend(events, 216, 9791);
    checkPitchBend(events, 226, 10069);
    checkPitchBend(events, 236, 10369);
    checkPitchBend(events, 246, 10691);
    checkPitchBend(events, 256, 11036);
    checkPitchBend(events, 266, 11403);
    checkPitchBend(events, 276, 11791);
    checkPitchBend(events, 286, 12203);

    /// plateau at +6 semitones
    checkPitchBendInterval(events, 296, 476, 10, 12288);

    EXPECT_TRUE(events[0].empty());
}

TEST_F(MidiRendererBend_Tests, preDive)
{
    constexpr int defVol = 80;

    EventsHolder events = renderMidiEvents("dive_predive.mscx", true, true);

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 3);

    /// instant PB offset, no parabola
    checkEventInterval(events, 0, 479, 60, defVol);
    checkPitchBend(events, 0, 6827);

    EXPECT_TRUE(events[0].empty());
}

TEST_F(MidiRendererBend_Tests, preDiveWithDive)
{
    constexpr int defVol = 80;

    EventsHolder events = renderMidiEvents("dive_predive_with_dive.mscx", true, true);

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 50);

    checkEventInterval(events, 0, 479, 60, defVol);

    /// PRE_DIVE instant offset + DIVE parabola
    checkPitchBend(events, 0, 4096);
    checkPitchBend(events, 10, 4108);
    checkPitchBend(events, 20, 4144);
    checkPitchBend(events, 30, 4203);
    checkPitchBend(events, 40, 4286);
    checkPitchBend(events, 50, 4393);
    checkPitchBend(events, 60, 4523);
    checkPitchBend(events, 70, 4677);
    checkPitchBend(events, 80, 4855);
    checkPitchBend(events, 90, 5056);
    checkPitchBend(events, 100, 5282);
    checkPitchBend(events, 110, 5531);
    checkPitchBend(events, 120, 5803);
    checkPitchBend(events, 130, 6099);
    checkPitchBend(events, 140, 6419);
    checkPitchBend(events, 150, 6763);
    checkPitchBend(events, 160, 7131);
    checkPitchBend(events, 170, 7522);
    checkPitchBend(events, 180, 7936);
    checkPitchBend(events, 190, 8374);
    checkPitchBend(events, 200, 8836);
    checkPitchBend(events, 210, 9322);
    checkPitchBend(events, 220, 9832);
    checkPitchBend(events, 230, 10365);

    /// plateau at +4 semitones
    checkPitchBendInterval(events, 240, 470, 10, 10922);

    EXPECT_TRUE(events[0].empty());
}

TEST_F(MidiRendererBend_Tests, preDiveMultiSegment)
{
    constexpr int defVol = 96;

    EventsHolder events = renderMidiEvents("dive_predive_multi_segment.mscx", true, true);

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 50);

    checkEventInterval(events, 0, 479, 55, defVol);

    /// PRE_DIVE instant offset
    checkPitchBend(events, 0, 6827);

    /// partial return parabola
    checkPitchBend(events, 10, 6829);
    checkPitchBend(events, 20, 6833);
    checkPitchBend(events, 30, 6841);
    checkPitchBend(events, 40, 6852);
    checkPitchBend(events, 50, 6867);
    checkPitchBend(events, 60, 6884);
    checkPitchBend(events, 70, 6904);
    checkPitchBend(events, 80, 6928);
    checkPitchBend(events, 90, 6955);
    checkPitchBend(events, 100, 6985);
    checkPitchBend(events, 110, 7018);
    checkPitchBend(events, 120, 7054);
    checkPitchBend(events, 130, 7094);
    checkPitchBend(events, 140, 7136);
    checkPitchBend(events, 150, 7182);
    checkPitchBend(events, 160, 7231);
    checkPitchBend(events, 170, 7283);
    checkPitchBend(events, 180, 7338);
    checkPitchBend(events, 190, 7397);
    checkPitchBend(events, 200, 7458);

    /// brief plateau between segments
    checkPitchBendInterval(events, 210, 240, 10, 7510);

    /// deep dive parabola
    checkPitchBend(events, 250, 7505);
    checkPitchBend(events, 260, 7490);
    checkPitchBend(events, 270, 7466);
    checkPitchBend(events, 280, 7431);
    checkPitchBend(events, 290, 7387);
    checkPitchBend(events, 300, 7333);
    checkPitchBend(events, 310, 7270);
    checkPitchBend(events, 320, 7196);
    checkPitchBend(events, 330, 7113);
    checkPitchBend(events, 340, 7020);
    checkPitchBend(events, 350, 6917);
    checkPitchBend(events, 360, 6804);
    checkPitchBend(events, 370, 6681);
    checkPitchBend(events, 380, 6549);
    checkPitchBend(events, 390, 6407);
    checkPitchBend(events, 400, 6255);
    checkPitchBend(events, 410, 6093);
    checkPitchBend(events, 420, 5921);
    checkPitchBend(events, 430, 5740);
    checkPitchBend(events, 440, 5549);
    checkPitchBend(events, 450, 5348);
    checkPitchBend(events, 460, 5137);
    checkPitchBend(events, 470, 4916);

    EXPECT_TRUE(events[0].empty());
}

TEST_F(MidiRendererBend_Tests, diveGraceAfterWithTie)
{
    constexpr int defVol = 96;
    constexpr int pwReset = 8192;

    EventsHolder events = renderMidiEvents("dive_grace_after_with_tie.mscx", true, true);

    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].size(), 66);

    checkEventInterval(events, 1440, 2399, 57, defVol);

    /// PRE_DIVE instant offset
    checkPitchBend(events, 1440, 1366);

    /// return parabola to neutral
    checkPitchBend(events, 1680, 1366);
    checkPitchBend(events, 1690, 1410);
    checkPitchBend(events, 1700, 1543);
    checkPitchBend(events, 1710, 1765);
    checkPitchBend(events, 1720, 2076);
    checkPitchBend(events, 1730, 2476);
    checkPitchBend(events, 1740, 2964);
    checkPitchBend(events, 1750, 3541);
    checkPitchBend(events, 1760, 4207);
    checkPitchBend(events, 1770, 4962);
    checkPitchBend(events, 1780, 5806);
    checkPitchBend(events, 1790, 6738);
    checkPitchBend(events, 1800, 7759);
    checkPitchBend(events, 1810, 8192);

    /// dive parabola
    checkPitchBend(events, 1920, 8192);
    checkPitchBend(events, 1930, 8174);
    checkPitchBend(events, 1940, 8118);
    checkPitchBend(events, 1950, 8026);
    checkPitchBend(events, 1960, 7896);
    checkPitchBend(events, 1970, 7730);
    checkPitchBend(events, 1980, 7526);
    checkPitchBend(events, 1990, 7285);
    checkPitchBend(events, 2000, 7007);
    checkPitchBend(events, 2010, 6692);
    checkPitchBend(events, 2020, 6341);
    checkPitchBend(events, 2030, 5952);
    checkPitchBend(events, 2040, 5526);
    checkPitchBend(events, 2050, 5063);
    checkPitchBend(events, 2060, 4563);
    checkPitchBend(events, 2070, 4026);
    checkPitchBend(events, 2080, 3452);
    checkPitchBend(events, 2090, 2841);
    checkPitchBend(events, 2100, 2192);
    checkPitchBend(events, 2110, 1507);

    /// plateau at bottom
    checkPitchBendInterval(events, 2120, 2350, 10, 1366);

    /// steep return at end
    checkPitchBend(events, 2360, 1434);
    checkPitchBend(events, 2370, 2202);
    checkPitchBend(events, 2380, 3823);
    checkPitchBend(events, 2390, 6298);

    /// PB reset after NoteOff
    checkPitchBend(events, 2400, pwReset);

    EXPECT_TRUE(events[0].empty());
}
