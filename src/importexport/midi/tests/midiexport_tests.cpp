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

#include <memory>
#include <set>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <QFile>
#include <QString>

#include "importexport/midi/internal/midishared/midifile.h"
#include "engraving/dom/part.h"
#include "engraving/tests/utils/testutils.h"
#include "global/io/ifilesystem.h"
#include "global/io/buffer.h"
#include "global/io/path.h"

#include "engraving/compat/midi/event.h"
#include "engraving/compat/midi/compatmidirender.h"
#include "engraving/compat/midi/compatmidirenderinternal.h"
#include "engraving/dom/masterscore.h"
#include "engraving/types/types.h"

#include "engraving/tests/utils/scorecomp.h"
#include "engraving/tests/utils/scorerw.h"

#include "importexport/midi/internal/midiexport/exportmidi.h"
#include "importexport/midi/internal/midishared/midifile.h"

#include "utils/smfyamlserializer.h"

using namespace muse;
using namespace mu::engraving;
using namespace mu::iex::midi;

static const muse::io::path_t MIDI_EXPORT_DATA_DIR("midiexport_data");

static const GlobalInject<io::IFileSystem> fileSystem;

static bool saveMidi(Score* score, const std::string_view name)
{
    ExportMidi em(score);
    return em.write(QString::fromUtf8(name), true, true);
}

static void serializeToYaml(const std::string_view midiPath, const std::string& yamlPath)
{
    auto yamlBuffer = io::Buffer::opened(io::IODevice::WriteOnly);
    ASSERT_TRUE(SmfYamlSerializer::serialize(midiPath, &yamlBuffer));
    yamlBuffer.close();
    ASSERT_TRUE(fileSystem()->writeFile(yamlPath, yamlBuffer.data()));
}

static void exportAndCompareWithRef(const std::string& name)
{
    const std::string midiFileName = name + ".mid";

    {
        const std::string scoreFileName = name + ".mscx";
        std::unique_ptr<MasterScore> score(ScoreRW::readScore(MIDI_EXPORT_DATA_DIR.appendingComponent(scoreFileName)));
        ASSERT_TRUE(score);
        score->doLayout();
        score->rebuildMidiMapping();

        ASSERT_PRED2(saveMidi, score.get(), midiFileName);
    }

    const std::string midiRefFileName = name + "-ref.mid";
    const muse::io::path_t midiRefPath = ScoreRW::rootPath().appendingComponent(MIDI_EXPORT_DATA_DIR).appendingComponent(midiRefFileName);
    if (ScoreComp::compareFiles(midiRefPath, midiFileName)) {
        return;
    }

    const std::string yamlFileName = name + ".yaml";
    serializeToYaml(midiFileName, yamlFileName);

    const std::string yamlRefFileName = name + "-ref.yaml";
    serializeToYaml(midiRefPath.toStdString(), yamlRefFileName);

    ScoreComp::compareFiles(yamlRefFileName, yamlFileName);

    FAIL() << "midi files differ";
}

class MidiExportTests : public ::testing::Test
{
protected:
    static void testTimeStretchFermata(MasterScore* score, const muse::io::path_t& file, const char* testName)
    {
        const muse::io::path_t writeFilePrefix = file + "-" + testName + "-test-";
        const muse::io::path_t reference = MIDI_EXPORT_DATA_DIR.appendingComponent(file + "-ref.mid");

        testMidiExport(score, writeFilePrefix + "1.mid", reference);

        // 3rd measure, 3rd beat
        const Fraction frac1 = 2 * Fraction(4, 4) + Fraction(2, 4);
        score->doLayoutRange(frac1, frac1);
        testMidiExport(score, writeFilePrefix + "2.mid", reference);

        // 7th measure
        const Fraction frac2 = 6 * Fraction(4, 4);
        score->doLayoutRange(frac2, frac2);
        testMidiExport(score, writeFilePrefix + "3.mid", reference);
    }

