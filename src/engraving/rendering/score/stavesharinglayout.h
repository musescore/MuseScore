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

#include "layoutcontext.h"

#include "dom/sharedpart.h"
#include "dom/stavesharinglabel.h"

#include <span>

namespace mu::engraving::rendering::score {
class StaveSharingLayout
{
public:
    static void updateStaveSharingForFullSystem(MeasureBase* firstMB, MeasureBase* lastMB, LayoutContext& ctx);
    static bool updateStaveSharingForLastAddedMeasure(System* system, LayoutContext& ctx);
    static void updateNotationWithoutRecomputingTrackMap(Measure* measure, LayoutContext& ctx);

    static void updateEndOfSystemClefs(System* system, LayoutContext& ctx);
    static void removeStaleRestateLabels(System* system, LayoutContext& ctx);
    static void updateNonUnisonLabels(System* system, LayoutContext& ctx);

    static void relayoutMeasuresOnTrackMapChanged(System* system, LayoutContext& ctx);

    // Widens the range to the whole range of a user change at either end of it, if its layout data is out of date
    static void extendLayoutRange(Fraction& stick, Fraction& etick, LayoutContext& ctx);

private:
    using TrackGroup = std::vector<track_idx_t>;

    struct StaveSharingContext {
        bool updateForLastAdded = true;
        bool trackMapChanged = false;
        bool systemStartClefKeyChanged = false;          // A staff first mapped mid-system changed what the system header shows
        Measure* measureToUpdate = nullptr;              // In last added mode, the measure to update if not the last one
        Fraction sTick = Fraction(0, 1);
        Fraction eTick = Fraction(0, 1);
        Fraction systemStartTick = Fraction(0, 1);
        std::vector<Segment*> allSegments;
        std::span<Segment* const> allSegmentsInRange() const;   // Subset of segments in update range for computing track mappings
        std::vector<Segment*> crSegments;
        std::span<Segment* const> crSegmentsInRange() const;    // Subset of segments in update range for computing track mappings
        std::vector<Segment*> segmentsToUpdate;
        std::vector<Segment*> crSegmentsToUpdate;
        std::vector<Spanner*> overlappingSpanners;

        SharedPart* curSharedPart = nullptr;
        const StaveSharingState& curStaveSharingState(const Fraction& tick) const;
        std::unordered_set<Note*> sharedUnisonNotes;
        std::vector<StaveSharingLabel*> oldStaveSharingLabels;
        std::vector<StaveSharingLabel*> updatedStaveSharingLabels;
        std::vector<StaveSharingChange*> oldStaveSharingChanges;
        std::vector<StaveSharingChange*> updatedStaveSharingChanges;

        Score* score = nullptr;
        LayoutContext& layoutCtx;
        const MStyle& style;

        StaveSharingContext(MeasureBase* first, MeasureBase* last, LayoutContext& ctx);
    };

    static void updateStaveSharing(StaveSharingContext& ctx);

    static void updateTrackMaps(StaveSharingContext& ctx);
    static SharedTrackMap computeTrackMap(StaveSharingContext& ctx);

    static bool isValid(const SharedTrackMap& userMap, StaveSharingContext& ctx);
    static std::optional<SharedTrackMap> layoutMapForUserTrackMap(SharedPart* sharedPart, const SharedTrackMap& userMap,
                                                                  const Fraction& tick, LayoutContext& ctx);

    static bool isEmpty(track_idx_t track, StaveSharingContext& ctx);
    static bool hasMultipleVoices(track_idx_t originTrack, StaveSharingContext& ctx);
    static SharedTrackMap trackMapWithOtherVoices(const SharedTrackMap& map, StaveSharingContext& ctx);

    static bool sameInstrument(track_idx_t prevTrack, track_idx_t nextTrack, const Fraction& tick, StaveSharingContext& ctx);

    static bool isUnison(track_idx_t prevTrack, track_idx_t nextTrack, StaveSharingContext& ctx);
    static bool canGoToSameVoice(track_idx_t prevTrack, track_idx_t nextTrack, StaveSharingContext& ctx, const TrackGroup& curTrackGroup,
                                 std::unordered_set<Note*>& localUnisonNotes, bool allowUnisonChords);

