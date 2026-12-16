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
// part for each instrument it plays. This file decides which instruments are the same MNX instrument,
// splits each MuseScore part's timeline into runs, and answers which MNX part holds the music at a
// given point.

#include "mnxexporter.h"

#include <algorithm>
#include <map>

#include "engraving/dom/chord.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/drumset.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/part.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/tremolotwochord.h"
#include "engraving/dom/tuplet.h"
#include "engraving/playback/playbacksetupdataresolver.h"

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
// score does save. Only horns and trumpets are listed. Any other change of sound is a change of
// instrument, such as B-flat to A clarinet, which the player makes by changing instruments.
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
//   mnxInstrumentSoundKey
//   the sound MuseScore plays an instrument with, as a string
//---------------------------------------------------------

std::string MnxExporter::mnxInstrumentSoundKey(const Instrument* instrument)
{
    IF_ASSERT_FAILED(instrument) {
        return {};
    }
    muse::mpe::PlaybackSetupData data;
    PlaybackSetupDataResolver().resolveSetupData(instrument, data);

    // Primary and Secondary come from a playback setting of the instrument, not from what it is.
    static const muse::String primary = muse::mpe::soundSubCategoryToString(muse::mpe::SoundSubCategory::Primary);
    static const muse::String secondary = muse::mpe::soundSubCategoryToString(muse::mpe::SoundSubCategory::Secondary);
    std::vector<std::string> subCategories;
    for (const muse::String& subCategory : data.subCategories) {
        if (subCategory != primary && subCategory != secondary) {
            subCategories.push_back(subCategory.toStdString());
        }
    }
    std::sort(subCategories.begin(), subCategories.end());

    std::string result = muse::mpe::soundCategoryToString(data.category).toStdString() + "." + data.id.toStdString();
    for (size_t i = 0; i < subCategories.size(); ++i) {
        result += (i == 0 ? "." : ":") + subCategories[i];
    }
    return result;
}

//---------------------------------------------------------
//   mnxInstrumentKey
//---------------------------------------------------------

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
        key.identity = "sound:" + mnxInstrumentSoundKey(instrument);
    }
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

std::string MnxExporter::splitPartId(const Part* part, const Fraction& tick, size_t ordinal)
{
    // The part's first instrument keeps the part's id, so a part that never changes instruments is
    // exported as before. A later instrument takes the id of the instrument change that brings it in.
    const std::string partId = getOrAssignEID(const_cast<Part*>(part)).toStdString();
    if (ordinal == 0) {
        return partId;
    }
    if (const InstrumentChange* change = findInstrumentChange(part, tick)) {
        return getOrAssignEID(const_cast<InstrumentChange*>(change)).toStdString();
    }
    return partId + "-" + std::to_string(ordinal + 1);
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

    // The instrument in effect at each point where it changes. The first instrument is often keyed
    // before the score starts.
    std::map<Fraction, const Instrument*> changes;
    for (const auto& [tick, instrument] : part->instruments()) {
        if (!instrument) {
            continue;
        }
        const Fraction at = std::max(Fraction::fromTicks(tick), scoreStart);
        if (at >= scoreEnd) {
            continue;
        }
        changes[at] = instrument;
    }
    if (changes.empty()) {
        changes[scoreStart] = part->instrument(scoreStart);
    }

    std::vector<SplitPart>& splitParts = m_splitParts[part];
    std::vector<InstrumentRun>& runs = m_partRuns[part];
    splitParts.clear();
    runs.clear();

    for (auto it = changes.begin(); it != changes.end(); ++it) {
        const Fraction from = it->first;
        const Fraction to = std::next(it) == changes.end() ? scoreEnd : std::next(it)->first;
        const Instrument* instrument = it->second;
        const MnxInstrumentKey key = mnxInstrumentKey(part, instrument, from);

        // An instrument that comes back returns to the MNX part it already has.
        auto splitIt = std::find_if(splitParts.begin(), splitParts.end(), [&](const SplitPart& split) {
            return split.key == key;
        });
        if (splitIt == splitParts.end()) {
            SplitPart split;
            split.key = key;
            split.instrument = instrument;
            split.firstTick = from;
            splitParts.push_back(std::move(split));
            splitIt = std::prev(splitParts.end());
        } else if (instrument->transpose() != splitIt->instrument->transpose()) {
            /// @todo Export the change of transposition once MNX can express a transposition that changes within a part.
            /// Write it per part-measure in createPartMeasures, comparing with the transposition last written to the
            /// MNX part (as appendStaffConfigsForMeasure does), and drop this check.
            LOGI() << "Instrument \"" << instrument->trackName() << "\" at tick " << from.ticks()
                   << " changes the transposition of an MNX part; MNX cannot express that yet, so the part keeps its first transposition.";
        }

        const size_t split = static_cast<size_t>(std::distance(splitParts.begin(), splitIt));
        if (!runs.empty() && runs.back().split == split && runs.back().range.to == from) {
            runs.back().range.to = to; // the same MNX instrument continues
        } else {
            runs.push_back({ { from, to }, split, instrument });
        }
    }

    for (const InstrumentRun& run : runs) {
        splitParts[run.split].ranges.push_back(run.range);
        if (run.range.from != scoreStart) {
            const Measure* measure = m_score->tick2measure(run.range.from);
            if (measure && measure->tick() != run.range.from) {
                LOGI() << "Instrument change inside a measure at tick " << run.range.from.ticks()
                       << "; the MNX parts split the measure there.";
            }
        }
    }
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
//   mnxPartStavesFor
//---------------------------------------------------------

std::vector<std::pair<size_t, int> > MnxExporter::mnxPartStavesFor(staff_idx_t staffIdx) const
{
    std::vector<std::pair<size_t, int> > result;
    const Staff* staff = m_score->staff(staffIdx);
    if (!staff || !staff->part()) {
        return result;
    }
    const auto it = m_splitParts.find(staff->part());
    if (it == m_splitParts.end()) {
        return result;
    }
    for (const SplitPart& split : it->second) {
        if (split.mnxPartIdx) {
            result.emplace_back(split.mnxPartIdx.value(), static_cast<int>(staff->rstaff()) + 1);
        }
    }
    return result;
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
//   mnxPartIdxForChordRest
//---------------------------------------------------------

std::optional<size_t> MnxExporter::mnxPartIdxForChordRest(const ChordRest* cr) const
{
    if (!cr || !cr->part()) {
        return std::nullopt;
    }
    return mnxPartIdxAt(cr->part(), ownerTick(cr));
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
