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
#include "engravingfont.h"

#include "engraving/dom/mscore.h"
#include "serialization/json.h"
#include "io/file.h"
#include "draw/painter.h"
#include "types/symnames.h"

#include "dom/mscore.h"
#include "../style/styledef.h"

#include "smufl.h"

#include "log.h"

using namespace muse;
using namespace muse::io;
using namespace muse::draw;
using namespace mu::engraving;

// =============================================
// ScoreFont
// =============================================

EngravingFont::EngravingFont(const std::string& name, const std::string& family, const path_t& filePath, const path_t& metadataPath)
    : EngravingFont(name, family, std::make_shared<File>(filePath), std::make_shared<File>(metadataPath))
{
}

EngravingFont::EngravingFont(const std::string& name, const std::string& family, std::shared_ptr<IODevice> font,
                             std::shared_ptr<IODevice> metadata)
    : m_symbols(static_cast<size_t>(SymId::lastSym) + 1),
    m_name(name),
    m_family(family),
    m_fontDevice(std::move(font)),
    m_metadataDevice(std::move(metadata))
{
}

EngravingFont::EngravingFont(const EngravingFont& other)
{
    m_loaded = false;
    m_symbols = other.m_symbols;
    m_name = other.m_name;
    m_family = other.m_family;
    m_fontDevice = other.m_fontDevice;
    m_metadataDevice = other.m_metadataDevice;
    m_engravingDefaults = other.m_engravingDefaults;
    m_textEnclosureThickness = other.m_textEnclosureThickness;
    m_oversizedNoteheads = other.m_oversizedNoteheads;
}

// =============================================
// Properties
// =============================================

const std::string& EngravingFont::name() const
{
    return m_name;
}

const std::string& EngravingFont::family() const
{
    return m_family;
}

std::unordered_map<Sid, PropertyValue> EngravingFont::engravingDefaults() const
{
    return m_engravingDefaults;
}

double EngravingFont::textEnclosureThickness()
{
    return m_textEnclosureThickness;
}

bool EngravingFont::hasOversizedNoteheadsSupport() const
{
    return m_symbols[static_cast<size_t>(SymId::noteheadBlackOversized)].isValid();
}

bool EngravingFont::oversizedNoteheads() const
{
    return m_oversizedNoteheads;
}

void EngravingFont::setOversizedNoteheads(bool val)
{
    if (m_oversizedNoteheads != val) {
        m_oversizedNoteheads = val;
    }
}

std::shared_ptr<IEngravingFont> EngravingFont::clone() const
{
    auto clonedFont = std::make_shared<EngravingFont>(*this);

    // prevent glyph metadata mismatches during load
    bool oversizedState = clonedFont->m_oversizedNoteheads;
    clonedFont->m_oversizedNoteheads = false;
    clonedFont->ensureLoad();
    clonedFont->m_oversizedNoteheads = oversizedState;

    return clonedFont;
}

// =============================================
// Load
// =============================================

void EngravingFont::ensureLoad()
{
    if (m_loaded) {
        return;
    }

    const String family = String::fromStdString(m_family);
    if (!m_fontDevice || -1 == fontProvider()->addSymbolFont(family, m_fontDevice)) {
        LOGE() << "fatal error: cannot load font: " << m_name;
        return;
    }

    m_font.setWeight(Font::Normal);
    m_font.setItalic(false);
    m_font.setFamily(String::fromStdString(m_family), Font::Type::MusicSymbol);
    m_font.setNoFontMerging(true);
    m_font.setHinting(Font::Hinting::PreferVerticalHinting);

    m_font.setPointSizeF(StyleDef::DEFAULT_SMUFL_POINT_SIZE());

    for (size_t id = 0; id < m_symbols.size(); ++id) {
        Smufl::Code code = Smufl::code(static_cast<SymId>(id));
        if (!code.isValid()) {
            continue;
        }
        Sym& sym = m_symbols[id];
        computeMetrics(sym, code);
    }

    if (!m_metadataDevice || !m_metadataDevice->open(IODevice::ReadOnly)) {
        LOGE() << "Failed to open glyph metadata of " << m_name;
        return;
    }

    m_metadataDevice->seek(0);
    const ByteArray metadata = m_metadataDevice->readAll();
    m_metadataDevice->close();

    std::string error;
    const JsonObject metadataJson = JsonDocument::fromJson(metadata, &error).rootObject();
    if (!error.empty()) {
        LOGE() << "Json parse error in glyph metadata of " << m_name << ", error: " << error;
        return;
    }
    if (!metadataJson.isValid()) {
        LOGE() << "No valid JSON object in glyph metadata of " << m_name;
        return;
    }

    loadGlyphsWithAnchors(metadataJson.value("glyphsWithAnchors").toObject());
    loadComposedGlyphs();
    loadStylisticAlternates(metadataJson.value("glyphsWithAlternates").toObject());
    loadEngravingDefaults(metadataJson.value("engravingDefaults").toObject());

    m_loaded = true;
}

