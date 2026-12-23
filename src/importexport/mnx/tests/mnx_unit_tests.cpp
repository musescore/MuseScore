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
#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "engraving/dom/accidental.h"
#include "engraving/dom/bracketitem.h"
#include "engraving/dom/breath.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/expression.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/keysig.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/lyrics.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/ottava.h"
#include "engraving/dom/part.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/stem.h"
#include "engraving/dom/tempotext.h"
#include "engraving/dom/tuplet.h"
#include "engraving/editing/editstaffbrackets.h"
#include "engraving/editing/transpose.h"
#include "engraving/types/typesconv.h"

#include "importexport/mnx/internal/export/mnxexporter.h"
#include "importexport/mnx/internal/shared/mnxformattedtext.h"
#include "importexport/mnx/internal/shared/mnxtypesconv.h"
#include "mnxtestutils.h"

#ifdef MNXDOM_SYSTEM
#include <mnxdom/mnxdom.h>
#else
#include "mnxdom.h"
#endif

using namespace mu::engraving;
using namespace mu::iex::mnxio;
using namespace muse;

//---------------------------------------------------------
//   Synthesized MNX tests
//   Tests whose input is built here rather than read from a fixture file. The file-driven
//   import/export comparisons live in mnx_tests.cpp; keep this translation unit for cases
//   that exercise one behavior directly.
//---------------------------------------------------------

class Mnx_UnitTests : public ::testing::Test
{
};

//---------------------------------------------------------
//   dynamic spelling tests
//   toMnxDynamicFromLetters is how a dynamic MuseScore renders without a music font, and
//   therefore cannot classify, still reaches MNX. No score fixture spells a dynamic that
//   way -- they all carry glyphs -- so exercise the grammar directly.
//---------------------------------------------------------

namespace {
using DynPrefix = mnx::DynamicPrefix;
using DynSuffix = mnx::DynamicSuffix;
using DynValue = mnx::DynamicValue;

MnxDynamicMapping plainDynamic(DynValue value)
{
    MnxDynamicMapping mapping;
    mapping.value = value;
    return mapping;
}

MnxDynamicMapping accentDynamic(DynPrefix prefix, DynValue value, DynSuffix suffix,
                                std::optional<DynValue> residual = std::nullopt)
{
    MnxDynamicMapping mapping;
    mapping.isAccent = true;
    mapping.accentPrefix = prefix;
    mapping.accentSuffix = suffix;
    mapping.value = value;
    mapping.residualValue = residual;
    return mapping;
}

void expectDynamicLetters(const char* letters, const MnxDynamicMapping& expected)
{
    SCOPED_TRACE(letters);
    const auto actual = toMnxDynamicFromLetters(letters);
    ASSERT_TRUE(actual.has_value());
    EXPECT_EQ(actual->value, expected.value);
    EXPECT_EQ(actual->residualValue, expected.residualValue);
    EXPECT_EQ(actual->isAccent, expected.isAccent);
    EXPECT_EQ(actual->accentPrefix, expected.accentPrefix);
    EXPECT_EQ(actual->accentSuffix, expected.accentSuffix);
}
} // namespace

TEST_F(Mnx_UnitTests, dynamicValueSpellingsCarryNoAffixLetters)
{
    // toMnxDynamicFromLetters reads the accent affixes one character at a time, which is only
    // unambiguous because no DynamicValue spells itself with s, r, or z. That is a property of
    // mnxdom, not of this code, so assert it here rather than let a schema change silently
    // turn "sf" into a value lookup that swallows the prefix.
    for (const auto& [value, spelling] : mnx::EnumStringMapping<mnx::DynamicValue>::enumToString()) {
        SCOPED_TRACE(spelling);
        EXPECT_FALSE(spelling.empty());
        for (const char ch : spelling) {
            EXPECT_TRUE(ch == 'p' || ch == 'm' || ch == 'f' || ch == 'n')
                << "DynamicValue \"" << spelling << "\" contains '" << ch
                << "', which the letters grammar treats as an accent affix.";
        }
    }
}

TEST_F(Mnx_UnitTests, dynamicLettersAccepted)
{
    expectDynamicLetters("p", plainDynamic(DynValue::p));
    expectDynamicLetters("mf", plainDynamic(DynValue::mf));
    expectDynamicLetters("n", plainDynamic(DynValue::n));
    // A value is taken as far as it goes, so "fff" is one dynamic rather than f followed by a
    // residual ff. A residualValue here would make this an accent, which it is not.
    expectDynamicLetters("fff", plainDynamic(DynValue::fff));
    expectDynamicLetters("ffffff", plainDynamic(DynValue::ffffff));

    expectDynamicLetters("sf", accentDynamic(DynPrefix::s, DynValue::f, DynSuffix::None));
    expectDynamicLetters("sfz", accentDynamic(DynPrefix::s, DynValue::f, DynSuffix::z));
    expectDynamicLetters("rfz", accentDynamic(DynPrefix::r, DynValue::f, DynSuffix::z));
    expectDynamicLetters("fz", accentDynamic(DynPrefix::None, DynValue::f, DynSuffix::z));
    expectDynamicLetters("sfpp", accentDynamic(DynPrefix::s, DynValue::f, DynSuffix::None, DynValue::pp));

    // fp and pf carry no accent letters at all, but residualValue is accent-only in MNX.
    expectDynamicLetters("fp", accentDynamic(DynPrefix::None, DynValue::f, DynSuffix::None, DynValue::p));
    expectDynamicLetters("pf", accentDynamic(DynPrefix::None, DynValue::p, DynSuffix::None, DynValue::f));

    // Spellings MuseScore has no DynamicType for. These are the reason the fallback exists:
    // MNX builds a dynamic from parts, so it can say what MuseScore can only draw.
    expectDynamicLetters("sfzp", accentDynamic(DynPrefix::s, DynValue::f, DynSuffix::z, DynValue::p));
    expectDynamicLetters("ffz", accentDynamic(DynPrefix::None, DynValue::ff, DynSuffix::z));
}

TEST_F(Mnx_UnitTests, dynamicLettersRejected)
{
    // Anything that is not wholly a dynamic spelling has to be refused rather than guessed at,
    // since the caller hands us whatever text the user typed. Note that a bare affix is
    // rejected too: MNX has nothing to hang an accent on without a value.
    for (const char* letters : { "", "s", "r", "z", "sz",
                                 "sempre f", "f subito", "poco", "f-p",
                                 "SFZ", "Sfz",                          // spelling is case sensitive
                                 "fx", "fzz", "ffzz" }) {
        SCOPED_TRACE(letters);
        EXPECT_FALSE(toMnxDynamicFromLetters(letters).has_value());
    }
}

TEST_F(Mnx_UnitTests, dynamicLettersMatchDynamicTypeTable)
{
    for (int index = 0; index < int(DynamicType::LAST); index++) {
        const DynamicType type = DynamicType(index);
        const MnxDynamicMapping expected = toMnxDynamicType(type);
        if (!expected.value) {
            continue; // MNX cannot express this one
        }
        SCOPED_TRACE(TConv::toXml(type).ascii());

        // Every dynamic MNX can express must parse back from the letters MuseScore spells it
        // with, or the grammar and toMnxDynamicType have drifted apart.
        expectDynamicLetters(TConv::toXml(type).ascii(), expected);

        // toMuseScoreDynamicType returns the first table entry that matches, which is only
        // correct because no two types share a mapping. Check that they still do not.
        EXPECT_EQ(toMuseScoreDynamicType(expected), std::make_optional(type));
    }
}

//---------------------------------------------------------
//   tempo tests
//---------------------------------------------------------

namespace {
std::string fractionalTempoMnx()
{
    return R"({
  "mnx": { "version": )" + std::to_string(mnx::MNX_VERSION)
           +
           R"( },
  "global": {
    "measures": [
      {
        "id": "m1",
        "key": { "fifths": 0 },
        "tempos": [
          { "bpm": 92.5, "value": { "base": "quarter" } }
        ],
        "time": { "count": 4, "unit": 4 }
      }
    ]
  },
  "parts": [
    {
      "id": "P1",
      "measures": [
        {
          "clefs": [ { "clef": { "sign": "G", "staffPosition": -2 } } ],
          "sequences": [
            {
              "content": [
                {
                  "type": "event",
                  "duration": { "base": "whole" },
                  "notes": [ { "pitch": { "octave": 4, "step": "C" } } ]
                }
              ]
            }
          ]
        }
      ]
    }
  ]
})";
}

const TempoText* findFirstTempoText(const Score* score)
{
    for (const Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
        for (const Segment* segment = measure->first(); segment; segment = segment->next()) {
            for (const EngravingItem* item : segment->annotations()) {
                if (item && item->isTempoText()) {
                    return toTempoText(item);
                }
            }
        }
    }
    return nullptr;
}
} // namespace

TEST_F(Mnx_UnitTests, fractionalTempoRoundTrips)
{
    // MNX widened bpm from an integer to a number, so a tempo such as 92.5 has to survive both
    // directions unrounded. MuseScore has always carried tempo as a double, so the whole loss
    // was on the MNX side.
    std::unique_ptr<MasterScore> score(importMnxFromJson(fractionalTempoMnx(), u"<fractionalTempo>/tempo.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());

    const TempoText* tempoText = findFirstTempoText(score.get());
    ASSERT_TRUE(tempoText);
    // The bpm is spelled into the tempo text, which is where MuseScore reads it back from.
    EXPECT_DOUBLE_EQ(tempoText->tempoBpm(), 92.5);
    // A quarter note at 92.5 bpm is 92.5 quarter notes per minute.
    EXPECT_NEAR(tempoText->tempo().val, 92.5 / 60.0, 1e-9);

    const std::string json = exportMnxJson(score.get());
    ASSERT_FALSE(json.empty());

    auto doc = mnx::Document::create(json.data(), json.size());
    ASSERT_TRUE(mnx::validation::schemaValidate(doc));
    ASSERT_FALSE(doc.global().measures().empty());
    const std::optional<mnx::Array<mnx::global::Tempo> > tempos = doc.global().measures()[0].tempos();
    ASSERT_TRUE(tempos.has_value());
    ASSERT_EQ(tempos->size(), size_t(1));
    EXPECT_DOUBLE_EQ((*tempos)[0].bpm(), 92.5);
}

//---------------------------------------------------------
//   synthesized document helpers
//---------------------------------------------------------

namespace {
// A 4/4 document with one single-staff part whose measures hold the given sequences arrays.
// partExtras is spliced into each part measure after its sequences, e.g. `, "staffConfigs": [...]`.
// globalExtras is spliced into global after its measures, e.g. `, "lyrics": {...}`.
std::string singleStaffMnx(const std::vector<std::string>& sequencesPerMeasure,
                           const std::vector<std::string>& partExtras = {},
                           const std::string& globalExtras = {})
{
    std::string globalMeasures;
    std::string partMeasures;
    for (size_t i = 0; i < sequencesPerMeasure.size(); ++i) {
        if (i > 0) {
            globalMeasures += ",";
            partMeasures += ",";
        }
        globalMeasures += i == 0
                          ? R"({ "id": "m1", "key": { "fifths": 0 }, "time": { "count": 4, "unit": 4 } })"
                          : R"({ "id": "m)" + std::to_string(i + 1) + R"(" })";
        partMeasures += "{";
        if (i == 0) {
            partMeasures += R"("clefs": [ { "clef": { "sign": "G", "staffPosition": -2 } } ], )";
        }
        partMeasures += R"("sequences": )" + sequencesPerMeasure[i];
        if (i < partExtras.size()) {
            partMeasures += partExtras[i];
        }
        partMeasures += "}";
    }
    return R"({
  "mnx": { "version": )" + std::to_string(mnx::MNX_VERSION) + R"( },
  "global": { "measures": [ )" + globalMeasures + R"( ])" + globalExtras + R"( },
  "parts": [ { "id": "P1", "measures": [ )" + partMeasures + R"( ] } ]
})";
}

// A sequence of one whole note, with an optional direction hint.
std::string wholeNoteSequence(const char* step, int octave, const char* hint = nullptr)
{
    std::string result = R"({ "content": [ { "duration": { "base": "whole" }, "notes": [ { "pitch": { "octave": )"
                         + std::to_string(octave) + R"(, "step": ")" + step + R"(" } } ] } ])";
    if (hint) {
        result += R"(, "directionHint": ")" + std::string(hint) + R"(")";
    }
    return result + " }";
}

// A sequence of four quarter notes on one pitch, with an optional direction hint.
std::string quarterNoteSequence(const char* step, int octave, const char* hint = nullptr)
{
    const std::string event = R"({ "duration": { "base": "quarter" }, "notes": [ { "pitch": { "octave": )"
                              + std::to_string(octave) + R"(, "step": ")" + step + R"(" } } ] })";
    std::string result = R"({ "content": [ )" + event + "," + event + "," + event + "," + event + " ]";
    if (hint) {
        result += R"(, "directionHint": ")" + std::string(hint) + R"(")";
    }
    return result + " }";
}

std::string sequencesArray(const std::vector<std::string>& sequences)
{
    std::string result = "[ ";
    for (size_t i = 0; i < sequences.size(); ++i) {
        result += (i > 0 ? ", " : "") + sequences[i];
    }
    return result + " ]";
}

const Measure* nthMeasure(const Score* score, size_t index)
{
    const Measure* measure = score->firstMeasure();
    for (size_t i = 0; measure && i < index; ++i) {
        measure = measure->nextMeasure();
    }
    return measure;
}

// The chords on a track in a measure, in order.
std::vector<const Chord*> chordsOnTrack(const Measure* measure, track_idx_t track)
{
    std::vector<const Chord*> result;
    for (const Segment* segment = measure->first(SegmentType::ChordRest); segment;
         segment = segment->next(SegmentType::ChordRest)) {
        const EngravingItem* item = segment->element(track);
        if (item && item->isChord()) {
            result.push_back(toChord(item));
        }
    }
    return result;
}

int firstPitchOnTrack(const Measure* measure, track_idx_t track)
{
    const auto chords = chordsOnTrack(measure, track);
    return chords.empty() ? -1 : chords.front()->notes().front()->pitch();
}

// Measures of a document exercising direction-hint voice allocation. Pitches identify the
// sequences: C4 = 60, D4 = 62, E4 = 64, C5 = 72, E5 = 76, A5 = 81, C6 = 84.
std::string directionHintMnx()
{
    return singleStaffMnx({
            // m1: a lower voice listed before its upper voice
            sequencesArray({ wholeNoteSequence("C", 4, "lower"), wholeNoteSequence("C", 5, "upper") }),
            // m2: three upper voices; the third overflows into voice 2
            sequencesArray({ wholeNoteSequence("C", 6, "upper"), wholeNoteSequence("A", 5, "upper"),
                             quarterNoteSequence("E", 5, "upper") }),
            // m3: the hinted voices fill the staff before the unhinted one is placed
            sequencesArray({ wholeNoteSequence("D", 4), wholeNoteSequence("C", 6, "upper"), wholeNoteSequence("A", 5, "upper"),
                             quarterNoteSequence("E", 5, "upper"), wholeNoteSequence("C", 4, "lower") }),
            // m4: unhinted voices take what the hinted one leaves
            sequencesArray({ wholeNoteSequence("D", 4), wholeNoteSequence("C", 4, "lower"), wholeNoteSequence("E", 4) }),
            // m5: a lone lower voice
            sequencesArray({ wholeNoteSequence("C", 4, "lower") }),
        });
}
} // namespace

//---------------------------------------------------------
//   direction hint tests
//---------------------------------------------------------

TEST_F(Mnx_UnitTests, directionHintAllocation)
{
    std::unique_ptr<MasterScore> score(importMnxFromJson(directionHintMnx(), u"<directionHints>/hints.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());

    // m1: upper takes voice 1 and lower voice 2, whatever order they are listed in.
    const Measure* m1 = nthMeasure(score.get(), 0);
    ASSERT_TRUE(m1);
    EXPECT_EQ(firstPitchOnTrack(m1, 0), 72);
    EXPECT_EQ(firstPitchOnTrack(m1, 1), 60);

    // m2: upper voices fill voices 1 and 3, then the third takes voice 2 with its stems held up.
    const Measure* m2 = nthMeasure(score.get(), 1);
    ASSERT_TRUE(m2);
    EXPECT_EQ(firstPitchOnTrack(m2, 0), 84);
    EXPECT_EQ(firstPitchOnTrack(m2, 2), 81);
    const auto overflow = chordsOnTrack(m2, 1);
    ASSERT_EQ(overflow.size(), size_t(4));
    for (const Chord* chord : overflow) {
        EXPECT_EQ(chord->notes().front()->pitch(), 76);
        EXPECT_EQ(chord->stemDirection(), DirectionV::UP);
    }
    EXPECT_EQ(chordsOnTrack(m2, 0).front()->stemDirection(), DirectionV::AUTO);

    // m3: the hinted voices are placed first and fill all four voices, so the unhinted D4 is dropped.
    const Measure* m3 = nthMeasure(score.get(), 2);
    ASSERT_TRUE(m3);
    EXPECT_EQ(firstPitchOnTrack(m3, 0), 84);
    EXPECT_EQ(firstPitchOnTrack(m3, 2), 81);
    EXPECT_EQ(firstPitchOnTrack(m3, 1), 76);
    EXPECT_EQ(firstPitchOnTrack(m3, 3), 60);

    // m4: unhinted voices take the lowest voices the lower voice leaves free.
    const Measure* m4 = nthMeasure(score.get(), 3);
    ASSERT_TRUE(m4);
    EXPECT_EQ(firstPitchOnTrack(m4, 0), 62);
    EXPECT_EQ(firstPitchOnTrack(m4, 1), 60);
    EXPECT_EQ(firstPitchOnTrack(m4, 2), 64);

    // m5: a lone lower voice goes to voice 2, over a hidden full-measure rest in voice 1.
    const Measure* m5 = nthMeasure(score.get(), 4);
    ASSERT_TRUE(m5);
    EXPECT_EQ(firstPitchOnTrack(m5, 1), 60);
    const Segment* first = m5->first(SegmentType::ChordRest);
    ASSERT_TRUE(first);
    const EngravingItem* voice1 = first->element(0);
    ASSERT_TRUE(voice1 && voice1->isRest());
    EXPECT_TRUE(toRest(voice1)->durationType().isMeasure());
    EXPECT_FALSE(voice1->visible());
    for (const Segment* segment = first->next(SegmentType::ChordRest); segment; segment = segment->next(SegmentType::ChordRest)) {
        EXPECT_FALSE(segment->element(0)) << "voice 1 should hold only the hidden full-measure rest";
    }
}

TEST_F(Mnx_UnitTests, directionHintPreservesVoice1GapRest)
{
    const std::string spaces = R"({ "content": [ { "type": "space", "duration": [1, 1] } ] })";
    const std::string json = singleStaffMnx({ sequencesArray({ spaces, wholeNoteSequence("C", 4, "lower") }) });
    std::unique_ptr<MasterScore> score(importMnxFromJson(json, u"<directionHints>/gap.mnx"));
    ASSERT_TRUE(score);

    const Measure* measure = score->firstMeasure();
    ASSERT_TRUE(measure);
    const Segment* segment = measure->findSegmentR(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(segment);
    const EngravingItem* voice1 = segment->element(0);
    ASSERT_TRUE(voice1 && voice1->isRest());
    EXPECT_TRUE(toRest(voice1)->isGap());
    EXPECT_FALSE(toRest(voice1)->durationType().isMeasure());
    EXPECT_EQ(firstPitchOnTrack(measure, 1), 60);
}

TEST_F(Mnx_UnitTests, directionHintExport)
{
    std::unique_ptr<MasterScore> score(importMnxFromJson(directionHintMnx(), u"<directionHints>/hints.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());

    const std::string json = exportMnxJson(score.get());
    ASSERT_FALSE(json.empty());
    auto doc = mnx::Document::create(json.data(), json.size());
    ASSERT_TRUE(mnx::validation::schemaValidate(doc));
    const auto partMeasures = doc.parts()[0].measures();
    ASSERT_EQ(partMeasures.size(), size_t(5));

    const auto hintsAndStems = [](const mnx::part::Measure& measure) {
        std::vector<std::pair<mnx::DirectionHint, bool> > result;
        for (const auto& sequence : measure.sequences()) {
            bool hasStem = false;
            for (const auto& item : sequence.content()) {
                if (item.type() == mnx::sequence::Event::ContentTypeValue && item.get<mnx::sequence::Event>().stemDirection()) {
                    hasStem = true;
                }
            }
            result.emplace_back(sequence.directionHint(), hasStem);
        }
        return result;
    };
    using Hint = mnx::DirectionHint;
    using HintsAndStems = std::vector<std::pair<Hint, bool> >;

    // Voices are written in voice order, each hinted by where MuseScore points its stems.
    EXPECT_EQ(hintsAndStems(partMeasures[0]), (HintsAndStems { { Hint::Upper, false }, { Hint::Lower, false } }));
    // The overflowing upper voice sits in voice 2, so it is written as lower with its forced stems.
    EXPECT_EQ(hintsAndStems(partMeasures[1]),
              (HintsAndStems { { Hint::Upper, false }, { Hint::Lower, true }, { Hint::Upper, false } }));
    // The lone lower voice is written alone: its hidden full-measure rest in voice 1 is omitted.
    EXPECT_EQ(hintsAndStems(partMeasures[4]), (HintsAndStems { { Hint::Lower, false } }));
}

TEST_F(Mnx_UnitTests, directionHintOmittedForSingleVoice)
{
    std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx({ sequencesArray({ wholeNoteSequence("C", 5) }) }),
                                                         u"<directionHints>/single.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());

    const std::string json = exportMnxJson(score.get());
    ASSERT_FALSE(json.empty());
    auto doc = mnx::Document::create(json.data(), json.size());
    const auto sequences = doc.parts()[0].measures()[0].sequences();
    ASSERT_EQ(sequences.size(), size_t(1));
    EXPECT_EQ(sequences[0].dump().find("directionHint"), std::string::npos);
}

//---------------------------------------------------------
//   caesura tests
//---------------------------------------------------------

TEST_F(Mnx_UnitTests, caesuraMapping)
{
    struct Case {
        mnx::CaesuraShape shape;
        unsigned marks;
        SymId sym;
    };
    const Case cases[] = {
        { mnx::CaesuraShape::Normal, 2, SymId::caesura },
        { mnx::CaesuraShape::Normal, 1, SymId::caesuraSingleStroke },
        { mnx::CaesuraShape::Curved, 2, SymId::caesuraCurved },
        { mnx::CaesuraShape::Short, 2, SymId::caesuraShort },
        { mnx::CaesuraShape::Thick, 2, SymId::caesuraThick },
    };
    for (const Case& c : cases) {
        SCOPED_TRACE(TConv::toXml(c.sym).ascii());
        EXPECT_EQ(toMuseScoreCaesuraSym(c.shape, c.marks), c.sym);
        const MnxCaesura back = toMnxCaesura(c.sym);
        EXPECT_EQ(back.shape, c.shape);
        EXPECT_EQ(back.marks, c.marks);
    }
    // MuseScore has no single-stroke form of the other shapes, so the shape wins.
    EXPECT_EQ(toMuseScoreCaesuraSym(mnx::CaesuraShape::Thick, 1), SymId::caesuraThick);
}

TEST_F(Mnx_UnitTests, caesuraReplacesBreathMarkOnSameEvent)
{
    const std::string sequences
        =
            R"([ { "content": [ { "duration": { "base": "whole" },
        "markings": { "breath": { "symbol": "comma" }, "caesura": { "shape": "curved" } },
        "notes": [ { "pitch": { "octave": 5, "step": "C" } } ] } ] } ])";
    std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx({ sequences }), u"<caesura>/both.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());

    const Measure* measure = score->firstMeasure();
    ASSERT_TRUE(measure);
    std::vector<const Breath*> breaths;
    for (const Segment* segment = measure->first(SegmentType::Breath); segment; segment = segment->next(SegmentType::Breath)) {
        if (const EngravingItem* item = segment->element(0)) {
            breaths.push_back(toBreath(item));
        }
    }
    ASSERT_EQ(breaths.size(), size_t(1));
    EXPECT_TRUE(breaths.front()->isCaesura());
    EXPECT_EQ(breaths.front()->symId(), SymId::caesuraCurved);
}

