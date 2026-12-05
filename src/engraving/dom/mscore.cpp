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

#include "mscore.h"

#include "figuredbass.h"
#include "hairpin.h"
#include "ottava.h"
#include "score.h"
#include "spanner.h"
#include "volta.h"

namespace mu::engraving {
bool MScore::debugMode = false;
bool MScore::testMode = false;
bool MScore::testWriteStyleToScore = true;

bool MScore::noHorizontalStretch = false;
bool MScore::noVerticalStretch   = false;
bool MScore::useFallbackFont     = true;

bool MScore::saveTemplateMode = false;
bool MScore::noGui = false;

int MScore::_vRaster;
int MScore::_hRaster;
bool MScore::_verticalOrientation = false;
double MScore::verticalPageGap = 0.35 * DPMM;
double MScore::horizontalPageGapEven = 0.07 * DPMM;
double MScore::horizontalPageGapOdd = 3.5 * DPMM;

bool MScore::warnPitchRange;
bool MScore::warnGuitarBends;
int MScore::pedalEventsMinTicks;

double MScore::nudgeStep;
double MScore::nudgeStep10;

bool MScore::noImages = false;
bool MScore::pdfPrinting = false;
bool MScore::svgPrinting = false;

extern void initDrumset();

EditError MScore::_error { EditError::MS_NO_ERROR };
bool MScore::_errorIsWarning = false;

void MScore::registerUiTypes()
{
#ifndef ENGRAVING_NO_API
    qRegisterMetaType<Spanner::Anchor>("Anchor");
    qRegisterMetaType<SegmentType>("SegmentType");
    qRegisterMetaType<FiguredBassItem::Modifier>("Modifier");
    qRegisterMetaType<FiguredBassItem::Parenthesis>("Parenthesis");
    qRegisterMetaType<FiguredBassItem::ContLine>("ContLine");
    qRegisterMetaType<Volta::Type>("VoltaType");
    qRegisterMetaType<OttavaType>("OttavaType");
    qRegisterMetaType<TrillType>("TrillType");
    qRegisterMetaType<JumpType>("JumpType");
    qRegisterMetaType<MarkerType>("MarkerType");
    qRegisterMetaType<HairpinType>("HairpinType");
    qRegisterMetaType<LyricsSyllabic>("Syllabic");

#endif
}
}
