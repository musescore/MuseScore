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

#include <string>

#include "global/containers.h"

#include "engraving/types/constants.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/durationtype.h"
#include "engraving/dom/engravingitem.h"
#include "engraving/dom/guitarbend.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/hook.h"
#include "engraving/dom/key.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/note.h"
#include "engraving/dom/ottava.h"
#include "engraving/dom/page.h"
#include "engraving/dom/pitchspelling.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/stem.h"
#include "engraving/dom/system.h"
#include "engraving/dom/timesig.h"
#include "engraving/types/types.h"

#include "types/movedirection.h"

namespace mu::notation {
using Page = mu::engraving::Page;
using System = mu::engraving::System;
using EngravingItem = mu::engraving::EngravingItem;
using ElementType = mu::engraving::ElementType;
using Note = mu::engraving::Note;
using Measure = mu::engraving::Measure;
using DurationType = mu::engraving::DurationType;
using Duration = mu::engraving::TDuration;
using SelectType = mu::engraving::SelectType;
using SymbolId = mu::engraving::SymId;
using Key = mu::engraving::Key;
using KeyMode = mu::engraving::KeyMode;
using TimeSigType = mu::engraving::TimeSigType;
using TimeSignature = mu::engraving::TimeSig;
using NoteHead = mu::engraving::NoteHead;
using TransposeMode = mu::engraving::TransposeMode;
using TransposeDirection = mu::engraving::TransposeDirection;
using Fraction = mu::engraving::Fraction;
using Chord = mu::engraving::Chord;
using ChordRest = mu::engraving::ChordRest;
using Articulation = mu::engraving::Articulation;
using SlurSegment = mu::engraving::SlurSegment;
using Rest = mu::engraving::Rest;
using Stem = mu::engraving::Stem;
using Hook = mu::engraving::Hook;
using Fraction = mu::engraving::Fraction;
using AccidentalType = mu::engraving::AccidentalType;
using OttavaType = mu::engraving::OttavaType;
using PitchSet = mu::engraving::PitchSet;
using HairpinType = mu::engraving::HairpinType;
using TextBase = mu::engraving::TextBase;
using GraceNoteType = mu::engraving::NoteType;
using BeamMode = mu::engraving::BeamMode;
using LayoutBreakType = mu::engraving::LayoutBreakType;
using Interval = mu::engraving::Interval;
using BracketType = mu::engraving::BracketType;
using Segment = mu::engraving::Segment;
using TextStyleType = mu::engraving::TextStyleType;
using FontStyle = mu::engraving::FontStyle;
using ClefType = mu::engraving::ClefType;
using VerticalAlignment = mu::engraving::VerticalAlignment;
using PageList = std::vector<Page*>;
using PlacementV = mu::engraving::PlacementV;
using voice_idx_t = mu::engraving::voice_idx_t;
using track_idx_t = mu::engraving::track_idx_t;
using staff_idx_t = mu::engraving::staff_idx_t;
using GuitarBendType = mu::engraving::GuitarBendType;
using Pid = mu::engraving::Pid;
using VoiceAssignment = mu::engraving::VoiceAssignment;
using TupletNumberType = mu::engraving::TupletNumberType;
using TupletBracketType = mu::engraving::TupletBracketType;
using TupletSelectedDuration = mu::engraving::TupletSelectedDuration;
using OrnamentType = mu::engraving::OrnamentType;

//! NOTE Values mirror SymId so the command argument casts to a symbol id.
//! Named separately from muse::mpe::ArticulationType, which models playback.
enum class ArticulationType {
    UNDEFINED = (int)mu::engraving::SymId::noSym,
    MARCATO = (int)mu::engraving::SymId::articMarcatoAbove,
    SFORZATO = (int)mu::engraving::SymId::articAccentAbove,
    TENUTO = (int)mu::engraving::SymId::articTenutoAbove,
    STACCATO = (int)mu::engraving::SymId::articStaccatoAbove,
};

//! NOTE Values mirror SymId so the command argument casts to a symbol id.
enum class BowType {
    UP = (int)mu::engraving::SymId::stringsUpBow,
    DOWN = (int)mu::engraving::SymId::stringsDownBow,
};

enum class StaffImplodeExplodeMode : unsigned char {
    Explode,
    Implode,
};

enum class EnharmonicSpellingMode : unsigned char {
    Both,
    Current,
};

enum class RespellPitchesMode : unsigned char {
    Sharps,
    Flats,
};

enum class AccidentalBracketsMode : unsigned char {
    Brackets,
    Braces,
};

enum class LayoutBreakMode : unsigned char {
    System,
    Page,
    Section,
};

enum class AutoplaceScope : unsigned char {
    Selection,
    All,
};

enum class DragMode : unsigned char
{
    BothXY = 0,
    OnlyX,
    OnlyY
};

//! NOTE How far a text navigation command moves the cursor.
//! `Element` jumps to the next/previous text element, `Word` additionally
//! continues a multi-syllable lyrics word, `Beat` moves by beat inside
//! chord symbols (ignoring the notes/rests in between).
enum class TextNavigationMode : unsigned char
{
    Element = 0,
    Word,
    Beat
};

//! NOTE Direction of a text navigation. Values mirror the horizontal values of
//! `MoveDirection` so the two convert with a plain cast, but the enum is
//! closed: `Up`/`Down` make no sense for text navigation, and having them
//! absent lets the contract expose exactly the valid choices.
enum class TextMoveDirection : unsigned char
{
    Prev = static_cast<unsigned char>(MoveDirection::Left),
    Next = static_cast<unsigned char>(MoveDirection::Right),
};

//! NOTE Direction to swap a chord or rest with its neighbor. Values mirror the
//! horizontal values of `MoveDirection` so the two convert with a plain cast.
//! `Up`/`Down` are not valid here.
enum class SwapDirection : unsigned char
{
    Left = static_cast<unsigned char>(MoveDirection::Left),
    Right = static_cast<unsigned char>(MoveDirection::Right),
};

//! NOTE Horizontal navigation. Values mirror `MoveDirection` so they cast.
enum class HorizontalDirection : unsigned char
{
    Left = static_cast<unsigned char>(MoveDirection::Left),
    Right = static_cast<unsigned char>(MoveDirection::Right),
};

//! NOTE How far a horizontal move goes. `Quick` is the old `quickly` flag:
//! a measure (or a beat boundary during playback) instead of the next element.
enum class HorizontalMoveStep : unsigned char
{
    Element = 0,
    Quick,
};

//! NOTE Vertical direction. Values mirror `MoveDirection` so they cast.
enum class VerticalDirection : unsigned char
{
    Up = static_cast<unsigned char>(MoveDirection::Up),
    Down = static_cast<unsigned char>(MoveDirection::Down),
};

//! NOTE Step of the vertical pitch command. `Chromatic` is the old `quickly = false`
//! branch (a semitone when notes are selected). `Octave` is `quickly = true`.
//! `Diatonic` moves by a scale step; accidentals then follow `DiatonicAlterationMode`.
enum class PitchStep : unsigned char
{
    Chromatic = 0,
    Octave,
    Diatonic,
};

//! NOTE How a diatonic step treats accidentals.
//! `Respell` takes the accidental already in force on the destination staff position.
//! `KeepAlterations` keeps the degree alteration and also transposes keys and chord symbols.
enum class DiatonicAlterationMode : unsigned char
{
    Respell = 0,
    KeepAlterations,
};

//! NOTE Previous or next neighbour: a system for a measure, a page for a system.
enum class AdjacentDirection : unsigned char
{
    Previous = 0,
    Next,
};

//! NOTE Lyrics-specific navigation, separate from `TextNavigateCommand`.
//! Verse moves vertically between lyric verses; syllable advances with a hyphen.
enum class LyricsNavigateAction : unsigned char
{
    NextVerse = 0,
    PrevVerse,
    NextSyllable
};

enum class SelectionTarget : unsigned char
{
    Undefined = 0,
    FirstItem,
    LastItem,
    NextItem,
    PrevItem,
    NextSegment,
    PrevSegment,
    NextChord,
    PrevChord,
    NextMeasure,
    PrevMeasure,
    NextTrack,
    PrevTrack,
    NextFrame,
    PrevFrame,
    NextSystem,
    PrevSystem,
    NextSection,
    PrevSection,
    AboveStaff,
    BelowStaff,
    UpNoteInChord,
    DownNoteInChord,
    TopNoteInChord,
    BottomNoteInChord,
    TopStaff,
    EmptyTrailingMeasure,
    Similar,
    SimilarInStaff,
    SimilarInRange,
    NotesInChord,
    All,
    Section,
    // Expand to ...
    BeginSystem,
    EndSystem,
    BeginScore,
    EndScore,
};

enum PlayMode {
    NoPlay, PlayNote, PlayChord
};

enum class MoveSelectionType : unsigned char
{
    Undefined = 0,
    EngravingItem,
    Chord,
    Measure,
    Track,
    Frame,
    System,
    Section,
    String // TAB Staff
};

enum class AddRemoveSystemLockType : signed char
{
    AfterEachSystem = -1,
    None = 0,
    MeasuresInterval
};

enum class BoxType : unsigned char
{
    Unknown,
    Vertical,
    Horizontal,
    Measure,
    Text,
    Fret
};

enum class AddBoxesTarget : unsigned char {
    AfterSelection,
    BeforeSelection,
    AtStartOfScore,
    AtEndOfScore
};

enum class NoteName : unsigned char
{
    C = 0,
    D,
    E,
    F,
    G,
    A,
    B
};

enum class PastingType : unsigned char {
    Default,
    Half,
    Double,
    Special
};

struct FilterElementsOptions
{
    ElementType elementType = ElementType::INVALID;
    int staffStart = -1;
    int staffEnd = -1;
    int voice = -1;
    const mu::engraving::System* system = nullptr;
    Fraction durationTicks{ -1, 1 };
    Fraction beat{ 0, 0 };
    const mu::engraving::Measure* measure = nullptr;