//---------------------------------------------------------
//   staff config tests
//---------------------------------------------------------

TEST_F(Mnx_UnitTests, staffConfigMidMeasureMovesToNextBarline)
{
    const std::string whole = sequencesArray({ wholeNoteSequence("C", 5) });
    // m1 changes to one line halfway through; m3 changes to three lines halfway through, with
    // no measure after it to take the change.
    std::unique_ptr<MasterScore> score(importMnxFromJson(
                                           singleStaffMnx({ whole, whole, whole },
    {
        R"(, "staffConfigs": [ { "config": { "lines": 1 }, "position": { "fraction": [1, 2] } } ])",
        "",
        R"(, "staffConfigs": [ { "config": { "lines": 3 }, "position": { "fraction": [1, 2] } } ])" }),
                                           u"<staffConfig>/midMeasure.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());

    const Staff* staff = score->staff(0);
    ASSERT_TRUE(staff);
    EXPECT_EQ(staff->lines(nthMeasure(score.get(), 0)->tick()), 5);
    EXPECT_EQ(staff->lines(nthMeasure(score.get(), 1)->tick()), 1);
    EXPECT_EQ(staff->lines(nthMeasure(score.get(), 2)->tick()), 1);
}

TEST_F(Mnx_UnitTests, staffConfigExportWritesChangesAndOmitsDefaults)
{
    const std::string whole = sequencesArray({ wholeNoteSequence("C", 5) });
    std::unique_ptr<MasterScore> score(importMnxFromJson(
                                           singleStaffMnx({ whole, whole, whole },
                                                          { R"(, "staffConfigs": [ { "config": { "lines": 1 } } ])",
                                                            "",
                                                            R"(, "staffConfigs": [ { "config": {} } ])" }),
                                           u"<staffConfig>/defaults.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    EXPECT_EQ(score->staff(0)->lines(nthMeasure(score.get(), 1)->tick()), 1);
    EXPECT_EQ(score->staff(0)->lines(nthMeasure(score.get(), 2)->tick()), 5);

    const std::string json = exportMnxJson(score.get());
    ASSERT_FALSE(json.empty());
    auto doc = mnx::Document::create(json.data(), json.size());
    ASSERT_TRUE(mnx::validation::schemaValidate(doc));
    const auto partMeasures = doc.parts()[0].measures();
    ASSERT_EQ(partMeasures.size(), size_t(3));

    // A staff config describes the whole staff, so only changes are written, and a return to
    // the defaults is an empty config.
    ASSERT_TRUE(partMeasures[0].staffConfigs());
    ASSERT_EQ(partMeasures[0].staffConfigs()->size(), size_t(1));
    EXPECT_EQ((*partMeasures[0].staffConfigs())[0].config().lines(), 1u);
    EXPECT_FALSE(partMeasures[1].staffConfigs());
    ASSERT_TRUE(partMeasures[2].staffConfigs());
    ASSERT_EQ(partMeasures[2].staffConfigs()->size(), size_t(1));
    EXPECT_EQ((*partMeasures[2].staffConfigs())[0].config().dump(), "{}");
}

//---------------------------------------------------------
//   tuplet tests
//---------------------------------------------------------

namespace {
// An event on C5 with the given note value.
std::string noteEvent(const char* base)
{
    return R"({ "duration": { "base": ")" + std::string(base) + R"(" }, "notes": [ { "pitch": { "octave": 5, "step": "C" } } ] })";
}

std::string dottedNoteEvent(const char* base)
{
    return R"({ "duration": { "base": ")" + std::string(base)
           + R"(", "dots": 1 }, "notes": [ { "pitch": { "octave": 5, "step": "C" } } ] })";
}

std::string spaceItem(int numerator, int denominator)
{
    return R"({ "type": "space", "duration": [)" + std::to_string(numerator) + ", " + std::to_string(denominator) + "] }";
}

// A tuplet of `innerMultiple` inner note values in the time of `outerMultiple` outer ones.
std::string tupletItem(const char* outerBase, int outerMultiple, const std::string& innerDuration, int innerMultiple,
                       const std::vector<std::string>& content)
{
    std::string items;
    for (size_t i = 0; i < content.size(); ++i) {
        items += (i > 0 ? ", " : "") + content[i];
    }
    return R"({ "type": "tuplet", "outer": { "duration": { "base": ")" + std::string(outerBase) + R"(" }, "multiple": )"
           + std::to_string(outerMultiple) + R"( }, "inner": { "duration": )" + innerDuration + R"(, "multiple": )"
           + std::to_string(innerMultiple) + R"( }, "content": [ )" + items + " ] }";
}

std::string contentSequence(const std::vector<std::string>& content)
{
    std::string items;
    for (size_t i = 0; i < content.size(); ++i) {
        items += (i > 0 ? ", " : "") + content[i];
    }
    return R"({ "content": [ )" + items + " ] }";
}

// A tuplet MuseScore cannot represent: two dotted quarters in the time of one quarter, whose
// outer value is not a whole multiple of its inner value.
std::string unimportableTuplet()
{
    return tupletItem("quarter", 1, R"({ "base": "quarter", "dots": 1 })", 2,
                      { dottedNoteEvent("quarter"), dottedNoteEvent("quarter") });
}

const ChordRest* chordRestAt(const Measure* measure, const Fraction& rTick)
{
    const Segment* segment = measure->findSegmentR(SegmentType::ChordRest, rTick);
    const EngravingItem* item = segment ? segment->element(0) : nullptr;
    return item && item->isChordRest() ? toChordRest(item) : nullptr;
}
} // namespace

TEST_F(Mnx_UnitTests, tupletThatCannotImportIsSkipped)
{
    // The unimportable tuplet appears at the top level and nested inside a valid tuplet. Each
    // becomes a gap in whatever encloses it, and the valid tuplets around it are unaffected.
    const std::string eighthTriplet = tupletItem("eighth", 2, R"({ "base": "eighth" })", 3,
                                                 { noteEvent("eighth"), noteEvent("eighth"), noteEvent("eighth") });
    const std::string quarterTriplet = tupletItem("quarter", 2, R"({ "base": "quarter" })", 3,
                                                  { noteEvent("quarter"), unimportableTuplet(), noteEvent("quarter") });
    std::unique_ptr<MasterScore> score(importMnxFromJson(
                                           singleStaffMnx({ sequencesArray({ contentSequence({ unimportableTuplet(), eighthTriplet,
                                                                                               quarterTriplet }) }) }),
                                           u"<tuplets>/unimportable.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    const Measure* measure = score->firstMeasure();
    ASSERT_TRUE(measure);

    // The top-level tuplet is a gap belonging to no tuplet.
    const ChordRest* first = chordRestAt(measure, Fraction(0, 1));
    ASSERT_TRUE(first && first->isRest());
    EXPECT_TRUE(toRest(first)->isGap());
    EXPECT_FALSE(first->tuplet());

    // The eighth-note triplet keeps its three chords.
    const ChordRest* e1 = chordRestAt(measure, Fraction(1, 4));
    const ChordRest* e2 = chordRestAt(measure, Fraction(1, 3));
    const ChordRest* e3 = chordRestAt(measure, Fraction(5, 12));
    ASSERT_TRUE(e1 && e2 && e3);
    const Tuplet* eighths = e1->tuplet();
    ASSERT_TRUE(eighths);
    EXPECT_EQ(e2->tuplet(), eighths);
    EXPECT_EQ(e3->tuplet(), eighths);
    EXPECT_EQ(eighths->elements().size(), size_t(3));

    // The quarter-note triplet holds its two chords with the nested tuplet's gap between them.
    const ChordRest* q1 = chordRestAt(measure, Fraction(1, 2));
    const ChordRest* q2 = chordRestAt(measure, Fraction(2, 3));
    const ChordRest* q3 = chordRestAt(measure, Fraction(5, 6));
    ASSERT_TRUE(q1 && q2 && q3);
    const Tuplet* quarters = q1->tuplet();
    ASSERT_TRUE(quarters);
    EXPECT_NE(quarters, eighths);
    EXPECT_TRUE(q1->isChord());
    ASSERT_TRUE(q2->isRest());
    EXPECT_TRUE(toRest(q2)->isGap());
    EXPECT_EQ(q2->tuplet(), quarters);
    EXPECT_TRUE(q3->isChord());
    EXPECT_EQ(q3->tuplet(), quarters);
    EXPECT_EQ(quarters->elements().size(), size_t(3));
}

TEST_F(Mnx_UnitTests, tupletWithOtherOuterValueImports)
{
    // Three eighths in the time of one quarter, then a quarter.
    const std::string triplet = tupletItem("quarter", 1, R"({ "base": "eighth" })", 3,
                                           { noteEvent("eighth"), noteEvent("eighth"), noteEvent("eighth") });
    std::unique_ptr<MasterScore> score(importMnxFromJson(
                                           singleStaffMnx({ sequencesArray({ contentSequence({ triplet, noteEvent("quarter"),
                                                                                               noteEvent("half") }) }) }),
                                           u"<tuplets>/otherOuterValue.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    const Measure* measure = score->firstMeasure();
    ASSERT_TRUE(measure);
    const ChordRest* first = chordRestAt(measure, Fraction(0, 1));
    ASSERT_TRUE(first && first->tuplet());
    const Tuplet* tuplet = first->tuplet();
    EXPECT_EQ(tuplet->ticks(), Fraction(1, 4));
    EXPECT_EQ(tuplet->ratio(), Fraction(3, 2));
    EXPECT_EQ(tuplet->baseLen().type(), DurationType::V_EIGHTH);
    EXPECT_EQ(tuplet->elements().size(), size_t(3));
    const ChordRest* after = chordRestAt(measure, Fraction(1, 4));
    ASSERT_TRUE(after);
    EXPECT_FALSE(after->tuplet());
    EXPECT_EQ(after->ticks(), Fraction(1, 4));
}

TEST_F(Mnx_UnitTests, allSpaceTupletBecomesGap)
{
    // A tuplet holding only spaces (and graces) becomes one gap in whatever encloses it: the
    // measure at the top level, or the enclosing tuplet when nested. Its graces have nothing
    // to attach to and are dropped.
    const std::string grace = R"({ "type": "grace", "content": [ )" + noteEvent("eighth") + " ] }";
    const std::string topLevelSpaces = tupletItem("quarter", 2, R"({ "base": "quarter" })", 3,
                                                  { spaceItem(1, 4), grace, spaceItem(1, 4), spaceItem(1, 4) });
    const std::string nestedSpaces = tupletItem("quarter", 1, R"({ "base": "eighth" })", 3,
                                                { spaceItem(1, 8), spaceItem(1, 8), spaceItem(1, 8) });
    const std::string tripletJson = tupletItem("quarter", 2, R"({ "base": "quarter" })", 3,
                                               { noteEvent("quarter"), nestedSpaces, noteEvent("quarter") });
    std::unique_ptr<MasterScore> score(importMnxFromJson(
                                           singleStaffMnx({ sequencesArray({ contentSequence({ topLevelSpaces, tripletJson }) }) }),
                                           u"<tuplets>/allSpaces.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    const Measure* measure = score->firstMeasure();
    ASSERT_TRUE(measure);

    // At the top level: a single gap belonging to no tuplet, and nothing else until the triplet.
    const ChordRest* topGap = chordRestAt(measure, Fraction(0, 1));
    ASSERT_TRUE(topGap && topGap->isRest());
    EXPECT_TRUE(toRest(topGap)->isGap());
    EXPECT_FALSE(topGap->tuplet());
    EXPECT_FALSE(chordRestAt(measure, Fraction(1, 6)));
    EXPECT_FALSE(chordRestAt(measure, Fraction(1, 3)));

    // Nested: the gap belongs to the enclosing triplet, between its two chords.
    const ChordRest* first = chordRestAt(measure, Fraction(1, 2));
    const ChordRest* nestedGap = chordRestAt(measure, Fraction(2, 3));
    const ChordRest* last = chordRestAt(measure, Fraction(5, 6));
    ASSERT_TRUE(first && nestedGap && last);
    const Tuplet* triplet = first->tuplet();
    ASSERT_TRUE(triplet);
    ASSERT_TRUE(nestedGap->isRest());
    EXPECT_TRUE(toRest(nestedGap)->isGap());
    EXPECT_EQ(nestedGap->tuplet(), triplet);
    EXPECT_EQ(last->tuplet(), triplet);
    EXPECT_EQ(triplet->elements().size(), size_t(3));

    // The skipped grace note is not attached to either neighbor.
    ASSERT_TRUE(first->isChord());
    EXPECT_TRUE(toChord(first)->graceNotes().empty());
}

TEST_F(Mnx_UnitTests, noteSlidesRoundTrip)
{
    const std::string sequences
        =
            R"([{"content":[{"duration":{"base":"whole"},"notes":[
        {"pitch":{"step":"C","octave":5},"markings":{"slideIn":{"type":"scoop"},"slideOut":{"type":"falloff"}}},
        {"pitch":{"step":"E","octave":5},"markings":{"slideIn":{"type":"plop"},"slideOut":{"type":"doit"}}}
    ]}]}])";
    std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx({ sequences }), u"<slides>/slides.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    const std::string json = exportMnxJson(score.get());
    auto doc = mnx::Document::create(json.data(), json.size());
    ASSERT_TRUE(mnx::validation::schemaValidate(doc));
    const auto event = doc.parts()[0].measures()[0].sequences()[0].content()[0].get<mnx::sequence::Event>();
    ASSERT_TRUE(event.notes());
    const auto notes = *event.notes();
    ASSERT_EQ(notes.size(), size_t(2));
    ASSERT_TRUE(notes[0].markings());
    ASSERT_TRUE(notes[1].markings());
    EXPECT_EQ(notes[0].markings()->slideIn()->type(), mnx::SlideIntoNoteType::Scoop);
    EXPECT_EQ(notes[0].markings()->slideOut()->type(), mnx::SlideOutOfNoteType::Falloff);
    EXPECT_EQ(notes[1].markings()->slideIn()->type(), mnx::SlideIntoNoteType::Plop);
    EXPECT_EQ(notes[1].markings()->slideOut()->type(), mnx::SlideOutOfNoteType::Doit);
}

TEST_F(Mnx_UnitTests, lyricExtenderUsesActualTupletDuration)
{
    const std::string sequences
        =
            R"([{"content":[
        {"duration":{"base":"half"},"notes":[{"pitch":{"step":"C","octave":5}}],
         "lyrics":{"lines":{"1":{"text":"Ah","extender":{"target":"last"}},"2":{"text":"Oh"}}}},
        {"type":"tuplet","inner":{"duration":{"base":"quarter"},"multiple":3},
         "outer":{"duration":{"base":"quarter"},"multiple":2},"content":[
            {"duration":{"base":"quarter"},"notes":[{"pitch":{"step":"D","octave":5}}]},
            {"duration":{"base":"quarter"},"notes":[{"pitch":{"step":"E","octave":5}}]},
            {"id":"last","duration":{"base":"quarter"},"notes":[{"pitch":{"step":"F","octave":5}}]}
        ]}
    ]}])";
    std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx({ sequences }, {}, R"(, "lyrics": { "lineOrder": [ "1", "2" ] })"),
                                                         u"<extender>/lyrics.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    const ChordRest* first = toChordRest(score->firstMeasure()->first(SegmentType::ChordRest)->element(0));
    ASSERT_EQ(first->lyrics().size(), size_t(2));
    EXPECT_EQ(first->lyrics()[0]->ticks(), Fraction(5, 6));
    const std::string json = exportMnxJson(score.get());
    auto doc = mnx::Document::create(json.data(), json.size());
    const auto validation = mnx::validation::schemaValidate(doc, { .collectIds = true });
    ASSERT_TRUE(validation);
    ASSERT_TRUE(validation.ids);
    doc.buildEntityMapFromIndex(*validation.ids);
    const auto event = doc.parts()[0].measures()[0].sequences()[0].content()[0].get<mnx::sequence::Event>();
    ASSERT_TRUE(doc.mnx().support());
    EXPECT_TRUE(doc.mnx().support()->useLyricExtenders());
    EXPECT_FALSE(event.lyrics()->lines()->at("2").extender());
    const auto line = event.lyrics()->lines()->at("1");
    ASSERT_TRUE(line.extender());
    ASSERT_TRUE(line.extender()->target());
    const auto info = doc.getEntityMap().getEventInfo(*line.extender()->target());
    EXPECT_EQ(info.elapsedTime + info.actualDuration, mnx::FractionValue(1, 1));
}

TEST_F(Mnx_UnitTests, lyricExtenderInvalidTargetIsIgnored)
{
    for (const std::string target : { "missing", "m1", "n1" }) {
        SCOPED_TRACE(target);
        const std::string sequences
            =
                R"([{"content":[
            {"duration":{"base":"whole"},"notes":[{"id":"n1","pitch":{"step":"C","octave":5}}],
             "lyrics":{"lines":{"1":{"text":"Ah","extender":{"target":")" + target + R"("}}}}}
        ]}])";
        std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx({ sequences }, {}, R"(, "lyrics": { "lineOrder": [ "1" ] })"),
                                                             u"<extender>/invalid-target.mnx"));
        ASSERT_TRUE(score);
        const ChordRest* first = toChordRest(score->firstMeasure()->first(SegmentType::ChordRest)->element(0));
        ASSERT_EQ(first->lyrics().size(), size_t(1));
        EXPECT_EQ(first->lyrics()[0]->ticks(), Fraction(0, 1));
    }
}

TEST_F(Mnx_UnitTests, navigationTypesRoundTrip)
{
    const std::vector<std::pair<mnx::JumpType, JumpType> > jumps {
        { mnx::JumpType::Dc, JumpType::DC },
        { mnx::JumpType::DcAlFine, JumpType::DC_AL_FINE },
        { mnx::JumpType::DcAlCoda, JumpType::DC_AL_CODA },
        { mnx::JumpType::DsAlCoda, JumpType::DS_AL_CODA },
        { mnx::JumpType::DsAlFine, JumpType::DS_AL_FINE },
        { mnx::JumpType::Segno, JumpType::DS }
    };
    for (const auto& [mnxType, msType] : jumps) {
        EXPECT_EQ(toMuseScoreJumpType(mnxType), msType);
        EXPECT_EQ(toMnxJumpType(msType), mnxType);
    }
}

