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

// Instrument resolution: name/MIDI/clef routing to templates, drumset detection, TK-block name/MIDI/Key
// decoding across format variants, key transposition and octave clefs. See ENCORE_IMPORTER.md §Instrument routing.

#include <gtest/gtest.h>

#include "engraving/dom/chord.h"
#include "engraving/dom/clef.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/stringdata.h"
#include "engraving/dom/tuplet.h"

#include "engraving/dom/instrtemplate.h"
#include "importexport/encore/internal/importer/mappers.h"

#include "testbase.h"

static const QString ENC_DIR(QString(iex_encore_tests_DATA_ROOT) + "/data/");

using namespace mu::engraving;

class Tst_Instruments : public ::testing::Test, public MTest
{
protected:
    void SetUp() override { setRootDir(ENC_DIR); }
};

// ===========================================================================
// FIX: name + MIDI scoring lets "Bass" + GM 32 (Acoustic Bass) beat the choral Bass template (program 52).
// ===========================================================================
TEST_F(Tst_Instruments, instrument_name_midi_tiebreaks_to_acoustic_bass)
{
    MasterScore* score = readEncoreScore("instruments_instr_bass_midi_tiebreak.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    // Main has two acoustic bass templates with GM 32 (acoustic-bass and acoustic-bass-guitar); either is right
    EXPECT_TRUE(inst->id().startsWith(u"acoustic-bass"))
        << "Bass + program 32 must reach the instrumental template, not the choral voice, got " << inst->id().toStdString();
    delete score;
}

// ===========================================================================
// FIX: v0xA6 stores the MIDI program at TK content+52 (block+60). The v0xA6 reader
// used to skip it, leaving midiProgram=0 (Grand Piano). MIDI=119 is in the GM
// percussive range (>=113) and must route to a drumset.
// ===========================================================================
TEST_F(Tst_Instruments, v0xa6_reads_midi_program_from_tk_block)
{
    MasterScore* score = readEncoreScore("instruments_v0xa6_midi_program.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_NE(inst->drumset(), nullptr)
        << "v0xA6 MIDI 119 (>=113) must be read from TK+52 and route to a drumset, not Grand Piano";
    delete score;
}

// ===========================================================================
// FIX: a name/MIDI match may land on a tablature template variant ("Classical
// Guitar (tablature)"), but Encore stores a normal clef. The importer must swap
// to the standard-notation sibling so the staff is a normal pitched staff.
// ===========================================================================
TEST_F(Tst_Instruments, tab_template_swapped_to_standard_when_clef_not_tab)
{
    MasterScore* score = readEncoreScore("instruments_tab_template_forced_standard.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->staves().empty());
    const StaffType* st = score->staff(0)->staffType(Fraction(0, 1));
    ASSERT_NE(st, nullptr);
    EXPECT_NE(st->group(), StaffGroup::TAB)
        << "Encore stores a normal clef, so the tablature template must be swapped to standard notation";
    delete score;
}

// ===========================================================================
// FIX: when Encore stores EncClefType::TAB the importer must swap a standard
// "Classical Guitar" match to the tablature sibling so the staff is tablature.
// ===========================================================================
TEST_F(Tst_Instruments, standard_template_swapped_to_tablature_when_clef_tab)
{
    MasterScore* score = readEncoreScore("instruments_tab_clef_keeps_tablature.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->staves().empty());
    const StaffType* st = score->staff(0)->staffType(Fraction(0, 1));
    ASSERT_NE(st, nullptr);
    EXPECT_EQ(st->group(), StaffGroup::TAB)
        << "EncClefType::TAB must select the tablature template variant";
    delete score;
}

// ===========================================================================
// FEATURE: a TAB-clef staff whose instrument name matches no fretted template
// (generic "Melody") must still become a real tablature staff. The importer
// reads the per-staff tuning stored before the first PAGE block and sets up a
// TAB StaffType plus StringData with the correct string count and tuning, so
// the notes are fretted at layout. Before the feature the staff stayed a plain
// 5-line STANDARD staff with empty StringData (no fret numbers).
// ===========================================================================
static Note* firstImportedNote(MasterScore* score, track_idx_t track)
{
    for (Segment* s = score->firstSegment(SegmentType::ChordRest); s; s = s->next1(SegmentType::ChordRest)) {
        EngravingItem* e = s->element(track);
        if (e && e->isChord()) {
            return toChord(e)->notes().front();
        }
    }
    return nullptr;
}

TEST_F(Tst_Instruments, tab_generic_name_reads_mandolin_tuning)
{
    MasterScore* score = readEncoreScore("instruments_tab_tuning_mandolin.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->staves().empty());

    Staff* staff = score->staff(0);
    const StaffType* st = staff->staffType(Fraction(0, 1));
    ASSERT_NE(st, nullptr);
    EXPECT_EQ(st->group(), StaffGroup::TAB)
        << "a TAB clef must yield a tablature staff even when the instrument name matches no fretted template";
    EXPECT_EQ(st->lines(), 4)
        << "a 4-string mandolin tuning must produce a 4-line tab staff";

    const Instrument* inst = staff->part()->instrument();
    ASSERT_NE(inst, nullptr);
    const StringData* sd = inst->stringData();
    ASSERT_NE(sd, nullptr);
    EXPECT_EQ(sd->strings(), 4)
        << "StringData must be populated from the Encore tuning (was empty, so no frets were drawn)";

    std::vector<int> pitches;
    for (const instrString& is : sd->stringList()) {
        pitches.push_back(is.pitch);
    }
    std::sort(pitches.begin(), pitches.end());
    EXPECT_EQ(pitches, (std::vector<int> { 55, 62, 69, 76 }))
        << "mandolin GDAE tuning (G3 D4 A4 E5) must be read verbatim from the file";

    Note* n = firstImportedNote(score, 0);
    ASSERT_NE(n, nullptr);
    EXPECT_GE(n->fret(), 0) << "notes on the tab staff must be fretted at layout";
    EXPECT_GE(n->string(), 0);
    delete score;
}

TEST_F(Tst_Instruments, tab_generic_name_reads_guitar_tuning)
{
    MasterScore* score = readEncoreScore("instruments_tab_tuning_guitar.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->staves().empty());

    Staff* staff = score->staff(0);
    const StaffType* st = staff->staffType(Fraction(0, 1));
    ASSERT_NE(st, nullptr);
    EXPECT_EQ(st->group(), StaffGroup::TAB);
    EXPECT_EQ(st->lines(), 6)
        << "a 6-string guitar tuning must produce a 6-line tab staff";

    const Instrument* inst = staff->part()->instrument();
    ASSERT_NE(inst, nullptr);
    const StringData* sd = inst->stringData();
    ASSERT_NE(sd, nullptr);
    EXPECT_EQ(sd->strings(), 6)
        << "StringData must be populated with all six guitar strings";
    delete score;
}

// The instrument's Key applies to the stored tuning as much as to the notes: both are written
// pitches and MuseScore wants what sounds. A guitar states Key -12, so its tuning 52..76 has to
// reach StringData as 40..64; left where the file writes it, no string can play the notes.
TEST_F(Tst_Instruments, tab_tuning_moves_with_the_instrument_key)
{
    MasterScore* score = readEncoreScore("instruments_tab_tuning_key_offset.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->staves().empty());
    const StringData* sd = score->staff(0)->part()->instrument()->stringData();
    ASSERT_NE(sd, nullptr);
    ASSERT_EQ(sd->strings(), 6);
    const std::vector<int> expected { 40, 45, 50, 55, 59, 64 };
    for (size_t i = 0; i < expected.size(); ++i) {
        EXPECT_EQ(sd->stringList()[i].pitch, expected[i]) << "string " << i << " must sound where the notes do";
    }
    Note* n = firstImportedNote(score, 0);
    ASSERT_NE(n, nullptr);
    EXPECT_EQ(n->pitch(), 40);
    EXPECT_EQ(n->fret(), 0) << "the lowest note sits on the open lowest string";
    delete score;
}

// Two TAB staves, each its own instrument with a DIFFERENT stored tuning, must each keep their own.
// The bug applied one (last-block / global) tuning to every tab staff, so the first tab was wrong.
TEST_F(Tst_Instruments, tab_two_staves_keep_own_tunings)
{
    MasterScore* score = readEncoreScore("instruments_tab_two_tunings.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(score->nstaves(), size_t(2));

    auto tuningOf = [](const Staff* staff) {
        std::vector<int> t;
        if (const StringData* sd = staff->part()->instrument()->stringData()) {
            for (const instrString& is : sd->stringList()) {
                t.push_back(is.pitch);
            }
        }
        return t;
    };
    EXPECT_EQ(tuningOf(score->staff(0)), (std::vector<int> { 55, 62, 69, 76 }))
        << "first tab staff must keep its own 4-string tuning";
    EXPECT_EQ(tuningOf(score->staff(1)), (std::vector<int> { 52, 57, 62, 67, 71, 76 }))
        << "second tab staff must keep its own 6-string tuning";
    delete score;
}

// ===========================================================================
// FEATURE: tablature import mode. Encore stores a notation staff and its tab staff as separate
// single-staff instruments, with the tab staff empty (a derived view). In Linked mode the pair
// merges into one instrument with the tab linked to the notation; Separate keeps two parts; Ignore
// drops the tab. instruments_tab_linked_pair.enc has instrument 0 = notation (with notes) and
// instrument 1 = an empty tab staff immediately below it.
// ===========================================================================
TEST_F(Tst_Instruments, tab_linked_pair_merges_into_one_instrument)
{
    mu::iex::enc::EncImportOptions opts;
    opts.tablatureImportMode = mu::iex::enc::TablatureImportMode::Linked;
    MasterScore* score = readEncoreScoreWithOpts("instruments_tab_linked_pair.enc", opts);
    ASSERT_NE(score, nullptr);
    ASSERT_EQ(score->parts().size(), size_t(1)) << "notation + tab must merge into one instrument";
    Part* part = score->parts().front();
    ASSERT_EQ(part->nstaves(), size_t(2));
    EXPECT_NE(part->staff(0)->staffType(Fraction(0, 1))->group(), StaffGroup::TAB)
        << "staff 0 stays notation";
    EXPECT_EQ(part->staff(1)->staffType(Fraction(0, 1))->group(), StaffGroup::TAB)
        << "staff 1 is the linked tab";
    Note* n = firstImportedNote(score, part->staff(1)->idx() * VOICES);
    ASSERT_NE(n, nullptr) << "the linked tab staff must share the notation's notes";
    EXPECT_GE(n->fret(), 0) << "shared notes are fretted on the tab staff";
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Tst_Instruments, tab_separate_keeps_two_instruments)
{
    mu::iex::enc::EncImportOptions opts;
    opts.tablatureImportMode = mu::iex::enc::TablatureImportMode::Separate;
    MasterScore* score = readEncoreScoreWithOpts("instruments_tab_linked_pair.enc", opts);
    ASSERT_NE(score, nullptr);
    EXPECT_EQ(score->parts().size(), size_t(2)) << "Separate mode leaves the staves unmerged";
    delete score;
}

// ===========================================================================
// A tab staff states the string and the fret it drew every note at, and linking hands its notes to
// the notation staff, so those positions have to travel with them. instruments_tab_linked_frets.enc
// puts E4 on the third string at fret 9 and B3 on the third string at fret 4; left to itself
// MuseScore frets both on their open strings.
// ===========================================================================
TEST_F(Tst_Instruments, tab_linked_frets_come_from_the_file)
{
    mu::iex::enc::EncImportOptions opts;
    opts.tablatureImportMode = mu::iex::enc::TablatureImportMode::Linked;
    MasterScore* score = readEncoreScoreWithOpts("instruments_tab_linked_frets.enc", opts);
    ASSERT_NE(score, nullptr);
    ASSERT_EQ(score->parts().size(), size_t(1));
    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);
    std::vector<Note*> notes;
    for (Segment* seg = m->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
        EngravingItem* el = seg->element(0);
        if (el && el->isChord()) {
            for (Note* n : toChord(el)->notes()) {
                notes.push_back(n);
            }
        }
    }
    ASSERT_EQ(notes.size(), size_t(2));
    EXPECT_EQ(notes[0]->pitch(), 64);
    EXPECT_EQ(notes[0]->string(), 2) << "E4 sits on the third string, as the tab staff states";
    EXPECT_EQ(notes[0]->fret(), 9);
    EXPECT_EQ(notes[1]->pitch(), 59);
    EXPECT_EQ(notes[1]->string(), 2) << "B3 sits on the third string, as the tab staff states";
    EXPECT_EQ(notes[1]->fret(), 4);
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Tst_Instruments, tab_ignore_drops_tab_staff)
{
    mu::iex::enc::EncImportOptions opts;
    opts.tablatureImportMode = mu::iex::enc::TablatureImportMode::Ignore;
    MasterScore* score = readEncoreScoreWithOpts("instruments_tab_linked_pair.enc", opts);
    ASSERT_NE(score, nullptr);
    for (const Staff* st : score->staves()) {
        EXPECT_NE(st->staffType(Fraction(0, 1))->group(), StaffGroup::TAB)
            << "Ignore mode drops every tablature staff";
    }
    delete score;
}

// Ignore mode on a tab-ONLY score (no notation to fall back to) converts the tab staff to standard
// notation instead of dropping it (dropping would empty the score and crash playback), so "Ignore"
// leaves no tablature staff anywhere.
TEST_F(Tst_Instruments, tab_ignore_converts_tab_only_to_notation)
{
    mu::iex::enc::EncImportOptions opts;
    opts.tablatureImportMode = mu::iex::enc::TablatureImportMode::Ignore;
    MasterScore* score = readEncoreScoreWithOpts("instruments_tab_standalone_frets.enc", opts);
    ASSERT_NE(score, nullptr);
    ASSERT_GT(score->nstaves(), size_t(0)) << "Ignore must not empty a tab-only score";
    for (const Staff* st : score->staves()) {
        EXPECT_NE(st->staffType(Fraction(0, 1))->group(), StaffGroup::TAB)
            << "Ignore must leave no tablature staff; a standalone tab becomes standard notation";
    }
    delete score;
}

// Ignore on a tab shown over a HIDDEN notation staff must reveal the notation, not leave an
// all-hidden score (which has no playable part and crashes playback).
TEST_F(Tst_Instruments, tab_ignore_reveals_hidden_notation)
{
    mu::iex::enc::EncImportOptions opts;
    opts.tablatureImportMode = mu::iex::enc::TablatureImportMode::Ignore;
    MasterScore* score = readEncoreScoreWithOpts("instruments_tab_hidden_notation.enc", opts);
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const bool anyShown = std::any_of(score->parts().begin(), score->parts().end(),
                                      [](const Part* p) { return p->show(); });
    EXPECT_TRUE(anyShown) << "Ignore must leave at least one visible part";
    delete score;
}

TEST_F(Tst_Instruments, tab_linked_overfull_measure_stays_consistent)
{
    // An overfilled notation bar is widened by the IrregularMeasure strategy; the linked tab must be
    // cloned into a cleared staff or the stale fill rests plus the clone overflow the irregular bar.
    mu::iex::enc::EncImportOptions opts;
    opts.tablatureImportMode = mu::iex::enc::TablatureImportMode::Linked;
    opts.overfillMeasureStrategy = mu::iex::enc::OverfillStrategy::IrregularMeasure;
    MasterScore* score = readEncoreScoreWithOpts("instruments_tab_linked_overfull.enc", opts);
    ASSERT_NE(score, nullptr);
    EXPECT_TRUE(score->sanityCheck())
        << "the linked tab of an irregular measure must not overflow";
    delete score;
}

// ===========================================================================
// FEATURE: a tab-only score (no notation staff) stores the tab's notes as pitch-bearing REST
// elements (voice bit 0x8, MIDI pitch at +15, no face value). They must be read as notes so the
// standalone tab shows fret numbers.
// ===========================================================================
TEST_F(Tst_Instruments, tab_standalone_reads_own_notes)
{
    MasterScore* score = readEncoreScore("instruments_tab_standalone_frets.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->staves().empty());
    Staff* staff = score->staff(0);
    EXPECT_EQ(staff->staffType(Fraction(0, 1))->group(), StaffGroup::TAB);
    Note* n = firstImportedNote(score, 0);
    ASSERT_NE(n, nullptr) << "a tab-only staff must import its own notes";
    EXPECT_GE(n->fret(), 0);
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

// ===========================================================================
// A guitar left on another instrument in Encore: Key 0 and no guitar name on the notation staff, but
// the tab below it states the guitar tuning, written an octave above the sound, and a fingering on
// every note. That proves a guitar, so the part becomes one with the guitar's Key -12: octave treble
// clef, notes an octave below the written pitch, tuning 40..64, and each note on the file's string.
// ===========================================================================
static std::vector<Note*> notesOfStaff(MasterScore* score, staff_idx_t staffIdx)
{
    std::vector<Note*> notes;
    for (Segment* seg = score->firstMeasure()->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
        EngravingItem* el = seg->element(staffIdx * VOICES);
        if (el && el->isChord()) {
            for (Note* n : toChord(el)->notes()) {
                notes.push_back(n);
            }
        }
    }
    return notes;
}

static void expectProvenGuitar(MasterScore* score, Part* part)
{
    const Instrument* inst = part->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_TRUE(inst->id().contains(u"guitar")) << "the part becomes a guitar, not " << inst->id().toStdString();
    EXPECT_EQ(score->staff(0)->clef(Fraction(0, 1)), ClefType::G8_VB) << "guitar is written in the octave treble clef";
    const StringData* sd = inst->stringData();
    ASSERT_NE(sd, nullptr);
    std::vector<int> tuning;
    for (const instrString& is : sd->stringList()) {
        tuning.push_back(is.pitch);
    }
    EXPECT_EQ(tuning, (std::vector<int> { 40, 45, 50, 55, 59, 64 })) << "the guitar sounds an octave below its tab tuning";
    EXPECT_EQ(inst->transpose().chromatic, 0) << "the octave is in the clef, not in a transposition";
}

TEST_F(Tst_Instruments, tab_proves_a_guitar_left_at_key_zero)
{
    mu::iex::enc::EncImportOptions opts;
    opts.tablatureImportMode = mu::iex::enc::TablatureImportMode::Linked;
    MasterScore* score = readEncoreScoreWithOpts("instruments_tab_guitar_key0.enc", opts);
    ASSERT_NE(score, nullptr);
    ASSERT_EQ(score->parts().size(), size_t(1));
    expectProvenGuitar(score, score->parts().front());

    std::vector<Note*> notes = notesOfStaff(score, 0);
    ASSERT_EQ(notes.size(), size_t(4));
    const int pitches[] = { 57, 59, 52, 64 };
    const int strings[] = { 2, 1, 3, 0 };
    const int frets[] = { 2, 0, 2, 0 };
    for (size_t i = 0; i < notes.size(); ++i) {
        EXPECT_EQ(notes[i]->pitch(), pitches[i]) << "note " << i << " sounds an octave below the written pitch";
        EXPECT_EQ(notes[i]->string(), strings[i]) << "note " << i << " keeps the file's string";
        EXPECT_EQ(notes[i]->fret(), frets[i]) << "note " << i << " keeps the file's fret";
    }
    EXPECT_TRUE(score->sanityCheck());
    delete score;
}

TEST_F(Tst_Instruments, tab_proves_a_guitar_in_separate_mode_too)
{
    mu::iex::enc::EncImportOptions opts;
    opts.tablatureImportMode = mu::iex::enc::TablatureImportMode::Separate;
    MasterScore* score = readEncoreScoreWithOpts("instruments_tab_guitar_key0.enc", opts);
    ASSERT_NE(score, nullptr);
    ASSERT_EQ(score->parts().size(), size_t(2));
    expectProvenGuitar(score, score->parts().front());
    EXPECT_TRUE(score->parts().back()->instrument()->id().contains(u"guitar")) << "the tab part is the same guitar";
    std::vector<Note*> notes = notesOfStaff(score, 0);
    ASSERT_FALSE(notes.empty());
    EXPECT_EQ(notes.front()->pitch(), 57);
    delete score;
}

// Fingerings that miss the notes, a tuning that is not the guitar's, or a staff named after another
// instrument, whose guitar tuning is just the one Encore gives a new tab: the staff imports as stated.
TEST_F(Tst_Instruments, tab_that_proves_no_guitar_leaves_the_staff_alone)
{
    mu::iex::enc::EncImportOptions opts;
    opts.tablatureImportMode = mu::iex::enc::TablatureImportMode::Linked;
    for (const char* file : { "instruments_tab_guitar_key0_unmatched.enc", "instruments_tab_mandolin_key0.enc",
                              "instruments_tab_guitar_key0_named_bandurria.enc" }) {
        MasterScore* score = readEncoreScoreWithOpts(file, opts);
        ASSERT_NE(score, nullptr) << file;
        ASSERT_FALSE(score->parts().empty()) << file;
        EXPECT_FALSE(score->parts().front()->instrument()->id().contains(u"guitar")) << file;
        EXPECT_EQ(score->staff(0)->clef(Fraction(0, 1)), ClefType::G) << file;
        std::vector<Note*> notes = notesOfStaff(score, 0);
        ASSERT_FALSE(notes.empty()) << file;
        EXPECT_EQ(notes.front()->pitch(), 69) << file << ": the written pitch stays";
        delete score;
    }
}

// ===========================================================================
// FEATURE: RHYTHM staffType (=2) in LINE block routes to snare-drum regardless of name or midiProgram.
// ===========================================================================
TEST_F(Tst_Instruments, instrument_rhythm_staff_routes_to_snare_drum)
{
    MasterScore* score = readEncoreScore("instruments_rhythm_staff_snare.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"snare-drum"))
        << "RHYTHM staffType must route to snare-drum template (step 6), not Grand Piano";
    EXPECT_NE(inst->drumset(), nullptr)
        << "Snare-drum instrument must carry a drumset";
    delete score;
}

// ===========================================================================
// FEATURE: EncClefType::PERC on first staff routes to drumset regardless of name or midiProgram.
// ===========================================================================
TEST_F(Tst_Instruments, instrument_perc_clef_routes_to_drumset)
{
    MasterScore* score = readEncoreScore("instruments_instr_perc_clef_drumset.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"drumset"))
        << "PERC clef must override name+MIDI and route to drumset (primary path)";
    delete score;
}

// ===========================================================================
// FEATURE: keyword fallback path. "Drums" (contains "drum") triggers step 4 and routes
// to drumset regardless of midiProgram=1 (which would otherwise give Grand Piano).
// ===========================================================================
TEST_F(Tst_Instruments, instrument_name_drums_english_routes_to_drumset)
{
    MasterScore* score = readEncoreScore("instruments_instr_drums_name_drumset.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"drumset"))
        << "'Drums' must reach drumset via findDrumsetTemplate, not fall back to piano";
    delete score;
}

// ===========================================================================
// FIX: percussion tracks store midiProgram=1 (Grand Piano) regardless of instrument.
// "Percusión" must reach drumset via findDrumsetTemplate (localized name), not MIDI fallback.
// ===========================================================================
TEST_F(Tst_Instruments, instrument_name_routes_percussion_to_drumset)
{
    MasterScore* score = readEncoreScore("instruments_instr_percussion_drumset.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"drumset"))
        << "Encore 'Percusión' must reach the drum-kit template, not the MIDI piano fallback";
    delete score;
}

// ===========================================================================
// FIX: matching is diacritics-insensitive. Template "Laúd" (id=laud) must be reached
// by files that write "Laud" (no accent), as real corpora frequently do.
// ===========================================================================
TEST_F(Tst_Instruments, instrument_name_diacritics_insensitive_match)
{
    MasterScore* score = readEncoreScore("instruments_instr_laud_accent.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"laud"))
        << "Encore 'Laud' must match the laud template whose trackName carries the diacritic";
    delete score;
}

// ===========================================================================
// FEATURE: TK block instrument name encoding (UTF-16 probe for v0xC4)
// ===========================================================================

// A large-varsize TK block selects two-byte (UTF-16) name decoding directly, no probe needed.
TEST_F(Tst_Instruments, tk_utf16_name_charsize_reads_full_name)
{
    MasterScore* score = readEncoreScore("instruments_tk_utf16_name.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());

    const String longName = score->parts()[0]->longName();
    EXPECT_EQ(longName, String(u"Bandurria"))
        << "UTF-16 TK name (charSize=TWO_BYTES by offset) must be fully decoded";

    delete score;
}

// A small-varsize TK block defaults to one-byte, but a NUL second byte probes as UTF-16 and upgrades it.
TEST_F(Tst_Instruments, tk_probe_upgrades_onebyte_to_utf16)
{
    MasterScore* score = readEncoreScore("instruments_tk_probe_utf16.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());

    const String longName = score->parts()[0]->longName();
    EXPECT_EQ(longName, String(u"Bandurria"))
        << "Probe must upgrade ONE_BYTE charSize to TWO_BYTES for UTF-16 content";

    delete score;
}

// A non-NUL second byte keeps one-byte (Latin-1) decoding rather than misreading it as UTF-16.
TEST_F(Tst_Instruments, tk_probe_keeps_onebyte_for_latin1)
{
    MasterScore* score = readEncoreScore("instruments_tk_onebyte_name.enc");
    ASSERT_NE(score, nullptr);
    muse::Ret ret = score->sanityCheck();
    EXPECT_TRUE(ret) << "ONE_BYTE TK name file must produce a clean score";
    EXPECT_EQ(score->parts().size(), 1u)
        << "ONE_BYTE TK name file must produce exactly 1 part";
    delete score;
}

// ===========================================================================
// FIX: compact v0xC4 (no TK blocks) stores MIDI at offset 390 (step 276), not the TK formula (offset 2278).
// Also: findTemplateByMidi prefers "common" genre: MIDI 68 is Oboe (common) before Dulzaina (world).
// ===========================================================================
TEST_F(Tst_Instruments, compact_no_tk_midi_reads_from_compact_area)
{
    MasterScore* score = readEncoreScore("instruments_compact_no_tk_midi_oboe.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"oboe"))
        << "Compact file (no TK blocks): MIDI 69 must read from compact offset and resolve to oboe";
    delete score;
}

// ===========================================================================
// FIX: MIDI step 5 must fire even when name is empty. Old guard skipped step 5 for names < 4 chars,
// forcing Grand Piano even with a valid midiProgram. TK00 zeroed + MIDI 43 must resolve to Cello.
// ===========================================================================
TEST_F(Tst_Instruments, instrument_empty_name_midi_resolves_to_cello)
{
    MasterScore* score = readEncoreScore("instruments_instr_empty_name_midi_cello.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"violoncello"))
        << "Empty name + MIDI 43 (Cello) must resolve to violoncello via step5, not Grand Piano";
    delete score;
}

// ===========================================================================
// FIX: MIDI 75 ranks the bare "recorder" template first, and that template
// carries no name in instruments.xml, so MuseScore keeps it out of its own
// instrument list and the staff properties dialog shows a blank instrument.
// The importer must land on the named sibling that stands for it (same
// family, sound, written range and transposition), here Soprano Recorder.
// ===========================================================================
TEST_F(Tst_Instruments, instrument_recorder_midi75_resolves_to_listed_template)
{
    MasterScore* score = readEncoreScore("instruments_instr_recorder_midi75_trackname.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"soprano-recorder"))
        << "MIDI 75 ranks the unlisted 'recorder' template first; the import must move to its "
        "listed sibling";
    // What the staff properties dialog reads back: the template behind the instrument id.
    const InstrumentTemplate* templ = searchTemplate(inst->id());
    ASSERT_NE(templ, nullptr);
    EXPECT_FALSE(templ->trackName.isEmpty())
        << "an instrument whose template has no track name shows a blank name in the UI";
    EXPECT_EQ(inst->nameAsPlainText(), String(u"Txistu"))
        << "the Encore instrument name stays as the part long name";
    delete score;
}

// ===========================================================================
// FIX: Bb clarinet (MIDI 72, Key=0) must not fall back to Grand Piano, and
// its transposition must be zeroed (encKey=0 means 'sounds as written' in
// Encore so no chromatic shift should be applied at display time).
// ===========================================================================
TEST_F(Tst_Instruments, instrument_clarinet_midi72_key0_resolves_not_piano)
{
    MasterScore* score = readEncoreScore("instruments_instr_clarinet_midi72_key0.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"bb-clarinet"))
        << "Clarinete + MIDI 72 + Key=0 must resolve to bb-clarinet (step2), not Grand Piano";
    EXPECT_EQ(inst->transpose().chromatic, 0)
        << "encKey=0 means Encore stores written pitch with no shift; template transposition "
        "must be zeroed so notes display at their Encore written pitch";
    delete score;
}

// ===========================================================================
// FIX: nameless Bb clarinet (MIDI 72, Key=0) must not fall back to Grand Piano.
// When name is too short to trigger step 2, only step 5 (MIDI-only) can fire.
// The old transposition filter in step 5 rejected bb-clarinet (tmplChr=-2)
// whenever encKey==0, causing piano fallback.
// ===========================================================================
TEST_F(Tst_Instruments, instrument_empty_name_midi_clarinet_resolves_not_piano)
{
    MasterScore* score = readEncoreScore("instruments_instr_empty_name_midi_clarinet.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"bb-clarinet"))
        << "Empty name + MIDI 72 + Key=0 must resolve to bb-clarinet (step5), not Grand Piano";
    delete score;
}

// ===========================================================================
// REGRESSION: Bb clarinet with Key=-2 (correctly configured) must still work.
// Guards against a fix for Key=0 accidentally breaking the correct-Key path.
// ===========================================================================
TEST_F(Tst_Instruments, instrument_clarinet_midi72_key_neg2_resolves_correctly)
{
    MasterScore* score = readEncoreScore("instruments_instr_clarinet_midi72_key_neg2.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"bb-clarinet"))
        << "Clarinete + MIDI 72 + Key=-2 must still resolve to bb-clarinet via transposition filter";
    delete score;
}

// ===========================================================================
// FIX: compact v0xC4 with short header (LINE block before offset 390) must not read MIDI from inside LINE.
// Byte 0x30=48 at offset 390 is LINE layout data; guard must fall back to Grand Piano.
// ===========================================================================
TEST_F(Tst_Instruments, compact_short_header_ignores_line_data_as_midi)
{
    MasterScore* score = readEncoreScore("instruments_compact_short_header_no_midi.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_NE(inst->id(), String(u"timpani"))
        << "Byte 0x30=48 inside LINE block must NOT select Timpani; no MIDI program in pre-LINE area";
    delete score;
}

TEST_F(Tst_Instruments, instrument_name_recovery_without_tk_block)
{
    // instrumentCount=2, 1 TK block (TK00 "Bandurria"). "Guitarra" has no TK04 header but its
    // UTF-16 LE name is at NAME_BASE + 1*NAME_STEP; importer must detect and recover it.
    MasterScore* score = readEncoreScore("instruments_name_recovery.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(score->parts().size(), 2u)
        << "Both instruments must be created (1 TK block + 1 recovered)";

    const String part1Name = score->parts()[1]->longName();
    EXPECT_EQ(part1Name, String(u"Guitarra"))
        << "Instrument name must be recovered from formula position, not 'Soprano Guitar'";

    delete score;
}

TEST_F(Tst_Instruments, staff_hidden_flag)
{
    // LINE staffData byte +19 = showByte; 0x00 means hidden. Importer must call part->setShow(false).
    MasterScore* score = readEncoreScore("instruments_staff_hidden.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());

    EXPECT_FALSE(score->parts()[0]->show())
        << "Staff with showByte=0x00 must be hidden (part->show()==false)";

    delete score;
}

TEST_F(Tst_Instruments, instrument_count_padding)
{
    // header instrumentCount=2 but only 1 TK block. Instruments vector must be padded to instrumentCount
    // so both parts are created (padded entry uses MIDI fallback).
    MasterScore* score = readEncoreScore("instruments_instrument_count_padding.enc");
    ASSERT_NE(score, nullptr);
    muse::Ret ret = score->sanityCheck();
    EXPECT_TRUE(ret) << "score must be clean: " << ret.text();

    EXPECT_EQ(score->parts().size(), 2u)
        << "Both instruments must be imported even when only 1 TK block exists";

    delete score;
}

TEST_F(Tst_Instruments, transposition_filter_prefers_compatible_key)
{
    // The transposition filter is a preference, not a hard rejection: when no compatible template exists it
    // falls back to the best name+MIDI match rather than returning nullptr (which would give Grand Piano).
    MasterScore* score = readEncoreScore("instruments_instrument_count_padding.enc");
    ASSERT_NE(score, nullptr);
    delete score;

    using namespace mu::iex::enc;

    const InstrumentTemplate* filtered = findEncoreInstrumentTemplate(
        QStringLiteral("Dulzaina 2"), -1, 0);
    ASSERT_NE(filtered, nullptr)
        << "When no transposition-compatible match exists, must fall back to best name match "
        "(not nullptr) to avoid Grand Piano fallback";
    EXPECT_EQ(filtered->transpose.chromatic, 6)
        << "Castilian Dulzaina (chromatic=6) is the only dulzaina template, so it is the fallback";

    const InstrumentTemplate* unfiltered = findEncoreInstrumentTemplate(
        QStringLiteral("Dulzaina 2"), -1);
    ASSERT_NE(unfiltered, nullptr);
    EXPECT_EQ(unfiltered->transpose.chromatic, 6)
        << "Unfiltered call must also find Castilian Dulzaina (chromatic=6)";
}

// Regression: a distinctive name match (a needle unique to a single template, e.g.
// "Dulzaina" -> only "Castilian Dulzaina") must NOT be overridden by the MIDI program.
// The instrument is named "Dulzaina" with MIDI 69 (Oboe); before the fix the contains-only
// match was treated as weak and replaced by Oboe. Ambiguous substrings ("Bajo") still defer
// to MIDI; see instrument_name_midi_tiebreaks_to_acoustic_bass and the tuba test.
TEST_F(Tst_Instruments, unique_name_match_not_overridden_by_midi)
{
    MasterScore* score = readEncoreScore("instruments_unique_name_beats_midi.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_TRUE(inst->id().contains(String(u"dulzaina")))
        << "unique name 'Dulzaina' must win over the Oboe MIDI program; got "
        << inst->id().toStdString();
    delete score;
}

// FEATURE: last-resort fuzzy (edit-distance) name match for spelling typos the exact/contains
// search misses. "Clarynet" (one substitution from "Clarinet") has no substring match and no
// MIDI program, so without the fuzzy pass it falls back to Grand Piano; it must map to a clarinet.
TEST_F(Tst_Instruments, fuzzy_name_match_typo)
{
    MasterScore* score = readEncoreScore("instruments_fuzzy_name_match.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_TRUE(inst->id().contains(String(u"clarinet")))
        << "typo 'Clarynet' must fuzzy-match a clarinet, not fall back to piano; got "
        << inst->id().toStdString();
    delete score;
}

// When a file has no TK blocks, instrument names are recovered from fixed offsets; the "Part N" fallback
// must be applied only after recovery so it does not pre-empt a name present in the file.
TEST_F(Tst_Instruments, no_tk_blocks_name_recovered_from_fixed_offset)
{
    MasterScore* score = readEncoreScore("instruments_no_tk_name_recovered.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Part* part = score->parts().front();
    ASSERT_NE(part, nullptr);
    const QString longName = part->longName().toQString();
    EXPECT_EQ(longName, QString("Dulzaina"))
        << "Instrument name 'Dulzaina' stored at NAME_BASE=202 (UTF-16) must be "
        "recovered when TK blocks are absent; without fix it stays 'Part 1'";
    delete score;
}

TEST_F(Tst_Instruments, no_tk_blocks_name_recovered_latin1_encoding)
{
    // instruments_no_tk_name_latin1.enc: TK00 magic zeroed, "Tamboril" written
    // as Latin-1 (b0='T', b1='a' → not UTF-16, is Latin-1) at NAME_BASE=202.
    MasterScore* score = readEncoreScore("instruments_no_tk_name_latin1.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Part* part = score->parts().front();
    ASSERT_NE(part, nullptr);
    const QString longName = part->longName().toQString();
    EXPECT_EQ(longName, QString("Tamboril"))
        << "Latin-1 instrument name at NAME_BASE=202 must be recovered when TK blocks absent";
    delete score;
}

TEST_F(Tst_Instruments, no_tk_blocks_name_falls_back_to_part_n_when_not_recoverable)
{
    // instruments_no_tk_name_fallback.enc: TK00 magic zeroed, offset 202 is 0x00
    // (b0 < 0x20 → recoverMissingNames skips it). "Part 1" fallback must fire.
    MasterScore* score = readEncoreScore("instruments_no_tk_name_fallback.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Part* part = score->parts().front();
    ASSERT_NE(part, nullptr);
    const QString longName = part->longName().toQString();
    EXPECT_FALSE(longName.isEmpty())
        << "Part must have a non-empty name even when name recovery fails";
    delete score;
}

TEST_F(Tst_Instruments, small_tk_midi_read_from_correct_offset)
{
    // smallTK layout stores the MIDI program at a different offset; reading the wrong one lands in the
    // zero-padded name area (program 0 -> Grand Piano). MIDI 49 must resolve to a non-Piano template.
    MasterScore* score = readEncoreScore("instruments_small_tk_midi49.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_NE(inst->id(), String(u"grand-piano"))
        << "MIDI 49 must be read from smallTK offset (contentFilePos+offset+76=390), "
        "not zero-padded name area; result must not be Grand Piano fallback";
    delete score;
}

TEST_F(Tst_Instruments, small_tk_key_read_from_correct_offset)
{
    // smallTK layout stores the Key at a distinct offset the reader used to skip; +6 must be read and applied.
    MasterScore* score = readEncoreScore("instruments_small_tk_key6.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->transpose().chromatic, 6)
        << "Key=6 must be read from smallTK offset (contentFilePos+varSize+53=367)";
    delete score;
}

TEST_F(Tst_Instruments, total_size_tk_midi_read_from_content_offset)
{
    // Encore 4.x TK varSize is the TOTAL block size, so the stride equals varSize and MIDI sits at
    // content[60]. Both instruments' programs must be read from there, not the 5.x-layout offset.
    MasterScore* score = readEncoreScore("instruments_total_size_tk_two_instrs.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(static_cast<int>(score->parts().size()), 2)
        << "File has 2 instruments; both must be parsed";
    const Instrument* inst0 = score->parts()[0]->instrument();
    const Instrument* inst1 = score->parts()[1]->instrument();
    ASSERT_NE(inst0, nullptr);
    ASSERT_NE(inst1, nullptr);
    EXPECT_NE(inst0->id(), String(u"grand-piano"))
        << "MIDI=49 must be read from total-size TK content[60]; must not fall back to Grand Piano";
    EXPECT_NE(inst1->id(), String(u"grand-piano"))
        << "MIDI=34 must be read from total-size TK content[60]; must not fall back to Grand Piano";
    delete score;
}

TEST_F(Tst_Instruments, total_size_tk_key_read_from_entry_end)
{
    // Encore 4.5.x TK varSize is the TOTAL block size, and its entries are long enough that the
    // per-staff tables sit near the entry end: the program table 46 bytes before it and the key
    // transposition 23 bytes before that. Reading the key from a fixed position inside the content
    // lands in the name padding, so both parts came in at concert pitch (chromatic 0).
    MasterScore* score = readEncoreScore("instruments_total_size_tk_key_from_entry_end.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(static_cast<int>(score->parts().size()), 2)
        << "File declares 2 instruments; both must appear as parts";
    const Instrument* inst0 = score->parts()[0]->instrument();
    const Instrument* inst1 = score->parts()[1]->instrument();
    ASSERT_NE(inst0, nullptr);
    ASSERT_NE(inst1, nullptr);
    EXPECT_EQ(inst0->transpose().chromatic, -9)
        << "Key=-9 sits 69 bytes before the entry end in the total-size layout";
    EXPECT_EQ(inst1->transpose().chromatic, -14)
        << "Key=-14 sits 69 bytes before the entry end in the total-size layout";
    delete score;
}

// The per-staff tables are runs of one byte per voice, and that shape is what proves one is there.
// Demanding a program byte that differs from the channels throws out two real tables: a staff with
// no instrument assigned, whose program is zero, and one whose channel number happens to equal its
// program. Their keys went unread: in the corpus that cost a laud and a guitar their octave.
TEST_F(Tst_Instruments, key_read_from_a_table_its_run_shape_proves)
{
    MasterScore* score = readEncoreScore("instruments_key_from_run_shaped_table.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(static_cast<int>(score->parts().size()), 2);
    const Instrument* inst0 = score->parts()[0]->instrument();
    const Instrument* inst1 = score->parts()[1]->instrument();
    ASSERT_NE(inst0, nullptr);
    ASSERT_NE(inst1, nullptr);
    EXPECT_EQ(inst0->transpose().chromatic, -9) << "a channel run with no program still places the table";
    EXPECT_EQ(inst1->transpose().chromatic, -14) << "channel and program being one number does not unplace it";
    delete score;
}

// A staff with neither channel nor program leaves a stretch of zeros where its tables belong, and
// zeros prove nothing. What places them is the distance measured on a sibling entry, since the
// tables sit the same distance into every entry of a file.
TEST_F(Tst_Instruments, key_placed_by_the_distance_a_sibling_entry_proves)
{
    MasterScore* score = readEncoreScore("instruments_key_from_a_sibling_measured_table.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(static_cast<int>(score->parts().size()), 2);
    const Instrument* inst1 = score->parts()[1]->instrument();
    ASSERT_NE(inst1, nullptr);
    EXPECT_EQ(inst1->transpose().chromatic, -5)
        << "the second entry proves nothing on its own; the first says where to look";
    delete score;
}

// A score whose staves were never assigned an instrument holds no channel and no program anywhere,
// so nothing proves where the tables sit and there is no sibling to measure either. The keys are
// still 23 bytes ahead of where this layout keeps the tables, counted back from the entry end.
TEST_F(Tst_Instruments, key_read_where_nothing_at_all_is_assigned)
{
    MasterScore* score = readEncoreScore("instruments_key_when_nothing_is_assigned.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(static_cast<int>(score->parts().size()), 2);
    const Instrument* inst0 = score->parts()[0]->instrument();
    const Instrument* inst1 = score->parts()[1]->instrument();
    ASSERT_NE(inst0, nullptr);
    ASSERT_NE(inst1, nullptr);
    EXPECT_EQ(inst0->transpose().chromatic, -9);
    EXPECT_EQ(inst1->transpose().chromatic, -14);
    delete score;
}

// Encore 4 writes a fixed-stride entry table and marks only some entries with a TK magic. Where the
// first is unmarked the file was taken for one with no blocks at all, and read at the absolute
// positions of two other layouts: the name came back as whatever text the page blocks spell, and the
// program and the key as nothing. Where the one magic sits proves the stride, and that places all
// three fields of every entry.
TEST_F(Tst_Instruments, entries_read_at_the_stride_the_file_proves)
{
    MasterScore* score = readEncoreScore("instruments_table_the_file_measures_itself.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(static_cast<int>(score->parts().size()), 2);
    ASSERT_GE(static_cast<int>(score->parts().size()), 3);
    EXPECT_EQ(score->parts()[1]->longName(), String(u"TenorSax"))
        << "the unmarked entry names itself, rather than the word planted at the formula position";
    const Instrument* inst1 = score->parts()[1]->instrument();
    ASSERT_NE(inst1, nullptr);
    EXPECT_EQ(inst1->transpose().chromatic, -14) << "and carries its key where its marked sibling does";
    delete score;
}

// A band score of ten staves with no TK magic anywhere. Choosing between the two known layouts by
// where the first block falls reads it as a table of entries of 2158 bytes: the first name is found
// and every later probe walks into the music, while the programs and keys are looked for at absolute
// positions holding other things. The span from the table base to the first block divides by the
// instrument count and says what the entries measure.
TEST_F(Tst_Instruments, unmarked_table_read_at_the_stride_its_span_gives)
{
    MasterScore* score = readEncoreScore("instruments_unmarked_table_of_ten.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(static_cast<int>(score->parts().size()), 10);
    EXPECT_EQ(score->parts()[1]->longName(), String(u"Trompeta 1"));
    EXPECT_EQ(score->parts()[6]->longName(), String(u"Tuba"));
    const Instrument* inst0 = score->parts()[0]->instrument();
    const Instrument* inst9 = score->parts()[9]->instrument();
    ASSERT_NE(inst0, nullptr);
    ASSERT_NE(inst9, nullptr);
    EXPECT_NE(inst0->id(), String(u"grand-piano")) << "the program of the first entry is read too";
    EXPECT_EQ(inst9->transpose().chromatic, -3) << "and the key of the last one";
    delete score;
}

TEST_F(Tst_Instruments, total_size_tk_key_read_from_other_generation_distance)
{
    // These entries keep their per-staff tables at the other generation's distance from the entry
    // end, 44 rather than 46, so the channel run covers position 46. The key must come from 23
    // bytes ahead of the real table (-3), not from 23 ahead of the channel run, where the file
    // holds an unrelated +1.
    MasterScore* score = readEncoreScore("instruments_total_size_tk_key_not_from_channel_run.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(static_cast<int>(score->parts().size()), 2)
        << "File declares 2 instruments; both must appear as parts";
    EXPECT_EQ(score->parts()[0]->instrument()->transpose().chromatic, -3)
        << "Key must follow the program table, wherever the entry keeps it";
    EXPECT_EQ(score->parts()[1]->instrument()->transpose().chromatic, -3)
        << "Key must follow the program table, wherever the entry keeps it";
    delete score;
}

TEST_F(Tst_Instruments, no_tk_compact_table_reads_key_for_every_instrument)
{
    // No TK blocks and the compact per-staff table: every instrument's key sits 23 bytes ahead of
    // its own program table, not only the first one's.
    MasterScore* score = readEncoreScore("instruments_no_tk_compact_table_two_instrs.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(static_cast<int>(score->parts().size()), 2)
        << "File declares 2 instruments; both must appear as parts";
    EXPECT_EQ(score->parts()[0]->instrument()->transpose().chromatic, -2);
    EXPECT_EQ(score->parts()[1]->instrument()->transpose().chromatic, -9)
        << "The second instrument's key must be read too, at 390 + 112 - 23";
    delete score;
}

TEST_F(Tst_Instruments, oversized_varsize_key_read_from_entry)
{
    // The declared block size is 0x70000000, as Encore 4 writes it: it masks to zero and exceeds
    // the block, so it says nothing about the layout and the entry decides. Trusting it sends the
    // read to the compact table of a file that has none.
    MasterScore* score = readEncoreScore("instruments_oversized_varsize_key_from_entry_end.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    EXPECT_EQ(score->parts()[0]->instrument()->transpose().chromatic, -12)
        << "Key must come from the entry, 23 bytes ahead of its program table";
    delete score;
}

TEST_F(Tst_Instruments, total_size_tk_midi_read_from_other_generation_distance)
{
    // Same file as the key test above: the tables sit 44 bytes before the entry end, so the usual
    // position 46 falls inside the channel run. Reading the program there returns the channel
    // number (1), which resolves to Grand Piano; the program at the confirmed table is 75.
    MasterScore* score = readEncoreScore("instruments_total_size_tk_key_not_from_channel_run.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts()[0]->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"soprano-recorder"))
        << "Program 75 sits at the confirmed table; reading the channel run instead gives 1, a piano";
    delete score;
}

TEST_F(Tst_Instruments, small_tk_tables_are_not_borrowed_from_the_next_entry)
{
    // Instrument 0 keeps no per-staff table, and the position its declared size points at falls
    // inside instrument 1, which does keep one. With the stride measured between the two blocks
    // that position is known to be outside instrument 0, so it must not be read: instrument 0 has
    // no program and lands on the Grand Piano fallback rather than on instrument 1's program 90.
    MasterScore* score = readEncoreScore("instruments_small_tk_no_cross_entry_tables.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(static_cast<int>(score->parts().size()), 2)
        << "File declares 2 instruments; both must appear as parts";
    const Instrument* inst0 = score->parts()[0]->instrument();
    ASSERT_NE(inst0, nullptr);
    EXPECT_EQ(inst0->id(), String(u"grand-piano"))
        << "An instrument with no table of its own must not take the next instrument's program";
    delete score;
}

// An empty name on a real TK block is authoritative: the importer must fall back to "Part N" rather than
// probe the formula offset (where unrelated bytes would produce a garbage name).
TEST_F(Tst_Instruments, tk_empty_name_is_authoritative_not_recovered)
{
    MasterScore* score = readEncoreScore("instruments_tk_empty_name_authoritative.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(static_cast<int>(score->parts().size()), 2)
        << "File declares 2 instruments; both must appear as parts";
    EXPECT_EQ(score->parts()[1]->longName(), String(u"Part 2"))
        << "An empty name on a real TK block is authoritative; instrument 1 "
        "must fall back to 'Part 2', not recover garbage from the formula offset";
    delete score;
}

TEST_F(Tst_Instruments, no_tk_blocks_reads_midi_and_key_from_large_tk_offsets)
{
    // instruments_no_tk_blocks_midi_key.enc: TK00 magic zeroed, MIDI=69 at 2278, Key=6 at 2255.
    // Expected: oboe template selected (MIDI 68 0-indexed = oboe), transposition +6.
    MasterScore* score = readEncoreScore("instruments_no_tk_blocks_midi_key.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"oboe"))
        << "MIDI=69 (oboe) must be read from large-TK offset 2278 even when TK blocks are absent";
    EXPECT_EQ(inst->transpose().chromatic, 6)
        << "Key=6 must be read from large-TK offset 2255 and applied as transposition";
    delete score;
}

TEST_F(Tst_Instruments, no_tk_blocks_large_tk_layout_reads_all_instrument_names)
{
    // No-TK files with a large-TK layout must use the large stride when recovering names, or the second
    // instrument reads from empty bytes and falls back to "Part 2".
    MasterScore* score = readEncoreScore("instruments_no_tk_large_tk_two_names.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(static_cast<int>(score->parts().size()), 2)
        << "File declares 2 instruments; both must appear as parts";
    const QString name0 = score->parts()[0]->longName().toQString();
    const QString name1 = score->parts()[1]->longName().toQString();
    EXPECT_EQ(name0, QString("Oboe"))
        << "Instrument 0 name must be read from NAME_BASE=202 with step=2158";
    EXPECT_EQ(name1, QString("Cello"))
        << "Instrument 1 name must be read from NAME_BASE+2158=2360 (not 202+112=314)";
    delete score;
}

// A drumset staff (GM percussion range) must get a percussion clef, overriding the pitched clef stored in
// the LINE block. See ENCORE_IMPORTER.md §Instruments in the GM Percussive range (MIDI programs 113 to 128).
TEST_F(Tst_Instruments, gm_perc_range_drumset_staff_gets_perc_clef)
{
    MasterScore* score = readEncoreScore("instruments_gm_perc_range_taiko.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->staves().empty());

    const Staff* st = score->staff(0);
    ASSERT_NE(st, nullptr);

    Measure* m0 = score->firstMeasure();
    ASSERT_NE(m0, nullptr);
    Segment* cs = m0->findSegment(SegmentType::HeaderClef, m0->tick());
    ASSERT_NE(cs, nullptr) << "First measure must have a header clef segment";

    bool foundPerc = false;
    for (EngravingItem* el : cs->elist()) {
        if (el && el->isClef()) {
            const Clef* clef = toClef(el);
            if (clef->clefType() == ClefType::PERC || clef->clefType() == ClefType::PERC2) {
                foundPerc = true;
            }
        }
    }
    EXPECT_TRUE(foundPerc)
        << "Drumset staff (GM prg=116) must use percussion clef, "
        "not the LINE-block clef (C3L/C4L/F)";

    delete score;
}

// Genuine simultaneous chord tones on a percussion staff must survive the short-rdur MIDI-artifact filter.
// The first on-staff note and chord extensions bypass the filter so a close-tick chord is not thinned.
TEST_F(Tst_Instruments, gm_perc_chord_notes_not_dropped_by_artifact_filter)
{
    MasterScore* score = readEncoreScore("instruments_gm_perc_chord_notes.enc");
    ASSERT_NE(score, nullptr);

    Measure* m0 = score->firstMeasure();
    ASSERT_NE(m0, nullptr);

    Segment* firstSeg = m0->first(SegmentType::ChordRest);
    ASSERT_NE(firstSeg, nullptr);
    EngravingItem* el = firstSeg->element(0);
    ASSERT_NE(el, nullptr);
    ASSERT_TRUE(el->isChord());

    const Chord* chord = toChord(el);
    EXPECT_EQ(static_cast<int>(chord->notes().size()), 2)
        << "Both chord notes (pit=60 and pit=64) must survive the MIDI artifact "
        "filter: note@0 is the first on-staff note (bypass: savedPrevMidiTick<0) "
        "and note@5 is a chord extension (bypass: isChordExt=true)";

    delete score;
}

// A MIDI program in the GM percussive range with a name matching no template must route to drumset,
// not fall back to Grand Piano.
TEST_F(Tst_Instruments, gm_perc_range_midi_program_routes_to_drumset)
{
    MasterScore* score = readEncoreScore("instruments_gm_perc_range_taiko.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"drumset"))
        << "MIDI program 116 (Taiko Drum, GM Percussive range 113-128) must route "
        "to drumset even when the instrument name matches nothing";
    EXPECT_NE(inst->drumset(), nullptr)
        << "Drumset instrument must carry a drumset object";
    delete score;
}

// encKey=0 ("sounds as written") must zero even an octave template transposition (e.g. acoustic-bass -12),
// so notes display at Encore's written pitch. See ENCORE_IMPORTER.md §Per-instrument Key transposition.
TEST_F(Tst_Instruments, key0_zeroes_octave_template_transposition)
{
    MasterScore* score = readEncoreScore("instruments_bass_enckey0_no_octave_transpos.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->transpose().chromatic, 0)
        << "encKey=0 (sounds as written) must zero the template's octave transposition (-12) "
        "so notes display at Encore's written pitch, not one octave higher";

    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);
    Segment* seg = m->first(SegmentType::ChordRest);
    ASSERT_NE(seg, nullptr);
    EngravingItem* el = seg->element(0);
    ASSERT_TRUE(el && el->isChord());
    EXPECT_EQ(toChord(el)->notes().front()->pitch(), 45)
        << "Concert pitch A2(45) must be stored unchanged; octave shift from template must not apply";

    delete score;
}

// MIDI lookup must use only each template's primary channel, so MIDI 44 (Tremolo Strings) does not match
// acoustic-bass via its tremolo secondary channel.
TEST_F(Tst_Instruments, midi44_does_not_resolve_to_acoustic_bass_via_tremolo_channel)
{
    MasterScore* score = readEncoreScore("instruments_compact_no_tk_midi_oboe.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"oboe"))
        << "MIDI 69 must resolve to oboe; acoustic-bass must not match via tremolo channel";
    delete score;
}

// Trailing punctuation must be stripped from the name needle so "Bandurr. I" matches Bandurria.
TEST_F(Tst_Instruments, abbreviated_name_with_trailing_dot_matches_bandurria)
{
    MasterScore* score = readEncoreScore("instruments_abbreviated_name_bandurr.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts().front()->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"bandurria"))
        << "Name 'Bandurr. I' must resolve to bandurria after punctuation stripping";
    delete score;
}

// v0xC2 files without a ~~~~ block use a distinct compact-table layout; using the ~~~~ stride/offsets
// shifts each instrument's name and MIDI by one entry. Names must stay on their own instrument.
TEST_F(Tst_Instruments, c2_no_tilde_compact_instr1_name_not_duplicated_to_instr0)
{
    MasterScore* score = readEncoreScore("instruments_c2_no_tilde_compact_names_midi.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_EQ(score->parts().size(), 3u);
    EXPECT_EQ(score->parts()[1]->longName(), String(u"Guitarra"))
        << "Name 'Guitarra' must be assigned to instrument [1], not [0]";
    EXPECT_NE(score->parts()[0]->longName(), String(u"Guitarra"))
        << "Instrument [0] must not receive instrument [1]'s name";
    delete score;
}

TEST_F(Tst_Instruments, c2_no_tilde_compact_midi_assigned_to_correct_instr)
{
    // Same file: MIDI programs must not be shifted by one entry, so adjacent instruments do not collapse
    // to the same template.
    MasterScore* score = readEncoreScore("instruments_c2_no_tilde_compact_names_midi.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_EQ(score->parts().size(), 3u);
    const String id0 = score->parts()[0]->instrument()->id();
    const String id1 = score->parts()[1]->instrument()->id();
    const String id2 = score->parts()[2]->instrument()->id();
    EXPECT_NE(id0, id1) << "Instrument [0] must not match instrument [1] (MIDI shifted bug)";
    EXPECT_NE(id1, id2) << "Instrument [1] must not match instrument [2]";
    delete score;
}

// In v0xC2 ~~~~-block files, an instrument whose name block has printable ASCII must still have its MIDI
// read from block+60 rather than being skipped (which left midiProgram 0 -> Grand Piano).
TEST_F(Tst_Instruments, c2_tilde_primary_block_midi_read_from_offset_60)
{
    MasterScore* score = readEncoreScore("instruments_c2_tilde_primary_block_midi.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_EQ(score->parts().size(), 1u);
    EXPECT_NE(score->parts()[0]->instrument()->id(), String(u"grand-piano"))
        << "Primary-block MIDI=25 at block+60 must be read; Grand Piano means midiProgram stayed 0";
    delete score;
}
TEST_F(Tst_Instruments, orchestra_loads_with_all_parts)
{
    MasterScore* score = readEncoreScore("kordorkestro.enc");
    ASSERT_NE(score, nullptr);
    EXPECT_GT(score->parts().size(), 1u) << "Orchestra should have multiple parts";
    EXPECT_GT(score->nstaves(), 1u) << "Orchestra should have multiple staves";
    EXPECT_GT(score->nmeasures(), 0);
    delete score;
}

TEST_F(Tst_Instruments, orchestra_sanity_check)
{
    MasterScore* score = readEncoreScore("kordorkestro.enc");
    ASSERT_NE(score, nullptr);
    muse::Ret ret = score->sanityCheck();
    EXPECT_TRUE(ret) << "kordorkestro should pass sanityCheck: " << ret.text();
    delete score;
}

// Positive octave Key: a clef is NOT decorated with an 8va (octave-up clefs are rare and Encore
// shows such instruments with a plain clef). The octave becomes a playback transposition, so the
// staff keeps its plain G clef and the notes stay at their written height.
TEST_F(Tst_Instruments, v0c4_positive_octave_key_keeps_g_clef)
{
    MasterScore* score = readEncoreScore("structure_g_clef_8va_from_key.enc");
    ASSERT_NE(score, nullptr);
    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);
    Segment* seg = m->findSegment(SegmentType::HeaderClef, m->tick());
    ASSERT_NE(seg, nullptr);
    EngravingItem* el = seg->element(0);
    ASSERT_TRUE(el && el->isClef());
    EXPECT_EQ(toClef(el)->clefType(), ClefType::G)
        << "G clef + Key=+12 must keep a plain G clef (no 8va)";
    ASSERT_FALSE(score->parts().empty());
    EXPECT_EQ(score->parts()[0]->instrument()->transpose().chromatic, 12)
        << "positive octave is carried as a playback transposition (+12)";
    delete score;
}

// Binary-driven clef rule: F clef + Key=-12 -> F8_VB. No template required.
TEST_F(Tst_Instruments, v0c4_f_clef_8vb_from_key)
{
    MasterScore* score = readEncoreScore("structure_f_clef_8vb_from_key.enc");
    ASSERT_NE(score, nullptr);
    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);
    Segment* seg = m->findSegment(SegmentType::HeaderClef, m->tick());
    ASSERT_NE(seg, nullptr);
    EngravingItem* el = seg->element(0);
    ASSERT_TRUE(el && el->isClef());
    EXPECT_EQ(toClef(el)->clefType(), ClefType::F8_VB)
        << "F clef + Key=-12 must yield F8_VB";
    delete score;
}

// Positive octave Key with an F clef (the tuba "Bajo" case): keep a plain F clef and carry the
// octave as a playback transposition, so the bass instrument reads as clave de fa, not F8va.
TEST_F(Tst_Instruments, v0c4_positive_octave_key_keeps_f_clef)
{
    MasterScore* score = readEncoreScore("structure_f_clef_8va_from_key.enc");
    ASSERT_NE(score, nullptr);
    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);
    Segment* seg = m->findSegment(SegmentType::HeaderClef, m->tick());
    ASSERT_NE(seg, nullptr);
    EngravingItem* el = seg->element(0);
    ASSERT_TRUE(el && el->isClef());
    EXPECT_EQ(toClef(el)->clefType(), ClefType::F)
        << "F clef + Key=+12 must keep a plain F clef (no 8va)";
    ASSERT_FALSE(score->parts().empty());
    EXPECT_EQ(score->parts()[0]->instrument()->transpose().chromatic, 12)
        << "positive octave is carried as a playback transposition (+12)";
    delete score;
}

// Tokenizer: a trailing ordinal after a non-space separator ("Trumpet-1") must be stripped so
// the base name "Trumpet" still matches. MIDI 41 (Violin) is the wrong answer if it is not.
TEST_F(Tst_Instruments, instrument_name_trailing_number_after_dash_stripped)
{
    MasterScore* score = readEncoreScore("instruments_name_trailing_number.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts()[0]->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_TRUE(inst->id().contains(String(u"trumpet")))
        << "\"Trumpet-1\" must match a Trumpet (trailing \"-1\" stripped), not the MIDI fallback; got "
        << inst->id().toStdString();
    delete score;
}

// Tokenizer: words split on '-' (not only spaces), so "French-Horn" yields the needle "horn"
// and matches the Horn template. MIDI 41 (Violin) is the wrong answer if the split fails.
TEST_F(Tst_Instruments, instrument_name_splits_on_dash_separator)
{
    MasterScore* score = readEncoreScore("instruments_name_dash_separator.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts()[0]->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_TRUE(inst->id().contains(String(u"horn")))
        << "\"French-Horn\" must split on '-' and match a Horn, not the MIDI fallback; got "
        << inst->id().toStdString();
    delete score;
}

// Weak (substring-only) name match must not let a treble bugle sharing the tuba's MIDI program
// outrank the GM instrument. "Contrabass" + MIDI 59 (Tuba) resolves to a bass-clef instrument,
// not the treble "Contrabass Bugle". Mirrors the Spanish "Bajo" -> "Clarín contrabajo" case.
TEST_F(Tst_Instruments, instrument_weak_substring_name_defers_to_midi)
{
    MasterScore* score = readEncoreScore("instruments_weak_name_defers_to_midi.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    const Instrument* inst = score->parts()[0]->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_NE(inst->id(), String(u"contrabass-bugle"))
        << "weak substring name match must not pick the treble bugle";
    EXPECT_TRUE(inst->id().contains(String(u"tuba")))
        << "must defer to MIDI program 59 (Tuba); got " << inst->id().toStdString();
    delete score;
}

// Binary-driven clef rule: G clef + Key=-7 (non-octave) -> plain G.
TEST_F(Tst_Instruments, v0c4_non_octave_key_keeps_clef)
{
    MasterScore* score = readEncoreScore("structure_non_octave_key_keeps_clef.enc");
    ASSERT_NE(score, nullptr);
    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);
    Segment* seg = m->findSegment(SegmentType::HeaderClef, m->tick());
    ASSERT_NE(seg, nullptr);
    EngravingItem* el = seg->element(0);
    ASSERT_TRUE(el && el->isClef());
    EXPECT_EQ(toClef(el)->clefType(), ClefType::G)
        << "G clef + Key=-7 (non-octave) must keep plain G";
    delete score;
}

// Regression: laud has plain G clef in Encore but Key=-12. Binary-driven rule maps G+Key=-12 -> G8_VB.
TEST_F(Tst_Instruments, v0c4_octave_bassa_clef_override)
{
    MasterScore* score = readEncoreScore("structure_octave_bassa_clef_override.enc");
    ASSERT_NE(score, nullptr) << "Failed to load structure_octave_bassa_clef_override.enc";
    muse::Ret ret = score->sanityCheck();
    EXPECT_TRUE(ret) << "Corrupted: " << ret.text();

    ASSERT_EQ(score->parts().size(), 1u);
    const Instrument* inst = score->parts()[0]->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->id(), String(u"laud"));

    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);
    Segment* clefSeg = m->findSegment(SegmentType::HeaderClef, m->tick());
    ASSERT_NE(clefSeg, nullptr) << "header clef segment missing";
    EngravingItem* clefEl = clefSeg->element(0);
    ASSERT_NE(clefEl, nullptr);
    ASSERT_TRUE(clefEl->isClef());
    EXPECT_EQ(toClef(clefEl)->clefType(), ClefType::G8_VB)
        << "laud staff must carry G8_VB (template clef), not the plain G stored by Encore";

    Chord* firstChord = nullptr;
    for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        EngravingItem* el = s->element(0);
        if (el && el->isChord()) {
            firstChord = toChord(el);
            break;
        }
    }
    ASSERT_NE(firstChord, nullptr);
    ASSERT_EQ(firstChord->notes().size(), 1u);
    EXPECT_EQ(firstChord->notes()[0]->pitch(), 76 - 12);
    delete score;
}

// Regression: bass guitar F clef + Key=-12 must yield F8_VB (binary-driven rule).
TEST_F(Tst_Instruments, v0c4_bass_guitar_transposing_clef)
{
    MasterScore* score = readEncoreScore("instruments_bass_guitar_transposing_clef.enc");
    ASSERT_NE(score, nullptr) << "Failed to load instruments_bass_guitar_transposing_clef.enc";
    muse::Ret ret = score->sanityCheck();
    EXPECT_TRUE(ret) << "Corrupted: " << ret.text();

    ASSERT_EQ(score->parts().size(), 1u);
    const Instrument* inst = score->parts()[0]->instrument();
    ASSERT_NE(inst, nullptr);
    EXPECT_EQ(inst->transpose().chromatic, -12)
        << "matched instrument template must be a bass-guitar variant (transposeChromatic = -12)";

    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);
    Segment* clefSeg = m->findSegment(SegmentType::HeaderClef, m->tick());
    ASSERT_NE(clefSeg, nullptr);
    EngravingItem* clefEl = clefSeg->element(0);
    ASSERT_NE(clefEl, nullptr);
    ASSERT_TRUE(clefEl->isClef());
    EXPECT_EQ(toClef(clefEl)->clefType(), ClefType::F8_VB)
        << "F clef + Key=-12 must yield F8_VB (binary-driven rule); "
        "template transposing clef (plain F) is no longer preferred";

    Chord* firstChord = nullptr;
    for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        EngravingItem* el = s->element(0);
        if (el && el->isChord()) {
            firstChord = toChord(el);
            break;
        }
    }
    ASSERT_NE(firstChord, nullptr);
    ASSERT_EQ(firstChord->notes().size(), 1u);
    EXPECT_EQ(firstChord->notes()[0]->pitch(), 45 - 12)
        << "Key = -12 applied: binary 45 -> m_pitch 33 (sounding A1)";
    delete score;
}

// Regression: Key offset (signed int8 at PRG_BASE-23+n*PRG_STEP) must be applied per-staff.
TEST_F(Tst_Instruments, v0c4_key_transposition_per_staff)
{
    MasterScore* score = readEncoreScore("structure_key_per_staff.enc");
    ASSERT_NE(score, nullptr) << "Failed to load structure_key_per_staff.enc";
    muse::Ret ret = score->sanityCheck();
    EXPECT_TRUE(ret) << "Corrupted: " << ret.text();

    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);

    auto firstChordTopPitch = [m](int staffIdx) -> int {
        const track_idx_t base = staffIdx * VOICES;
        for (Segment* s = m->first(SegmentType::ChordRest);
             s; s = s->next(SegmentType::ChordRest)) {
            for (int v = 0; v < static_cast<int>(VOICES); ++v) {
                EngravingItem* el = s->element(base + v);
                if (el && el->isChord()) {
                    return toChord(el)->upNote()->pitch();
                }
            }
        }
        return -1;
    };

    EXPECT_EQ(firstChordTopPitch(0), 69)
        << "staff 0 first chord top pitch (Key=0): expected 69";
    EXPECT_EQ(firstChordTopPitch(1), 69 - 12)
        << "staff 1 first chord top pitch (Key=-12): expected 57";
    delete score;
}

// Regression: voice >= VOICES (e.g. voice=4) was silently dropped; fix maps out-of-range voices to voice 0.
// Also: short names (1-3 chars) skip name+MIDI matcher and fall through to Grand Piano template.
TEST_F(Tst_Instruments, v0c4_satb_short_names_with_voice4_bass_lyrics)
{
    MasterScore* score = readEncoreScore("text_satb_short_names_voice4_lyrics.enc");
    ASSERT_NE(score, nullptr) << "Failed to load text_satb_short_names_voice4_lyrics.enc";
    muse::Ret ret = score->sanityCheck();
    EXPECT_TRUE(ret) << "Corrupted: " << ret.text();

    const int totalStaves = static_cast<int>(score->nstaves());
    ASSERT_EQ(totalStaves, 4) << "score must carry 4 staves (SATB)";
    const int bassStaff = totalStaves - 1;

    int bassChords = 0;
    int bassLyrics = 0;
    for (MeasureBase* mb = score->first(); mb; mb = mb->next()) {
        if (!mb->isMeasure()) {
            continue;
        }
        for (Segment* s = toMeasure(mb)->first(SegmentType::ChordRest);
             s; s = s->next(SegmentType::ChordRest)) {
            for (int v = 0; v < static_cast<int>(VOICES); ++v) {
                EngravingItem* el = s->element(bassStaff * VOICES + v);
                if (el && el->isChord()) {
                    Chord* c = toChord(el);
                    ++bassChords;
                    bassLyrics += static_cast<int>(c->lyrics().size());
                }
            }
        }
    }
    EXPECT_GE(bassChords, 4) << "bass staff must carry the four voice-4 chords";
    EXPECT_GE(bassLyrics, 4) << "bass lyrics must attach to the voice-0 chords";

    ASSERT_EQ(score->parts().size(), 4u);
    const String expectedLabels[] = { u"S", u"C", u"T", u"B" };
    for (size_t i = 0; i < 4; ++i) {
        const Part* part = score->parts()[i];
        const Instrument* inst = part->instrument();
        ASSERT_NE(inst, nullptr);
        EXPECT_EQ(inst->id(), String(u"grand-piano"))
            << "part " << i << " (label '" << expectedLabels[i].toStdString()
            << "'): short names must fall back to Grand Piano";
        EXPECT_EQ(part->longName(), expectedLabels[i])
            << "the original Encore label is preserved as longName";
    }
    delete score;
}

// Oboe with keyTransposeSemitones=5: instrument transposition must be chromatic=5, diatonic=3.
TEST_F(Tst_Instruments, key_transposition_non_octave_oboe)
{
    MasterScore* score = readEncoreScore("importer_transp_oboe_jota.enc");
    ASSERT_NE(score, nullptr);
    Staff* staff = score->staff(0);
    ASSERT_NE(staff, nullptr);
    const Interval iv = staff->part()->instrument()->transpose();
    EXPECT_EQ(iv.chromatic, 5);
    EXPECT_EQ(iv.diatonic, 3);
    muse::Ret ret = score->sanityCheck();
    EXPECT_TRUE(ret) << ret.text();
    delete score;
}

// Must import cleanly: correct measure count, no DOM corruption.
TEST_F(Tst_Instruments, percussion_drum_kit_no_crash)
{
    MasterScore* score = readEncoreScore("importer_perc_bateria.enc");
    ASSERT_NE(score, nullptr);
    EXPECT_EQ(score->nmeasures(), 36);
    muse::Ret ret = score->sanityCheck();
    EXPECT_TRUE(ret) << ret.text();
    delete score;
}

// Regression: compact-TK files (varsize=112) don't follow PRG_BASE+n*PRG_STEP for Key bytes.
TEST_F(Tst_Instruments, v0c4_compact_tk_ignores_key_byte)
{
    MasterScore* score = readEncoreScore("instruments_compact_tk_ignores_key_byte.enc");
    ASSERT_NE(score, nullptr) << "Failed to load instruments_compact_tk_ignores_key_byte.enc";
    muse::Ret ret = score->sanityCheck();
    EXPECT_TRUE(ret) << "Corrupted: " << ret.text();

    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);
    Chord* firstChord = nullptr;
    for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        EngravingItem* el = s->element(0);
        if (el && el->isChord()) {
            firstChord = toChord(el);
            break;
        }
    }
    ASSERT_NE(firstChord, nullptr);
    ASSERT_EQ(firstChord->notes().size(), 1u);
    EXPECT_EQ(firstChord->notes()[0]->pitch(), 76)
        << "compact-TK file: garbage Key byte at formula offset must be "
        "ignored; imported pitch stays at binary 76 (not 76+8=84)";
    delete score;
}

// ===========================================================================
// FIX: the importer never rebuilt the MIDI mapping, so every part's channel
// stayed at -1. Reading the score into an .mscz hides this (the file read path
// rebuilds the mapping on load), but exporting straight to MusicXML calls
// Part::midiPort(), which indexes m_midiMapping[-1] and crashes. After import,
// every part must own a valid (>= 0) MIDI channel and a safe MIDI port.
// ===========================================================================
TEST_F(Tst_Instruments, midi_mapping_is_built_for_every_part)
{
    MasterScore* score = readEncoreScore("instruments_compact_tk_ignores_key_byte.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_FALSE(score->parts().empty());
    for (const Part* part : score->parts()) {
        const Instrument* inst = part->instrument();
        ASSERT_NE(inst, nullptr);
        EXPECT_GE(inst->channel(0)->channel(), 0)
            << "import must assign a MIDI channel; -1 makes midiPort() index out of bounds";
        EXPECT_GE(part->midiPort(), 0)
            << "midiPort() must be valid so MusicXML export does not crash";
    }
    delete score;
}

// Name-confidence matcher tests, calling the matcher directly. A confident match (exact, unique, or an
// unambiguous normalized/plural/fuzzy match) must be flagged confident so the weak-name -> MIDI override
// does not discard it for a placeholder program.
TEST_F(Tst_Instruments, plural_name_depluralized_and_unique)
{
    using namespace mu::iex::enc;
    bool exact = false, unique = false;
    // A plural name must collapse to its singular stem and match the unique template confidently.
    const InstrumentTemplate* t = findEncoreInstrumentTemplate(
        QStringLiteral("Bandurrias"), -1, ENC_KEY_NO_FILTER, &exact, &unique);
    ASSERT_NE(t, nullptr);
    EXPECT_EQ(t->id, String(u"bandurria"));
    EXPECT_TRUE(exact || unique)
        << "a depluralized stem must match the Bandurria template confidently, not weakly";
}

TEST_F(Tst_Instruments, attached_digit_name_normalized)
{
    using namespace mu::iex::enc;
    bool exact = false, unique = false;
    // "Bandurria1" (digit attached, no separator) must normalize to "Bandurria".
    const InstrumentTemplate* t = findEncoreInstrumentTemplate(
        QStringLiteral("Bandurria1"), -1, ENC_KEY_NO_FILTER, &exact, &unique);
    ASSERT_NE(t, nullptr);
    EXPECT_EQ(t->id, String(u"bandurria"));
    EXPECT_TRUE(exact || unique) << "attached part number must be stripped to a confident match";
}

TEST_F(Tst_Instruments, fuzzy_unique_name_reported_unique)
{
    using namespace mu::iex::enc;
    bool exact = false, unique = false;
    // "Acordeon" fuzzy-matches only "accordion"; a single close template is confident.
    const InstrumentTemplate* t = findEncoreInstrumentTemplate(
        QStringLiteral("Acordeon"), -1, ENC_KEY_NO_FILTER, &exact, &unique);
    ASSERT_NE(t, nullptr);
    EXPECT_EQ(t->id, String(u"accordion"));
    EXPECT_TRUE(unique) << "a fuzzy match that is the only template above threshold must be unique";
}

TEST_F(Tst_Instruments, ambiguous_name_still_not_unique)
{
    using namespace mu::iex::enc;
    bool exact = false, unique = false;
    // Regression guard: "Guitarra" contains-matches many guitar templates, so it must stay
    // non-unique and keep deferring to the MIDI program (Classical Guitar via MIDI 25).
    const InstrumentTemplate* t = findEncoreInstrumentTemplate(
        QStringLiteral("Guitarra"), -1, ENC_KEY_NO_FILTER, &exact, &unique);
    ASSERT_NE(t, nullptr);
    EXPECT_FALSE(exact);
    EXPECT_FALSE(unique) << "an ambiguous substring name must remain weak so MIDI can correct it";
}

// Class B: a configured MIDI program that no template carries as its primary sound must fall
// back to the nearest template in the same General MIDI family, not to Grand Piano.
TEST_F(Tst_Instruments, gm_family_fallback_for_unmapped_program)
{
    using namespace mu::iex::enc;
    constexpr int kPizzicatoStrings0 = 45;   // GM 46, 0-indexed; Strings family (40..47)
    EXPECT_EQ(findTemplateByMidi(kPizzicatoStrings0), nullptr)
        << "precondition: no template has Pizzicato Strings as its primary program";
    const InstrumentTemplate* t = findTemplateByMidiFamily(kPizzicatoStrings0);
    ASSERT_NE(t, nullptr);
    ASSERT_FALSE(t->channel.empty());
    const int prog = t->channel.front().program();
    EXPECT_GE(prog, 40);
    EXPECT_LE(prog, 47) << "family fallback must stay within the Strings family, not Grand Piano";
}

// Regression: SCO5 (big-endian macOS Encore 5) frames every block's size big-endian
// except the TK instrument blocks, whose size is little-endian ("70 00 00 00" = 112).
// Reading it big-endian and masking to 16 bits yielded 0, so the name-scan loop ran
// zero times and only the first instrument name survived (recovered by position); the
// rest imported as "Part N". The importer must undo the big-endian read of the TK size.
TEST_F(Tst_Instruments, sco5_tk_block_instrument_names)
{
    MasterScore* score = readEncoreScore("instruments_sco5_tk_names.enc");
    ASSERT_NE(score, nullptr) << "Failed to load instruments_sco5_tk_names.enc";
    ASSERT_EQ(score->parts().size(), 2u) << "expected 2 instruments";
    EXPECT_EQ(score->parts().at(0)->longName(), String(u"CORNETA 1"));
    EXPECT_EQ(score->parts().at(1)->longName(), String(u"TROMPETA 2"))
        << "second TK-block name must import, not fall back to a default";
    delete score;
}

// Regression: some Encore 4 saves leave an instrument entry's 8-byte block header zeroed, so the
// TK magic of the first instrument is gone and only TK01 is discoverable. Blocks were assigned to
// instruments in the order they were found, so TK01 landed on instrument 0 ("Dulzaina 2" on the
// first staff) and instrument 1 was left nameless ("Part 2"). A lone block is placed by the digits
// in its magic, the one case where there is no second block to measure the entry stride against.
TEST_F(Tst_Instruments, tk_block_index_selects_its_instrument)
{
    MasterScore* score = readEncoreScore("instruments_tk_index_gap.enc");
    ASSERT_NE(score, nullptr) << "Failed to load instruments_tk_index_gap.enc";
    ASSERT_EQ(score->parts().size(), 2u) << "expected 2 instruments";
    EXPECT_EQ(score->parts().at(0)->longName(), String(u"Dulzaina 1"))
        << "instrument 0 has no TK block; its name must be recovered from its entry position";
    EXPECT_EQ(score->parts().at(1)->longName(), String(u"Dulzaina 2"))
        << "TK01 names instrument 1, not instrument 0";
    delete score;
}

// Regression: the digits in a TKnn magic are not reliable. Files exist whose entries are labelled
// TK00 TK01 TK02 TK04 TK04 TK05 TK06 for seven instruments, skipping an index and repeating another.
// Placing blocks by those digits left a hole and pushed the tail past the end, so every instrument
// from the gap on took the wrong staff. Position in the entry table is what decides.
TEST_F(Tst_Instruments, instrument_slot_comes_from_entry_position_not_magic_digits)
{
    MasterScore* score = readEncoreScore("instruments_tk_magic_digits_unreliable.enc");
    ASSERT_NE(score, nullptr) << "Failed to load instruments_tk_magic_digits_unreliable.enc";
    ASSERT_EQ(score->parts().size(), 4u) << "four entries, four instruments, no phantom part";
    const char16_t* expected[] = { u"Uno", u"Dos", u"Tres", u"Cuatro" };
    for (size_t i = 0; i < 4; ++i) {
        EXPECT_EQ(score->parts().at(i)->longName(), String(expected[i]))
            << "instrument " << i << " must come from the entry in slot " << i;
    }
    delete score;
}

// Regression: in Encore 4 files the instrument entries form a fixed-stride table, but only some
// entries carry a TK magic; the rest have a zeroed block header. Name recovery probed the Encore 5
// stride (2158) and the compact table (112), so the second name of a 242-byte table was never found
// and such an instrument imported as "Part N".
TEST_F(Tst_Instruments, entry_table_names_recovered_from_file_stride)
{
    MasterScore* score = readEncoreScore("instruments_entry_table_names.enc");
    ASSERT_NE(score, nullptr) << "Failed to load instruments_entry_table_names.enc";
    ASSERT_EQ(score->parts().size(), 2u) << "expected 2 instruments";
    EXPECT_EQ(score->parts().at(0)->longName(), String(u"Lead"));
    EXPECT_EQ(score->parts().at(1)->longName(), String(u"Backgnd"))
        << "the entry with no TK magic must still be named, from its stride position";
    delete score;
}

// Regression: Encore 5.0 writes 2158-byte instrument entries but its TK headers may still declare
// varsize 112. The declared size drove the layout choice, so the reader looked for the MIDI program
// at content+188 (empty in a large entry) and every instrument fell back to Grand Piano. The entry
// stride the file implies decides the layout, not the declared size.
TEST_F(Tst_Instruments, large_entry_midi_read_despite_small_declared_size)
{
    MasterScore* score = readEncoreScore("instruments_large_entry_declared_small.enc");
    ASSERT_NE(score, nullptr) << "Failed to load instruments_large_entry_declared_small.enc";
    ASSERT_EQ(score->parts().size(), 2u) << "expected 2 instruments";
    const Instrument* inst0 = score->parts().at(0)->instrument();
    const Instrument* inst1 = score->parts().at(1)->instrument();
    ASSERT_FALSE(inst0->channel().empty());
    ASSERT_FALSE(inst1->channel().empty());
    EXPECT_EQ(inst0->channel(0)->program(), 68) << "GM 69 (Oboe) sits at entry+2084";
    EXPECT_EQ(inst1->channel(0)->program(), 70) << "GM 71 (Bassoon) sits at entry+2084";
    delete score;
}

// Regression: when a TK header declares the TOTAL block size, the entry is 8 bytes shorter than the
// declared varsize suggests, so reading the MIDI program at content+varsize+76 lands past the entry
// and picked up an unrelated byte as a program number (which then chose an instrument by GM family).
// A program offset outside the instrument's own entry must be rejected.
TEST_F(Tst_Instruments, midi_offset_outside_entry_is_rejected)
{
    MasterScore* score = readEncoreScore("instruments_entry_shorter_than_declared.enc");
    ASSERT_NE(score, nullptr) << "Failed to load instruments_entry_shorter_than_declared.enc";
    ASSERT_EQ(score->parts().size(), 1u) << "expected 1 instrument";
    const Instrument* inst = score->parts().at(0)->instrument();
    ASSERT_FALSE(inst->channel().empty());
    EXPECT_EQ(inst->channel(0)->program(), 68) << "GM 69 (Oboe) sits at content+60";
    delete score;
}

// A General MIDI program names a mainstream instrument, so when several templates declare the same
// program and none is tagged "common" the standard ensemble member must win. GM 70 (English Horn)
// used to resolve to Baroque Oboe, which shares program 69 and merely comes first in the file.
TEST_F(Tst_Instruments, midi_program_prefers_standard_ensemble_template)
{
    using namespace mu::iex::enc;
    constexpr int kEnglishHorn0 = 69;
    const InstrumentTemplate* t = findTemplateByMidi(kEnglishHorn0);
    ASSERT_NE(t, nullptr);
    EXPECT_EQ(t->id, String(u"english-horn"))
        << "picked \"" << t->id.toStdString() << "\" instead of the orchestral template";
}

// Regression: an entry whose header declares the size of the whole entry, not of its content, put
// the MIDI program read well past the end of the entry, where it picked up an unrelated byte as a
// program number. The per-staff program table is at a fixed distance from the end of the entry.
TEST_F(Tst_Instruments, midi_read_back_from_entry_end_when_declared_size_overshoots)
{
    MasterScore* score = readEncoreScore("instruments_declared_size_overshoots_entry.enc");
    ASSERT_NE(score, nullptr) << "Failed to load instruments_declared_size_overshoots_entry.enc";
    ASSERT_EQ(score->parts().size(), 1u) << "expected 1 instrument";
    const Instrument* inst = score->parts().at(0)->instrument();
    ASSERT_FALSE(inst->channel().empty());
    EXPECT_EQ(inst->channel(0)->program(), 21) << "GM 22 (Accordion) sits 46 bytes before the entry end";
    delete score;
}

// A name that scores against a percussion template is not enough on its own: a pitched GM program
// outvotes it. "Slap Ucillee" on Acoustic Bass used to import as the percussion instrument "Slap",
// which then forced a percussion clef over the bass clef the file carried, while "Congas" with no
// program behind it must still be recognised by name alone.
TEST_F(Tst_Instruments, drumset_by_name_yields_to_a_pitched_program)
{
    MasterScore* score = readEncoreScore("instruments_drumset_name_vs_program.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(score->parts().size(), size_t(2));

    const Instrument* pitched = score->parts().at(0)->instrument();
    ASSERT_NE(pitched, nullptr);
    EXPECT_EQ(pitched->drumset(), nullptr)
        << "an instrument on a pitched GM program must not become percussion by name, got "
        << pitched->trackName().toStdString();

    const Instrument* percussion = score->parts().at(1)->instrument();
    ASSERT_NE(percussion, nullptr);
    EXPECT_NE(percussion->drumset(), nullptr)
        << "\"Congas\" with no program must still be recognised by name, got "
        << percussion->trackName().toStdString();
    delete score;
}

// Encore keeps a MIDI channel per staff, and channel 10 is the one General MIDI reserves for
// percussion: a staff sent there plays as drums whatever program it carries, which is how a file
// marks a percussion part that names no instrument at all. Both instruments here carry no program,
// and only the one on channel 10 becomes percussion, keeping the clef its staff entry gives it.
TEST_F(Tst_Instruments, percussion_channel_selects_a_drumset)
{
    MasterScore* score = readEncoreScore("instruments_v0xa6_percussion_channel.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(score->parts().size(), size_t(2));

    const Instrument* perc = score->parts().at(0)->instrument();
    ASSERT_NE(perc, nullptr);
    EXPECT_NE(perc->drumset(), nullptr)
        << "a staff on the percussion channel must become a drumset, got "
        << perc->trackName().toStdString();

    const Instrument* pitched = score->parts().at(1)->instrument();
    ASSERT_NE(pitched, nullptr);
    EXPECT_EQ(pitched->drumset(), nullptr)
        << "a staff on an ordinary channel must stay pitched, got "
        << pitched->trackName().toStdString();

    Staff* st = score->staff(0);
    ASSERT_NE(st, nullptr);
    EXPECT_EQ(st->clef(Fraction(0, 1)), ClefType::PERC)
        << "a staff carrying a drum map reads by instrument, not by pitch, so it takes the "
        "percussion clef even where the file writes an ordinary one";
    delete score;
}

// The same channel table in the Encore 4 entry layout, where it precedes the eight-slot program
// table. The first instrument plays on the percussion channel and names no program, the second is
// an ordinary flute; only the first becomes a drumset.
TEST_F(Tst_Instruments, percussion_channel_in_the_encore4_entry)
{
    MasterScore* score = readEncoreScore("instruments_v0xc4_percussion_channel.enc");
    ASSERT_NE(score, nullptr);
    ASSERT_GE(score->parts().size(), size_t(2));
    EXPECT_NE(score->parts().at(0)->instrument()->drumset(), nullptr)
        << "the percussion channel must select a drumset here too, got "
        << score->parts().at(0)->instrument()->trackName().toStdString();
    EXPECT_EQ(score->parts().at(1)->instrument()->drumset(), nullptr)
        << "an instrument on an ordinary channel must stay pitched, got "
        << score->parts().at(1)->instrument()->trackName().toStdString();
    delete score;
}