void EngravingFont::loadComposedGlyphs()
{
    static const struct ComposedGlyph {
        const SymId id;
        const SymIdList subSymbolIds;
    } composedGlyphs[] = {
        { SymId::ornamentPrallMordent, {
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentMiddleVerticalStroke,
              SymId::ornamentZigZagLineWithRightEnd
          } },
        { SymId::ornamentUpPrall, {
              SymId::ornamentBottomLeftConcaveStroke,
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentZigZagLineWithRightEnd
          } },
        { SymId::ornamentUpMordent, {
              SymId::ornamentBottomLeftConcaveStroke,
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentMiddleVerticalStroke,
              SymId::ornamentZigZagLineWithRightEnd
          } },
        { SymId::ornamentPrallDown, {
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentBottomRightConcaveStroke,
          } },
        { SymId::ornamentDownMordent, {
              SymId::ornamentLeftVerticalStroke,
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentMiddleVerticalStroke,
              SymId::ornamentZigZagLineWithRightEnd
          } },
        { SymId::ornamentPrallUp, {
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentTopRightConvexStroke,
          } },
        { SymId::ornamentLinePrall, {
              SymId::ornamentLeftVerticalStroke,
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentZigZagLineNoRightEnd,
              SymId::ornamentZigZagLineWithRightEnd
          } }
    };

    for (const ComposedGlyph& c : composedGlyphs) {
        Sym& sym = this->sym(c.id);
        if (!sym.isValid()) {
            sym.subSymbolIds = c.subSymbolIds;
            sym.bbox = bbox(c.subSymbolIds, 1.0);
        }
    }
}