TEST_F(Mnx_UnitTests, codaNavigationAndGlobalCaesuraRoundTrip)
{
    const std::string sequence = R"([{"content":[{"duration":{"base":"whole"},"notes":[{"pitch":{"step":"C","octave":5}}]}]}])";
    const std::string input = singleStaffMnx({ sequence, sequence, sequence, sequence });
    auto source = mnx::Document::create(input.data(), input.size());
    auto measures = source.global().measures();
    measures[0].ensure_segno(mnx::FractionValue(0, 1));
    measures[1].ensure_jump(mnx::JumpType::ToCoda, mnx::FractionValue(1, 1));
    measures[2].ensure_jump(mnx::JumpType::DsAlCoda, mnx::FractionValue(1, 1));
    measures[3].ensure_coda(mnx::FractionValue(0, 1));
    measures[3].ensure_caesura().set_shape(mnx::CaesuraShape::Curved);
    std::unique_ptr<MasterScore> score(importMnxFromJson(source.dump(), u"<navigation>/coda.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    const std::string json = exportMnxJson(score.get());
    auto doc = mnx::Document::create(json.data(), json.size());
    ASSERT_TRUE(mnx::validation::schemaValidate(doc));
    const auto result = doc.global().measures();
    ASSERT_TRUE(result[0].segno());
    ASSERT_TRUE(result[1].jump());
    EXPECT_EQ(result[1].jump()->type(), mnx::JumpType::ToCoda);
    ASSERT_TRUE(result[2].jump());
    EXPECT_EQ(result[2].jump()->type(), mnx::JumpType::DsAlCoda);
    ASSERT_TRUE(result[3].coda());
    ASSERT_TRUE(result[3].caesura());
    EXPECT_EQ(result[3].caesura()->shape(), mnx::CaesuraShape::Curved);
}

//---------------------------------------------------------
//   positioned text tests
//---------------------------------------------------------

namespace {
// The texts of type T attached to a segment at the given tick of the first measure, in order.
template<typename T>
std::vector<const T*> textsAt(MasterScore* score, const Fraction& rTick)
{
    std::vector<const T*> result;
    const Measure* measure = score->firstMeasure();
    for (const Segment* seg = measure->first(SegmentType::Duration); seg; seg = seg->next(SegmentType::Duration)) {
        if (seg->rtick() != rTick) {
            continue;
        }
        for (const EngravingItem* annotation : seg->annotations()) {
            if (T::classof(annotation)) {
                result.push_back(static_cast<const T*>(annotation));
            }
        }
    }
    return result;
}
} // namespace

TEST_F(Mnx_UnitTests, formattedTextChunksMergeAndConvert)
{
    MnxTextChunks chunks;
    appendMnxTextChunk(chunks, u"dolce ");
    appendMnxTextChunk(chunks, u"& <espr.> ");
    appendMnxTextChunk(chunks, String());
    appendMnxGlyphChunk(chunks, SymId::metNoteQuarterUp);
    appendMnxGlyphChunk(chunks, SymId::noSym);
    appendMnxGlyphChunk(chunks, SymId::metAugmentationDot);
    appendMnxTextChunk(chunks, u" = 60");

    // Adjacent runs of the same kind merge; empty text and noSym contribute nothing.
    ASSERT_EQ(chunks.size(), size_t(3));
    ASSERT_TRUE(std::holds_alternative<String>(chunks[0].content));
    EXPECT_EQ(std::get<String>(chunks[0].content), String(u"dolce & <espr.> "));
    ASSERT_TRUE(std::holds_alternative<MnxTextGlyphs>(chunks[1].content));
    EXPECT_EQ(std::get<MnxTextGlyphs>(chunks[1].content), (MnxTextGlyphs { SymId::metNoteQuarterUp, SymId::metAugmentationDot }));
    ASSERT_TRUE(std::holds_alternative<String>(chunks[2].content));
    EXPECT_EQ(std::get<String>(chunks[2].content), String(u" = 60"));

    EXPECT_EQ(mnxTextChunksToXmlText(chunks),
              String(u"dolce &amp; &lt;espr.&gt; <sym>metNoteQuarterUp</sym><sym>metAugmentationDot</sym> = 60"));
}

TEST_F(Mnx_UnitTests, positionedTextImportsAsStaffText)
{
    const std::string sequence = R"([{"content":[{"duration":{"base":"whole"},"notes":[{"pitch":{"step":"C","octave":5}}]}]}])";
    const std::string text
        =
            R"(, "text": [
        { "text": [ { "text": "Allegro " }, { "type": "smufl", "glyphs": [ "metNoteQuarterUp", "notASmuflGlyph" ] } ] },
        { "placement": "below", "position": { "fraction": [ 3, 8 ] }, "text": [ { "text": "dolce" } ] }
    ])";
    std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx({ sequence }, { text }), u"<text>/import.mnx"));
    ASSERT_TRUE(score);

    const auto atStart = textsAt<StaffText>(score.get(), Fraction(0, 1));
    ASSERT_EQ(atStart.size(), size_t(1));
    // The unknown glyph is skipped rather than dropping the whole text.
    EXPECT_EQ(atStart[0]->xmlText(), String(u"Allegro <sym>metNoteQuarterUp</sym>"));
    const EngravingItem* startText = atStart[0];
    EXPECT_EQ(startText->placement(), startText->propertyDefault(Pid::PLACEMENT).value<PlacementV>());

    // No event starts at 3/8, so the text gets a segment of its own.
    const auto midMeasure = textsAt<StaffText>(score.get(), Fraction(3, 8));
    ASSERT_EQ(midMeasure.size(), size_t(1));
    EXPECT_EQ(midMeasure[0]->xmlText(), String(u"dolce"));
    EXPECT_EQ(midMeasure[0]->placement(), PlacementV::BELOW);
}

TEST_F(Mnx_UnitTests, staffTextAndExpressionRoundTripByType)
{
    const std::string sequence = R"([{"content":[{"duration":{"base":"whole"},"notes":[{"pitch":{"step":"C","octave":5}}]}]}])";
    std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx({ sequence }), u"<text>/export.mnx"));
    ASSERT_TRUE(score);

    Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    StaffText* staffText = Factory::createStaffText(segment);
    staffText->setTrack(0);
    staffText->setXmlText(u"Allegro <sym>metNoteQuarterUp</sym> ca.");
    segment->add(staffText);
    Expression* expression = Factory::createExpression(segment);
    expression->setTrack(0);
    expression->setXmlText(u"dolce\nespr.");
    expression->setDirection(DirectionV::UP);
    segment->add(expression);
    Expression* autoExpression = Factory::createExpression(segment);
    autoExpression->setTrack(0);
    autoExpression->setXmlText(u"cantabile");
    segment->add(autoExpression);
    const PlacementV staffTextPlacement = staffText->placement();
    fixupAndLayoutScore(score.get());

    const std::string json = exportMnxJson(score.get());
    auto doc = mnx::Document::create(json.data(), json.size());
    ASSERT_TRUE(mnx::validation::schemaValidate(doc));
    const auto texts = doc.parts()[0].measures()[0].text();
    ASSERT_TRUE(texts);
    ASSERT_EQ(texts->size(), size_t(3));

    const auto mnxStaffText = texts.value()[0];
    EXPECT_EQ(mnxStaffText.type(), mnx::TextType::General);
    EXPECT_FALSE(mnxStaffText.position());
    EXPECT_FALSE(mnxStaffText.voice());
    EXPECT_EQ(mnxStaffText.placement(), staffTextPlacement == PlacementV::ABOVE
              ? mnx::MultiStaffPlacement::Above : mnx::MultiStaffPlacement::Below);
    const auto staffChunks = mnxStaffText.text();
    ASSERT_EQ(staffChunks.size(), size_t(3));
    EXPECT_EQ(staffChunks[0].get<mnx::text::Text>().text(), "Allegro ");
    EXPECT_EQ(staffChunks[1].get<mnx::text::Smufl>().glyphs().toStdVector(), std::vector<std::string> { "metNoteQuarterUp" });
    EXPECT_EQ(staffChunks[2].get<mnx::text::Text>().text(), " ca.");

    const auto mnxExpression = texts.value()[1];
    EXPECT_EQ(mnxExpression.type(), mnx::TextType::Expression);
    EXPECT_EQ(mnxExpression.placement(), mnx::MultiStaffPlacement::Above);
    EXPECT_FALSE(mnxExpression.voice());
    // A line break is written once, not once per fragment of the line.
    const auto expressionChunks = mnxExpression.text();
    ASSERT_EQ(expressionChunks.size(), size_t(1));
    EXPECT_EQ(expressionChunks[0].get<mnx::text::Text>().text(), "dolce\nespr.");

    // An Expression with no direction of its own leaves placement to the reader.
    EXPECT_EQ(texts.value()[2].type(), mnx::TextType::Expression);
    EXPECT_EQ(texts.value()[2].placement(), mnx::MultiStaffPlacement::Auto);

    std::unique_ptr<MasterScore> roundTrip(importMnxFromJson(json, u"<text>/roundtrip.mnx"));
    ASSERT_TRUE(roundTrip);
    const auto reimportedStaffText = textsAt<StaffText>(roundTrip.get(), Fraction(0, 1));
    ASSERT_EQ(reimportedStaffText.size(), size_t(1));
    EXPECT_EQ(reimportedStaffText[0]->xmlText(), String(u"Allegro <sym>metNoteQuarterUp</sym> ca."));
    EXPECT_EQ(reimportedStaffText[0]->placement(), staffTextPlacement);
    const auto reimportedExpressions = textsAt<Expression>(roundTrip.get(), Fraction(0, 1));
    ASSERT_EQ(reimportedExpressions.size(), size_t(2));
    EXPECT_EQ(reimportedExpressions[0]->xmlText(), String(u"dolce\nespr."));
    EXPECT_EQ(reimportedExpressions[0]->direction(), DirectionV::UP);
    EXPECT_EQ(reimportedExpressions[1]->xmlText(), String(u"cantabile"));
    EXPECT_EQ(reimportedExpressions[1]->direction(), DirectionV::AUTO);
}

TEST_F(Mnx_UnitTests, positionedTextVoiceRoundTrip)
{
    const std::string sequences
        =
            R"([{"voice":"upper","directionHint":"upper","content":[{"duration":{"base":"whole"},"notes":[{"pitch":{"step":"G","octave":5}}]}]},
        {"voice":"lower","directionHint":"lower","content":[{"duration":{"base":"whole"},"notes":[{"pitch":{"step":"C","octave":5}}]}]}])";
    const std::string text
        =
            R"(, "text": [
        { "type": "expression", "voice": "lower", "text": [ { "text": "one voice" } ] },
        { "type": "expression", "text": [ { "text": "all voices" } ] },
        { "type": "expression", "voice": "missing", "text": [ { "text": "unknown voice" } ] },
        { "voice": "lower", "text": [ { "text": "staff text" } ] }
    ])";
    std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx({ sequences }, { text }), u"<text>/voice.mnx"));
    ASSERT_TRUE(score);

    auto expectImported = [](MasterScore* imported) {
        const auto expressions = textsAt<Expression>(imported, Fraction(0, 1));
        ASSERT_EQ(expressions.size(), size_t(3));
        EXPECT_EQ(expressions[0]->voiceAssignment(), VoiceAssignment::CURRENT_VOICE_ONLY);
        EXPECT_EQ(expressions[0]->voice(), voice_idx_t(1));
        EXPECT_EQ(expressions[1]->voiceAssignment(), VoiceAssignment::ALL_VOICE_IN_INSTRUMENT);
        EXPECT_EQ(expressions[1]->voice(), voice_idx_t(0));
        // A voice no sequence uses cannot be honored, so the text applies to all voices.
        EXPECT_EQ(expressions[2]->voiceAssignment(), VoiceAssignment::ALL_VOICE_IN_INSTRUMENT);
        EXPECT_EQ(expressions[2]->voice(), voice_idx_t(0));
        const auto staffTexts = textsAt<StaffText>(imported, Fraction(0, 1));
        ASSERT_EQ(staffTexts.size(), size_t(1));
        EXPECT_EQ(staffTexts[0]->voice(), voice_idx_t(1));
    };
    expectImported(score.get());

    fixupAndLayoutScore(score.get());
    const std::string json = exportMnxJson(score.get());
    auto doc = mnx::Document::create(json.data(), json.size());
    ASSERT_TRUE(mnx::validation::schemaValidate(doc));
    const auto texts = doc.parts()[0].measures()[0].text();
    ASSERT_TRUE(texts);
    ASSERT_EQ(texts->size(), size_t(4));
    int voiced = 0;
    for (const auto& mnxText : texts.value()) {
        if (mnxText.voice()) {
            EXPECT_EQ(mnxText.voice().value(), makeMnxVoiceIdFromTrack(1, 1));
            ++voiced;
        }
    }
    EXPECT_EQ(voiced, 2);

    std::unique_ptr<MasterScore> roundTrip(importMnxFromJson(json, u"<text>/voice-roundtrip.mnx"));
    ASSERT_TRUE(roundTrip);
    expectImported(roundTrip.get());
}

//---------------------------------------------------------
//   anchoring tests
//---------------------------------------------------------

namespace {
// A 4/4 grand staff with one measure: staff 1 has voices "upper" and "lower", staff 2 has one.
// measureExtras is spliced into the part measure after its sequences.
std::string grandStaffMnx(const std::string& measureExtras)
{
    return R"({
  "mnx": { "version": )" + std::to_string(mnx::MNX_VERSION)
           +
           R"( },
  "global": { "measures": [ { "key": { "fifths": 0 }, "time": { "count": 4, "unit": 4 } } ] },
  "parts": [ { "id": "P1", "staves": 2, "measures": [ {
    "clefs": [ { "clef": { "sign": "G", "staffPosition": -2 } }, { "clef": { "sign": "F", "staffPosition": 2 }, "staff": 2 } ],
    "sequences": [
      { "voice": "upper", "directionHint": "upper", "content": [ { "duration": { "base": "whole" }, "notes": [ { "pitch": { "step": "G", "octave": 5 } } ] } ] },
      { "voice": "lower", "directionHint": "lower", "content": [ { "duration": { "base": "whole" }, "notes": [ { "pitch": { "step": "C", "octave": 5 } } ] } ] },
      { "staff": 2, "content": [ { "duration": { "base": "whole" }, "notes": [ { "pitch": { "step": "C", "octave": 3 } } ] } ] }
    ])" + measureExtras + R"( } ] } ]
})";
}

struct AnchorCase {
    const char* anchorJson;     // staff, voice, and placement shared by the dynamic and the text
    Fraction rTick;
    track_idx_t track;
    VoiceAssignment voiceAssignment;
    DirectionV direction;
    AutoOnOff centerBetweenStaves;
};

const std::vector<AnchorCase>& anchorCases()
{
    static const std::vector<AnchorCase> cases {
        { R"("staff": 1, "voice": "lower", "placement": "above")", Fraction(0, 1), 1,
          VoiceAssignment::CURRENT_VOICE_ONLY, DirectionV::UP, AutoOnOff::OFF },
        // Without a staff, the item applies to the whole part and lands on the staff its placement suggests.
        { R"("placement": "between")", Fraction(1, 4), 0,
          VoiceAssignment::ALL_VOICE_IN_INSTRUMENT, DirectionV::AUTO, AutoOnOff::ON },
        { R"("placement": "below")", Fraction(1, 2), VOICES,
          VoiceAssignment::ALL_VOICE_IN_INSTRUMENT, DirectionV::DOWN, AutoOnOff::OFF },
        { R"("staff": 2)", Fraction(3, 4), VOICES,
          VoiceAssignment::ALL_VOICE_IN_STAFF, DirectionV::AUTO, AutoOnOff::AUTO },
    };
    return cases;
}

std::string fractionJson(const Fraction& f)
{
    return "[ " + std::to_string(f.numerator()) + ", " + std::to_string(f.denominator()) + " ]";
}
} // namespace

TEST_F(Mnx_UnitTests, dynamicsAndTextShareAnchoring)
{
    std::string dynamics;
    std::string texts;
    for (const AnchorCase& c : anchorCases()) {
        const std::string sep = dynamics.empty() ? "" : ", ";
        const std::string position = R"("position": { "fraction": )" + fractionJson(c.rTick) + " }, ";
        dynamics += sep + R"({ "type": "immediate", "value": "p", )" + position + c.anchorJson + " }";
        texts += sep + R"({ "type": "expression", "text": [ { "text": "espr." } ], )" + position + c.anchorJson + " }";
    }
    const std::string json = grandStaffMnx(R"(, "dynamics": [ )" + dynamics + R"( ], "text": [ )" + texts + " ]");

    auto expectAnchored = [](MasterScore* score) {
        for (const AnchorCase& c : anchorCases()) {
            SCOPED_TRACE(c.anchorJson);
            const auto dynamicsAt = textsAt<Dynamic>(score, c.rTick);
            const auto expressionsAt = textsAt<Expression>(score, c.rTick);
            ASSERT_EQ(dynamicsAt.size(), size_t(1));
            ASSERT_EQ(expressionsAt.size(), size_t(1));
            for (const TextBase* item : { static_cast<const TextBase*>(dynamicsAt[0]), static_cast<const TextBase*>(expressionsAt[0]) }) {
                SCOPED_TRACE(item->typeName());
                EXPECT_EQ(item->track(), c.track);
                EXPECT_EQ(item->getProperty(Pid::VOICE_ASSIGNMENT).value<VoiceAssignment>(), c.voiceAssignment);
                EXPECT_EQ(item->getProperty(Pid::DIRECTION).value<DirectionV>(), c.direction);
                if (c.centerBetweenStaves != AutoOnOff::AUTO) {
                    EXPECT_EQ(item->getProperty(Pid::CENTER_BETWEEN_STAVES).value<AutoOnOff>(), c.centerBetweenStaves);
                }
            }
        }
    };

    std::unique_ptr<MasterScore> score(importMnxFromJson(json, u"<anchor>/import.mnx"));
    ASSERT_TRUE(score);
    expectAnchored(score.get());

    // Export writes the same anchor for both, and it comes back unchanged.
    fixupAndLayoutScore(score.get());
    const std::string exported = exportMnxJson(score.get());
    auto doc = mnx::Document::create(exported.data(), exported.size());
    ASSERT_TRUE(mnx::validation::schemaValidate(doc));
    const auto mnxMeasure = doc.parts()[0].measures()[0];
    const auto mnxDynamics = mnxMeasure.dynamics();
    const auto mnxTexts = mnxMeasure.text();
    ASSERT_TRUE(mnxDynamics);
    ASSERT_TRUE(mnxTexts);
    ASSERT_EQ(mnxDynamics->size(), mnxTexts->size());
    for (const auto& mnxText : mnxTexts.value()) {
        const auto position = mnxText.position() ? mnxText.position()->fraction() : mnx::FractionValue(0, 1);
        bool matched = false;
        for (const auto& mnxDynamic : mnxDynamics.value()) {
            if (mnxDynamic.position().fraction() == position) {
                matched = true;
                EXPECT_EQ(mnxDynamic.staff(), mnxText.staff());
                EXPECT_EQ(mnxDynamic.voice(), mnxText.voice());
                EXPECT_EQ(mnxDynamic.placement(), mnxText.placement());
            }
        }
        EXPECT_TRUE(matched);
    }

    std::unique_ptr<MasterScore> roundTrip(importMnxFromJson(exported, u"<anchor>/roundtrip.mnx"));
    ASSERT_TRUE(roundTrip);
    expectAnchored(roundTrip.get());
}

TEST_F(Mnx_UnitTests, staffTextWithoutStaffUsesPlacement)
{
    const std::string texts
        =
            R"(, "text": [
        { "placement": "below", "text": [ { "text": "Ped." } ] },
        { "placement": "between", "position": { "fraction": [ 1, 2 ] }, "text": [ { "text": "legato" } ] }
    ])";
    const std::string json = grandStaffMnx(texts);
    std::unique_ptr<MasterScore> score(importMnxFromJson(json, u"<anchor>/staffText.mnx"));
    ASSERT_TRUE(score);

    const auto below = textsAt<StaffText>(score.get(), Fraction(0, 1));
    ASSERT_EQ(below.size(), size_t(1));
    EXPECT_EQ(below[0]->track(), track_idx_t(VOICES));
    EXPECT_EQ(below[0]->placement(), PlacementV::BELOW);
    // Staff text cannot be centered between staves, so it keeps its default placement on the first staff.
    const auto between = textsAt<StaffText>(score.get(), Fraction(1, 2));
    ASSERT_EQ(between.size(), size_t(1));
    EXPECT_EQ(between[0]->track(), track_idx_t(0));
    const EngravingItem* betweenText = between[0];
    EXPECT_EQ(betweenText->placement(), betweenText->propertyDefault(Pid::PLACEMENT).value<PlacementV>());
}

//---------------------------------------------------------
//   notehead and enclosure tests
//---------------------------------------------------------

TEST_F(Mnx_UnitTests, noteheadShapesMapBothWays)
{
    using Shape = mnx::NoteheadShape;
    for (const Shape shape : { Shape::Oval, Shape::BackSlashed, Shape::Circled, Shape::CircleX, Shape::Diamond, Shape::Plus,
                               Shape::Slash, Shape::Slashed, Shape::Square, Shape::Triangle, Shape::TriangleDown, Shape::X }) {
        const NoteHeadGroup group = toMuseScoreNoteHeadGroup(shape);
        const auto [exportedShape, glyph] = toMnxNotehead(group, SymId::noSym, false);
        EXPECT_EQ(exportedShape, shape);
        EXPECT_FALSE(glyph);
    }
    // SMuFL's "1" slash runs from bottom left to top right, which MNX calls slashed.
    EXPECT_EQ(toMuseScoreNoteHeadGroup(Shape::Slashed), NoteHeadGroup::HEAD_SLASHED1);
    EXPECT_EQ(toMuseScoreNoteHeadGroup(Shape::BackSlashed), NoteHeadGroup::HEAD_SLASHED2);

    // A group that shares its shape with another, or has none, also carries its glyph.
    const auto [oldDiamond, oldDiamondGlyph] = toMnxNotehead(NoteHeadGroup::HEAD_DIAMOND_OLD, SymId::noteheadDiamondBlackOld, false);
    EXPECT_EQ(oldDiamond, Shape::Diamond);
    EXPECT_EQ(oldDiamondGlyph, std::optional<std::string>("noteheadDiamondBlackOld"));
    const auto [shapeNote, shapeNoteGlyph] = toMnxNotehead(NoteHeadGroup::HEAD_DO, SymId::noteShapeTriangleUpBlack, false);
    EXPECT_EQ(shapeNote, Shape::Custom);
    EXPECT_EQ(shapeNoteGlyph, std::optional<std::string>("noteShapeTriangleUpBlack"));

    // The glyph brings back the group and, when it names one, a head type.
    const auto doHead = findMuseScoreNoteHead("noteShapeTriangleUpBlack", NoteHeadGroup::HEAD_NORMAL, NoteHeadType::HEAD_QUARTER);
    ASSERT_TRUE(doHead);
    EXPECT_EQ(doHead->first, NoteHeadGroup::HEAD_DO);
    EXPECT_EQ(doHead->second, NoteHeadType::HEAD_QUARTER);
    const auto wholeDiamond = findMuseScoreNoteHead("noteheadDiamondWhole", NoteHeadGroup::HEAD_DIAMOND, NoteHeadType::HEAD_QUARTER);
    ASSERT_TRUE(wholeDiamond);
    EXPECT_EQ(wholeDiamond->first, NoteHeadGroup::HEAD_DIAMOND);
    EXPECT_EQ(wholeDiamond->second, NoteHeadType::HEAD_WHOLE);
    EXPECT_FALSE(findMuseScoreNoteHead("notASmuflGlyph", NoteHeadGroup::HEAD_NORMAL, NoteHeadType::HEAD_QUARTER));
}

