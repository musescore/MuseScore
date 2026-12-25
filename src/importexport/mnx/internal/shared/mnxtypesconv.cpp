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
#include <algorithm>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "engraving/dom/clef.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/note.h"
#include "engraving/dom/noteval.h"
#include "engraving/dom/ottava.h"
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/utils.h"
#include "engraving/editing/transpose.h"
#include "engraving/types/symnames.h"
#include "engraving/types/typesconv.h"
#include "framework/global/containers.h"

#include "mnxtypesconv.h"

using namespace mu::engraving;

namespace mu::iex::mnxio {
namespace {
const std::unordered_map<mnx::Placement, ArticulationAnchor> articulationAnchorTable = {
    { mnx::Placement::Auto,       ArticulationAnchor::AUTO },
    { mnx::Placement::Below,      ArticulationAnchor::BOTTOM },
    { mnx::Placement::Above,      ArticulationAnchor::TOP },
};
} // namespace

ArticulationAnchor toMuseScoreArticulationAnchor(mnx::Placement placement)
{
    return muse::value(articulationAnchorTable, placement, ArticulationAnchor::AUTO);
}

mnx::Placement toMnxPlacement(ArticulationAnchor anchor)
{
    return muse::key(articulationAnchorTable, anchor, mnx::Placement::Auto);
}

mnx::Placement toMnxPlacement(DirectionV direction)
{
    switch (direction) {
    case DirectionV::UP:   return mnx::Placement::Above;
    case DirectionV::DOWN: return mnx::Placement::Below;
    case DirectionV::AUTO: break;
    }
    return mnx::Placement::Auto;
}

DirectionV toMuseScoreDirectionV(mnx::Placement placement)
{
    switch (placement) {
    case mnx::Placement::Above: return DirectionV::UP;
    case mnx::Placement::Below: return DirectionV::DOWN;
    case mnx::Placement::Auto:  break;
    }
    return DirectionV::AUTO;
}

mnx::Placement toMnxPlacement(PlacementV placement)
{
    switch (placement) {
    case PlacementV::ABOVE: return mnx::Placement::Above;
    case PlacementV::BELOW: return mnx::Placement::Below;
    }
    ASSERT_X("invalid placement value");
    return mnx::Placement::Auto;
}

namespace {
const std::unordered_map<mnx::BarlineType, BarLineType> barLineTypeTable = {
    { mnx::BarlineType::Regular,    BarLineType::NORMAL },
    { mnx::BarlineType::Dashed,     BarLineType::DASHED },
    { mnx::BarlineType::Dotted,     BarLineType::DOTTED },
    { mnx::BarlineType::Double,     BarLineType::DOUBLE },
    { mnx::BarlineType::Final,      BarLineType::END },
    { mnx::BarlineType::Heavy,      BarLineType::HEAVY },
    { mnx::BarlineType::HeavyHeavy, BarLineType::DOUBLE_HEAVY },
    { mnx::BarlineType::HeavyLight, BarLineType::REVERSE_END },
};
} // namespace

BarLineType toMuseScoreBarLineType(mnx::BarlineType blt)
{
    return muse::value(barLineTypeTable, blt, BarLineType::NORMAL);
}

mnx::BarlineType toMnxBarLineType(BarLineType blt)
{
    return muse::key(barLineTypeTable, blt, mnx::BarlineType::Regular);
}

std::optional<mnx::TimeSignatureDisplay> toMnxTimeSignatureDisplay(TimeSigType type)
{
    switch (type) {
    case TimeSigType::NORMAL:
        return std::nullopt;
    case TimeSigType::FOUR_FOUR:
        return mnx::TimeSignatureDisplay::Common;
    case TimeSigType::ALLA_BREVE:
        return mnx::TimeSignatureDisplay::Cut;
    case TimeSigType::CUT_BACH:
    case TimeSigType::CUT_TRIPLE:
        // MNX has no encoding for these glyphs. Exporting them as Cut would silently
        // substitute timeSigCutCommon for timeSigCut2/timeSigCut3 on the way back in,
        // so omit the display and keep the numeric time signature instead.
        LOGW() << "MNX has no time signature glyph for " << int(type) << "; exporting numbers only.";
        return std::nullopt;
    }
    return std::nullopt;
}

TimeSigType toMuseScoreTimeSigType(std::optional<mnx::TimeSignatureDisplay> display)
{
    if (!display) {
        return TimeSigType::NORMAL;
    }
    switch (display.value()) {
    case mnx::TimeSignatureDisplay::Common: return TimeSigType::FOUR_FOUR;
    case mnx::TimeSignatureDisplay::Cut: return TimeSigType::ALLA_BREVE;
    }
    return TimeSigType::NORMAL;
}

std::optional<mnx::TimeSignatureUnit> toMnxTimeSignatureUnit(int denominator)
{
    static const std::unordered_map<int, std::optional<mnx::TimeSignatureUnit> > units = {
        { 1, mnx::TimeSignatureUnit::Whole },
        { 2, mnx::TimeSignatureUnit::Half },
        { 4, mnx::TimeSignatureUnit::Quarter },
        { 8, mnx::TimeSignatureUnit::Eighth },
        { 16, mnx::TimeSignatureUnit::Value16th },
        { 32, mnx::TimeSignatureUnit::Value32nd },
        { 64, mnx::TimeSignatureUnit::Value64th },
        { 128, mnx::TimeSignatureUnit::Value128th },
    };
    return muse::value(units, denominator, std::nullopt);
}

std::optional<mnx::part::Clef::Required> toMnxClef(ClefType clefType)
{
    using Required = mnx::part::Clef::Required;
    using ClefSign = mnx::ClefSign;
    using OttavaAmountOrZero = mnx::OttavaAmountOrZero;

    ClefSign sign{};
    OttavaAmountOrZero octave = OttavaAmountOrZero::NoTransposition;

    switch (clefType) {
    case ClefType::G:
    case ClefType::G_1:
        sign = ClefSign::GClef;
        break;
    case ClefType::G8_VB:
    case ClefType::G8_VB_O:
    case ClefType::G8_VB_P:
    case ClefType::G8_VB_C:
        sign = ClefSign::GClef;
        octave = OttavaAmountOrZero::OctaveDown;
        break;
    case ClefType::G8_VA:
        sign = ClefSign::GClef;
        octave = OttavaAmountOrZero::OctaveUp;
        break;
    case ClefType::G15_MB:
        sign = ClefSign::GClef;
        octave = OttavaAmountOrZero::TwoOctavesDown;
        break;
    case ClefType::G15_MA:
        sign = ClefSign::GClef;
        octave = OttavaAmountOrZero::TwoOctavesUp;
        break;
    case ClefType::F:
    case ClefType::F_B:
    case ClefType::F_C:
    case ClefType::F_F18C:
    case ClefType::F_19C:
        sign = ClefSign::FClef;
        break;
    case ClefType::F8_VB:
        sign = ClefSign::FClef;
        octave = OttavaAmountOrZero::OctaveDown;
        break;
    case ClefType::F_8VA:
        sign = ClefSign::FClef;
        octave = OttavaAmountOrZero::OctaveUp;
        break;
    case ClefType::F15_MB:
        sign = ClefSign::FClef;
        octave = OttavaAmountOrZero::TwoOctavesDown;
        break;
    case ClefType::F_15MA:
        sign = ClefSign::FClef;
        octave = OttavaAmountOrZero::TwoOctavesUp;
        break;
    case ClefType::C1:
    case ClefType::C2:
    case ClefType::C3:
    case ClefType::C4:
    case ClefType::C5:
    case ClefType::C_19C:
    case ClefType::C1_F18C:
    case ClefType::C3_F18C:
    case ClefType::C4_F18C:
    case ClefType::C1_F20C:
    case ClefType::C3_F20C:
    case ClefType::C4_F20C:
        sign = ClefSign::CClef;
        break;
    case ClefType::C4_8VB:
        sign = ClefSign::CClef;
        octave = OttavaAmountOrZero::OctaveDown;
        break;
    case ClefType::PERC:
    case ClefType::PERC2:
        // A percussion clef sits centered on the staff whatever line MuseScore anchors it to.
        return Required { ClefSign::PercussionClef, 0, octave };
    case ClefType::INVALID:
    case ClefType::TAB:
    case ClefType::TAB4:
    case ClefType::TAB_SERIF:
    case ClefType::TAB4_SERIF:
    case ClefType::MAX:
        return std::nullopt;
    }

    const int staffPosition = (ClefInfo::line(clefType) - 3) * 2;
    return Required { sign, staffPosition, octave };
}

std::optional<std::string> toMnxClefGlyph(ClefType clefType)
{
    // MNX names no default glyph for a percussion clef, so the glyph says which of SMuFL's forms it is.
    if (clefType == ClefType::PERC || clefType == ClefType::PERC2) {
        return std::string(SymNames::nameForSymId(ClefInfo::symId(clefType)).ascii());
    }
    return std::nullopt;
}

std::optional<mnx::sequence::Pitch::Required> toMnxPitch(const Note* note)
{
    IF_ASSERT_FAILED(note) {
        return std::nullopt;
    }
    return toMnxPitch(note, note->tick());
}

std::optional<mnx::sequence::Pitch::Required> toMnxPitch(const Note* note, const Fraction& clefTick)
{
    IF_ASSERT_FAILED(note) {
        return std::nullopt;
    }

    const Staff* staff = note->staff();
    const ClefType clefType = staff->clef(clefTick);

    if (clefType == ClefType::PERC || clefType == ClefType::PERC2 || staff->isTabStaff(clefTick)) {
        /// @todo handle tab when MNX supports it
        /// @todo percussion notes will convert to kitNotes (probably elsewhere)
        return std::nullopt;
    }

    // MNX: export CONCERT pitch.
    // In MuseScore, note->tpc1() represents the concert spelling.
    const int concertTpc = note->tpc1();
    const int step  = tpc2step(concertTpc);
    const int alter = tpc2alterByKey(concertTpc, Key::C);

    // Use concert MIDI pitch as the base for octave computation.
    // (Applying instrument->transpose() here tends to double-count transposition.)
    const int basePitch = note->pitch();
    int octave = (basePitch - alter) / PITCH_DELTA_OCTAVE - 1;

    // Correct for ottava lines: ppitch - pitch in semitones.
    // Convert to octave units, clamp to [-3, +3] (8va/15ma/22ma).
    const int pitchDelta = note->ppitch() - note->pitch();
    if ((pitchDelta % PITCH_DELTA_OCTAVE) == 0) {
        int octaveShift = pitchDelta / PITCH_DELTA_OCTAVE;
        octaveShift = std::clamp(octaveShift, -3, 3);
        octave += octaveShift;
    } else {
        LOGW() << "Ignored non-octave playback displacement when computing MNX pitch: "
               << "tick=" << note->tick().ticks()
               << ", pitch=" << note->pitch()
               << ", ppitch=" << note->ppitch()
               << ", delta=" << pitchDelta
               << " (not a multiple of " << PITCH_DELTA_OCTAVE << " semitones).";
    }

    return mnx::sequence::Pitch::make(static_cast<mnx::NoteStep>(step), octave, alter);
}

BeamMode toMuseScoreBeamMode(int lowestBeamStart)
{
    static const std::unordered_map<int, BeamMode> beamModeTable = {
        { 0,    BeamMode::MID },
        { 1,    BeamMode::BEGIN },
        { 2,    BeamMode::BEGIN16 },
        { 3,    BeamMode::BEGIN32 },
        // MNX can go arbitrarily higher but MuseScore currently cannot
    };
    return muse::value(beamModeTable, lowestBeamStart, BeamMode::MID);
}

namespace {
const std::unordered_map<mnx::LayoutSymbol, BracketType> layoutSymbolTable = {
    { mnx::LayoutSymbol::NoSymbol,   BracketType::NO_BRACKET },
    { mnx::LayoutSymbol::Brace,      BracketType::BRACE },
    { mnx::LayoutSymbol::Bracket,    BracketType::NORMAL },
    { mnx::LayoutSymbol::Square,     BracketType::SQUARE },
};
} // namespace

BracketType toMuseScoreBracketType(mnx::LayoutSymbol lys)
{
    return muse::value(layoutSymbolTable, lys, BracketType::NO_BRACKET);
}

mnx::LayoutSymbol toMnxLayoutSymbol(BracketType bracketType)
{
    return muse::key(layoutSymbolTable, bracketType, mnx::LayoutSymbol::NoSymbol);
}

namespace {
const std::unordered_map<mnx::BreathMarkSymbol, SymId> breathMarkTable = {
    { mnx::BreathMarkSymbol::Comma,     SymId::breathMarkComma },
    { mnx::BreathMarkSymbol::Tick,      SymId::breathMarkTick },
    { mnx::BreathMarkSymbol::Upbow,     SymId::breathMarkUpbow },
    { mnx::BreathMarkSymbol::Salzedo,   SymId::breathMarkSalzedo },
};
} // namespace

SymId toMuseScoreBreathMarkSym(mnx::BreathMarkSymbol brSym)
{
    // Auto has no direct MuseScore glyph; preserve the historical default.
    if (brSym == mnx::BreathMarkSymbol::Auto) {
        return SymId::breathMarkComma;
    }
    return muse::value(breathMarkTable, brSym, SymId::breathMarkComma);
}

mnx::BreathMarkSymbol toMnxBreathMarkSym(SymId sym)
{
    return muse::key(breathMarkTable, sym, mnx::BreathMarkSymbol::Auto);
}

SymId toMuseScoreCaesuraSym(mnx::CaesuraShape shape, unsigned marks)
{
    // MuseScore has a single-stroke glyph only for the normal shape; the other shapes keep their
    // own glyph whatever the stroke count.
    switch (shape) {
    case mnx::CaesuraShape::Normal: return marks == 1 ? SymId::caesuraSingleStroke : SymId::caesura;
    case mnx::CaesuraShape::Curved: return SymId::caesuraCurved;
    case mnx::CaesuraShape::Short:  return SymId::caesuraShort;
    case mnx::CaesuraShape::Thick:  return SymId::caesuraThick;
    }
    return SymId::caesura;
}

MnxCaesura toMnxCaesura(SymId sym)
{
    switch (sym) {
    case SymId::caesuraSingleStroke: return { mnx::CaesuraShape::Normal, 1 };
    case SymId::caesuraCurved:       return { mnx::CaesuraShape::Curved, 2 };
    case SymId::caesuraShort:        return { mnx::CaesuraShape::Short, 2 };
    case SymId::caesuraThick:        return { mnx::CaesuraShape::Thick, 2 };
    default:                         break;
    }
    return { mnx::CaesuraShape::Normal, 2 };
}

MnxDynamicMapping toMnxDynamicType(DynamicType type)
{
    using Prefix = mnx::DynamicPrefix;
    using Suffix = mnx::DynamicSuffix;
    using Value = mnx::DynamicValue;

    MnxDynamicMapping result;

    // Accents spell themselves out as accentPrefix + value + accentSuffix + residualValue,
    // so `value` is the initial attack and `residualValue` is what remains after it.
    auto accent = [&](Prefix prefix, Value value, Suffix suffix, std::optional<Value> residual = std::nullopt) {
        result.isAccent = true;
        result.accentPrefix = prefix;
        result.accentSuffix = suffix;
        result.value = value;
        result.residualValue = residual;
    };

    switch (type) {
    case DynamicType::PPPPPP:
        result.value = Value::pppppp;
        break;
    case DynamicType::PPPPP:
        result.value = Value::ppppp;
        break;
    case DynamicType::PPPP:
        result.value = Value::pppp;
        break;
    case DynamicType::PPP:
        result.value = Value::ppp;
        break;
    case DynamicType::PP:
        result.value = Value::pp;
        break;
    case DynamicType::P:
        result.value = Value::p;
        break;
    case DynamicType::MP:
        result.value = Value::mp;
        break;
    case DynamicType::MF:
        result.value = Value::mf;
        break;
    case DynamicType::F:
        result.value = Value::f;
        break;
    case DynamicType::FF:
        result.value = Value::ff;
        break;
    case DynamicType::FFF:
        result.value = Value::fff;
        break;
    case DynamicType::FFFF:
        result.value = Value::ffff;
        break;
    case DynamicType::FFFFF:
        result.value = Value::fffff;
        break;
    case DynamicType::FFFFFF:
        result.value = Value::ffffff;
        break;
    case DynamicType::N:
        result.value = Value::n;
        break;
    // FP and PF carry no accent letters, but residualValue is only available on an accent,
    // so that is the only MNX dynamic type able to express them.
    case DynamicType::FP:
        accent(Prefix::None, Value::f, Suffix::None, Value::p);
        break;
    case DynamicType::PF:
        accent(Prefix::None, Value::p, Suffix::None, Value::f);
        break;
    case DynamicType::SF:
        accent(Prefix::s, Value::f, Suffix::None);
        break;
    case DynamicType::SFZ:
        accent(Prefix::s, Value::f, Suffix::z);
        break;
    case DynamicType::FZ:
        accent(Prefix::None, Value::f, Suffix::z);
        break;
    case DynamicType::RF:
        accent(Prefix::r, Value::f, Suffix::None);
        break;
    case DynamicType::RFZ:
        accent(Prefix::r, Value::f, Suffix::z);
        break;
    case DynamicType::SFF:
        accent(Prefix::s, Value::ff, Suffix::None);
        break;
    case DynamicType::SFFZ:
        accent(Prefix::s, Value::ff, Suffix::z);
        break;
    case DynamicType::SFFF:
        accent(Prefix::s, Value::fff, Suffix::None);
        break;
    case DynamicType::SFFFZ:
        accent(Prefix::s, Value::fff, Suffix::z);
        break;
    case DynamicType::SFP:
        accent(Prefix::s, Value::f, Suffix::None, Value::p);
        break;
    case DynamicType::SFPP:
        accent(Prefix::s, Value::f, Suffix::None, Value::pp);
        break;
    // These have no MNX equivalent. The caller falls back to exporting the glyphs.
    case DynamicType::OTHER:
    case DynamicType::M:
    case DynamicType::R:
    case DynamicType::S:
    case DynamicType::Z:
    case DynamicType::LAST:
        break;
    }

    return result;
}

namespace {
// Maps each SMuFL dynamic glyph to the letters it spells, derived from MuseScore's own
// DynamicType table so that ligatures such as dynamicFFF decompose to "fff" without a
// second table to maintain. Several types share a glyph -- SymId::dynamicSforzando belongs
// to both S ("s") and SF ("sf") -- and the glyph on its own renders the shortest of them,
// so the shortest spelling wins. This is also why TConv::dynamicType(SymId) cannot be used
// here: it returns whichever type the table lists first.
const std::unordered_map<SymId, std::string>& dynamicGlyphLetters()
{
    static const std::unordered_map<SymId, std::string> letters = []() {
        std::unordered_map<SymId, std::string> result;
        for (int index = 0; index < int(DynamicType::LAST); index++) {
            const DynamicType type = DynamicType(index);
            const SymId symId = TConv::symId(type);
            if (symId == SymId::noSym) {
                continue;
            }
            const std::string spelling = TConv::toXml(type).ascii();
            const auto existing = result.find(symId);
            if (existing == result.end() || spelling.size() < existing->second.size()) {
                result[symId] = spelling;
            }
        }
        return result;
    }();
    return letters;
}

// Consumes the longest dynamic value spelled at pos, e.g. "ffff" rather than "f".
std::optional<mnx::DynamicValue> takeDynamicValue(const std::string& letters, size_t& pos)
{
    std::optional<mnx::DynamicValue> result;
    size_t bestEnd = pos;
    for (const auto& [value, spelling] : mnx::EnumStringMapping<mnx::DynamicValue>::enumToString()) {
        const size_t end = pos + spelling.size();
        if (end > bestEnd && letters.compare(pos, spelling.size(), spelling) == 0) {
            bestEnd = end;
            result = value;
        }
    }
    pos = bestEnd;
    return result;
}
} // namespace

std::optional<MnxDynamicMapping> toMnxDynamicFromLetters(const std::string& dynamicLetters)
{
    // MNX spells a dynamic as accentPrefix + value + accentSuffix + residualValue. Reading the
    // affixes a character at a time is only unambiguous because no DynamicValue spells itself
    // with s, r, or z -- every one of them is a run of p, m, f, or n -- so a peek here can never
    // consume a letter that belongs to the value that follows.
    MnxDynamicMapping mapping;
    size_t pos = 0;
    if (pos < dynamicLetters.size() && (dynamicLetters[pos] == 's' || dynamicLetters[pos] == 'r')) {
        mapping.accentPrefix = dynamicLetters[pos] == 's' ? mnx::DynamicPrefix::s : mnx::DynamicPrefix::r;
        pos++;
    }
    mapping.value = takeDynamicValue(dynamicLetters, pos);
    if (!mapping.value) {
        return std::nullopt; // no sounding level, so MNX has nothing to anchor the dynamic to
    }
    if (pos < dynamicLetters.size() && dynamicLetters[pos] == 'z') {
        mapping.accentSuffix = mnx::DynamicSuffix::z;
        pos++;
    }
    if (pos < dynamicLetters.size()) {
        mapping.residualValue = takeDynamicValue(dynamicLetters, pos);
        if (!mapping.residualValue) {
            return std::nullopt;
        }
    }
    if (pos != dynamicLetters.size()) {
        return std::nullopt; // trailing letters we cannot account for
    }

    mapping.isAccent = mapping.accentPrefix != mnx::DynamicPrefix::None
                       || mapping.accentSuffix != mnx::DynamicSuffix::None
                       || mapping.residualValue.has_value();
    return mapping;
}

std::optional<MnxDynamicMapping> toMnxDynamicFromSymIds(const std::vector<engraving::SymId>& symIds)
{
    if (symIds.empty()) {
        return std::nullopt;
    }

    std::string letters;
    for (const SymId symId : symIds) {
        const auto it = dynamicGlyphLetters().find(symId);
        if (it == dynamicGlyphLetters().end()) {
            return std::nullopt; // not a dynamic spelling
        }
        letters += it->second;
    }

    return toMnxDynamicFromLetters(letters);
}

std::optional<DynamicType> toMuseScoreDynamicType(const MnxDynamicMapping& mapping)
{
    if (!mapping.value) {
        return std::nullopt;
    }
    // Search the forward table rather than keeping a second one that could drift from it.
    // Every DynamicType maps to a distinct combination, so the first match is the only one.
    for (int index = 0; index < int(DynamicType::LAST); index++) {
        const DynamicType type = DynamicType(index);
        const MnxDynamicMapping candidate = toMnxDynamicType(type);
        if (!candidate.value || candidate.value != mapping.value
            || candidate.residualValue != mapping.residualValue
            || candidate.isAccent != mapping.isAccent) {
            continue;
        }
        // The affixes only distinguish accents; they are meaningless otherwise.
        if (!candidate.isAccent
            || (candidate.accentPrefix == mapping.accentPrefix && candidate.accentSuffix == mapping.accentSuffix)) {
            return type;
        }
    }
    return std::nullopt;
}

std::vector<std::string> toMuseScoreDynamicGlyphNames(mnx::DynamicValue value)
{
    // Every MNX dynamic value is a run of p/m/f/n, so the SMuFL glyphs follow from the
    // characters of its JSON representation.
    static const std::unordered_map<char, std::string> glyphNames = {
        { 'p', "dynamicPiano" },
        { 'm', "dynamicMezzo" },
        { 'f', "dynamicForte" },
        { 'n', "dynamicNiente" },
    };

    const auto& valueNames = mnx::EnumStringMapping<mnx::DynamicValue>::enumToString();
    std::vector<std::string> result;
    for (const char ch : muse::value(valueNames, value, std::string {})) {
        const std::string glyphName = muse::value(glyphNames, ch, std::string {});
        IF_ASSERT_FAILED(!glyphName.empty()) {
            continue;
        }
        result.push_back(glyphName);
    }
    return result;
}

std::string toMuseScoreDynamicGlyphName(mnx::DynamicPrefix prefix)
{
    switch (prefix) {
    case mnx::DynamicPrefix::None: return {};
    case mnx::DynamicPrefix::r: return "dynamicRinforzando";
    case mnx::DynamicPrefix::s: return "dynamicSforzando";
    }
    return {};
}

std::string toMuseScoreDynamicGlyphName(mnx::DynamicSuffix suffix)
{
    switch (suffix) {
    case mnx::DynamicSuffix::None: return {};
    case mnx::DynamicSuffix::z: return "dynamicZ";
    }
    return {};
}

namespace {
const std::unordered_map<mnx::NoteValueBase, DurationType> duraTypeTable = {
    { mnx::NoteValueBase::Note4096th,   DurationType::V_INVALID },
    { mnx::NoteValueBase::Note2048th,   DurationType::V_INVALID },
    { mnx::NoteValueBase::Note1024th,   DurationType::V_1024TH },
    { mnx::NoteValueBase::Note512th,    DurationType::V_512TH },
    { mnx::NoteValueBase::Note256th,    DurationType::V_256TH },
    { mnx::NoteValueBase::Note128th,    DurationType::V_128TH },
    { mnx::NoteValueBase::Note64th,     DurationType::V_64TH },
    { mnx::NoteValueBase::Note32nd,     DurationType::V_32ND },
    { mnx::NoteValueBase::Note16th,     DurationType::V_16TH },
    { mnx::NoteValueBase::Eighth,       DurationType::V_EIGHTH },
    { mnx::NoteValueBase::Quarter,      DurationType::V_QUARTER },
    { mnx::NoteValueBase::Half,         DurationType::V_HALF },
    { mnx::NoteValueBase::Whole,        DurationType::V_WHOLE },
    { mnx::NoteValueBase::Breve,        DurationType::V_BREVE },
    { mnx::NoteValueBase::Longa,        DurationType::V_LONG },
    { mnx::NoteValueBase::Maxima,       DurationType::V_INVALID },
    { mnx::NoteValueBase::DuplexMaxima, DurationType::V_INVALID },
};
} // namespace

DurationType toMuseScoreDurationType(mnx::NoteValueBase nvb)
{
    return muse::value(duraTypeTable, nvb, DurationType::V_INVALID);
}

TDuration toMuseScoreDuration(mnx::NoteValue nv)
{
    if (nv.dots() > MAX_DOTS) {
        return TDuration(); // invalid
    }
    return TDuration(DurationTypeWithDots(toMuseScoreDurationType(nv.base()), nv.dots()));
}

std::optional<mnx::NoteValue::Required> toMnxNoteValue(const TDuration& duration)
{
    const auto base = muse::key(duraTypeTable, duration.type(), std::optional<mnx::NoteValueBase> {});
    if (!base) {
        return std::nullopt;
    }

    return mnx::NoteValue::make(*base, static_cast<unsigned>(duration.dots()));
}

namespace {
const std::unordered_map<mnx::FermataSymbol, SymId> symIdToFermataSym {
    { mnx::FermataSymbol::Normal,       SymId::fermataAbove },
    { mnx::FermataSymbol::Angled,       SymId::fermataShortAbove },
    { mnx::FermataSymbol::Square,       SymId::fermataLongAbove },
    { mnx::FermataSymbol::DoubleAngled, SymId::fermataVeryShortAbove },
    { mnx::FermataSymbol::DoubleSquare, SymId::fermataVeryLongAbove },
    { mnx::FermataSymbol::DoubleDot,    SymId::fermataLongHenzeAbove },
    { mnx::FermataSymbol::HalfCurve,    SymId::fermataShortHenzeAbove },
    { mnx::FermataSymbol::Curlew,       SymId::curlewSign },
};
} // namespace

SymId toMuseScoreFermataSymId(const mnx::FermataSymbol fermataSymbol)
{
    return muse::value(symIdToFermataSym, fermataSymbol, SymId::fermataAbove);
}

namespace {
const std::unordered_map<FermataType, mnx::FermataDuration> fermataDuraTable {
    { FermataType::Normal,      mnx::FermataDuration::Normal },
    { FermataType::Long,        mnx::FermataDuration::Long },
    { FermataType::LongHenze,   mnx::FermataDuration::Long },
    { FermataType::Short,       mnx::FermataDuration::Short },
    { FermataType::ShortHenze,  mnx::FermataDuration::Short },
    { FermataType::VeryLong,    mnx::FermataDuration::VeryLong },
    { FermataType::VeryShort,   mnx::FermataDuration::VeryShort },
};
} // namespace

mnx::FermataDuration toMnxFermataDuration(FermataType fermataType)
{
    return muse::value(fermataDuraTable, fermataType, mnx::FermataDuration::Auto);
}

namespace {
const std::unordered_map<SymId, mnx::FermataSymbol> fermataSymToSymId {
    { SymId::fermataAbove,              mnx::FermataSymbol::Normal },
    { SymId::fermataBelow,              mnx::FermataSymbol::Normal },
    { SymId::fermataShortAbove,         mnx::FermataSymbol::Angled },
    { SymId::fermataShortBelow,         mnx::FermataSymbol::Angled },
    { SymId::fermataLongAbove,          mnx::FermataSymbol::Square, },
    { SymId::fermataLongBelow,          mnx::FermataSymbol::Square, },
    { SymId::fermataVeryShortAbove,     mnx::FermataSymbol::DoubleAngled },
    { SymId::fermataVeryShortBelow,     mnx::FermataSymbol::DoubleAngled },
    { SymId::fermataVeryLongAbove,      mnx::FermataSymbol::DoubleSquare },
    { SymId::fermataVeryLongBelow,      mnx::FermataSymbol::DoubleSquare },
    { SymId::fermataLongHenzeAbove,     mnx::FermataSymbol::DoubleDot },
    { SymId::fermataLongHenzeBelow,     mnx::FermataSymbol::DoubleDot },
    { SymId::fermataShortHenzeAbove,    mnx::FermataSymbol::HalfCurve },
    { SymId::fermataShortHenzeBelow,    mnx::FermataSymbol::HalfCurve },
    { SymId::curlewSign,                mnx::FermataSymbol::Curlew },
};
} // namespace

mnx::FermataSymbol toMnxFermataSymbol(SymId sym)
{
    return muse::value(fermataSymToSymId, sym, mnx::FermataSymbol::Normal);
}

namespace {
const std::unordered_map<mnx::JumpType, JumpType> jumpTable = {
    { mnx::JumpType::DsAlFine,      JumpType::DS_AL_FINE },
    { mnx::JumpType::Segno,         JumpType::DS },
    { mnx::JumpType::Dc,            JumpType::DC },
    { mnx::JumpType::DcAlFine,      JumpType::DC_AL_FINE },
    { mnx::JumpType::DcAlCoda,      JumpType::DC_AL_CODA },
    { mnx::JumpType::DsAlCoda,      JumpType::DS_AL_CODA },
};
} // namespace

JumpType toMuseScoreJumpType(mnx::JumpType jt)
{
    return muse::value(jumpTable, jt, JumpType::USER);
}

std::optional<mnx::JumpType> toMnxJumpType(JumpType jt)
{
    return muse::key(jumpTable, jt, std::optional<mnx::JumpType> {});
}

namespace {
const std::unordered_map<mnx::LyricLineType, LyricsSyllabic> lineTypeTable = {
    { mnx::LyricLineType::Whole,        LyricsSyllabic::SINGLE },
    { mnx::LyricLineType::Start,        LyricsSyllabic::BEGIN },
    { mnx::LyricLineType::Middle,       LyricsSyllabic::MIDDLE },
    { mnx::LyricLineType::End,          LyricsSyllabic::END },
};
} // namespace

LyricsSyllabic toMuseScoreLyricsSyllabic(mnx::LyricLineType llt)
{
    return muse::value(lineTypeTable, llt, LyricsSyllabic::SINGLE);
}

mnx::LyricLineType toMnxLyricLineType(LyricsSyllabic ls)
{
    return muse::key(lineTypeTable, ls, mnx::LyricLineType::Whole);
}

namespace {
const std::unordered_map<mnx::OttavaAmount, OttavaType> ottavaTypeTable = {
    { mnx::OttavaAmount::OctaveDown,       OttavaType::OTTAVA_8VB },
    { mnx::OttavaAmount::OctaveUp,         OttavaType::OTTAVA_8VA },
    { mnx::OttavaAmount::TwoOctavesDown,   OttavaType::OTTAVA_15MB },
    { mnx::OttavaAmount::TwoOctavesUp,     OttavaType::OTTAVA_15MA },
    { mnx::OttavaAmount::ThreeOctavesDown, OttavaType::OTTAVA_22MB },
    { mnx::OttavaAmount::ThreeOctavesUp,   OttavaType::OTTAVA_22MA },
};
} // namespace

OttavaType toMuseScoreOttavaType(mnx::OttavaAmount ottavaAmount)
{
    return muse::value(ottavaTypeTable, ottavaAmount, OttavaType::OTTAVA_8VA);
}

std::optional<mnx::OttavaAmount> toMnxOttavaAmount(OttavaType ottavaType)
{
    return muse::key(ottavaTypeTable, ottavaType, std::optional<mnx::OttavaAmount> {});
}

Fraction toMuseScoreRTick(const mnx::RhythmicPosition& position)
{
    return toMuseScoreFraction(position.fraction());
}

namespace {
const std::unordered_map<int, TremoloType> tremoloTypeTable = {
    { 1,     TremoloType::C8 },
    { 2,     TremoloType::C16 },
    { 3,     TremoloType::C32 },
    { 4,     TremoloType::C64 },
};
} // namespace

TremoloType toMuseScoreTremoloType(int numberOfBeams)
{
    return muse::value(tremoloTypeTable, numberOfBeams, TremoloType::INVALID_TREMOLO);
}

std::optional<int> toMnxTremoloMarks(TremoloType tt)
{
    return muse::key(tremoloTypeTable, tt, std::optional<int> {});
}

namespace {
const std::unordered_map<mnx::LineType, SlurStyleType> slurStyleTable = {
    { mnx::LineType::Dashed,        SlurStyleType::Dashed },
    { mnx::LineType::Dotted,        SlurStyleType::Dotted },
    { mnx::LineType::Solid,         SlurStyleType::Solid },
};
} // namespace

SlurStyleType toMuseScoreSlurStyleType(mnx::LineType lineType)
{
    return muse::value(slurStyleTable, lineType, SlurStyleType::Solid);
}

mnx::LineType toMnxSlurLineType(SlurStyleType sst)
{
    return muse::key(slurStyleTable, sst, mnx::LineType::Solid);
}

DirectionV toMuseScoreSlurTieDirection(mnx::SlurTieSide side)
{
    switch (side) {
    case mnx::SlurTieSide::Up:   return DirectionV::UP;
    case mnx::SlurTieSide::Down: return DirectionV::DOWN;
    case mnx::SlurTieSide::Auto: break;
    }
    return DirectionV::AUTO;
}

namespace {
const std::unordered_map<mnx::AutoYesNo, TupletBracketType> tupletBracketTypeTable = {
    { mnx::AutoYesNo::Auto,     TupletBracketType::AUTO_BRACKET },
    { mnx::AutoYesNo::Yes,      TupletBracketType::SHOW_BRACKET },
    { mnx::AutoYesNo::No,       TupletBracketType::SHOW_NO_BRACKET },
};
} // namespace

TupletBracketType toMuseScoreTupletBracketType(mnx::AutoYesNo bracketOption)
{
    return muse::value(tupletBracketTypeTable, bracketOption, TupletBracketType::AUTO_BRACKET);
}

mnx::AutoYesNo toMnxTupletBracketType(TupletBracketType bracketOption)
{
    return muse::key(tupletBracketTypeTable, bracketOption, mnx::AutoYesNo::Auto);
}

namespace {
const std::unordered_map<mnx::TupletDisplaySetting, TupletNumberType> tupletNumberTypeTable = {
    { mnx::TupletDisplaySetting::Inner,     TupletNumberType::SHOW_NUMBER },
    { mnx::TupletDisplaySetting::NoNumber,  TupletNumberType::NO_TEXT },
    { mnx::TupletDisplaySetting::Both,      TupletNumberType::SHOW_RELATION },
};
} // namespace

TupletNumberType toMuseScoreTupletNumberType(mnx::TupletDisplaySetting numberStyle)
{
    return muse::value(tupletNumberTypeTable, numberStyle, TupletNumberType::SHOW_NUMBER);
}

mnx::TupletDisplaySetting toMnxTupletNumberType(TupletNumberType numberStyle)
{
    return muse::key(tupletNumberTypeTable, numberStyle, mnx::TupletDisplaySetting::Inner);
}

NoteVal toMuseScoreNoteVal(const mnx::sequence::Pitch::Required& pitch, Key key, int octaveShift)
{
    int step = static_cast<int>(pitch.step);
    int alteration = pitch.alter;
    NoteVal nval;
    nval.pitch = 60 /*middle C*/ + (octaveShift + pitch.octave - 4) * PITCH_DELTA_OCTAVE + step2pitch(step) + alteration;
    if (alteration < int(AccidentalVal::MIN) || alteration > int(AccidentalVal::MAX) || !pitchIsValid(nval.pitch)) {
        nval.pitch = clampPitch(nval.pitch);
        nval.tpc1 = pitch2tpc(nval.pitch, key, Prefer::NEAREST);
        LOGW() << "Enharmonically transposing pitch with alteration value out of range.";
    } else {
        nval.tpc1 = step2tpc(step, AccidentalVal(alteration));
    }
    nval.tpc2 = nval.tpc1;
    return nval;
}

ClefType toMuseScoreClefType(const mnx::part::Clef& mnxClef)
{
    using ClefSign = mnx::ClefSign;
    using OttavaAmountOrZero = mnx::OttavaAmountOrZero;

    const auto snapToLine = [](int staffPositionHalfSpaces) -> int {
        // clefTable only supports clefs centered on lines (even half-spaces).
        if (staffPositionHalfSpaces & 1) {
            staffPositionHalfSpaces += (staffPositionHalfSpaces > 0 ? -1 : +1); // snap toward 0
        }
        return staffPositionHalfSpaces;
    };

    const int sp = snapToLine(mnxClef.staffPosition());
    const auto sign = mnxClef.sign();
    const auto octave = mnxClef.octave();

    switch (sign) {
    case ClefSign::GClef:
        // G clef: standard at sp == -2, also supports G_1 at sp == -4
        if (sp == -4) {
            return ClefType::G_1; // best-effort: ignore octave for this placement
        }

        switch (octave) {
        case OttavaAmountOrZero::NoTransposition: return ClefType::G;
        case OttavaAmountOrZero::TwoOctavesDown:  return ClefType::G15_MB;
        case OttavaAmountOrZero::OctaveDown:      return ClefType::G8_VB;
        case OttavaAmountOrZero::OctaveUp:        return ClefType::G8_VA;
        case OttavaAmountOrZero::TwoOctavesUp:    return ClefType::G15_MA;
        default:                                  return ClefType::INVALID;
        }

    case ClefSign::FClef:
        // F clef: supports sp == 0 (F_B line 3), sp == +2 (F line 4), sp == +4 (F_C line 5)
        if (sp == 0) {
            return ClefType::F_B; // best-effort: ignore octave for this placement
        }
        if (sp == +4) {
            return ClefType::F_C; // best-effort: ignore octave for this placement
        }

        switch (octave) {
        case OttavaAmountOrZero::NoTransposition: return ClefType::F;
        case OttavaAmountOrZero::TwoOctavesDown:  return ClefType::F15_MB;
        case OttavaAmountOrZero::OctaveDown:      return ClefType::F8_VB;
        case OttavaAmountOrZero::OctaveUp:        return ClefType::F_8VA;
        case OttavaAmountOrZero::TwoOctavesUp:    return ClefType::F_15MA;
        default:                                  return ClefType::INVALID;
        }

    case ClefSign::CClef:
        // Special-case explicit octave variant in your clefTable
        if (sp == +2 && octave == OttavaAmountOrZero::OctaveDown) {
            return ClefType::C4_8VB;
        }

        switch (sp) {
        case -4: return ClefType::C1;
        case -2: return ClefType::C2;
        case  0: return ClefType::C3;
        case +2: return ClefType::C4;
        case +4: return ClefType::C5;
        default:
            // If MNX gives something outside these, pick a sane fallback:
            return ClefType::C3;
        }

    case ClefSign::PercussionClef:
        if (const auto glyph = mnxClef.glyph()) {
            const SymId glyphSym = SymNames::symIdByName(glyph.value());
            for (const ClefType percussionClef : { ClefType::PERC, ClefType::PERC2 }) {
                if (glyphSym == ClefInfo::symId(percussionClef)) {
                    return percussionClef;
                }
            }
            LOGI() << "Percussion clef glyph " << glyph.value() << " is not supported; using "
                   << SymNames::nameForSymId(ClefInfo::symId(ClefType::PERC)).ascii() << ".";
        }
        return ClefType::PERC;

    default:
        return ClefType::INVALID;
    }
}

Fraction toMuseScoreFraction(const mnx::FractionValue& fraction)
{
    return Fraction(fraction.numerator(), fraction.denominator());
}

mnx::FractionValue toMnxFractionValue(const Fraction& fraction)
{
    return mnx::FractionValue(fraction.numerator(), fraction.denominator());
}

Key toMuseScoreKey(int fifths)
{
    if (fifths < int(Key::MIN) || fifths > int(Key::MAX)) {
        return Key::INVALID;
    }
    return Key(fifths);
}

PreferSharpFlat toMuseScorePreferSharpFlat(int keyFifthsFlipAt)
{
    switch (keyFifthsFlipAt) {
    case -5:
        return PreferSharpFlat::SHARPS;
    case 5:
        return PreferSharpFlat::FLATS;
    case -6:
    case 6:
    case -7:
    case 7:
        return PreferSharpFlat::AUTO;
    default:
        return PreferSharpFlat::NONE;
    }
}

PlacementV toMuseScorePlacementV(const mnx::Placement placement, const EngravingItem* item)
{
    switch (placement) {
    case mnx::Placement::Above:
        return PlacementV::ABOVE;
    case mnx::Placement::Below:
        return PlacementV::BELOW;
    case mnx::Placement::Auto:
        IF_ASSERT_FAILED(item) {
            break;
        }
        return item->propertyDefault(Pid::PLACEMENT).value<PlacementV>();
    }
    return PlacementV::ABOVE;
}

int toMnxKeyFifthsFlipValue(PreferSharpFlat prefer, const Interval& keyTransposition)
{
    switch (prefer) {
    case PreferSharpFlat::FLATS:
        return 5;
    case PreferSharpFlat::SHARPS:
        return -5;
    case PreferSharpFlat::AUTO:
    case PreferSharpFlat::NONE:
    default: {
        const int absFlipAt = (prefer == PreferSharpFlat::AUTO) ? 7 : 8;
        const int keyDelta = int(Transpose::transposeKey(Key::C, keyTransposition, prefer)) - int(Key::C);
        return keyDelta >= 0 ? absFlipAt : -absFlipAt;
    }
    }
}

namespace {
// Each MNX shape and the MuseScore group it imports as. Custom has no group of its own.
const std::unordered_map<mnx::NoteheadShape, NoteHeadGroup> noteheadShapeTable = {
    { mnx::NoteheadShape::Oval,         NoteHeadGroup::HEAD_NORMAL },
    { mnx::NoteheadShape::BackSlashed,  NoteHeadGroup::HEAD_SLASHED2 },      // top left to bottom right
    { mnx::NoteheadShape::Circled,      NoteHeadGroup::HEAD_CIRCLED },
    { mnx::NoteheadShape::CircleX,      NoteHeadGroup::HEAD_XCIRCLE },
    { mnx::NoteheadShape::Diamond,      NoteHeadGroup::HEAD_DIAMOND },
    { mnx::NoteheadShape::Plus,         NoteHeadGroup::HEAD_PLUS },
    { mnx::NoteheadShape::Slash,        NoteHeadGroup::HEAD_SLASH },
    { mnx::NoteheadShape::Slashed,      NoteHeadGroup::HEAD_SLASHED1 },      // bottom left to top right
    { mnx::NoteheadShape::Square,       NoteHeadGroup::HEAD_LA },
    { mnx::NoteheadShape::Triangle,     NoteHeadGroup::HEAD_TRIANGLE_UP },
    { mnx::NoteheadShape::TriangleDown, NoteHeadGroup::HEAD_TRIANGLE_DOWN },
    { mnx::NoteheadShape::X,            NoteHeadGroup::HEAD_CROSS },
};

// Groups that share a shape with a group in noteheadShapeTable. They export with their glyph,
// since the shape alone imports as the other group.
const std::unordered_map<NoteHeadGroup, mnx::NoteheadShape> noteheadShapeAliasTable = {
    { NoteHeadGroup::HEAD_CIRCLED_LARGE, mnx::NoteheadShape::Circled },
    { NoteHeadGroup::HEAD_DIAMOND_OLD,   mnx::NoteheadShape::Diamond },
    { NoteHeadGroup::HEAD_HEAVY_CROSS,   mnx::NoteheadShape::X },
};
}

NoteHeadGroup toMuseScoreNoteHeadGroup(mnx::NoteheadShape shape)
{
    return muse::value(noteheadShapeTable, shape, NoteHeadGroup::HEAD_NORMAL);
}

namespace {
// Every group and type that draws each notehead glyph, in group order and then type order.
// Built on first use. Custom heads are left out: Note::noteHead has no table entry for them,
// since a drumset defines its own.
const std::unordered_map<SymId, std::vector<std::pair<NoteHeadGroup, NoteHeadType> > >& noteheadsByGlyph()
{
    static const auto index = []() {
        std::unordered_map<SymId, std::vector<std::pair<NoteHeadGroup, NoteHeadType> > > result;
        for (int g = 0; g < int(NoteHeadGroup::HEAD_CUSTOM); ++g) {
            for (int t = 0; t < int(NoteHeadType::HEAD_TYPES); ++t) {
                const auto head = std::make_pair(NoteHeadGroup(g), NoteHeadType(t));
                for (const bool up : { true, false }) {
                    auto& heads = result[Note::noteHead(up, head.first, head.second)];
                    if (heads.empty() || heads.back() != head) {
                        heads.push_back(head);
                    }
                }
            }
        }
        result.erase(SymId::noSym);
        return result;
    }();
    return index;
}
}

std::optional<std::pair<NoteHeadGroup, NoteHeadType> >
findMuseScoreNoteHead(const std::string& glyphName, NoteHeadGroup preferredGroup, NoteHeadType preferredType)
{
    const SymId sym = SymNames::symIdByName(glyphName);
    const auto it = noteheadsByGlyph().find(sym);
    if (it == noteheadsByGlyph().end()) {
        return std::nullopt;
    }

    // Prefer the preferred group over any other, and within a group, the preferred type. Ties
    // keep the index's order, so the earliest group and type win.
    const auto rank = [&](const std::pair<NoteHeadGroup, NoteHeadType>& head) {
        return std::make_tuple(head.first != preferredGroup, int(head.first), head.second != preferredType);
    };
    return *std::min_element(it->second.begin(), it->second.end(), [&](const auto& a, const auto& b) {
        return rank(a) < rank(b);
    });
}

std::pair<mnx::NoteheadShape, std::optional<std::string> > toMnxNotehead(NoteHeadGroup group, SymId sym, bool forceGlyph)
{
    const auto primaryShape = muse::key(noteheadShapeTable, group, std::optional<mnx::NoteheadShape> {});
    const mnx::NoteheadShape shape = primaryShape ? *primaryShape : muse::value(noteheadShapeAliasTable, group, mnx::NoteheadShape::Custom);
    std::optional<std::string> glyph;
    if ((forceGlyph || !primaryShape) && sym != SymId::noSym) {
        glyph = SymNames::nameForSymId(sym).ascii();
    }
    return { shape, glyph };
}

NoteType duraTypeToGraceNoteType(DurationType type, bool useLeft)
{
    if (int(type) < int(DurationType::V_EIGHTH)) {
        return useLeft ? NoteType::GRACE8_AFTER : NoteType::GRACE4;
    }
    if (int(type) >= int(DurationType::V_32ND)) {
        return useLeft ? NoteType::GRACE32_AFTER : NoteType::GRACE32;
    }
    if (type == DurationType::V_16TH) {
        return useLeft ? NoteType::GRACE16_AFTER : NoteType::GRACE16;
    }
    return useLeft ? NoteType::GRACE8_AFTER : NoteType::APPOGGIATURA;
}

// Generates a stable MNX voice identifier string from a MuseScore track index.
// This is a convention used by the MNX import/export layer and is not defined
// by the MNX specification itself.
std::string makeMnxVoiceIdFromTrack(int mnxPartStaffNum, track_idx_t curTrackIdx)
{
    return "s" + std::to_string(mnxPartStaffNum) + "v" + std::to_string(curTrackIdx % VOICES + 1);
}
} // namespace mu::iex::mnxio