    bool bySubtype = false;
    int subtype = -1;

    bool isValid() const
    {
        return elementType != ElementType::INVALID;
    }

    virtual ~FilterElementsOptions() = default;
};

struct FilterNotesOptions : FilterElementsOptions
{
    int pitch = -1;
    int string = mu::engraving::INVALID_STRING_INDEX;
    int tpc = mu::engraving::Tpc::TPC_INVALID;
    mu::engraving::NoteHeadGroup notehead = mu::engraving::NoteHeadGroup::HEAD_INVALID;
    mu::engraving::TDuration durationType = mu::engraving::TDuration();
    mu::engraving::NoteType noteType = mu::engraving::NoteType::INVALID;
};

struct TransposeOptions
{
    TransposeMode mode = TransposeMode::UNKNOWN;
    TransposeDirection direction = TransposeDirection::UNKNOWN;
    Key key = Key::C;
    int interval = 0;
    bool needTransposeKeys = false;
    bool needTransposeChordNames = false;
    bool needTransposeDoubleSharpsFlats = false;
};

enum class ChangeDurationMode : unsigned char
{
    Double,
    Halve,
    DoubleDotted,
    HalveDotted,
};

enum class ScoreConfigType : unsigned char
{
    ShowInvisibleElements,
    ShowUnprintableElements,
    ShowFrames,
    ShowPageMargins,
    ShowSoundFlags,
    MarkIrregularMeasures
};

struct ScoreConfig
{
    std::map<ScoreConfigType, bool> config = {
        { ScoreConfigType::ShowInvisibleElements, false },
        { ScoreConfigType::ShowUnprintableElements, false },
        { ScoreConfigType::ShowFrames, false },
        { ScoreConfigType::ShowPageMargins, false },
        { ScoreConfigType::ShowSoundFlags, false },
        { ScoreConfigType::MarkIrregularMeasures, false },
    };