TEST_F(Mnx_UnitTests, noteheadsAndEnclosuresRoundTrip)
{
    const std::string sequences
        =
            R"([{"content":[
        {"duration":{"base":"quarter"},"notes":[{"pitch":{"step":"C","octave":5},"notehead":{"shape":"slashed"},
            "markings":{"enclosure":{"symbol":"parentheses"}}}]},
        {"duration":{"base":"quarter"},"notes":[{"pitch":{"step":"D","octave":5},"notehead":{"shape":"diamond","glyph":"noteheadDiamondWhole"}}]},
        {"duration":{"base":"quarter"},"notes":[{"pitch":{"step":"E","octave":5},"markings":{"enclosure":{"symbol":"brackets"}}}]},
        {"duration":{"base":"quarter"},"rest":{"markings":{"enclosure":{"symbol":"parentheses"}}}}
    ]}])";

    auto expectImported = [](MasterScore* score) {
        std::vector<const ChordRest*> crs;
        for (const Segment* seg = score->firstMeasure()->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
            crs.push_back(toChordRest(seg->element(0)));
        }
        ASSERT_EQ(crs.size(), size_t(4));
        const Note* slashed = toChord(crs[0])->upNote();
        EXPECT_EQ(slashed->headGroup(), NoteHeadGroup::HEAD_SLASHED1);
        EXPECT_EQ(slashed->getProperty(Pid::HAS_PARENTHESES).value<ParenthesesMode>(), ParenthesesMode::BOTH);
        const Note* diamond = toChord(crs[1])->upNote();
        EXPECT_EQ(diamond->headGroup(), NoteHeadGroup::HEAD_DIAMOND);
        EXPECT_EQ(diamond->headType(), NoteHeadType::HEAD_WHOLE);
        EXPECT_EQ(diamond->getProperty(Pid::HAS_PARENTHESES).value<ParenthesesMode>(), ParenthesesMode::NONE);
        // MuseScore has no square brackets around notes, so they become parentheses.
        const Note* bracketed = toChord(crs[2])->upNote();
        EXPECT_EQ(bracketed->headGroup(), NoteHeadGroup::HEAD_NORMAL);
        EXPECT_EQ(bracketed->getProperty(Pid::HAS_PARENTHESES).value<ParenthesesMode>(), ParenthesesMode::BOTH);
        ASSERT_TRUE(crs[3]->isRest());
        EXPECT_EQ(crs[3]->parenthesesMode(), ParenthesesMode::BOTH);
    };

    std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx({ sequences }), u"<noteheads>/import.mnx"));
    ASSERT_TRUE(score);
    expectImported(score.get());

    fixupAndLayoutScore(score.get());
    const std::string json = exportMnxJson(score.get());
    auto doc = mnx::Document::create(json.data(), json.size());
    ASSERT_TRUE(mnx::validation::schemaValidate(doc));
    const auto content = doc.parts()[0].measures()[0].sequences()[0].content();
    ASSERT_EQ(content.size(), size_t(4));
    const auto slashed = content[0].get<mnx::sequence::Event>().notes()->at(0);
    ASSERT_TRUE(slashed.notehead());
    EXPECT_EQ(slashed.notehead()->shape(), mnx::NoteheadShape::Slashed);
    EXPECT_FALSE(slashed.notehead()->glyph());
    ASSERT_TRUE(slashed.markings() && slashed.markings()->enclosure());
    EXPECT_EQ(slashed.markings()->enclosure()->symbol(), mnx::BracketEnclosureSymbol::Parentheses);
    const auto diamond = content[1].get<mnx::sequence::Event>().notes()->at(0);
    ASSERT_TRUE(diamond.notehead());
    EXPECT_EQ(diamond.notehead()->shape(), mnx::NoteheadShape::Diamond);
    EXPECT_EQ(diamond.notehead()->glyph(), std::optional<std::string>("noteheadDiamondWhole"));
    // A normal head is the reader's default, so it is not written.
    EXPECT_FALSE(content[2].get<mnx::sequence::Event>().notes()->at(0).notehead());
    const auto rest = content[3].get<mnx::sequence::Event>().rest();
    ASSERT_TRUE(rest && rest->markings() && rest->markings()->enclosure());
    EXPECT_EQ(rest->markings()->enclosure()->symbol(), mnx::BracketEnclosureSymbol::Parentheses);

    std::unique_ptr<MasterScore> roundTrip(importMnxFromJson(json, u"<noteheads>/roundtrip.mnx"));
    ASSERT_TRUE(roundTrip);
    expectImported(roundTrip.get());
}

TEST_F(Mnx_UnitTests, emptyNoteheadsRoundTripAsHiddenNotes)
{
    // The second note has its accidental hidden explicitly. The third leaves it to the reader.
    const std::string sequences
        =
            R"([{"content":[
        {"duration":{"base":"quarter"},"notes":[{"pitch":{"step":"C","octave":5}}]},
        {"duration":{"base":"quarter"},"notes":[{"pitch":{"step":"G","octave":4,"alter":1},
            "accidentalDisplay":{"show":false,"force":true},"notehead":{"shape":"custom","glyph":"noteheadNull"}}]},
        {"duration":{"base":"quarter"},"notes":[{"pitch":{"step":"F","octave":4,"alter":1},
            "notehead":{"shape":"diamond","glyph":"noteheadNull"}}]},
        {"duration":{"base":"quarter"},"rest":{}}
    ]}])";

    auto expectImported = [](MasterScore* score) {
        std::vector<const Note*> notes;
        for (const Segment* seg = score->firstMeasure()->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
            if (seg->element(0) && seg->element(0)->isChord()) {
                notes.push_back(toChord(seg->element(0))->upNote());
            }
        }
        ASSERT_EQ(notes.size(), size_t(3));
        EXPECT_TRUE(notes[0]->visible());
        EXPECT_FALSE(notes[1]->visible());
        EXPECT_EQ(notes[1]->headGroup(), NoteHeadGroup::HEAD_NORMAL);
        EXPECT_FALSE(notes[2]->visible());
        EXPECT_EQ(notes[2]->headGroup(), NoteHeadGroup::HEAD_DIAMOND);
        for (const size_t i : { 1, 2 }) {
            ASSERT_TRUE(notes[i]->accidental());
            EXPECT_FALSE(notes[i]->accidental()->visible());
            ASSERT_TRUE(notes[i]->chord()->stem());
            EXPECT_TRUE(notes[i]->chord()->stem()->visible());
        }
    };

    std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx({ sequences }), u"<noteheads>/empty.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    expectImported(score.get());

    const std::string json = exportMnxJson(score.get());
    auto doc = mnx::Document::create(json.data(), json.size());
    ASSERT_TRUE(mnx::validation::schemaValidate(doc));
    const auto content = doc.parts()[0].measures()[0].sequences()[0].content();
    ASSERT_EQ(content.size(), size_t(4));
    EXPECT_FALSE(content[0].get<mnx::sequence::Event>().notes()->at(0).notehead());
    for (const size_t i : { 1, 2 }) {
        const auto note = content[i].get<mnx::sequence::Event>().notes()->at(0);
        ASSERT_TRUE(note.notehead());
        EXPECT_EQ(note.notehead()->glyph(), std::optional<std::string>("noteheadNull"));
        ASSERT_TRUE(note.accidentalDisplay());
        EXPECT_FALSE(note.accidentalDisplay()->show());
    }

    std::unique_ptr<MasterScore> roundTrip(importMnxFromJson(json, u"<noteheads>/emptyRoundTrip.mnx"));
    ASSERT_TRUE(roundTrip);
    fixupAndLayoutScore(roundTrip.get());
    expectImported(roundTrip.get());
}

TEST_F(Mnx_UnitTests, fullMeasureRestEnclosuresRoundTrip)
{
    // The second measure's brackets have no MuseScore equivalent, so they import as parentheses.
    auto expectImported = [](MasterScore* score) {
        size_t measures = 0;
        for (const Measure* m = score->firstMeasure(); m; m = m->nextMeasure(), ++measures) {
            const Segment* seg = m->first(SegmentType::ChordRest);
            ASSERT_TRUE(seg && seg->element(0) && seg->element(0)->isRest());
            const Rest* rest = toRest(seg->element(0));
            EXPECT_TRUE(rest->durationType().isMeasure());
            EXPECT_EQ(rest->parenthesesMode(), ParenthesesMode::BOTH);
        }
        EXPECT_EQ(measures, size_t(2));
    };

    std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx({
        R"([{"content":[],"fullMeasure":{"markings":{"enclosure":{"symbol":"parentheses"}}}}])",
        R"([{"content":[],"fullMeasure":{"markings":{"enclosure":{"symbol":"brackets"}}}}])",
    }), u"<fullMeasureEnclosures>/import.mnx"));
    ASSERT_TRUE(score);
    expectImported(score.get());

    fixupAndLayoutScore(score.get());
    const std::string json = exportMnxJson(score.get());
    auto doc = mnx::Document::create(json.data(), json.size());
    ASSERT_TRUE(mnx::validation::schemaValidate(doc));
    for (const auto measure : doc.parts()[0].measures()) {
        const auto fullMeasure = measure.sequences()[0].fullMeasure();
        ASSERT_TRUE(fullMeasure && fullMeasure->markings() && fullMeasure->markings()->enclosure());
        EXPECT_EQ(fullMeasure->markings()->enclosure()->symbol(), mnx::BracketEnclosureSymbol::Parentheses);
    }

    std::unique_ptr<MasterScore> roundTrip(importMnxFromJson(json, u"<fullMeasureEnclosures>/roundtrip.mnx"));
    ASSERT_TRUE(roundTrip);
    expectImported(roundTrip.get());
}

//---------------------------------------------------------
//   instrument change tests
//   MNX gives a part one instrument, so a MuseScore part that changes instruments is exported
//   as one MNX part per instrument, played by one performer, and the full-score layout staff
//   draws from all of them. Import combines such a performer's parts again.
//---------------------------------------------------------

namespace {
const InstrumentTemplate* requireTemplate(const char* templateId)
{
    const InstrumentTemplate* templ = searchTemplate(String::fromAscii(templateId));
    EXPECT_TRUE(templ) << "no instrument template " << templateId;
    return templ;
}

// Replaces the instrument a part starts with.
void setFirstInstrument(Part* part, const char* templateId)
{
    const InstrumentTemplate* templ = requireTemplate(templateId);
    if (!templ) {
        return;
    }
    const int key = part->instruments().empty() ? -1 : part->instruments().begin()->first;
    part->setInstrument(new Instrument(Instrument::fromTemplate(templ)), key);
}

// Adds an instrument change to a part at a tick where there is a ChordRest segment.
InstrumentChange* addInstrumentChange(Score* score, const Fraction& tick, const char* templateId, size_t partIdx = 0)
{
    const InstrumentTemplate* templ = requireTemplate(templateId);
    Measure* measure = score->tick2measure(tick);
    Segment* segment = measure ? measure->findSegment(SegmentType::ChordRest, tick) : nullptr;
    EXPECT_TRUE(segment) << "no ChordRest segment at tick " << tick.ticks();
    if (!templ || !segment) {
        return nullptr;
    }
    const Instrument instrument = Instrument::fromTemplate(templ);
    InstrumentChange* change = Factory::createInstrumentChange(segment, instrument);
    Part* part = score->parts().at(partIdx);
    change->setTrack(part->trackRange().startTrack);
    segment->add(change);
    part->setInstrument(new Instrument(instrument), tick);
    return change;
}

// Spells every note's written pitch for the instrument in effect at its tick, as editing the score
// would after the instruments above replace the ones the score was built with.
void respellWrittenPitches(Score* score)
{
    for (Segment* segment = score->firstSegment(SegmentType::ChordRest); segment;
         segment = segment->next1(SegmentType::ChordRest)) {
        for (EngravingItem* item : segment->elist()) {
            if (item && item->isChord()) {
                for (Note* note : toChord(item)->notes()) {
                    Interval toWritten = note->staff()->transpose(note->tick());
                    toWritten.flip();
                    note->setTpc2(Transpose::transposeTpc(note->tpc1(), toWritten, true));
                }
            }
        }
    }
}

// Exports a score, which exportMnxJson checks with schema and semantic validation.
mnx::Document exportValidMnx(Score* score)
{
    respellWrittenPitches(score);
    const std::string json = exportMnxJson(score); // validates what it exports
    EXPECT_FALSE(json.empty());
    return mnx::Document::create(json.data(), json.size());
}

// The time a sequence's content takes, as a fraction of a whole note.
mnx::FractionValue contentDuration(const mnx::sequence::SequenceContent& content)
{
    mnx::FractionValue total(0, 1);
    for (const auto item : content) {
        if (item.type() == mnx::sequence::Event::ContentTypeValue) {
            total += mnx::FractionValue(item.get<mnx::sequence::Event>().duration());
        } else if (item.type() == mnx::sequence::Space::ContentTypeValue) {
            total += mnx::FractionValue(item.get<mnx::sequence::Space>().duration());
        } else if (item.type() == mnx::sequence::Tuplet::ContentTypeValue) {
            total += mnx::FractionValue(item.get<mnx::sequence::Tuplet>().outer());
        } else if (item.type() == mnx::sequence::MultiNoteTremolo::ContentTypeValue) {
            total += mnx::FractionValue(item.get<mnx::sequence::MultiNoteTremolo>().outer());
        }
    }
    return total;
}

// The content types of a sequence, e.g. { "event", "space" }.
std::vector<std::string> contentTypes(const mnx::sequence::SequenceContent& content)
{
    std::vector<std::string> result;
    for (const auto item : content) {
        result.emplace_back(item.type());
    }
    return result;
}

// Checks that every sequence of every part measure accounts for the whole 4/4 measure.
void expectSequencesFillMeasures(const mnx::Document& doc)
{
    for (const auto part : doc.parts()) {
        for (const auto measure : part.measures()) {
            for (const auto sequence : measure.sequences()) {
                if (sequence.fullMeasure()) {
                    continue;
                }
                EXPECT_EQ(contentDuration(sequence.content()), mnx::FractionValue(1, 1))
                    << "part " << part.id_or("?") << " measure " << measure.calcArrayIndex() + 1;
            }
        }
    }
}

std::string quarterEvents(const char* step, int octave, int count)
{
    std::string result;
    for (int i = 0; i < count; ++i) {
        result += std::string(i > 0 ? ", " : "") + R"({ "duration": { "base": "quarter" }, "notes": [ { "pitch": { "octave": )"
                  + std::to_string(octave) + R"(, "step": ")" + step + R"(" } } ] })";
    }
    return result;
}

// The sequences array of a 4/4 measure of four quarter notes.
std::string quarterSequences()
{
    return sequencesArray({ R"({ "content": [ )" + quarterEvents("C", 5, 4) + " ] }" });
}

std::unique_ptr<MasterScore> quarterNoteScore(int measures, const String& path)
{
    std::vector<std::string> sequences(static_cast<size_t>(measures), quarterSequences());
    std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx(sequences), path));
    if (score) {
        fixupAndLayoutScore(score.get());
    }
    return score;
}

Fraction tickAt(const Score* score, size_t measureIndex, const Fraction& rTick)
{
    return nthMeasure(score, measureIndex)->tick() + rTick;
}

// Where a performer takes up a part: (index of the MNX part, measure index, position in the measure).
using PerformerChange = std::tuple<size_t, size_t, mnx::FractionValue>;

// Checks that a document has one performer, who plays all its parts and changes instruments as given.
void expectPerformer(const mnx::Document& doc, const std::vector<PerformerChange>& expected)
{
    ASSERT_TRUE(doc.performers());
    ASSERT_EQ(doc.performers()->size(), size_t(1));
    const auto performer = doc.performers().value()[0];
    ASSERT_EQ(performer.parts().size(), doc.parts().size());
    for (size_t i = 0; i < doc.parts().size(); ++i) {
        EXPECT_EQ(performer.parts().toStdVector()[i], doc.parts()[i].id_or("?"));
    }
    if (expected.empty()) {
        EXPECT_FALSE(performer.instrumentChanges());
        return;
    }
    ASSERT_TRUE(performer.instrumentChanges());
    ASSERT_EQ(performer.instrumentChanges()->size(), expected.size());
    for (size_t i = 0; i < expected.size(); ++i) {
        SCOPED_TRACE("instrument change " + std::to_string(i + 1));
        const auto change = performer.instrumentChanges().value()[i];
        const auto& [partIdx, measureIdx, position] = expected[i];
        EXPECT_EQ(change.part(), doc.parts()[partIdx].id_or("?"));
        EXPECT_EQ(change.location().measure(), doc.global().measures()[measureIdx].id_or("?"));
        EXPECT_EQ(change.location().position().fraction(), position);
    }
}

std::string noteEvent(const char* base, const char* step, int octave)
{
    return R"({ "duration": { "base": ")" + std::string(base) + R"(" }, "notes": [ { "pitch": { "octave": )"
           + std::to_string(octave) + R"(, "step": ")" + step + R"(" } } ] })";
}

// A note event whose note has the given id and, if target is not empty, is tied to the note with that id.
std::string tiedNoteEvent(const char* base, const char* step, int octave, const std::string& id, const std::string& target = {})
{
    const std::string ties = target.empty() ? "" : R"(, "ties": [ { "target": ")" + target + R"(" } ])";
    return R"({ "duration": { "base": ")" + std::string(base) + R"(" }, "notes": [ { "id": ")" + id
           + R"(", "pitch": { "octave": )" + std::to_string(octave) + R"(, "step": ")" + step + R"(" })" + ties + " } ] }";
}

std::string restEvent(const char* base)
{
    return R"({ "duration": { "base": ")" + std::string(base) + R"(" }, "rest": {} })";
}

std::string sequence(const std::string& content)
{
    return R"({ "content": [ )" + content + " ] }";
}

// A two-staff part in 4/4, joined by a brace. Each string holds the sequences of one measure.
std::string grandStaffMnx(const std::vector<std::string>& sequencesPerMeasure)
{
    std::string globalMeasures;
    std::string partMeasures;
    for (size_t i = 0; i < sequencesPerMeasure.size(); ++i) {
        globalMeasures += i == 0 ? R"({ "key": { "fifths": 0 }, "time": { "count": 4, "unit": 4 } })" : ", {}";
        if (i == 0) {
            partMeasures += R"({ "clefs": [ { "clef": { "sign": "G", "staffPosition": -2 } }, )";
            partMeasures += R"({ "clef": { "sign": "F", "staffPosition": 2 }, "staff": 2 } ], )";
        } else {
            partMeasures += ", { ";
        }
        partMeasures += R"("sequences": [ )" + sequencesPerMeasure[i] + " ] }";
    }
    return R"({
  "mnx": { "version": )" + std::to_string(mnx::MNX_VERSION) + R"( },
  "global": { "measures": [ )" + globalMeasures + R"( ] },
  "parts": [ { "id": "P1", "staves": 2, "measures": [ )" + partMeasures
           +
           R"( ] } ],
  "layouts": [ { "id": "full-score", "content": [ { "type": "group", "symbol": "brace", "barlineStyle": "instrument", "content": [
    { "type": "staff", "sources": [ { "part": "P1", "staff": 1 } ] },
    { "type": "staff", "sources": [ { "part": "P1", "staff": 2 } ] } ] } ] } ]
})";
}

std::string grandStaffWholeNotes()
{
    return sequence(noteEvent("whole", "C", 5)) + R"(, { "staff": 2, "content": [ )" + noteEvent("whole", "C", 3) + " ] }";
}

std::unique_ptr<MasterScore> scoreFromMnx(const std::string& json, const String& path)
{
    std::unique_ptr<MasterScore> score(importMnxFromJson(json, path));
    if (score) {
        fixupAndLayoutScore(score.get());
    }
    return score;
}
} // namespace

TEST_F(Mnx_UnitTests, instrumentIdentityFollowsTemplateAndTransposition)
{
    std::unique_ptr<MasterScore> score = quarterNoteScore(1, u"<instruments>/identity.mnx");
    ASSERT_TRUE(score);
    const Part* part = score->parts().front();

    auto key = [&](const char* templateId) {
        const InstrumentTemplate* templ = requireTemplate(templateId);
        const Instrument instrument = templ ? Instrument::fromTemplate(templ) : Instrument();
        return MnxExporter::mnxInstrumentKey(part, &instrument, Fraction(0, 1));
    };
    struct Pair {
        const char* a;
        const char* b;
        bool same;
    };
    const std::vector<Pair> pairs = {
        { "horn", "horn", true },
        { "horn", "vienna-horn", true }, // one family and one transposition
        { "bb-trumpet", "bb-trumpet", true },
        // MNX cannot change a part's transposition yet, so these split for now.
        { "horn", "eb-horn", false },
        { "horn", "bb-horn-basso", false },
        { "bb-trumpet", "c-trumpet", false },
        { "bb-piccolo-trumpet", "a-piccolo-trumpet", false },
        { "bb-clarinet", "a-clarinet", false },
        { "bb-clarinet", "eb-clarinet", false },
        { "bb-trumpet", "bb-piccolo-trumpet", false },
        { "horn", "eb-alto-horn", false },
        { "horn", "baritone-horn", false },
        { "flute", "oboe", false },
        { "flute", "piccolo", false },
        { "piano", "drumset", false },
    };
    for (const Pair& pair : pairs) {
        SCOPED_TRACE(std::string(pair.a) + " / " + pair.b);
        EXPECT_EQ(key(pair.a) == key(pair.b), pair.same);
    }

    // Once MNX can change a part's transposition, only the transposition needs to be left out for the
    // horns and trumpets to stay in one part.
    EXPECT_EQ(key("horn").identity, key("eb-horn").identity);
    EXPECT_EQ(key("horn").identity, key("bb-horn-basso").identity);
    EXPECT_EQ(key("bb-trumpet").identity, key("c-trumpet").identity);
    EXPECT_NE(key("horn").identity, key("eb-alto-horn").identity);

    // Imported instruments all have the same template, so the track name tells them apart.
    Instrument importedFlute = Instrument::fromTemplate(requireTemplate("piano"));
    Instrument importedOboe = importedFlute;
    importedFlute.setTrackName(u"Flute");
    importedOboe.setTrackName(u"Oboe");
    EXPECT_FALSE(MnxExporter::mnxInstrumentKey(part, &importedFlute, Fraction(0, 1))
                 == MnxExporter::mnxInstrumentKey(part, &importedOboe, Fraction(0, 1)));

    // The hand-written families name only templates that exist.
    for (const auto& [templateId, family] : MnxExporter::mnxTranspositionFamilies()) {
        EXPECT_TRUE(searchTemplate(String::fromStdString(std::string(templateId)))) << templateId << " (" << family << ")";
    }
}

TEST_F(Mnx_UnitTests, instrumentWithoutChangeIsOnePart)
{
    std::unique_ptr<MasterScore> score = quarterNoteScore(2, u"<instruments>/none.mnx");
    ASSERT_TRUE(score);
    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(1));
    EXPECT_EQ(doc.parts()[0].id_or(""), score->parts().front()->eid().toStdString());
    ASSERT_TRUE(doc.layouts());
    const auto staff = mnx::util::flattenLayoutStaves(doc.layouts().value()[0]);
    ASSERT_TRUE(staff);
    ASSERT_EQ(staff->size(), size_t(1));
    EXPECT_EQ(staff->at(0).sources().size(), size_t(1));
    EXPECT_FALSE(doc.performers());
}

TEST_F(Mnx_UnitTests, instrumentTranspositionChangeSplitsParts)
{
    std::unique_ptr<MasterScore> score = quarterNoteScore(4, u"<instruments>/horn.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "horn");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(0, 1)), "eb-horn"));
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 2, Fraction(0, 1)), "bb-horn-basso"));
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 3, Fraction(0, 1)), "horn"));

    mnx::Document doc = exportValidMnx(score.get());
    // MNX cannot change a part's transposition yet, so each transposition has its own part.
    const std::vector<const char*> templates { "horn", "eb-horn", "bb-horn-basso" };
    ASSERT_EQ(doc.parts().size(), templates.size());
    for (size_t i = 0; i < templates.size(); ++i) {
        SCOPED_TRACE(templates[i]);
        const auto transposition = doc.parts()[i].transposition();
        ASSERT_TRUE(transposition);
        const Interval expected = Instrument::fromTemplate(requireTemplate(templates[i])).transpose();
        EXPECT_EQ(transposition->interval().staffDistance(), -expected.diatonic);
        EXPECT_EQ(transposition->interval().halfSteps(), -expected.chromatic);
    }
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 1, 0 }, { 2, 2, 0 }, { 0, 3, 0 } });
    expectSequencesFillMeasures(doc);
}

