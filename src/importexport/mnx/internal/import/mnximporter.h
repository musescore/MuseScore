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
#pragma once

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <unordered_map>
#include <variant>
#include <vector>

#include "engraving/types/propertyvalue.h"
#include "engraving/types/types.h"

#ifdef MNXDOM_SYSTEM
#include <mnxdom/mnxdom.h>
#else
#include "mnxdom.h"
#endif

namespace mu::engraving {
class Articulation;
class Breath;
class Chord;
class ChordRest;
class Dynamic;
class EngravingObject;
class EngravingItem;
class Fermata;
class Instrument;
class InstrumentChange;
class Hairpin;
class Measure;
class Note;
class Part;
class Rest;
class Score;
class Segment;
class Staff;
class TremoloTwoChord;
class Tuplet;

enum class Pid : short;
} // namespace mu::engraving

namespace mu::iex::mnxio {
struct PendingStaffTypeEdits;

class MnxImporter
{
public:
    MnxImporter(engraving::Score* s, mnx::Document&& doc)
        : m_score(s), m_mnxDocument(std::move(doc)) {}

    // Where a part-measure annotation (a dynamic or positioned text) lands, and how it is placed.
    // MNX gives both the same staff, voice, and multi-staff placement, so both resolve through
    // resolveAnchor and apply through applyAnchor.
    struct MnxAnchor {
        engraving::staff_idx_t staffIdx{};
        engraving::track_idx_t track{};
        engraving::VoiceAssignment voiceAssignment = engraving::VoiceAssignment::ALL_VOICE_IN_INSTRUMENT;
        mnx::MultiStaffPlacement placement = mnx::MultiStaffPlacement::Auto;
    };

    // ids holds the document's IDs, as collected by mnx::validation::schemaValidate.
    void importMnx(const mnx::DocumentIdIndex& ids);

    mnx::Document& mnxDocument() { return m_mnxDocument; }
    const mnx::Document& mnxDocument() const { return m_mnxDocument; }

    engraving::Score* score() const { return m_score; }

private:
    using GraceNeighborsMap = std::unordered_map<std::string,
                                                 std::pair<engraving::ChordRest*, engraving::ChordRest*> >;

    // A stretch of a MuseScore part in which it plays from one MNX part, [from, to) in score ticks.
    struct InstrumentRun {
        engraving::Fraction from;
        std::optional<engraving::Fraction> to;              // no value if it lasts to the end of the score
        size_t mnxPartIdx{};
        mnx::TimelinePosition mnxFrom;                      // the MNX position of from
        engraving::InstrumentChange* textlessChange{};      // the change that starts the run, until it gets its text

        bool contains(const engraving::Fraction& tick) const { return tick >= from && (!to || tick < to.value()); }
        bool contains(const engraving::Fraction& start, const engraving::Fraction& end) const
        {
            return contains(start) && (!to || end <= to.value());
        }
    };

    // A MuseScore part and the MNX parts it plays from. Most have one MNX part and one run that covers
    // the score. A performer whose MNX parts are combined has several.
    struct ImportedPart {
        engraving::Part* part{};
        std::vector<size_t> mnxPartIndices;
        std::vector<InstrumentRun> runs; // never empty, in score order, without gaps
    };

    // A rest skipped where its part is imported, because the performer plays another part for some of it.
    struct CrossingRest {
        std::variant<mnx::sequence::Event, mnx::sequence::FullMeasureRest> rest;
        engraving::track_idx_t track{};
        mnx::FractionValue startTick;
        mnx::FractionValue duration;
        // The stretches of the rest in which its part is played, each [from, to), in time order.
        std::vector<std::pair<engraving::Fraction, engraving::Fraction> > playedRanges;
    };

    // settings
    void importSettings();

    // parts
    void calcMeasureTicks();
    void importParts();
    void createStaff(ImportedPart& importedPart, int staffNum);