    static bool checkSegmentForSameVoice(Segment* segment, track_idx_t prevTrack, track_idx_t nextTrack);
    static bool checkClefKeyTimeSigForSameVoice(track_idx_t prevTrack, track_idx_t nextTrack, const StaveSharingContext& ctx);
    static bool checkSegmentAnnotationsForSameVoice(Segment* segment, track_idx_t prevTrack, track_idx_t nextTrack);
    static bool checkItemsForSameVoice(Segment* segment, track_idx_t prevTrack, track_idx_t nextTrack,
                                       const std::function<bool(const EngravingItem*, const EngravingItem*)>& isEqual);
    static bool checkNoteSpannersForUnison(const Note* note1, const Note* note2);
    static bool checkSpannersForSameVoice(track_idx_t prevTrack, track_idx_t nextTrack, StaveSharingContext& ctx);
    static bool checkArticulationsForSameVoice(Chord* chord1, Chord* chord2);

    static bool canGoToSameStave(track_idx_t prevTrack, track_idx_t nextTrack, bool allowVoiceCrossing, StaveSharingContext& ctx);

    static void updateNotation(StaveSharingContext& ctx);
    static void computeSegmentsToUpdate(StaveSharingContext& ctx);
    static void disconnectAll(StaveSharingContext& ctx);

    static EngravingItem* makeSharedItem(EngravingItem* originItem, EngravingItem* possibleSharedItem, track_idx_t sharedTrack,
                                         EngravingObject* sharedParent, const std::function<bool(const EngravingItem*,
                                                                                                 const EngravingItem*)>& isEqual);

    static void makeSharedNotation(StaveSharingContext& ctx);
    static void syncSharedClefKeyTimeSigs(StaveSharingContext& ctx);
    static std::vector<std::pair<Fraction, Fraction> > mappingRanges(const StaveSharingContext& ctx);
    static track_idx_t firstMappingInSystem(staff_idx_t sharedStaffIdx, const Fraction& tick, const StaveSharingContext& ctx);
    static bool showsFirstMappingAtSystemStart(staff_idx_t sharedStaffIdx, const Fraction& tick, const StaveSharingContext& ctx);
    static void removeStaleClefKeyTimeSigs(StaveSharingContext& ctx);
    static void updateStaffClefKeyMaps(StaveSharingContext& ctx);
    static void makeAllClefKeyTimeSigs(StaveSharingContext& ctx);
    static void makeSharedChordRests(StaveSharingContext& ctx);
    static void makeSharedBreaths(StaveSharingContext& ctx);
    static void makeSharedArticulations(Chord* originChord, Chord* sharedChord);
    static void makeSharedTiesAndNoteSpanners(Note* originNote, Note* sharedNote);
    static void makeSharedAnnotations(StaveSharingContext& ctx);
    static void makeSharedSpanners(StaveSharingContext& ctx);

    static void makeStaveSharingLabels(StaveSharingContext& ctx);
    enum class UnisonLabelState {
        NO_LABEL,
        POSSIBLE_RESTATE,   // Same track as the previous unison, on the same system
        NEEDS_RESTATE,      // Same track as the previous unison, on a new system
        NEEDS_LABEL,        // Different track from the previous unison, or no previous unison
    };
    static UnisonLabelState unisonNoteLabelState(Note* unisonNote, const MStyle& style);
    static void makeUnisonLabel(Note* unisonNote, const SharedTrackMap& trackMap, bool needsRestateOnNewSystem, StaveSharingContext& ctx);
    static String formatUnisonLabel(Note* unisonNote, const SharedTrackMap& trackMap, bool isForNewSystem, const StaveSharingContext& ctx);
    static String formatInstrumentChangeLabel(const InstrumentChange* originChange, const InstrumentChange* sharedChange,
                                              const StaveSharingContext& ctx);
    static Note* findUnisonNote(const Chord* chord);
    static bool hasUnisonLabel(const Segment* seg, track_idx_t track);
    static Note* findNonUnisonLabelSource(const Segment* seg, track_idx_t track, track_idx_t otherTrack, const SharedPart* sharedPart,
                                          bool placeOnFirstNote);
    static String formatOnStaffNumerals(const std::vector<const Instrument*>& instruments, const MStyle& style);
    static String formatNonUnisonLabel(track_idx_t nonUnisonTrack, const SharedTrackMap& trackMap, bool needsRestateOnNewSystem,
                                       const Score* score, const MStyle& style);

    static void makeStaveSharingChanges(StaveSharingContext& ctx);

    static void manageVoicePropertyAndTrackForSharedItems(const std::vector<EngravingItem*>& sharedItems, track_idx_t startOriginTrack,
                                                          track_idx_t endOriginTrack, const SharedTrackMap& trackMap);

    static void cleanup(StaveSharingContext& ctx);
    static void fillRestsIfNeed(StaveSharingContext& ctx);
};
}