TEST_F(Mnx_UnitTests, instrumentChangeAtBarlineSplitsParts)
{
    std::unique_ptr<MasterScore> score = quarterNoteScore(4, u"<instruments>/barline.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    InstrumentChange* change = addInstrumentChange(score.get(), tickAt(score.get(), 2, Fraction(0, 1)), "piccolo");
    ASSERT_TRUE(change);

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    const auto flute = doc.parts()[0];
    const auto piccolo = doc.parts()[1];
    EXPECT_EQ(flute.id_or(""), score->parts().front()->eid().toStdString());
    EXPECT_EQ(piccolo.id_or(""), change->eid().toStdString());
    EXPECT_EQ(flute.name_or(""), "Flute");
    EXPECT_EQ(piccolo.name_or(""), "Piccolo");

    // Each part holds the music only where its instrument plays.
    for (size_t m = 0; m < 4; ++m) {
        EXPECT_EQ(flute.measures()[m].sequences().empty(), m >= 2) << "flute measure " << m + 1;
        EXPECT_EQ(piccolo.measures()[m].sequences().empty(), m < 2) << "piccolo measure " << m + 1;
    }
    // Every part starts with a clef, including one whose instrument plays only later.
    EXPECT_TRUE(piccolo.measures()[0].clefs());

    ASSERT_TRUE(doc.layouts());
    const auto staves = mnx::util::flattenLayoutStaves(doc.layouts().value()[0]);
    ASSERT_TRUE(staves);
    ASSERT_EQ(staves->size(), size_t(1));
    const auto sources = staves->at(0).sources();
    ASSERT_EQ(sources.size(), size_t(2));
    EXPECT_EQ(sources[0].part(), flute.id_or(""));
    EXPECT_EQ(sources[1].part(), piccolo.id_or(""));
    expectSequencesFillMeasures(doc);

    // The last flute note ends exactly where the first piccolo note starts.
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 2, 0 } });
    EXPECT_TRUE(doc.findFullScoreLayout());
    EXPECT_EQ(doc.calcPerformerParts().size(), size_t(1));
}

TEST_F(Mnx_UnitTests, instrumentChangeMidMeasureWritesSpacesAndSplitsBeams)
{
    // Measure 2 holds eight beamed eighths; the instrument changes on beat 3.
    std::string eighths;
    std::string beamEvents;
    for (int i = 0; i < 8; ++i) {
        const std::string id = "e" + std::to_string(i + 1);
        eighths += std::string(i > 0 ? ", " : "") + R"({ "id": ")" + id
                   + R"(", "duration": { "base": "eighth" }, "notes": [ { "pitch": { "octave": 5, "step": "D" } } ] })";
        beamEvents += std::string(i > 0 ? ", " : "") + "\"" + id + "\"";
    }
    const std::string quarters = quarterSequences();
    std::unique_ptr<MasterScore> score(importMnxFromJson(
                                           singleStaffMnx({ quarters, sequencesArray({ R"({ "content": [ )" + eighths + " ] }" }),
                                                            quarters },
                                                          { "", R"(, "beams": [ { "events": [ )" + beamEvents + " ] } ]", "" }),
                                           u"<instruments>/midMeasure.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(1, 2)), "piccolo"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    const auto fluteM2 = doc.parts()[0].measures()[1];
    const auto piccoloM2 = doc.parts()[1].measures()[1];
    ASSERT_EQ(fluteM2.sequences().size(), size_t(1));
    ASSERT_EQ(piccoloM2.sequences().size(), size_t(1));

    const std::vector<std::string> fluteTypes = contentTypes(fluteM2.sequences()[0].content());
    const std::vector<std::string> piccoloTypes = contentTypes(piccoloM2.sequences()[0].content());
    ASSERT_EQ(fluteTypes.size(), size_t(5));
    EXPECT_EQ(fluteTypes.back(), "space");
    ASSERT_EQ(piccoloTypes.size(), size_t(5));
    EXPECT_EQ(piccoloTypes.front(), "space");
    EXPECT_EQ(mnx::FractionValue(fluteM2.sequences()[0].content()[4].get<mnx::sequence::Space>().duration()), mnx::FractionValue(1, 2));
    EXPECT_EQ(mnx::FractionValue(piccoloM2.sequences()[0].content()[0].get<mnx::sequence::Space>().duration()),
              mnx::FractionValue(1, 2));

    // The beam is split: each part beams the four eighths it holds.
    for (const auto& measure : { fluteM2, piccoloM2 }) {
        ASSERT_TRUE(measure.beams());
        ASSERT_EQ(measure.beams()->size(), size_t(1));
        EXPECT_EQ(measure.beams().value()[0].events().size(), size_t(4));
    }
    expectSequencesFillMeasures(doc);
    // The eighths on either side of the change touch but do not overlap.
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 1, mnx::FractionValue(1, 2) } });
}

TEST_F(Mnx_UnitTests, instrumentChangeAndBackWithinBeamSplitsItAtEachChange)
{
    // Eight beamed eighths. The flute changes to piccolo on beat 2 and back on beat 4.
    std::string eighths;
    std::string beamEvents;
    for (int i = 0; i < 8; ++i) {
        const std::string id = "e" + std::to_string(i + 1);
        eighths += std::string(i > 0 ? ", " : "") + R"({ "id": ")" + id
                   + R"(", "duration": { "base": "eighth" }, "notes": [ { "pitch": { "octave": 5, "step": "D" } } ] })";
        beamEvents += std::string(i > 0 ? ", " : "") + "\"" + id + "\"";
    }
    std::unique_ptr<MasterScore> score(importMnxFromJson(
                                           singleStaffMnx({ sequencesArray({ R"({ "content": [ )" + eighths + " ] }" }) },
                                                          { R"(, "beams": [ { "events": [ )" + beamEvents + " ] } ]" }),
                                           u"<instruments>/beamAba.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 0, Fraction(1, 4)), "piccolo"));
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 0, Fraction(3, 4)), "flute"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    // The flute beams the eighths on either side of the piccolo's, separately.
    const auto fluteBeams = doc.parts()[0].measures()[0].beams();
    ASSERT_TRUE(fluteBeams);
    ASSERT_EQ(fluteBeams->size(), size_t(2));
    EXPECT_EQ(fluteBeams.value()[0].events().size(), size_t(2));
    EXPECT_EQ(fluteBeams.value()[1].events().size(), size_t(2));
    const auto piccoloBeams = doc.parts()[1].measures()[0].beams();
    ASSERT_TRUE(piccoloBeams);
    ASSERT_EQ(piccoloBeams->size(), size_t(1));
    EXPECT_EQ(piccoloBeams.value()[0].events().size(), size_t(4));
}

TEST_F(Mnx_UnitTests, instrumentChangeAndBackWithinMeasureReusesPart)
{
    std::unique_ptr<MasterScore> score = quarterNoteScore(3, u"<instruments>/aba.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(1, 4)), "piccolo"));
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(3, 4)), "flute"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2)); // the flute comes back to its own part
    const auto fluteM2 = doc.parts()[0].measures()[1];
    const auto piccoloM2 = doc.parts()[1].measures()[1];
    ASSERT_EQ(fluteM2.sequences().size(), size_t(1));
    ASSERT_EQ(piccoloM2.sequences().size(), size_t(1));
    EXPECT_EQ(contentTypes(fluteM2.sequences()[0].content()), (std::vector<std::string> { "event", "space", "event" }));
    EXPECT_EQ(contentTypes(piccoloM2.sequences()[0].content()), (std::vector<std::string> { "space", "event", "event", "space" }));
    // The flute is back on the clef it had, so it states none.
    EXPECT_FALSE(fluteM2.clefs());
    EXPECT_FALSE(doc.parts()[0].measures()[2].clefs());
    // Measure 3 is the flute's again.
    EXPECT_FALSE(doc.parts()[0].measures()[2].sequences().empty());
    EXPECT_TRUE(doc.parts()[1].measures()[2].sequences().empty());
    expectSequencesFillMeasures(doc);
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 1, mnx::FractionValue(1, 4) }, { 0, 1, mnx::FractionValue(3, 4) } });
}

TEST_F(Mnx_UnitTests, instrumentChangeBackIgnoresEditedName)
{
    std::unique_ptr<MasterScore> score = quarterNoteScore(3, u"<instruments>/flute2.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    score->parts().front()->setLongName(u"Flute 2");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(0, 1)), "piccolo"));
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 2, Fraction(0, 1)), "flute"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    EXPECT_EQ(doc.parts()[0].name_or(""), "Flute 2");
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 1, 0 }, { 0, 2, 0 } });
}

TEST_F(Mnx_UnitTests, instrumentChangeWaitsForHeldNote)
{
    // Voice 1 holds a half note to beat 4. Voice 2 rests from beat 3, where the instrument changes, and
    // goes on at beat 4 with either a rest or a note, which starts exactly where the held note ends.
    const std::string voice1 = sequence(quarterEvents("A", 5, 1) + ", " + noteEvent("half", "B", 5) + ", " + restEvent("quarter"));
    for (const bool noteFollows : { false, true }) {
        SCOPED_TRACE(noteFollows ? "note follows" : "rest follows");
        const std::string voice2 = sequence(quarterEvents("C", 4, 2) + ", " + restEvent("quarter") + ", "
                                            + (noteFollows ? noteEvent("quarter", "C", 4) : restEvent("quarter")));
        std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ sequencesArray({ voice1, voice2 }), quarterSequences() }),
                                                          u"<instruments>/held.mnx");
        ASSERT_TRUE(score);
        setFirstInstrument(score->parts().front(), "flute");
        ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 0, Fraction(1, 2)), "piccolo"));

        mnx::Document doc = exportValidMnx(score.get());
        ASSERT_EQ(doc.parts().size(), size_t(2));
        expectPerformer(doc, { { 0, 0, 0 }, { 1, 0, mnx::FractionValue(3, 4) } });
        EXPECT_TRUE(doc.findFullScoreLayout());
        EXPECT_EQ(doc.calcPerformerParts().size(), size_t(1));
        expectSequencesFillMeasures(doc);
    }
}

TEST_F(Mnx_UnitTests, instrumentChangeWaitsForMeasureRepeat)
{
    const std::string quarters = quarterSequences();
    std::unique_ptr<MasterScore> score = scoreFromMnx(
        singleStaffMnx({ quarters, quarters, "[]", "[]", quarters }, { "", "", R"(, "measureRepeat": { "number": 2 })", "", "" }),
        u"<instruments>/repeat.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 3, Fraction(0, 1)), "piccolo"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    EXPECT_TRUE(doc.parts()[0].measures()[2].measureRepeat());
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 4, 0 } });
}

TEST_F(Mnx_UnitTests, instrumentChangeWaitsForMeasureRepeatItStarts)
{
    // A one-bar repeat in measure 3, where the change is.
    const std::string quarters = quarterSequences();
    std::unique_ptr<MasterScore> score = scoreFromMnx(
        singleStaffMnx({ quarters, quarters, "[]", quarters, quarters }, { "", "", R"(, "measureRepeat": { "number": 1 })", "", "" }),
        u"<instruments>/repeatStart.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 2, Fraction(0, 1)), "piccolo"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    EXPECT_TRUE(doc.parts()[0].measures()[2].measureRepeat());
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 3, 0 } });
}

TEST_F(Mnx_UnitTests, instrumentChangeWaitsForMeasureRepeatOfMeasuresItSplits)
{
    // A two-bar repeat in measures 3 and 4 repeats measures 1 and 2. The change is in measure 2.
    const std::string quarters = quarterSequences();
    std::unique_ptr<MasterScore> score = scoreFromMnx(
        singleStaffMnx({ quarters, quarters, "[]", "[]", quarters }, { "", "", R"(, "measureRepeat": { "number": 2 })", "", "" }),
        u"<instruments>/repeatSource.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(0, 1)), "piccolo"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    EXPECT_TRUE(doc.parts()[0].measures()[2].measureRepeat());
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 4, 0 } });
}

TEST_F(Mnx_UnitTests, partAfterSkippedTabInstrumentOpensWithItsOwnClef)
{
    // The part starts on a tab staff, which is not exported, and changes to an oboe on a standard staff.
    std::unique_ptr<MasterScore> score = quarterNoteScore(2, u"<instruments>/tabFirst.mnx");
    ASSERT_TRUE(score);
    Staff* staff = score->staff(0);
    const Fraction change = tickAt(score.get(), 1, Fraction(0, 1));
    staff->setStaffType(Fraction(0, 1), *StaffType::preset(StaffTypes::TAB_DEFAULT));
    staff->setStaffType(change, *StaffType::preset(StaffTypes::STANDARD));
    // The tab staff opens with a tab clef.
    bool hasOpeningClef = false;
    for (const SegmentType type : { SegmentType::HeaderClef, SegmentType::Clef }) {
        if (Segment* segment = score->firstMeasure()->findSegmentR(type, Fraction(0, 1)); segment && segment->element(0)) {
            Clef* clef = toClef(segment->element(0));
            clef->setConcertClef(ClefType::TAB);
            clef->setTransposingClef(ClefType::TAB);
            staff->setClef(clef);
            hasOpeningClef = true;
        }
    }
    ASSERT_TRUE(hasOpeningClef);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), change, "oboe"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(1));
    const auto clefs = doc.parts()[0].measures()[0].clefs();
    ASSERT_TRUE(clefs);
    ASSERT_EQ(clefs->size(), size_t(1));
    EXPECT_EQ(clefs.value()[0].clef().sign(), mnx::ClefSign::GClef);
}

TEST_F(Mnx_UnitTests, notesOfPitchedPartAreNotKitNotesAfterChangeToDrumset)
{
    // The upper voice's triplet, on snare-drum pitches, starts before the change to a drumset on beat 2 and
    // ends after it. The lower voice's quarter on beat 2 overlaps it, so the change cannot wait for it.
    std::vector<std::string> triplet;
    for (int i = 0; i < 3; ++i) {
        triplet.push_back(noteEvent("quarter", "D", 2));
    }
    const std::string upper = sequence(tupletItem("quarter", 2, R"({ "base": "quarter" })", 3, triplet) + ", "
                                       + noteEvent("half", "D", 2));
    const std::string lower = sequence(quarterEvents("D", 2, 4));
    std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ sequencesArray({ upper,
                                                                                        lower }) }), u"<instruments>/tupletToDrums.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 0, Fraction(1, 4)), "drumset"));
    // The staff shows a percussion clef from the change on, as it does when the change is made in MuseScore.
    Segment* clefSegment = score->firstMeasure()->getSegmentR(SegmentType::Clef, Fraction(1, 4));
    Clef* percClef = Factory::createClef(clefSegment);
    percClef->setTrack(0);
    percClef->setConcertClef(ClefType::PERC);
    percClef->setTransposingClef(ClefType::PERC);
    clefSegment->add(percClef);
    ASSERT_EQ(score->staff(0)->clef(tickAt(score.get(), 0, Fraction(1, 3))), ClefType::PERC);

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    ASSERT_FALSE(doc.parts()[0].kit());
    size_t notes = 0;
    for (const auto sequence : doc.parts()[0].measures()[0].sequences()) {
        mnx::util::iterateSequenceEvents(sequence, [&](const mnx::sequence::Event& event, const mnx::FractionValue&,
                                                       const mnx::FractionValue&) {
            EXPECT_FALSE(event.kitNotes()) << event.pointer().to_string();
            notes += event.notes() ? event.notes()->size() : 0;
            return true;
        });
    }
    EXPECT_EQ(notes, size_t(4)); // the triplet and the lower voice's first quarter
}

TEST_F(Mnx_UnitTests, instrumentChangeWaitsForTupletOfRests)
{
    // A triplet of eighth rests fills beat 1. The change is on its second rest.
    const std::string rests = tupletItem("quarter", 1, R"({ "base": "eighth" })", 3,
                                         { restEvent("eighth"), restEvent("eighth"), restEvent("eighth") });
    const std::string m1 = sequencesArray({ sequence(rests + ", " + quarterEvents("C", 5, 3)) });
    std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ m1, quarterSequences() }), u"<instruments>/restTuplet.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 0, Fraction(1, 12)), "piccolo"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 0, mnx::FractionValue(1, 4) } });
}

// The events of each sequence in an MNX part's measure, in order: "rest" or "note" and where it starts,
// as in "note@3/4".
std::vector<std::vector<std::string> > measureEvents(const mnx::Document& doc, size_t partIdx, size_t measureIdx)
{
    std::vector<std::vector<std::string> > result;
    for (const auto sequence : doc.parts()[partIdx].measures()[measureIdx].sequences()) {
        std::vector<std::string>& events = result.emplace_back();
        mnx::util::iterateSequenceEvents(sequence, [&](const mnx::sequence::Event& event, const mnx::FractionValue& start,
                                                       const mnx::FractionValue&) {
            const mnx::FractionValue position = start.reduced();
            events.push_back(std::string(event.rest() ? "rest" : "note") + "@" + std::to_string(position.numerator()) + "/"
                             + std::to_string(position.denominator()));
            return true;
        });
    }
    return result;
}

TEST_F(Mnx_UnitTests, instrumentChangeWaitsForOverlappingTupletsOfRests)
{
    // The upper voice's triplet of quarter rests fills the first half; the lower voice's fills beats 2-3.
    // The change is on the upper triplet's first rest, so it moves past both, to beat 4.
    const std::vector<std::string> rests = { restEvent("quarter"), restEvent("quarter"), restEvent("quarter") };
    const std::string upper = sequence(tupletItem("quarter", 2, R"({ "base": "quarter" })", 3, rests) + ", "
                                       + restEvent("half"));
    const std::string lower = sequence(restEvent("quarter") + ", "
                                       + tupletItem("quarter", 2, R"({ "base": "quarter" })", 3, rests) + ", "
                                       + quarterEvents("C", 4, 1));
    std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ sequencesArray({ upper, lower }), quarterSequences() }),
                                                      u"<instruments>/overlappingRestTuplets.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 0, Fraction(1, 6)), "piccolo"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 0, mnx::FractionValue(3, 4) } });
    expectSequencesFillMeasures(doc);
    using Events = std::vector<std::vector<std::string> >;
    // The flute holds both voices' rests; the piccolo holds the lower voice's C4.
    EXPECT_EQ(measureEvents(doc, 0, 0), (Events { { "rest@0/1", "rest@1/6", "rest@1/3", "rest@1/2" },
                                             { "rest@0/1", "rest@1/4", "rest@5/12", "rest@7/12" } }));
    EXPECT_EQ(measureEvents(doc, 1, 0), (Events { { "note@3/4" } }));
}

TEST_F(Mnx_UnitTests, instrumentChangeStopsBeforeTupletOfRestsThatChordStartsWithin)
{
    // As above, but the upper voice has a quarter note on beat 3, inside the lower triplet. The change
    // moves past the upper triplet only.
    const std::vector<std::string> rests = { restEvent("quarter"), restEvent("quarter"), restEvent("quarter") };
    const std::string upper = sequence(tupletItem("quarter", 2, R"({ "base": "quarter" })", 3, rests) + ", "
                                       + quarterEvents("C", 5, 1) + ", " + restEvent("quarter"));
    const std::string lower = sequence(restEvent("quarter") + ", "
                                       + tupletItem("quarter", 2, R"({ "base": "quarter" })", 3, rests) + ", "
                                       + quarterEvents("C", 4, 1));
    std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ sequencesArray({ upper, lower }), quarterSequences() }),
                                                      u"<instruments>/chordInRestTuplet.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 0, Fraction(1, 6)), "piccolo"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 0, mnx::FractionValue(1, 2) } });
    expectSequencesFillMeasures(doc);
    using Events = std::vector<std::vector<std::string> >;
    // The flute holds the upper triplet and the lower voice's rests, the lower triplet included, because
    // it starts before the change. The piccolo holds the upper voice's C5 and rest, and the lower C4.
    EXPECT_EQ(measureEvents(doc, 0, 0), (Events { { "rest@0/1", "rest@1/6", "rest@1/3" },
                                             { "rest@0/1", "rest@1/4", "rest@5/12", "rest@7/12" } }));
    EXPECT_EQ(measureEvents(doc, 1, 0), (Events { { "note@1/2", "rest@3/4" }, { "note@3/4" } }));
}

// Whether the first note of an event in the first sequence of an MNX part's measure has a tie to another note.
bool eventIsTied(const mnx::Document& doc, size_t partIdx, size_t measureIdx, size_t eventIdx)
{
    const auto event = doc.parts()[partIdx].measures()[measureIdx].sequences()[0].content()[eventIdx].get<mnx::sequence::Event>();
    const auto notes = event.notes();
    return notes && !notes.value().empty() && notes.value()[0].ties() && notes.value()[0].ties().value()[0].target();
}

TEST_F(Mnx_UnitTests, instrumentChangeOnBarlineWaitsForTiedNote)
{
    // The last quarter of measure 1 is tied to the first of measure 2, where the change to piccolo is.
    const std::string m1 = sequencesArray({ sequence(quarterEvents("C", 5, 3) + ", " + tiedNoteEvent("quarter", "C", 5, "a", "b")) });
    const std::string m2 = sequencesArray({ sequence(tiedNoteEvent("quarter", "C", 5, "b") + ", " + quarterEvents("C", 5, 3)) });
    std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ m1, m2 }), u"<instruments>/tieOverBarlineChange.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(0, 1)), "piccolo"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 1, mnx::FractionValue(1, 4) } });
    EXPECT_TRUE(eventIsTied(doc, 0, 0, 3));
}

TEST_F(Mnx_UnitTests, instrumentChangeWaitsForTieChainAcrossBarline)
{
    // A half note tied to a whole note, tied to a quarter in measure 3. The change to piccolo is in the
    // middle of the whole note, so it waits for the end of the chain.
    const std::string m1 = sequencesArray({ sequence(noteEvent("half", "C", 5) + ", " + tiedNoteEvent("half", "C", 5, "a", "b")) });
    // The lower voice's rests give the change a place to go.
    const std::string m2 = sequencesArray({ sequence(tiedNoteEvent("whole", "C", 5, "b", "c")),
                                            sequence(restEvent("half") + ", " + restEvent("half")) });
    const std::string m3 = sequencesArray({ sequence(tiedNoteEvent("quarter", "C", 5, "c") + ", " + quarterEvents("C", 5, 3)) });
    std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ m1, m2, m3 }), u"<instruments>/tieChainChange.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(1, 2)), "piccolo"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 2, mnx::FractionValue(1, 4) } });
    EXPECT_TRUE(eventIsTied(doc, 0, 0, 1));
    EXPECT_TRUE(eventIsTied(doc, 0, 1, 0));
}