static const struct GlyphWithAlternates {
    const std::string key;
    const std::string alternateKey;
    const SymId alternateSymId;
} GLYPHS_WITH_ALTERNATES[] = {
    { std::string("4stringTabClef"),
      std::string("4stringTabClefSerif"),
      SymId::fourStringTabClefSerif
    },
    { std::string("6stringTabClef"),
      std::string("6stringTabClefSerif"),
      SymId::sixStringTabClefSerif
    },
    { std::string("cClef"),
      std::string("cClefFrench"),
      SymId::cClefFrench
    },
    { std::string("cClef"),
      std::string("cClefFrench20C"),
      SymId::cClefFrench20C
    },
    { std::string("fClef"),
      std::string("fClefFrench"),
      SymId::fClefFrench
    },
    { std::string("fClef"),
      std::string("fClef19thCentury"),
      SymId::fClef19thCentury
    },
    { std::string("noteheadBlack"),
      std::string("noteheadBlackOversized"),
      SymId::noteheadBlackOversized
    },
    { std::string("noteheadHalf"),
      std::string("noteheadHalfOversized"),
      SymId::noteheadHalfOversized
    },
    { std::string("noteheadWhole"),
      std::string("noteheadWholeOversized"),
      SymId::noteheadWholeOversized
    },
    { std::string("noteheadDoubleWhole"),
      std::string("noteheadDoubleWholeOversized"),
      SymId::noteheadDoubleWholeOversized
    },
    { std::string("noteheadDoubleWholeSquare"),
      std::string("noteheadDoubleWholeSquareOversized"),
      SymId::noteheadDoubleWholeSquareOversized
    },
    { std::string("noteheadDoubleWhole"),
      std::string("noteheadDoubleWholeAlt"),
      SymId::noteheadDoubleWholeAlt
    },
    { std::string("brace"),
      std::string("braceSmall"),
      SymId::braceSmall
    },
    { std::string("brace"),
      std::string("braceLarge"),
      SymId::braceLarge
    },
    { std::string("brace"),
      std::string("braceLarger"),
      SymId::braceLarger
    },
    { std::string("flag1024thDown"),
      std::string("flag1024thDownStraight"),
      SymId::flag1024thDownStraight
    },
    { std::string("flag1024thUp"),
      std::string("flag1024thUpStraight"),
      SymId::flag1024thUpStraight
    },
    { std::string("flag128thDown"),
      std::string("flag128thDownStraight"),
      SymId::flag128thDownStraight
    },
    { std::string("flag128thUp"),
      std::string("flag128thUpStraight"),
      SymId::flag128thUpStraight
    },
    { std::string("flag16thDown"),
      std::string("flag16thDownStraight"),
      SymId::flag16thDownStraight
    },
    { std::string("flag16thUp"),
      std::string("flag16thUpStraight"),
      SymId::flag16thUpStraight
    },
    { std::string("flag256thDown"),
      std::string("flag256thDownStraight"),
      SymId::flag256thDownStraight
    },
    { std::string("flag256thUp"),
      std::string("flag256thUpStraight"),
      SymId::flag256thUpStraight
    },
    { std::string("flag32ndDown"),
      std::string("flag32ndDownStraight"),
      SymId::flag32ndDownStraight
    },
    { std::string("flag32ndUp"),
      std::string("flag32ndUpStraight"),
      SymId::flag32ndUpStraight
    },
    { std::string("flag512thDown"),
      std::string("flag512thDownStraight"),
      SymId::flag512thDownStraight
    },
    { std::string("flag512thUp"),
      std::string("flag512thUpStraight"),
      SymId::flag512thUpStraight
    },
    { std::string("flag64thDown"),
      std::string("flag64thDownStraight"),
      SymId::flag64thDownStraight
    },
    { std::string("flag64thUp"),
      std::string("flag64thUpStraight"),
      SymId::flag64thUpStraight
    },
    { std::string("flag8thDown"),
      std::string("flag8thDownStraight"),
      SymId::flag8thDownStraight
    },
    { std::string("flag8thUp"),
      std::string("flag8thUpStraight"),
      SymId::flag8thUpStraight
    },
    // Time sig variants
    { std::string("timeSig0"),
      std::string("timeSig0Large"),
      SymId::timeSig0Large
    },
    { std::string("timeSig0"),
      std::string("timeSig0Small"),
      SymId::timeSig0Small
    },
    { std::string("timeSig0"),
      std::string("timeSig0Narrow"),
      SymId::timeSig0Narrow
    },
    { std::string("timeSig1"),
      std::string("timeSig1Large"),
      SymId::timeSig1Large
    },
    { std::string("timeSig1"),
      std::string("timeSig1Small"),
      SymId::timeSig1Small
    },
    { std::string("timeSig1"),
      std::string("timeSig1Narrow"),
      SymId::timeSig1Narrow
    },
    { std::string("timeSig2"),
      std::string("timeSig2Large"),
      SymId::timeSig2Large
    },
    { std::string("timeSig2"),
      std::string("timeSig2Small"),
      SymId::timeSig2Small
    },
    { std::string("timeSig2"),
      std::string("timeSig2Narrow"),
      SymId::timeSig2Narrow
    },
    { std::string("timeSig3"),
      std::string("timeSig3Large"),
      SymId::timeSig3Large
    },
    { std::string("timeSig3"),
      std::string("timeSig3Small"),
      SymId::timeSig3Small
    },
    { std::string("timeSig3"),
      std::string("timeSig3Narrow"),
      SymId::timeSig3Narrow
    },
    { std::string("timeSig4"),
      std::string("timeSig4Large"),
      SymId::timeSig4Large
    },
    { std::string("timeSig4"),
      std::string("timeSig4Small"),
      SymId::timeSig4Small
    },
    { std::string("timeSig4"),
      std::string("timeSig4Narrow"),
      SymId::timeSig4Narrow
    },
    { std::string("timeSig5"),
      std::string("timeSig5Large"),
      SymId::timeSig5Large
    },
    { std::string("timeSig5"),
      std::string("timeSig5Small"),
      SymId::timeSig5Small
    },
    { std::string("timeSig5"),
      std::string("timeSig5Narrow"),
      SymId::timeSig5Narrow
    },
    { std::string("timeSig6"),
      std::string("timeSig6Large"),
      SymId::timeSig6Large
    },
    { std::string("timeSig6"),
      std::string("timeSig6Small"),
      SymId::timeSig6Small
    },
    { std::string("timeSig6"),
      std::string("timeSig6Narrow"),
      SymId::timeSig6Narrow
    },
    { std::string("timeSig7"),
      std::string("timeSig7Large"),
      SymId::timeSig7Large
    },
    { std::string("timeSig7"),
      std::string("timeSig7Small"),
      SymId::timeSig7Small
    },
    { std::string("timeSig7"),
      std::string("timeSig7Narrow"),
      SymId::timeSig7Narrow
    },
    { std::string("timeSig8"),
      std::string("timeSig8Large"),
      SymId::timeSig8Large
    },
    { std::string("timeSig8"),
      std::string("timeSig8Small"),
      SymId::timeSig8Small
    },
    { std::string("timeSig8"),
      std::string("timeSig8Narrow"),
      SymId::timeSig8Narrow
    },
    { std::string("timeSig9"),
      std::string("timeSig9Large"),
      SymId::timeSig9Large
    },
    { std::string("timeSig9"),
      std::string("timeSig9Small"),
      SymId::timeSig9Small
    },
    { std::string("timeSig9"),
      std::string("timeSig9Narrow"),
      SymId::timeSig9Narrow
    },
    { std::string("timeSigBracketLeftSmall"),
      std::string("timeSigBracketLeftSmallLarge"),
      SymId::timeSigBracketLeftSmallLarge
    },
    { std::string("timeSigBracketLeftSmall"),
      std::string("timeSigBracketLeftSmallNarrow"),
      SymId::timeSigBracketLeftSmallNarrow
    },
    { std::string("timeSigBracketRightSmall"),
      std::string("timeSigBracketRightSmallLarge"),
      SymId::timeSigBracketRightSmallLarge
    },
    { std::string("timeSigBracketRightSmall"),
      std::string("timeSigBracketRightSmallNarrow"),
      SymId::timeSigBracketRightSmallNarrow
    },
    { std::string("timeSigCommon"),
      std::string("timeSigCommonLarge"),
      SymId::timeSigCommonLarge
    },
    { std::string("timeSigCommon"),
      std::string("timeSigCommonNarrow"),
      SymId::timeSigCommonNarrow
    },
    { std::string("timeSigCutCommon"),
      std::string("timeSigCutCommonLarge"),
      SymId::timeSigCutCommonLarge
    },
    { std::string("timeSigCutCommon"),
      std::string("timeSigCutCommonNarrow"),
      SymId::timeSigCutCommonNarrow
    },
    { std::string("timeSigPlus"),
      std::string("timeSigPlusLarge"),
      SymId::timeSigPlusLarge
    },
    { std::string("timeSigPlus"),
      std::string("timeSigPlusNarrow"),
      SymId::timeSigPlusNarrow
    },
    { std::string("timeSigPlusSmall"),
      std::string("timeSigPlusSmallLarge"),
      SymId::timeSigPlusSmallLarge
    },
    { std::string("timeSigPlusSmall"),
      std::string("timeSigPlusSmallNarrow"),
      SymId::timeSigPlusSmallNarrow
    },
    { std::string("timeSigFractionalSlash"),
      std::string("timeSigFractionalSlashLarge"),
      SymId::timeSigFractionalSlashLarge
    },
    { std::string("timeSigFractionalSlash"),
      std::string("timeSigFractionalSlashNarrow"),
      SymId::timeSigFractionalSlashNarrow
    },
    { std::string("timeSigEquals"),
      std::string("timeSigEqualsLarge"),
      SymId::timeSigEqualsLarge
    },
    { std::string("timeSigEquals"),
      std::string("timeSigEqualsNarrow"),
      SymId::timeSigEqualsNarrow
    },
    { std::string("timeSigMinus"),
      std::string("timeSigMinusLarge"),
      SymId::timeSigMinusLarge
    },
    { std::string("timeSigMinus"),
      std::string("timeSigMinusNarrow"),
      SymId::timeSigMinusNarrow
    },
    { std::string("timeSigMultiply"),
      std::string("timeSigMultiplyLarge"),
      SymId::timeSigMultiplyLarge
    },
    { std::string("timeSigMultiply"),
      std::string("timeSigMultiplyNarrow"),
      SymId::timeSigMultiplyNarrow
    },
    { std::string("timeSigParensLeftSmall"),
      std::string("timeSigParensLeftSmallLarge"),
      SymId::timeSigParensLeftSmallLarge
    },
    { std::string("timeSigParensLeftSmall"),
      std::string("timeSigParensLeftSmallNarrow"),
      SymId::timeSigParensLeftSmallNarrow
    },
    { std::string("timeSigParensRightSmall"),
      std::string("timeSigParensRightSmallLarge"),
      SymId::timeSigParensRightSmallLarge
    },
    { std::string("timeSigParensRightSmall"),
      std::string("timeSigParensRightSmallNarrow"),
      SymId::timeSigParensRightSmallNarrow
    },
    { std::string("timeSigParensLeft"),
      std::string("timeSigParensLeftLarge"),
      SymId::timeSigParensLeftLarge
    },
    { std::string("timeSigParensLeft"),
      std::string("timeSigParensLeftNarrow"),
      SymId::timeSigParensLeftNarrow
    },
    { std::string("timeSigParensRight"),
      std::string("timeSigParensRightLarge"),
      SymId::timeSigParensRightLarge
    },
    { std::string("timeSigParensRight"),
      std::string("timeSigParensRightNarrow"),
      SymId::timeSigParensRightNarrow
    },
    { std::string("timeSigCommaEquals"),
      std::string("timeSigCommaEqualsLarge"),
      SymId::timeSigCommaEqualsLarge
    },
    { std::string("timeSigCommaEquals"),
      std::string("timeSigCommaEqualsNarrow"),
      SymId::timeSigCommaEqualsNarrow
    },
    { std::string("timeSigFractionQuarter"),
      std::string("timeSigFractionQuarterLarge"),
      SymId::timeSigFractionQuarterLarge
    },
    { std::string("timeSigFractionQuarter"),
      std::string("timeSigFractionQuarterNarrow"),
      SymId::timeSigFractionQuarterNarrow
    },
    { std::string("timeSigFractionHalf"),
      std::string("timeSigFractionHalfLarge"),
      SymId::timeSigFractionHalfLarge
    },
    { std::string("timeSigFractionHalf"),
      std::string("timeSigFractionHalfNarrow"),
      SymId::timeSigFractionHalfNarrow
    },
    { std::string("timeSigFractionThreeQuarters"),
      std::string("timeSigFractionThreeQuartersLarge"),
      SymId::timeSigFractionThreeQuartersLarge
    },
    { std::string("timeSigFractionThreeQuarters"),
      std::string("timeSigFractionThreeQuartersNarrow"),
      SymId::timeSigFractionThreeQuartersNarrow
    },
    { std::string("timeSigFractionOneThird"),
      std::string("timeSigFractionOneThirdLarge"),
      SymId::timeSigFractionOneThirdLarge
    },
    { std::string("timeSigFractionOneThird"),
      std::string("timeSigFractionOneThirdNarrow"),
      SymId::timeSigFractionOneThirdNarrow
    },
    { std::string("timeSigFractionTwoThirds"),
      std::string("timeSigFractionTwoThirdsLarge"),
      SymId::timeSigFractionTwoThirdsLarge
    },
    { std::string("timeSigFractionTwoThirds"),
      std::string("timeSigFractionTwoThirdsNarrow"),
      SymId::timeSigFractionTwoThirdsNarrow
    },
    { std::string("timeSigX"),
      std::string("timeSigXLarge"),
      SymId::timeSigXLarge
    },
    { std::string("timeSigX"),
      std::string("timeSigXNarrow"),
      SymId::timeSigXNarrow
    },
    { std::string("timeSigOpenPenderecki"),
      std::string("timeSigOpenPendereckiLarge"),
      SymId::timeSigOpenPendereckiLarge
    },
    { std::string("timeSigOpenPenderecki"),
      std::string("timeSigOpenPendereckiNarrow"),
      SymId::timeSigOpenPendereckiNarrow
    },
    { std::string("timeSigCut2"),
      std::string("timeSigCut2Large"),
      SymId::timeSigCut2Large
    },
    { std::string("timeSigCut2"),
      std::string("timeSigCut2Narrow"),
      SymId::timeSigCut2Narrow
    },
    { std::string("timeSigCut3"),
      std::string("timeSigCut3Large"),
      SymId::timeSigCut3Large
    },
    { std::string("timeSigCut3"),
      std::string("timeSigCut3Narrow"),
      SymId::timeSigCut3Narrow
    },
};