    // instrument changes
    std::vector<InstrumentRun> calcInstrumentRuns(const mnx::PerformerPart& performerPart) const;
    void importInstrumentChanges();
    ImportedPart& importedPartFor(const mnx::Part& mnxPart);
    bool isCombined(const mnx::Part& mnxPart);
    // The run at a tick, or nullptr if the performer is playing another MNX part there.
    InstrumentRun* instrumentRunAt(const mnx::Part& mnxPart, const engraving::Fraction& tick);
    bool isPlaying(const mnx::Part& mnxPart, const engraving::Fraction& start, const engraving::Fraction& end);
    // The same, for an item at one point. Logs a warning if the item has to be skipped.
    bool checkPlaying(const mnx::Part& mnxPart, const engraving::Fraction& tick, const mnx::Base& mnxItem);
    size_t mnxPartIdxAt(engraving::staff_idx_t staffIdx, const engraving::Fraction& tick) const;
    void importCrossingRests(engraving::Measure* measure);
    void createInstrumentChangeClefs(const ImportedPart& importedPart, engraving::Measure* measure);

    // staff types
    PendingStaffTypeEdits collectStaffTypeEdits();
    void applyStaffTypeEdits(const PendingStaffTypeEdits& edits, engraving::Measure* measure, size_t measureIndex);

    // brackets and barlines
    void importBrackets();

    // global measures
    void importGlobalMeasures(const PendingStaffTypeEdits& staffTypeEdits);
    void buildLyricLineVerseMap();
    void createKeySigs(engraving::Measure* measure, int keyFifths); // positive = sharps; negative = flats
    void createKeySig(engraving::staff_idx_t staffIdx, engraving::Measure* measure, const engraving::Fraction& rTick,
                      engraving::Key concertKey, bool forInstrumentChange);
    void createTimeSig(engraving::Measure* measure, const mnx::TimeSignature& timeSig);
    void setBarline(engraving::Measure* measure, const mnx::global::Barline& barline);
    void createVolta(engraving::Measure* measure, const mnx::global::Ending& ending);
    void createJumpOrMarker(engraving::Measure* measure, const mnx::FractionValue& location, std::variant<engraving::JumpType,
                                                                                                          engraving::MarkerType> type,
                            const std::optional<std::string> glyphName = std::nullopt);
    void createTempoMark(engraving::Measure* measure, const mnx::global::Tempo& tempo);

    // part measures
    void importPartMeasures();
    void importSequences(const mnx::Part& mnxPart, const mnx::part::Measure& partMeasure, engraving::Measure* measure);
    void fillMeasure(const engraving::Part* part, engraving::Measure* measure);
    void createHiddenMeasureRest(engraving::Measure* measure, engraving::staff_idx_t staffIdx);
    engraving::Rest* createFullMeasureRest(const mnx::sequence::FullMeasureRest& mnxFullMeasureRest, engraving::Measure* measure,
                                           engraving::track_idx_t track);
    bool importNonGraceEvents(const mnx::Sequence& sequence, engraving::Measure* measure, engraving::track_idx_t curTrackIdx,
                              GraceNeighborsMap& graceNeighbors);
    void updateLyricLineUsageForEvent(const mnx::sequence::Event& event, const mnx::Sequence& sequence, engraving::Measure* measure,
                                      engraving::track_idx_t curTrackIdx, const mnx::FractionValue& startTick);
    void importGraceEvents(const mnx::Sequence& sequence, engraving::Measure* measure, engraving::track_idx_t curTrackIdx,
                           const GraceNeighborsMap& graceNeighbors);
    engraving::ChordRest* importEvent(const mnx::sequence::Event& event, engraving::track_idx_t, engraving::Measure* measure,
                                      const mnx::FractionValue& startTick, const mnx::FractionValue& actualDuration,
                                      engraving::Tuplet* tuplet, engraving::TremoloTwoChord* activeTremolo);
    engraving::Tuplet* createTuplet(const mnx::sequence::Tuplet& mnxTuplet, engraving::Measure* measure, engraving::track_idx_t curTrackIdx,
                                    const mnx::FractionValue& startTick);
    void createTremolo(const mnx::sequence::MultiNoteTremolo& mnxTremolo, engraving::Measure* measure, engraving::track_idx_t curTrackIdx,
                       const mnx::FractionValue& startTick, const mnx::FractionValue& endTick);
    void processSequencePass2(const mnx::Sequence& sequence, engraving::Measure* measure);
    void createSlur(const mnx::sequence::Slur& mnxSlur, engraving::ChordRest* startCR);
    void createLyrics(const mnx::sequence::Event& mnxEvent, engraving::ChordRest* cr);
    void createTies(const mnx::Array<mnx::sequence::Tie>& ties, engraving::Note* startNote);
    void createAccidentals(const mnx::sequence::Note& mnxNote, engraving::Note* note, engraving::Measure* measure);
    void importRestProperties(const mnx::sequence::Rest& mnxRest, engraving::Rest* rest);
    void importRestProperties(const mnx::sequence::FullMeasureRest& mnxFullMeasureRest, engraving::Rest* rest);
    engraving::Rest* emitGapRest(engraving::Measure* measure, engraving::track_idx_t curTrackIdx, const mnx::FractionValue& startTick,
                                 const mnx::FractionValue& duration, engraving::Tuplet* tupletToAdd);
    engraving::Note* createNote(const mnx::sequence::Note& mnxNote, engraving::Chord* chord, engraving::Staff* baseStaff,
                                const engraving::Fraction& tick, int ottavaDisplacement, engraving::track_idx_t curTrackIdx);
    void createArpeggios(const mnx::part::Measure& mnxMeasure);
    void createBeams(const mnx::part::Measure& mnxMeasure);
    void createClef(engraving::ClefType clefType, bool hide, engraving::staff_idx_t staffIdx, engraving::Measure* measure,
                    const engraving::Fraction& rTick);
    void createClefs(const mnx::Part& mnxPart, const mnx::Array<mnx::part::PositionedClef>& mnxClefs, engraving::Measure* measure);
    void createDynamics(const mnx::part::Measure& mnxMeasure, engraving::Measure* measure);
    void createDynamic(const mnx::part::DynamicGroupBase& mnxDynamic, engraving::Segment* segment, const mnx::Part& mnxPart,
                       const MnxAnchor& anchor);
    void createMeasureRepeats(const mnx::Part& mnxPart);
    void createOttavas(const mnx::part::Measure& mnxMeasure, engraving::Measure* measure);
    void createPositionedTexts(const mnx::part::Measure& mnxMeasure, engraving::Measure* measure);