TEST_F(Mnx_UnitTests, tiedNoteThatOtherVoiceStartsUnderOverlapsInstruments)
{
    // The lower voice starts a new note on the barline, where the change is, under the tied note. The
    // tied note stays with the flute, so the instruments overlap.
    const std::string m1 = sequencesArray({ sequence(quarterEvents("C", 5, 3) + ", " + tiedNoteEvent("quarter", "C", 5, "a", "b")) });
    const std::string m2 = sequencesArray({ sequence(tiedNoteEvent("quarter", "C", 5, "b") + ", " + quarterEvents("C", 5, 3)),
                                            sequence(quarterEvents("C", 4, 4)) });
    std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ m1, m2 }), u"<instruments>/tieOverlapChange.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(0, 1)), "piccolo"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    expectPerformer(doc, {});
    EXPECT_TRUE(eventIsTied(doc, 0, 0, 3));
    size_t fluteNotes = 0;
    size_t piccoloNotes = 0;
    for (const auto [notes, partIdx] : { std::pair { &fluteNotes, size_t(0) }, std::pair { &piccoloNotes, size_t(1) } }) {
        for (const auto sequence : doc.parts()[partIdx].measures()[1].sequences()) {
            mnx::util::iterateSequenceEvents(sequence, [&](const mnx::sequence::Event& event, const mnx::FractionValue&,
                                                           const mnx::FractionValue&) {
                *notes += event.notes() ? event.notes()->size() : 0;
                return true;
            });
        }
    }
    EXPECT_EQ(fluteNotes, size_t(1)); // the tied note
    EXPECT_EQ(piccoloNotes, size_t(7)); // the rest of the upper voice and the lower voice
}

TEST_F(Mnx_UnitTests, noteTiedIntoChangeToDrumsetKeepsItsPitch)
{
    // A note tied over the barline into a change to a drumset, where the staff shows a percussion clef.
    const std::string m1 = sequencesArray({ sequence(quarterEvents("D", 4, 3) + ", " + tiedNoteEvent("quarter", "D", 4, "a", "b")) });
    const std::string m2 = sequencesArray({ sequence(tiedNoteEvent("quarter", "D", 4, "b") + ", " + quarterEvents("D", 2, 3)) });
    std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ m1, m2 }), u"<instruments>/tieToDrums.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(0, 1)), "drumset"));
    Segment* clefSegment = score->firstMeasure()->nextMeasure()->getSegmentR(SegmentType::Clef, Fraction(0, 1));
    Clef* percClef = Factory::createClef(clefSegment);
    percClef->setTrack(0);
    percClef->setConcertClef(ClefType::PERC);
    percClef->setTransposingClef(ClefType::PERC);
    clefSegment->add(percClef);
    ASSERT_EQ(score->staff(0)->clef(tickAt(score.get(), 1, Fraction(0, 1))), ClefType::PERC);

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 1, mnx::FractionValue(1, 4) } });
    EXPECT_TRUE(eventIsTied(doc, 0, 0, 3));
    ASSERT_FALSE(doc.parts()[0].measures()[1].sequences().empty());
    size_t notes = 0;
    mnx::util::iterateSequenceEvents(doc.parts()[0].measures()[1].sequences()[0], [&](const mnx::sequence::Event& event,
                                                                                      const mnx::FractionValue&,
                                                                                      const mnx::FractionValue&) {
        notes += event.notes() ? event.notes()->size() : 0;
        return true;
    });
    EXPECT_EQ(notes, size_t(1)); // the tied note
}

// The notes in an MNX part's measure, and how many of them are tied to another note.
std::pair<size_t, size_t> notesAndTies(const mnx::Document& doc, size_t partIdx, size_t measureIdx)
{
    size_t notes = 0;
    size_t ties = 0;
    for (const auto sequence : doc.parts()[partIdx].measures()[measureIdx].sequences()) {
        mnx::util::iterateSequenceEvents(sequence, [&](const mnx::sequence::Event& event, const mnx::FractionValue&,
                                                       const mnx::FractionValue&) {
            if (const auto eventNotes = event.notes()) {
                for (const auto note : eventNotes.value()) {
                    ++notes;
                    ties += note.ties() && note.ties().value()[0].target() ? 1 : 0;
                }
            }
            return true;
        });
    }
    return { notes, ties };
}

TEST_F(Mnx_UnitTests, tupletTiedIntoChangeStaysWholeInOneInstrument)
{
    // The last quarter of measure 1 is tied to the first note of a triplet that starts measure 2, and that
    // note to the second. The lower voice starts a note on the barline, where the change is, so the
    // instruments overlap, and the whole triplet stays with the flute.
    const std::string m1 = sequencesArray({ sequence(quarterEvents("C", 5, 3) + ", " + tiedNoteEvent("quarter", "C", 5, "a", "b")) });
    const std::string triplet = tupletItem("quarter", 2, R"({ "base": "quarter" })", 3,
                                           { tiedNoteEvent("quarter", "C", 5, "b", "c"), tiedNoteEvent("quarter", "C", 5, "c"),
                                             noteEvent("quarter", "D", 5) });
    const std::string m2 = sequencesArray({ sequence(triplet + ", " + quarterEvents("C", 5, 2)), sequence(quarterEvents("C", 4, 4)) });
    std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ m1, m2 }), u"<instruments>/tiedTupletChange.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(0, 1)), "piccolo"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    expectPerformer(doc, {});
    EXPECT_TRUE(eventIsTied(doc, 0, 0, 3));
    EXPECT_EQ(notesAndTies(doc, 0, 1), std::make_pair(size_t(3), size_t(1))); // the triplet, its first note tied
    EXPECT_EQ(notesAndTies(doc, 1, 1), std::make_pair(size_t(6), size_t(0)));
}

TEST_F(Mnx_UnitTests, noteTiedFromDrumsetIntoChordWithNewNoteKeepsItsPitch)
{
    // Measure 2 is played on a drumset, under a percussion clef. Its last note is tied into a chord in
    // measure 3, back on the flute under a treble clef, that also has a new note. The chord stays with the
    // flute, and both its notes are written.
    const std::string chord
        =
            R"({ "duration": { "base": "quarter" }, "notes": [ { "id": "b", "pitch": { "octave": 2, "step": "D" } },
                                                                              { "pitch": { "octave": 5, "step": "C" } } ] })";
    const std::string m2 = sequencesArray({ sequence(quarterEvents("D", 2, 3) + ", " + tiedNoteEvent("quarter", "D", 2, "a", "b")) });
    const std::string m3 = sequencesArray({ sequence(chord + ", " + quarterEvents("C", 5, 3)) });
    std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ quarterSequences(), m2, m3 }), u"<instruments>/drumTieToChord.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(0, 1)), "drumset"));
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 2, Fraction(0, 1)), "flute"));
    Measure* measure2 = score->firstMeasure()->nextMeasure();
    for (auto [measure, clefType] : { std::pair { measure2, ClefType::PERC }, std::pair { measure2->nextMeasure(), ClefType::G } }) {
        Segment* clefSegment = measure->getSegmentR(SegmentType::Clef, Fraction(0, 1));
        Clef* clef = Factory::createClef(clefSegment);
        clef->setTrack(0);
        clef->setConcertClef(clefType);
        clef->setTransposingClef(clefType);
        clefSegment->add(clef);
    }
    ASSERT_EQ(score->staff(0)->clef(tickAt(score.get(), 1, Fraction(0, 1))), ClefType::PERC);
    ASSERT_EQ(score->staff(0)->clef(tickAt(score.get(), 2, Fraction(0, 1))), ClefType::G);

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    expectPerformer(doc, { { 0, 0, 0 }, { 1, 1, 0 }, { 0, 2, 0 } });
    EXPECT_EQ(notesAndTies(doc, 0, 2).first, size_t(5)); // the chord's two notes and three quarters
}

TEST_F(Mnx_UnitTests, hiddenClefIsNotWrittenAgainInNextMeasure)
{
    // Measure 2 starts with an invisible bass clef.
    std::unique_ptr<MasterScore> score = quarterNoteScore(3, u"<clefs>/hiddenClef.mnx");
    ASSERT_TRUE(score);
    Segment* clefSegment = score->firstMeasure()->nextMeasure()->getSegmentR(SegmentType::Clef, Fraction(0, 1));
    Clef* clef = Factory::createClef(clefSegment);
    clef->setTrack(0);
    clef->setConcertClef(ClefType::F);
    clef->setTransposingClef(ClefType::F);
    clef->setVisible(false);
    clefSegment->add(clef);

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(1));
    const auto clefs = doc.parts()[0].measures()[1].clefs();
    ASSERT_TRUE(clefs);
    EXPECT_TRUE(clefs.value()[0].clef().hide());
    EXPECT_FALSE(doc.parts()[0].measures()[2].clefs());
}

TEST_F(Mnx_UnitTests, ottavaGoesToPartThatHoldsItsFirstNote)
{
    // The upper voice's triplet starts before the change to piccolo on beat 2 and ends after it. The lower
    // voice's quarter on beat 2 overlaps it, so the flute's part keeps the triplet. The ottava starts on the
    // triplet's last note.
    std::vector<std::string> triplet;
    for (int i = 0; i < 3; ++i) {
        triplet.push_back(noteEvent("quarter", "D", 5));
    }
    const std::string upper = sequence(tupletItem("quarter", 2, R"({ "base": "quarter" })", 3, triplet) + ", "
                                       + noteEvent("half", "D", 5));
    const std::string lower = sequence(quarterEvents("D", 4, 4));
    std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ sequencesArray({ upper, lower }) }),
                                                      u"<instruments>/ottavaOnHeldTuplet.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 0, Fraction(1, 4)), "piccolo"));
    Ottava* ottava = Factory::createOttava(score->dummy());
    ottava->setOttavaType(OttavaType::OTTAVA_8VA);
    ottava->setTrack(0);
    ottava->setTrack2(0);
    ottava->setTick(tickAt(score.get(), 0, Fraction(1, 3)));
    ottava->setTick2(tickAt(score.get(), 0, Fraction(1, 2)));
    score->addElement(ottava);
    ottava->computeStartElement();
    ottava->computeEndElement();

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    EXPECT_TRUE(doc.parts()[0].measures()[0].ottavas());
    EXPECT_FALSE(doc.parts()[1].measures()[0].ottavas());
}

TEST_F(Mnx_UnitTests, beamBreaksAtHiddenRest)
{
    // Eight beamed eighths; the third is a rest, hidden after import.
    std::string eighths;
    std::string beamEvents;
    for (int i = 0; i < 8; ++i) {
        const std::string id = "e" + std::to_string(i + 1);
        const std::string content = i == 2 ? R"("rest": {})" : R"("notes": [ { "pitch": { "octave": 5, "step": "D" } } ])";
        eighths += std::string(i > 0 ? ", " : "") + R"({ "id": ")" + id + R"(", "duration": { "base": "eighth" }, )" + content + " }";
        beamEvents += std::string(i > 0 ? ", " : "") + "\"" + id + "\"";
    }
    std::unique_ptr<MasterScore> score(importMnxFromJson(
                                           singleStaffMnx({ sequencesArray({ R"({ "content": [ )" + eighths + " ] }" }) },
                                                          { R"(, "beams": [ { "events": [ )" + beamEvents + " ] } ]" }),
                                           u"<beams>/hiddenRest.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    const Segment* restSegment = score->firstMeasure()->findSegmentR(SegmentType::ChordRest, Fraction(1, 4));
    ASSERT_TRUE(restSegment && restSegment->element(0) && restSegment->element(0)->isRest());
    restSegment->element(0)->setVisible(false);

    mnx::Document doc = exportValidMnx(score.get());
    const auto beams = doc.parts()[0].measures()[0].beams();
    ASSERT_TRUE(beams);
    ASSERT_EQ(beams->size(), size_t(2));
    EXPECT_EQ(beams.value()[0].events().size(), size_t(2));
    EXPECT_EQ(beams.value()[1].events().size(), size_t(5));
}

TEST_F(Mnx_UnitTests, instrumentChangeCutsHairpinAndSplitsOttava)
{
    std::unique_ptr<MasterScore> score = quarterNoteScore(3, u"<instruments>/spanners.mnx");
    ASSERT_TRUE(score);
    const Fraction start = tickAt(score.get(), 0, Fraction(1, 2));
    const Fraction end = tickAt(score.get(), 2, Fraction(0, 1));
    Hairpin* hairpin = Factory::createHairpin(score->dummy());
    hairpin->setHairpinType(HairpinType::CRESC_HAIRPIN);
    Ottava* ottava = Factory::createOttava(score->dummy());
    ottava->setOttavaType(OttavaType::OTTAVA_8VA);
    for (Spanner* spanner : std::initializer_list<Spanner*> { hairpin, ottava }) {
        spanner->setTrack(0);
        spanner->setTrack2(0);
        spanner->setTick(start);
        spanner->setTick2(end);
        score->addElement(spanner);
    }
    ottava->computeStartElement();
    ottava->computeEndElement();
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(1, 2)), "piccolo"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    const auto fluteM1 = doc.parts()[0].measures()[0];
    const std::string measure2 = doc.global().measures()[1].id_or("?");
    ASSERT_TRUE(fluteM1.dynamics());
    const auto mnxHairpin = fluteM1.dynamics().value()[0].get<mnx::part::DynamicGradual>();
    EXPECT_EQ(mnxHairpin.end().measure(), measure2);
    EXPECT_EQ(mnxHairpin.end().position().fraction(), mnx::FractionValue(1, 2));
    // An ottava includes the event where it ends, so the flute's ends on the flute's last note.
    ASSERT_TRUE(fluteM1.ottavas());
    ASSERT_EQ(fluteM1.ottavas()->size(), size_t(1));
    const auto mnxOttava = fluteM1.ottavas().value()[0];
    EXPECT_EQ(mnxOttava.end().measure(), measure2);
    EXPECT_EQ(mnxOttava.end().position().fraction(), mnx::FractionValue(1, 4));
    // The piccolo carries the ottava on from the change to its last note under it.
    const auto piccoloM2 = doc.parts()[1].measures()[1];
    ASSERT_TRUE(piccoloM2.ottavas());
    ASSERT_EQ(piccoloM2.ottavas()->size(), size_t(1));
    const auto piccoloOttava = piccoloM2.ottavas().value()[0];
    EXPECT_EQ(piccoloOttava.position().fraction(), mnx::FractionValue(1, 2));
    EXPECT_EQ(piccoloOttava.end().measure(), measure2);
    EXPECT_EQ(piccoloOttava.end().position().fraction(), mnx::FractionValue(3, 4));
    for (size_t partIdx = 0; partIdx < 2; ++partIdx) {
        for (size_t measureIdx = 0; measureIdx < 3; ++measureIdx) {
            const auto ottavas = doc.parts()[partIdx].measures()[measureIdx].ottavas();
            EXPECT_EQ(ottavas.has_value(), (partIdx == 0 && measureIdx == 0) || (partIdx == 1 && measureIdx == 1))
                << "part " << partIdx << " measure " << measureIdx;
        }
    }
}

TEST_F(Mnx_UnitTests, instrumentsThatOverlapHaveNoInstrumentChanges)
{
    // Voice 1: a triplet, a quarter, then a half note held across the change on beat 4.
    // Voice 2: four quarters. The last one starts on beat 4, while the half note still sounds.
    std::string tripletEvents;
    for (const char* step : { "E", "F", "G" }) {
        tripletEvents += std::string(tripletEvents.empty() ? "" : ", ")
                         + R"({ "duration": { "base": "eighth" }, "notes": [ { "pitch": { "octave": 5, "step": ")" + step
                         + R"(" } } ] })";
    }
    const std::string triplet
        =
            R"({ "type": "tuplet",
        "inner": { "multiple": 3, "duration": { "base": "eighth" } },
        "outer": { "multiple": 2, "duration": { "base": "eighth" } },
        "content": [ )" + tripletEvents + " ] }";
    const std::string voice1 = R"({ "voice": "upper", "content": [ )" + triplet + ", " + quarterEvents("A", 5, 1)
                               + R"(, { "duration": { "base": "half" }, "notes": [ { "pitch": { "octave": 5, "step": "B" } } ] } ] })";
    const std::string voice2 = R"({ "voice": "lower", "content": [ )" + quarterEvents("C", 4, 4) + " ] }";
    const std::string quarters = quarterSequences();
    std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx({ sequencesArray({ voice1, voice2 }), quarters }),
                                                         u"<instruments>/tuplet.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    setFirstInstrument(score->parts().front(), "flute");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 0, Fraction(3, 4)), "piccolo"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    const auto fluteM1 = doc.parts()[0].measures()[0];
    const auto piccoloM1 = doc.parts()[1].measures()[0];
    // The flute holds all of voice 1, whose half note starts before the change, and three quarters of voice 2.
    ASSERT_EQ(fluteM1.sequences().size(), size_t(2));
    EXPECT_EQ(contentTypes(fluteM1.sequences()[0].content()), (std::vector<std::string> { "tuplet", "event", "event" }));
    EXPECT_EQ(contentTypes(fluteM1.sequences()[1].content()), (std::vector<std::string> { "event", "event", "event", "space" }));
    // The piccolo holds nothing of voice 1, so it has no sequence for it.
    ASSERT_EQ(piccoloM1.sequences().size(), size_t(1));
    EXPECT_EQ(contentTypes(piccoloM1.sequences()[0].content()), (std::vector<std::string> { "space", "event" }));
    EXPECT_EQ(mnx::FractionValue(piccoloM1.sequences()[0].content()[0].get<mnx::sequence::Space>().duration()), mnx::FractionValue(3, 4));
    expectSequencesFillMeasures(doc);

    // The performer plays both parts but has no instrumentChanges, because the parts overlap. Each part has
    // a layout staff of its own, so that the full score layout is still found.
    expectPerformer(doc, {});
    const auto layout = doc.findFullScoreLayout();
    ASSERT_TRUE(layout);
    const auto staves = mnx::util::flattenLayoutStaves(layout.value());
    ASSERT_TRUE(staves);
    ASSERT_EQ(staves->size(), size_t(2));
    for (size_t i = 0; i < 2; ++i) {
        ASSERT_EQ(staves->at(i).sources().size(), size_t(1));
        EXPECT_EQ(staves->at(i).sources()[0].part(), doc.parts()[i].id_or("?"));
    }
}

TEST_F(Mnx_UnitTests, instrumentChangeToDrumsetMovesKitToNewPart)
{
    std::unique_ptr<MasterScore> score = quarterNoteScore(2, u"<instruments>/drumset.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "piano");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(0, 1)), "drumset"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    EXPECT_FALSE(doc.parts()[0].kit());
    EXPECT_TRUE(doc.parts()[1].kit());
    // Both parts start with a clef, which MNX requires of every part, kit parts included.
    EXPECT_TRUE(doc.parts()[0].measures()[0].clefs());
    EXPECT_TRUE(doc.parts()[1].measures()[0].clefs());
}

TEST_F(Mnx_UnitTests, instrumentChangeDropsSlursAcrossIt)
{
    const std::string leadIn = quarterEvents("C", 5, 3);
    const std::string m1 = sequencesArray({ R"({ "content": [ )" + leadIn
                                            + R"(, { "id": "ev1", "duration": { "base": "quarter" },
                                                     "notes": [ { "id": "n1", "pitch": { "octave": 5, "step": "G" } } ],
                                                     "slurs": [ { "target": "ev2" } ] } ] })" });
    const std::string m2 = sequencesArray({ R"({ "content": [ { "id": "ev2", "duration": { "base": "quarter" },
                                                     "notes": [ { "id": "n2", "pitch": { "octave": 5, "step": "G" } } ] }, )"
                                            + leadIn + " ] }" });
    std::unique_ptr<MasterScore> score(importMnxFromJson(singleStaffMnx({ m1, m2 }), u"<instruments>/ties.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    setFirstInstrument(score->parts().front(), "flute");

    // Before the change, the slur is exported.
    {
        mnx::Document doc = exportValidMnx(score.get());
        const auto last = doc.parts()[0].measures()[0].sequences()[0].content()[3].get<mnx::sequence::Event>();
        EXPECT_TRUE(last.slurs());
    }

    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(0, 1)), "piccolo"));
    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    const auto last = doc.parts()[0].measures()[0].sequences()[0].content()[3].get<mnx::sequence::Event>();
    EXPECT_FALSE(last.slurs());
}

TEST_F(Mnx_UnitTests, instrumentChangeOnGrandStaffKeepsOneGroup)
{
    const std::string json = grandStaffMnx({ grandStaffWholeNotes(), grandStaffWholeNotes() });
    std::unique_ptr<MasterScore> score(importMnxFromJson(json, u"<instruments>/grandStaff.mnx"));
    ASSERT_TRUE(score);
    fixupAndLayoutScore(score.get());
    setFirstInstrument(score->parts().front(), "piano");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(0, 1)), "harpsichord"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    for (const auto part : doc.parts()) {
        EXPECT_EQ(part.staves(), 2);
        // Both staves of each part start with their own clef.
        ASSERT_TRUE(part.measures()[0].clefs());
        EXPECT_EQ(part.measures()[0].clefs()->size(), size_t(2));
    }

    // The layout keeps one brace over two staves, each drawing from both parts' matching staff.
    ASSERT_TRUE(doc.layouts());
    const auto content = doc.layouts().value()[0].content();
    ASSERT_EQ(content.size(), size_t(1));
    ASSERT_EQ(content[0].type(), mnx::layout::Group::ContentTypeValue);
    const auto group = content[0].get<mnx::layout::Group>();
    EXPECT_EQ(group.symbol(), mnx::LayoutSymbol::Brace);
    EXPECT_EQ(group.barlineStyle(), mnx::StaffGroupBarlineStyle::Instrument);
    const auto staves = mnx::util::flattenLayoutStaves(doc.layouts().value()[0]);
    ASSERT_TRUE(staves);
    ASSERT_EQ(staves->size(), size_t(2));
    for (size_t s = 0; s < 2; ++s) {
        const auto sources = staves->at(s).sources();
        ASSERT_EQ(sources.size(), size_t(2));
        for (const auto source : sources) {
            EXPECT_EQ(source.staff(), static_cast<int>(s + 1));
        }
        EXPECT_NE(sources[0].part(), sources[1].part());
    }
    expectSequencesFillMeasures(doc);
}

