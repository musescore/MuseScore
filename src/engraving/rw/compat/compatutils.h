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

#include <vector>
#include <set>

#include "modularity/ioc.h"

#include "../../dom/articulation.h"
#include "../../iengravingfontsprovider.h"

namespace mu::engraving {
class ChordLine;
class Dynamic;
class Excerpt;
class HarmonyInfo;
class MasterScore;
class Score;
class Symbol;
class XmlReader;
enum class DynamicType : unsigned char;
enum class SymId;
}

namespace mu::engraving::compat {
class CompatUtils
{
public:
    static void assignInitialPartToExcerpts(const std::vector<Excerpt*>& excerpts);
    static void doCompatibilityConversions(MasterScore* masterScore);
    static void createUninitExcerptsForParts(MasterScore* masterScore);
    static ArticulationAnchor translateToNewArticulationAnchor(int anchor);
    static double convertChordExtModUnits(double val);
    static void setHarmonyRootTpcFromFunction(HarmonyInfo* info, const Harmony* h, const muse::String& s);
    static const std::set<SymId> ORNAMENT_IDS;
    static const std::map<Sid, Sid> ALIGN_VALS_TO_CONVERT;
    static void setPositionStylesFromAlign(MStyle* style, std::vector<Sid> ignoreSids = {});
    static void setTextLineTextPositionFromAlign(TextLineBase* tl);
    static void resetHookHeightSign(TextLineBase* tl);
    static void setMusicSymbolSize470(MStyle& style);
    static void setOversizedNoteheads500(MStyle& style);
    static Spatium convertPre470FrameRadius(double frameRadius);
    static void convertPre470ImageSize(Image* image);
    static void doMigrateNoteParens(EngravingItem* item);
    static PointF getAdjustedOffset(EngravingItem* item, PointF offset);
    static void migrateOffset500(EngravingItem* item, PropertyValue& offset);
    static void migrateOffsetPre302(EngravingItem* item, int mscVersion);
    static void readChordLinePath(ChordLine* chordLine, XmlReader& e);
    static void useOversizedNoteheadSymbol(Symbol* symbol);

private:
    static inline muse::GlobalInject<IEngravingFontsProvider> engravingFonts;

    static Sid positionStyleFromAlign(Sid align);
    static void replaceStaffTextWithPlayTechniqueAnnotation(MasterScore* score);
    static void replaceOldWithNewOrnaments(MasterScore* score);
    static void replaceOldWithNewExpressions(MasterScore* score);
    static void reconstructTypeOfCustomDynamics(MasterScore* score);
    static void splitArticulations(MasterScore* score);
    static DynamicType reconstructDynamicTypeFromString(Dynamic* dynamic);
    static void resetRestVerticalOffset(MasterScore* masterScore);
    static void resetArticulationOffsets(MasterScore* masterScore);
    static void resetStemLengthsForTwoNoteTrems(MasterScore* masterScore);
    static void replaceStaffTextWithCapo(MasterScore* masterScore);
    static void addMissingInitKeyForTransposingInstrument(MasterScore* score);
    static void resetFramesExclusionFromParts(MasterScore* masterScore);
    static void mapHeaderFooterStyles(MasterScore* masterScore);
    static NoteLine* createNoteLineFromTextLine(TextLine* textLine);
    static void convertTextLineToNoteAnchoredLine(MasterScore* masterScore);
    static void convertLaissezVibArticToTie(MasterScore* masterScore);
    static void removeMMRestElements(MasterScore* masterScore);
};
}