    /// see the issue https://musescore.org/node/290997
    static void testTimeStretchFermataTempoEdit(MasterScore* score, const muse::io::path_t& file, const char* testName)
    {
        const muse::io::path_t writeFilePrefix = file + "-" + testName + "-test-";
        auto reference = [&file](int tempo) {
            return MIDI_EXPORT_DATA_DIR.appendingComponent(file + "-" + std::to_string(tempo).c_str() + "-ref.mid");
        };

        EngravingItem* tempo = score->firstSegment(SegmentType::ChordRest)->findAnnotation(ElementType::TEMPO_TEXT, 0, 3);
        ASSERT_TRUE(tempo && tempo->isTempoText());

        const int scoreTempo = 200;
        const int defaultTempo = 120;
        const double defaultTempoBps = defaultTempo / 60.0;

        testMidiExport(score, writeFilePrefix + "init.mid", reference(scoreTempo));

        score->startCmd(TranslatableString());
        tempo->undoChangeProperty(Pid::TEMPO_FOLLOW_TEXT, false, PropertyFlags::UNSTYLED);
        tempo->undoChangeProperty(Pid::TEMPO, defaultTempoBps, PropertyFlags::UNSTYLED);
        score->endCmd();
        testMidiExport(score, writeFilePrefix + "change-tempo.mid", reference(defaultTempo));

        // undo the last changes
        score->startCmd(TranslatableString());
        score->undoRedo(/* undo */ true, /* EditData */ nullptr);
        score->endCmd();
        testMidiExport(score, writeFilePrefix + "undo-change-tempo.mid", reference(scoreTempo));

        score->startCmd(TranslatableString());
        score->undoRemoveElement(tempo);
        score->endCmd();
        testMidiExport(score, writeFilePrefix + "remove-tempo.mid", reference(defaultTempo));

        // undo the last changes
        score->startCmd(TranslatableString());
        score->undoRedo(/* undo */ true, /* EditData */ nullptr);
        score->endCmd();
        testMidiExport(score, writeFilePrefix + "undo-remove-tempo.mid", reference(scoreTempo));
    }

    static void midiExportTestRef(const muse::io::path_t& file)
    {
        MScore::debugMode = true;
        std::unique_ptr<MasterScore> score { ScoreRW::readScore(MIDI_EXPORT_DATA_DIR.appendingComponent(file + ".mscx")) };
        ASSERT_TRUE(score);

        score->doLayout();
        score->rebuildMidiMapping();

        testMidiExport(score.get(), file + ".mid", MIDI_EXPORT_DATA_DIR.appendingComponent(file + "-ref.mid"));
    }

    static void testMidiExport(MasterScore* score, const muse::io::path_t& writeFile, const muse::io::path_t& refFile)
    {
        ASSERT_PRED2(saveMidi, score, writeFile.toStdString());
        ASSERT_PRED2(ScoreComp::compareFiles, writeFile, ScoreRW::rootPath().appendingComponent(refFile));
    }
};

/// write/read midi file with timesig 4/4
TEST_F(MidiExportTests, midi01) {
    exportAndCompareWithRef("midi01");
}

/// write/read midi file with timesig 3/4
TEST_F(MidiExportTests, midi02) {
    exportAndCompareWithRef("midi02");
}

/// write/read midi file with key sig
TEST_F(MidiExportTests, midi03) {
    exportAndCompareWithRef("midi03");
}

//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiBendsExport1) {
    midiExportTestRef("testBends1");
}

//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiBendsExport2) {
    midiExportTestRef("testBends2");
}

TEST_F(MidiExportTests, midiPortExport) {
    exportAndCompareWithRef("testMidiPort");
}

TEST_F(MidiExportTests, midiArpeggio) {
    exportAndCompareWithRef("testArpeggio");
}

TEST_F(MidiExportTests, midiMutedUnison) {
    exportAndCompareWithRef("testMutedUnison");
}

