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

//  This file contains the implementation of an pitch spelling
//  algorithmus from Emilios Cambouropoulos as published in:
//  "Automatic Pitch Spelling: From Numbers to Sharps and Flats"

#include "pitchspelling.h"

#include "translation.h"
#include "types/typesconv.h"

#include "key.h"

#include "log.h"

namespace mu::engraving {
//---------------------------------------------------------
//   tpcIsValid
//---------------------------------------------------------

bool tpcIsValid(int val)
{
    return val >= Tpc::TPC_MIN && val <= Tpc::TPC_MAX;
}

//---------------------------------------------------------
//   step2tpc
//---------------------------------------------------------

int step2tpc(int step, AccidentalVal alter)
{
    //    TPC - tonal pitch classes
    //    "line of fifth's" LOF

    static const int spellings[] = {
        // bbb  bb  b   -   #  ##  ###
        -7,  0,  7, 14, 21, 28, 35,  // C
        -5,  2,  9, 16, 23, 30, 37,  // D
        -3,  4, 11, 18, 25, 32, 39,  // E
        -8, -1,  6, 13, 20, 27, 34,  // F
        -6,  1,  8, 15, 22, 29, 36,  // G
        -4,  3, 10, 17, 24, 31, 38,  // A
        -2,  5, 12, 19, 26, 33, 40,  // B
    };

    int i = (step * TPCS_PER_STEP) + (int(alter) - int(AccidentalVal::MIN));
    assert(i >= 0 && (i < int(sizeof(spellings) / sizeof(*spellings))));
    return spellings[i];
}

static const int tpcByStepAndKey[int(Key::NUM_OF)][STEP_DELTA_OCTAVE] = {
// step          C             D             E             F             G             A             B        Key
    { Tpc::TPC_C_B, Tpc::TPC_D_B, Tpc::TPC_E_B, Tpc::TPC_F_B, Tpc::TPC_G_B, Tpc::TPC_A_B, Tpc::TPC_B_B },  // Cb
    { Tpc::TPC_C_B, Tpc::TPC_D_B, Tpc::TPC_E_B, Tpc::TPC_F,   Tpc::TPC_G_B, Tpc::TPC_A_B, Tpc::TPC_B_B },  // Gb
    { Tpc::TPC_C,   Tpc::TPC_D_B, Tpc::TPC_E_B, Tpc::TPC_F,   TPC_G_B,      Tpc::TPC_A_B, Tpc::TPC_B_B },  // Db
    { Tpc::TPC_C,   Tpc::TPC_D_B, Tpc::TPC_E_B, Tpc::TPC_F,   Tpc::TPC_G,   Tpc::TPC_A_B, Tpc::TPC_B_B },  // Ab
    { Tpc::TPC_C,   Tpc::TPC_D,   Tpc::TPC_E_B, Tpc::TPC_F,   Tpc::TPC_G,   Tpc::TPC_A_B, Tpc::TPC_B_B },  // Eb
    { Tpc::TPC_C,   Tpc::TPC_D,   Tpc::TPC_E_B, Tpc::TPC_F,   Tpc::TPC_G,   Tpc::TPC_A,   Tpc::TPC_B_B },  // B
    { Tpc::TPC_C,   Tpc::TPC_D,   Tpc::TPC_E,   Tpc::TPC_F,   Tpc::TPC_G,   Tpc::TPC_A,   Tpc::TPC_B_B },  // F
    { Tpc::TPC_C,   Tpc::TPC_D,   Tpc::TPC_E,   Tpc::TPC_F,   Tpc::TPC_G,   Tpc::TPC_A,   Tpc::TPC_B },    // C
    { Tpc::TPC_C,   Tpc::TPC_D,   Tpc::TPC_E,   Tpc::TPC_F_S, Tpc::TPC_G,   Tpc::TPC_A,   Tpc::TPC_B },    // G
    { Tpc::TPC_C_S, Tpc::TPC_D,   Tpc::TPC_E,   Tpc::TPC_F_S, Tpc::TPC_G,   Tpc::TPC_A,   Tpc::TPC_B },    // D
    { Tpc::TPC_C_S, Tpc::TPC_D,   Tpc::TPC_E,   Tpc::TPC_F_S, Tpc::TPC_G_S, Tpc::TPC_A,   Tpc::TPC_B },    // A
    { Tpc::TPC_C_S, Tpc::TPC_D_S, Tpc::TPC_E,   Tpc::TPC_F_S, Tpc::TPC_G_S, Tpc::TPC_A,   Tpc::TPC_B },    // E
    { Tpc::TPC_C_S, Tpc::TPC_D_S, Tpc::TPC_E,   Tpc::TPC_F_S, Tpc::TPC_G_S, Tpc::TPC_A_S, Tpc::TPC_B },    // H
    { Tpc::TPC_C_S, Tpc::TPC_D_S, Tpc::TPC_E_S, Tpc::TPC_F_S, Tpc::TPC_G_S, Tpc::TPC_A_S, Tpc::TPC_B },    // F#
    { Tpc::TPC_C_S, Tpc::TPC_D_S, Tpc::TPC_E_S, Tpc::TPC_F_S, Tpc::TPC_G_S, Tpc::TPC_A_S, Tpc::TPC_B_S },  // C#
};

int step2tpcByKey(int step, Key key)
{
    while (step < 0) {
        step += STEP_DELTA_OCTAVE;
    }

    return tpcByStepAndKey[int(clampKey(key)) - int(Key::MIN)][step % STEP_DELTA_OCTAVE];
}

//---------------------------------------------------------
//   tpc2step
//---------------------------------------------------------

int tpc2step(int tpc)
{
    // 14 - C
    // 15 % 7 = 1
    //                                            f  c  g  d  a  e  b
    static const int steps[STEP_DELTA_OCTAVE] = { 3, 0, 4, 1, 5, 2, 6 };
    // TODO: optimize -TCP_MIN
    return steps[(tpc - Tpc::TPC_MIN) % STEP_DELTA_OCTAVE];
// without a table, could also be rendered as:
//      return ((tpc-Tpc::TPC_MIN) * STEP_DELTA_TPC) / STEP_DELTA_OCTAVE + TPC_FIRST_STEP;
}

//---------------------------------------------------------
//   tpc2stepByKey
//---------------------------------------------------------

int tpc2stepByKey(int tpc, Key key, int& alter)
{
    alter = tpc2alterByKey(tpc, key);
    return tpc2step(tpc);
}

//---------------------------------------------------------
//   step2tpc
//---------------------------------------------------------

int step2tpc(const String& stepName, AccidentalVal alter)
{
    if (stepName.isEmpty()) {
        return Tpc::TPC_INVALID;
    }
    int r;
    switch (stepName.at(0).toLower().toAscii()) {
    case 'c': r = 0;
        break;
    case 'd': r = 1;
        break;
    case 'e': r = 2;
        break;
    case 'f': r = 3;
        break;
    case 'g': r = 4;
        break;
    case 'a': r = 5;
        break;
    case 'b': r = 6;
        break;
    default:
        return Tpc::TPC_INVALID;
    }
    return step2tpc(r, alter);
}

//---------------------------------------------------------
//   step2deltaPitchByKey
//
// returns the delta pitch above natural C for the given step in the given key
// step: 0 - 6
// key: -7 - +7
//---------------------------------------------------------

static const int pitchByStepAndKey[int(Key::NUM_OF)][STEP_DELTA_OCTAVE] = {
// step  C   D   E   F   G   A   B           Key
    { -1,  1,  3,  4,  6,  8, 10 },       // Cb
    { -1,  1,  3,  5,  6,  8, 10 },       // Gb
    { 0,  1,  3,  5,  6,  8, 10 },        // Db
    { 0,  1,  3,  5,  7,  8, 10 },        // Ab
    { 0,  2,  3,  5,  7,  8, 10 },        // Eb
    { 0,  2,  3,  5,  7,  9, 10 },        // B
    { 0,  2,  4,  5,  7,  9, 10 },        // F
    { 0,  2,  4,  5,  7,  9, 11 },        // C
    { 0,  2,  4,  6,  7,  9, 11 },        // G
    { 1,  2,  4,  6,  7,  9, 11 },        // D
    { 1,  2,  4,  6,  8,  9, 11 },        // A
    { 1,  3,  4,  6,  8,  9, 11 },        // E
    { 1,  3,  4,  6,  8, 10, 11 },        // H
    { 1,  3,  5,  6,  8, 10, 11 },        // F#
    { 1,  3,  5,  6,  8, 10, 12 },        // C#
};

int step2deltaPitchByKey(int step, Key key)
{
    while (step < MIN_STEP) {
        step += STEP_DELTA_OCTAVE;
    }
    return pitchByStepAndKey[int(clampKey(key)) - int(Key::MIN)][step % STEP_DELTA_OCTAVE];
}

//---------------------------------------------------------
//   tpc2pitch
//---------------------------------------------------------

int tpc2pitch(int tpc)
{
    assert(tpcIsValid(tpc));

    static int pitches[] = {
//step: F   C   G   D   A   E   B
        2, -3,  4, -1,  6,  1,  8,     // bbb
        3, -2,  5,  0,  7,  2,  9,     // bb
        4, -1,  6,  1,  8,  3, 10,     // b
        5,  0,  7,  2,  9,  4, 11,     // -
        6,  1,  8,  3, 10,  5, 12,     // #
        7,  2,  9,  4, 11,  6, 13,     // ##
        8,  3, 10,  5, 12,  7, 14      // ###
    };
    return pitches[tpc - Tpc::TPC_MIN];
}

//---------------------------------------------------------
//   tpc2alterByKey
//
// returns the alteration (-3 to 3) of a given tpc in the given key
// to understand the formula:
//    in the highest key (C#Maj), each of the first 7 tpcs (Fbb to Bbb; tpc-Tpc::TPC_MIN: 0 to 7)
//          is 3 semitones below its key degree (alter = -3)
//    the second 7 tpcs (Fb to Bb; tpc-Tpc::TPC_MIN: 8 to 13) are 2 semitones below (alter = -2) and so on up to 1
//    thus, for C#Maj:
// (1)      (tpc-Tpc::TPC_MIN) - 0         =  0 to 34 (for tcp-TCP_MIN from 0 to 34)
// (2)      (tpc-Tpc::TPC_MIN) - 0) / 7    =  0 to 4  (for each settuple of tcp's) and finally
// (3)      (tcp-Tpc::TPC_MIN) - 0) / 7 -3 = -3 to 1  (for each settuple of tcp's)
//          where 0 = Key::C_S - Key::MAX
//    for each previous key, the result of (1) increases by 1 and the classes of alter are shifted 1 TPC 'up':
//          F#Maj: Fbb-Ebb => -3, Bbb to Eb => -2 and so on
//          BMaj:  Fbb-Abb => -3, Ebb to Ab => -2 and so on
//          and so on
//    thus, for any 'key', the formula is:
//          ((tcp-Tpc::TPC_MIN) - (key-Key::MAX)) / TCP_DELTA_SEMITONE - 3
//---------------------------------------------------------

int tpc2alterByKey(int tpc, Key key)
{
    return (tpc - int(key) - int(Tpc::TPC_MIN) + int(Key::MAX)) / TPC_DELTA_SEMITONE - (int(AccidentalVal::MAX) + 1);
}

//---------------------------------------------------------
//   tpc2name
//    return note name
//---------------------------------------------------------

String tpc2name(int tpc, NoteSpellingType noteSpelling, NoteCaseType noteCase, bool explicitAccidental, bool full)
{
    String s;
    String acc;
    tpc2name(tpc, noteSpelling, noteCase, s, acc, explicitAccidental, full);
    return s + (explicitAccidental ? u" " : u"") + acc;
}

//---------------------------------------------------------
//   tpc2name
//---------------------------------------------------------

void tpc2name(int tpc, NoteSpellingType noteSpelling, NoteCaseType noteCase, String& s, String& acc, bool explicitAccidental, bool full)
{
    AccidentalVal accVal;
    tpc2name(tpc, noteSpelling, noteCase, s, accVal);
    switch (accVal) {
    case AccidentalVal::FLAT3:
        if (explicitAccidental) {
            acc = muse::mtrc("engraving", TConv::userName(AccidentalVal::FLAT3, full));
        } else if (noteSpelling == NoteSpellingType::GERMAN_PURE) {
            switch (tpc) {
            case TPC_A_BBB: acc = u"sasas";
                break;
            case TPC_E_BBB: acc = u"seses";
                break;
            default: acc = u"eseses";
            }
        } else {
            acc = u"bbb";
        }
        break;
    case AccidentalVal::FLAT2:
        if (explicitAccidental) {
            acc = muse::mtrc("engraving", TConv::userName(AccidentalVal::FLAT2, full));
        } else if (noteSpelling == NoteSpellingType::GERMAN_PURE) {
            switch (tpc) {
            case TPC_A_BB: acc = u"sas";
                break;
            case TPC_E_BB: acc = u"ses";
                break;
            default: acc = u"eses";
            }
        } else {
            acc = u"bb";
        }
        break;
    case AccidentalVal::FLAT:
        if (explicitAccidental) {
            acc = muse::mtrc("engraving", TConv::userName(AccidentalVal::FLAT, full));
        } else if (noteSpelling == NoteSpellingType::GERMAN_PURE) {
            acc = (tpc == TPC_A_B || tpc == TPC_E_B) ? u"s" : u"es";
        } else {
            acc = u"b";
        }
        break;
    case  AccidentalVal::NATURAL: acc = u"";
        break;
    case  AccidentalVal::SHARP:
        if (explicitAccidental) {
            acc = muse::mtrc("engraving", TConv::userName(AccidentalVal::SHARP, full));
        } else {
            acc = (noteSpelling == NoteSpellingType::GERMAN_PURE) ? u"is" : u"#";
        }
        break;
    case  AccidentalVal::SHARP2:
        if (explicitAccidental) {
            acc = muse::mtrc("engraving", TConv::userName(AccidentalVal::SHARP2, full));
        } else {
            acc = (noteSpelling == NoteSpellingType::GERMAN_PURE) ? u"isis" : u"##";
        }
        break;
    case AccidentalVal::SHARP3:
        if (explicitAccidental) {
            acc = muse::mtrc("engraving", TConv::userName(AccidentalVal::SHARP3, full));
        } else {
            acc = (noteSpelling == NoteSpellingType::GERMAN_PURE) ? u"isisis" : u"###";
        }
        break;
    default:
        LOGD("tpc2name(%d): acc %d", tpc, static_cast<int>(accVal));
        acc = u"";
        break;
    }
}

//---------------------------------------------------------
//   tpc2name
//---------------------------------------------------------

void tpc2name(int tpc, NoteSpellingType noteSpelling, NoteCaseType noteCase, String& s, AccidentalVal& acc)
{
    const char names[]  = "FCGDAEB";
    const char gnames[] = "FCGDAEH";
    const String snames[] = { u"Fa", u"Do", u"Sol", u"Re", u"La", u"Mi", u"Si" };

    acc = tpc2alter(tpc);
    int idx = (tpc - Tpc::TPC_MIN) % TPC_DELTA_SEMITONE;
    switch (noteSpelling) {
    case NoteSpellingType::GERMAN:
    case NoteSpellingType::GERMAN_PURE:
        s = String(Char::fromAscii(gnames[idx]));
        if (s == "H" && acc == AccidentalVal::FLAT) {
            s = u"B";
            if (noteSpelling == NoteSpellingType::GERMAN_PURE) {
                acc = AccidentalVal::NATURAL;
            }
        }
        break;
    case NoteSpellingType::SOLFEGGIO:
        s = snames[idx];
        break;
    case NoteSpellingType::FRENCH:
        s = snames[idx];
        if (s == u"Re") {
            s = u"Ré";
        }
        break;
    default:
        s = String(Char::fromAscii(names[idx]));
        break;
    }
    switch (noteCase) {
    case NoteCaseType::LOWER: s = s.toLower();
        break;
    case NoteCaseType::UPPER: s = s.toUpper();
        break;
    case NoteCaseType::CAPITAL:
    case NoteCaseType::AUTO:
    default:
        break;
    }
}

//---------------------------------------------------------
//   tpc2stepName
//---------------------------------------------------------

Char tpc2stepName(int tpc)
{
    static const String names = u"FCGDAEB";
    return names.at((tpc - Tpc::TPC_MIN) % 7);
}

String tpcUserName(int tpc, int pitch, bool explicitAccidental, bool full)
{
    String pitchStr = tpc2name(tpc, NoteSpellingType::STANDARD, NoteCaseType::AUTO, explicitAccidental, full);
    if (!explicitAccidental) {
        pitchStr.replace(u"b", u"♭");
        pitchStr.replace(u"#", u"♯");
    }

    const String octaveStr = String::number(((pitch - static_cast<int>(tpc2alter(tpc))) / PITCH_DELTA_OCTAVE) - 1);

    return pitchStr + octaveStr;
}

//---------------------------------------------------------
//   pitch2tpc2
//---------------------------------------------------------

// pitch2tpc2(pitch, false) replaced by pitch2tpc(pitch, Key::C, Prefer::FLATS)
// pitch2tpc2(pitch, true) replaced by pitch2tpc(pitch, Key::C, Prefer::SHARPS)

//---------------------------------------------------------
//   pitch2tpc
//    preferred pitch spelling depending on key
//    key -7 to +7
//
// The value of prefer sets the preferred mix of flats and sharps
// for pitches that are non-diatonic in the key specified, by
// positioning the window along the tpc sequence.
//
// Scale tones are the range shown in [ ].
// A value of 8 (Prefer::FLATS) specifies 5b 2b 6b 3b 7b [4 1 5 2 6 3 7]
// A value of 11 (Prefer::NEAREST) specifies 3b 7b [4 1 5 2 6 3 7] 4# 1# 5#
// A value of 13 (Prefer::SHARPS) specifies [4 1 5 2 6 3 7] 4# 1# 5# 2# 6#
//
// Examples for Prefer::NEAREST (n indicates explicit natural):
// C major will use Eb Bb [F C G D A E B] F# C# G#.
// E major will use Gn Dn [A E B F# C# G# D#] A# E# B#.
// F# major will use An En [B F# C# G# D# A# E#] B# Fx Cx.
// Eb major will use Gb Db [Ab Eb Bb F C G D] An En Bn.
// Gb major will use Bbb Fb [Cb Gb Db Ab Eb Bb F] Cn Gn Dn.
//---------------------------------------------------------

int pitch2tpc(int pitch, Key key, Prefer prefer)
{
    return (pitch * 7 + 26 - (int(prefer) + int(key))) % 12 + (int(prefer) + int(key));
}

//---------------------------------------------------------
//   pitch2absStepByKey
//    absolute step (C0 = 0, D0 = 1, ... C1 = 7, D2 = 8, ...) for a pitch/tpc according to key
//    if pAlter not null, returns in it the alteration with respect to the corresponding key degree (-3 to 3)
//    (for instance, an F in GMaj yields alteration -1 i.e. 1 semitone below corresp. deg. of GMaj which is F#)
//    key: between Key::MIN and Key::MAX
//---------------------------------------------------------

int pitch2absStepByKey(int pitch, int tpc, Key key, int& alter)
{
    // sanitize input data
    pitch = clampPitchOctaved(pitch);
    tpc = clampEnharmonic(tpc);
    key = clampKey(key);

    int octave = (pitch - int(tpc2alter(tpc))) / PITCH_DELTA_OCTAVE;
    int step = tpc2step(tpc);
    alter = tpc2alterByKey(tpc, key);
    return octave * STEP_DELTA_OCTAVE + step;
}

static int jianpuModeDegreeOffset(KeyMode mode)
{
    switch (mode) {
    case KeyMode::DORIAN: return 1;
    case KeyMode::PHRYGIAN: return 2;
    case KeyMode::LYDIAN: return 3;
    case KeyMode::MIXOLYDIAN: return 4;
    case KeyMode::AEOLIAN: return 5;
    case KeyMode::MINOR: return 5;
    case KeyMode::LOCRIAN: return 6;
    case KeyMode::UNKNOWN:
    case KeyMode::NONE:
    case KeyMode::MAJOR:
    case KeyMode::IONIAN:
        return 0;
    }
    return 0;
}

static const int* jianpuModeIntervals(KeyMode mode)
{
    static const int ionian[] = { 0, 2, 4, 5, 7, 9, 11 };
    static const int dorian[] = { 0, 2, 3, 5, 7, 9, 10 };
    static const int phrygian[] = { 0, 1, 3, 5, 7, 8, 10 };
    static const int lydian[] = { 0, 2, 4, 6, 7, 9, 11 };
    static const int mixolydian[] = { 0, 2, 4, 5, 7, 9, 10 };
    static const int aeolian[] = { 0, 2, 3, 5, 7, 8, 10 };
    static const int locrian[] = { 0, 1, 3, 5, 6, 8, 10 };

    switch (mode) {
    case KeyMode::DORIAN: return dorian;
    case KeyMode::PHRYGIAN: return phrygian;
    case KeyMode::LYDIAN: return lydian;
    case KeyMode::MIXOLYDIAN: return mixolydian;
    case KeyMode::AEOLIAN: return aeolian;
    case KeyMode::MINOR: return aeolian;
    case KeyMode::LOCRIAN: return locrian;
    case KeyMode::UNKNOWN:
    case KeyMode::NONE:
    case KeyMode::MAJOR:
    case KeyMode::IONIAN:
        return ionian;
    }
    return ionian;
}

static int normalizeJianpuAlteration(int alteration)
{
    while (alteration > 6) {
        alteration -= 12;
    }
    while (alteration < -6) {
        alteration += 12;
    }
    return alteration;
}

int jianpuTonicTpc(Key relativeMajorKey, KeyMode mode)
{
    static const int majorScaleSemitones[] = { 0, 2, 4, 5, 7, 9, 11 };

    const int degreeOffset = jianpuModeDegreeOffset(mode);
    const int relativeMajorTpc = key2Tpc(relativeMajorKey);
    const int relativeMajorStep = tpc2step(relativeMajorTpc);
    const int tonicStep = (relativeMajorStep + degreeOffset) % STEP_DELTA_OCTAVE;
    const int relativeMajorPitch = (majorScaleSemitones[relativeMajorStep] + int(tpc2alter(relativeMajorTpc)) + 12) % 12;
    const int tonicPitch = (relativeMajorPitch + majorScaleSemitones[degreeOffset]) % 12;
    const int tonicAlteration = normalizeJianpuAlteration(tonicPitch - majorScaleSemitones[tonicStep]);

    return step2tpc(tonicStep, AccidentalVal(tonicAlteration));
}

void tpc2Jianpu(int tpc, int tonicTpc, KeyMode mode, String& accName, String& stepName)
{
    static const int majorScaleSemitones[] = { 0, 2, 4, 5, 7, 9, 11 };
    static const String stepNames = u"1234567";

    tpc = clampEnharmonic(tpc);
    tonicTpc = clampEnharmonic(tonicTpc);
    const int tonicStep = tpc2step(tonicTpc);
    const int noteStep = tpc2step(tpc);
    const int scaleDegree = (noteStep - tonicStep + STEP_DELTA_OCTAVE) % STEP_DELTA_OCTAVE;
    const int jianpuDegree = (jianpuModeDegreeOffset(mode) + scaleDegree) % STEP_DELTA_OCTAVE;
    stepName = stepNames.at(jianpuDegree);

    const int* modeIntervals = jianpuModeIntervals(mode);
    const int tonicPitch = (majorScaleSemitones[tonicStep] + int(tpc2alter(tonicTpc)) + 12) % 12;
    const int expectedPitch = (tonicPitch + modeIntervals[scaleDegree]) % 12;
    const int expectedAlteration = normalizeJianpuAlteration(expectedPitch - majorScaleSemitones[noteStep]);
    const int alteration = int(tpc2alter(tpc)) - expectedAlteration;

    accName = String();
    const Char accidental = alteration < 0 ? Char(u'b') : Char(u'#');
    for (int i = 0; i < std::abs(alteration); ++i) {
        accName.append(accidental);
    }
}

int pitch2JianpuOctave(int pitch, int tpc, int tonicTpc, KeyMode mode, int referenceOctaveOffset)
{
    tonicTpc = clampEnharmonic(tonicTpc);
    tpc = clampEnharmonic(tpc);
    const int noteOctave = (clampPitchOctaved(pitch) - int(tpc2alter(tpc))) / PITCH_DELTA_OCTAVE;
    const int noteAbsStep = noteOctave * STEP_DELTA_OCTAVE + tpc2step(tpc);
    // Diatonic offset from the mode tonic to Jianpu "1" (e.g. offset is 2 from A to C in A minor).
    const int jianpu1Offset = (STEP_DELTA_OCTAVE - jianpuModeDegreeOffset(mode)) % STEP_DELTA_OCTAVE;
    const int jianpu1Step = (tpc2step(tonicTpc) + jianpu1Offset) % STEP_DELTA_OCTAVE;
    const int jianpu1PitchClass = (tpc2pitch(tonicTpc) + jianpuModeIntervals(mode)[jianpu1Offset]
                                   + PITCH_DELTA_OCTAVE) % PITCH_DELTA_OCTAVE;
    const int jianpu1NaturalPitch = tpc2pitch(step2tpc(jianpu1Step, AccidentalVal::NATURAL));
    const int jianpu1Pitch = jianpu1NaturalPitch + normalizeJianpuAlteration(jianpu1PitchClass - jianpu1NaturalPitch);
    // Keep the undotted "1" in Bb3-A4, accounting for its written note name.
    const int jianpu1OctaveOffset = jianpu1Pitch > tpc2pitch(TPC_A) ? -1
                                    : jianpu1Pitch < tpc2pitch(TPC_B_B) - PITCH_DELTA_OCTAVE ? 1 : 0;
    constexpr int JIANPU_BASE_OCTAVE_INDEX = 5; // C4: MIDI 60 / 12.
    const int referenceOctaveIndex = JIANPU_BASE_OCTAVE_INDEX + referenceOctaveOffset + jianpu1OctaveOffset;
    const int jianpu1AbsStep = referenceOctaveIndex * STEP_DELTA_OCTAVE + jianpu1Step;
    const int relativeStep = noteAbsStep - jianpu1AbsStep;
    return relativeStep >= 0 ? relativeStep / STEP_DELTA_OCTAVE : (relativeStep + 1) / STEP_DELTA_OCTAVE - 1;
}

int pitch2JianpuOctave(int pitch, int tpc, Key key, KeyMode mode, int referenceOctaveOffset)
{
    return pitch2JianpuOctave(pitch, tpc, key2Tpc(key), mode, referenceOctaveOffset);
}

void jianpuKeyMapping(const KeySigEvent& ks, KeyMode& mode, int& tonicTpc)
{
    if (ks.jianpuNumbering() == JianpuNumbering::CUSTOM) {
        mode = ks.jianpuTonicMode();
        tonicTpc = key2Tpc(ks.jianpuTonicKey());
    } else {
        mode = ks.mode();
        tonicTpc = jianpuTonicTpc(ks.key(), mode);
    }
}

//---------------------------------------------------------
//   jianpuAccidentalMark
//    Converts the ASCII accidental spelling returned by tpc2Jianpu (e.g.
//    "#", "bb") into the display form used next to a Jianpu digit.
//---------------------------------------------------------

String jianpuAccidentalMark(const String& accName)
{
    String mark = accName;
    mark.replace(u"b", u"♭");
    mark.replace(u"#", u"♯");
    return mark;
}

//---------------------------------------------------------
//   jianpuKeyLabel
//    Computes the Jianpu key-signature label (e.g. "1=C", "6=A"). An unset
//    (UNKNOWN) or atonal (NONE) mode in Follow-score-key numbering falls
//    back to the same major mapping already used for note digits, since the
//    key signature alone can't distinguish a major key from its relative minor.
//---------------------------------------------------------

String jianpuKeyLabel(const KeySigEvent& ks)
{
    KeyMode mode;
    int tonicTpc;
    jianpuKeyMapping(ks, mode, tonicTpc);

    const int degree = jianpuModeDegreeOffset(mode) + 1;
    String tonicName = tpc2name(tonicTpc, NoteSpellingType::STANDARD, NoteCaseType::AUTO);
    tonicName = jianpuAccidentalMark(tonicName);

    return String(u"%1=%2").arg(String::number(degree), tonicName);
}

//---------------------------------------------------------
//   absStep2pitchByKey
//    the default pitch for the given absolute step in the given key
//---------------------------------------------------------

int absStep2pitchByKey(int step, Key key)
{
    // sanitize input data
    if (step < MIN_STEP) {
        step += STEP_DELTA_OCTAVE;
    }
    if (step > MAX_STEP) {
        step -= STEP_DELTA_OCTAVE;
    }
    key = clampKey(key);

    int octave = step / STEP_DELTA_OCTAVE;
    int deltaPitch = step2deltaPitchByKey(step % STEP_DELTA_OCTAVE, key);
    return octave * PITCH_DELTA_OCTAVE + deltaPitch;
}

//---------------------------------------------------------
//   tpc2degree
//    the scale degree of a TPC for a given Key
//---------------------------------------------------------

int tpc2degree(int tpc, Key key)
{
    static const String names(u"CDEFGAB");
    static const String scales(u"CGDAEBFCGDAEBFC");
    Char scale = scales.at(int(key) + 7);
    Char stepName = tpc2stepName(tpc);
    return (names.indexOf(stepName) - names.indexOf(scale) + 28) % 7;
}

//---------------------------------------------------------
//   tpcInterval
///   Finds tpc of a note based on an altered interval
///   from a starting note
//---------------------------------------------------------

int tpcInterval(int startTpc, int interval, int alter)
{
    assert(interval > 0);
    static const int intervals[7] = {
//          1  2  3   4  5  6  7
        0, 2, 4, -1, 1, 3, 5
    };

    //ensure that we don't have anything more than double sharp or double flat
    //(I know, breaking some convention, but it's the best we can do for now)
    return clampEnharmonic(startTpc + intervals[(interval - 1) % 7] + alter * TPC_DELTA_SEMITONE);
}

//---------------------------------------------------------
//   step2pitchInterval
///   Finds pitch between notes a specified altered interval away
///
///   For example:
///         step = 3, alter = 0 means major 3rd
///         step = 5, alter = -1 means diminished 5
///         step = 6, alter = 2 means augmented sixth
//---------------------------------------------------------

int step2pitchInterval(int step, int alter)
{
    assert(step > 0);
    static const int intervals[7] = {
//          1  2  3  4  5  6  7
        0, 2, 4, 5, 7, 9, 11
    };

    return intervals[(step - 1) % 7] + alter;
}

void tpc2Function(int tpc, Key key, String& accName, String& stepName)
{
    if (key == Key::INVALID) {
        LOGD() << "Invalid key";
        return;
    }
    int step = tpc2degree(tpc, key);
    static const String stepNames = u"1234567";
    assert(step < (int)stepNames.size());
    stepName = stepNames.at(step);

    int alter = tpc2alterByKey(tpc, key);
    int accidentalNo = std::abs(alter);
    accName = String();
    bool flat = alter < 0;
    for (int i = 0; i < accidentalNo; i++) {
        accName.append(flat ? u"b" : u"#");
    }
}

String tpc2Function(int tpc, Key key)
{
    String accStr;
    String stepStr;
    tpc2Function(tpc, key, accStr, stepStr);
    return accStr + stepStr;
}

//----------------------------------------------
//   function2Tpc
///   might be temporary, just used to parse nashville notation now
///
//----------------------------------------------

int function2Tpc(const String& s, Key key)
{
    size_t idx = 0;
    return function2Tpc(s, key, idx);
}

int function2Tpc(const String& s, Key key, size_t& idx)
{
    // TODO - PHV: allow for alternate spellings
    int alter = 0;
    int step;

    if (!s.isEmpty() && s.at(0).isDigit()) {
        step = s.at(0).digitValue();
        idx = 1;
    } else if (s.size() > 1) {
        constexpr int NUM_LEN = 1;
        size_t accIdx = s.size() - NUM_LEN;
        String acc = s.left(accIdx);
        String num = s.right(NUM_LEN);
        if (num.size() > NUM_LEN || num.empty() || !num.at(0).isDigit()) {
            return Tpc::TPC_INVALID;
        }

        step = num.at(0).digitValue();
        idx = NUM_LEN;
        if (acc.startsWith(u"bb")) {
            alter = -2;
            idx += 2;
        } else if (acc.startsWith(u"b")) {
            alter = -1;
            idx += 1;
        } else if (acc.startsWith(u"#")) {
            alter = 1;
            idx += 1;
        } else if (acc.startsWith(u"##")) {
            alter = 2;
            idx += 2;
        }
    } else {
        return Tpc::TPC_INVALID;
    }

    int keyTpc = int(key) + 14;   //tpc of key (ex. F# major would be Tpc::F_S)
    int tpc = tpcInterval(keyTpc, step, alter);
    return tpc;
}

//---------------------------------------------------------
//   convertNote
//    convert something like "C#" into tpc 21
//---------------------------------------------------------
int convertNote(const String& s, NoteSpellingType noteSpelling, NoteCaseType& noteCase, size_t& idx)
{
    bool useGerman = false;
    bool useSolfeggio = false;
    static const int spellings[] = {
        // bb  b   -   #  ##
        0,  7, 14, 21, 28,      // C
        2,  9, 16, 23, 30,      // D
        4, 11, 18, 25, 32,      // E
        -1,  6, 13, 20, 27,     // F
        1,  8, 15, 22, 29,      // G
        3, 10, 17, 24, 31,      // A
        5, 12, 19, 26, 33,      // B
    };
    if (s.empty()) {
        return Tpc::TPC_INVALID;
    }
    noteCase = s.at(0).isLower() ? NoteCaseType::LOWER : NoteCaseType::CAPITAL;
    int acci;
    switch (noteSpelling) {
    case NoteSpellingType::SOLFEGGIO:
    case NoteSpellingType::FRENCH:
        useSolfeggio = true;
        if (s.startsWith(u"sol", muse::CaseInsensitive)) {
            acci = 3;
        } else {
            acci = 2;
        }
        break;
    case NoteSpellingType::GERMAN:
    case NoteSpellingType::GERMAN_PURE:
        useGerman = true;
    // fall through
    default:
        acci = 1;
    }
    idx = acci;
    int alter = 0;
    size_t n = s.size();
    String acc = s.right(n - acci);
    if (!acc.empty()) {
        if (acc.startsWith(u"bb")) {
            alter = -2;
            idx += 2;
        } else if (acc.startsWith(u"b")) {
            alter = -1;
            idx += 1;
        } else if (useGerman && acc.startsWith(u"eses")) {
            alter = -2;
            idx += 4;
        } else if (useGerman && (acc.startsWith(u"ses") || acc.startsWith(u"sas"))) {
            alter = -2;
            idx += 3;
        } else if (useGerman && acc.startsWith(u"es")) {
            alter = -1;
            idx += 2;
        } else if (useGerman && acc.startsWith(u"s") && !acc.startsWith(u"su")) {
            alter = -1;
            idx += 1;
        } else if (acc.startsWith(u"##")) {
            alter = 2;
            idx += 2;
        } else if (acc.startsWith(u"x")) {
            alter = 2;
            idx += 1;
        } else if (acc.startsWith(u"#")) {
            alter = 1;
            idx += 1;
        } else if (useGerman && acc.startsWith(u"isis")) {
            alter = 2;
            idx += 4;
        } else if (useGerman && acc.startsWith(u"is")) {
            alter = 1;
            idx += 2;
        }
    }
    int r;
    if (useGerman) {
        switch (s.at(0).toLower().toAscii()) {
        case 'c':   r = 0;
            break;
        case 'd':   r = 1;
            break;
        case 'e':   r = 2;
            break;
        case 'f':   r = 3;
            break;
        case 'g':   r = 4;
            break;
        case 'a':   r = 5;
            break;
        case 'h':   r = 6;
            break;
        case 'b':
            if (alter && alter != -1) {
                return Tpc::TPC_INVALID;
            }
            r = 6;
            alter = -1;
            break;
        default:
            return Tpc::TPC_INVALID;
        }
    } else if (useSolfeggio) {
        if (s.size() < 2) {
            return Tpc::TPC_INVALID;
        }
        if (s.at(1).isUpper()) {
            noteCase = NoteCaseType::UPPER;
        }
        String ss = s.toLower().left(2);
        if (ss == "do") {
            r = 0;
        } else if (ss == "re" || ss == "ré") {
            r = 1;
        } else if (ss == "mi") {
            r = 2;
        } else if (ss == "fa") {
            r = 3;
        } else if (ss == "so") {    // sol, but only check first 2 characters
            r = 4;
        } else if (ss == "la") {
            r = 5;
        } else if (ss == "si") {
            r = 6;
        } else {
            return Tpc::TPC_INVALID;
        }
    } else {
        switch (s.at(0).toLower().toAscii()) {
        case 'c':   r = 0;
            break;
        case 'd':   r = 1;
            break;
        case 'e':   r = 2;
            break;
        case 'f':   r = 3;
            break;
        case 'g':   r = 4;
            break;
        case 'a':   r = 5;
            break;
        case 'b':   r = 6;
            break;
        default:    return Tpc::TPC_INVALID;
        }
    }
    r = spellings[r * 5 + alter + 2];
    return r;
}

int clampEnharmonic(int tpc, bool useDoubleSharpsFlats)
{
    while (tpc > (useDoubleSharpsFlats ? Tpc::TPC_MAX : Tpc::TPC_B_S)) {
        tpc -= TPC_DELTA_ENHARMONIC;
    }
    while (tpc < (useDoubleSharpsFlats ? Tpc::TPC_MIN : Tpc::TPC_F_B)) {
        tpc += TPC_DELTA_ENHARMONIC;
    }
    return tpc;
}

int clampPitch(int pitch)
{
    return std::clamp(pitch, MIN_PITCH, MAX_PITCH);
}

int clampPitchOctaved(int pitch)
{
    while (pitch > MAX_PITCH) {
        pitch -= PITCH_DELTA_OCTAVE;
    }
    while (pitch < MIN_PITCH) {
        pitch += PITCH_DELTA_OCTAVE;
    }
    return pitch;
}

Key clampKey(Key key, PreferSharpFlat prefer)
{
    Key smallest = Key::G_B;
    Key largest = Key::F_S;

    if (prefer != PreferSharpFlat::AUTO) {
        smallest = (prefer == PreferSharpFlat::SHARPS) ? Key::A_B : Key::MIN;
        largest  = (prefer == PreferSharpFlat::FLATS) ? Key::E : Key::MAX;
    }

    while (key < smallest) {
        key += Key::DELTA_ENHARMONIC;
    }
    while (key > largest) {
        key -= Key::DELTA_ENHARMONIC;
    }

    return key;
}

int key2Tpc(Key key)
{
    return (int)key + KEY_TO_TPC_OFFSET;
}

Key tpc2Key(int tpc)
{
    return Key(tpc - KEY_TO_TPC_OFFSET);
}
}
