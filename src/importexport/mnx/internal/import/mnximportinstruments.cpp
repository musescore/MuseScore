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
#include <algorithm>
#include <optional>
#include <variant>
#include <vector>

#include "mnximporter.h"
#include "internal/shared/mnxtypesconv.h"
#include "log.h"

#include "engraving/dom/chordrest.h"
#include "engraving/dom/durationtype.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/keysig.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/part.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/textbase.h"
#include "engraving/dom/tuplet.h"

using namespace mu::engraving;

// MNX gives a part one instrument. A player who changes instruments is a performer, who plays several
// parts and has a list of instrument changes that says when each is played. Such a performer becomes one
// MuseScore part with instrument changes, unless the full score layout gives each MNX part staves of its
// own. This file finds out which MNX part a MuseScore part plays from at a given point, and creates the
// instrument changes. The reverse is in mnxexportinstruments.cpp.

namespace mu::iex::mnxio {
//---------------------------------------------------------
//   calcInstrumentRuns
//   the stretches in which a MuseScore part plays from each of its MNX parts
//---------------------------------------------------------

std::vector<MnxImporter::InstrumentRun> MnxImporter::calcInstrumentRuns(const mnx::PerformerPart& performerPart) const
{
    std::vector<InstrumentRun> runs;
    const auto changes = performerPart.performer ? performerPart.performer->instrumentChanges() : std::nullopt;
    if (changes) {
        const auto& entityMap = mnxDocument().getEntityMap();
        for (const auto& change : changes.value()) {
            const auto mnxPart = entityMap.tryGet<mnx::Part>(change.part());
            const auto mnxMeasure = entityMap.tryGet<mnx::global::Measure>(change.location().measure());
            if (!mnxPart || !mnxMeasure) {
                LOGW() << "Skipping instrument change with an unknown part or measure at " << change.pointer().to_string();
                continue;
            }
            InstrumentRun run;
            run.mnxPartIdx = mnxPart->calcArrayIndex();
            const size_t measureIdx = mnxMeasure->calcArrayIndex();
            const mnx::FractionValue position = change.location().position().fraction();
            if (runs.empty()) {
                // The first one always starts the piece.
                if (measureIdx != 0 || position != mnx::FractionValue(0)) {
                    LOGW() << "The first instrument change is not at the beginning of the piece; treating it as if it were: "
                           << change.pointer().to_string();
                }
                run.from = Fraction(0, 1);
                run.mnxFrom = mnx::TimelinePosition::measureStart(0);
                runs.push_back(run);
                continue;
            }
            run.from = m_mnxMeasToTick.at(measureIdx) + toMuseScoreFraction(position);
            run.mnxFrom = mnx::TimelinePosition { measureIdx, position, std::nullopt };
            if (run.from <= runs.back().from || run.from >= m_scoreEndTick) {
                LOGW() << "Skipping instrument change that is out of order or past the end at " << change.pointer().to_string();
                continue;
            }
            if (run.mnxPartIdx == runs.back().mnxPartIdx) {
                continue;
            }
            runs.back().to = run.from;
            runs.push_back(run);
        }
    }
    if (runs.empty()) {
        InstrumentRun run;
        run.mnxPartIdx = performerPart.referencePart().calcArrayIndex();
        run.mnxFrom = mnx::TimelinePosition::measureStart(0);
        runs.push_back(run);
    }
    return runs;
}

//---------------------------------------------------------
//   importedPartFor
//---------------------------------------------------------

MnxImporter::ImportedPart& MnxImporter::importedPartFor(const mnx::Part& mnxPart)
{
    return m_importedParts.at(m_mnxPartToImportedPart.at(mnxPart.calcArrayIndex()));
}

//---------------------------------------------------------
//   isCombined
//   whether an MNX part shares its MuseScore part with others
//---------------------------------------------------------

bool MnxImporter::isCombined(const mnx::Part& mnxPart)
{
    return importedPartFor(mnxPart).mnxPartIndices.size() > 1;
}

//---------------------------------------------------------
//   instrumentRunAt
//---------------------------------------------------------

MnxImporter::InstrumentRun* MnxImporter::instrumentRunAt(const mnx::Part& mnxPart, const Fraction& tick)
{
    const size_t mnxPartIdx = mnxPart.calcArrayIndex();
    for (InstrumentRun& run : importedPartFor(mnxPart).runs) {
        if (run.mnxPartIdx == mnxPartIdx && run.contains(tick)) {
            return &run;
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   isPlaying
//   whether the performer plays an MNX part from start to end without a change
//---------------------------------------------------------

bool MnxImporter::isPlaying(const mnx::Part& mnxPart, const Fraction& start, const Fraction& end)
{
    const InstrumentRun* run = instrumentRunAt(mnxPart, start);
    return run && run->contains(start, end);
}

//---------------------------------------------------------
//   checkPlaying
//---------------------------------------------------------

bool MnxImporter::checkPlaying(const mnx::Part& mnxPart, const Fraction& tick, const mnx::Base& mnxItem)
{
    if (instrumentRunAt(mnxPart, tick)) {
        return true;
    }
    LOGW() << "Skipping an item where its performer plays another part: " << mnxItem.pointer().to_string();
    return false;
}

//---------------------------------------------------------
//   mnxPartIdxAt
//   the MNX part that a staff plays from at a tick
//---------------------------------------------------------

size_t MnxImporter::mnxPartIdxAt(staff_idx_t staffIdx, const Fraction& tick) const
{
    const Staff* staff = m_score->staff(staffIdx);
    for (const ImportedPart& importedPart : m_importedParts) {
        if (!staff || importedPart.part != staff->part()) {
            continue;
        }
        for (const InstrumentRun& run : importedPart.runs) {
            if (run.contains(tick)) {
                return run.mnxPartIdx;
            }
        }
    }
    throw std::logic_error("Staff " + std::to_string(staffIdx) + " is not mapped.");
}

//---------------------------------------------------------
//   importInstrumentChanges
//   Create the instrument changes of combined performers, once the measures and key signatures exist.
//---------------------------------------------------------

void MnxImporter::importInstrumentChanges()
{
    for (ImportedPart& importedPart : m_importedParts) {
        Part* part = importedPart.part;
        for (auto run = std::next(importedPart.runs.begin()); run != importedPart.runs.end(); ++run) {
            Measure* measure = m_score->tick2measure(run->from);
            IF_ASSERT_FAILED(measure) {
                continue;
            }
            const Fraction rTick = (run->from - measure->tick()).reduced();
            const Instrument& instrument = *m_instruments.at(run->mnxPartIdx);
            const Interval oldTranspose = part->instrument(run->from)->transpose();

            Segment* segment = measure->getSegmentR(SegmentType::ChordRest, rTick);
            InstrumentChange* change = Factory::createInstrumentChange(segment, instrument);
            change->setTrack(part->trackRange().startTrack);
            change->setInit(true);
            // MNX need not say anything in words at a change, so the text is hidden. If there is some,
            // createPositionedTexts puts it here and shows it.
            const String name = instrument.longName();
            change->setXmlText(TextBase::plainToXmlText(name.isEmpty() ? String(u"Instrument change") : name));
            change->setVisible(false);
            segment->add(change); // also gives the part its instrument
            run->textlessChange = change;

            // As InstrumentChange::setupInstrument does, show the new transposed key, unless there is a key
            // signature here already. Octaves do not change the key.
            if ((instrument.transpose().chromatic - oldTranspose.chromatic) % 12 == 0) {
                continue;
            }
            const Segment* keySegment = measure->findSegmentR(SegmentType::KeySig, rTick);
            for (const Staff* staff : part->staves()) {
                if (!keySegment || !keySegment->element(staff2track(staff->idx()))) {
                    createKeySig(staff->idx(), measure, rTick, staff->concertKey(run->from), true);
                }
            }
        }
    }
}

//---------------------------------------------------------
//   createInstrumentChangeClefs
//   Give each instrument that enters in a measure the clef it needs.
//---------------------------------------------------------

// An MNX part's clef may have been set long before the part is played, so the part's clef in effect is
// compared with the one the staff has from the instrument before it.
void MnxImporter::createInstrumentChangeClefs(const ImportedPart& importedPart, Measure* measure)
{
    for (auto run = std::next(importedPart.runs.begin()); run != importedPart.runs.end(); ++run) {
        if (run->from < measure->tick() || run->from >= measure->endTick()) {
            continue;
        }
        const mnx::Part mnxPart = mnxDocument().parts()[run->mnxPartIdx];
        for (int staffNum = 1; staffNum <= mnxPart.staves(); ++staffNum) {
            const staff_idx_t staffIdx = mnxPartStaffToStaffIdx(mnxPart, staffNum);
            const auto mnxClef = mnxDocument().getStateIndex().clefAt(run->mnxPartIdx, staffNum, run->mnxFrom);
            ClefType clefType = mnxPart.kit() ? ClefType::PERC : ClefType::G;
            if (mnxClef) {
                clefType = toMuseScoreClefType(mnxClef.value());
            }
            if (clefType != ClefType::INVALID && clefType != m_score->staff(staffIdx)->clef(run->from)) {
                createClef(clefType, mnxClef && mnxClef->hide(), staffIdx, measure, (run->from - measure->tick()).reduced());
            }
        }
    }
}

//---------------------------------------------------------
//   importCrossingRests
//---------------------------------------------------------

// Imports rests, including full-measure rests, that an instrument change falls within. Such a rest is skipped
// when its part's music is imported, because it lies partly where the performer plays another part. This runs
// after all the parts that play in the measure have been imported, so it can see what the other part put in
// the same voice:
// - if the other part left that voice empty, or put only spaces there, the entire rest is imported, and the
//   spaces are removed.
// - otherwise, rests are written for each stretch in which its own part is played and the voice holds only
//   spaces. A fermata goes on the last of them, and a full-measure rest's enclosure on the first. If an
//   earlier rest was imported in its entirety over the last such stretch, the fermata goes on that rest.
void MnxImporter::importCrossingRests(Measure* measure)
{
    // The spaces in a track between two ticks, or nullopt if anything else is there.
    const auto spacesIn = [&](track_idx_t track, const Fraction& from, const Fraction& to) -> std::optional<std::vector<Rest*> > {
        std::vector<Rest*> spaces;
        for (Segment* segment = measure->first(SegmentType::ChordRest); segment; segment = segment->next(SegmentType::ChordRest)) {
            EngravingItem* item = segment->element(track);
            if (!item) {
                continue;
            }
            ChordRest* cr = toChordRest(item);
            const DurationElement* element = cr->topTuplet() ? static_cast<const DurationElement*>(cr->topTuplet()) : cr;
            if (segment->tick() >= to || element->tick() + element->ticks() <= from) {
                continue;
            }
            if (!cr->isRest() || !toRest(cr)->isGap() || cr->tuplet() || segment->tick() < from || segment->tick() + cr->ticks() > to) {
                return std::nullopt;
            }
            spaces.push_back(toRest(cr));
        }
        return spaces;
    };
    const auto removeSpaces = [&](const std::vector<Rest*>& spaces) {
        for (Rest* space : spaces) {
            Segment* segment = space->segment();
            segment->remove(space);
            delete space;
            if (segment->empty()) {
                measure->remove(segment);
                delete segment;
            }
        }
    };

    std::vector<CrossingRest> crossingRests;
    std::swap(crossingRests, m_crossingRests);
    // fillMeasure reads which voices were imported, and annotations which track each sequence went to.
    const auto markImported = [&](const CrossingRest& crossingRest) {
        m_importedVoices[track2staff(crossingRest.track)][track2voice(crossingRest.track)] = true;
        const auto sequence = std::visit([](const auto& rest) { return rest.template getEnclosingElement<mnx::Sequence>(); },
                                         crossingRest.rest);
        const auto partMeasure = sequence ? sequence->getEnclosingElement<mnx::part::Measure>() : std::nullopt;
        if (partMeasure) {
            m_partMeasureSequenceTracks[partMeasure->pointer().to_string()].emplace(sequence->pointer().to_string(),
                                                                                    crossingRest.track);
        }
    };
    std::vector<const ChordRest*> importedEntire;
    for (const CrossingRest& crossingRest : crossingRests) {
        const Fraction from = measure->tick() + toMuseScoreFraction(crossingRest.startTick);
        const Fraction to = from + toMuseScoreFraction(crossingRest.duration);
        const std::string key = std::visit([](const auto& rest) { return rest.pointer().to_string(); }, crossingRest.rest);
        const std::optional<mnx::Fermata> fermata = std::visit([](const auto& rest) { return rest.fermata(); }, crossingRest.rest);
        if (const auto spaces = spacesIn(crossingRest.track, from, to)) {
            removeSpaces(spaces.value());
            ChordRest* cr = nullptr;
            if (const auto* fullMeasureRest = std::get_if<mnx::sequence::FullMeasureRest>(&crossingRest.rest)) {
                cr = createFullMeasureRest(*fullMeasureRest, measure, crossingRest.track);
            } else if (const auto* event = std::get_if<mnx::sequence::Event>(&crossingRest.rest)) {
                cr = importEvent(*event, crossingRest.track, measure, crossingRest.startTick, crossingRest.duration, nullptr, nullptr);
                if (cr && fermata) {
                    importFermata(fermata.value(), cr);
                }
            }
            if (cr) {
                markImported(crossingRest);
                importedEntire.push_back(cr);
            }
            continue;
        }
        std::vector<Rest*> restored;
        for (const auto& [playedFrom, playedTo] : crossingRest.playedRanges) {
            if (const auto playedSpaces = spacesIn(crossingRest.track, playedFrom, playedTo)) {
                removeSpaces(playedSpaces.value());
                const std::vector<Rest*> rests = m_score->setRests(playedFrom, crossingRest.track, playedTo - playedFrom, true, nullptr,
                                                                   false);
                restored.insert(restored.end(), rests.begin(), rests.end());
            } else {
                LOGI() << "Skipping part of a rest where another part's music lies: " << key;
            }
        }
        if (!restored.empty()) {
            markImported(crossingRest);
            m_mnxEventToCR.emplace(key, restored.front());
            if (const auto* fullMeasureRest = std::get_if<mnx::sequence::FullMeasureRest>(&crossingRest.rest)) {
                importRestProperties(*fullMeasureRest, restored.front());
            }
            if (fermata) {
                importFermata(fermata.value(), restored.back());
            }
        } else if (fermata && !crossingRest.playedRanges.empty()) {
            ChordRest* cr = m_score->findCR(crossingRest.playedRanges.back().first, crossingRest.track);
            const Segment* segment = cr ? cr->segment() : nullptr;
            if (cr && std::find(importedEntire.begin(), importedEntire.end(), cr) != importedEntire.end()
                && !segment->findAnnotation(ElementType::FERMATA, crossingRest.track, crossingRest.track)) {
                importFermata(fermata.value(), cr);
            }
        }
    }
}
} // namespace mu::iex::mnxio