    bool isShown(ScoreConfigType type) const
    {
        auto it = config.find(type);
        if (it != config.end()) {
            return it->second;
        }
        return false;
    }

    void setShown(ScoreConfigType type, bool show)
    {
        config[type] = show;
    }

    bool operator==(const ScoreConfig& other) const
    {
        return config == other.config;
    }
};

enum class BracketsType : unsigned char
{
    Brackets,
    Braces,
    Parentheses
};

//! NOTE Which end of an element (hairpin, gradual tempo change) is snapped to
//! the adjacent item. Only `Prev` applies to hairpins, `Next` applies to both
//! hairpins and gradual tempo changes.
enum class SnapDirection : unsigned char
{
    Prev = 0,
    Next
};

static constexpr int MAX_FRET = 14;

constexpr bool isNotesIntervalValid(int interval)
{
    return interval >= mu::engraving::MIN_NOTES_INTERVAL && interval <= mu::engraving::MAX_NOTES_INTERVAL
           && interval != 0 && interval != -1;
}

constexpr bool isVoiceIndexValid(voice_idx_t voiceIndex)
{
    return voiceIndex < mu::engraving::MAX_VOICES;
}

inline bool isVerticalBoxTextStyle(TextStyleType type)
{
    static const std::set<TextStyleType> types {
        TextStyleType::TITLE,
        TextStyleType::SUBTITLE,
        TextStyleType::COMPOSER,
        TextStyleType::LYRICIST,
        TextStyleType::INSTRUMENT_EXCERPT,
    };

    return muse::contains(types, type);
}

static const mu::engraving::ElementTypeSet NOTE_REST_TYPES {
    mu::engraving::ElementType::NOTE,
    mu::engraving::ElementType::REST,
};
}