static void checkLyricsSitOnNoteOnsets(const String& name, const std::set<int>& expected)
{
    const std::string midiFileName = name.toStdString() + ".mid";

    {
        std::unique_ptr<MasterScore> score(ScoreRW::readScore(MIDI_EXPORT_DATA_DIR + u"/" + name + u".mscx"));
        ASSERT_TRUE(score);
        score->doLayout();
        score->rebuildMidiMapping();

        ASSERT_PRED2(saveMidi, score.get(), midiFileName);
    }

    QFile file(QString::fromStdString(midiFileName));
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));

    MidiFile midiFile;
    ASSERT_TRUE(midiFile.read(&file));
    file.close();

    std::set<int> noteOnTicks;
    std::set<int> lyricTicks;

    for (const MidiTrack& track : midiFile.tracks()) {
        for (auto iter = track.events().begin(); iter != track.events().end(); ++iter) {
            const MidiEvent& event = iter->second;
            if (event.type() == ME_NOTEON && event.velo() > 0) {
                noteOnTicks.insert(iter->first);
            } else if (event.type() == ME_META && event.metaType() == META_LYRIC) {
                lyricTicks.insert(iter->first);
            }
        }
    }

    EXPECT_EQ(noteOnTicks, expected);
    EXPECT_EQ(lyricTicks, expected);
}

TEST_F(MidiExportTests, midiSwingLyrics)
{
    checkLyricsSitOnNoteOnsets(u"testSwingLyrics", { 0, 336, 480, 816, 960, 1296, 1440, 1776 });
}

TEST_F(MidiExportTests, midiSwingLyricsUserEvents)
{
    checkLyricsSitOnNoteOnsets(u"testSwingLyricsUserEvents", { 0, 240, 480, 720, 960, 1200, 1440, 1680 });
}

TEST_F(MidiExportTests, midiSwingLyricsRepeat)
{
    checkLyricsSitOnNoteOnsets(u"testSwingLyricsRepeat", { 0, 336, 480, 816, 960, 1296, 1440, 1776,
                                                           1920, 2256, 2400, 2736, 2880, 3216, 3360, 3696 });
}

TEST_F(MidiExportTests, midiMeasureRepeats) {
    exportAndCompareWithRef("testMeasureRepeats");
}

TEST_F(MidiExportTests, midi184376ExportMidiInitialKeySi) {
    // tick 0 has Bb keysig.  Meas 2 has no key sig. Meas 2 repeats back to start of Meas 2.  Result should have initial Bb keysig
    exportAndCompareWithRef("testInitialKeySigThenRepeatToMeas2");
    // 5 measures, with a key sig on every measure. Meas 3-4 are repeated.
    exportAndCompareWithRef("testRepeatsWithKeySigs");
    // 5 measures, with a key sig on every measure except meas 0.  Meas 3-4 are repeated.
    exportAndCompareWithRef("testRepeatsWithKeySigsExceptFirstMeas");
}

// test changing temp in prima and seconda volta
TEST_F(MidiExportTests, testVoltaTemp) {
    exportAndCompareWithRef("testVoltaTemp");
}

// test changing Dynamic in prima and seconda volta
TEST_F(MidiExportTests, testVoltaDynamic) {
    exportAndCompareWithRef("testVoltaDynamic");
}

// test changing StaffText in prima and seconda volta
//! FIXME: playing technique annotations not honored
TEST_F(MidiExportTests, DISABLED_testVoltaStaffText) {
    exportAndCompareWithRef("testVoltaStaffText");
}

//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiTimeStretchFermata) {
    const muse::io::path_t file("testTimeStretchFermata");
    const muse::io::path_t readFile(MIDI_EXPORT_DATA_DIR.appendingComponent(file + ".mscx"));

    std::unique_ptr<MasterScore> score { ScoreRW::readScore(readFile) };
    ASSERT_TRUE(score);

    testTimeStretchFermata(score.get(), file, "page");
}

/// Checks continuous view tempo issues like https://musescore.org/node/289922.
//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiTimeStretchFermataContinuousView) {
    const muse::io::path_t file("testTimeStretchFermata");
    const muse::io::path_t readFile(MIDI_EXPORT_DATA_DIR.appendingComponent(file + ".mscx"));

    std::unique_ptr<MasterScore> score { ScoreRW::readScore(readFile) };
    ASSERT_TRUE(score);

    score->setLayoutMode(LayoutMode::LINE);
    score->doLayout();

    testTimeStretchFermata(score.get(), file, "linear");
}