void EngravingFont::loadStylisticAlternates(const JsonObject& glyphsWithAlternatesObject)
{
    if (!glyphsWithAlternatesObject.isValid()) {
        return;
    }

    bool ok;
    for (const GlyphWithAlternates& glyph : GLYPHS_WITH_ALTERNATES) {
        if (glyphsWithAlternatesObject.contains(glyph.key)) {
            const JsonArray alternatesArray = glyphsWithAlternatesObject.value(glyph.key).toObject().value("alternates").toArray();

            JsonValue val;
            for (size_t i = 0; i < alternatesArray.size(); ++i) {
                JsonValue v = alternatesArray.at(i);
                if (v.toObject().value("name").toStdString() == glyph.alternateKey) {
                    val = v;
                    break;
                }
            }

            if (!val.isNull()) {
                JsonObject symObj = val.toObject();
                Sym& sym = this->sym(glyph.alternateSymId);

                Smufl::Code code;
                char32_t smuflCode = symObj.value("codepoint").toString().mid(2).toUInt(&ok, 16);
                if (ok) {
                    code.smuflCode = smuflCode;
                }

                char32_t musicSymBlockCode = symObj.value("alternateCodepoint").toString().mid(2).toUInt(&ok, 16);
                if (ok) {
                    code.musicSymBlockCode = musicSymBlockCode;
                }

                if (code.smuflCode || code.musicSymBlockCode) {
                    computeMetrics(sym, code);
                }
            }
        }
    }
}