TEST_F(Mnx_UnitTests, overlappingInstrumentsOnGrandStaffRepeatTheGroup)
{
    // The right hand holds a whole note while the left hand goes on after the change.
    const std::string overlap
        = sequence(noteEvent("whole", "C", 5)) + R"(, { "staff": 2, "content": [ )" + quarterEvents("C", 3, 4) + " ] }";
    std::unique_ptr<MasterScore> score = scoreFromMnx(grandStaffMnx({ overlap, grandStaffWholeNotes() }),
                                                      u"<instruments>/grandStaffOverlap.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "piano");
    ASSERT_TRUE(addInstrumentChange(score.get(), tickAt(score.get(), 0, Fraction(1, 2)), "harpsichord"));

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    expectPerformer(doc, {});
    const auto layout = doc.findFullScoreLayout();
    ASSERT_TRUE(layout);
    // Each instrument has a brace over its own two staves.
    ASSERT_EQ(layout->content().size(), size_t(2));
    for (size_t i = 0; i < 2; ++i) {
        ASSERT_EQ(layout->content()[i].type(), mnx::layout::Group::ContentTypeValue);
        const auto group = layout->content()[i].get<mnx::layout::Group>();
        EXPECT_EQ(group.symbol(), mnx::LayoutSymbol::Brace);
        EXPECT_EQ(group.barlineStyle(), mnx::StaffGroupBarlineStyle::Instrument);
        ASSERT_EQ(group.content().size(), size_t(2));
        for (size_t s = 0; s < 2; ++s) {
            const auto sources = group.content()[s].get<mnx::layout::Staff>().sources();
            ASSERT_EQ(sources.size(), size_t(1));
            EXPECT_EQ(sources[0].part(), doc.parts()[i].id_or("?"));
            EXPECT_EQ(sources[0].staff(), static_cast<int>(s + 1));
        }
    }
}

TEST_F(Mnx_UnitTests, instrumentChangeTextIsExportedIfVisible)
{
    std::unique_ptr<MasterScore> score = quarterNoteScore(3, u"<instruments>/text.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    InstrumentChange* toPiccolo = addInstrumentChange(score.get(), tickAt(score.get(), 1, Fraction(1, 2)), "piccolo");
    InstrumentChange* toFlute = addInstrumentChange(score.get(), tickAt(score.get(), 2, Fraction(0, 1)), "flute");
    ASSERT_TRUE(toPiccolo && toFlute);
    toPiccolo->setXmlText(u"To Piccolo");
    toFlute->setXmlText(u"To Flute");
    toFlute->setVisible(false);
    // Staff text at the change comes after the change's own text.
    StaffText* dolce = Factory::createStaffText(toPiccolo->segment());
    dolce->setTrack(0);
    dolce->setXmlText(u"dolce");
    toPiccolo->segment()->add(dolce);

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    const auto texts = doc.parts()[1].measures()[1].text();
    ASSERT_TRUE(texts);
    ASSERT_EQ(texts->size(), size_t(2));
    const std::vector<std::string> expected { "To Piccolo", "dolce" };
    for (size_t i = 0; i < 2; ++i) {
        const auto text = texts.value()[i];
        EXPECT_NE(text.dump().find(expected[i]), std::string::npos) << text.dump();
        EXPECT_EQ(text.type(), mnx::TextType::General);
        ASSERT_TRUE(text.position());
        EXPECT_EQ(text.position()->fraction(), mnx::FractionValue(1, 2));
    }
    EXPECT_FALSE(doc.parts()[0].measures()[2].text());
}

namespace {
// Two one-staff parts in 4/4. Each is the JSON of its measures array, and extras holds other top-level members.
std::string twoPartMnx(size_t measureCount, const std::string& fluteMeasures, const std::string& oboeMeasures,
                       const std::string& extras, const std::string& oboeExtras = {})
{
    std::string globalMeasures = R"({ "id": "m1", "time": { "count": 4, "unit": 4 } })";
    for (size_t i = 2; i <= measureCount; ++i) {
        globalMeasures += R"(, { "id": "m)" + std::to_string(i) + R"(" })";
    }
    return R"({ "mnx": { "version": )" + std::to_string(mnx::MNX_VERSION) + R"( }, "global": { "measures": [ )" + globalMeasures
           + R"( ] }, "parts": [ { "id": "fl", "name": "Flute", "measures": [ )" + fluteMeasures
           + R"( ] }, { "id": "ob", "name": "Oboe", "measures": [ )" + oboeMeasures + " ]" + oboeExtras + " } ]" + extras + " }";
}

const std::string TREBLE = R"("clefs": [ { "clef": { "sign": "G", "staffPosition": -2 } } ], )";

std::string measureOf(const std::string& content, const std::string& extras = {})
{
    return "{ " + extras + R"("sequences": [ )" + sequence(content) + " ] }";
}

void addBracket(Score* score, staff_idx_t staffIdx, size_t span)
{
    BracketItem* bracket = Factory::createBracketItem(score->dummy());
    bracket->setBracketType(BracketType::NORMAL);
    bracket->setBracketSpan(span);
    bracket->setColumn(0);
    EditStaffBrackets::addBracket(score, staffIdx, bracket);
}
} // namespace

TEST_F(Mnx_UnitTests, kitStaffShowsItsPercussionClef)
{
    const std::vector<std::pair<std::string, ClefType> > cases = {
        { "", ClefType::PERC },
        { R"(, "glyph": "unpitchedPercussionClef1")", ClefType::PERC },
        { R"(, "glyph": "unpitchedPercussionClef2")", ClefType::PERC2 },
    };
    for (const auto& [glyph, expected] : cases) {
        SCOPED_TRACE(glyph);
        const std::string mnx = R"({
  "mnx": { "version": )" + std::to_string(mnx::MNX_VERSION)
                                +
                                R"( },
  "global": { "measures": [ { "time": { "count": 4, "unit": 4 } } ] },
  "parts": [ { "kit": { "snare": { "name": "Snare", "staffPosition": 0 } },
    "measures": [ { "clefs": [ { "clef": { "sign": "P", "staffPosition": 0)" + glyph
                                +
                                R"( } } ],
      "sequences": [ { "content": [ { "duration": { "base": "whole" }, "kitNotes": [ { "kitComponent": "snare" } ] } ] } ] } ] } ]
})";
        std::unique_ptr<MasterScore> score = scoreFromMnx(mnx, u"<clefs>/kitClef.mnx");
        ASSERT_TRUE(score);
        EXPECT_EQ(score->staff(0)->clef(Fraction(0, 1)), expected);
        // A drum staff shows ClefType::PERC by itself, so only PERC2 needs a clef of its own.
        const Segment* header = score->firstMeasure()->findSegmentR(SegmentType::HeaderClef, Fraction(0, 1));
        const EngravingItem* clef = header ? header->element(0) : nullptr;
        EXPECT_EQ(clef && !clef->generated(), expected == ClefType::PERC2);

        // Export writes a percussion clef with the glyph of its form.
        const mnx::Document doc = exportValidMnx(score.get());
        const auto clefs = doc.parts()[0].measures()[0].clefs();
        ASSERT_TRUE(clefs);
        ASSERT_EQ(clefs->size(), size_t(1));
        const auto mnxClef = clefs.value()[0].clef();
        EXPECT_EQ(mnxClef.sign(), mnx::ClefSign::PercussionClef);
        EXPECT_EQ(mnxClef.staffPosition(), 0);
        EXPECT_EQ(mnxClef.glyph(), expected == ClefType::PERC2 ? "unpitchedPercussionClef2" : "unpitchedPercussionClef1");
    }
}

TEST_F(Mnx_UnitTests, groupIncludesEveryInstrumentThatOverlaps)
{
    // The second part holds a whole note across the change while its other voice goes on.
    const std::string flute = measureOf(noteEvent("whole", "C", 5), TREBLE);
    const std::string oboe = "{ " + TREBLE + R"("sequences": [ )" + sequence(noteEvent("whole", "C", 5)) + ", "
                             + sequence(quarterEvents("C", 4, 4)) + " ] }";
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, flute, oboe, {}), u"<instruments>/groupOverlap.mnx");
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts()[1], "oboe");
    ASSERT_TRUE(addInstrumentChange(score.get(), Fraction(1, 2), "english-horn", 1));
    addBracket(score.get(), 0, 2);
    score->staff(0)->setBarLineSpan(true);

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(3));
    const auto layout = doc.findFullScoreLayout();
    ASSERT_TRUE(layout);
    ASSERT_EQ(layout->content().size(), size_t(1));
    const auto group = layout->content()[0].get<mnx::layout::Group>();
    EXPECT_EQ(group.symbol(), mnx::LayoutSymbol::Bracket);
    EXPECT_EQ(group.barlineStyle(), mnx::StaffGroupBarlineStyle::Unified);
    ASSERT_EQ(group.content().size(), size_t(3));
    for (size_t i = 0; i < 3; ++i) {
        const auto sources = group.content()[i].get<mnx::layout::Staff>().sources();
        ASSERT_EQ(sources.size(), size_t(1));
        EXPECT_EQ(sources[0].part(), doc.parts()[i].id_or("?"));
    }
}

TEST_F(Mnx_UnitTests, groupEndsBeforeStavesOutsideItWhenTabIsSkipped)
{
    // The bracket covers the first two parts. The second is tab, which is not exported.
    const std::string measure = measureOf(noteEvent("whole", "C", 5), TREBLE);
    const std::string thirdPart = R"( }, { "id": "cl", "name": "Clarinet", "measures": [ )" + measure + " ]";
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, measure, measure, {}, thirdPart), u"<instruments>/tabGroup.mnx");
    ASSERT_TRUE(score);
    ASSERT_EQ(score->nstaves(), size_t(3));
    score->staff(1)->setStaffType(Fraction(0, 1), *StaffType::preset(StaffTypes::TAB_DEFAULT));
    addBracket(score.get(), 0, 2);

    mnx::Document doc = exportValidMnx(score.get());
    ASSERT_EQ(doc.parts().size(), size_t(2));
    const auto layout = doc.findFullScoreLayout();
    ASSERT_TRUE(layout);
    ASSERT_EQ(layout->content().size(), size_t(2));
    ASSERT_EQ(layout->content()[0].type(), mnx::layout::Group::ContentTypeValue);
    EXPECT_EQ(layout->content()[0].get<mnx::layout::Group>().content().size(), size_t(1));
    EXPECT_EQ(layout->content()[1].type(), mnx::layout::Staff::ContentTypeValue);
}

//---------------------------------------------------------
//   importing instrument changes
//---------------------------------------------------------

namespace {
// The document without its creation time, and with its ids replaced by their order of appearance, since
// import gives everything new ones.
std::string dumpWithoutIds(const mnx::Document& doc)
{
    std::string json = doc.dump(1);
    const std::string createdAt = "\"createdAt\": \"";
    if (const size_t pos = json.find(createdAt); pos != std::string::npos) {
        const size_t valuePos = pos + createdAt.size();
        json.erase(valuePos, json.find('"', valuePos) - valuePos);
    }
    const std::string key = "\"id\": \"";
    int count = 0;
    for (size_t pos = json.find(key); pos != std::string::npos; pos = json.find(key, pos)) {
        pos += key.size();
        const std::string id = "\"" + json.substr(pos, json.find('"', pos) - pos) + "\"";
        if (id.find("\"#") == 0) {
            continue;
        }
        const std::string replacement = "\"#" + std::to_string(++count) + "\"";
        for (size_t at = json.find(id); at != std::string::npos; at = json.find(id, at + replacement.size())) {
            json.replace(at, id.size(), replacement);
        }
    }
    return json;
}

// The exported file names its source, so a score and its round trip need the same path.
const String ROUND_TRIP_PATH(u"<instruments>/roundTrip.mnx");

// Exports a score, imports the result, checks that it exports the same again, and returns the import.
std::unique_ptr<MasterScore> roundTrip(Score* score)
{
    const mnx::Document first = exportValidMnx(score);
    std::unique_ptr<MasterScore> imported = scoreFromMnx(first.dump(), ROUND_TRIP_PATH);
    if (!imported) {
        ADD_FAILURE() << "import failed";
        return nullptr;
    }
    const std::string json = exportMnxJson(imported.get());
    EXPECT_EQ(dumpWithoutIds(first), dumpWithoutIds(mnx::Document::create(json.data(), json.size())));
    return imported;
}

// Checks that a score has one part, which changes to the named instruments at the given ticks.
void expectInstruments(const Score* score, const std::vector<std::pair<Fraction, String> >& expected)
{
    ASSERT_EQ(score->parts().size(), size_t(1));
    const InstrumentList& instruments = score->parts().front()->instruments();
    ASSERT_EQ(instruments.size(), expected.size());
    size_t i = 0;
    for (const auto& [tick, instrument] : instruments) {
        SCOPED_TRACE("instrument " + std::to_string(i + 1));
        if (i > 0) {
            EXPECT_EQ(tick, expected[i].first.ticks());
        }
        EXPECT_EQ(instrument->longName(), expected[i].second);
        ++i;
    }
}

InstrumentChange* instrumentChangeAt(const Score* score, const Fraction& tick)
{
    const Segment* segment = score->tick2measure(tick)->findSegment(SegmentType::ChordRest, tick);
    EngravingItem* item = segment ? segment->findAnnotation(ElementType::INSTRUMENT_CHANGE, 0, score->ntracks() - 1) : nullptr;
    return item ? toInstrumentChange(item) : nullptr;
}

// The chords and rests of a track in a measure, such as "C5:1/4 rest:1/2 gap:1/4".
std::string trackContent(const Score* score, size_t measureIndex, track_idx_t track)
{
    std::string result;
    for (const Segment* segment = nthMeasure(score, measureIndex)->first(SegmentType::ChordRest); segment;
         segment = segment->next(SegmentType::ChordRest)) {
        const EngravingItem* item = segment->element(track);
        if (!item) {
            continue;
        }
        const ChordRest* cr = toChordRest(item);
        result += result.empty() ? "" : " ";
        if (cr->isChord()) {
            result += std::to_string(toChord(cr)->upNote()->pitch());
        } else {
            result += toRest(cr)->isGap() ? "gap" : cr->visible() ? "rest" : "hidden";
        }
        const Fraction ticks = cr->ticks().reduced();
        result += ":" + std::to_string(ticks.numerator()) + "/" + std::to_string(ticks.denominator());
    }
    return result;
}

// A performer who plays both parts of twoPartMnx and changes to the second where location says.
std::string performerChangingAt(const char* measureId, const char* fraction)
{
    return
        R"(, "performers": [ { "name": "Player", "parts": [ "fl", "ob" ], "instrumentChanges": [
        { "part": "fl", "location": { "measure": "m1", "position": { "fraction": [0, 1] } } },
        { "part": "ob", "location": { "measure": ")" + std::string(measureId)
        + R"(", "position": { "fraction": )" + fraction + " } } } ] } ]";
}

const std::string FULL_REST = R"("sequences": [ { "content": [], "fullMeasure": {} } ])";

std::string restMeasure(const std::string& extras = {})
{
    return "{ " + extras + FULL_REST + " }";
}
} // namespace

TEST_F(Mnx_UnitTests, instrumentChangeRoundTrips)
{
    for (const Fraction& rTick : { Fraction(0, 1), Fraction(1, 2) }) {
        SCOPED_TRACE(rTick.isZero() ? "at a barline" : "within a measure");
        std::unique_ptr<MasterScore> score = quarterNoteScore(3, ROUND_TRIP_PATH);
        ASSERT_TRUE(score);
        setFirstInstrument(score->parts().front(), "flute");
        const Fraction tick = tickAt(score.get(), 1, rTick);
        ASSERT_TRUE(addInstrumentChange(score.get(), tick, "piccolo"));

        std::unique_ptr<MasterScore> imported = roundTrip(score.get());
        ASSERT_TRUE(imported);
        expectInstruments(imported.get(), { { Fraction(0, 1), u"Flute" }, { tick, u"Piccolo" } });
        const Part* part = imported->parts().front();
        EXPECT_EQ(part->instrument(tick)->transpose().chromatic, 12);
        EXPECT_EQ(part->instrument(tick - Fraction::eps())->transpose().chromatic, 0);
        ASSERT_TRUE(instrumentChangeAt(imported.get(), tick));
        EXPECT_FALSE(instrumentChangeAt(imported.get(), tick)->visible());
        for (size_t i = 0; i < 3; ++i) {
            EXPECT_EQ(trackContent(imported.get(), i, 0), trackContent(score.get(), i, 0));
        }
        // An octave does not change the key, so there is no new key signature.
        const Measure* measure = nthMeasure(imported.get(), 1);
        EXPECT_FALSE(measure->findSegmentR(SegmentType::KeySig, rTick));
    }
}

TEST_F(Mnx_UnitTests, instrumentChangeAndBackWithinMeasureRoundTrips)
{
    const std::string voices = sequencesArray({ sequence(quarterEvents("C", 5, 4)), sequence(quarterEvents("C", 4, 4)) });
    std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ voices, voices }), ROUND_TRIP_PATH);
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    const Fraction toPiccolo = tickAt(score.get(), 0, Fraction(1, 4));
    const Fraction toFlute = tickAt(score.get(), 0, Fraction(3, 4));
    ASSERT_TRUE(addInstrumentChange(score.get(), toPiccolo, "piccolo"));
    ASSERT_TRUE(addInstrumentChange(score.get(), toFlute, "flute"));

    std::unique_ptr<MasterScore> imported = roundTrip(score.get());
    ASSERT_TRUE(imported);
    expectInstruments(imported.get(), { { Fraction(0, 1), u"Flute" }, { toPiccolo, u"Piccolo" }, { toFlute, u"Flute" } });
    for (track_idx_t track = 0; track < 2; ++track) {
        EXPECT_EQ(trackContent(imported.get(), 0, track), trackContent(score.get(), 0, track));
    }
}

TEST_F(Mnx_UnitTests, instrumentChangeWithinRestRoundTrips)
{
    // The change comes on the fourth beat, in the middle of the upper voice's half rest.
    const std::string upper = sequence(noteEvent("half", "C", 5) + ", " + restEvent("half"));
    const std::string lower = sequence(quarterEvents("C", 4, 4));
    std::unique_ptr<MasterScore> score = scoreFromMnx(singleStaffMnx({ sequencesArray({ upper, lower }) }), ROUND_TRIP_PATH);
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    const Fraction tick = tickAt(score.get(), 0, Fraction(3, 4));
    ASSERT_TRUE(addInstrumentChange(score.get(), tick, "piccolo"));

    std::unique_ptr<MasterScore> imported = roundTrip(score.get());
    ASSERT_TRUE(imported);
    expectInstruments(imported.get(), { { Fraction(0, 1), u"Flute" }, { tick, u"Piccolo" } });
    for (track_idx_t track = 0; track < 2; ++track) {
        EXPECT_EQ(trackContent(imported.get(), 0, track), trackContent(score.get(), 0, track));
    }
}

TEST_F(Mnx_UnitTests, instrumentChangeRoundTripsTransposedKeys)
{
    std::unique_ptr<MasterScore> score = quarterNoteScore(4, ROUND_TRIP_PATH);
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "horn");
    const Fraction toEFlat = tickAt(score.get(), 1, Fraction(0, 1));
    const Fraction toF = tickAt(score.get(), 2, Fraction(1, 2));
    ASSERT_TRUE(addInstrumentChange(score.get(), toEFlat, "eb-horn"));
    ASSERT_TRUE(addInstrumentChange(score.get(), toF, "horn"));

    std::unique_ptr<MasterScore> imported = roundTrip(score.get());
    ASSERT_TRUE(imported);
    ASSERT_EQ(imported->nstaves(), size_t(1));
    const Staff* staff = imported->staff(0);
    // The concert key is C throughout.
    const std::vector<std::pair<Fraction, Key> > expected {
        { Fraction(0, 1), Key::G }, { toEFlat, Key::A }, { toF, Key::G }, { tickAt(imported.get(), 3, Fraction(0, 1)), Key::G }
    };
    for (const auto& [tick, key] : expected) {
        SCOPED_TRACE("tick " + std::to_string(tick.ticks()));
        EXPECT_EQ(staff->concertKey(tick), Key::C);
        EXPECT_EQ(staff->key(tick), key);
    }
    for (const Fraction& tick : { toEFlat, toF }) {
        const Segment* segment = imported->tick2measure(tick)->findSegment(SegmentType::KeySig, tick);
        ASSERT_TRUE(segment && segment->element(0));
        EXPECT_TRUE(toKeySig(segment->element(0))->forInstrumentChange());
    }
}

TEST_F(Mnx_UnitTests, instrumentChangeToDrumsetRoundTripsOnGrandStaff)
{
    std::unique_ptr<MasterScore> score = scoreFromMnx(grandStaffMnx({ grandStaffWholeNotes(), grandStaffWholeNotes() }),
                                                      ROUND_TRIP_PATH);
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "piano");
    const Fraction tick = tickAt(score.get(), 1, Fraction(0, 1));
    ASSERT_TRUE(addInstrumentChange(score.get(), tick, "drumset"));
    for (const track_idx_t track : { track_idx_t(0), staff2track(1) }) {
        toChord(score->tick2segment(tick, true, SegmentType::ChordRest)->element(track))->upNote()->setPitch(track == 0 ? 38 : 36);
    }

    std::unique_ptr<MasterScore> imported = roundTrip(score.get());
    ASSERT_TRUE(imported);
    ASSERT_EQ(imported->nstaves(), size_t(2));
    for (staff_idx_t i = 0; i < 2; ++i) {
        const Staff* staff = imported->staff(i);
        EXPECT_FALSE(staff->isDrumStaff(Fraction(0, 1)));
        EXPECT_TRUE(staff->isDrumStaff(tick));
        EXPECT_EQ(trackContent(imported.get(), 1, staff2track(i)), i == 0 ? "38:1/1" : "36:1/1");
    }
}