//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiTimeStretchFermataTempoEdit) {
    const muse::io::path_t file("testTimeStretchFermataTempoEdit");
    const muse::io::path_t readFile(MIDI_EXPORT_DATA_DIR.appendingComponent(file + ".mscx"));

    std::unique_ptr<MasterScore> score { ScoreRW::readScore(readFile) };
    ASSERT_TRUE(score);

    testTimeStretchFermataTempoEdit(score.get(), file, "page");
}

//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiTimeStretchFermataTempoEditContinuousView)
{
    const muse::io::path_t file("testTimeStretchFermataTempoEdit");
    const muse::io::path_t readFile(MIDI_EXPORT_DATA_DIR.appendingComponent(file + ".mscx"));

    std::unique_ptr<MasterScore> score { ScoreRW::readScore(readFile) };
    ASSERT_TRUE(score);

    score->setLayoutMode(LayoutMode::LINE);
    score->doLayout();

    testTimeStretchFermataTempoEdit(score.get(), file, "linear");
}

//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiSingleNoteDynamics)
{
    const muse::io::path_t file("testSingleNoteDynamics");
    muse::io::path_t readFile(MIDI_EXPORT_DATA_DIR.appendingComponent(file + ".mscx"));
    muse::io::path_t writeFile(file + "-test.mid");
    muse::io::path_t reference(MIDI_EXPORT_DATA_DIR.appendingComponent(file + "-ref.mid"));

    std::unique_ptr<MasterScore> score { ScoreRW::readScore(readFile) };
    ASSERT_TRUE(score);

    score->doLayout();
    testMidiExport(score.get(), writeFile, reference);
}

// TODO: move to midirenderer_tests.cpp
class MidiExportEventsTests : public MidiExportTests, public ::testing::WithParamInterface<std::string_view>
{
};

// Place other instruments before the piano so its part-local and
// master-score staff indices differ, reproducing issue #35552.
TEST_F(MidiExportTests, partExportPreservesSustain)
{
    std::unique_ptr<MasterScore> score {
        ScoreRW::readScore(
            MIDI_EXPORT_DATA_DIR + u"/testPartMidSustain.mscx")
    };
    ASSERT_TRUE(score);

    ASSERT_EQ(score->parts().size(), 3u);

    // Fixture order: alto saxophone, baritone saxophone, piano.
    ASSERT_EQ(score->parts().at(2)->instrument()->id(), String(u"piano"));

    score->doLayout();
    score->rebuildMidiMapping();

    Score* pianoPart = TestUtils::createPart(score.get(), 2);
    ASSERT_TRUE(pianoPart);

    pianoPart->doLayout();
    score->rebuildMidiMapping();

    ASSERT_TRUE(saveMidi(pianoPart, "testPartMidSustain-part.mid"));

    QFile midiInput(QStringLiteral("testPartMidSustain-part.mid"));
    ASSERT_TRUE(midiInput.open(QIODevice::ReadOnly))
        << midiInput.errorString().toStdString();

    MidiFile exportedMidi;
    ASSERT_TRUE(exportedMidi.read(&midiInput));
    midiInput.close();

    int sustainOnCount = 0;
    int sustainOffCount = 0;
    // Verify the exported MIDI contains both pedal-down and pedal-up events.
    for (const MidiTrack& track : exportedMidi.tracks()) {
        for (const auto& [tick, event] : track.events()) {
            if (event.type() != ME_CONTROLLER
                || event.controller() != CTRL_SUSTAIN) {
                continue;
            }

            if (event.value() == 127) {
                ++sustainOnCount;
            } else if (event.value() == 0) {
                ++sustainOffCount;
            } else {
                ADD_FAILURE()
                    << "Unexpected sustain value "
                    << static_cast<int>(event.value())
                    << " at tick " << tick;
            }
        }
    }

    EXPECT_EQ(sustainOnCount, 1)
        << "The piano-part export should contain one sustain-on event.";
    EXPECT_EQ(sustainOffCount, 1)
        << "The piano-part export should contain one sustain-off event.";
}