void EngravingFont::loadGlyphsWithAnchors(const JsonObject& glyphsWithAnchors)
{
    if (!glyphsWithAnchors.isValid()) {
        return;
    }

    for (const std::string& symName : glyphsWithAnchors.keys()) {
        SymId symId = SymNames::symIdByName(symName);

        if (symId == SymId::noSym) {
            for (auto& alternate : GLYPHS_WITH_ALTERNATES) {
                if (alternate.alternateKey == symName) {
                    symId = alternate.alternateSymId;
                    break;
                }
            }
        }

        if (symId == SymId::noSym) {
            //! NOTE currently, Bravura contains a bunch of entries in glyphsWithAnchors
            //! for glyph names that will not be found - flag32ndUpStraight, etc.
            continue;
        }

        Sym& sym = this->sym(symId);
        const JsonObject anchors = glyphsWithAnchors.value(symName).toObject();
        if (!anchors.isValid()) {
            continue;
        }

        static const std::unordered_map<std::string, SmuflAnchorId> smuflAnchorIdNames {
            { "stemDownNW", SmuflAnchorId::stemDownNW },
            { "stemUpSE", SmuflAnchorId::stemUpSE },
            { "stemDownSW", SmuflAnchorId::stemDownSW },
            { "stemUpNW", SmuflAnchorId::stemUpNW },
            { "cutOutNE", SmuflAnchorId::cutOutNE },
            { "cutOutNW", SmuflAnchorId::cutOutNW },
            { "cutOutSE", SmuflAnchorId::cutOutSE },
            { "cutOutSW", SmuflAnchorId::cutOutSW },
            { "opticalCenter", SmuflAnchorId::opticalCenter },
        };

        for (const std::string& anchorId : anchors.keys()) {
            const auto search = smuflAnchorIdNames.find(anchorId);
            if (search == smuflAnchorIdNames.cend()) {
                //LOGD() << "Unhandled SMuFL anchorId: " << anchorId;
                continue;
            }

            const JsonArray arr = anchors.value(anchorId).toArray();
            const double x = arr.at(0).toDouble();
            const double y = arr.at(1).toDouble();
            const double defaultSpatium = StyleDef::styleValues[static_cast<size_t>(Sid::spatium)].defaultValue.toDouble();
            sym.smuflAnchors[search->second] = PointF(x, -y) * defaultSpatium;
        }
    }
}

