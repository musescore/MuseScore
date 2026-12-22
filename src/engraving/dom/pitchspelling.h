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

#include <bitset>

#include "types/string.h"
#include "../types/types.h"
#include "key.h"

namespace mu::engraving {
class MidiNote;
class Note;
enum class Key : signed char;

static constexpr int INVALID_PITCH = -1;
static constexpr int MIN_PITCH     = 0;
static constexpr int MAX_PITCH     = 127;

using PitchSet = std::bitset<MAX_PITCH + 1>;

// a list of tpc's, with legal ranges, not really an enum, so no way to convert into a class
enum Tpc : signed char {
    TPC_INVALID = -9,
    TPC_F_BBB, TPC_C_BBB, TPC_G_BBB, TPC_D_BBB, TPC_A_BBB, TPC_E_BBB, TPC_B_BBB,
    TPC_F_BB,  TPC_C_BB,  TPC_G_BB,  TPC_D_BB,  TPC_A_BB,  TPC_E_BB,  TPC_B_BB,
    TPC_F_B,   TPC_C_B,   TPC_G_B,   TPC_D_B,   TPC_A_B,   TPC_E_B,   TPC_B_B,
    TPC_F,     TPC_C,     TPC_G,     TPC_D,     TPC_A,     TPC_E,     TPC_B,
    TPC_F_S,   TPC_C_S,   TPC_G_S,   TPC_D_S,   TPC_A_S,   TPC_E_S,   TPC_B_S,
    TPC_F_SS,  TPC_C_SS,  TPC_G_SS,  TPC_D_SS,  TPC_A_SS,  TPC_E_SS,  TPC_B_SS,
    TPC_F_SSS, TPC_C_SSS, TPC_G_SSS, TPC_D_SSS, TPC_A_SSS, TPC_E_SSS, TPC_B_SSS,
    TPC_MIN = TPC_F_BBB,
    TPC_MAX = TPC_B_SSS
};

static constexpr int TPC_DELTA_SEMITONE   = 7;    // the delta in tpc value to go 1 semitone up or down
static constexpr int TPC_DELTA_ENHARMONIC = 12;   // the delta in tpc value to reach the next (or prev) enharmonic spelling
//static constexpr int TPC_FIRST_STEP       = 3;  // the step of the first valid tpc (= F = step 3)
static constexpr int PITCH_DELTA_OCTAVE   = 12;   // the delta in pitch value to go 1 octave up or down
static constexpr int STEP_DELTA_OCTAVE    = 7;    // the number of steps in an octave
//static constexpr int STEP_DELTA_TPC       = 4;  // the number of steps in a tpc step (= a fifth = 4 steps)
static constexpr int TPCS_PER_STEP        = (Tpc::TPC_MAX - Tpc::TPC_MIN + 1) / STEP_DELTA_OCTAVE;
static constexpr int MIN_STEP             = MIN_PITCH * STEP_DELTA_OCTAVE / PITCH_DELTA_OCTAVE;
static constexpr int MAX_STEP             = MAX_PITCH * STEP_DELTA_OCTAVE / PITCH_DELTA_OCTAVE;
static constexpr int KEY_TO_TPC_OFFSET = (int)Tpc::TPC_C - (int)Key::C;

//---------------------------------------------------------
//   pitch2tpc
//    muse::Returns a default tpc for a given midi pitch.
//    Midi pitch 60 is middle C.
//---------------------------------------------------------

// pitch2tpc(pitch) replaced by pitch2tpc(pitch, Key::C, Prefer::NEAREST)

enum class Prefer : char {
    FLATS=8, NEAREST=11, SHARPS=13
};
enum class NoteCaseType : signed char {
    AUTO = -1, CAPITAL = 0, LOWER, UPPER
};

extern int pitch2tpc(int pitch, Key, Prefer prefer);

extern String tpc2name(int tpc, NoteSpellingType spelling, NoteCaseType noteCase, bool explicitAccidental = false, bool full = false);
extern void tpc2name(int tpc, NoteSpellingType noteSpelling, NoteCaseType noteCase, String& s, String& acc, bool explicitAccidental = false,
                     bool full = false);
extern void tpc2name(int tpc, NoteSpellingType noteSpelling, NoteCaseType noteCase, String& s, AccidentalVal& acc);
extern String tpcUserName(int tpc, int pitch, bool explicitAccidental = false, bool full = false);
extern int step2tpc(const String& stepName, AccidentalVal alter);
extern int step2tpc(int step);
extern int step2tpc(int step, AccidentalVal alter);
extern int step2tpcByKey(int step, Key);
extern int tpc2pitch(int tpc);
extern int tpc2step(int tpc);
extern int tpc2stepByKey(int tpc, Key, int& alter);
extern int tpc2alterByKey(int tpc, Key);
extern int pitch2absStepByKey(int pitch, int tpc, Key, int& alter);
extern int pitch2JianpuOctave(int pitch, int tpc, Key key, KeyMode mode, int referenceOctaveOffset = 0);
extern int pitch2JianpuOctave(int pitch, int tpc, int tonicTpc, KeyMode mode, int referenceOctaveOffset = 0);
extern int absStep2pitchByKey(int step, Key);
extern int tpc2degree(int tpc, Key key);
extern int jianpuTonicTpc(Key relativeMajorKey, KeyMode mode);
extern void tpc2Jianpu(int tpc, int tonicTpc, KeyMode mode, String& accName, String& stepName);
extern void jianpuKeyMapping(const KeySigEvent& ks, KeyMode& mode, int& tonicTpc);
extern String jianpuKeyLabel(const KeySigEvent& ks);
extern String jianpuAccidentalMark(const String& accName);
extern int tpcInterval(int startTpc, int interval, int alter);
extern int step2pitchInterval(int step, int alter);
extern String tpc2Function(int tpc, Key key);
extern void tpc2Function(int tpc, Key key, String& accName, String& stepName);
extern int function2Tpc(const String& s, Key key);
extern int function2Tpc(const String& s, Key key, size_t& idx);
extern int convertNote(const String& s, NoteSpellingType noteSpelling, NoteCaseType& noteCase, size_t& idx);
extern int clampEnharmonic(int tpc, bool useDoubleSharpsFlats = true);
extern int clampPitch(int pitch);
extern int clampPitchOctaved(int pitch);
extern Key clampKey(Key key, PreferSharpFlat prefer = PreferSharpFlat::NONE);
extern int key2Tpc(Key key);
extern Key tpc2Key(int tpc);

//---------------------------------------------------------
//   tpc2alter
//---------------------------------------------------------

inline static AccidentalVal tpc2alter(int tpc)
{
    return AccidentalVal(((tpc - Tpc::TPC_MIN) / TPC_DELTA_SEMITONE) + int(AccidentalVal::MIN));
}

inline static int playingOctave(int pitch, int tpc)
{
    return ((pitch - static_cast<int>(tpc2alter(tpc))) / PITCH_DELTA_OCTAVE) - 1;
}

extern Char tpc2stepName(int tpc);
extern bool tpcIsValid(int val);
inline bool pitchIsValid(int pitch) { return pitch >= MIN_PITCH && pitch <= MAX_PITCH; }
} // namespace mu::engraving
