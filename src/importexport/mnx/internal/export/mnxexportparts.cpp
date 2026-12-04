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
#include "internal/shared/mnxformattedtext.h"
#include "internal/shared/mnxstaffconfig.h"
#include "internal/shared/mnxtypesconv.h"
#include "log.h"

#include <algorithm>
#include <optional>
#include <string>
#include <unordered_set>
#include <variant>

#include "engraving/dom/arpeggio.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/clef.h"
#include "engraving/dom/drumset.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/engravingitem.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/interval.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/ottava.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/score.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/spannermap.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/textbase.h"
#include "engraving/dom/volta.h"
#include "engraving/editing/transpose.h"
#include "engraving/types/symnames.h"

using namespace mu::engraving;

namespace mu::iex::mnxio {
//---------------------------------------------------------
//   exportDrumsetKit
//---------------------------------------------------------

void MnxExporter::exportDrumsetKit(const Part* part, const Instrument* instrument, mnx::Part& mnxPart)
{
    IF_ASSERT_FAILED(part && instrument) {
        return;
    }
    IF_ASSERT_FAILED(instrument->useDrumset()) {
        return;
    }

    const Drumset* drumset = instrument->drumset();
    IF_ASSERT_FAILED(drumset) {
        return;
    }

    const Staff* staffForKit = part->staff(0);
    const Measure* firstMeasure = m_score ? m_score->firstMeasure() : nullptr;
    const StaffType* staffType = nullptr;
    if (staffForKit && firstMeasure) {
        staffType = staffForKit->staffType(firstMeasure->tick());
    }
    if (!staffType) {
        staffType = StaffType::preset(StaffTypes::PERC_DEFAULT);
    }
    const int middleLine = staffType ? staffType->middleLine() : 4;

    auto mnxKit = mnxPart.ensure_kit();
    auto mnxSounds = m_mnxDocument.global().ensure_sounds();

    for (int pitch = 0; pitch < DRUM_INSTRUMENTS; ++pitch) {
        if (!drumset->isValid(pitch)) {
            continue;
        }

        const std::string kitId = "drum-midi-" + std::to_string(pitch);
        const int line = drumset->line(pitch);
        const int staffPosition = middleLine - line;

        auto kitComponent = mnxKit.append(kitId, staffPosition);
        String name = drumset->name(pitch);
        if (name.isEmpty()) {
            name = String(u"Percussion note");
        }
        kitComponent.set_name(name.toStdString());

        // Always write the head: a reader that omits it may choose its own, which for MuseScore
        // is its default drumset's for this pitch.
        const NoteHeadGroup headGroup = drumset->noteHead(pitch);
        const SymId headSym = headGroup == NoteHeadGroup::HEAD_CUSTOM
                              ? drumset->noteHeads(pitch, NoteHeadType::HEAD_QUARTER)
                              : Note::noteHead(1, headGroup, NoteHeadType::HEAD_QUARTER);
        const auto [headShape, headGlyph] = toMnxNotehead(headGroup, headSym, false);
        if (headShape != mnx::NoteheadShape::Custom || headGlyph) {
            auto mnxNotehead = kitComponent.ensure_notehead(headShape);
            if (headGlyph) {
                mnxNotehead.set_glyph(headGlyph.value());
            }
        }

        const std::string soundId = "drum-midi-" + std::to_string(pitch);
        kitComponent.set_sound(soundId);
        if (!mnxSounds.contains(soundId)) {
            auto sound = mnxSounds.append(soundId);
            sound.set_name(name.toStdString());
            sound.set_midiNumber(pitch);
        }
    }
}

//---------------------------------------------------------
//   exportableClef
//   the clef on a track of a segment, if it is one the export writes
//---------------------------------------------------------

static const Clef* exportableClef(const Segment* segment, track_idx_t track, bool allowGenerated)
{
    const Clef* clef = segment ? toClef(segment->element(track)) : nullptr;
    if (!clef || clef->isCourtesy() || (clef->generated() && !allowGenerated)) {
        return nullptr;
    }
    return clef;
}

//---------------------------------------------------------
//   clefAtMeasureStart
//   the clef that takes effect at a measure's opening barline
//---------------------------------------------------------

static const Clef* clefAtMeasureStart(const Measure* measure, track_idx_t track)
{
    const Measure* prev = measure->prevMeasure();
    if (!prev) {
        // The score's opening clef is written even though layout generates it.
        if (const Clef* clef = exportableClef(measure->findSegmentR(SegmentType::HeaderClef, Fraction(0, 1)), track, true)) {
            return clef;
        }
        return exportableClef(measure->findSegmentR(SegmentType::Clef, Fraction(0, 1)), track, true);
    }
    // MuseScore keeps a clef change at the end of the previous measure, as MusicXML import
    // places it. A clef just after the barline (MusicXML's after-barline) is the same clef
    // change to MNX. When both exist, the one before the barline wins, as in MusicXML export.
    if (const Clef* clef = exportableClef(prev->findSegmentR(SegmentType::Clef, prev->ticks()), track, false)) {
        return clef;
    }
    return exportableClef(measure->findSegmentR(SegmentType::Clef, Fraction(0, 1)), track, false);
}

//---------------------------------------------------------
//   appendClefsForMeasure
//   export clefs for a single measure
//---------------------------------------------------------

static void appendClefsForMeasure(const Part* part, const Measure* measure, mnx::part::Measure& mnxMeasure)
{
    const size_t staves = part->nstaves();
    const TrackRange trackRange = part->trackRange();
    std::optional<mnx::Array<mnx::part::PositionedClef> > mnxClefs;

    const auto appendClef = [&](ClefType clefType, track_idx_t track, const Fraction& rTick, bool hide) {
        const auto required = toMnxClef(clefType);
        if (!required) {
            /// @todo Export tab clefs when MNX supports them.
            LOGW() << "Skipping unsupported clef type in MNX export: " << int(clefType);
            return;
        }
        if (!mnxClefs) {
            mnxClefs = mnxMeasure.ensure_clefs();
        }
        auto mnxClef = mnxClefs->append(required->clefSign,
                                        required->staffPosition,
                                        required->octaveAdjustment);
        if (const auto glyph = toMnxClefGlyph(clefType)) {
            mnxClef.clef().set_glyph(glyph.value());
        }
        mnxClef.clef().set_or_clear_hide(hide);
        if (staves > 1) {
            const size_t staffIdx = (track - trackRange.startTrack) / VOICES;
            mnxClef.set_staff(static_cast<int>(staffIdx + 1));
        }
        if (rTick.isNotZero()) {
            mnxClef.ensure_position(mnx::FractionValue(rTick.numerator(), rTick.denominator()));
        }
    };

    // Clefs at the opening barline. MNX hides a clef without leaving space for it, which is what
    // the staff type's "Show clef" does, and that setting can change only at a barline. It can
    // change with no clef there, so the current clef is repeated to carry the change.
    const Measure* prev = measure->prevMeasure();
    for (track_idx_t track = trackRange.startTrack; track < trackRange.endTrack; track += VOICES) {
        const Staff* staff = part->score()->staff(track2staff(track));
        const StaffType* staffType = staff ? staff->staffType(measure->tick()) : nullptr;
        if (!staffType) {
            continue;
        }
        const bool showClef = staffType->genClef();
        if (const Clef* clef = clefAtMeasureStart(measure, track)) {
            appendClef(clef->clefType(), track, Fraction(0, 1), !clef->visible() || !showClef);
            continue;
        }
        const StaffType* prevStaffType = prev ? staff->staffType(prev->tick()) : nullptr;
        const bool prevShowClef = prevStaffType ? prevStaffType->genClef() : true;
        if (showClef != prevShowClef) {
            appendClef(staff->clef(measure->tick()), track, Fraction(0, 1), !showClef);
        }
    }

    // Clefs within the measure. One at its end belongs to the next measure's opening barline,
    // unless this is the last measure.
    const bool isLastMeasure = !measure->nextMeasure();
    for (Segment* segment = measure->first(SegmentType::Clef); segment; segment = segment->next(SegmentType::Clef)) {
        const Fraction rTick = segment->rtick();
        if (rTick.isZero() || (rTick == measure->ticks() && !isLastMeasure)) {
            continue;
        }
        for (track_idx_t track = trackRange.startTrack; track < trackRange.endTrack; track += VOICES) {
            if (const Clef* clef = exportableClef(segment, track, false)) {
                appendClef(clef->clefType(), track, rTick, !clef->visible());
            }
        }
    }
}

//---------------------------------------------------------
//   appendStaffConfigsForMeasure
//   export the staff configs that change at a measure
//---------------------------------------------------------

static void appendStaffConfigsForMeasure(const Part* part, const Measure* measure, mnx::part::Measure& mnxMeasure)
{
    const size_t staves = part->nstaves();
    const Measure* prev = measure->prevMeasure();
    for (staff_idx_t staffIdx = 0; staffIdx < staves; ++staffIdx) {
        const Staff* staff = part->staff(staffIdx);
        const StaffType* staffType = staff ? staff->staffType(measure->tick()) : nullptr;
        if (!staffType) {
            continue;
        }
        // A staff config replaces the whole staff description, and the first measure starts
        // from MNX's defaults.
        const MnxStaffConfigState state = MnxStaffConfigState::fromStaffType(*staffType);
        const StaffType* prevStaffType = prev ? staff->staffType(prev->tick()) : nullptr;
        const MnxStaffConfigState prevState = prevStaffType ? MnxStaffConfigState::fromStaffType(*prevStaffType) : MnxStaffConfigState();
        if (state == prevState) {
            continue;
        }
        auto mnxStaffConfig = mnxMeasure.ensure_staffConfigs().append();
        auto mnxConfig = mnxStaffConfig.config();
        state.writeTo(mnxConfig);
        if (staves > 1) {
            mnxStaffConfig.set_staff(static_cast<int>(staffIdx + 1));
        }
    }
}

//---------------------------------------------------------
//   findFirstChordRest
//---------------------------------------------------------

static const ChordRest* findFirstChordRest(const Slur* s)
{
    /// @todo this function is copied from same function in musicxml and should probably be a method on Slur

    const EngravingItem* e1 = s->startElement();
    if (!e1 || !(e1->isChordRest())) {
        LOGD("no valid start element for slur %p", s);
        return nullptr;
    }

    const EngravingItem* e2 = s->endElement();
    if (!e2 || !(e2->isChordRest())) {
        LOGD("no valid end element for slur %p", s);
        return nullptr;
    }

    if (e1->tick() < e2->tick()) {
        return toChordRest(e1);
    } else if (e1->tick() > e2->tick()) {
        return toChordRest(e2);
    }

    if (e1->isRest() || e2->isRest()) {
        return nullptr;
    }

    const Chord* c1 = toChord(e1);
    const Chord* c2 = toChord(e2);

    // c1->tick() == c2->tick()
    if (!c1->isGrace() && !c2->isGrace()) {
        // slur between two regular notes at the same tick
        // probably shouldn't happen but handle just in case
        LOGD("invalid slur between chords %p and %p at tick %d", c1, c2, c1->tick().ticks());
        return 0;
    } else if (c1->isGraceBefore() && !c2->isGraceBefore()) {
        return c1;            // easy case: c1 first
    } else if (c1->isGraceAfter() && !c2->isGraceAfter()) {
        return c2;            // easy case: c2 first
    } else if (c2->isGraceBefore() && !c1->isGraceBefore()) {
        return c2;            // easy case: c2 first
    } else if (c2->isGraceAfter() && !c1->isGraceAfter()) {
        return c1;            // easy case: c1 first
    } else {
        // both are grace before or both are grace after -> compare grace indexes
        // (note: higher means closer to the non-grace chord it is attached to)
        if ((c1->isGraceBefore() && c1->graceIndex() < c2->graceIndex())
            || (c1->isGraceAfter() && c1->graceIndex() > c2->graceIndex())) {
            return c1;
        } else {
            return c2;
        }
    }
}

//---------------------------------------------------------
//   exportAnchor
//   export the placement, staff, and voice of a dynamic or positioned text
//---------------------------------------------------------

// MNX gives dynamics and positioned text the same staff, voice, and multi-staff placement, so
// all of them export through here, as they import through MnxImporter::resolveAnchor and
// MnxImporter::applyAnchor.
static mnx::MultiStaffPlacement mnxMultiStaffPlacementFor(const EngravingItem* item)
{
    if (!item->hasVoiceAssignmentProperties()) {
        // Staff text is placed by placement rather than direction. Always write it: MNX's auto
        // leaves the side to the reader, which may not share MuseScore's default for staff text.
        return item->placeAbove() ? mnx::MultiStaffPlacement::Above : mnx::MultiStaffPlacement::Below;
    }

    switch (item->getProperty(Pid::DIRECTION).value<DirectionV>()) {
    case DirectionV::UP:
        return mnx::MultiStaffPlacement::Above;
    case DirectionV::DOWN:
        return mnx::MultiStaffPlacement::Below;
    case DirectionV::AUTO:
        if (item->part()->staves().size() > 1) {
            if (item->getProperty(Pid::CENTER_BETWEEN_STAVES) == AutoOnOff::ON) {
                return mnx::MultiStaffPlacement::Between;
            }
        }
    }

    return mnx::MultiStaffPlacement::Auto;
}

static VoiceAssignment exportedVoiceAssignment(const EngravingItem* item)
{
    if (item->hasVoiceAssignmentProperties()) {
        return item->getProperty(Pid::VOICE_ASSIGNMENT).value<VoiceAssignment>();
    }
    // Staff text has only a track. Voice 1 is where it goes by default, so only a later voice
    // says anything about which voice it applies to. Either way it belongs to its own staff,
    // which on a one-staff part is the whole instrument.
    if (item->voice() != 0) {
        return VoiceAssignment::CURRENT_VOICE_ONLY;
    }
    return item->part()->nstaves() > 1 ? VoiceAssignment::ALL_VOICE_IN_STAFF : VoiceAssignment::ALL_VOICE_IN_INSTRUMENT;
}

// MnxItem is an MNX object with optional staff and voice and a multi-staff placement.
template<typename MnxItem>
static void exportAnchor(MnxItem& mnxItem, const EngravingItem* item, int mnxStaffNum)
{
    mnxItem.set_or_clear_placement(mnxMultiStaffPlacementFor(item));
    switch (exportedVoiceAssignment(item)) {
    case VoiceAssignment::CURRENT_VOICE_ONLY:
        mnxItem.set_staff(mnxStaffNum);
        mnxItem.set_voice(makeMnxVoiceIdFromTrack(mnxStaffNum, item->track()));
        break;
    case VoiceAssignment::ALL_VOICE_IN_STAFF:
        mnxItem.set_staff(mnxStaffNum);
        break;
    case VoiceAssignment::ALL_VOICE_IN_INSTRUMENT:
        break;
    }
}

//---------------------------------------------------------
//   createVolta
//   export volta as an MNX ending
//---------------------------------------------------------

void MnxExporter::createVolta(const Volta* volta)
{
    IF_ASSERT_FAILED(volta) {
        return;
    }

    Measure* startMeasure = toMeasure(volta->startElement());
    IF_ASSERT_FAILED(startMeasure) {
        LOGW() << "Skipping volta with missing start measure.";
        return;
    }

    const size_t mnxMeasureIndex = mnxMeasureIndexFromMeasure(startMeasure);
    auto mnxMeasure = mnxDocument().global().measures().at(mnxMeasureIndex);

    const Fraction endTick = volta->tick2() - Fraction::eps();
    Measure* endMeasure = startMeasure->score()->tick2measure(endTick);
    IF_ASSERT_FAILED(endMeasure) {
        LOGW() << "Skipping volta with missing end measure.";
        return;
    }
    IF_ASSERT_FAILED(endMeasure->tick() >= startMeasure->tick()) {
        LOGW() << "Skipping volta with end measure before start measure.";
        return;
    }

    int duration = 0;
    bool foundEnd = false;
    for (const Measure* cursor = startMeasure; cursor; cursor = cursor->nextMeasure()) {
        ++duration;
        if (cursor == endMeasure) {
            foundEnd = true;
            break;
        }
    }
    IF_ASSERT_FAILED(foundEnd) {
        LOGW() << "Skipping volta with unsupported end measure.";
        return;
    }

    auto mnxEnding = mnxMeasure.ensure_ending(duration);
    mnxEnding.set_open(volta->voltaType() == Volta::Type::OPEN);
    const std::vector<int> endings = volta->endings();
    if (!endings.empty()) {
        auto mnxNumbers = mnxEnding.ensure_numbers();
        for (int ending : endings) {
            mnxNumbers.push_back(ending);
        }
    }
}

//---------------------------------------------------------
//   createSlur
//   export a single slur spanner
//---------------------------------------------------------

void MnxExporter::createSlur(const Slur* s)
{
    IF_ASSERT_FAILED(s) {
        return;
    }
    IF_ASSERT_FAILED(s->startElement() && s->endElement()) {
        LOGW() << "Skipping slur with missing endpoints.";
        return;
    }
    if (!s->startElement()->isChordRest() || !s->endElement()->isChordRest()) {
        LOGW() << "Skipping slur not attached to chord-rests.";
        return;
    }

    if (const ChordRest* startCR = findFirstChordRest(s)) {
        const ChordRest* endCR = startCR == s->startElement()
                                 ? toChordRest(s->endElement())
                                 : toChordRest(s->startElement());
        auto mnxEvent = mnxEventFromCR(startCR);
        auto endEvent = endCR ? mnxEventFromCR(endCR) : std::nullopt;
        if (mnxEvent && endEvent) {
            auto mnxSlur = mnxEvent->ensure_slurs().append(endCR->eid().toStdString());
            mnxSlur.set_lineType(toMnxSlurLineType(s->styleType()));
            if (s->slurDirection() != DirectionV::AUTO) {
                mnxSlur.set_side(s->up() ? mnx::SlurTieSide::Up : mnx::SlurTieSide::Down);
            }
            /// @todo export side and sideEnd in opposite directions, if/when MuseScore supports it.
            /// @todo endNote and startNote are not supported by MuseScore (yet?)
        }
    }
}

//---------------------------------------------------------
//   createHairpin
//   export a single hairpin spanner
//---------------------------------------------------------

void MnxExporter::createHairpin(const Hairpin* hairpin)
{
    IF_ASSERT_FAILED(hairpin) {
        return;
    }

    if (hairpin->isLineType()) {
        LOGI() << "Line-type hairpins not yet supported by MNX export.";
        return;
    }

    const Staff* startStaff = m_score->staff(track2staff(hairpin->track()));
    const Staff* endStaff = m_score->staff(track2staff(hairpin->effectiveTrack2()));
    IF_ASSERT_FAILED(startStaff && startStaff->part()) {
        LOGW() << "Skipping hairpin with missing start staff or part context.";
        return;
    }

    if (!endStaff) {
        LOGW() << "Hairpin has no end staff and will be exported using the start staff/voice only.";
    }

    const Measure* startMeasure = m_score->tick2measure(hairpin->tick());
    IF_ASSERT_FAILED(startMeasure) {
        LOGW() << "Skipping hairpin with missing start measure for tick " << hairpin->tick().ticks() << ".";
        return;
    }

    const Fraction adjustedEndTick = hairpin->tick2() - Fraction::eps();
    Measure* endMeasure = m_score->tick2measure(adjustedEndTick);
    IF_ASSERT_FAILED(endMeasure) {
        LOGW() << "Skipping hairpin with missing end measure.";
        return;
    }
    IF_ASSERT_FAILED(endMeasure->tick() >= startMeasure->tick()) {
        LOGW() << "Skipping hairpin with end measure before start measure.";
        return;
    }

    const size_t mnxMeasureIndex = mnxMeasureIndexFromMeasure(startMeasure);
    const auto [mnxPartIdx, mnxStaffNum] = mnxPartStaffFromStaffIdx(startStaff->idx());
    auto mnxPart = mnxDocument().parts().at(mnxPartIdx);
    auto mnxMeasure = mnxPart.measures().at(mnxMeasureIndex);

    const Fraction startOffset = hairpin->tick() - startMeasure->tick();
    const Fraction endOffset = hairpin->tick2() - endMeasure->tick();
    const std::string endMeasureId = getOrAssignEID(const_cast<Measure*>(endMeasure)).toStdString();

    auto mnxHairpin = mnxMeasure.ensure_dynamics().appendGradual(
        hairpin->hairpinType() == HairpinType::CRESC_HAIRPIN
        ? mnx::DynamicWedgeType::Increasing
        : mnx::DynamicWedgeType::Decreasing,
        toMnxFractionValue(startOffset).reduced(),
        mnx::MeasureRhythmicPosition::make(
            endMeasureId,
            toMnxFractionValue(endOffset).reduced()));

    if (endStaff && endStaff->idx() != startStaff->idx()) {
        const auto [mnxEndPartIdx, mnxEndStaffNum] = mnxPartStaffFromStaffIdx(endStaff->idx());
        if (mnxEndPartIdx == mnxPartIdx) {
            mnxHairpin.set_staffEnd(mnxEndStaffNum);
        } else {
            LOGW() << "Hairpin ends in a different part and will be exported using the start staff/voice only.";
        }
    }

    exportAnchor(mnxHairpin, hairpin, mnxStaffNum);
}

//---------------------------------------------------------
//   createOttava
//   export a single ottava spanner
//---------------------------------------------------------

void MnxExporter::createOttava(const Ottava* ottava)
{
    IF_ASSERT_FAILED(ottava) {
        return;
    }

    if (!ottava->startElement() || !ottava->endElement()) {
        LOGW() << "Skipping ottava with missing endpoints.";
        return;
    }

    const std::optional<mnx::OttavaAmount> amount = toMnxOttavaAmount(ottava->ottavaType());
    if (!amount) {
        LOGW() << "Skipping unsupported ottava type in MNX export: " << int(ottava->ottavaType());
        return;
    }

    const EngravingItem* startElement = ottava->startElement();
    const EngravingItem* endElement = ottava->endElement();

    const Measure* startMeasure = startElement->findMeasure();
    const Measure* endMeasure = endElement->findMeasure();

    if (!startMeasure) {
        LOGW() << "Skipping ottava with missing start measure.";
        return;
    }

    if (!endMeasure) {
        // Adjust end measure by tick if end element is generated outside normal measure lookup.
        const Fraction adjustedEndTick = ottava->tick2() - Fraction::eps();
        endMeasure = startMeasure->score()->tick2measure(adjustedEndTick);
        if (!endMeasure) {
            LOGW() << "Skipping ottava with missing end measure.";
            return;
        }
    }

    const Fraction startOffset = ottava->tick() - startMeasure->tick();
    const Fraction adjustedEndTick = ottava->endElement()->isChordRest()
                                     ? toChordRest(ottava->endElement())->tick()
                                     : ottava->tick2();
    const Fraction endOffset = adjustedEndTick - endMeasure->tick();

    // Resolve part and staff so we can attach the ottava to the correct part measure.
    const Staff* staff = startElement->staff();
    IF_ASSERT_FAILED(staff && staff->part()) {
        LOGW() << "Skipping ottava with missing staff or part context.";
        return;
    }

    const Part* part = staff->part();
    const auto [mnxPartIdx, mnxStaffNum] = mnxPartStaffFromStaffIdx(staff->idx());
    const size_t mnxMeasureIndex = mnxMeasureIndexFromMeasure(startMeasure);
    auto mnxPart = mnxDocument().parts().at(mnxPartIdx);
    auto mnxMeasure = mnxPart.measures().at(mnxMeasureIndex);
    const std::string endMeasureId = getOrAssignEID(const_cast<Measure*>(endMeasure)).toStdString();

    auto mnxOttava = mnxMeasure.ensure_ottavas().append(amount.value(),
                                                        toMnxFractionValue(startOffset).reduced(),
                                                        mnx::MeasureRhythmicPosition::make(
                                                            endMeasureId,
                                                            toMnxFractionValue(endOffset).reduced()));

    // toChord only asserts in debug builds, so the type has to be checked first: an ottava
    // ending on a rest would otherwise yield a bogus Chord* and read past it here.
    if (ottava->endElement()->isChord()) {
        const Chord* endC = toChord(ottava->endElement());
        if (!endC->graceNotesBefore().empty()) {
            // Ensure grace notes before the end of the ottava are included.
            mnxOttava.end().position().set_graceIndex(0);
        }
    }

    if (part && part->nstaves() > 1) {
        mnxOttava.set_staff(mnxStaffNum);
    }

    /// @todo map track-specific ottava to ottava.voice() if MuseScore decides to implements it.
}

//---------------------------------------------------------
//   exportSpanners
//---------------------------------------------------------

void MnxExporter::exportSpanners()
{
    const SpannerMap::IntervalList& spanners = m_score->spannerMap().findOverlapping(
        m_score->firstMeasure()->tick().ticks(), m_score->lastMeasure()->endTick().ticks());

    for (const auto& entry : spanners) {
        Spanner* sp = entry.value;
        if (sp->generated()) {
            continue;
        }
        switch (sp->type()) {
        case ElementType::HAIRPIN:
            createHairpin(toHairpin(sp));
            break;
        case ElementType::OTTAVA:
            createOttava(toOttava(sp));
            break;
        case ElementType::SLUR:
            createSlur(toSlur(sp));
            break;
        case ElementType::VOLTA:
            createVolta(toVolta(sp));
            break;
        default:
            break;
        }
    }
}

//---------------------------------------------------------
//   createArpeggios
//   emit MNX measure-level arpeggios and non-arpeggios
//---------------------------------------------------------

void MnxExporter::createArpeggios(const Part* part, const Measure* measure, mnx::part::Measure& mnxMeasure)
{
    IF_ASSERT_FAILED(part && measure) {
        return;
    }

    const TrackRange trackRange = part->trackRange();
    std::unordered_set<const Arpeggio*> exportedArpeggios;

    auto isExportedChord = [this](const Chord* chord) {
        return chord && m_crToMnxEvent.find(chord) != m_crToMnxEvent.end();
    };

    auto isExportableEndpoint = [&](const Note* note) {
        if (!note || !isExportedChord(note->chord())) {
            return false;
        }
        const Staff* staff = note->staff();
        if (staff && staff->isDrumStaff(note->tick())) {
            return pitchIsValid(note->pitch());
        }
        return toMnxPitch(note).has_value();
    };

    auto findBottomChord = [](const Arpeggio* arpeggio) -> Chord* {
        Chord* chord = arpeggio ? arpeggio->chord() : nullptr;
        Segment* segment = chord ? chord->segment() : nullptr;
        if (!chord || !segment) {
            return nullptr;
        }

        Chord* bottomChord = chord;
        for (track_idx_t track = arpeggio->track(); track <= arpeggio->endTrack(); ++track) {
            EngravingItem* item = segment->element(track);
            if (!item || !item->isChord()) {
                continue;
            }
            Chord* spanChord = toChord(item);
            if (spanChord == chord || spanChord->spanArpeggio() == arpeggio) {
                bottomChord = spanChord;
            }
        }
        return bottomChord;
    };

    auto setMnxGraceIndex = [](mnx::part::ArpeggioBase& item, const MnxChordTargetPosition& position) {
        if (position.graceIndex) {
            item.position().set_graceIndex(position.graceIndex.value());
        }
    };

    auto processArpeggio = [&](Chord* chord) {
        IF_ASSERT_FAILED(chord) {
            return;
        }

        Arpeggio* arpeggio = chord->arpeggio();
        if (!arpeggio || !exportedArpeggios.insert(arpeggio).second) {
            return;
        }
        if (!isExportedChord(chord)) {
            LOGW() << "Skipping arpeggio whose chord was not exported.";
            return;
        }

        Chord* bottomChord = chord;
        if (chord->isGrace()) {
            if (arpeggio->span() != 1) {
                LOGW() << "Skipping multi-track grace-note arpeggio.";
                return;
            }
        } else {
            bottomChord = findBottomChord(arpeggio);
            if (!bottomChord || bottomChord->track() < chord->track()) {
                LOGW() << "Skipping arpeggio with invalid span.";
                return;
            }
        }

        if (!isExportedChord(bottomChord)) {
            LOGW() << "Skipping arpeggio whose endpoint chord was not exported.";
            return;
        }

        Note* topNote = chord->upNote();
        Note* bottomNote = bottomChord->downNote();
        if (!isExportableEndpoint(topNote) || !isExportableEndpoint(bottomNote)) {
            LOGW() << "Skipping arpeggio with non-exportable endpoint note.";
            return;
        }

        const std::optional<MnxChordTargetPosition> position = mnxChordTargetPosition(chord, measure);
        if (!position) {
            return;
        }
        const mnx::IdPair::Required span = mnx::IdPair::make(getOrAssignEID(topNote).toStdString(),
                                                             getOrAssignEID(bottomNote).toStdString());

        switch (arpeggio->arpeggioType()) {
        case ArpeggioType::NORMAL: {
            auto mnxArpeggio = mnxMeasure.ensure_arpeggios().append(position->fraction, span);
            setMnxGraceIndex(mnxArpeggio, *position);
            break;
        }
        case ArpeggioType::UP:
        case ArpeggioType::UP_STRAIGHT: {
            auto mnxArpeggio = mnxMeasure.ensure_arpeggios().append(position->fraction, span);
            mnxArpeggio.set_arrow(true);
            mnxArpeggio.set_direction(mnx::MarkingUpDownAuto::Up);
            setMnxGraceIndex(mnxArpeggio, *position);
            break;
        }
        case ArpeggioType::DOWN:
        case ArpeggioType::DOWN_STRAIGHT: {
            auto mnxArpeggio = mnxMeasure.ensure_arpeggios().append(position->fraction, span);
            mnxArpeggio.set_arrow(true);
            mnxArpeggio.set_direction(mnx::MarkingUpDownAuto::Down);
            setMnxGraceIndex(mnxArpeggio, *position);
            break;
        }
        case ArpeggioType::BRACKET: {
            auto mnxNonArpeggio = mnxMeasure.ensure_nonArpeggios().append(position->fraction, span);
            setMnxGraceIndex(mnxNonArpeggio, *position);
            break;
        }
        default:
            LOGW() << "Skipping unsupported arpeggio type: " << static_cast<int>(arpeggio->arpeggioType());
            break;
        }
    };

    for (Segment* segment = measure->first(SegmentType::ChordRest);
         segment;
         segment = segment->next(SegmentType::ChordRest)) {
        for (track_idx_t track = trackRange.startTrack; track < trackRange.endTrack; ++track) {
            EngravingItem* item = segment->element(track);
            if (!item || !item->isChord()) {
                continue;
            }
            Chord* chord = toChord(item);
            processArpeggio(chord);
            for (Chord* graceChord : chord->graceNotes()) {
                processArpeggio(graceChord);
            }
        }
    }
}

// Returns the content of chunks[index] and advances index if that chunk holds a T.
template<typename T>
static const T* takeChunkContent(const MnxTextChunks& chunks, size_t& index)
{
    if (index < chunks.size()) {
        if (const T* content = std::get_if<T>(&chunks[index].content)) {
            ++index;
            return content;
        }
    }
    return nullptr;
}

// Splits a dynamic's text into leading text, SMuFL glyphs, and trailing text. Returns false,
// leaving all three empty, when the text interleaves glyphs and words in a way MNX cannot
// describe -- the caller must not export a partial reading of it.
static bool splitDynamicText(const Dynamic* dynamic, String& prefix, std::vector<SymId>& symIds, String& suffix)
{
    prefix.clear();
    symIds.clear();
    suffix.clear();

    // Adjacent runs of the same kind are already merged, so a dynamic MNX can describe is at
    // most text, then glyphs, then text.
    const MnxTextChunks chunks = textBaseToMnxTextChunks(dynamic);
    size_t index = 0;
    const String* leading = takeChunkContent<String>(chunks, index);
    const MnxTextGlyphs* glyphs = takeChunkContent<MnxTextGlyphs>(chunks, index);
    const String* trailing = glyphs ? takeChunkContent<String>(chunks, index) : nullptr;
    if (index < chunks.size()) {
        // Can't encode a dynamic with multiple glyph sequences separated by text.
        return false;
    }

    if (leading) {
        prefix = leading->trimmed();
    }
    if (glyphs) {
        symIds = *glyphs;
    }
    if (trailing) {
        suffix = trailing->trimmed();
    }
    return true;
}

//---------------------------------------------------------
//   createDynamic
//   export a dynamic text annotation
//---------------------------------------------------------

static void createDynamic(const Dynamic* dynamic, const Fraction& rTick, int mnxStaffNum,
                          mnx::part::Measure& mnxMeasure)
{
    IF_ASSERT_FAILED(dynamic) {
        return;
    }

    String prefix{};
    String suffix{};
    std::vector<SymId> symIds{};
    if (!splitDynamicText(dynamic, prefix, symIds, suffix)) {
        LOGI() << "Dynamic \"" << dynamic->plainText() << "\" mixes glyphs and text in a way MNX cannot describe; not exported.";
        return;
    }

    bool sawIncrease{};
    bool sawDecrease{};
    auto checkRelative = [&](const String& value) {
        if (value == u"piu" || value == u"più") {
            sawIncrease = true;
        }
        if (value == u"menos" || value == u"meno") {
            sawDecrease = true;
        }
    };
    checkRelative(prefix);
    checkRelative(suffix);

    MnxDynamicMapping mapping = toMnxDynamicType(dynamic->dynamicType());
    if (!mapping.value) {
        // MuseScore renders dynamics it has no type for, such as "sfzp". MNX can describe
        // them even so, because it builds a dynamic from parts rather than from a fixed
        // vocabulary, so recover those parts from the glyphs or letters that spell it.
        if (!symIds.empty()) {
            if (const auto fromGlyphs = toMnxDynamicFromSymIds(symIds)) {
                mapping = fromGlyphs.value();
            }
        } else if (const auto fromLetters = toMnxDynamicFromLetters(dynamic->plainText().trimmed().toStdString())) {
            // Ask the whole text rather than `prefix`, even though the two hold the same letters
            // here. splitDynamicText drops music-font characters that map to no SymId, so a
            // dynamic carrying one would reach `prefix` looking like a clean spelling and export
            // with the glyph silently gone. plainText keeps those characters, the parse rejects
            // them, and we skip the dynamic instead of exporting a lie.
            mapping = fromLetters.value();
            // The parse consumed the entire text, so there is nothing left over to say.
            prefix.clear();
        }
    }

    // MNX requires a value on an immediate and on an accent, so a dynamic we cannot map is
    // exportable only as a relative one, which may carry its text alone.
    const bool isRelative = sawIncrease || sawDecrease;
    if (!mapping.value && (!isRelative || (prefix.empty() && symIds.empty() && suffix.empty()))) {
        /// @todo Export dynamics whose text is not a dynamic spelling at all once MNX can
        /// describe one. Today every dynamic group needs a value or a relative value, so
        /// there is nothing to hang free text on.
        if (!isRelative) {
            LOGI() << "Dynamic \"" << dynamic->plainText() << "\" has no MNX representation and is not exported.";
        }
        return;
    }

    auto mnxDynamic = [&]() -> mnx::part::DynamicGroupBase {
        using DynRelVal = mnx::DynamicRelativeValue;
        if (isRelative) {
            auto relValue = sawIncrease ? DynRelVal::Louder : DynRelVal::Softer;
            auto dyn = mnxMeasure.ensure_dynamics().appendRelative(relValue, toMnxFractionValue(rTick));
            if (mapping.value) {
                dyn.set_value(mapping.value.value());
            }
            return dyn;
        } else if (mapping.isAccent) {
            auto dyn = mnxMeasure.ensure_dynamics().appendAccent(mapping.value.value(), toMnxFractionValue(rTick));
            // accentPrefix and accentSuffix default to "s" and "z", so anything else must be
            // written out. set_or_clear_ omits them when they match, as the MNX examples do.
            dyn.set_or_clear_accentPrefix(mapping.accentPrefix);
            dyn.set_or_clear_accentSuffix(mapping.accentSuffix);
            if (mapping.residualValue) {
                dyn.set_residualValue(mapping.residualValue.value());
            }
            return dyn;
        }
        return mnxMeasure.ensure_dynamics().appendImmediate(mapping.value.value(), toMnxFractionValue(rTick));
    }();

    if (!prefix.empty()) {
        mnxDynamic.set_prefix(prefix.toStdString());
    }
    if (!suffix.empty()) {
        mnxDynamic.set_suffix(suffix.toStdString());
    }
    if (!symIds.empty()) {
        auto mnxGlyphs = mnxDynamic.ensure_glyphs();
        for (const SymId sym : symIds) {
            mnxGlyphs.push_back(SymNames::nameForSymId(sym).ascii());
        }
    }

    exportAnchor(mnxDynamic, dynamic, mnxStaffNum);
}

//---------------------------------------------------------
//   createPositionedText
//   export staff text as MNX general text and an expression as MNX expression text
//---------------------------------------------------------

// Lost on export: an Expression's snapping to dynamics and a StaffText's playback settings.
static void createPositionedText(const TextBase* text, const Fraction& rTick, int mnxStaffNum, mnx::part::Measure& mnxMeasure)
{
    IF_ASSERT_FAILED(text) {
        return;
    }

    const MnxTextChunks chunks = textBaseToMnxTextChunks(text);
    if (chunks.empty()) {
        // e.g., a staff text that only carries a sound flag
        return;
    }

    auto mnxText = mnxMeasure.ensure_text().append();
    writeMnxFormattedText(chunks, mnxText.text());
    if (rTick != Fraction(0, 1)) {
        mnxText.ensure_position(toMnxFractionValue(rTick));
    }
    if (text->isExpression()) {
        mnxText.set_type(mnx::TextType::Expression);
    }
    exportAnchor(mnxText, text, mnxStaffNum);
}

//---------------------------------------------------------
//   exportTextAnnotations
//   export dynamics, staff text, etc. for a single measure
//---------------------------------------------------------

static void exportTextAnnotations(const Part* part, const Measure* measure, mnx::part::Measure& mnxMeasure)
{
    const size_t staves = part->nstaves();
    const track_idx_t partStartTrack = part->trackRange().startTrack;
    constexpr SegmentType timeSegments = SegmentType::Duration;
    for (Segment* segment = measure->first(timeSegments); segment; segment = segment->next(timeSegments)) {
        const Fraction rTick = segment->rtick();
        for (size_t staffIdx = 0; staffIdx < staves; ++staffIdx) {
            const track_idx_t track = partStartTrack + VOICES * staffIdx;
            for (EngravingItem* annotation : segment->annotations()) {
                if (annotation->track() < track || annotation->track() >= track + VOICES || !annotation->isTextBase()) {
                    continue;
                }
                switch (annotation->type()) {
                case ElementType::DYNAMIC:
                    createDynamic(toDynamic(annotation), rTick, int(staffIdx) + 1, mnxMeasure);
                    break;
                case ElementType::STAFF_TEXT:
                case ElementType::EXPRESSION:
                    createPositionedText(toTextBase(annotation), rTick, int(staffIdx) + 1, mnxMeasure);
                    break;
                default:
                    break;
                }
            }
        }
    }
}

//---------------------------------------------------------
//   exportMeasureRepeat
//   export a measure repeat, if this measure belongs to one
//---------------------------------------------------------

// Returns true if the measure belongs to a measure repeat group, in which case its content
// is represented by the repeat rather than by sequences.
static bool exportMeasureRepeat(const Part* part, const Measure* measure, mnx::part::Measure& mnxMeasure)
{
    /// @todo Export MeasureRepeat counter, displayNumber, and staffPosition. MuseScore keeps
    /// none of them per element: the counter comes from the repeat's place in the run,
    /// whether `number` is drawn is fixed for 2- and 4-bar repeats and score-wide styled for
    /// 1-bar ones, and the glyph's staff position is computed from the staff's middle line.
    const Staff* firstStaff = part->staff(0);
    if (!firstStaff || !measure->isMeasureRepeatGroup(firstStaff->idx())) {
        return false;
    }

    const staff_idx_t staffIdx = firstStaff->idx();
    const int numMeasures = measure->measureRepeatNumMeasures(staffIdx);

    // MNX attaches a measure repeat to the part, not to one of its staves.
    for (staff_idx_t s = 1; s < part->nstaves(); ++s) {
        const Staff* staff = part->staff(s);
        if (staff && measure->measureRepeatNumMeasures(staff->idx()) != numMeasures) {
            LOGW() << "Measure repeat differs between staves of a part; exporting the first staff's.";
            break;
        }
    }

    // The group is declared on its first measure; the rest are continuations.
    if (measure->measureRepeatCount(staffIdx) == 1) {
        mnxMeasure.ensure_measureRepeat(numMeasures);
    }
    return true;
}

//---------------------------------------------------------
//   createParts
//---------------------------------------------------------

bool MnxExporter::createParts()
{
    if (!m_score) {
        return false;
    }

    auto mnxParts = m_mnxDocument.parts();
    m_staffToPartStaff.clear();
    m_exportedStaves.clear();
    bool hasPart = false;

    for (Part* part : m_score->parts()) {
        bool hasTabStaff = false;
        const Measure* firstMeasure = m_score->firstMeasure();
        const Fraction tick = firstMeasure ? firstMeasure->tick() : Fraction(0, 1);
        for (staff_idx_t s = 0; s < part->nstaves(); ++s) {
            if (const Staff* staff = part->staff(s)) {
                if (staff->isTabStaff(tick)) {
                    hasTabStaff = true;
                    break;
                }
            }
        }
        if (hasTabStaff) {
            LOGI() << "Skipping tab part \"" << part->partName() << "\" in MNX export.";
            continue;
        }

        auto mnxPart = mnxParts.append();
        m_mnxDocument.assignId(mnxPart, getOrAssignEID(part).toStdString());
        hasPart = true;

        const String longName = part->longName();
        if (!longName.isEmpty()) {
            mnxPart.set_name(longName.toStdString());
        }

        const String shortName = part->shortName();
        if (!shortName.isEmpty()) {
            mnxPart.set_shortName(shortName.toStdString());
        }

        mnxPart.set_or_clear_staves(static_cast<int>(part->nstaves()));

        const Instrument* instrument = part->instrument();
        if (instrument) {
            const Interval transpose = instrument->transpose();
            if (!transpose.isZero()) {
                const Interval mnxTranspose(-transpose.diatonic, -transpose.chromatic);
                auto mnxTransposition = mnxPart.ensure_transposition(
                    mnx::Interval::make(mnxTranspose.diatonic, mnxTranspose.chromatic));
                const PreferSharpFlat prefer = part->preferSharpFlat();
                const int flipAt = toMnxKeyFifthsFlipValue(prefer, mnxTranspose);
                mnxTransposition.set_keyFifthsFlipAt(flipAt);
            }
            if (instrument->useDrumset()) {
                exportDrumsetKit(part, instrument, mnxPart);
            }
        }

        for (staff_idx_t s = 0; s < part->nstaves(); ++s) {
            if (const Staff* staff = part->staff(s)) {
                m_staffToPartStaff.emplace(staff->idx(),
                                           std::make_pair(mnxPart.calcArrayIndex(), static_cast<int>(s + 1)));
                m_exportedStaves.push_back(m_score->staff(staff->idx()));
            }
        }

        auto mnxMeasures = mnxPart.measures();
        for (const Measure* measure = m_score->firstMeasure(); measure; measure = measure->nextMeasure()) {
            auto mnxMeasure = mnxMeasures.append();

            appendClefsForMeasure(part, measure, mnxMeasure);
            appendStaffConfigsForMeasure(part, measure, mnxMeasure);
            // A measure repeat stands in for the measure's content, so the sequences stay
            // empty. Measure's constructor has already created them.
            if (exportMeasureRepeat(part, measure, mnxMeasure)) {
                continue;
            }
            createSequences(part, measure, mnxMeasure);
            exportTextAnnotations(part, measure, mnxMeasure);
            // the items below must come after createSequences.
            createArpeggios(part, measure, mnxMeasure);
        }
    }

    exportSpanners();

    if (!m_lyricLineIds.empty()) {
        auto mnxLyricsGlobal = mnxDocument().global().ensure_lyrics();
        /// @todo line metadata if MNX spec expands to include anything we can export.
        auto mnxLineOrder = mnxLyricsGlobal.lineOrder();
        for (const auto& lineId : m_lyricLineIds) {
            mnxLineOrder.push_back(lineId);
        }
    }

    std::sort(m_exportedStaves.begin(), m_exportedStaves.end(),
              [](const Staff* lhs, const Staff* rhs) {
        if (!lhs || !rhs) {
            return lhs != nullptr;
        }
        return lhs->idx() < rhs->idx();
    });

    return hasPart;
}
} // namespace mu::iex::mnxio