void EngravingFont::loadEngravingDefaults(const JsonObject& engravingDefaultsObject)
{
    if (!engravingDefaultsObject.isValid()) {
        return;
    }

    struct EngravingDefault {
        std::vector<Sid> sids;

        // If a childKey is not specified in `engravingDefaultsObject`,
        // it will receive the value for the key of `this` EngravingDefault.
        // This is done for compatibility with fonts made for older SMuFL versions:
        // in newer versions, some settings have been split into two.
        std::vector<std::string> childKeys = {};

        EngravingDefault(const std::vector<Sid>& sids)
            : sids(sids), childKeys() {}
        EngravingDefault(const std::vector<Sid>& sids, const std::vector<std::string>& childKeys)
            : sids(sids), childKeys(childKeys) {}
    };

    // https://w3c.github.io/smufl/latest/specification/engravingdefaults.html
    static const std::unordered_map<std::string, EngravingDefault> engravingDefaultsMapping = {
        // "textFontFamily" not supported
        { "staffLineThickness",         { { Sid::staffLineWidth } } },
        { "stemThickness",              { { Sid::stemWidth } } },
        { "beamThickness",              { { Sid::beamWidth } } },
        // "beamSpacing" handled separately
        { "legerLineThickness",         { { Sid::ledgerLineWidth } } },
        { "legerLineExtension",         { { Sid::ledgerLineLength } } },
        { "slurEndpointThickness",      { { Sid::slurEndWidth } } },
        { "slurMidpointThickness",      { { Sid::slurMidWidth } } },
        { "tieEndpointThickness",       { { Sid::tieEndWidth } } },
        { "tieMidpointThickness",       { { Sid::tieMidWidth } } },
        { "thinBarlineThickness",       { { Sid::barWidth, Sid::doubleBarWidth } } },
        { "thickBarlineThickness",      { { Sid::endBarWidth } } },
        { "dashedBarlineThickness",     { { Sid::dashBarWidth } } },
        { "dashedBarlineDashLength",    { { Sid::dashBarDash } } },
        { "dashedBarlineGapLength",     { { Sid::dashBarGap } } },
        { "barlineSeparation",          { { Sid::doubleBarDistance }, { "thinThickBarlineSeparation" } } },
        { "thinThickBarlineSeparation", { { Sid::endBarDistance } } },
        { "repeatBarlineDotSeparation", { { Sid::repeatBarlineDotSeparation } } },
        { "bracketThickness",           { { Sid::bracketWidth } } },
        // "subBracketThickness" not supported
        { "hairpinThickness",           { { Sid::hairpinLineWidth } } },
        { "octaveLineThickness",        { { Sid::ottavaLineWidth } } },
        { "pedalLineThickness",         { { Sid::pedalLineWidth } } },
        { "repeatEndingLineThickness",  { { Sid::voltaLineWidth } } },
        // "arrowShaftThickness" not supported
        { "lyricLineThickness",         { { Sid::lyricsLineThickness } } },
        // "textEnclosureThickness" handled separately
        { "tupletBracketThickness",     { { Sid::tupletBracketWidth } } },
        { "hBarThickness",              { { Sid::mmRestHBarThickness } } }
    };

    std::function<void(const std::string& key, const PropertyValue& value)> applyEngravingDefault;

    applyEngravingDefault = [&](const std::string& key, const PropertyValue& value) {
        auto search = engravingDefaultsMapping.find(key);
        if (search != engravingDefaultsMapping.cend()) {
            for (Sid sid : search->second.sids) {
                m_engravingDefaults.insert({ sid, value });
            }

            for (const std::string& childKey : search->second.childKeys) {
                if (!engravingDefaultsObject.contains(childKey)) {
                    applyEngravingDefault(childKey, value);
                }
            }
        }
    };

    for (const std::string& key : engravingDefaultsObject.keys()) {
        if (key == "textEnclosureThickness") {
            m_textEnclosureThickness = engravingDefaultsObject.value(key).toDouble();
            continue;
        }

        if (key == "beamSpacing") {
            bool value = engravingDefaultsObject.value(key).toDouble() > 0.75;
            m_engravingDefaults.insert({ Sid::useWideBeams, value });
            continue;
        }

        applyEngravingDefault(key, engravingDefaultsObject.value(key).toDouble());
    }

    bool defaultOversized = (m_family == "Bravura");
    m_engravingDefaults.insert({ Sid::oversizedNoteheads, defaultOversized });
    m_oversizedNoteheads = defaultOversized;

    m_engravingDefaults.insert({ Sid::musicalTextFont, String(u"%1 Text").arg(String::fromStdString(m_family)) });
}

void EngravingFont::computeMetrics(EngravingFont::Sym& sym, const Smufl::Code& code)
{
    if (fontProvider()->inFont(m_font, code.smuflCode)) {
        sym.code = code.smuflCode;
    } else if (fontProvider()->inFont(m_font, code.musicSymBlockCode)) {
        sym.code = code.musicSymBlockCode;
    }

    if (sym.code > 0) {
        sym.bbox = fontProvider()->boundingRect(m_font, sym.code);
        sym.advance = fontProvider()->horizontalAdvance(m_font, sym.code);
    }
}

// =============================================
// Symbol properties
// =============================================