//! TODO: investigate failures
TEST_P(MidiExportEventsTests, DISABLED_eventsTest) {
    const String file = String::fromUtf8(GetParam());

    muse::io::path_t readFile(MIDI_EXPORT_DATA_DIR.appendingComponent(file + ".mscx"));
    muse::io::path_t writeFile(file + "-test.txt");
    muse::io::path_t reference(MIDI_EXPORT_DATA_DIR.appendingComponent(file + "-ref.txt"));

    std::unique_ptr<MasterScore> score { ScoreRW::readScore(readFile) };
    ASSERT_TRUE(score);

    EventsHolder events;
    // a temporary, uninitialized synth state so we can render the midi - should fall back correctly
    SynthesizerState ss;
    CompatMidiRendererInternal::Context ctx;
    ctx.sndController = CompatMidiRender::getControllerForSnd(score.get(), ss.ccToUse());
    ctx.eachStringHasChannel = false;
    CompatMidiRender::renderScore(score.get(), events, ctx, true);

    QFile filehandler(writeFile.toQString());
    bool open = filehandler.open(QIODevice::WriteOnly | QIODevice::Text);
    ASSERT_TRUE(open);

    QTextStream out(&filehandler);

    for (std::size_t i = 0; i < events.size(); i++) {
        for (auto iter = events[i].begin(); iter != events[i].end(); ++iter) {
            if (iter->second.discard()) {
                continue;
            }
            out << qSetFieldWidth(5) << "Tick  =  ";
            out << qSetFieldWidth(5) << iter->first;
            out << qSetFieldWidth(5) << "   Type  = ";
            out << qSetFieldWidth(5) << iter->second.type();
            out << qSetFieldWidth(5) << "   Pitch  = ";
            out << qSetFieldWidth(5) << iter->second.dataA();
            out << qSetFieldWidth(5) << "   Velocity  = ";
            out << qSetFieldWidth(5) << iter->second.dataB();
            out << qSetFieldWidth(5) << "   Channel  = ";
            out << qSetFieldWidth(5) << iter->second.channel();
            out << Qt::endl;
        }
    }
    filehandler.close();

    EXPECT_TRUE(ScoreComp::compareFiles(writeFile, ScoreRW::rootPath().appendingComponent(reference)));
}

// empty prefix does not work in QtCreator
INSTANTIATE_TEST_SUITE_P(Midi, MidiExportEventsTests,
                         ::testing::Values(
                             "testMetronomeSimple",
                             "testMetronomeCompound",
                             "testMetronomeAnacrusis",
                             "testSwing8thSimple",
                             "testSwing8thTies",
                             "testSwing8thTriplets",
                             "testSwing8thDots",
                             "testSwing16thSimple",
                             "testSwing16thTies",
                             "testSwing16thTriplets",
                             "testSwing16thDots",
                             "testSwingOdd",
                             "testSwingPickup",
                             "testSwingStyleText",
                             //"testSwingTexts", // TODO
                             "testMordents",
                             //"testBaroqueOrnaments", // fail, at least a problem with the first note and stretch
                             "testOrnamentAccidentals",
                             //"testGraceBefore" // TODO
                             "testBeforeAfterGraceTrill",
                             "testBeforeAfterGraceTrillPlay=false",
                             "testKantataBWV140Excerpts",
                             "testTrillTransposingInstrument",
                             "testAndanteExcerpts",
                             "testTrillLines",
                             "testTrillTempos",
                             //"testTrillCrossStaff",
                             "testOrnaments",
                             "testOrnamentsTrillsOttava",
                             "testTieTrill",
                             "testGlissando",
                             "testGlissandoAcrossStaffs",
                             "testGlissando-71826",
                             //"testPedal",
                             "testMultiNoteTremolo",
                             "testMultiNoteTremoloTuplet",
                             "testPauses",
                             "testPausesRepeats",
                             "testPausesTempoTimesigChange",
                             "testGuitarTrem",
                             "testPlayArticulation",
                             "testTremoloDynamics",
                             "testRepeatsDynamics",
                             "testArticulationDynamics"
                             ));