    // markings
    engraving::Articulation* addArticulation(engraving::ChordRest* cr, const mnx::sequence::EventMarkingBase& marking,
                                             engraving::SymId symId, const char* name);
    void addFermata(engraving::Segment* seg, const mnx::Fermata& mnxFermata, engraving::track_idx_t track);
    void importMarkings(const mnx::sequence::Event& mnxEvent, engraving::ChordRest* cr, const engraving::Fraction& eventEndTick,
                        engraving::Measure* measure = nullptr);
    void importBowDirection(const mnx::sequence::BowDirection& bowDirection, engraving::ChordRest* cr);
    void importAccent(const mnx::sequence::Accent& accent, engraving::ChordRest* cr);
    engraving::Breath* createBreath(engraving::ChordRest* cr, const engraving::Fraction& eventEndTick, engraving::Measure* measure,
                                    engraving::SymId symId);
    void importBreath(const mnx::sequence::BreathMark& breath, engraving::ChordRest* cr, const engraving::Fraction& eventEndTick,
                      engraving::Measure* measure = nullptr);
    void importCaesura(const mnx::sequence::Caesura& caesura, engraving::ChordRest* cr, const engraving::Fraction& eventEndTick,
                       engraving::Measure* measure = nullptr);
    void importSoftAccent(const mnx::sequence::SoftAccent& softAccent, engraving::ChordRest* cr);
    void importSpiccato(const mnx::sequence::Spiccato& spiccato, engraving::ChordRest* cr);
    void importStaccatissimo(const mnx::sequence::Staccatissimo& staccatissimo, engraving::ChordRest* cr);
    void importStaccato(const mnx::sequence::Staccato& staccato, engraving::ChordRest* cr);
    void importStress(const mnx::sequence::Stress& stress, engraving::ChordRest* cr);
    void importStrongAccent(const mnx::sequence::StrongAccent& strongAccent, engraving::ChordRest* cr);
    void importTenuto(const mnx::sequence::Tenuto& tenuto, engraving::ChordRest* cr);
    void importTremolo(const mnx::sequence::SingleNoteTremolo& tremolo, engraving::ChordRest* cr);
    void importUnstress(const mnx::sequence::Unstress& unstress, engraving::ChordRest* cr);
    void importFermata(const mnx::Fermata& mnxFermata, engraving::ChordRest* cr);