SymId EngravingFont::resolveSymId(SymId id) const
{
    SymId oversizedId = id;
    switch (id) {
    case SymId::noteheadBlack:             oversizedId = SymId::noteheadBlackOversized;
        break;
    case SymId::noteheadHalf:              oversizedId = SymId::noteheadHalfOversized;
        break;
    case SymId::noteheadWhole:             oversizedId = SymId::noteheadWholeOversized;
        break;
    case SymId::noteheadDoubleWhole:       oversizedId = SymId::noteheadDoubleWholeOversized;
        break;
    case SymId::noteheadDoubleWholeSquare: oversizedId = SymId::noteheadDoubleWholeSquareOversized;
        break;
    default:                               return id;
    }
    return m_symbols[static_cast<size_t>(oversizedId)].isValid() ? oversizedId : id;
}

EngravingFont::Sym& EngravingFont::sym(SymId id)
{
    return m_oversizedNoteheads
           ? m_symbols[static_cast<size_t>(resolveSymId(id))]
           : m_symbols[static_cast<size_t>(id)];
}

const EngravingFont::Sym& EngravingFont::sym(SymId id) const
{
    return m_oversizedNoteheads
           ? m_symbols.at(static_cast<size_t>(resolveSymId(id)))
           : m_symbols.at(static_cast<size_t>(id));
}

char32_t EngravingFont::symCode(SymId id) const
{
    const Sym& s = sym(id);
    if (s.isValid()) {
        return s.code;
    }

    // fallback: search in the common SMuFL table
    return Smufl::smuflCode(id);
}

SymId EngravingFont::fromCode(char32_t code) const
{
    auto it = std::find_if(m_symbols.begin(), m_symbols.end(), [code](const Sym& s) { return s.code == code; });
    return static_cast<SymId>(it == m_symbols.end() ? 0 : it - m_symbols.begin());
}

String EngravingFont::toString(SymId id) const
{
    return String::fromUcs4(symCode(id));
}

bool EngravingFont::isValid(SymId id) const
{
    return sym(id).isValid();
}

bool EngravingFont::useFallbackFont(SymId id) const
{
    return MScore::useFallbackFont && !sym(id).isValid() && !sym(id).isCompound() && !engravingFonts()->isFallbackFont(this);
}

// =============================================
// Symbol bounding box
// =============================================

RectF EngravingFont::bbox(SymId id, double mag) const
{
    return bbox(id, SizeF(mag, mag));
}

RectF EngravingFont::bbox(SymId id, const SizeF& mag) const
{
    if (useFallbackFont(id)) {
        return engravingFonts()->fallbackFont()->bbox(id, mag);
    }

    RectF r = sym(id).bbox;
    return r.scale(mag);
}

RectF EngravingFont::bbox(const SymIdList& s, double mag) const
{
    return bbox(s, SizeF(mag, mag));
}

RectF EngravingFont::bbox(const SymIdList& s, const SizeF& mag) const
{
    RectF r;
    PointF pos;
    for (SymId id : s) {
        r.unite(bbox(id, mag).translated(pos));
        pos.rx() += advance(id, mag.width());
    }
    return r;
}

Shape EngravingFont::shape(const SymIdList& s, double mag) const
{
    return shape(s, SizeF(mag, mag));
}

Shape EngravingFont::shape(const SymIdList& s, const SizeF& mag) const
{
    Shape sh;
    PointF pos(0.0, 0.0);
    for (SymId id : s) {
        sh.add(Shape(bbox(id, mag)).translate(pos));
        pos.rx() += advance(id, mag.width());
    }
    return sh;
}

Shape EngravingFont::shapeWithCutouts(SymId id, double mag)
{
    return shapeWithCutouts(id, SizeF(mag, mag));
}

Shape EngravingFont::shapeWithCutouts(SymId id, const SizeF& mag)
{
    Shape& shape = sym(id).shapeWithCutouts;
    if (shape.empty()) {
        constructShapeWithCutouts(shape, id);
    }

    return shape.scaled(mag);
}

