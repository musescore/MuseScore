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

#include "global/containers.h"

#include "engraving/editing/editerror.h"
#include "engraving/types/constants.h"
#include "engraving/types/types.h"

namespace mu::engraving {
inline constexpr track_idx_t staff2track(staff_idx_t staffIdx, voice_idx_t voiceIdx = 0)
{
    return staffIdx != muse::nidx ? staffIdx * MAX_VOICES + voiceIdx : muse::nidx;
}

inline constexpr staff_idx_t track2staff(track_idx_t track)
{
    return track != muse::nidx ? track / MAX_VOICES : muse::nidx;
}

inline constexpr voice_idx_t track2voice(track_idx_t track)
{
    return track != muse::nidx ? track % MAX_VOICES : muse::nidx;
}

inline constexpr track_idx_t trackZeroVoice(track_idx_t track)
{
    return track != muse::nidx ? (track / MAX_VOICES) * MAX_VOICES : muse::nidx;
}

inline constexpr bool isUpVoice(voice_idx_t voiceIdx)
{
    return !(voiceIdx & 1);
}

inline constexpr bool isDownVoice(voice_idx_t voiceIdx)
{
    return voiceIdx & 1;
}

static constexpr int MAX_HEADERS = 3;
static constexpr int MAX_FOOTERS = 3;

// UNIVERSAL UNITS
static constexpr double INCH      = 25.4; // millimitres per inch
static constexpr double PPI       = 72.0; // typographical points per inch

// INTERNAL DRAWING UNITS
static constexpr double DPI = 1200;
static constexpr double DPMM = DPI / INCH;

static constexpr double UI_ICONS_DEFAULT_FONT_SIZE = 12.0;

static constexpr int MAX_STAVES = 4;

static constexpr char mimeSymbolFormat[]     = "application/musescore/symbol";
static constexpr char mimeSymbolListFormat[] = "application/musescore/symbollist";
static constexpr char mimeStaffListFormat[]  = "application/musescore/stafflist";

static constexpr int INVALID_STRING_INDEX = -1; // no ordinal for a physical string (0 = topmost in instrument)
static constexpr int INVALID_FRET_INDEX   = -1; // no ordinal for a fret

static constexpr muse::ID INVALID_ID = 0;

//---------------------------------------------------------
//   TransposeDirection
//---------------------------------------------------------

enum class TransposeDirection : char {
    UP, DOWN, CLOSEST, UNKNOWN
};

//---------------------------------------------------------
//   TransposeMode
//---------------------------------------------------------

enum class TransposeMode : char {
    TO_KEY, BY_INTERVAL, DIATONICALLY, UNKNOWN
};

//---------------------------------------------------------
//   SelectType
//---------------------------------------------------------

enum class SelectType : char {
    SINGLE, RANGE, ADD, REPLACE
};

//---------------------------------------------------------
//   OffsetType
//---------------------------------------------------------

enum class OffsetType : unsigned char {
    ABS,         ///< offset in point units
    SPATIUM      ///< offset in staff space units
};

//---------------------------------------------------------
//   MScore
//    MuseScore application object
//---------------------------------------------------------

class MScore
{
    static int _hRaster, _vRaster;
    static bool _verticalOrientation;

public:

    static EditError _error;
    static bool _errorIsWarning;

    static void registerUiTypes();

    static double hRaster() { return _hRaster; }
    static double vRaster() { return _vRaster; }
    static void setHRaster(int val) { _hRaster = val; }
    static void setVRaster(int val) { _vRaster = val; }
    static void setNudgeStep(double val) { nudgeStep = val; }
    static void setNudgeStep10(double val) { nudgeStep10 = val; }

    static bool verticalOrientation() { return _verticalOrientation; }
    static void setVerticalOrientation(bool val) { _verticalOrientation = val; }

    static bool warnPitchRange;
    static bool warnGuitarBends;
    static int pedalEventsMinTicks;

    static double nudgeStep;
    static double nudgeStep10;

// #ifndef NDEBUG
    static bool noHorizontalStretch;
    static bool noVerticalStretch;
    static bool useFallbackFont;
// #endif
    static bool debugMode;
    static bool testMode;
    static bool testWriteStyleToScore;

    static bool saveTemplateMode;
    static bool noGui;

    static bool noImages;

    static bool pdfPrinting;
    static bool svgPrinting;

    static double verticalPageGap;
    static double horizontalPageGapEven;
    static double horizontalPageGapOdd;

    static void setError(EditError e, bool warning = false) { _error = e; _errorIsWarning = warning; }
};
} // namespace mu::engraving