TEST_F(Mnx_UnitTests, instrumentChangeTextRoundTrips)
{
    std::unique_ptr<MasterScore> score = quarterNoteScore(3, ROUND_TRIP_PATH);
    ASSERT_TRUE(score);
    setFirstInstrument(score->parts().front(), "flute");
    const Fraction toPiccolo = tickAt(score.get(), 1, Fraction(1, 2));
    InstrumentChange* change = addInstrumentChange(score.get(), toPiccolo, "piccolo");
    ASSERT_TRUE(change);
    change->setXmlText(u"To Piccolo");
    StaffText* dolce = Factory::createStaffText(change->segment());
    dolce->setTrack(0);
    dolce->setXmlText(u"dolce");
    change->segment()->add(dolce);

    std::unique_ptr<MasterScore> imported = roundTrip(score.get());
    ASSERT_TRUE(imported);
    const InstrumentChange* importedChange = instrumentChangeAt(imported.get(), toPiccolo);
    ASSERT_TRUE(importedChange);
    EXPECT_TRUE(importedChange->visible());
    EXPECT_EQ(importedChange->plainText(), u"To Piccolo");
    const EngravingItem* text = importedChange->segment()->findAnnotation(ElementType::STAFF_TEXT, 0, 3);
    ASSERT_TRUE(text);
    EXPECT_EQ(toStaffText(text)->plainText(), u"dolce");
}

TEST_F(Mnx_UnitTests, importCombinesPerformerUnlessLayoutSeparatesParts)
{
    const std::string flute = measureOf(noteEvent("whole", "C", 5), TREBLE) + ", " + restMeasure();
    const std::string oboe = restMeasure(TREBLE) + ", " + measureOf(noteEvent("whole", "D", 5));
    const auto layout = [](const std::string& content) {
        return R"(, "layouts": [ { "id": "full", "content": [ )" + content + " ] } ]";
    };
    const std::string performer = performerChangingAt("m2", "[0, 1]");
    const std::string together = layout(R"({ "type": "staff", "sources": [ { "part": "fl" }, { "part": "ob" } ] })");
    const std::string separate = layout(
        R"({ "type": "staff", "sources": [ { "part": "fl" } ] },
                                           { "type": "staff", "sources": [ { "part": "ob" } ] })");

    for (const std::string& extras : { performer, performer + together }) {
        std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(2, flute, oboe, extras), u"<instruments>/combined.mnx");
        ASSERT_TRUE(score);
        expectInstruments(score.get(), { { Fraction(0, 1), u"Flute" }, { Fraction(1, 1), u"Oboe" } });
        ASSERT_EQ(score->nstaves(), size_t(1));
        EXPECT_EQ(trackContent(score.get(), 0, 0), "72:1/1");
        EXPECT_EQ(trackContent(score.get(), 1, 0), "74:1/1");
    }
    for (const std::string& extras : { std::string(), performer + separate }) {
        std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(2, flute, oboe, extras), u"<instruments>/separate.mnx");
        ASSERT_TRUE(score);
        ASSERT_EQ(score->parts().size(), size_t(2));
        for (const Part* part : score->parts()) {
            EXPECT_EQ(part->instruments().size(), size_t(1));
        }
        EXPECT_EQ(trackContent(score.get(), 1, 0), "rest:1/1");
        EXPECT_EQ(trackContent(score.get(), 1, staff2track(1)), "74:1/1");
    }
}

TEST_F(Mnx_UnitTests, importAppliesClefAndStaffConfigSetWhileInactive)
{
    // The second part gets a bass clef and a one-line staff in measure 2, and plays from measure 3.
    const std::string note = noteEvent("whole", "C", 4);
    const std::string flute = measureOf(note, TREBLE) + ", " + measureOf(note) + ", " + restMeasure() + ", " + restMeasure();
    const std::string oboe = restMeasure(TREBLE) + ", "
                             + restMeasure(
        R"("clefs": [ { "clef": { "sign": "F", "staffPosition": 2 } } ],
                                              "staffConfigs": [ { "config": { "lines": 1 } } ], )") + ", "
                             + measureOf(note) + ", " + measureOf(note);
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(4, flute, oboe, performerChangingAt("m3", "[0, 1]")),
                                                      u"<instruments>/inactiveClef.mnx");
    ASSERT_TRUE(score);
    ASSERT_EQ(score->nstaves(), size_t(1));
    const Staff* staff = score->staff(0);
    for (size_t i = 0; i < 4; ++i) {
        SCOPED_TRACE("measure " + std::to_string(i + 1));
        const Fraction tick = tickAt(score.get(), i, Fraction(1, 2));
        EXPECT_EQ(staff->clef(tick), i < 2 ? ClefType::G : ClefType::F);
        EXPECT_EQ(staff->lines(tick), i < 2 ? 5 : 1);
    }
}

TEST_F(Mnx_UnitTests, importFillsMeasureThatInstrumentChangeSplits)
{
    // The flute's half rest crosses the change on beat 4. If the oboe plays after the change, the rest gives
    // way to it. If the oboe has only a full-measure rest, which starts before the oboe is played, the
    // flute's rest is kept whole.
    const std::string flute = measureOf(noteEvent("half", "C", 5) + ", " + restEvent("half"), TREBLE);
    for (const bool oboePlays : { false, true }) {
        const std::string oboe = oboePlays
                                 ? measureOf(restEvent("half") + ", " + restEvent("quarter") + ", " + noteEvent("quarter", "D", 5), TREBLE)
                                 : restMeasure(TREBLE);
        std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, flute, oboe, performerChangingAt("m1", "[3, 4]")),
                                                          u"<instruments>/holes.mnx");
        ASSERT_TRUE(score);
        expectInstruments(score.get(), { { Fraction(0, 1), u"Flute" }, { Fraction(3, 4), u"Oboe" } });
        EXPECT_EQ(trackContent(score.get(), 0, 0), oboePlays ? "72:1/2 rest:1/4 74:1/4" : "72:1/2 rest:1/2");
    }
}

TEST_F(Mnx_UnitTests, importKeepsRestOfIncomingPartFromChange)
{
    // The oboe's half rest starts on beat 3, while the flute still plays, and lasts past the change on beat 4.
    const std::string flute = measureOf(noteEvent("half", "C", 5) + ", " + noteEvent("quarter", "D", 5) + ", " + restEvent("quarter"),
                                        TREBLE);
    const std::string oboe = measureOf(restEvent("half") + ", " + restEvent("half"), TREBLE);
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, flute, oboe, performerChangingAt("m1", "[3, 4]")),
                                                      u"<instruments>/incomingRest.mnx");
    ASSERT_TRUE(score);
    EXPECT_EQ(trackContent(score.get(), 0, 0), "72:1/2 74:1/4 rest:1/4");
}

TEST_F(Mnx_UnitTests, importKeepsRestAfterTupletFromChange)
{
    // The flute's half rest starts on beat 3, just after a triplet, and lasts past the change on beat 4.
    std::vector<std::string> triplet;
    for (int i = 0; i < 3; ++i) {
        triplet.push_back(noteEvent("eighth", "D", 5));
    }
    const std::string flute = measureOf(noteEvent("quarter", "C", 5) + ", "
                                        + tupletItem("eighth", 2, R"({ "base": "eighth" })", 3, triplet) + ", " + restEvent("half"),
                                        TREBLE);
    const std::string oboe = measureOf(restEvent("half") + ", " + restEvent("half"), TREBLE);
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, flute, oboe, performerChangingAt("m1", "[3, 4]")),
                                                      u"<instruments>/restAfterTuplet.mnx");
    ASSERT_TRUE(score);
    EXPECT_EQ(trackContent(score.get(), 0, 0), "72:1/4 74:1/8 74:1/8 74:1/8 rest:1/2");
}

TEST_F(Mnx_UnitTests, importKeepsFermataOfRestCutAtChange)
{
    // The flute's half rest on beat 3 lasts past the change on beat 4, where the oboe plays.
    const std::string flute = measureOf(noteEvent("half", "C", 5) + ", "
                                        + R"({ "duration": { "base": "half" }, "rest": {}, "fermata": {} })", TREBLE);
    const std::string oboe = measureOf(restEvent("half") + ", " + restEvent("quarter") + ", " + noteEvent("quarter", "D", 5), TREBLE);
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, flute, oboe, performerChangingAt("m1", "[3, 4]")),
                                                      u"<instruments>/fermataOfCutRest.mnx");
    ASSERT_TRUE(score);
    EXPECT_EQ(trackContent(score.get(), 0, 0), "72:1/2 rest:1/4 74:1/4");
    const Segment* segment = score->tick2segment(Fraction(1, 2), true, SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    EXPECT_TRUE(segment->findAnnotation(ElementType::FERMATA, 0, 0));
}

TEST_F(Mnx_UnitTests, importKeepsFullMeasureRestThatChangeFallsWithin)
{
    // The flute's full-measure rest has a fermata. The oboe takes over on beat 3 and leaves the voice empty.
    const std::string flute = "{ " + TREBLE + R"("sequences": [ { "content": [], "fullMeasure": { "fermata": {} } } ] })";
    const std::string oboe = measureOf("", TREBLE);
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, flute, oboe, performerChangingAt("m1", "[1, 2]")),
                                                      u"<instruments>/changeInMeasureRest.mnx");
    ASSERT_TRUE(score);
    const Segment* segment = score->firstMeasure()->findSegmentR(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(segment && segment->element(0) && segment->element(0)->isRest());
    EXPECT_TRUE(toRest(segment->element(0))->durationType().isMeasure());
    EXPECT_TRUE(segment->findAnnotation(ElementType::FERMATA, 0, 0));
}

TEST_F(Mnx_UnitTests, importKeepsPartOfFullMeasureRestThatChangeCuts)
{
    // The flute's full-measure rest has a fermata. The oboe takes over on beat 3 and plays on beat 4.
    const std::string flute = "{ " + TREBLE + R"("sequences": [ { "content": [], "fullMeasure": { "fermata": {} } } ] })";
    const std::string oboe = measureOf(restEvent("half") + ", " + restEvent("quarter") + ", " + noteEvent("quarter", "D", 5), TREBLE);
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, flute, oboe, performerChangingAt("m1", "[1, 2]")),
                                                      u"<instruments>/cutMeasureRest.mnx");
    ASSERT_TRUE(score);
    EXPECT_EQ(trackContent(score.get(), 0, 0), "rest:1/2 rest:1/4 74:1/4");
    const Segment* segment = score->firstMeasure()->findSegmentR(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(segment);
    EXPECT_TRUE(segment->findAnnotation(ElementType::FERMATA, 0, 0));
}

TEST_F(Mnx_UnitTests, importDoesNotHideVoiceOfRestoredRest)
{
    // The flute plays the first half of the measure, in voice 2 only. The oboe takes over on beat 3; its voice 1
    // is a quarter rest in the flute's half, then a dotted half rest across the change.
    const std::string flute = "{ " + TREBLE + R"("sequences": [ { "directionHint": "lower", "content": [ )" + noteEvent("half", "D", 5)
                              + ", " + restEvent("half") + " ] } ] }";
    const std::string oboe = measureOf(restEvent("quarter") + R"(, { "duration": { "base": "half", "dots": 1 }, "rest": {} })", TREBLE);
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, flute, oboe, performerChangingAt("m1", "[1, 2]")),
                                                      u"<instruments>/restoredRestVoice.mnx");
    ASSERT_TRUE(score);
    // Voice 1 holds the restored rest, and no full-measure rest under it.
    EXPECT_EQ(trackContent(score.get(), 0, 0), "rest:1/4 rest:3/4");
    for (const Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest); segment;
         segment = segment->next(SegmentType::ChordRest)) {
        const EngravingItem* item = segment->element(0);
        EXPECT_FALSE(item && item->isRest() && toRest(item)->durationType().isMeasure()) << segment->tick().toString().toStdString();
    }
}

TEST_F(Mnx_UnitTests, importKeepsEnclosureOfFullMeasureRestThatChangeCuts)
{
    // The flute's full-measure rest is in parentheses. The oboe takes over on beat 3 and plays on beat 4.
    const std::string flute
        = "{ " + TREBLE
          + R"("sequences": [ { "content": [], "fullMeasure": { "markings": { "enclosure": { "symbol": "parentheses" } } } } ] })";
    const std::string oboe = measureOf(restEvent("half") + ", " + restEvent("quarter") + ", " + noteEvent("quarter", "D", 5), TREBLE);
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, flute, oboe, performerChangingAt("m1", "[1, 2]")),
                                                      u"<instruments>/enclosedMeasureRest.mnx");
    ASSERT_TRUE(score);
    EXPECT_EQ(trackContent(score.get(), 0, 0), "rest:1/2 rest:1/4 74:1/4");
    const Segment* segment = score->firstMeasure()->findSegmentR(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(segment && segment->element(0));
    EXPECT_EQ(toRest(segment->element(0))->parenthesesMode(), ParenthesesMode::BOTH);
}

TEST_F(Mnx_UnitTests, importKeepsFermataOfRestThatAnEarlierRestCovers)
{
    // Both parts have a full-measure rest, and only the oboe's has a fermata. The oboe takes over on beat 3.
    const std::string flute = "{ " + TREBLE + R"("sequences": [ { "content": [], "fullMeasure": {} } ] })";
    const std::string oboe = "{ " + TREBLE + R"("sequences": [ { "content": [], "fullMeasure": { "fermata": {} } } ] })";
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, flute, oboe, performerChangingAt("m1", "[1, 2]")),
                                                      u"<instruments>/coveredFermata.mnx");
    ASSERT_TRUE(score);
    const Segment* segment = score->firstMeasure()->findSegmentR(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(segment && segment->element(0) && segment->element(0)->isRest());
    EXPECT_TRUE(toRest(segment->element(0))->durationType().isMeasure());
    EXPECT_TRUE(segment->findAnnotation(ElementType::FERMATA, 0, 0));
}

TEST_F(Mnx_UnitTests, importKeepsVoiceOfTextOnRestoredRest)
{
    // The oboe takes over on beat 3. Its lower voice is only a whole rest, which crosses the change, and an
    // expression on beat 3 applies to that voice.
    const std::string flute = measureOf(quarterEvents("C", 5, 2) + ", " + restEvent("half"), TREBLE);
    const std::string oboe = "{ " + TREBLE
                             +
                             R"("sequences": [
        { "voice": "up", "directionHint": "upper", "content": [ { "type": "space", "duration": [1, 2] }, )"
                             + quarterEvents("D", 5,
                                             2) + R"( ] },
        { "voice": "low", "directionHint": "lower", "content": [ )" + restEvent("whole")
                             +
                             R"( ] } ],
        "text": [ { "type": "expression", "voice": "low", "position": { "fraction": [1, 2] }, "text": [ { "text": "solo" } ] } ] })";
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, flute, oboe, performerChangingAt("m1", "[1, 2]")),
                                                      u"<instruments>/textOnRestoredRest.mnx");
    ASSERT_TRUE(score);
    const auto expressions = textsAt<Expression>(score.get(), Fraction(1, 2));
    ASSERT_EQ(expressions.size(), size_t(1));
    EXPECT_EQ(expressions[0]->voiceAssignment(), VoiceAssignment::CURRENT_VOICE_ONLY);
    EXPECT_EQ(expressions[0]->voice(), voice_idx_t(1));
}

TEST_F(Mnx_UnitTests, importKeepsEachPlayedStretchOfRest)
{
    // The flute's whole rest has a fermata. The oboe plays on beat 2, and the flute is back from beat 3.
    const std::string performer
        =
            R"(, "performers": [ { "name": "Player", "parts": [ "fl", "ob" ], "instrumentChanges": [
        { "part": "fl", "location": { "measure": "m1", "position": { "fraction": [0, 1] } } },
        { "part": "ob", "location": { "measure": "m1", "position": { "fraction": [1, 4] } } },
        { "part": "fl", "location": { "measure": "m1", "position": { "fraction": [1, 2] } } } ] } ])";
    const std::string flute = measureOf(R"({ "duration": { "base": "whole" }, "rest": {}, "fermata": {} })", TREBLE);
    const std::string oboe = measureOf(restEvent("quarter") + ", " + noteEvent("quarter", "D", 5) + ", " + restEvent("half"), TREBLE);
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, flute, oboe, performer), u"<instruments>/restAcrossTwoChanges.mnx");
    ASSERT_TRUE(score);
    EXPECT_EQ(trackContent(score.get(), 0, 0), "rest:1/4 74:1/4 rest:1/2");
    const Segment* segment = score->firstMeasure()->findSegmentR(SegmentType::ChordRest, Fraction(1, 2));
    ASSERT_TRUE(segment);
    EXPECT_TRUE(segment->findAnnotation(ElementType::FERMATA, 0, 0));
}

TEST_F(Mnx_UnitTests, importCutsHairpinAtInstrumentChange)
{
    // This is not valid MNX, but import checks only the schema. The flute's hairpin runs past the change
    // at the start of measure 2.
    const std::string hairpin
        =
            R"("dynamics": [ { "type": "gradual", "wedgeType": "increasing", "position": { "fraction": [0, 1] },
        "end": { "measure": "m2", "position": { "fraction": [1, 2] } } } ], )";
    const std::string flute = measureOf(quarterEvents("C", 5, 4), TREBLE + hairpin) + ", " + restMeasure();
    const std::string oboe = restMeasure(TREBLE) + ", " + measureOf(quarterEvents("D", 5, 4));
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(2, flute, oboe, performerChangingAt("m2", "[0, 1]")),
                                                      u"<instruments>/hairpinPastChange.mnx");
    ASSERT_TRUE(score);
    std::vector<const Hairpin*> hairpins;
    for (const auto& [tick, spanner] : score->spanner()) {
        if (spanner->isHairpin()) {
            hairpins.push_back(toHairpin(spanner));
        }
    }
    ASSERT_EQ(hairpins.size(), size_t(1));
    EXPECT_EQ(hairpins[0]->tick(), Fraction(0, 1));
    EXPECT_EQ(hairpins[0]->tick2(), Fraction(1, 1));
}

TEST_F(Mnx_UnitTests, importSkipsMusicOfInactivePart)
{
    // This is not valid MNX, but import checks only the schema. Both parts have notes everywhere, and the
    // oboe has a dynamic, a text, a beam and a tuplet before it is played.
    const std::string eighths
        =
            R"({ "duration": { "base": "eighth" }, "id": "e1", "notes": [ { "pitch": { "octave": 5, "step": "D" } } ] },
        { "duration": { "base": "eighth" }, "id": "e2", "notes": [ { "pitch": { "octave": 5, "step": "D" } } ] })";
    const std::string triplet
        =
            R"({ "type": "tuplet", "outer": { "multiple": 2, "duration": { "base": "eighth" } },
        "inner": { "multiple": 3, "duration": { "base": "eighth" } }, "content": [ )" + noteEvent("eighth", "D", 5) + ", "
            + noteEvent("eighth", "D", 5) + ", " + noteEvent("eighth", "D", 5) + " ] }";
    const std::string markings
        =
            R"("beams": [ { "events": [ "e1", "e2" ] } ],
        "dynamics": [ { "type": "immediate", "value": "f", "position": { "fraction": [0, 1] } } ],
        "text": [ { "type": "general", "text": [ { "text": "solo" } ], "position": { "fraction": [0, 1] } } ], )";
    const std::string flute = measureOf(quarterEvents("C", 5, 4), TREBLE) + ", " + measureOf(quarterEvents("C", 5, 4));
    const std::string oboe = measureOf(eighths + ", " + triplet + ", " + noteEvent("half", "D", 5), TREBLE + markings) + ", "
                             + measureOf(noteEvent("half", "D", 5) + ", " + quarterEvents("D", 5, 2));
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(2, flute, oboe, performerChangingAt("m2", "[1, 4]")),
                                                      u"<instruments>/inactiveNotes.mnx");
    ASSERT_TRUE(score);
    expectInstruments(score.get(), { { Fraction(0, 1), u"Flute" }, { Fraction(5, 4), u"Oboe" } });
    EXPECT_EQ(trackContent(score.get(), 0, 0), "72:1/4 72:1/4 72:1/4 72:1/4");
    // The oboe's half note starts before the change, so it is skipped as a whole.
    EXPECT_EQ(trackContent(score.get(), 1, 0), "72:1/4 rest:1/4 74:1/4 74:1/4");
    for (const Segment* segment = score->firstSegment(SegmentType::ChordRest); segment; segment = segment->next1(SegmentType::ChordRest)) {
        EXPECT_FALSE(segment->findAnnotation(ElementType::DYNAMIC, 0, 3));
        EXPECT_FALSE(segment->findAnnotation(ElementType::STAFF_TEXT, 0, 3));
    }
    EXPECT_TRUE(score->sanityCheck());
}

TEST_F(Mnx_UnitTests, importPutsMarkingsOnNoteLessThanATickAway)
{
    // The notes are at 0, 1/12, 1/6 and 1/4. 341/4096 and 683/4096 are less than half a tick from two of them, and
    // 1/5 is not near any.
    const std::string notes = tupletItem("quarter", 1, R"({ "base": "eighth" })", 3,
                                         { noteEvent("eighth", "C", 5), noteEvent("eighth", "D", 5), noteEvent("eighth", "E", 5) })
                              + ", " + quarterEvents("C", 5, 3);
    const std::string markings
        =
            R"("dynamics": [
        { "type": "immediate", "value": "f", "position": { "fraction": [683, 4096] } },
        { "type": "immediate", "value": "p", "position": { "fraction": [1, 5] } },
        { "type": "gradual", "wedgeType": "increasing", "position": { "fraction": [341, 4096] },
          "end": { "measure": "m1", "position": { "fraction": [683, 4096] } } } ],
        "text": [ { "type": "general", "text": [ { "text": "solo" } ], "position": { "fraction": [341, 4096] } } ], )";
    std::unique_ptr<MasterScore> score = scoreFromMnx(twoPartMnx(1, measureOf(notes, TREBLE + markings), restMeasure(TREBLE), {}),
                                                      u"<positions>/nearNotes.mnx");
    ASSERT_TRUE(score);
    EXPECT_EQ(textsAt<Dynamic>(score.get(), Fraction(1, 6)).size(), size_t(1));
    EXPECT_EQ(textsAt<Dynamic>(score.get(), Fraction(1, 5)).size(), size_t(1));
    EXPECT_EQ(textsAt<StaffText>(score.get(), Fraction(1, 12)).size(), size_t(1));

    std::vector<const Hairpin*> hairpins;
    for (const auto& [tick, spanner] : score->spanner()) {
        if (spanner->isHairpin()) {
            hairpins.push_back(toHairpin(spanner));
        }
    }
    ASSERT_EQ(hairpins.size(), size_t(1));
    EXPECT_EQ(hairpins[0]->tick(), Fraction(1, 12));
    EXPECT_EQ(hairpins[0]->tick2(), Fraction(1, 6));

    const Measure* measure = score->firstMeasure();
    for (const Segment* segment = measure->first(SegmentType::Duration); segment; segment = segment->next(SegmentType::Duration)) {
        EXPECT_GT(segment->ticks().ticks(), 0) << "at " << segment->rtick().toString().toStdString();
    }
}