void EngravingFont::constructShapeWithCutouts(Shape& shape, SymId id)
{
    RectF boundingBox = bbox(id, 1.0);
    double bottom = boundingBox.bottom();
    double top = boundingBox.top();
    double left = boundingBox.left();
    double right = boundingBox.right();

    PointF cutOutNW = smuflAnchor(id, SmuflAnchorId::cutOutNW, 1.0);
    PointF cutOutNE = smuflAnchor(id, SmuflAnchorId::cutOutNE, 1.0);
    PointF cutOutSW = smuflAnchor(id, SmuflAnchorId::cutOutSW, 1.0);
    PointF cutOutSE = smuflAnchor(id, SmuflAnchorId::cutOutSE, 1.0);

    bool nwNull = cutOutNW.isNull();
    bool neNull = cutOutNE.isNull();
    bool swNull = cutOutSW.isNull();
    bool seNull = cutOutSE.isNull();

    if (nwNull && neNull && swNull && seNull) {
        shape = Shape(bbox(id, 1.0));
        return;
    }

    if (nwNull) {
        cutOutNW = PointF(left, top);
    }
    if (neNull) {
        cutOutNE = PointF(right, top);
    }
    if (swNull) {
        cutOutSW = PointF(left, bottom);
    }
    if (seNull) {
        cutOutSE = PointF(right, bottom);
    }

    double leftInset = std::max(cutOutNW.x(), cutOutSW.x());
    double rightInset = std::min(cutOutNE.x(), cutOutSE.x());
    double topInset = std::max(cutOutNW.y(), cutOutNE.y());
    double bottomInset = std::min(cutOutSW.y(), cutOutSE.y());

    std::vector<RectF> rects;
    rects.reserve(6); //at most

    // bottom rect
    rects.emplace_back(RectF(PointF(cutOutSW.x(), bottom), PointF(cutOutSE.x(), topInset)).normalized());
    // right rect
    bool rightRectPlaced = false;
    if (!seNull) {
        rects.emplace_back(RectF(PointF(right, cutOutSE.y()), PointF(leftInset, cutOutNE.y())).normalized());
        rightRectPlaced = true;
    }
    // top rect
    bool topRectPlaced = false;
    if (!rightRectPlaced || !neNull) {
        rects.emplace_back(RectF(PointF(cutOutNW.x(), top), PointF(cutOutNE.x(), bottomInset)).normalized());
        topRectPlaced = true;
    }
    // left rect
    if (!topRectPlaced || !nwNull) {
        rects.emplace_back(RectF(PointF(left, cutOutSW.y()), PointF(rightInset, cutOutNW.y())).normalized());
    }
    // center horizontal rect if needed
    if (leftInset > rightInset && topInset < bottomInset) {
        rects.emplace_back(RectF(PointF(left, bottomInset), PointF(right, topInset)).normalized());
    }
    // center vertical rect if needed
    if (leftInset < rightInset && topInset > bottomInset) {
        rects.emplace_back(RectF(PointF(leftInset, bottom), PointF(rightInset, top)).normalized());
    }

    shape = Shape(rects);
}

// =============================================
// Symbol metrics
// =============================================

double EngravingFont::width(SymId id, double mag) const
{
    return bbox(id, mag).width();
}

double EngravingFont::height(SymId id, double mag) const
{
    return bbox(id, mag).height();
}

double EngravingFont::advance(SymId id, double mag) const
{
    if (useFallbackFont(id)) {
        return engravingFonts()->fallbackFont()->advance(id, mag);
    }

    return sym(id).advance * mag;
}

double EngravingFont::width(const SymIdList& s, double mag) const
{
    return bbox(s, mag).width();
}

PointF EngravingFont::smuflAnchor(SymId symId, SmuflAnchorId anchorId, double mag) const
{
    if (useFallbackFont(symId)) {
        return engravingFonts()->fallbackFont()->smuflAnchor(symId, anchorId, mag);
    }

    const std::map<SmuflAnchorId, PointF>& smuflAnchors = sym(symId).smuflAnchors;

    auto it = smuflAnchors.find(anchorId);
    if (it == smuflAnchors.cend()) {
        return PointF();
    }

    return it->second * mag;
}

// =============================================
// Draw
// =============================================

void EngravingFont::draw(SymId id, Painter* painter, const SizeF& mag, const PointF& pos, const double angle) const
{
    const Sym& sym = this->sym(id);
    if (sym.isCompound()) { // is this a compound symbol?
        draw(sym.subSymbolIds, painter, mag, pos, angle);
        return;
    }

    if (!sym.isValid()) {
        if (MScore::useFallbackFont && !engravingFonts()->isFallbackFont(this)) {
            engravingFonts()->fallbackFont()->draw(id, painter, mag, pos, angle);
        } else {
            LOGE() << "invalid sym: " << static_cast<size_t>(id);
        }

        return;
    }

    painter->save();
    m_font.setPointSizeF(StyleDef::DEFAULT_SMUFL_POINT_SIZE());
    painter->scale(mag.width(), mag.height());
    painter->setFont(m_font);
    if (angle != 0) {
        const double _width = sym.bbox.width() / 2;
        const double _height = sym.bbox.height() / 2;
        painter->translate(_width, -_height);
        painter->rotate(angle);
        painter->translate(-_width, _height);
    }
    painter->drawSymbol(PointF(pos.x() / mag.width(), pos.y() / mag.height()), symCode(id));
    painter->restore();
}

void EngravingFont::draw(SymId id, Painter* painter, double mag, const PointF& pos, const double angle) const
{
    draw(id, painter, SizeF(mag, mag), pos, angle);
}

void EngravingFont::draw(const SymIdList& ids, Painter* painter, double mag, const PointF& startPos, const double angle) const
{
    PointF pos(startPos);
    for (SymId id : ids) {
        draw(id, painter, mag, pos, angle);
        pos.setX(pos.x() + advance(id, mag));
    }
}

void EngravingFont::draw(const SymIdList& ids, Painter* painter, const SizeF& mag, const PointF& startPos, const double angle) const
{
    PointF pos(startPos);
    for (SymId id : ids) {
        draw(id, painter, mag, pos, angle);
        pos.setX(pos.x() + advance(id, mag.width()));
    }
}
