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
#include "mnxexporter.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <cstdlib>
#include <utility>
#include <vector>

#include "engraving/dom/accidental.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/engravingitem.h"
#include "engraving/dom/beam.h"
#include "engraving/dom/breath.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/chordline.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/drumset.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/lyrics.h"
#include "engraving/dom/key.h"
#include "engraving/dom/note.h"
#include "engraving/dom/parenthesis.h"
#include "engraving/dom/part.h"
#include "engraving/dom/pitchspelling.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/tie.h"
#include "engraving/dom/tiejumppointlist.h"
#include "engraving/dom/tremolosinglechord.h"
#include "engraving/dom/tremolotwochord.h"
#include "engraving/dom/tuplet.h"
#include "engraving/dom/utils.h"
#include "engraving/editing/transpose.h"
#include "engraving/types/symnames.h"

#include "internal/shared/mnxtypesconv.h"
#include "log.h"

using namespace mu::engraving;

namespace mu::iex::mnxio {
//---------------------------------------------------------
//   exportAccidentalDetails
//   export accidental details into accidentalDisplay
//---------------------------------------------------------

static void exportAccidentalDetails(mnx::sequence::Note& mnxNote, const Note* note)
{
    if (Accidental* acc = note->accidental()) {
        // A reader would show the accidental of a note with an empty head, so one that is hidden with its note is forced.
        const bool hiddenWithNote = !note->visible() && !acc->visible();
        const bool force = acc->role() == AccidentalRole::USER || hiddenWithNote;
        const AccidentalBracket bracket = acc->bracket();
        if (force || bracket != AccidentalBracket::NONE) {
            auto accDisp = mnxNote.ensure_accidentalDisplay(acc->visible());
            accDisp.set_force(force);
            if (bracket != AccidentalBracket::NONE) {
                auto mnxAcciBracket = bracket == AccidentalBracket::PARENTHESIS
                                      ? mnx::BracketEnclosureSymbol::Parentheses
                                      : mnx::BracketEnclosureSymbol::Brackets;
                auto enclosure = accDisp.ensure_enclosure(mnxAcciBracket);
            }
        }
    }
}

//---------------------------------------------------------
//   exportEnclosure
//   export user-added parentheses around a note or rest
//---------------------------------------------------------

// MnxItem is an MNX note, kit note, rest, or full-measure rest, whose markings may carry an enclosure.
template<typename MnxItem>
static void exportEnclosure(MnxItem& mnxItem, const EngravingItem* item)
{
    // Layout adds generated parentheses of its own, so only the ones a user added are exported.
    // A note keeps its user parentheses in HAS_PARENTHESES.
    ParenthesesMode mode = ParenthesesMode::NONE;
    if (item->isNote()) {
        mode = item->getProperty(Pid::HAS_PARENTHESES).value<ParenthesesMode>();
    } else {
        if (item->leftParen() && !item->leftParen()->generated()) {
            mode |= ParenthesesMode::LEFT;
        }
        if (item->rightParen() && !item->rightParen()->generated()) {
            mode |= ParenthesesMode::RIGHT;
        }
    }

    switch (mode) {
    case ParenthesesMode::BOTH:
        mnxItem.ensure_markings().ensure_enclosure(mnx::BracketEnclosureSymbol::Parentheses);
        break;
    case ParenthesesMode::LEFT:
    case ParenthesesMode::RIGHT:
        LOGI() << "A " << item->typeName() << " with a parenthesis on one side only has no MNX representation.";
        break;
    case ParenthesesMode::NONE:
        break;
    }
}

//---------------------------------------------------------
//   exportNotehead
//   export a notehead that is hidden or differs from the one a reader would choose
//---------------------------------------------------------

// MnxItem is an MNX note or kit note.
// defaultGroup is the group a reader would use without a notehead: normal for a note, and the
// kit component's for a kit note.
template<typename MnxItem>
static void exportNotehead(MnxItem& mnxItem, const Note* note, NoteHeadGroup defaultGroup)
{
    const NoteHeadGroup group = note->headGroup();
    const NoteHeadType type = note->headType();
    if (!note->visible()) {
        // MNX cannot hide a note, but it can give it an empty head.
        const mnx::NoteheadShape hiddenShape = toMnxNotehead(group, SymId::noSym, false).first;
        mnxItem.ensure_notehead(hiddenShape).set_glyph(SymNames::nameForSymId(SymId::noteheadNull).ascii());
        return;
    }
    if (group == defaultGroup && type == NoteHeadType::HEAD_AUTO) {
        return;
    }

    // Name the glyph from the group itself rather than from the staff's notehead scheme, so
    // that the reader can recover the group. A custom group is the drumset's, so ask the note.
    const Chord* chord = note->chord();
    const NoteHeadType resolvedType = type != NoteHeadType::HEAD_AUTO ? type : chord->durationType().headType();
    const SymId sym = group == NoteHeadGroup::HEAD_CUSTOM ? note->noteHead() : Note::noteHead(chord->up(), group, resolvedType);
    // An explicit head type changes the glyph but not the shape, so only the glyph carries it.
    const auto [shape, glyph] = toMnxNotehead(group, sym, type != NoteHeadType::HEAD_AUTO);
    if (shape == mnx::NoteheadShape::Custom && !glyph) {
        LOGI() << "Notehead group " << int(group) << " has no MNX representation.";
        return;
    }
    auto mnxNotehead = mnxItem.ensure_notehead(shape);
    if (glyph) {
        mnxNotehead.set_glyph(glyph.value());
    }
}

//---------------------------------------------------------
//   exportNoteMarkings
//---------------------------------------------------------

static void exportNoteMarkings(mnx::sequence::Note& mnxNote, const Note* note)
{
    for (const EngravingItem* item : note->chord()->el()) {
        if (!item->isChordLine()) {
            continue;
        }
        const ChordLine* line = toChordLine(item);
        if (line->note() != note && (line->note() || note != note->chord()->upNote())) {
            continue;
        }
        switch (line->chordLineType()) {
        case ChordLineType::SCOOP:
            mnxNote.ensure_markings().ensure_slideIn(mnx::SlideIntoNoteType::Scoop);
            break;
        case ChordLineType::PLOP:
            mnxNote.ensure_markings().ensure_slideIn(mnx::SlideIntoNoteType::Plop);
            break;
        case ChordLineType::FALL:
            mnxNote.ensure_markings().ensure_slideOut(mnx::SlideOutOfNoteType::Falloff);
            break;
        case ChordLineType::DOIT:
            mnxNote.ensure_markings().ensure_slideOut(mnx::SlideOutOfNoteType::Doit);
            break;
        default:
            break;
        }
    }
}

//---------------------------------------------------------
//   calcWrittenDiatonicDelta
//   calculates if the written pitch matches the expected
//   pitch from transposition and returns the enharmonic
//   delta if not
//---------------------------------------------------------

static int calcWrittenDiatonicDelta(const Note* note)
{
    const Staff* staff = note->staff();
    Interval transpose = staff->transpose(note->tick());
    if (transpose.isZero()) {
        return 0;
    }
    transpose.flip();

    const int concertPitch = note->pitch();
    const int writtenPitch = note->pitch() + transpose.chromatic;
    const int concertTpc = note->tpc1();
    const int writtenTpc = note->tpc2();
    IF_ASSERT_FAILED(tpcIsValid(concertTpc) && tpcIsValid(writtenTpc)) {
        return 0;
    }

    int expectedWrittenTpc = Transpose::transposeTpc(concertTpc, transpose, true);
    IF_ASSERT_FAILED(tpc2pitch(expectedWrittenTpc) == tpc2pitch(writtenTpc)) {
        LOGW() << "Skipping written pitch override with mismatched chromatic pitch:"
               << " concert=" << tpcUserName(concertTpc, concertPitch, true).toStdString()
               << " transposed=" << tpcUserName(writtenTpc, writtenPitch, true).toStdString()
               << " expectedTransposed=" << tpcUserName(expectedWrittenTpc, writtenPitch, true).toStdString();
        return 0;
    }
    int delta = absStep(writtenTpc, writtenPitch) - absStep(expectedWrittenTpc, writtenPitch);

    static constexpr int maxDelta = STEP_DELTA_OCTAVE / 2;
    if (std::abs(delta) > maxDelta) {
        LOGW() << "Skipping written pitch override with large diatonic delta:"
               << " concert=" << tpcUserName(concertTpc, concertPitch, true).toStdString()
               << " transposed=" << tpcUserName(writtenTpc, writtenPitch, true).toStdString()
               << " delta=" << delta;
        return 0;
    }

    return delta;
}

//---------------------------------------------------------
//   createLyrics
//   export lyrics on a chord/rest into mnxEvent
//---------------------------------------------------------

void MnxExporter::createLyrics(mnx::sequence::Event& mnxEvent, const ChordRest* cr,
                               std::set<std::string>& lyricLineIds)
{
    IF_ASSERT_FAILED(cr) {
        return;
    }

    const auto lyrics = cr->lyrics();
    if (lyrics.empty()) {
        return;
    }

    auto mnxLyrics = mnxEvent.ensure_lyrics();
    auto mnxLines = mnxLyrics.ensure_lines();

    for (const auto& lyric : lyrics) {
        const std::string lineId = std::to_string(lyric->verse() + 1);
        lyricLineIds.insert(lineId);
        auto mnxLine = mnxLines.append(lineId, lyric->plainText().toStdString());
        mnxLine.set_type(toMnxLyricLineType(lyric->syllabic()));
        /// @todo export styled text when supported by MNX.
        if (lyric->ticks() > Fraction(0, 1)) {
            const Fraction lastTick = cr->tick() + lyric->ticks();
            const ChordRest* target = cr;
            for (const Segment* segment = cr->segment()->next1(SegmentType::ChordRest);
                 segment && segment->tick() <= lastTick; segment = segment->next1(SegmentType::ChordRest)) {
                const EngravingItem* item = segment->element(cr->track());
                if (item && item->isChordRest() && !(item->isRest() && toRest(item)->isGap())) {
                    target = toChordRest(item);
                }
            }
            mnxLine.ensure_extender().set_target(getOrAssignEID(const_cast<ChordRest*>(target)).toStdString());
        }
    }
}

//---------------------------------------------------------
//   createMarking
//   export a single marking from an Articulation instance
//---------------------------------------------------------

static std::optional<mnx::sequence::EventMarkingBase> createMarking(const Articulation* a,
                                                                    mnx::sequence::EventMarkings mnxMarkings)
{
    const SymId sym = a->symId();

    switch (sym) {
    case SymId::articAccentAbove:
    case SymId::articAccentBelow:
        return mnxMarkings.ensure_accent();
    case SymId::stringsDownBow:
    case SymId::stringsDownBowTurned:
        return mnxMarkings.ensure_bowDirection(mnx::MarkingUpDown::Down);
    case SymId::stringsUpBow:
    case SymId::stringsUpBowTurned:
        return mnxMarkings.ensure_bowDirection(mnx::MarkingUpDown::Up);
    case SymId::articSoftAccentAbove:
    case SymId::articSoftAccentBelow:
        return mnxMarkings.ensure_softAccent();
    case SymId::articStaccatoAbove:
    case SymId::articStaccatoBelow:
        return mnxMarkings.ensure_staccato();
    case SymId::articStaccatissimoAbove:
    case SymId::articStaccatissimoBelow:
        return mnxMarkings.ensure_staccatissimo();
    case SymId::articStaccatissimoStrokeAbove:
    case SymId::articStaccatissimoStrokeBelow:
        return mnxMarkings.ensure_spiccato();
    case SymId::articStressAbove:
    case SymId::articStressBelow:
        return mnxMarkings.ensure_stress();
    case SymId::articUnstressAbove:
    case SymId::articUnstressBelow:
        return mnxMarkings.ensure_unstress();
    case SymId::articMarcatoAbove:
    case SymId::articMarcatoBelow:
        return mnxMarkings.ensure_strongAccent();
    case SymId::articTenutoAbove:
    case SymId::articTenutoBelow:
        return mnxMarkings.ensure_tenuto();
    default:
        break;
    }

    return std::nullopt;
}

//---------------------------------------------------------
//   processAnnotations
//   template function to process annotations for both
//   events and full measure rests
//---------------------------------------------------------

template<typename EventType>
void static processAnnotations(EventType& mnxEvent, ChordRest* cr)
{
    // Grace notes are parented to their main chord, not directly to a segment.
    // Segment-anchored annotations such as fermatas belong to the main chord's
    // segment and must not be re-exported from each grace note event.
    if (cr->isGrace()) {
        return;
    }

    if (Segment* seg = cr->segment()) {
        for (EngravingItem* ann : seg->annotations()) {
            if (!ann || ann->track() != cr->track()) {
                continue;
            }
            if (ann->isFermata()) {
                const Fermata* fermata = toFermata(ann);
                IF_ASSERT_FAILED(fermata) {
                    continue;
                }
                mnxEvent.set_fermata(MnxExporter::mnxFermataFromFermata(fermata));
                /// @note MNX currently can only store one barline fermata per measure stack.
                /// To keep the loop clean for future expansion, this code deliberately
                /// exports the last one found. We can revisit this if/when MNX provides
                /// more clarity around barline fermatas.
            }
        }
    }
}

//---------------------------------------------------------
//   createMarkings
//   export articulations, breath marks, caesuras,
//   single-note tremolo
//---------------------------------------------------------

void MnxExporter::createMarkings(mnx::sequence::Event& mnxEvent, ChordRest* cr)
{
    IF_ASSERT_FAILED(cr) {
        return;
    }

    if (cr->isChord()) {
        const Chord* chord = toChord(cr);
        for (Articulation* a : chord->articulations()) {
            IF_ASSERT_FAILED(a) {
                continue;
            }
            auto mnxMarkings = mnxEvent.ensure_markings();
            if (auto marking = createMarking(a, mnxMarkings)) {
                marking->set_or_clear_placement(toMnxPlacement(a->anchor()));
            }
        }

        if (const TremoloSingleChord* trem = chord->tremoloSingleChord()) {
            const int marks = int(trem->tremoloType()) - int(TremoloType::R8) + 1;
            DO_ASSERT(marks > 0);
            if (marks > 0) {
                auto mnxMarkings = mnxEvent.ensure_markings();
                mnxMarkings.ensure_tremolo(marks);
            }
        }
    }

    if (Breath* breath = cr->hasBreathMark()) {
        auto mnxMarkings = mnxEvent.ensure_markings();
        if (breath->isCaesura()) {
            const MnxCaesura caesura = toMnxCaesura(breath->symId());
            const auto globalMeasure = m_mnxDocument.global().measures()[m_measToMnxMeas.at(cr->measure())];
            const auto globalCaesura = globalMeasure.caesura();
            if (!globalCaesura || breath->tick() != cr->measure()->endTick()
                || globalCaesura->shape() != caesura.shape || globalCaesura->marks() != caesura.marks) {
                auto mnxCaesura = mnxMarkings.ensure_caesura();
                mnxCaesura.set_or_clear_shape(caesura.shape);
                mnxCaesura.set_or_clear_marks(caesura.marks);
            }
        } else {
            auto mnxBreath = mnxMarkings.ensure_breath();
            mnxBreath.set_or_clear_placement(toMnxPlacement(breath->placement()));
            mnxBreath.set_or_clear_symbol(toMnxBreathMarkSym(breath->symId()));
        }
    }

    processAnnotations(mnxEvent, cr);
}

//---------------------------------------------------------
//   tupletContainsChordRest
//---------------------------------------------------------

static bool tupletContainsChordRest(const Tuplet* tuplet, const ChordRest* chordRest)
{
    IF_ASSERT_FAILED(tuplet && chordRest) {
        return false;
    }

    for (const DurationElement* element : tuplet->elements()) {
        if (!element) {
            continue;
        }
        if (element->isChordRest()) {
            if (toChordRest(element) == chordRest) {
                return true;
            }
            continue;
        }
        if (element->isTuplet()) {
            if (tupletContainsChordRest(toTuplet(element), chordRest)) {
                return true;
            }
        }
    }
    return false;
}

//---------------------------------------------------------
//   firstTupletChordRest
//---------------------------------------------------------

static ChordRest* firstTupletChordRest(const Tuplet* tuplet)
{
    IF_ASSERT_FAILED(tuplet) {
        return nullptr;
    }

    for (DurationElement* element : tuplet->elements()) {
        if (!element) {
            continue;
        }
        if (element->isChordRest()) {
            return toChordRest(element);
        }
        if (element->isTuplet()) {
            if (ChordRest* nested = firstTupletChordRest(toTuplet(element))) {
                return nested;
            }
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   createTies
//   emits MNX ties for the given note
//---------------------------------------------------------

void MnxExporter::createTies(mnx::sequence::NoteBase& mnxNote, Note* note)
{
    IF_ASSERT_FAILED(note) {
        return;
    }

    auto appendTie = [&](Note* targetNote, const Tie* dirTie, bool isCrossJump) {
        IF_ASSERT_FAILED(targetNote) {
            LOGW() << "Skipping tie with missing target note.";
            return;
        }
        if (mnxPartIdxForChordRest(targetNote->chord()) != mnxPartIdxForChordRest(note->chord())) {
            // MNX has no tie from one part to another, which is what one across an instrument change would be.
            LOGI() << "Skipping tie across an instrument change: its notes are in different MNX parts.";
            return;
        }

        auto mnxTie = mnxNote.ensure_ties().append();
        mnxTie.set_target(getOrAssignEID(targetNote).toStdString());
        if (isCrossJump) {
            mnxTie.set_targetType(mnx::TieTargetType::CrossJump);
        } else {
            const Fraction expectedTick = note->tick() + note->chord()->ticks();
            if (targetNote->tick() == expectedTick) {
                if (targetNote->track() == note->track()) {
                    mnxTie.set_targetType(mnx::TieTargetType::NextNote);
                } else {
                    mnxTie.set_targetType(mnx::TieTargetType::CrossVoice);
                }
            } else {
                mnxTie.set_targetType(mnx::TieTargetType::Arpeggio);
            }
        }

        if (dirTie && dirTie->slurDirection() != DirectionV::AUTO) {
            mnxTie.set_side(dirTie->up() ? mnx::SlurTieSide::Up : mnx::SlurTieSide::Down);
        }
    };

    Tie* tieFor = note->tieFor();
    if (tieFor && !tieFor->isPartialTie()) {
        if (tieFor->isLaissezVib()) {
            auto mnxTie = mnxNote.ensure_ties().append();
            mnxTie.set_lv(true);
            if (tieFor->slurDirection() != DirectionV::AUTO) {
                mnxTie.set_side(tieFor->up() ? mnx::SlurTieSide::Up : mnx::SlurTieSide::Down);
            }
            return;
        } else {
            appendTie(tieFor->endNote(), tieFor, false);
        }
    }

    const TieJumpPointList* jumpPoints = note->tieJumpPoints();
    if (!jumpPoints || jumpPoints->empty()) {
        return;
    }

    for (const TieJumpPoint* jumpPoint : *jumpPoints) {
        if (!jumpPoint || !jumpPoint->active() || jumpPoint->followingNote()) {
            continue;
        }

        appendTie(jumpPoint->note(), jumpPoint->endTie(), true);
    }
}

//---------------------------------------------------------
//   createNotes
//   emits MNX notes for the given chord
//   returns true when appended
//---------------------------------------------------------

bool MnxExporter::createNotes(mnx::sequence::Event& mnxEvent, ChordRest* chordRest)
{
    using MnxNote = mnx::sequence::Note;
    using MnxKitNote = mnx::sequence::KitNote;

    IF_ASSERT_FAILED(chordRest->isChord()) {
        return false;
    }

    // The MNX part being exported has a kit only if its instrument uses a drumset (see exportDrumsetKit).
    const Chord* chord = toChord(chordRest);
    const Instrument* instrument = m_currentSplitPart ? m_currentSplitPart->instrument : chord->part()->instrument(chord->tick());
    const Drumset* drumset = instrument && instrument->useDrumset() ? instrument->drumset() : nullptr;

    auto appendKitNote = [&](mnx::Array<MnxKitNote>& mnxKitNotes, Note* note) -> bool {
        const int pitch = note->pitch();
        if (!pitchIsValid(pitch)) {
            LOGW() << "Skipping kit note with invalid MIDI pitch: " << pitch;
            return false;
        }
        const std::string kitId = "drum-midi-" + std::to_string(pitch);
        auto mnxKitNote = mnxKitNotes.append(kitId);
        m_mnxDocument.assignId(mnxKitNote, getOrAssignEID(note).toStdString());
        exportNotehead(mnxKitNote, note, drumset->noteHead(pitch));
        createTies(mnxKitNote, note);
        exportEnclosure(mnxKitNote, note);
        return true;
    };

    // A note held in this MNX part past the change to another instrument, as in a tuplet that crosses it
    // or a tie chain, takes its clef from where its unit or tie chain starts, before the change.
    const Fraction clefTick = mnxPartTick(chord);
    auto appendNote = [&](mnx::Array<MnxNote>& mnxNotes, Note* note) -> bool {
        const auto pitch = toMnxPitch(note, clefTick);
        if (!pitch) {
            LOGW() << "Skipping note with unsupported pitch.";
            return false;
        }
        auto mnxNote = mnxNotes.append(*pitch);
        m_mnxDocument.assignId(mnxNote, getOrAssignEID(note).toStdString());
        exportNotehead(mnxNote, note, NoteHeadGroup::HEAD_NORMAL);
        createTies(mnxNote, note);
        exportAccidentalDetails(mnxNote, note);
        exportNoteMarkings(mnxNote, note);
        exportEnclosure(mnxNote, note);
        const int delta = calcWrittenDiatonicDelta(note);
        if (delta != 0) {
            mnxNote.ensure_written().set_diatonicDelta(delta);
        }
        return true;
    };

    const std::vector<Note*>& chordNotes = chord->notes();
    IF_ASSERT_FAILED(!chordNotes.empty()) {
        LOGW() << "Skipping chord event with no notes.";
        return false;
    }

    if (drumset) {
        // Only the drumset's pitches have kit components. MNX lets a kit part also hold pitched
        // notes, and that is how the importer brings in any other note, so export it that way.
        std::vector<Note*> kitNotes;
        std::vector<Note*> pitchedNotes;
        for (Note* note : chordNotes) {
            const bool isKitNote = pitchIsValid(note->pitch()) && drumset->isValid(note->pitch());
            (isKitNote ? kitNotes : pitchedNotes).push_back(note);
        }
        bool hasNote = false;
        if (!kitNotes.empty()) {
            auto mnxKitNotes = mnxEvent.ensure_kitNotes();
            for (Note* note : kitNotes) {
                hasNote = appendKitNote(mnxKitNotes, note) || hasNote;
            }
        }
        if (!pitchedNotes.empty()) {
            auto mnxNotes = mnxEvent.ensure_notes();
            for (Note* note : pitchedNotes) {
                hasNote = appendNote(mnxNotes, note) || hasNote;
            }
        }
        if (!hasNote) {
            LOGW() << "Skipping chord event with no valid kit notes.";
            return false;
        }
        return true;
    }

    auto mnxNotes = mnxEvent.ensure_notes();
    bool hasNote = false;
    for (Note* note : chordNotes) {
        hasNote = appendNote(mnxNotes, note) || hasNote;
    }
    if (!hasNote) {
        LOGW() << "Skipping chord event with no convertible notes.";
        return false;
    }

    return true;
}

//---------------------------------------------------------
//   createRest
//   emits a MNX rest for the given chord/rest
//   returns true when appended
//---------------------------------------------------------

bool MnxExporter::createRest(mnx::sequence::Event& mnxEvent, ChordRest* chordRest)
{
    IF_ASSERT_FAILED(chordRest->isRest()) {
        return false;
    }
    auto mnxRest = mnxEvent.ensure_rest();
    exportEnclosure(mnxRest, chordRest);

    if (m_exportRestPositions) {
        if (Rest* rest = toRest(chordRest)) {
            const Staff* staff = rest->staff();
            if (staff && rest->ldata() && rest->ldata()->isSetPos()) {
                const double lineDist = staff->lineDistance(rest->tick());
                const double staffStep = lineDist * rest->spatium() * 0.5; // half-space
                if (staffStep > 0.0) {
                    const int middleLine = staff->middleLine(rest->tick());
                    const double y = rest->pos().y();
                    const int lineIndex = static_cast<int>(std::lround(y / staffStep));
                    mnxRest.set_staffPosition(middleLine - lineIndex);
                } else {
                    LOGW() << "Skipping MNX rest staffPosition export; invalid staff step.";
                }
            } else {
                LOGW() << "Skipping MNX rest staffPosition export; missing layout position or staff.";
            }
        }
    }

    return true;
}

//---------------------------------------------------------
//   createBeam
//   emits MNX beams for a single primary beam group
//---------------------------------------------------------

void MnxExporter::createBeam(ExportContext& ctx, ChordRest* chordRest)
{
    IF_ASSERT_FAILED(chordRest) {
        return;
    }

    Beam* beam = chordRest->beam();
    if (!beam) {
        return;
    }
    // A beam is written as one MNX beam for each run of consecutive events in it that the MNX part
    // holds, if the run has at least two events. Events of another instrument's part break a run. So do
    // the chords of a two-chord tremolo: MuseScore keeps them in a beam, but MNX writes them as a
    // multi-note tremolo, which is never beamed. So does a hidden or gap rest, which is written as a
    // space, not an event. This call writes the run that starts with chordRest.
    std::vector<ChordRest*> elements;
    bool runStarted = false;
    bool previousKept = false;
    for (ChordRest* element : beam->elements()) {
        const bool isSpace = element && element->isRest() && (!element->visible() || toRest(element)->isGap());
        const bool kept = element && isCurrentChordRest(element) && !isSpace
                          && !(element->isChord() && toChord(element)->tremoloTwoChord());
        if (!runStarted) {
            runStarted = element == chordRest && kept && !previousKept;
        }
        if (runStarted) {
            if (!kept) {
                break;
            }
            elements.push_back(element);
        }
        previousKept = kept;
    }
    if (elements.size() < 2) {
        if (!elements.empty() && elements.size() < beam->elements().size()) {
            LOGI() << "Skipping the part of a beam left with one event by an instrument change, tremolo or space.";
        }
        return;
    }
    IF_ASSERT_FAILED(elements.front()->measure() == ctx.measure) {
        return;
    }
    /// @todo Handle beams that cross system breaks, rather than just mirroring layout segments.
    /// This work is deferred on the chance that it may become much simpler if
    /// MuseScore also implements beams across system breaks.

    auto mnxBeams = ctx.mnxMeasure.ensure_beams();

    enum class BeamAction {
        Begin,
        Continue,
        End,
        ForwardHook,
        BackwardHook
    };

    auto appendBeamLevel = [&](auto&& self,
                               mnx::Array<mnx::part::Beam>& mnxBeamArray,
                               const std::vector<ChordRest*>& beamElements,
                               size_t startIdx, size_t endIdx, int level) -> void {
        auto beamActionForLevel = [&](size_t idx) -> std::optional<BeamAction> {
            int prevBeams = -1;
            int currentBeams = beamElements[idx]->beams();
            int nextBeams = -1;

            BeamMode currentBeamMode = beamElements[idx]->beamMode();
            BeamMode nextBeamMode = BeamMode::AUTO;

            if (idx > startIdx) {
                prevBeams = beamElements[idx - 1]->beams();
            }
            if (idx + 1 <= endIdx) {
                nextBeams = beamElements[idx + 1]->beams();
                nextBeamMode = beamElements[idx + 1]->beamMode();
            }

            auto participates = [&](int beams) {
                return beams >= level;
            };

            const bool curPart  = participates(currentBeams);
            const bool prevPart = participates(prevBeams);
            const bool nextPart = participates(nextBeams);

            // Non-participants can never begin/continue/end/hook at this level.
            if (!curPart) {
                return std::nullopt;
            }

            // Forced begins from BeamMode (but still only on participants)
            const bool forcedBegin
                =(currentBeamMode == BeamMode::BEGIN16 && level > 1)
                  || (currentBeamMode == BeamMode::BEGIN32 && level > 2);

            const bool forcedEnd
                =(nextBeamMode == BeamMode::BEGIN16 && level > 1)
                  || (nextBeamMode == BeamMode::BEGIN32 && level > 2);

            // Isolated at this level => hook
            if (!prevPart && !nextPart) {
                // Direction heuristic: point toward musical flow
                if (idx == endIdx) {
                    return BeamAction::BackwardHook;
                }
                return BeamAction::ForwardHook;
            }

            if (!prevPart || forcedBegin) {
                return BeamAction::Begin;
            }

            if (!nextPart || forcedEnd) {
                return BeamAction::End;
            }

            // Fully surrounded at this level
            return BeamAction::Continue;
        };

        struct BeamRange {
            mnx::part::Beam beam;
            size_t startIdx = 0;
            size_t endIdx = 0;
        };

        std::optional<size_t> currentStart;
        std::optional<mnx::part::Beam> currentBeam;
        std::vector<BeamRange> ranges;

        for (size_t idx = startIdx; idx <= endIdx; ++idx) {
            const auto action = beamActionForLevel(idx);
            if (!action) {
                continue;
            }
            const std::string eventId = getOrAssignEID(beamElements[idx]).toStdString();

            if (action == BeamAction::Begin) {
                currentBeam = mnxBeamArray.append();
                currentStart = idx;
                currentBeam->events().push_back(eventId);
            } else if (action == BeamAction::Continue) {
                IF_ASSERT_FAILED(currentBeam) {
                    continue;
                }
                currentBeam->events().push_back(eventId);
            } else if (action == BeamAction::End) {
                IF_ASSERT_FAILED(currentBeam && currentStart) {
                    continue;
                }
                currentBeam->events().push_back(eventId);
                ranges.push_back(BeamRange { currentBeam.value(), currentStart.value(), idx });
                currentBeam.reset();
                currentStart.reset();
            } else if (action == BeamAction::ForwardHook || action == BeamAction::BackwardHook) {
                auto hookBeam = mnxBeamArray.append();
                hookBeam.events().push_back(eventId);
                /// @note For now, we do not set leave hook direction auto, because the user cannot override it.
                /// If we ever need to we can base it on BeamAction::ForwardHook & BeamAction::BackwardHook.
            }
        }

        for (auto& range : ranges) {
            bool hasNested = false;
            for (size_t idx = range.startIdx; idx <= range.endIdx; ++idx) {
                if (beamElements[idx]->beams() >= level + 1) {
                    hasNested = true;
                    break;
                }
            }
            if (!hasNested) {
                continue;
            }
            auto nested = range.beam.ensure_beams();
            self(self, nested, beamElements, range.startIdx, range.endIdx, level + 1);
        }
    };

    appendBeamLevel(appendBeamLevel, mnxBeams, elements, 0, elements.size() - 1, 1);
}

//---------------------------------------------------------
//   appendEvent
//   emits a single MNX event (duration + rest/notes)
//   returns true when appended
//---------------------------------------------------------

bool MnxExporter::appendEvent(mnx::sequence::SequenceContent content, ExportContext& ctx, ChordRest* chordRest)
{
    const TDuration duration = chordRest->durationType();
    IF_ASSERT_FAILED(duration.type() != DurationType::V_MEASURE) {
        LOGW() << "appendEvent received V_MEASURE duration; full-measure rests must be exported via sequence.fullMeasure.";
        return false;
    }
    const bool isRest = chordRest->isRest();

    if (isRest && (!chordRest->visible() || toRest(chordRest)->isGap())) {
        /// @todo Revisit doing this for `!visible()` if MNX adds support for explicit rest visibility.
        const Fraction gapTicks = chordRest->ticks();
        const mnx::FractionValue gapDuration(
            static_cast<mnx::FractionValue::NumType>(gapTicks.numerator()),
            static_cast<mnx::FractionValue::NumType>(gapTicks.denominator()));
        content.appendSpace(gapDuration);
        return true;
    }

    const auto noteValue = toMnxNoteValue(duration);
    if (!noteValue) {
        LOGW() << "Skipping ChordRest with unsupported MNX duration type: "
               << static_cast<int>(duration.type());
        return false;
    }
    auto mnxEvent = content.appendEvent(noteValue->base, noteValue->dots);

    createLyrics(mnxEvent, chordRest, m_lyricLineIds);
    createMarkings(mnxEvent, chordRest);
    if (chordRest->staffMove() != 0) {
        const int crossStaff = ctx.mnxPartStaff + chordRest->staffMove();
        if (crossStaff >= 1 && crossStaff <= static_cast<int>(ctx.part->nstaves())) {
            mnxEvent.set_staff(crossStaff);
        } else {
            LOGW() << "Skipping cross staff to staff not contained within part.";
        }
    }
    if (chordRest->isChord()) {
        // Only stems the score forces are written. The stems MuseScore gives a voice on a staff
        // with several voices are carried by the sequence's direction hint (see createSequences).
        DirectionV stemDir = chordRest->beam() ? chordRest->beam()->direction() : DirectionV::AUTO;
        if (stemDir == DirectionV::AUTO) {
            stemDir = toChord(chordRest)->stemDirection();
        }
        if (stemDir != DirectionV::AUTO) {
            using MnxDir = mnx::StemDirection;
            mnxEvent.set_stemDirection(stemDir == DirectionV::UP ? MnxDir::Up : MnxDir::Down);
        }
    }
    /// @note slurs are created in exportSpanners

    const bool success = isRest ? createRest(mnxEvent, chordRest)
                         : createNotes(mnxEvent, chordRest);

    if (success) {
        // Assign the id only once the event is kept: assignId maps the event's location, and
        // erasing it afterwards would leave the mapping pointing at whatever comes next.
        m_mnxDocument.assignId(mnxEvent, getOrAssignEID(chordRest).toStdString());
        m_crToMnxEvent.emplace(chordRest, mnxEvent.pointer());
        if (m_exportBeams) {
            createBeam(ctx, chordRest);
        }
    } else {
        content.erase(content.size() - 1);
    }

    return success;
}

//---------------------------------------------------------
//   appendGrace
//   emit a grace container and recurse into its content
//---------------------------------------------------------

void MnxExporter::appendGrace(mnx::sequence::SequenceContent content, ExportContext& ctx,
                              GraceNotesGroup& graceNotes)
{
    if (graceNotes.empty()) {
        return;
    }

    // Emit separate Grace containers whenever slash visibility changes so runs with
    // identical stem-slash settings stay together.
    for (size_t start = 0; start < graceNotes.size();) {
        const bool slash = graceNotes[start]->showStemSlash();
        size_t end = start + 1;
        while (end < graceNotes.size()
               && graceNotes[end]->showStemSlash() == slash) {
            ++end;
        }

        auto mnxGrace = content.appendGrace();
        mnxGrace.set_slash(slash);
        /// @todo Grace note playback type has no obvious mapping from MuseScore. Revisit as appropriate.

        std::vector<ChordRest*> graceChordRests;
        graceChordRests.reserve(end - start);
        for (size_t i = start; i < end; ++i) {
            graceChordRests.push_back(graceNotes[i]);
        }

        appendContent(mnxGrace.content(), ctx, graceChordRests, ContentContext::Grace);
        start = end;
    }
}

//---------------------------------------------------------
//   findTopTuplet
//   find highest tuplet not already on the stack
//---------------------------------------------------------

const Tuplet* MnxExporter::findTopTuplet(ChordRest* chordRest, const ExportContext& ctx) const
{
    const Tuplet* tuplet = chordRest ? chordRest->tuplet() : nullptr;
    const Tuplet* topMost = nullptr;
    for (const Tuplet* cursor = tuplet; cursor; cursor = cursor->tuplet()) {
        const bool activeTuplet = std::find(ctx.tupletStack.begin(),
                                            ctx.tupletStack.end(), cursor)
                                  != ctx.tupletStack.end();
        if (!activeTuplet) {
            topMost = cursor;
        }
    }
    return topMost;
}

//---------------------------------------------------------
//   appendTuplet
//   start a tuplet container and recurse into its content
//   returns last processed index
//---------------------------------------------------------

size_t MnxExporter::appendTuplet(mnx::sequence::SequenceContent content, ExportContext& ctx,
                                 const std::vector<ChordRest*>& chordRests, size_t idx,
                                 ChordRest* chordRest, const Tuplet* tuplet)
{
    IF_ASSERT_FAILED(tuplet) {
        return idx;
    }

    std::vector<ChordRest*> tupletChordRests;
    size_t lastTupletIdx = idx;
    for (size_t scan = idx; scan < chordRests.size(); ++scan) {
        ChordRest* scanCR = chordRests[scan];
        if (tupletContainsChordRest(tuplet, scanCR)) {
            tupletChordRests.push_back(scanCR);
            lastTupletIdx = scan;
        } else if (!tupletChordRests.empty()) {
            break;
        }
    }

    const auto baseNoteValue = toMnxNoteValue(tuplet->baseLen());
    const Fraction ratio = tuplet->ratio();
    const bool ratioValid = ratio.numerator() > 0 && ratio.denominator() > 0;
    if (tupletChordRests.empty() || !baseNoteValue || !ratioValid) {
        if (!tupletChordRests.empty()) {
            LOGW() << "Skipping tuplet with unsupported MNX base note value or ratio.";
        }
        return idx;
    }

    if (chordRest->isChord()) {
        const Chord* chord = toChord(chordRest);
        if (ctx.graceBeforeEmitted.insert(chordRest).second) {
            appendGrace(content, ctx, chord->graceNotesBefore());
        }
    }

    auto inner = mnx::NoteValueQuantity::make(static_cast<unsigned>(ratio.numerator()),
                                              *baseNoteValue);
    auto outer = mnx::NoteValueQuantity::make(static_cast<unsigned>(ratio.denominator()),
                                              *baseNoteValue);
    auto mnxTuplet = content.appendTuplet(inner, outer);
    mnxTuplet.set_or_clear_showNumber(toMnxTupletNumberType(tuplet->numberType()));
    mnxTuplet.set_or_clear_bracket(toMnxTupletBracketType(tuplet->bracketType()));
    mnxTuplet.set_or_clear_placement(toMnxPlacement(tuplet->direction()));
    /// @todo add `showValue` if MuseScore supports showing note values on tuplet relation text.

    ctx.tupletStack.push_back(tuplet);
    appendContent(mnxTuplet.content(), ctx, tupletChordRests, ContentContext::Tuplet);
    ctx.tupletStack.pop_back();
    const ChordRest* lastTupletCR = tupletChordRests.back();
    if (lastTupletCR && lastTupletCR->isChord()) {
        if (ctx.graceAfterEmitted.insert(lastTupletCR).second) {
            appendGrace(content, ctx, toChord(lastTupletCR)->graceNotesAfter());
        }
    }
    return lastTupletIdx; // shift index to last idx in tuplet
}

//---------------------------------------------------------
//   appendTremolo
//   start a tremolo container and recurse into its content
//   returns last processed index
//---------------------------------------------------------

size_t MnxExporter::appendTremolo(mnx::sequence::SequenceContent content, ExportContext& ctx,
                                  const std::vector<ChordRest*>& chordRests, size_t idx,
                                  ChordRest* chordRest)
{
    Chord* chord = chordRest->isChord() ? toChord(chordRest) : nullptr;
    const TremoloTwoChord* tremolo = chord ? chord->tremoloTwoChord() : nullptr;
    IF_ASSERT_FAILED(chord && tremolo) {
        LOGW() << "Skipping ChordRest that is not part of a tremolo.";
        return idx;
    }

    IF_ASSERT_FAILED(tremolo->chord1() == chordRest) {
        LOGW() << "Skipping tremolo with unexpected first chord.";
        return idx;
    }

    Chord* chord2 = tremolo->chord2();
    IF_ASSERT_FAILED(chord2) {
        LOGW() << "Skipping tremolo with missing second chord.";
        return idx;
    }

    if (!chord->graceNotesAfter().empty() || !chord2->graceNotesBefore().empty()) {
        LOGW() << "Skipping tremolo with grace notes inside tremolo content.";
        return idx;
    }

    if (idx + 1 >= chordRests.size() || chordRests[idx + 1] != chord2) {
        LOGW() << "Skipping tremolo with non-adjacent chord events.";
        return idx;
    }

    const TremoloType tremoloType = tremolo->tremoloType();
    const int marks = static_cast<int>(tremoloType) - static_cast<int>(TremoloType::C8) + 1;
    if (marks <= 0) {
        LOGW() << "Skipping tremolo with unsupported tremolo type.";
        return idx;
    }

    TDuration tremoloDuration = tremolo->durationType();
    if (tremoloDuration.isValid()) {
        tremoloDuration = tremoloDuration.shiftRetainDots(1); // +1 divides the duration by 2.
    }
    if (!tremoloDuration.isValid()) {
        LOGW() << "Skipping 2-note tremolo with invalide duration typew.";
        return idx;
    }
    const auto tremoloNoteValue = toMnxNoteValue(tremoloDuration);
    if (!tremoloNoteValue) {
        LOGW() << "Skipping tremolo with unsupported MNX duration type.";
        return idx;
    }

    auto outer = mnx::NoteValueQuantity::make(2, *tremoloNoteValue);
    auto mnxTremolo = content.appendMultiNoteTremolo(marks, outer);
    /// @todo Perhaps export tremolo individual duration if MNX provides clarity about it.

    std::vector<ChordRest*> tremoloChordRests { chordRest, chord2 };
    if (ctx.graceBeforeEmitted.insert(chordRest).second) {
        appendGrace(content, ctx, chord->graceNotesBefore());
    }
    appendContent(mnxTremolo.content(), ctx, tremoloChordRests, ContentContext::Tremolo);
    if (ctx.graceAfterEmitted.insert(chord2).second) {
        appendGrace(content, ctx, chord2->graceNotesAfter());
    }
    return idx + 1; // shift index to last idx in tremolo
}

//---------------------------------------------------------
//   appendContent
//   walk chord/rest events into MNX content
//---------------------------------------------------------

void MnxExporter::appendContent(mnx::sequence::SequenceContent content, ExportContext& ctx,
                                const std::vector<ChordRest*>& chordRests,
                                ContentContext context)
{
    for (size_t idx = 0; idx < chordRests.size(); ++idx) {
        ChordRest* chordRest = chordRests[idx];
        IF_ASSERT_FAILED(chordRest) {
            LOGW() << "Skipping null ChordRest while exporting MNX content.";
            continue;
        }

        const bool inGrace = context == ContentContext::Grace;
        const bool isGrace = chordRest->isGrace();
        IF_ASSERT_FAILED((isGrace && inGrace) || (!isGrace && !inGrace)) {
            LOGW() << "Skipping grace note content with unexpected grace context.";
            continue;
        }

        const bool inTremolo = context == ContentContext::Tremolo;

        if (!inGrace) {
            if (chordRest->tuplet()) {
                const Tuplet* topMost = findTopTuplet(chordRest, ctx);
                if (topMost && firstTupletChordRest(topMost) == chordRest) {
                    const size_t lastIdx = appendTuplet(content, ctx, chordRests, idx,
                                                        chordRest, topMost);
                    if (lastIdx >= idx) {
                        idx = lastIdx;
                        continue;
                    }
                    IF_ASSERT_FAILED(lastIdx < idx) {
                        LOGW() << "Invalid index returned by appendTuplet.";
                    }
                }
            }
            if (chordRest->isChord() && toChord(chordRest)->tremoloTwoChord()) {
                if (!inTremolo) {
                    const Chord* chord = toChord(chordRest);
                    const TremoloTwoChord* tremolo = chord->tremoloTwoChord();
                    if (tremolo && tremolo->chord1() == chordRest) {
                        const size_t lastIdx = appendTremolo(content, ctx, chordRests, idx, chordRest);
                        if (lastIdx >= idx) {
                            idx = lastIdx;
                            continue;
                        }
                        IF_ASSERT_FAILED(lastIdx < idx) {
                            LOGW() << "Invalid index returned by appendTremolo.";
                        }
                    }
                }
            }
        }

        // Tremolos manage their own grace content. Grace notes cannot have grace notes.
        // Tuplet boundaries are handled via graceBeforeEmitted/graceAfterEmitted in appendTuplet.
        if (!inTremolo && !inGrace && chordRest->isChord()) {
            if (ctx.graceBeforeEmitted.insert(chordRest).second) {
                appendGrace(content, ctx, toChord(chordRest)->graceNotesBefore());
            }
        }

        const bool eventAppended = appendEvent(content, ctx, chordRest);

        if (eventAppended && !inTremolo && !inGrace && chordRest->isChord()) {
            if (ctx.graceAfterEmitted.insert(chordRest).second) {
                appendGrace(content, ctx, toChord(chordRest)->graceNotesAfter());
            }
        }
    }
}

//---------------------------------------------------------
//   sequenceUnits
//   the units of a voice in a measure
//---------------------------------------------------------

// A unit is what cannot be split between two MNX parts: a top-level tuplet, a two-chord tremolo,
// or a single ChordRest with its grace notes. It belongs to the part in effect where it starts
// (see MnxExporter::ownerTick), and it spans [from, to) in score ticks.
std::vector<MnxExporter::SequenceUnit> MnxExporter::sequenceUnits(const std::vector<ChordRest*>& chordRests)
{
    std::vector<SequenceUnit> result;
    for (size_t idx = 0; idx < chordRests.size();) {
        ChordRest* chordRest = chordRests[idx];
        SequenceUnit unit;
        unit.chordRests.push_back(chordRest);
        unit.range = { chordRest->tick(), chordRest->endTick() };
        size_t next = idx + 1;

        if (const Tuplet* tuplet = chordRest->tuplet()) {
            while (tuplet->tuplet()) {
                tuplet = tuplet->tuplet();
            }
            while (next < chordRests.size() && tupletContainsChordRest(tuplet, chordRests[next])) {
                unit.chordRests.push_back(chordRests[next++]);
            }
            unit.range = { tuplet->tick(), tuplet->endTick() };
        } else if (chordRest->isChord()) {
            const TremoloTwoChord* tremolo = toChord(chordRest)->tremoloTwoChord();
            if (tremolo && tremolo->chord1() == chordRest && next < chordRests.size() && chordRests[next] == tremolo->chord2()) {
                unit.chordRests.push_back(chordRests[next++]);
                unit.range.to = tremolo->chord2()->endTick();
            }
        }

        result.push_back(std::move(unit));
        idx = next;
    }
    return result;
}

//---------------------------------------------------------
//   ownedSequenceUnits
//   the units of a voice that the MNX part being exported holds
//---------------------------------------------------------

std::vector<MnxExporter::SequenceUnit> MnxExporter::ownedSequenceUnits(const std::vector<ChordRest*>& chordRests) const
{
    std::vector<SequenceUnit> result = sequenceUnits(chordRests);
    result.erase(std::remove_if(result.begin(), result.end(), [this](const SequenceUnit& unit) {
        return !isCurrentAt(mnxPartTick(unit.chordRests.front()));
    }), result.end());
    return result;
}

//---------------------------------------------------------
//   appendSplitMeasureContent
//   write a voice of a measure that an instrument change splits
//---------------------------------------------------------

// Each MNX part accounts for the whole measure: where another instrument's part holds the music,
// at the start, in the middle or at the end, it writes a space. The spaces are measured in score
// ticks, so a tuplet or a note held across the change cannot make them drift.
void MnxExporter::appendSplitMeasureContent(mnx::sequence::SequenceContent content, ExportContext& ctx,
                                            const std::vector<SequenceUnit>& units)
{
    auto appendSpace = [&](const Fraction& duration) {
        if (duration > Fraction(0, 1)) {
            content.appendSpace(toMnxFractionValue(duration).reduced());
        }
    };

    Fraction pos = ctx.measure->tick();
    for (const SequenceUnit& unit : units) {
        appendSpace(unit.range.from - pos);
        appendContent(content, ctx, unit.chordRests, ContentContext::Sequence);
        pos = std::max(pos, unit.range.to);
    }
    appendSpace(ctx.measure->endTick() - pos);
}

//---------------------------------------------------------
//   createSequences
//---------------------------------------------------------

void MnxExporter::createSequences(const Part* part, const Measure* measure, mnx::part::Measure& mnxMeasure)
{
    const size_t staves = part->nstaves();
    const track_idx_t partStartTrack = part->trackRange().startTrack;
    auto mnxSequences = mnxMeasure.sequences();

    // When an instrument change splits the measure, this MNX part holds only some of its music.
    const std::vector<MnxTickRange> active = currentRangesIn(measure);
    const bool wholeMeasure = active.size() == 1 && active.front().from <= measure->tick()
                              && active.front().to >= measure->endTick();

    for (size_t staffIdx = 0; staffIdx < staves; ++staffIdx) {
        // (sequence index, voice) for each sequence written for this staff
        std::vector<std::pair<size_t, voice_idx_t> > staffSequences;
        for (voice_idx_t voice = 0; voice < VOICES; ++voice) {
            const track_idx_t curTrackIdx = partStartTrack + VOICES * staffIdx + voice;
            std::vector<ChordRest*> chordRests;

            for (Segment* segment = measure->first(SegmentType::ChordRest);
                 segment;
                 segment = segment->next(SegmentType::ChordRest)) {
                EngravingItem* item = segment->element(curTrackIdx);
                if (!item) {
                    continue;
                }
                chordRests.push_back(toChordRest(item));
            }

            if (chordRests.empty()) {
                continue;
            }

            // A chord tied from the previous instrument's part may still belong to it (see mnxPartTick).
            const bool holdsAll = wholeMeasure && std::all_of(chordRests.begin(), chordRests.end(), [&](const ChordRest* cr) {
                return isCurrentChordRest(cr);
            });
            std::vector<SequenceUnit> ownedUnits;
            if (!holdsAll) {
                ownedUnits = ownedSequenceUnits(chordRests);
                if (ownedUnits.empty()) {
                    continue; // another instrument's MNX part holds all of this voice
                }
                // A measure rest stays whole in the part where the measure starts.
                if (chordRests.size() == 1 && chordRests.front()->isRest()
                    && toRest(chordRests.front())->durationType().isMeasure()) {
                    LOGI() << "Instrument change inside a measure rest; the rest goes to the instrument where the measure starts.";
                }
            }

            auto mnxSequence = mnxSequences.append();
            if (staves > 1) {
                mnxSequence.set_staff(static_cast<int>(staffIdx + 1));
            }
            mnxSequence.set_voice(makeMnxVoiceIdFromTrack(mnxSequence.staff(), curTrackIdx));

            if (chordRests.size() == 1) {
                ChordRest* onlyCr = chordRests.front();
                if (onlyCr->isRest()) {
                    Rest* rest = toRest(onlyCr);
                    if (rest->durationType().isMeasure()) {
                        if (rest->visible() && !rest->isGap()) {
                            auto fullMeasure = mnxSequence.ensure_fullMeasure();
                            if (m_exportRestPositions && rest->staff() && rest->ldata() && rest->ldata()->isSetPos()) {
                                const double lineDist = rest->staff()->lineDistance(rest->tick());
                                const double staffStep = lineDist * rest->spatium() * 0.5; // half-space
                                if (staffStep > 0.0) {
                                    const int middleLine = rest->staff()->middleLine(rest->tick());
                                    const double y = rest->pos().y();
                                    const int lineIndex = static_cast<int>(std::lround(y / staffStep));
                                    fullMeasure.set_staffPosition(middleLine - lineIndex);
                                } else {
                                    LOGW() << "Skipping MNX fullMeasure staffPosition export; invalid staff step.";
                                }
                            }
                            exportEnclosure(fullMeasure, rest);
                            processAnnotations(fullMeasure, rest);
                            staffSequences.emplace_back(mnxSequences.size() - 1, voice);
                        } else {
                            /// @todo If MNX adds explicit rest visibility, export hidden (non-gap) full-measure rests; keep omitting gap rests.
                            // Hidden/gap measure rests should not generate a sequence.
                            mnxSequences.erase(mnxSequences.size() - 1);
                        }
                        continue;
                    }
                }
            }

            ExportContext ctx(part, measure, mnxMeasure, static_cast<staff_idx_t>(staffIdx), voice, mnxSequence.staff());
            if (holdsAll) {
                appendContent(mnxSequence.content(), ctx, chordRests, ContentContext::Sequence);
            } else {
                appendSplitMeasureContent(mnxSequence.content(), ctx, ownedUnits);
            }
            staffSequences.emplace_back(mnxSequences.size() - 1, voice);
        }

        // MuseScore points stems up in voices 1 and 3 and down in voices 2 and 4 when a staff has
        // more than one voice. MNX carries that as each sequence's direction hint, so stems are
        // written only where the score forces them. A lone sequence in voice 2 or 4 is still a
        // lower voice: its upper voice holds only hidden rests, which are not exported.
        const bool isMultiVoice = staffSequences.size() > 1;
        for (const auto& [sequenceIdx, voice] : staffSequences) {
            const bool isLowerVoice = (voice % 2) != 0;
            if (isMultiVoice || isLowerVoice) {
                mnxSequences[sequenceIdx].set_or_clear_directionHint(isLowerVoice ? mnx::DirectionHint::Lower
                                                                     : mnx::DirectionHint::Upper);
            }
        }
    }
}
} // namespace mu::iex::mnxio
