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

// One MNX part per instrument.
//
// MNX gives a part one instrument, so a MuseScore part that changes instruments is exported as one MNX
// part for each instrument it plays, and an MNX performer says that one player plays them all and where
// the player changes. This file decides which instruments are the same MNX instrument, splits each
// MuseScore part's timeline into runs, and answers which MNX part holds the music at a given point.

#include "mnxexporter.h"

#include <algorithm>

#include "engraving/dom/chord.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/drumset.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/tremolotwochord.h"
#include "engraving/dom/tuplet.h"

#include "internal/shared/mnxtypesconv.h"
#include "log.h"

using namespace mu::engraving;

namespace mu::iex::mnxio {
//---------------------------------------------------------
//   MnxInstrumentKey
//---------------------------------------------------------

bool MnxInstrumentKey::operator==(const MnxInstrumentKey& other) const
{
    if (kind != other.kind || identity != other.identity) {
        return false;
    }
    /// @todo Once MNX can express a transposition that changes within a part, skip this comparison for the
    /// transposition families, so that a horn or trumpet stays in one MNX part. Then write the transposition per
    /// part-measure in createPartMeasures, comparing it with the one last written to the MNX part (as
    /// appendStaffConfigsForMeasure does).
    if (transpose != other.transpose) {
        return false;
    }
    if (kind != Kind::Percussion) {
        return true;
    }
    const Drumset* kit = kitInstrument ? kitInstrument->drumset() : nullptr;
    const Drumset* otherKit = other.kitInstrument ? other.kitInstrument->drumset() : nullptr;
    if (kit && otherKit) {
        return *kit == *otherKit;
    }
    return kit == otherKit;
}

//---------------------------------------------------------
//   mnxTranspositionFamilies
//   instruments whose transposition changes without the player changing instrument
//---------------------------------------------------------

// MuseScore keeps no record that two instruments differ only in transposition: the template's
// transposition trait is not saved in the score, its sound data tags the crooks of the horn as
// natural horns, and its MusicXML ids are inconsistent. So the instruments whose transposition can
// change while the player keeps the same instrument are listed by hand, by template id, which the
// score does save. Only horns and trumpets are listed. Any other change of template is a change of
// instrument, such as B-flat to A clarinet, which the player makes by changing instruments.
//
// MNX cannot yet change a part's transposition, so for now only family members with the same
// transposition share an MNX part (see MnxInstrumentKey::operator==).
const std::vector<std::pair<std::string_view, std::string_view> >& MnxExporter::mnxTranspositionFamilies()
{
    static const std::vector<std::pair<std::string_view, std::string_view> > families = {
        // Every crook of the horn, including the alto and basso crooks, and the Vienna horn (in F).
        { "horn", "horn" },
        { "c-horn", "horn" },
        { "d-horn", "horn" },
        { "eb-horn", "horn" },
        { "e-horn", "horn" },
        { "g-horn", "horn" },
        { "ab-horn", "horn" },
        { "a-horn", "horn" },
        { "c-horn-alto", "horn" },
        { "bb-horn-alto", "horn" },
        { "c-horn-bass", "horn" },
        { "bb-horn-basso", "horn" },
        { "vienna-horn", "horn" },

        { "trumpet", "trumpet" },
        { "bb-trumpet", "trumpet" },
        { "a-trumpet", "trumpet" },
        { "c-trumpet", "trumpet" },
        { "d-trumpet", "trumpet" },
        { "eb-trumpet", "trumpet" },
        { "e-trumpet", "trumpet" },
        { "f-trumpet", "trumpet" },

        { "piccolo-trumpet", "piccolo-trumpet" },
        { "bb-piccolo-trumpet", "piccolo-trumpet" },
        { "a-piccolo-trumpet", "piccolo-trumpet" },

        { "baroque-trumpet", "baroque-trumpet" },
        { "bb-baroque-trumpet", "baroque-trumpet" },
        { "c-baroque-trumpet", "baroque-trumpet" },
        { "d-baroque-trumpet", "baroque-trumpet" },
        { "eb-baroque-trumpet", "baroque-trumpet" },
        { "f-baroque-trumpet", "baroque-trumpet" },

        { "bass-trumpet", "bass-trumpet" },
        { "bb-bass-trumpet", "bass-trumpet" },
        { "c-bass-trumpet", "bass-trumpet" },
        { "eb-bass-trumpet", "bass-trumpet" },
    };
    return families;
}

std::optional<std::string_view> MnxExporter::mnxTranspositionFamily(const muse::String& templateId)
{
    const std::string id = templateId.toStdString();
    for (const auto& [familyId, family] : mnxTranspositionFamilies()) {
        if (familyId == id) {
            return family;
        }
    }
    return std::nullopt;
}

//---------------------------------------------------------
//   mnxInstrumentKey
//---------------------------------------------------------

// MNX has no sound ids, so the key uses only what tells instruments apart both in a score made in
// MuseScore and in one imported from MNX. In the first, the template id does. In the second, every
// instrument has the same template, and the track name, which import takes from the MNX part, does. The
// names shown in the score are not used, because users edit them: in "Flute 2", "Piccolo", "Flute", the
// flute comes back.
MnxInstrumentKey MnxExporter::mnxInstrumentKey(const Part* part, const Instrument* instrument, const Fraction& tick)
{
    MnxInstrumentKey key;
    IF_ASSERT_FAILED(part && instrument) {
        return key;
    }

    if (instrument->useDrumset()) {
        key.kind = MnxInstrumentKey::Kind::Percussion;
        key.kitInstrument = instrument;
    } else {
        // Tablature is a staff type in MuseScore, not part of the instrument, so it is read from the
        // staves where the instrument starts.
        for (const Staff* staff : part->staves()) {
            if (staff && staff->isTabStaff(tick)) {
                key.kind = MnxInstrumentKey::Kind::Tab;
                break;
            }
        }
    }

    if (const auto family = mnxTranspositionFamily(instrument->id())) {
        key.identity = "family:" + std::string(family.value());
    } else {
        key.identity = "id:" + instrument->id().toStdString() + "/" + instrument->trackName().toStdString();
    }
    key.transpose = instrument->transpose();
    return key;
}

//---------------------------------------------------------
//   findInstrumentChange
//---------------------------------------------------------

const InstrumentChange* MnxExporter::findInstrumentChange(const Part* part, const Fraction& tick) const
{
    const Measure* measure = m_score->tick2measure(tick);
    if (!measure) {
        return nullptr;
    }
    const TrackRange tracks = part->trackRange();
    for (const Segment* segment = measure->first(SegmentType::ChordRest); segment;
         segment = segment->next(SegmentType::ChordRest)) {
        if (segment->tick() != tick) {
            continue;
        }
        for (const EngravingItem* annotation : segment->annotations()) {
            if (annotation && annotation->isInstrumentChange() && annotation->track() >= tracks.startTrack
                && annotation->track() < tracks.endTrack) {
                return toInstrumentChange(annotation);
            }
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   splitPartId
//---------------------------------------------------------

std::string MnxExporter::splitPartId(const Part* part, const SplitPart& split, size_t ordinal)
{
    // The part's first instrument takes the part's id. A later instrument takes the id of the instrument
    // change that brings it in.
    const std::string partId = getOrAssignEID(const_cast<Part*>(part)).toStdString();
    if (ordinal == 0) {
        return partId;
    }
    if (split.change) {
        return getOrAssignEID(const_cast<InstrumentChange*>(split.change)).toStdString();
    }
    return partId + "-" + std::to_string(ordinal + 1);
}

//---------------------------------------------------------
//   instrumentChangeTick
//---------------------------------------------------------

// In MNX, a performer's parts may overlap in any way, but a performer whose parts overlap cannot have
// instrumentChanges. We want instrumentChanges wherever possible, because import needs them to make one
// part again. So this function moves a change, if it can, to where the parts do not overlap.
//
// A held note, tuplet or tremolo cannot be split between two MNX parts, whether it holds notes or only
// rests. One that crosses the change stays whole in the outgoing part, so the change moves to its end.
// A chord whose notes are all tied from before the change stays there too (see mnxPartTick), so the
// change moves to the end of the tie chain, even past a barline. A measure repeat stays in the MNX part
// that holds the measures it repeats, so a change at or inside a repeat, or inside the measures it
// repeats, moves to the end of the repeat.
//
// A chord that starts at or after the change must stay in the incoming part, because moving it would
// change the instrument it sounds on. Rests do not sound, so they may move into the outgoing part. When
// keeping a unit whole would carry the change past the start of such a chord, the result depends on
// what the unit holds:
// - A unit with notes, or a tie chain, cannot be cut. The parts overlap wherever the change goes, so this
//   function returns nullopt and the performer is written without instrumentChanges.
// - A tuplet of only rests is dropped instead, because the instrumentChanges matter more. The change
//   stops before it, and import skips the tuplet.
// A chord that starts exactly where a unit ends is not an overlap.
std::optional<Fraction> MnxExporter::instrumentChangeTick(const Part* part, const Fraction& tick) const
{
    const Measure* measure = m_score->tick2measure(tick);
    const Staff* firstStaff = part->staff(0);
    IF_ASSERT_FAILED(measure && firstStaff) {
        return tick;
    }

    const staff_idx_t firstStaffIdx = firstStaff->idx();
    Fraction afterRepeats = tick;
    for (const Measure* repeatStart = m_score->firstMeasure(); repeatStart; repeatStart = repeatStart->nextMeasure()) {
        if (!repeatStart->isMeasureRepeatGroup(firstStaffIdx) || repeatStart->measureRepeatCount(firstStaffIdx) != 1) {
            continue;
        }
        const Measure* source = repeatStart;
        for (int i = 0; i < repeatStart->measureRepeatNumMeasures(firstStaffIdx) && source->prevMeasure(); ++i) {
            source = source->prevMeasure();
        }
        const Measure* repeatEnd = repeatStart;
        while (repeatEnd->isMeasureRepeatGroupWithNextM(firstStaffIdx) && repeatEnd->nextMeasure()) {
            repeatEnd = repeatEnd->nextMeasure();
        }
        if (source->tick() < afterRepeats && afterRepeats < repeatEnd->endTick()) {
            afterRepeats = repeatEnd->endTick();
        }
    }
    if (afterRepeats != tick) {
        return afterRepeats;
    }
    Fraction heldUntil = tick; // the end of the units with notes that start, or are tied from, before the change
    std::vector<MnxTickRange> sounding; // the other units with notes
    std::vector<MnxTickRange> restTuplets; // the tuplets that have none
    const TrackRange tracks = part->trackRange();
    for (const Measure* scanned = measure; scanned; scanned = scanned->nextMeasure()) {
        bool heldToBarline = false;
        for (track_idx_t track = tracks.startTrack; track < tracks.endTrack; ++track) {
            std::vector<ChordRest*> chordRests;
            for (Segment* segment = scanned->first(SegmentType::ChordRest); segment;
                 segment = segment->next(SegmentType::ChordRest)) {
                if (EngravingItem* item = segment->element(track); item && item->isChordRest()) {
                    chordRests.push_back(toChordRest(item));
                }
            }
            for (const SequenceUnit& unit : sequenceUnits(chordRests)) {
                const auto& crs = unit.chordRests;
                if (std::none_of(crs.begin(), crs.end(), [](const ChordRest* cr) { return cr->isChord(); })) {
                    if (crs.front()->tuplet()) {
                        restTuplets.push_back(unit.range);
                    }
                } else if (mnxPartTick(crs.front()) < tick) {
                    heldUntil = std::max(heldUntil, unit.range.to);
                    heldToBarline = heldToBarline || unit.range.to == scanned->endTick();
                } else {
                    sounding.push_back(unit.range);
                }
            }
        }
        // A unit that reaches the barline may be tied into the next measure.
        if (!heldToBarline) {
            break;
        }
    }

    const bool overlaps = std::any_of(sounding.begin(), sounding.end(), [&](const MnxTickRange& range) {
        return range.from < heldUntil;
    });
    if (overlaps) {
        return std::nullopt;
    }
    // The units with notes that cross the change, or carry on its tied notes, all end by heldUntil, so
    // they need one step. Tuplets of rests may then carry the change further, each past the next one its
    // end falls in. Rather than pass the start of a chord, the change stops, and the tuplet it falls in is
    // dropped.
    Fraction changeTick = heldUntil;
    while (true) {
        Fraction restsUntil = changeTick;
        for (const MnxTickRange& range : restTuplets) {
            if (range.from < changeTick && range.to > restsUntil) {
                restsUntil = range.to;
            }
        }
        const bool restsOverlap = std::any_of(sounding.begin(), sounding.end(), [&](const MnxTickRange& range) {
            return range.from >= changeTick && range.from < restsUntil;
        });
        if (restsUntil == changeTick || restsOverlap) {
            return changeTick;
        }
        changeTick = restsUntil;
    }
}

//---------------------------------------------------------
//   buildInstrumentRuns
//   split a part's timeline into runs, one per stretch of one MNX instrument
//---------------------------------------------------------

void MnxExporter::buildInstrumentRuns(const Part* part)
{
    const Measure* firstMeasure = m_score->firstMeasure();
    const Measure* lastMeasure = m_score->lastMeasure();
    IF_ASSERT_FAILED(firstMeasure && lastMeasure) {
        return;
    }
    const Fraction scoreStart = firstMeasure->tick();
    const Fraction scoreEnd = lastMeasure->endTick();

    // Where the part takes up each MNX instrument.
    struct Start {
        Fraction tick;
        const Instrument* instrument = nullptr;
        MnxInstrumentKey key;
        const InstrumentChange* change = nullptr;
    };
    std::vector<Start> starts;
    std::optional<MnxInstrumentKey> previousKey;

    for (const auto& [instrumentTick, instrument] : part->instruments()) {
        if (!instrument) {
            continue;
        }
        // The first instrument is often keyed before the score starts.
        const Fraction changeTick = std::max(Fraction::fromTicks(instrumentTick), scoreStart);
        if (changeTick >= scoreEnd) {
            continue;
        }
        const MnxInstrumentKey key = mnxInstrumentKey(part, instrument, changeTick);
        if (previousKey && previousKey.value() == key) {
            continue; // the same MNX instrument continues
        }
        previousKey = key;

        Fraction tick = changeTick;
        if (changeTick > scoreStart) {
            if (const auto effectiveTick = instrumentChangeTick(part, changeTick)) {
                tick = effectiveTick.value();
                if (tick != changeTick) {
                    LOGI() << "Instrument change at tick " << changeTick.ticks() << " takes effect at tick " << tick.ticks()
                           << " in MNX, where the music held across it ends.";
                }
            } else {
                LOGI() << "Two instruments of part \"" << part->partName() << "\" sound together at tick " << changeTick.ticks()
                       << "; its performer is exported without instrument changes.";
                m_overlappingParts.insert(part);
            }
        }
        // An instrument whose change waited until the next one never plays.
        while (!starts.empty() && starts.back().tick >= tick) {
            starts.pop_back();
        }
        if (tick >= scoreEnd || (!starts.empty() && starts.back().key == key)) {
            continue;
        }
        starts.push_back({ tick, instrument, key, findInstrumentChange(part, changeTick) });
    }
    if (starts.empty()) {
        const Instrument* instrument = part->instrument(scoreStart);
        starts.push_back({ scoreStart, instrument, mnxInstrumentKey(part, instrument, scoreStart), nullptr });
    }

    std::vector<SplitPart>& splitParts = m_splitParts[part];
    std::vector<InstrumentRun>& runs = m_partRuns[part];
    splitParts.clear();
    runs.clear();

    for (auto it = starts.begin(); it != starts.end(); ++it) {
        const Fraction to = std::next(it) == starts.end() ? scoreEnd : std::next(it)->tick;
        // An instrument that comes back returns to the MNX part it already has.
        auto splitIt = std::find_if(splitParts.begin(), splitParts.end(), [&](const SplitPart& split) {
            return split.key == it->key;
        });
        if (splitIt == splitParts.end()) {
            SplitPart split;
            split.key = it->key;
            split.instrument = it->instrument;
            split.firstTick = it->tick;
            split.change = it->change;
            splitParts.push_back(std::move(split));
            splitIt = std::prev(splitParts.end());
        }
        const MnxTickRange range { it->tick, to };
        splitIt->ranges.push_back(range);
        runs.push_back({ range, static_cast<size_t>(std::distance(splitParts.begin(), splitIt)), it->change });
    }
}

//---------------------------------------------------------
//   createPerformer
//   say that one player plays all the MNX parts of a MuseScore part, and where the player changes
//---------------------------------------------------------

void MnxExporter::createPerformer(const Part* part)
{
    const auto splitsIt = m_splitParts.find(part);
    const auto runsIt = m_partRuns.find(part);
    IF_ASSERT_FAILED(splitsIt != m_splitParts.end() && runsIt != m_partRuns.end()) {
        return;
    }
    if (mnxPartIndicesFor(part).size() < 2) {
        return;
    }

    auto performer = m_mnxDocument.ensure_performers().append();
    if (!part->partName().isEmpty()) {
        performer.set_name(part->partName().toStdString());
    }
    for (const SplitPart& split : splitsIt->second) {
        if (split.mnxPartIdx) {
            performer.parts().push_back(split.id);
        }
    }
    if (instrumentsOverlap(part)) {
        return;
    }

    auto mnxChanges = performer.ensure_instrumentChanges();
    std::optional<size_t> current;
    for (const InstrumentRun& run : runsIt->second) {
        const SplitPart& split = splitsIt->second.at(run.split);
        if (!split.mnxPartIdx || current == run.split) {
            continue; // an instrument that is not exported leaves the one before it in effect
        }
        const Fraction tick = current ? run.range.from : m_score->firstMeasure()->tick();
        Measure* measure = m_score->tick2measure(tick);
        IF_ASSERT_FAILED(measure) {
            continue;
        }
        mnxChanges.append(split.id, mnx::MeasureRhythmicPosition::make(getOrAssignEID(measure).toStdString(),
                                                                       toMnxFractionValue(tick - measure->tick()).reduced()));
        current = run.split;
    }
}

//---------------------------------------------------------
//   mnxPartIndicesFor
//---------------------------------------------------------

std::vector<size_t> MnxExporter::mnxPartIndicesFor(const Part* part) const
{
    std::vector<size_t> result;
    const auto it = m_splitParts.find(part);
    if (it != m_splitParts.end()) {
        for (const SplitPart& split : it->second) {
            if (split.mnxPartIdx) {
                result.push_back(split.mnxPartIdx.value());
            }
        }
    }
    return result;
}

//---------------------------------------------------------
//   instrumentsOverlap
//---------------------------------------------------------

bool MnxExporter::instrumentsOverlap(const Part* part) const
{
    return m_overlappingParts.count(part) > 0;
}

//---------------------------------------------------------
//   instrumentEndTick
//---------------------------------------------------------

std::optional<Fraction> MnxExporter::instrumentEndTick(const Part* part, const Fraction& tick) const
{
    const auto it = m_partRuns.find(part);
    if (it == m_partRuns.end() || instrumentsOverlap(part) || mnxPartIndicesFor(part).size() < 2) {
        return std::nullopt;
    }
    for (const InstrumentRun& run : it->second) {
        if (run.range.contains(tick)) {
            return run.range.to;
        }
    }
    return std::nullopt;
}

//---------------------------------------------------------
//   mnxPartIdxAt
//---------------------------------------------------------

std::optional<size_t> MnxExporter::mnxPartIdxAt(const Part* part, const Fraction& tick) const
{
    const auto runsIt = m_partRuns.find(part);
    const auto splitsIt = m_splitParts.find(part);
    if (runsIt == m_partRuns.end() || runsIt->second.empty() || splitsIt == m_splitParts.end()) {
        return std::nullopt;
    }
    const std::vector<InstrumentRun>& runs = runsIt->second;
    const std::vector<SplitPart>& splits = splitsIt->second;
    // A point before the first run or after the last belongs to the nearest run.
    const InstrumentRun* found = &runs.back();
    if (tick < runs.front().range.from) {
        found = &runs.front();
    } else {
        for (const InstrumentRun& run : runs) {
            if (run.range.contains(tick)) {
                found = &run;
                break;
            }
        }
    }
    return found->split < splits.size() ? splits[found->split].mnxPartIdx : std::nullopt;
}

//---------------------------------------------------------
//   mnxPartStaffAt
//---------------------------------------------------------

std::optional<std::pair<size_t, int> > MnxExporter::mnxPartStaffAt(staff_idx_t staffIdx, const Fraction& tick) const
{
    const Staff* staff = m_score->staff(staffIdx);
    if (!staff || !staff->part()) {
        return std::nullopt;
    }
    const auto partIdx = mnxPartIdxAt(staff->part(), tick);
    if (!partIdx) {
        return std::nullopt;
    }
    return std::make_pair(partIdx.value(), static_cast<int>(staff->rstaff()) + 1);
}

//---------------------------------------------------------
//   scorePartFor
//---------------------------------------------------------

const Part* MnxExporter::scorePartFor(size_t mnxPartIdx) const
{
    for (const auto& [part, splits] : m_splitParts) {
        for (const SplitPart& split : splits) {
            if (split.mnxPartIdx == mnxPartIdx) {
                return part;
            }
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   ownerTick
//---------------------------------------------------------

Fraction MnxExporter::ownerTick(const ChordRest* cr)
{
    IF_ASSERT_FAILED(cr) {
        return Fraction(0, 1);
    }
    if (cr->isGrace()) {
        if (const EngravingObject* parent = cr->ownershipParent(); parent && parent->isChord()) {
            return ownerTick(toChord(parent));
        }
    }
    if (const Tuplet* tuplet = cr->tuplet()) {
        while (tuplet->tuplet()) {
            tuplet = tuplet->tuplet();
        }
        return tuplet->tick();
    }
    if (cr->isChord()) {
        if (const TremoloTwoChord* tremolo = toChord(cr)->tremoloTwoChord(); tremolo && tremolo->chord1()) {
            return tremolo->chord1()->tick();
        }
    }
    return cr->tick();
}

//---------------------------------------------------------
//   mnxPartTick
//---------------------------------------------------------

// MNX has no tie from one part to another, and MuseScore plays a tie chain on the instrument where it
// starts. So a unit whose first chord only carries on tied notes stays in their MNX part, whole: a tuplet
// or two-chord tremolo with all its chords, and a chord with its grace notes. A unit that starts with any
// new note stays where it is.
Fraction MnxExporter::mnxPartTick(const ChordRest* cr)
{
    IF_ASSERT_FAILED(cr) {
        return Fraction(0, 1);
    }
    if (cr->isGrace()) {
        if (const EngravingObject* parent = cr->ownershipParent(); parent && parent->isChord()) {
            return mnxPartTick(toChord(parent));
        }
    }
    const Fraction tick = ownerTick(cr);

    // The unit's first chord or rest.
    const ChordRest* first = cr;
    if (const Tuplet* tuplet = cr->tuplet()) {
        while (tuplet->tuplet()) {
            tuplet = tuplet->tuplet();
        }
        const DurationElement* element = tuplet->elements().empty() ? nullptr : tuplet->elements().front();
        while (element && element->isTuplet()) {
            const Tuplet* inner = toTuplet(element);
            element = inner->elements().empty() ? nullptr : inner->elements().front();
        }
        if (!element || !element->isChordRest()) {
            return tick;
        }
        first = toChordRest(element);
    } else if (cr->isChord()) {
        if (const TremoloTwoChord* tremolo = toChord(cr)->tremoloTwoChord(); tremolo&& tremolo->chord1()) {
            first = tremolo->chord1();
        }
    }

    if (!first->isChord()) {
        return tick;
    }
    const std::vector<Note*>& notes = toChord(first)->notes();
    const bool tiedOver = !notes.empty() && std::all_of(notes.begin(), notes.end(), [](const Note* note) {
        return note->tieBack() && note->tieBack()->startNote();
    });
    if (!tiedOver) {
        return tick;
    }
    const Chord* chainStart = notes.front()->firstTiedNote()->chord();
    return chainStart && chainStart != first && chainStart->tick() < first->tick() ? mnxPartTick(chainStart) : tick;
}

//---------------------------------------------------------
//   mnxPartIdxForChordRest
//---------------------------------------------------------

std::optional<size_t> MnxExporter::mnxPartIdxForChordRest(const ChordRest* cr) const
{
    if (!cr || !cr->part()) {
        return std::nullopt;
    }
    return mnxPartIdxAt(cr->part(), mnxPartTick(cr));
}

//---------------------------------------------------------
//   current MNX part
//---------------------------------------------------------

std::vector<MnxTickRange> MnxExporter::currentRangesIn(const Measure* measure) const
{
    std::vector<MnxTickRange> result;
    IF_ASSERT_FAILED(m_currentSplitPart && measure) {
        return result;
    }
    const Fraction from = measure->tick();
    const Fraction to = measure->endTick();
    for (const MnxTickRange& range : m_currentSplitPart->ranges) {
        const Fraction clippedFrom = std::max(range.from, from);
        const Fraction clippedTo = std::min(range.to, to);
        if (clippedFrom < clippedTo) {
            result.push_back({ clippedFrom, clippedTo });
        }
    }
    return result;
}

bool MnxExporter::isCurrentAt(const Fraction& tick) const
{
    IF_ASSERT_FAILED(m_currentSplitPart) {
        return false;
    }
    return std::any_of(m_currentSplitPart->ranges.begin(), m_currentSplitPart->ranges.end(),
                       [&](const MnxTickRange& range) { return range.contains(tick); });
}

bool MnxExporter::isCurrentChordRest(const ChordRest* cr) const
{
    IF_ASSERT_FAILED(m_currentSplitPart) {
        return false;
    }
    return cr && mnxPartIdxForChordRest(cr) == m_currentSplitPart->mnxPartIdx;
}
} // namespace mu::iex::mnxio