    // utility funcs
    engraving::staff_idx_t mnxPartStaffToStaffIdx(const mnx::Part& mnxPart, int staffNum);
    engraving::staff_idx_t mnxLayoutStaffToStaffIdx(const mnx::layout::Staff& mnxStaff); // returns the first corresponding part staff found, or muse::nidx
    engraving::Measure* mnxMeasureToMeasure(const size_t mnxMeasIdx);
    // mnxMeasureToMeasure for indices that may legitimately not resolve, such as one past
    // the end of the score. Returns nullptr instead of throwing, so the caller can warn and
    // carry on rather than aborting the import.
    engraving::Measure* tryMnxMeasureToMeasure(const size_t mnxMeasIdx);
    engraving::ChordRest* mnxEventIdToCR(const std::string& eventId);
    engraving::Note* mnxNoteIdToNote(const std::string& noteId);
    static void setAndStyleProperty(engraving::EngravingObject* e, engraving::Pid id, engraving::PropertyValue v);
    engraving::Fraction mnxMeasurePosToTick(const mnx::MeasureRhythmicPosition& measPos);
    // The tick of a position in a measure whose music has been imported. A position less than
    // half a tick from an existing segment, or from the end of the measure, gets the tick of that segment or end.
    static engraving::Fraction positionToTick(const engraving::Measure* measure, const mnx::FractionValue& position);
    std::optional<engraving::track_idx_t> resolveVoiceTrack(const mnx::part::Measure& mnxMeasure, engraving::staff_idx_t staffIdx,
                                                            const std::string& mnxVoiceId);

    // MnxItem is an MNX object with optional staff and voice and a multi-staff placement.
    // Returns std::nullopt if the staff cannot be resolved.
    template<typename MnxItem>
    std::optional<MnxAnchor> resolveAnchor(const mnx::part::Measure& mnxMeasure, const mnx::Part& mnxPart, const MnxItem& mnxItem);
    // Applies the anchor's placement and, where the item has one, its voice assignment.
    // The caller sets the item's track.
    void applyAnchor(engraving::EngravingItem* item, const mnx::Part& mnxPart, const MnxAnchor& anchor);
    void createHairpin(const mnx::part::DynamicGradual& mnxHairpin, engraving::Segment* segment, const mnx::Part& mnxPart,
                       const MnxAnchor& anchor);

    // ordered map avoids need for hash on std::pair
    std::map<std::pair<size_t, int>, engraving::staff_idx_t> m_mnxPartStaffToStaff;
    std::vector<ImportedPart> m_importedParts;

    std::vector<CrossingRest> m_crossingRests; // in the measure being imported
    std::unordered_map<engraving::staff_idx_t, std::array<bool, engraving::VOICES> > m_importedVoices; // in the measure being imported
    std::unordered_map<size_t, size_t> m_mnxPartToImportedPart; // MNX part index to index in m_importedParts
    std::unordered_map<size_t, std::shared_ptr<engraving::Instrument> > m_instruments; // by MNX part index
    std::unordered_map<size_t, engraving::Fraction> m_mnxMeasToTick;
    engraving::Fraction m_scoreEndTick;
    std::unordered_map<engraving::staff_idx_t,
                       std::unordered_map<std::string, std::pair<engraving::Fraction, engraving::Fraction> > > m_lyricLineUsage;
    std::unordered_map<engraving::staff_idx_t, std::unordered_map<std::string, int> > m_lyricLineToVerse;
    std::unordered_map<std::string, std::unordered_map<std::string, engraving::track_idx_t> > m_partMeasureSequenceTracks;
    struct GroupBarlineOverrideSpan {
        engraving::staff_idx_t startStaff{};
        engraving::staff_idx_t endStaff{};
        mnx::StaffGroupBarlineOverride barlineOverride{};
    };
    std::vector<GroupBarlineOverrideSpan> m_groupBarlineOverrides;
    // event tracking
    std::unordered_map<std::string, engraving::ChordRest*> m_mnxEventToCR; // key is json_pointer, since event.id() is optional.
    std::unordered_map<std::string, engraving::Note*> m_mnxNoteToNote; // key is json_pointer, since event.id() is optional.
    std::map<std::pair<size_t, std::string>, int> m_mnxKitComponentToMidi;

    bool m_useBeams{}; // if true, only events in mnx beams arrays should be beamed.
    bool m_useAccidentalDisplay{}; // if true, all accidentals are force hide or show.

    engraving::Score* m_score{};
    mnx::Document m_mnxDocument;
};
} // namespace mu::iex::mnxio
