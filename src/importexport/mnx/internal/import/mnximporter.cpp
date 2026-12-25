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
#include <array>
#include <exception>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "mnximporter.h"
#include "internal/shared/mnxstaffconfig.h"
#include "internal/shared/mnxtypesconv.h"

#include "engraving/dom/barline.h"
#include "engraving/dom/breath.h"
#include "engraving/dom/bracketitem.h"
#include "engraving/dom/clef.h"
#include "engraving/dom/drumset.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/jump.h"
#include "engraving/dom/keysig.h"
#include "engraving/dom/marker.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/part.h"
#include "engraving/dom/pitchspelling.h"
#include "engraving/dom/score.h"
#include "engraving/dom/sig.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/stafftypechange.h"
#include "engraving/dom/tempotext.h"
#include "engraving/dom/timesig.h"
#include "engraving/dom/volta.h"
#include "engraving/editing/editstaffbrackets.h"
#include "engraving/editing/transaction/transaction.h"

#include "engraving/types/symnames.h"

using namespace mu::engraving;

namespace mu::iex::mnxio {
namespace {
int tickSpanFrom(int lines)
{
    return BARLINE_SPAN_TICK1_FROM + (lines == 0 ? BARLINE_SPAN_1LINESTAFF_FROM : 0);
}

int tickSpanTo(int lines)
{
    return (lines == 0 ? BARLINE_SPAN_1LINESTAFF_FROM : (2 * -lines)) + 1;
}

int mensurStricheSpanFrom(int lines)
{
    return lines == 0 ? BARLINE_SPAN_1LINESTAFF_TO : 2 * lines;
}

int mensurStricheFinalSpanTo(int lines)
{
    // For 1-line staves, spanTo=0 triggers special full-height rendering.
    // Use matching from/to to collapse the final mensurstrich barline to zero height.
    return lines == 0 ? BARLINE_SPAN_1LINESTAFF_TO : 0;
}
} // namespace

//---------------------------------------------------------
//   createDrumset
//   Build a MuseScore Drumset from an MNX part kit definition.
//---------------------------------------------------------

//---------------------------------------------------------
//   isMeasureStart
//   Whether an optional MNX position is the start of its measure.
//---------------------------------------------------------

static bool isMeasureStart(const std::optional<mnx::RhythmicPosition>& position)
{
    return !position || toMuseScoreFraction(position->fraction()).isZero();
}

static Drumset* createDrumset(const mnx::Part& mnxPart, const mnx::Document& doc,
                              const std::optional<mnx::StaffConfig>& staffConfig,
                              std::map<std::pair<size_t, std::string>, int>& kitComponentToMidi)
{
    if (!mnxPart.kit()) {
        return nullptr;
    }

    Drumset* drumset = new Drumset();
    Drumset* defaultDrumset = mu::engraving::smDrumset;
    for (int i = 0; i < DRUM_INSTRUMENTS; ++i) {
        drumset->drum(i) = DrumInstrument(String(), NoteHeadGroup::HEAD_INVALID, 0, DirectionV::AUTO);
    }

    const auto sounds = doc.global().sounds();
    const StaffType* percStaffType = StaffType::preset(StaffTypes::PERC_DEFAULT);
    // MuseScore's default drumset is laid out for a 5-line staff, so fallback pitches are looked
    // up against that staff. The kit's own lines follow the staff the part has when it is first played.
    const int defaultMiddleLine = percStaffType ? percStaffType->middleLine() : 4;
    int middleLine = defaultMiddleLine;
    if (percStaffType && staffConfig) {
        StaffType kitStaffType = *percStaffType;
        MnxStaffConfigState::fromMnx(staffConfig.value()).applyTo(kitStaffType);
        middleLine = kitStaffType.middleLine();
    }
    const size_t partIdx = mnxPart.calcArrayIndex();
    const auto kit = mnxPart.kit().value();
    struct KitEntry {
        std::string id;
        mnx::part::KitComponent component;
        int midiPitch = -1;
    };
    std::vector<KitEntry> kitEntries;
    kitEntries.reserve(kit.size());
    for (const auto& [kitId, kitComponent] : kit) {
        kitEntries.push_back({ kitId, kitComponent, -1 });
    }

    std::array<bool, DRUM_INSTRUMENTS> usedPitches {};
    const auto findFallbackPitch = [&usedPitches]() -> int {
        for (int pitch = 0; pitch < DRUM_INSTRUMENTS; ++pitch) {
            if (!usedPitches[pitch]) {
                return pitch;
            }
        }
        return -1;
    };
    for (auto& entry : kitEntries) {
        if (entry.component.sound() && sounds && sounds->contains(entry.component.sound().value())) {
            const auto sound = sounds->at(entry.component.sound().value());
            if (const auto midiNumber = sound.midiNumber()) {
                entry.midiPitch = static_cast<int>(midiNumber.value());
            }
        }

        if (pitchIsValid(entry.midiPitch)) {
            usedPitches[entry.midiPitch] = true;
        }
    }

    for (auto& entry : kitEntries) {
        if (pitchIsValid(entry.midiPitch)) {
            continue;
        }
        int fallbackPitch = defaultDrumset
                            ? defaultDrumset->defaultPitchForLine(defaultMiddleLine - entry.component.staffPosition())
                            : -1;
        if (!pitchIsValid(fallbackPitch) || usedPitches[fallbackPitch]) {
            fallbackPitch = findFallbackPitch();
        }
        if (!pitchIsValid(fallbackPitch)) {
            LOGW() << "Kit component \"" << entry.id << "\" lacks a valid MIDI pitch and no fallback is available.";
            continue;
        }
        entry.midiPitch = fallbackPitch;
        usedPitches[fallbackPitch] = true;
        LOGW() << "Kit component \"" << entry.id << "\" lacks a valid MIDI pitch. Using fallback pitch "
               << fallbackPitch << ".";
    }

    for (const auto& entry : kitEntries) {
        if (!pitchIsValid(entry.midiPitch)) {
            continue;
        }
        kitComponentToMidi[{ partIdx, entry.id }] = entry.midiPitch;

        const bool hasDefault = defaultDrumset && defaultDrumset->isValid(entry.midiPitch);
        NoteHeadGroup notehead = hasDefault ? defaultDrumset->noteHead(entry.midiPitch) : NoteHeadGroup::HEAD_NORMAL;
        if (const auto mnxNotehead = entry.component.notehead()) {
            notehead = toMuseScoreNoteHeadGroup(mnxNotehead->shape());
            if (const auto glyph = mnxNotehead->glyph()) {
                // A drumset has one group per instrument, so only the glyph's group is kept.
                if (const auto head = findMuseScoreNoteHead(glyph.value(), notehead, NoteHeadType::HEAD_QUARTER)) {
                    notehead = head->first;
                } else {
                    LOGI() << "Kit component \"" << entry.id << "\" notehead glyph \"" << glyph.value()
                           << "\" is not one MuseScore draws.";
                }
            }
        }
        DirectionV stemDirection = hasDefault ? defaultDrumset->stemDirection(entry.midiPitch) : DirectionV::AUTO;
        int voice = hasDefault ? defaultDrumset->voice(entry.midiPitch) : 0;
        String shortcut = hasDefault ? defaultDrumset->shortcut(entry.midiPitch) : String();

        String name;
        if (entry.component.name()) {
            name = String::fromStdString(entry.component.name().value());
        }
        if (name.isEmpty() && entry.component.sound() && sounds && sounds->contains(entry.component.sound().value())) {
            const auto sound = sounds->at(entry.component.sound().value());
            if (const auto soundName = sound.name()) {
                name = String::fromStdString(soundName.value());
            }
        }
        if (name.isEmpty()) {
            // MuseScore requires a note name
            name = String(u"Percussion note");
        }

        int line = middleLine - entry.component.staffPosition();
        drumset->drum(entry.midiPitch) = DrumInstrument(name, notehead, line, stemDirection, -1, -1, voice, shortcut);
        if (notehead == NoteHeadGroup::HEAD_CUSTOM && hasDefault) {
            for (int type = 0; type < static_cast<int>(NoteHeadType::HEAD_TYPES); ++type) {
                drumset->drum(entry.midiPitch).noteheads[type]
                    =defaultDrumset->noteHeads(entry.midiPitch, NoteHeadType(type));
            }
        }
    }

    return drumset;
}

//---------------------------------------------------------
//   loadInstrument
//   Populate a MuseScore Instrument from an MNX part definition.
//---------------------------------------------------------

static void loadInstrument(mnx::Document& doc, const Part* part, mnx::Part& mnxPart, Instrument* instrument,
                           const std::optional<mnx::StaffConfig>& staffConfig,
                           std::map<std::pair<size_t, std::string>, int>& kitComponentToMidi)
{
    // Initialize drumset
    if (mnxPart.kit().has_value()) {
        instrument->setUseDrumset(true);
        Drumset* drumset = createDrumset(mnxPart, doc, staffConfig, kitComponentToMidi);
        if (drumset) {
            instrument->setDrumset(drumset);
            instrument->channel(0)->setBank(128);
        }
    } else {
        instrument->setUseDrumset(false);
    }

    // Names. Export tells imported instruments apart by their track names.
    const String name = String::fromStdString(mnxPart.name_or(""));
    instrument->setTrackName(name);
    instrument->setLongName(name);
    instrument->setShortName(String::fromStdString(mnxPart.shortName_or("")));

    // Transposition
    // MNX transposition has opposite signs.
    if (const std::optional<mnx::part::PartTransposition> mnxTransp = mnxPart.transposition()) {
        instrument->setTranspose(Interval(-mnxTransp->interval().staffDistance(), -mnxTransp->interval().halfSteps()));
        const auto keyFifthsFlip = mnxTransp->keyFifthsFlipAt();
        const Interval mnxTranspose(mnxTransp->interval().staffDistance(), mnxTransp->interval().halfSteps());
        const int updatedFlipAt = toMnxKeyFifthsFlipValue(part->preferSharpFlat(), mnxTranspose);
        if (keyFifthsFlip && keyFifthsFlip.value() != updatedFlipAt) {
            LOGW() << "MNX keyFifthsFlipAt value (" << keyFifthsFlip.value()
                   << ") cannot be imported for part (" << name
                   << "). Using (" << updatedFlipAt << ") instead.";
        }
        auto mnxTransposition = mnxPart.ensure_transposition(mnxTransp->interval());
        mnxTransposition.set_keyFifthsFlipAt(updatedFlipAt);
    }
}

//---------------------------------------------------------
//   importPreferSharpFlat
//   Choose how a part spells its transposed keys.
//---------------------------------------------------------

// MuseScore has one setting for the part, but MNX has one for each instrument. The first one given counts.
static void importPreferSharpFlat(Part* part, const std::vector<mnx::Part>& mnxParts)
{
    bool isTransposing = false;
    std::optional<int> keyFifthsFlip;
    for (const mnx::Part& mnxPart : mnxParts) {
        if (const auto transposition = mnxPart.transposition()) {
            isTransposing = true;
            if (!keyFifthsFlip) {
                keyFifthsFlip = transposition->keyFifthsFlipAt();
            }
        }
    }
    if (isTransposing) {
        part->setPreferSharpFlat(toMuseScorePreferSharpFlat(keyFifthsFlip.value_or(0)));
    }
}

//---------------------------------------------------------
//   mnxPartStaffToStaffIdx
//   Map MNX part/staff numbers to MuseScore staff indices.
//---------------------------------------------------------

staff_idx_t MnxImporter::mnxPartStaffToStaffIdx(const mnx::Part& mnxPart, int staffNum)
{
    staff_idx_t idx = muse::value(m_mnxPartStaffToStaff,
                                  std::make_pair(mnxPart.calcArrayIndex(), staffNum),
                                  muse::nidx);
    IF_ASSERT_FAILED(idx != muse::nidx) {
        throw std::logic_error("Unmapped staff encountered");
    }
    return idx;
}

//---------------------------------------------------------
//   mnxLayoutStaffToStaffIdx
//   Resolve MNX layout staff sources to MuseScore staff indices.
//---------------------------------------------------------

staff_idx_t MnxImporter::mnxLayoutStaffToStaffIdx(const mnx::layout::Staff& mnxStaff)
{
    const auto sources = mnxStaff.sources();
    for (const auto& source : sources) {
        if (const auto part = mnxDocument().getEntityMap().tryGet<mnx::Part>(source.part())) {
            return mnxPartStaffToStaffIdx(part.value(), source.staff());
        } else {
            LOGE() << "Staff source points to invalid part\"" << source.part() << "\" " << source.pointer().to_string();
            LOGE() << source.dump(2);
        }
    }
    return muse::nidx;
}

//---------------------------------------------------------
//   mnxMeasureToMeasure
//   Convert an MNX measure index to a MuseScore Measure pointer.
//---------------------------------------------------------

Measure* MnxImporter::tryMnxMeasureToMeasure(const size_t mnxMeasIdx)
{
    const Fraction measTick = muse::value(m_mnxMeasToTick, mnxMeasIdx, { -1, 1 });
    if (measTick < Fraction(0, 1)) {
        return nullptr; // not mapped, e.g. an index past the last measure of the score
    }
    return m_score->tick2measure(measTick);
}

Measure* MnxImporter::mnxMeasureToMeasure(const size_t mnxMeasIdx)
{
    Fraction measTick = muse::value(m_mnxMeasToTick, mnxMeasIdx, { -1, 1 });
    IF_ASSERT_FAILED(measTick >= Fraction(0, 1)) {
        throw std::logic_error("MNX measure index " + std::to_string(mnxMeasIdx)
                               + " is not mapped.");
    }
    Measure* measure = m_score->tick2measure(measTick);
    IF_ASSERT_FAILED(measure) {
        throw std::logic_error("MNX measure index " + std::to_string(mnxMeasIdx)
                               + " has invalid tick " + measTick.toString().toStdString());
    }
    return measure;
}

//---------------------------------------------------------
//   mnxEventIdToCR
//   Look up a MuseScore ChordRest by MNX event id.
//---------------------------------------------------------

engraving::ChordRest* MnxImporter::mnxEventIdToCR(const std::string& eventId)
{
    const auto& docMapping = mnxDocument().getEntityMap();
    const auto event = docMapping.tryGet<mnx::sequence::Event>(eventId);
    if (!event.has_value()) {
        return nullptr;
    }
    return muse::value(m_mnxEventToCR, event->pointer().to_string());
}

//---------------------------------------------------------
//   mnxNoteIdToNote
//   Look up a MuseScore Note by MNX note id.
//---------------------------------------------------------

engraving::Note* MnxImporter::mnxNoteIdToNote(const std::string& noteId)
{
    const auto& docMapping = mnxDocument().getEntityMap();
    const auto note = docMapping.tryGet<mnx::sequence::NoteBase>(noteId);
    if (!note.has_value()) {
        return nullptr;
    }
    return muse::value(m_mnxNoteToNote, note->pointer().to_string());
}

//---------------------------------------------------------
//   setAndStyleProperty
//   Set a property and apply style flags respecting inheritance.
//---------------------------------------------------------

void MnxImporter::setAndStyleProperty(EngravingObject* e, Pid id, PropertyValue v)
{
    if (v.isValid()) {
        e->setProperty(id, v);
    }
    if (e->propertyFlags(id) == PropertyFlags::NOSTYLE) {
        return;
    }
    const bool canLeaveStyled = (e->getProperty(id) == e->propertyDefault(id));
    e->setPropertyFlags(id, canLeaveStyled ? PropertyFlags::STYLED : PropertyFlags::UNSTYLED);
}

//---------------------------------------------------------
//   mnxMeasurePosToTick
//   Convert an MNX measure-relative position to absolute tick.
//---------------------------------------------------------

Fraction MnxImporter::mnxMeasurePosToTick(const mnx::MeasureRhythmicPosition& measPos)
{
    const auto globalMeas = mnxDocument().getEntityMap().get<mnx::global::Measure>(measPos.measure());
    const size_t measIdx = globalMeas.calcArrayIndex();
    const Fraction measTick = muse::value(m_mnxMeasToTick, measIdx, Fraction(-1, 1));
    IF_ASSERT_FAILED(measTick.positive()) {
        throw std::logic_error("MNX global measure at " + std::to_string(measIdx) + " was not mapped.");
    }
    return measTick + toMuseScoreRTick(measPos.position());
}

//---------------------------------------------------------
//   importSettings
//   Import MNX score-level settings.
//---------------------------------------------------------

void MnxImporter::importSettings()
{
    /// @todo add settings as MNX adds them

    // MNX specifies that the barline of the last bar is a finale barline by default.
    // This appears always to be the case for MuseScore as well, so nothing needs to be done for this.
}

//---------------------------------------------------------
//   createStaff
//   Create a MuseScore staff that shows the same staff of each MNX part it plays from.
//---------------------------------------------------------

void MnxImporter::createStaff(ImportedPart& importedPart, int staffNum)
{
    Part* part = importedPart.part;
    Staff* staff = Factory::createStaff(part);
    if (part->instrument()->useDrumset() && !staff->isDrumStaff(Fraction(0, 1))) {
        /// @todo If MNX gains explicit staff type/line-count info, use it here.
        // A drum staff with no clef of its own shows ClefType::PERC. createClefs adds any other.
        staff->setStaffType(Fraction(0, 1), *StaffType::preset(StaffTypes::PERC_DEFAULT));
    }
    m_score->appendStaff(staff);
    for (const size_t mnxPartIdx : importedPart.mnxPartIndices) {
        if (staffNum <= mnxDocument().parts()[mnxPartIdx].staves()) {
            m_mnxPartStaffToStaff.emplace(std::make_pair(mnxPartIdx, staffNum), staff->idx());
        }
    }
}

//---------------------------------------------------------
//   PendingStaffTypeEdits
//   Staff settings that MuseScore keeps in the staff type, which can change only at a barline.
//   Both staff configs and clef visibility feed it, so each (measure index, staff) gets at most
//   one staff type change. Add a member to PendingStaffTypeEdit for any further staff type
//   setting MNX describes.
//---------------------------------------------------------

struct PendingStaffTypeEdit {
    std::optional<MnxStaffConfigState> config;
    std::optional<bool> showClef;
};

struct PendingStaffTypeEdits {
    std::map<std::pair<size_t, staff_idx_t>, PendingStaffTypeEdit> edits;
};

//---------------------------------------------------------
//   collectStaffTypeEdits
//   Gather the staff type changes MNX staff configs and clefs call for, by measure.
//---------------------------------------------------------

PendingStaffTypeEdits MnxImporter::collectStaffTypeEdits()
{
    PendingStaffTypeEdits result;
    const size_t measureCount = mnxDocument().global().measures().size();
    const auto& stateIndex = mnxDocument().getStateIndex();
    for (const ImportedPart& importedPart : m_importedParts) {
        for (const InstrumentRun& run : importedPart.runs) {
            const mnx::Part mnxPart = mnxDocument().parts()[run.mnxPartIdx];
            if (&run != &importedPart.runs.front()) {
                // The part's settings may have been made while another part was playing. Like any
                // others, they take effect at a barline.
                const size_t targetIndex = run.mnxFrom.measureIndex + (run.mnxFrom.elapsedTime == mnx::FractionValue(0) ? 0 : 1);
                if (targetIndex < measureCount && run.contains(m_mnxMeasToTick.at(targetIndex))) {
                    for (int staffNum = 1; staffNum <= mnxPart.staves(); ++staffNum) {
                        PendingStaffTypeEdit& edit = result.edits[{ targetIndex, mnxPartStaffToStaffIdx(mnxPart, staffNum) }];
                        const auto config = stateIndex.staffConfigAt(run.mnxPartIdx, staffNum, run.mnxFrom);
                        edit.config = config ? MnxStaffConfigState::fromMnx(config.value()) : MnxStaffConfigState();
                        const auto clef = stateIndex.clefAt(run.mnxPartIdx, staffNum, run.mnxFrom);
                        edit.showClef = !clef || !clef->hide();
                    }
                }
            }
            for (const mnx::part::Measure& partMeasure : mnxPart.measures()) {
                const size_t measureIndex = partMeasure.calcArrayIndex();
                const auto isInRun = [&](const std::optional<mnx::RhythmicPosition>& position) {
                    const Fraction rTick = position ? toMuseScoreFraction(position->fraction()) : Fraction(0, 1);
                    return run.contains(muse::value(m_mnxMeasToTick, measureIndex, m_scoreEndTick) + rTick);
                };
                if (const auto staffConfigs = partMeasure.staffConfigs()) {
                    for (const mnx::part::PositionedStaffConfig& staffConfig : staffConfigs.value()) {
                        if (!isInRun(staffConfig.position())) {
                            continue;
                        }
                        const staff_idx_t staffIdx = mnxPartStaffToStaffIdx(mnxPart, staffConfig.staff());
                        size_t targetIndex = measureIndex;
                        if (!isMeasureStart(staffConfig.position())) {
                            // MuseScore changes staff types only at a barline. Waiting for the next one
                            // leaves the music before the change on the staff it was written for.
                            ++targetIndex;
                            if (targetIndex >= measureCount) {
                                LOGW() << "Staff config at " << staffConfig.pointer().to_string()
                                       << " is not at the start of a measure and there is no following measure; it is skipped.";
                                continue;
                            }
                            if (!run.contains(m_mnxMeasToTick.at(targetIndex))) {
                                continue; // another instrument has taken over by then
                            }
                            LOGW() << "Staff config at " << staffConfig.pointer().to_string()
                                   << " is not at the start of a measure; it is applied at the start of the next measure.";
                        }
                        result.edits[{ targetIndex, staffIdx }].config = MnxStaffConfigState::fromMnx(staffConfig.config());
                    }
                }
                if (const auto mnxClefs = partMeasure.clefs()) {
                    for (const mnx::part::PositionedClef& mnxClef : mnxClefs.value()) {
                        // A clef within a measure cannot change the staff type; createClefs hides it instead.
                        if (isMeasureStart(mnxClef.position()) && isInRun(mnxClef.position())) {
                            const staff_idx_t staffIdx = mnxPartStaffToStaffIdx(mnxPart, mnxClef.staff());
                            result.edits[{ measureIndex, staffIdx }].showClef = !mnxClef.clef().hide();
                        }
                    }
                }
            }
        }
    }
    return result;
}

//---------------------------------------------------------
//   applyStaffTypeEdits
//   Apply the staff type changes collected for a measure. The first measure's are applied
//   to the staves directly, with no measure needed.
//---------------------------------------------------------

void MnxImporter::applyStaffTypeEdits(const PendingStaffTypeEdits& edits, Measure* measure, size_t measureIndex)
{
    const auto begin = edits.edits.lower_bound({ measureIndex, 0 });
    const auto end = edits.edits.lower_bound({ measureIndex + 1, 0 });
    for (auto it = begin; it != end; ++it) {
        const staff_idx_t staffIdx = it->first.second;
        const PendingStaffTypeEdit& edit = it->second;
        Staff* staff = m_score->staff(staffIdx);
        IF_ASSERT_FAILED(staff) {
            continue;
        }
        const Fraction tick = measure ? measure->tick() : Fraction(0, 1);
        const StaffType* current = staff->staffType(tick);
        IF_ASSERT_FAILED(current) {
            continue;
        }
        StaffType staffType = *current;
        if (edit.config) {
            edit.config->applyTo(staffType);
        }
        if (edit.showClef) {
            staffType.setGenClef(edit.showClef.value());
        }
        if (staffType == *current) {
            continue;
        }
        if (measureIndex == 0) {
            staff->setStaffType(tick, staffType);
            continue;
        }
        IF_ASSERT_FAILED(measure) {
            continue;
        }
        // Measure::add copies the template into the staff's type list and repoints the change at the copy.
        StaffTypeChange* staffTypeChange = Factory::createStaffTypeChange(measure);
        staffTypeChange->setOwnershipParent(measure);
        staffTypeChange->setTrack(staff2track(staffIdx));
        staffTypeChange->setStaffType(&staffType, false);
        measure->add(staffTypeChange);
    }
}

//---------------------------------------------------------
//   calcMeasureTicks
//   Calculate where each MNX measure starts. Instrument changes need this before the measures exist.
//---------------------------------------------------------

void MnxImporter::calcMeasureTicks()
{
    m_mnxMeasToTick.clear();
    m_scoreEndTick = Fraction(0, 1);
    Fraction currTimeSig(4, 4);
    for (const mnx::global::Measure& mnxMeasure : mnxDocument().global().measures()) {
        if (const auto mnxTimeSig = mnxMeasure.time()) {
            currTimeSig = toMuseScoreFraction(mnxTimeSig.value());
        }
        m_mnxMeasToTick.emplace(mnxMeasure.calcArrayIndex(), m_scoreEndTick);
        m_scoreEndTick += currTimeSig;
    }
}

//---------------------------------------------------------
//   importParts
//   Create MuseScore parts, instruments, and staves from MNX parts.
//---------------------------------------------------------

void MnxImporter::importParts()
{
    for (const mnx::PerformerPart& performerPart : mnxDocument().calcPerformerParts()) {
        Part* part = new Part(m_score);
        ImportedPart importedPart;
        importedPart.part = part;
        importedPart.runs = calcInstrumentRuns(performerPart);
        for (const mnx::Part& mnxPart : performerPart.parts) {
            importedPart.mnxPartIndices.push_back(mnxPart.calcArrayIndex());
        }

        std::vector<mnx::Part> playedParts;
        for (const InstrumentRun& run : importedPart.runs) {
            playedParts.push_back(mnxDocument().parts()[run.mnxPartIdx]);
        }
        importPreferSharpFlat(part, playedParts);

        for (const InstrumentRun& run : importedPart.runs) {
            if (m_instruments.count(run.mnxPartIdx) > 0) {
                continue; // an instrument that comes back
            }
            mnx::Part mnxPart = mnxDocument().parts()[run.mnxPartIdx];
            /// @todo a better way to find the instrument, perhaps by part name or else some future mnx enhancement
            const InstrumentTemplate* it = searchTemplate(mnxPart.kit() ? u"drumset" : u"piano");
            auto instrument = it ? std::make_shared<Instrument>(Instrument::fromTemplate(it)) : std::make_shared<Instrument>();
            const auto staffConfig = mnxDocument().getStateIndex().staffConfigAt(run.mnxPartIdx, 1, run.mnxFrom);
            loadInstrument(mnxDocument(), part, mnxPart, instrument.get(), staffConfig, m_mnxKitComponentToMidi);
            m_instruments.emplace(run.mnxPartIdx, std::move(instrument));
        }
        part->setInstrument(*m_instruments.at(importedPart.runs.front().mnxPartIdx));

        for (int staffNum = 1; staffNum <= performerPart.referencePart().staves(); staffNum++) {
            createStaff(importedPart, staffNum);
        }
        m_score->appendPart(part);

        for (const size_t mnxPartIdx : importedPart.mnxPartIndices) {
            m_mnxPartToImportedPart.emplace(mnxPartIdx, m_importedParts.size());
        }
        m_importedParts.push_back(std::move(importedPart));
    }
}

//---------------------------------------------------------
//   importBrackets
//   Import bracket and barline span information from MNX layouts.
//---------------------------------------------------------

void MnxImporter::importBrackets()
{
    m_groupBarlineOverrides.clear();

    auto fullScoreLayout = mnxDocument().findFullScoreLayout();
    if (!fullScoreLayout) {
        LOGI() << "Unable to find full score layout. Using default layout from parts.";
    }
    const auto layoutSpans = [&]() {
        if (fullScoreLayout) {
            if (const auto& layoutSpans = mnx::util::buildLayoutSpans(fullScoreLayout.value())) {
                return layoutSpans.value();
            }
            fullScoreLayout = std::nullopt;
        }
        return mnx::util::buildDefaultLayoutSpans(mnxDocument());
    }();

    std::optional<std::vector<mnx::layout::Staff> > layoutStaves;
    if (fullScoreLayout) {
        layoutStaves = mnx::util::flattenLayoutStaves(fullScoreLayout.value());
        IF_ASSERT_FAILED(layoutStaves) {
            LOGE() << "Layout staves for full score layout were invalid.";
            return;
        }
    }
    for (const auto& span : layoutSpans) {
        BracketType brt = toMuseScoreBracketType(span.symbol);
        if (brt == BracketType::NO_BRACKET && span.startIndex >= span.endIndex) {
            continue;
        }
        const staff_idx_t staffIdx = layoutStaves
                                     ? mnxLayoutStaffToStaffIdx(layoutStaves->at(span.startIndex))
                                     : static_cast<staff_idx_t>(span.startIndex);
        if (staffIdx == muse::nidx) {
            LOGE() << "Staff not found for span starting at " << span.startIndex
                   << " and ending at " << span.endIndex << ".";
            continue;
        }
        BracketItem* bi = Factory::createBracketItem(m_score->dummy());
        bi->setBracketType(brt);
        const int groupSpan = static_cast<int>(span.endIndex - span.startIndex + 1);
        bi->setBracketSpan(groupSpan);
        bi->setColumn(size_t(span.depth));
        EditStaffBrackets::addBracket(m_score, staffIdx, bi);
        if (groupSpan <= 1 || span.kind != mnx::util::LayoutSpan::Kind::Group) {
            continue;
        }
        const mnx::StaffGroupBarlineOverride groupOverride = span.barlineOverride;
        if (groupOverride == mnx::StaffGroupBarlineOverride::None) {
            continue;
        }
        const staff_idx_t endStaff = staffIdx + static_cast<staff_idx_t>(groupSpan - 1);
        if (endStaff >= m_score->nstaves()) {
            LOGE() << "Group span starting at staff " << staffIdx << " exceeds score staff count.";
            continue;
        }
        m_groupBarlineOverrides.push_back({
                staffIdx,
                endStaff,
                groupOverride,
            });
    }

    // Apply default staff barline connections using the same precedence as explicit barline import:
    // any Unified on the connection wins; otherwise the closest Mensurstrich applies.
    const staff_idx_t staffCount = m_score->nstaves();
    for (staff_idx_t idx = 0; idx + 1 < staffCount; ++idx) {
        bool localSpan = false;
        bool mensurStriche = false;
        size_t priority = static_cast<size_t>(staffCount) + 1;
        for (const auto& overrideSpan : m_groupBarlineOverrides) {
            if (idx < overrideSpan.startStaff || idx >= overrideSpan.endStaff) {
                continue;
            }
            if (overrideSpan.barlineOverride == mnx::StaffGroupBarlineOverride::Unified) {
                localSpan = true;
            }
            const size_t groupSize = static_cast<size_t>(overrideSpan.endStaff - overrideSpan.startStaff + 1);
            if (priority > groupSize) {
                mensurStriche = overrideSpan.barlineOverride == mnx::StaffGroupBarlineOverride::Mensurstrich;
                priority = groupSize;
            }
        }
        mensurStriche = mensurStriche && !localSpan;

        Staff* staff = m_score->staff(idx);
        if (localSpan || mensurStriche) {
            staff->setBarLineSpan(true);
            staff->setBarLineTo(0);
            if (mensurStriche) {
                const int lines = staff->lines(Fraction(0, 1)) - 1;
                staff->setBarLineFrom(mensurStricheSpanFrom(lines));
            } else {
                staff->setBarLineFrom(0);
            }
        } else {
            staff->setBarLineSpan(false);
            staff->setBarLineFrom(0);
            staff->setBarLineTo(0);
        }
    }

    // Hide trailing barline segment on final staff of standalone mensurstrich groups.
    for (const auto& overrideSpan : m_groupBarlineOverrides) {
        if (overrideSpan.barlineOverride != mnx::StaffGroupBarlineOverride::Mensurstrich) {
            continue;
        }
        Staff* finalStaff = m_score->staff(overrideSpan.endStaff);
        if (!finalStaff->barLineSpan()) {
            const int lines = finalStaff->lines(Fraction(0, 1)) - 1;
            finalStaff->setBarLineFrom(mensurStricheSpanFrom(lines));
            finalStaff->setBarLineTo(mensurStricheFinalSpanTo(lines));
        }
    }
}

//---------------------------------------------------------
//   createKeySigs
//   Create MuseScore key signatures for all staves at a measure.
//---------------------------------------------------------

void MnxImporter::createKeySigs(engraving::Measure* measure, int keyFifths)
{
    const Key concertKey = toMuseScoreKey(keyFifths);
    if (concertKey == Key::INVALID) {
        LOGE() << "invalid mnx key fifths " << keyFifths << " for measure " << measure->measureIndex();
        return;
    }
    for (staff_idx_t idx = 0; idx < m_score->nstaves(); idx++) {
        createKeySig(idx, measure, Fraction(0, 1), concertKey, false);
    }
}

//---------------------------------------------------------
//   createKeySig
//   Create the key signature of one staff, transposed for the instrument in effect.
//---------------------------------------------------------

void MnxImporter::createKeySig(staff_idx_t staffIdx, engraving::Measure* measure, const Fraction& rTick, Key concertKey,
                               bool forInstrumentChange)
{
    Staff* staff = m_score->staff(staffIdx);
    const Fraction tick = measure->tick() + rTick;
    KeySigEvent keySigEvent;
    keySigEvent.setConcertKey(concertKey);
    keySigEvent.setKey(concertKey);
    keySigEvent.setForInstrumentChange(forInstrumentChange);
    if (!score()->style().styleB(Sid::concertPitch)) {
        const mnx::Part mnxPart = mnxDocument().parts().at(mnxPartIdxAt(staffIdx, tick));
        if (const std::optional<mnx::part::PartTransposition>& partTransposition = mnxPart.transposition()) {
            const int keyFifths = static_cast<int>(concertKey);
            int transpFifths = partTransposition->calcTransposedKey(mnx::KeySignature::make(keyFifths)).fifths;
            const Key transpKey = toMuseScoreKey(transpFifths);
            if (transpKey != Key::INVALID) {
                keySigEvent.setKey(transpKey);
            } else {
                LOGW() << "invalid mnx transposed key fifths " << transpFifths << " at tick " << tick.ticks();
                // set the document to concert pitch and let MuseScore deal with it.
                m_score->style().set(Sid::concertPitch, true);
            }
        }
    }
    Segment* seg = measure->getSegmentR(SegmentType::KeySig, rTick);
    KeySig* ks = Factory::createKeySig(seg);
    ks->setKeySigEvent(keySigEvent);
    ks->setTrack(staff2track(staffIdx));
    seg->add(ks);
    staff->setKey(tick, ks->keySigEvent());
}

//---------------------------------------------------------
//   createTimeSig
//   Create MuseScore time signatures from MNX data.
//---------------------------------------------------------

void MnxImporter::createTimeSig(engraving::Measure* measure, const mnx::TimeSignature& timeSig)
{
    const Fraction sigFraction = toMuseScoreFraction(timeSig);
    // setSig is the only way in; TimeSig has no public setTimeSigType.
    const TimeSigType sigType = toMuseScoreTimeSigType(timeSig.display());
    for (track_idx_t trackIdx = 0; trackIdx < m_score->ntracks(); trackIdx += VOICES) {
        Segment* seg = measure->getSegmentR(SegmentType::TimeSig, Fraction(0, 1));
        TimeSig* ts = Factory::createTimeSig(seg);
        ts->setSig(sigFraction, sigType);
        ts->setTrack(trackIdx);
        seg->add(ts);
    }
}

//---------------------------------------------------------
//   setBarline
//   Create MuseScore barlines matching the MNX barline type.
//---------------------------------------------------------

void MnxImporter::setBarline(engraving::Measure* measure, const mnx::global::Barline& barline)
{
    const mnx::BarlineType mnxBlt = barline.type();
    BarLineType blt = toMuseScoreBarLineType(mnxBlt);
    Segment* bls = measure->getSegmentR(SegmentType::EndBarLine, measure->ticks());

    for (staff_idx_t idx = 0; idx < m_score->staves().size(); idx++) {
        bool localSpan = false;
        bool mensurStriche = false;
        bool mensurLast = false;
        size_t priority = m_score->nstaves() + 1;
        for (const auto& overrideSpan : m_groupBarlineOverrides) {
            if (idx < overrideSpan.startStaff || idx > overrideSpan.endStaff) {
                continue;
            }
            if (overrideSpan.barlineOverride == mnx::StaffGroupBarlineOverride::Unified) {
                localSpan = true;
            }
            const size_t groupSize = static_cast<size_t>(overrideSpan.endStaff - overrideSpan.startStaff + 1);
            if (priority > groupSize) {
                mensurStriche = overrideSpan.barlineOverride == mnx::StaffGroupBarlineOverride::Mensurstrich;
                mensurLast = mensurStriche && idx == overrideSpan.endStaff;
                priority = groupSize;
            }
        }
        const bool localTick = mnxBlt == mnx::BarlineType::Tick;
        const bool localShort = mnxBlt == mnx::BarlineType::Short;
        mensurStriche = mensurStriche && !localSpan && !localTick && !localShort;

        BarLine* bl = Factory::createBarLine(bls);
        bl->setTrack(staff2track(idx));
        bl->setVisible(mnxBlt != mnx::BarlineType::NoBarline);
        bl->setGenerated(false);
        bl->setBarLineType(blt);
        bl->setSpanStaff(!localTick && !localShort && (localSpan || mensurStriche));
        if (localTick) {
            int lines = bl->staff()->lines(bls->tick() - Fraction::eps()) - 1;
            bl->setSpanFrom(tickSpanFrom(lines));
            bl->setSpanTo(tickSpanTo(lines));
        } else if (localShort) {
            bl->setSpanFrom(BARLINE_SPAN_SHORT1_FROM);
            bl->setSpanTo(BARLINE_SPAN_SHORT1_TO);
        } else if (mensurStriche) {
            int lines = bl->staff()->lines(bls->tick() - Fraction::eps()) - 1;
            bl->setVisible(bl->visible() && !mensurLast);
            bl->setSpanFrom(mensurStricheSpanFrom(lines));
            bl->setSpanTo(0);
        } else {
            bl->setSpanFrom(0);
            bl->setSpanTo(0);
        }
        bls->add(bl);
    }
}

//---------------------------------------------------------
//   createVolta
//   Create MuseScore volta (ending) spanning measures.
//---------------------------------------------------------

void MnxImporter::createVolta(engraving::Measure* measure, const mnx::global::Ending& ending)
{
    constexpr track_idx_t voltaTrackIdx = 0; /// @todo more options as indicated by mnx spec.

    Measure* endMeasure = measure;
    for (int countdown = ending.duration() - 1; countdown > 0; countdown--) {
        Measure* next = endMeasure->nextMeasure();
        if (!next) {
            LOGW() << "Ending at " << ending.pointer().to_string() << " specifies non-existent end measure.";
            LOGW() << ending.dump(2);
        }
        endMeasure = next;
    }

    Volta* volta = Factory::createVolta(m_score->dummy());
    volta->setTrack(voltaTrackIdx);
    volta->setTick(measure->tick());
    volta->setTick2(endMeasure->endTick());
    volta->setVisible(true);
    if (const auto& numbers = ending.numbers()) {
        volta->setEndings(numbers->toStdVector());
        // use default MuseScore ending text format, based on observed defaults in 4.6.x
        String text;
        for (int number : *numbers) {
            if (!text.empty()) {
                text += u", ";
            }
            text += String(u"%1").arg(number);
        }
        text += u".";
        volta->setText(text);
    }
    volta->setVoltaType(ending.open() ? Volta::Type::OPEN : Volta::Type::CLOSED);
    m_score->addElement(volta);
}

//---------------------------------------------------------
//   createJumpOrMarker
//   MuseScore does not allow jumps or markers to be assigned to a measure location.
//   Passed in for completeness to the MNX spec but currently unused by engraving.
//---------------------------------------------------------

void MnxImporter::createJumpOrMarker(engraving::Measure* measure, const mnx::FractionValue&,
                                     std::variant<JumpType, MarkerType> type,
                                     const std::optional<std::string> glyphName)
{
    constexpr track_idx_t curTrackIdx = 0; /// @todo more options as offered by new versions of mnx spec.

    const ElementType elementType = std::holds_alternative<JumpType>(type)
                                    ? ElementType::JUMP
                                    : ElementType::MARKER;

    TextBase* item = toTextBase(Factory::createItem(elementType, measure));
    item->setTrack(curTrackIdx);

    std::visit([&](const auto& v) {
        using T = std::decay_t<decltype(v)>;

        if constexpr (std::is_same_v<T, JumpType>) {
            IF_ASSERT_FAILED(item->isJump()) {
                throw std::logic_error("Variant is JumpType but created item is not a Jump.");
            }
            IF_ASSERT_FAILED(v != JumpType::USER) {
                throw std::logic_error("JumpType USER not supported.");
            }
            toJump(item)->setJumpType(v);
        } else if constexpr (std::is_same_v<T, MarkerType>) {
            IF_ASSERT_FAILED(item->isMarker()) {
                throw std::logic_error("Variant is MarkerType but created item is not a Marker.");
            }
            toMarker(item)->setMarkerType(v);
            toMarker(item)->resetProperty(engraving::Pid::LABEL);
        } else {
            static_assert(!sizeof(T), "Unhandled std::variant alternative in createJumpOrMarker");
        }
    }, type);

    if (item->textStyleType() == TextStyleType::REPEAT_RIGHT) {
        // MuseScore should do this but doesn't, at least for Fine.
        item->setPosition(m_score->style().value(Sid::repeatRightPosition).value<AlignH>());
    }

    if (glyphName.has_value()) {
        if (SymNames::symIdByName(glyphName.value()) != SymId::noSym) {
            item->setXmlText(String(u"<sym>%1</sym>").arg(String::fromStdString(glyphName.value())));
        }
    }

    measure->add(item);
}

//---------------------------------------------------------
//   createTempoMark
//   Create MuseScore tempo text from an MNX tempo element.
//---------------------------------------------------------

void MnxImporter::createTempoMark(engraving::Measure* measure, const mnx::global::Tempo& tempo)
{
    /// @todo more options as offered by new versions of mnx spec.
    constexpr track_idx_t curTrackIdx = 0;

    Fraction rTick(0, 1);
    if (const auto& location = tempo.location()) {
        rTick = toMuseScoreFraction(location->fraction());
    }
    Segment* s = measure->getChordRestOrTimeTickSegment(measure->tick() + rTick);

    TempoText* item = Factory::createTempoText(s);
    item->setTrack(curTrackIdx);

    Fraction noteValueInQuarters = toMuseScoreFraction(tempo.value()) / Fraction(1, 4);
    const double bps = (noteValueInQuarters.toDouble() * tempo.bpm()) / 60.0;
    item->setTempo(bps);

    String tempoText = TempoText::duration2tempoTextString(toMuseScoreDuration(tempo.value()));
    tempoText += String(u" = %1").arg(tempo.bpm());
    item->setXmlText(tempoText);

    s->add(item);
}

//---------------------------------------------------------
//   importGlobalMeasures
//   Build MuseScore measures and global items from MNX global section.
//---------------------------------------------------------

void MnxImporter::importGlobalMeasures(const PendingStaffTypeEdits& staffTypeEdits)
{
    Fraction currTimeSig(4, 4);
    m_score->sigmap()->clear();
    m_score->sigmap()->add(0, currTimeSig);

    // pass 1 creates the measures as it goes
    int lastDisplayNum = 0;
    for (const mnx::global::Measure& mnxMeasure : mnxDocument().global().measures()) {
        const bool isFirst = mnxMeasure.calcArrayIndex() == 0;
        Measure* measure = Factory::createMeasure(m_score);
        Fraction tick(m_score->last() ? m_score->last()->endTick() : Fraction(0, 1));
        DO_ASSERT(tick == m_mnxMeasToTick.at(mnxMeasure.calcArrayIndex()));
        measure->setTick(tick);
        if (const std::optional<mnx::TimeSignature>& mnxTimeSig = mnxMeasure.time()) {
            Fraction thisTimeSig = toMuseScoreFraction(mnxTimeSig.value());
            if (!thisTimeSig.identical(currTimeSig)) {
                m_score->sigmap()->add(tick.ticks(), thisTimeSig);
                currTimeSig = thisTimeSig;
            }
            createTimeSig(measure, mnxTimeSig.value());
        }
        measure->setTimesig(currTimeSig);
        measure->setTicks(currTimeSig);
        if (!isFirst) {
            applyStaffTypeEdits(staffTypeEdits, measure, mnxMeasure.calcArrayIndex());
        }

        if (const std::optional<mnx::KeySignature>& keySig = mnxMeasure.key(); keySig || isFirst) {
            const int keyFifths = keySig ? keySig->fifths() : 0;
            createKeySigs(measure, keyFifths);
        }
        if (const std::optional<mnx::global::Barline>& barline = mnxMeasure.barline()) {
            setBarline(measure, barline.value());
        }
        if (mnxMeasure.repeatStart()) {
            measure->setRepeatStart(true);
        }
        if (const std::optional<mnx::global::RepeatEnd>& rpt = mnxMeasure.repeatEnd()) {
            measure->setRepeatEnd(true);
            if (const std::optional<int> nTimes = rpt->times()) {
                measure->setRepeatCount(nTimes.value());
            }
        }
        if (const std::optional<mnx::global::Fine>& fine = mnxMeasure.fine()) {
            createJumpOrMarker(measure, fine->location().fraction(), MarkerType::FINE);
        }
        if (const std::optional<mnx::global::Jump>& jump = mnxMeasure.jump()) {
            if (jump->type() == mnx::JumpType::ToCoda) {
                createJumpOrMarker(measure, jump->location().fraction(), MarkerType::TOCODA);
            } else {
                createJumpOrMarker(measure, jump->location().fraction(), toMuseScoreJumpType(jump->type()));
            }
        }
        if (const auto coda = mnxMeasure.coda()) {
            createJumpOrMarker(measure, coda->location().fraction(), MarkerType::CODA, coda->glyph());
        }
        if (const std::optional<mnx::global::Segno>& segno = mnxMeasure.segno()) {
            createJumpOrMarker(measure, segno->location().fraction(), MarkerType::SEGNO, segno->glyph());
        }
        if (const std::optional<mnx::Array<mnx::global::Tempo> >& tempos = mnxMeasure.tempos()) {
            for (const auto& tempo : tempos.value()) {
                createTempoMark(measure, tempo);
            }
        }
        if (const auto caesura = mnxMeasure.caesura()) {
            Segment* segment = measure->getSegmentR(SegmentType::Breath, measure->ticks());
            for (staff_idx_t staffIdx = 0; staffIdx < m_score->nstaves(); ++staffIdx) {
                Breath* breath = Factory::createBreath(segment);
                breath->setTrack(staff2track(staffIdx));
                breath->setSymId(toMuseScoreCaesuraSym(caesura->shape(), caesura->marks()));
                segment->add(breath);
            }
        }
        if (const std::optional<mnx::Fermata>& mnxFermata = mnxMeasure.fermata()) {
            Segment* const segment = measure->getSegmentR(SegmentType::EndBarLine, measure->ticks());
            addFermata(segment, mnxFermata.value(), 0);
        }

        /// @todo MNX currently offers no way to exclude a measure from having
        /// a measure number.
        int currDisplayNum = mnxMeasure.calcVisibleNumber();
        if (currDisplayNum != lastDisplayNum + 1) {
            measure->setMeasureNumberOffset(currDisplayNum - lastDisplayNum - 1);
        }
        lastDisplayNum = currDisplayNum;

        m_score->measures()->append(measure);
    }

    // pass 2 for items that require all measures to exist already
    for (const mnx::global::Measure& mnxMeasure : mnxDocument().global().measures()) {
        Measure* measure = mnxMeasureToMeasure(mnxMeasure.calcArrayIndex());
        if (const std::optional<mnx::global::Ending>& ending = mnxMeasure.ending()) {
            createVolta(measure, ending.value());
        }
    }
}

//---------------------------------------------------------
//   createClef
//   Create a clef on a staff within a measure.
//---------------------------------------------------------

void MnxImporter::createClef(ClefType clefType, bool hide, staff_idx_t staffIdx, engraving::Measure* measure, const Fraction& rTick)
{
    const bool isHeader = !measure->prevMeasure() && rTick.isZero();
    const bool isPercussionClef = clefType == ClefType::PERC || clefType == ClefType::PERC2;
    if (isHeader && isPercussionClef && m_score->staff(staffIdx)->clef(Fraction(0, 1)) == clefType) {
        // A kit part's instrument already opens its staff with this percussion clef, which
        // the export writes out. An explicit copy would make the round trip differ.
        return;
    }
    // MuseScore keeps a clef change at a barline at the end of the previous measure, as
    // MusicXML import places it. Before an end repeat it is drawn before the barline.
    Measure* prev = measure->prevMeasure();
    const bool atBarline = rTick.isZero() && prev;
    Segment* clefSeg = atBarline ? prev->getSegmentR(SegmentType::Clef, prev->ticks())
                       : measure->getSegmentR(isHeader ? SegmentType::HeaderClef : SegmentType::Clef, rTick);
    Clef* clef = Factory::createClef(clefSeg);
    clef->setTrack(staff2track(staffIdx));
    clef->setConcertClef(clefType);
    clef->setTransposingClef(clefType);
    clef->setGenerated(false);
    if (atBarline && prev->repeatEnd()) {
        clef->setClefToBarlinePosition(ClefToBarlinePosition::BEFORE);
    }
    if (rTick.isNotZero() && hide) {
        // A clef at a barline is hidden through the staff type (see collectStaffTypeEdits),
        // which also removes its space. Within a measure only the glyph can be hidden.
        LOGI() << "Hidden clef at tick " << (measure->tick() + rTick).ticks()
               << " is within a measure; it is made invisible but keeps its space.";
        clef->setVisible(false);
    }
    clefSeg->add(clef);
}

//---------------------------------------------------------
//   createClefs
//   Import clefs for a part's staves within a measure.
//---------------------------------------------------------

void MnxImporter::createClefs(const mnx::Part& mnxPart, const mnx::Array<mnx::part::PositionedClef>& mnxClefs,
                              engraving::Measure* measure)
{
    /// @todo honor MNX clef glyphs other than the percussion clefs if MuseScore ever allows it.
    for (const mnx::part::PositionedClef& mnxClef : mnxClefs) {
        staff_idx_t staffIdx = mnxPartStaffToStaffIdx(mnxPart, mnxClef.staff());
        Fraction rTick{};
        if (const std::optional<mnx::RhythmicPosition>& position = mnxClef.position()) {
            rTick = toMuseScoreFraction(position->fraction()).reduced();
        }
        if (!instrumentRunAt(mnxPart, measure->tick() + rTick)) {
            continue; // createInstrumentChangeClefs uses it if it is still in effect when the part is played
        }
        ClefType clefType = toMuseScoreClefType(mnxClef.clef());
        if (clefType != ClefType::INVALID) {
            createClef(clefType, mnxClef.clef().hide(), staffIdx, measure, rTick);
        } else {
            LOGE() << "Unsupported clef encountered at " << mnxClef.pointer().to_string();
        }
    }
}

//---------------------------------------------------------
//   importMnx
//   Main entry to import an MNX document into a MuseScore score.
//---------------------------------------------------------

void MnxImporter::importMnx(const mnx::DocumentIdIndex& ids)
{
    // Malformed input makes the lookup helpers throw, and NotationMnxReader catches that to
    // report a failed import. TransactionManager::transaction() runs endTransaction() only on
    // the normal path, and Transaction is a non-owning handle with no destructor, so an
    // exception escaping this callback would leave the score holding an open transaction.
    // Keep it inside, let the transaction close, then rethrow for the reader to handle.
    std::exception_ptr failure;
    m_score->transactionManager()->transaction(muse::TranslatableString::untranslatable("MNX import"), [&](Transaction&) {
        try {
            // Also builds the state index, which the sequence walker and calcTransposed require.
            auto policies = mnx::EntityMapPolicies();
            policies.ottavasRespectGraceTargets = false;    // MuseScore can't target grace notes with ottavas
            policies.ottavasRespectVoiceTargets = false;    // MuseScore can't target voices with ottavas
            m_mnxDocument.buildEntityMapFromIndex(ids, policies);
            if (const auto& support = m_mnxDocument.mnx().support()) {
                m_useBeams = support->useBeams();
                m_useAccidentalDisplay = support->useAccidentalDisplay();
            }
            calcMeasureTicks();
            importSettings();
            importParts();
            const PendingStaffTypeEdits staffTypeEdits = collectStaffTypeEdits();
            // Barline spans depend on staff lines, so the staff types the score opens with must be in place
            // before brackets and barlines are imported. importGlobalMeasures applies the rest as it creates
            // their measures.
            applyStaffTypeEdits(staffTypeEdits, nullptr, 0);
            importBrackets();
            importGlobalMeasures(staffTypeEdits);
            importInstrumentChanges();
            importPartMeasures();
        } catch (...) {
            failure = std::current_exception();
        }
    });

    if (failure) {
        std::rethrow_exception(failure);
    }
}
} // namespace mu::iex::mnxio
