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

#include "stavesharinglayout.h"

#include "measurelayout.h"
#include "systemheaderlayout.h"

#include "dom/box.h"
#include "dom/breath.h"
#include "dom/chord.h"
#include "dom/factory.h"
#include "dom/instrchange.h"
#include "dom/keysig.h"
#include "dom/measure.h"
#include "dom/note.h"
#include "dom/part.h"
#include "dom/rest.h"
#include "dom/score.h"
#include "dom/staff.h"
#include "dom/stavesharingchange.h"
#include "dom/system.h"
#include "dom/timesig.h"

using namespace mu::engraving;

namespace mu::engraving::rendering::score {
static bool clefsEqual(const EngravingItem* origin, const EngravingItem* shared)
{
    IF_ASSERT_FAILED(origin->isClef() && shared->isClef()) {
        return false;
    }
    return toClef(shared)->clefType() == toClef(origin)->clefType();
}

static bool keySigsEqual(const EngravingItem* origin, const EngravingItem* shared)
{
    IF_ASSERT_FAILED(origin->isKeySig() && shared->isKeySig()) {
        return false;
    }
    return *toKeySig(shared) == *toKeySig(origin);
}

static bool timeSigsEqual(const EngravingItem* origin, const EngravingItem* shared)
{
    IF_ASSERT_FAILED(origin->isTimeSig() && shared->isTimeSig()) {
        return false;
    }
    return *toTimeSig(shared) == *toTimeSig(origin);
}

static bool isSystemHeaderSegment(const Segment* seg, const Fraction& systemStartTick)
{
    // A segment can keep its header flag after its measure moves away from the start of a system
    if (!seg->header()) {
        return false;
    }
    const Measure* m = seg->measure();
    const MeasureBase* prev = m->prev();
    return m->tick() == systemStartTick || (prev && prev->isHBox() && toHBox(prev)->createSystemHeader());
}

Note* StaveSharingLayout::findUnisonNote(const Chord* chord)
{
    for (Note* note : chord->notes()) {
        if (note->originItems().size() > 1) {
            return note;
        }
    }
    return nullptr;
}

String StaveSharingLayout::formatOnStaffNumerals(const std::vector<const Instrument*>& instruments, const MStyle& style)
{
    const bool followInstrumentNumerals = style.styleB(Sid::sharedOnStaffNumeralsFollowInstrumentNumerals);
    const bool trailingDotSingle = followInstrumentNumerals ? style.styleB(Sid::instrumentNumeralsTrailingDotSingle)
                                   : style.styleB(Sid::sharedOnStaffNumeralsTrailingDotSingle);
    const bool trailingDotMultiple = followInstrumentNumerals ? style.styleB(Sid::instrumentNumeralsTrailingDotMultiple)
                                     : style.styleB(Sid::sharedOnStaffNumeralsTrailingDotMultiple);
    const bool hyphenEnabled = followInstrumentNumerals ? style.styleB(Sid::instrumentNumeralsHyphenEnable)
                               : style.styleB(Sid::sharedOnStaffNumeralsHyphenEnable);
    const int hyphenThreshold = followInstrumentNumerals ? style.styleI(Sid::instrumentNumeralsHyphenThreshold)
                                : style.styleI(Sid::sharedOnStaffNumeralsHyphenThreshold);

    return SystemHeaderLayout::formatSharedVoiceLabel(instruments, trailingDotSingle, trailingDotMultiple,
                                                      hyphenEnabled ? hyphenThreshold : INT_MAX);
}

bool StaveSharingLayout::hasUnisonLabel(const Segment* seg, track_idx_t track)
{
    return muse::contains_if(seg->annotations(), [track](const EngravingItem* item) {
        return item->isStaveSharingLabel() && item->track() == track && !toStaveSharingLabel(item)->isNonUnison();
    });
}

Note* StaveSharingLayout::findNonUnisonLabelSource(const Segment* seg, track_idx_t track, track_idx_t otherTrack,
                                                   const SharedPart* sharedPart, bool placeOnFirstNote)
{
    // Return the labelled unison note in otherTrack that the element in track at seg must answer with a non-unison label

    const EngravingItem* el = seg->element(track);
    if (!el || (el->isRest() && toRest(el)->isGap())) {
        return nullptr;
    }

    // A chord with a unison note gets a unison label instead
    if (el->isChord() && findUnisonNote(toChord(el))) {
        return nullptr;
    }

    if (!placeOnFirstNote) {
        const EngravingItem* otherEl = seg->element(otherTrack);
        Note* unisonNote = otherEl && otherEl->isChord() ? findUnisonNote(toChord(otherEl)) : nullptr;
        return unisonNote && hasUnisonLabel(seg, otherTrack) ? unisonNote : nullptr;
    }

    // Label the first chord after the unison started, so walk back to this voice's previous chord
    if (!el->isChord()) {
        return nullptr;
    }

    const SharedTrackMap& trackMap = sharedPart->staveSharingStateAtTick(seg->tick()).sharedTrackMap();
    const Measure* lastMeasure = seg->measure();

    for (const Segment* s = seg; s; s = s->prev1(SegmentType::ChordRest)) {
        // Treat a section break or track map change like the start of the score
        const Measure* measure = s->measure();
        if (measure != lastMeasure) {
            if (lastMeasure->isFirstInSection()) {
                break;
            }
            lastMeasure = measure;
        }
        if (sharedPart->staveSharingStateAtTick(s->tick()).sharedTrackMap() != trackMap) {
            break;
        }

        // An earlier chord in this voice already answered any unison before it
        const EngravingItem* prevEl = s->element(track);
        if (s != seg && prevEl && prevEl->isChord()) {
            break;
        }

        const EngravingItem* otherEl = s->element(otherTrack);
        if (!otherEl || !otherEl->isChord()) {
            continue;
        }

        // A chord without a unison note ends the unison, so no label applies after it
        Note* unisonNote = findUnisonNote(toChord(otherEl));
        if (!unisonNote) {
            break;
        }
        if (hasUnisonLabel(s, otherTrack)) {
            return unisonNote;
        }
    }

    return nullptr;
}

void StaveSharingLayout::updateStaveSharingForFullSystem(MeasureBase* firstMB, MeasureBase* lastMB, LayoutContext& ctx)
{
    StaveSharingContext ssctx(firstMB, lastMB, ctx);
    if (ssctx.crSegments.empty()) {
        return;
    }

    ssctx.updateForLastAdded = false;

    updateStaveSharing(ssctx);
}

bool StaveSharingLayout::updateStaveSharingForLastAddedMeasure(System* system, LayoutContext& ctx)
{
    if (!system->last()->isMeasure()) {
        return false;
    }

    StaveSharingContext ssctx(system->first(), system->last(), ctx);
    if (ssctx.crSegments.empty()) {
        return false;
    }

    ssctx.updateForLastAdded = true;

    updateStaveSharing(ssctx);
    // A system with only the added measure gets that laid out with its header next anyway
    const bool systemStartChanged = ssctx.systemStartClefKeyChanged && system->measures().size() > 1;
    const bool changed = ssctx.trackMapChanged || systemStartChanged;
    if (changed) {
        relayoutMeasuresOnTrackMapChanged(system, ctx);
    }

    return changed;
}

void StaveSharingLayout::relayoutMeasuresOnTrackMapChanged(System* system, LayoutContext& ctx)
{
    SystemHeaderLayout::updateSystemHeaderWidth(system, ctx);

    for (MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }
        Measure* m = toMeasure(mb);
        m->mutldata()->setNeedLayout(true);
        // TODO: only relayout shared staves
        MeasureLayout::layoutMeasure(m, ctx);

        // Recreate system header clefs & keysigs as the new mapping could have changed these
        const MeasureBase* prev = m->prev();
        const bool needsHeader = m->isFirstInSystem() || (prev && prev->isHBox() && toHBox(prev)->createSystemHeader());
        if (needsHeader) {
            MeasureLayout::addSystemHeader(m, ctx.state().firstSystem() && m->isFirstInSystem(), ctx);
        } else {
            MeasureLayout::removeSystemHeader(m);
        }
    }
}

void StaveSharingLayout::updateNotationWithoutRecomputingTrackMap(Measure* measure, LayoutContext& ctx)
{
    // Take the rest of the measure's system into account, as a staff first mapped later in it can set the system start
    MeasureBase* systemLast = measure->system() ? measure->system()->last() : nullptr;
    StaveSharingContext ssctx(measure, systemLast && systemLast->tick() >= measure->tick() ? systemLast : measure, ctx);
    if (ssctx.crSegments.empty()) {
        return;
    }
    ssctx.measureToUpdate = measure;
    const Measure* systemFirstMeasure = measure->system() ? measure->system()->firstMeasure() : nullptr;
    ssctx.systemStartTick = systemFirstMeasure ? systemFirstMeasure->tick() : ssctx.sTick;

    for (Part* p : ssctx.layoutCtx.dom().parts()) {
        if (p->isSharedPart() && toSharedPart(p)->show()) {
            SharedPart* sharedPart = toSharedPart(p);
            ssctx.curSharedPart = sharedPart;
            updateNotation(ssctx);
        }
    }

    measure->mutldata()->setNeedLayout(true);
    MeasureLayout::layoutMeasure(measure, ctx);
}

void StaveSharingLayout::updateEndOfSystemClefs(System* system, LayoutContext& ctx)
{
    // A clef change at the end of a system applies to the next system, where these staves may no longer be shared.
    // Only show it on a shared stave if all clefs match
    // Must be called once the system's measures are final, before the end barlines and trailer are laid out.

    Measure* lastMeasure = system->lastMeasure();
    Segment* seg = lastMeasure ? lastMeasure->findSegment(SegmentType::Clef, lastMeasure->endTick()) : nullptr;
    if (!seg || seg->measure() != lastMeasure) {
        return;
    }

    Score* score = seg->score();
    const Fraction stateTick = lastMeasure->endTick() - Fraction::eps();

    for (Part* p : ctx.dom().parts()) {
        if (!p->isSharedPart() || !toSharedPart(p)->show()) {
            continue;
        }

        const SharedTrackMap& trackMap = toSharedPart(p)->staveSharingStateAtTick(stateTick).sharedTrackMap();

        std::map<staff_idx_t, std::vector<Clef*> > originClefsBySharedStaff;
        for (const auto& [originTrack, sharedTrack] : trackMap) {
            if (track2voice(sharedTrack) != 0) {
                continue;
            }
            std::vector<Clef*>& originClefs = originClefsBySharedStaff[track2staff(sharedTrack)];
            EngravingItem* originItem = seg->element(originTrack);
            if (originItem && !originItem->generated()) {
                originClefs.push_back(toClef(originItem));
            }
        }

        for (const auto& [sharedStaffIdx, originClefs] : originClefsBySharedStaff) {
            const track_idx_t sharedTrack = staff2track(sharedStaffIdx);
            EngravingItem* sharedClef = seg->element(sharedTrack);

            bool allClefsMatch = !originClefs.empty() && std::all_of(originClefs.begin(), originClefs.end(), [&](const Clef* clef) {
                return clefsEqual(originClefs.front(), clef);
            });

            if (allClefsMatch) {
                if (sharedClef && sharedClef->originItems().size() == 1 && sharedClef->originItems().front() == originClefs.front()
                    && clefsEqual(originClefs.front(), sharedClef)) {
                    continue;
                }
                if (sharedClef) {
                    EngravingItem::disconnectAllOriginItems(sharedClef);
                }
                makeSharedItem(originClefs.front(), sharedClef, sharedTrack, seg, clefsEqual);
            } else if (sharedClef) {
                EngravingItem::disconnectAllOriginItems(sharedClef);
                score->undoRemoveElement(sharedClef);
            }
        }
    }
}

void StaveSharingLayout::removeStaleRestateLabels(System* system, LayoutContext& ctx)
{
    // Restate labels are kept while a measure is tried at the end of a system (see makeStaveSharingLabels).
    // Remove those whose measure ended up there rather than starting the next system.
    // Must be called once the system's measures are final
    const Measure* firstMeasure = system->firstMeasure();
    if (!firstMeasure) {
        return;
    }

    const bool hasStaveSharing = muse::contains_if(ctx.dom().parts(), [](const Part* p) {
        return p->isSharedPart() && toSharedPart(p)->show();
    });
    if (!hasStaveSharing) {
        return;
    }

    const MStyle& style = ctx.conf().style();
    Score* score = system->score();

    for (MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure() || mb == firstMeasure) {
            continue;
        }
        for (Segment* seg = toMeasure(mb)->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
            std::vector<StaveSharingLabel*> staleLabels;
            for (EngravingItem* item : seg->annotations()) {
                if (!item->isStaveSharingLabel() || toStaveSharingLabel(item)->isNonUnison()) {
                    continue;
                }
                const Part* part = item->part();
                if (!part || !part->isSharedPart() || !toSharedPart(part)->show()) {
                    continue;
                }

                const EngravingItem* el = seg->element(item->track());
                Note* unisonNote = el && el->isChord() ? findUnisonNote(toChord(el)) : nullptr;
                if (unisonNote && unisonNoteLabelState(unisonNote, style) == UnisonLabelState::POSSIBLE_RESTATE) {
                    staleLabels.push_back(toStaveSharingLabel(item));
                }
            }

            for (StaveSharingLabel* label : staleLabels) {
                score->undoRemoveElement(label);
            }
        }
    }
}

void StaveSharingLayout::updateNonUnisonLabels(System* system, LayoutContext& ctx)
{
    // Non-unison labels depend on unison labels before them, so they're made once the system's unison labels are final.
    // Must be called after removeStaleRestateLabels
    const MStyle& style = ctx.conf().style();
    const bool makeLabels = style.styleB(Sid::makeNonUnisonLabel);
    const bool placeOnFirstNote = style.styleB(Sid::placeNonUnisonLabelOnFirstNote);
    Score* score = system->score();

    for (Part* p : ctx.dom().parts()) {
        if (!p->isSharedPart() || !toSharedPart(p)->show()) {
            continue;
        }
        const SharedPart* sharedPart = toSharedPart(p);
        const TrackRange range = sharedPart->trackRange();

        for (MeasureBase* mb : system->measures()) {
            if (!mb->isMeasure()) {
                continue;
            }
            for (Segment* seg = toMeasure(mb)->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
                const SharedTrackMap& trackMap = sharedPart->staveSharingStateAtTick(seg->tick()).sharedTrackMap();

                for (staff_idx_t staffIdx = track2staff(range.startTrack); staffIdx < track2staff(range.endTrack); ++staffIdx) {
                    for (voice_idx_t voice = 0; voice <= 1; ++voice) {
                        const track_idx_t track = staff2track(staffIdx, voice);
                        const track_idx_t otherTrack = staff2track(staffIdx, voice == 0 ? 1 : 0);

                        // Does this segment need a non-unison label?
                        // Check if there is a non-unison in this voice and if there is a complementary unison label
                        String labelText;
                        Note* source
                            = makeLabels ? findNonUnisonLabelSource(seg, track, otherTrack, sharedPart, placeOnFirstNote) : nullptr;
                        if (source) {
                            const bool restated = unisonNoteLabelState(source, style) == UnisonLabelState::NEEDS_RESTATE;
                            labelText = formatNonUnisonLabel(track, trackMap, restated, score, style);
                        }

                        // Find existing non-unison labels
                        std::vector<StaveSharingLabel*> labels;
                        for (EngravingItem* item : seg->annotations()) {
                            if (item->isStaveSharingLabel() && item->track() == track && toStaveSharingLabel(item)->isNonUnison()) {
                                labels.push_back(toStaveSharingLabel(item));
                            }
                        }

                        // Create non-unison label or update text if an existing label was found
                        StaveSharingLabel* kept = nullptr;
                        if (!labelText.isEmpty()) {
                            if (labels.empty()) {
                                kept = Factory::createStaveSharingLabel(seg);
                                kept->setOwnershipParent(seg);
                                kept->setTrack(track);
                                kept->setGenerated(true);
                                kept->setNonUnison(true);
                                kept->setXmlText(labelText);
                                score->undoAddElement(kept, /*addToLinkedStaves*/ false);
                                manageVoicePropertyAndTrackForSharedItems({ kept }, range.startTrack, range.endTrack, trackMap);
                            } else {
                                kept = labels.front();
                                if (kept->xmlText() != labelText) {
                                    kept->undoChangeProperty(Pid::TEXT, labelText);
                                }
                            }
                        }

                        // Remove stale non-unison labels
                        for (StaveSharingLabel* label : labels) {
                            if (label != kept) {
                                score->undoRemoveElement(label);
                            }
                        }
                    }
                }
            }
        }
    }
}

void StaveSharingLayout::updateStaveSharing(StaveSharingContext& ctx)
{
    for (Part* p : ctx.layoutCtx.dom().parts()) {
        if (p->isSharedPart() && toSharedPart(p)->show()) {
            SharedPart* sharedPart = toSharedPart(p);
            ctx.curSharedPart = sharedPart;
            updateTrackMaps(ctx);
            updateNotation(ctx);
        }
    }
}

bool StaveSharingLayout::isValid(const SharedTrackMap& userMap, StaveSharingLayout::StaveSharingContext& ctx)
{
    // Make sure that the origin tracks which are mapped to shared tracks can be combined
    // Make sure we don't leave voice 1 of a shared stave empty when subsequent voices are filled

    // Group origin tracks by the shared track they map to
    std::map<track_idx_t, TrackGroup> originTracksBySharedTrack;
    for (const auto& [originTrack, sharedTrack] : userMap) {
        originTracksBySharedTrack[sharedTrack].push_back(originTrack);
    }

    track_idx_t prevSharedTrack = muse::nidx;
    track_idx_t lastTrackOnPrevVoice = muse::nidx;
    for (const auto& [sharedTrack, originTracks] : originTracksBySharedTrack) {
        // Origin tracks mapped to the same shared track must be able to go in the same voice
        TrackGroup curTrackGroup = { originTracks.front() };
        std::unordered_set<Note*> localUnisonNotes;
        for (size_t i = 1; i < originTracks.size(); ++i) {
            if (!canGoToSameVoice(originTracks[i - 1], originTracks[i], ctx, curTrackGroup, localUnisonNotes, /*allowUnisonChords*/ true)) {
                return false;
            }
            curTrackGroup.push_back(originTracks[i]);
        }

        // Voices on the same shared stave must be able to go on the same stave
        bool sameStaveAsPrev = prevSharedTrack != muse::nidx && track2staff(prevSharedTrack) == track2staff(sharedTrack);
        if (sameStaveAsPrev
            && !canGoToSameStave(lastTrackOnPrevVoice, originTracks.front(), true, ctx)) {
            return false;
        }

        prevSharedTrack = sharedTrack;
        lastTrackOnPrevVoice = originTracks.back();
    }

    // Shared staves must have a mapping to voice 1 if they have mappings to voices 2, 3 or 4
    std::unordered_set<staff_idx_t> stavesWithVoice1;
    for (const auto& [sharedTrack, originTrack] : originTracksBySharedTrack) {
        if (track2voice(sharedTrack) == 0) {
            stavesWithVoice1.insert(track2staff(sharedTrack));
        }
    }
    for (const auto& [sharedTrack, originTrack] : originTracksBySharedTrack) {
        if (track2voice(sharedTrack) != 0 && !muse::contains(stavesWithVoice1, track2staff(sharedTrack))) {
            return false;
        }
    }

    return true;
}

std::optional<SharedTrackMap> StaveSharingLayout::layoutMapForUserTrackMap(SharedPart* sharedPart, const SharedTrackMap& userMap,
                                                                           const Fraction& tick, LayoutContext& ctx)
{
    // A user change applies until the next one or the end of the score, which can be past the end of this system.
    // If anything in that range makes it invalid, it is invalid and nullopt is returned
    Score* score = sharedPart->score();
    const Fraction endTick = sharedPart->nextUserModifiedStaveSharingTick(tick);

    Measure* firstMeasure = score->tick2measure(tick);
    Measure* lastMeasure = endTick < score->endTick() ? score->tick2measure(endTick) : score->lastMeasure();
    IF_ASSERT_FAILED(firstMeasure && lastMeasure) {
        return std::nullopt;
    }

    StaveSharingContext changeCtx(firstMeasure, lastMeasure, ctx);
    changeCtx.curSharedPart = sharedPart;
    changeCtx.sTick = tick;
    changeCtx.eTick = endTick;

    if (!isValid(userMap, changeCtx)) {
        return std::nullopt;
    }

    return trackMapWithOtherVoices(userMap, changeCtx);
}

void StaveSharingLayout::extendLayoutRange(Fraction& stick, Fraction& etick, LayoutContext& ctx)
{
    // A user change's validity is checked up to the next user change when its own system is laid out, and later systems reuse the result.
    // If an edit outside that system changed the result, lay out the whole range of the change from its own system
    // Linear layout doesn't lay out stave sharing
    if (ctx.state().isLayoutAll() || ctx.conf().isLinearMode()) {
        return;
    }

    for (Part* p : ctx.dom().parts()) {
        SharedPart* sharedPart = p->isSharedPart() && toSharedPart(p)->show() ? toSharedPart(p) : nullptr;
        if (!sharedPart) {
            continue;
        }

        // User changes starting inside the range are checked when their own systems are laid out
        std::set<Fraction> changeTicks;
        for (const Fraction& tick : { stick, etick }) {
            if (const std::optional<Fraction> changeTick = sharedPart->currentUserModifiedStaveSharingTick(tick)) {
                changeTicks.insert(*changeTick);
            }
        }

        for (const Fraction& changeTick : changeTicks) {
            // A change whose whole range is laid out is checked when its own system is laid out
            const Fraction nextChangeTick = sharedPart->nextUserModifiedStaveSharingTick(changeTick);
            if (changeTick >= stick && nextChangeTick <= etick) {
                continue;
            }

            const StaveSharingState& state = sharedPart->staveSharingStateAtTick(changeTick);
            const std::optional<SharedTrackMap> layoutMap
                = layoutMapForUserTrackMap(sharedPart, state.userTrackMap().value(), changeTick, ctx);
            const bool isUpToDate = layoutMap ? state.isUserMapValid() && *layoutMap == state.sharedTrackMap() : !state.isUserMapValid();
            if (!isUpToDate) {
                stick = std::min(stick, changeTick);
                etick = std::max(etick, nextChangeTick);
            }
        }
    }
}

void StaveSharingLayout::updateTrackMaps(StaveSharingContext& ctx)
{
    // 1. Clear all non-user states
    // 2. Create a computed state at sTick, up to the first user state or the end of the system
    // 3. Go through the user states. Copy the user map into the cached map if valid, compute the default if not
    // 4. Also compute the default for resets

    SharedPart* sharedPart = ctx.curSharedPart;
    const Fraction sTick = ctx.sTick;
    const Fraction eTick = ctx.eTick;

    // Keep the old states so we can tell whether anything changed
    const std::map<Fraction, StaveSharingState> oldStates = sharedPart->staveSharingStatesBetweenTicks(sTick, eTick);

    sharedPart->removeStaveSharingStatesBetweenTicks(sTick, eTick, false);

    // Only user states remain
    std::map<Fraction, StaveSharingState> states = sharedPart->staveSharingStatesBetweenTicks(sTick, eTick);

    // Systems must start with a computed track map if not preceded by a user track map
    auto precededByValidUserTrackMap = [&]() {
        if (sTick.isZero()) {
            return false;
        }
        // A user change on an earlier system was checked up to the next user change when that system was laid out,
        // and its layout map covers all of that
        const StaveSharingState& prevState = sharedPart->staveSharingStateAtTick(sTick);
        return prevState.isUserModified() && !prevState.isReset() && prevState.isUserMapValid();
    };

    if (!muse::contains(states, sTick) && !precededByValidUserTrackMap()) {
        states.emplace(sTick, StaveSharingState());
    }

    for (auto it = states.begin(); it != states.end(); ++it) {
        const Fraction& tick = it->first;
        StaveSharingState& state = it->second;

        auto nextIt = std::next(it);
        ctx.sTick = tick;
        ctx.eTick = nextIt != states.end() ? nextIt->first : eTick;

        if (state.isUserModified() && !state.isReset()) {
            // User track map - copy into the cached layout map if valid
            const std::optional<SharedTrackMap> layoutMap = layoutMapForUserTrackMap(sharedPart, state.userTrackMap().value(), tick,
                                                                                     ctx.layoutCtx);
            state.setIsUserMapValid(layoutMap.has_value());
            if (layoutMap) {
                state.setSharedTrackMap(*layoutMap);
                sharedPart->setStaveSharingStateAtTick(state, tick);
                continue;
            }
        }

        // Computed track map at start of system, user reset, or invalid user map
        // Compute up to the next user state or the end of the system

        state.setSharedTrackMap(computeTrackMap(ctx));
        sharedPart->setStaveSharingStateAtTick(state, tick);
    }

    ctx.sTick = sTick;
    ctx.eTick = eTick;

    const bool sameTrackMaps = std::equal(oldStates.begin(), oldStates.end(), states.begin(), states.end(),
                                          [](const auto& oldState, const auto& newState) {
        return oldState.first == newState.first && oldState.second.sharedTrackMap() == newState.second.sharedTrackMap();
    });
    if (!sameTrackMaps) {
        ctx.trackMapChanged = true;
    }
}

SharedTrackMap StaveSharingLayout::computeTrackMap(StaveSharingContext& ctx)
{
    SharedPart* p = ctx.curSharedPart;

    TrackGroup originTracks;
    originTracks.reserve(p->originParts().size());
    for (Part* op : p->originParts()) {
        originTracks.push_back(op->trackRange().startTrack);
    }

    std::unordered_set<track_idx_t> processedTracks;

    std::map<track_idx_t, TrackGroup> unisonsMap;
    for (size_t i = 0; i < originTracks.size(); ++i) {
        track_idx_t track1 = originTracks[i];
        if (muse::contains(processedTracks, track1)) {
            continue;
        }

        for (size_t j = i + 1; j < originTracks.size(); ++j) {
            track_idx_t track2 = originTracks[j];
            if (muse::contains(processedTracks, track2)) {
                continue;
            }
            if (isUnison(track1, track2, ctx)) {
                processedTracks.insert(track1);
                processedTracks.insert(track2);

                if (!muse::contains(unisonsMap, track1)) {
                    unisonsMap[track1] = { track1, track2 };
                } else {
                    unisonsMap.at(track1).push_back(track2);
                }
            }
        }
    }

    std::map<track_idx_t, TrackGroup> sameVoiceMap;
    for (size_t i = 0; i < originTracks.size(); ++i) {
        track_idx_t track1 = originTracks[i];
        if (muse::contains(processedTracks, track1)) {
            continue;
        }
        processedTracks.insert(track1);

        TrackGroup curTrackGroup = { track1 };
        std::unordered_set<Note*> localUnisonNotes;

        track_idx_t lastInThisVoice = track1;
        for (size_t j = i + 1; j < originTracks.size(); ++j) {
            track_idx_t track2 = originTracks[j];
            if (muse::contains(processedTracks, track2)) {
                continue;
            }
            if (canGoToSameVoice(lastInThisVoice, track2, ctx, curTrackGroup, localUnisonNotes, /*allowUnisonChords*/ false)) {
                processedTracks.insert(track2);
                curTrackGroup.push_back(track2);
                lastInThisVoice = track2;
            } else if (curTrackGroup.size() > 1) {
                break;
            }
        }

        sameVoiceMap.emplace(track1, curTrackGroup);
    }

    SharedTrackMap trackMap;

    std::unordered_set<track_idx_t> assignedTracks;
    track_idx_t lastAssignedTrack = muse::nidx;
    track_idx_t curSharedTrack = p->trackRange().startTrack;

    for (track_idx_t track : originTracks) {
        if (muse::contains(assignedTracks, track)) {
            continue;
        }

        bool canGoOnThisStave = track2voice(curSharedTrack) == 0
                                || lastAssignedTrack == muse::nidx
                                || canGoToSameStave(lastAssignedTrack, track, ctx.style.styleB(Sid::allowVoiceCrossing), ctx);
        if (!canGoOnThisStave) {
            curSharedTrack = trackZeroVoice(curSharedTrack + VOICES);
        }

        if (muse::contains(unisonsMap, track)) {
            for (track_idx_t unisonTrack : unisonsMap[track]) {
                trackMap[unisonTrack] = curSharedTrack;
                assignedTracks.insert(unisonTrack);
                lastAssignedTrack = unisonTrack;
            }
        } else {
            for (track_idx_t sharedVoiceTrack : sameVoiceMap[track]) {
                trackMap[sharedVoiceTrack] = curSharedTrack;
                assignedTracks.insert(sharedVoiceTrack);
                lastAssignedTrack = sharedVoiceTrack;
            }
        }

        track2voice(curSharedTrack) == 0 ? ++curSharedTrack : curSharedTrack = trackZeroVoice(curSharedTrack + VOICES);
    }

    // Origin parts with multiple voices have a stave to themselves, so their other voices go in the same voices of that stave
    return trackMapWithOtherVoices(trackMap, ctx);
}

bool StaveSharingLayout::isEmpty(track_idx_t track, StaveSharingContext& ctx)
{
    for (Segment* seg : ctx.crSegmentsInRange()) {
        ChordRest* cr = toChordRest(seg->element(track));
        if (cr && !(cr->isRest() && toRest(cr)->isFullMeasureRest())) {
            return false;
        }
    }

    return true;
}

bool StaveSharingLayout::hasMultipleVoices(track_idx_t originTrack, StaveSharingContext& ctx)
{
    const staff_idx_t originStaff = track2staff(originTrack);
    for (voice_idx_t voice = 1; voice < VOICES; ++voice) {
        if (!isEmpty(staff2track(originStaff, voice), ctx)) {
            return true;
        }
    }

    return false;
}

SharedTrackMap StaveSharingLayout::trackMapWithOtherVoices(const SharedTrackMap& map, StaveSharingContext& ctx)
{
    // Adds voices 2-4 of each multi-voice origin part, mapped to the same voices of its shared stave
    SharedTrackMap result = map;
    for (const auto& [originTrack, sharedTrack] : map) {
        if (track2voice(originTrack) != 0 || !hasMultipleVoices(originTrack, ctx)) {
            continue;
        }

        const staff_idx_t originStaff = track2staff(originTrack);
        const staff_idx_t sharedStaff = track2staff(sharedTrack);
        for (voice_idx_t voice = 1; voice < VOICES; ++voice) {
            result.emplace(staff2track(originStaff, voice), staff2track(sharedStaff, voice));
        }
    }

    return result;
}

bool StaveSharingLayout::sameInstrument(track_idx_t prevTrack, track_idx_t nextTrack, const Fraction& tick, StaveSharingContext& ctx)
{
    const Staff* nextStaff = ctx.layoutCtx.dom().staff(track2staff(nextTrack));
    const Staff* prevStaff = ctx.layoutCtx.dom().staff(track2staff(prevTrack));

    const Part* nextPart = nextStaff ? nextStaff->part() : nullptr;
    const Part* prevPart = prevStaff ? prevStaff->part() : nullptr;

    const Instrument* nextInstrument = nextPart ? nextPart->instrument(tick) : nullptr;
    const Instrument* prevInstrument = prevPart ? prevPart->instrument(tick) : nullptr;
    if (!nextInstrument || !prevInstrument) {
        return false;
    }

    return nextInstrument->id() == prevInstrument->id() && nextInstrument->transpose() == prevInstrument->transpose();
}

bool StaveSharingLayout::isUnison(track_idx_t prevTrack, track_idx_t nextTrack, StaveSharingContext& ctx)
{
    if (hasMultipleVoices(prevTrack, ctx) || hasMultipleVoices(nextTrack, ctx)) {
        return false;
    }

    for (Segment* segment : ctx.crSegmentsInRange()) {
        if (!sameInstrument(prevTrack, nextTrack, segment->tick(), ctx)) {
            return false;
        }

        ChordRest* cr1 = toChordRest(segment->element(prevTrack));
        ChordRest* cr2 = toChordRest(segment->element(nextTrack));
        if (bool(cr1) != bool(cr2)) {
            return false;
        }

        if (!cr1) {
            continue;
        }

        if (cr1->isChord() != cr2->isChord()) {
            return false;
        }

        if (cr1->durationType() != cr2->durationType() || cr1->actualTicks() != cr2->actualTicks()) {
            return false;
        }

        if (!cr1->isChord()) {
            continue;
        }

        Chord* c1 = toChord(cr1);
        Chord* c2 = toChord(cr2);

        auto checkChordsForUnison = [&](Chord* c1, Chord* c2) {
            if (c1->durationType() != c2->durationType() || c1->noteType() != c2->noteType()) {
                return false;
            }

            const std::vector<Note*>& notes1 = c1->notes();
            const std::vector<Note*>& notes2 = c2->notes();
            // Chords are only combined into one voice by a user track map
            if (notes1.size() != 1 || notes2.size() != 1) {
                return false;
            }

            for (size_t i = 0; i < notes1.size(); ++i) {
                Note* n1 = notes1[i];
                Note* n2 = notes2[i];

                if (!n1->isExactUnison(n2)) {
                    return false;
                }

                if (!checkNoteSpannersForUnison(n1, n2)) {
                    return false;
                }
            }

            if (!checkArticulationsForSameVoice(c1, c2)) {
                return false;
            }

            return true;
        };

        if (!checkChordsForUnison(c1, c2)) {
            return false;
        }

        const std::vector<Chord*>& grace1 = c1->graceNotes();
        const std::vector<Chord*>& grace2 = c2->graceNotes();
        if (grace1.size() != grace2.size()) {
            return false;
        }
        for (size_t i = 0; i < grace1.size(); ++i) {
            if (!checkChordsForUnison(grace1[i], grace2[i])) {
                return false;
            }
        }
    }

    if (!checkClefKeyTimeSigForSameVoice(prevTrack, nextTrack, ctx)) {
        return false;
    }

    for (Segment* segment : ctx.allSegmentsInRange()) {
        if (!checkSegmentForSameVoice(segment, prevTrack, nextTrack)) {
            return false;
        }
    }

    if (!checkSpannersForSameVoice(prevTrack, nextTrack, ctx)) {
        return false;
    }

    return true;
}

bool StaveSharingLayout::canGoToSameVoice(track_idx_t prevTrack, track_idx_t nextTrack, StaveSharingContext& ctx,
                                          const TrackGroup& curTrackGroup, std::unordered_set<Note*>& localUnisonNotes,
                                          bool allowUnisonChords)
{
    // An instrument with multiple voices has a shared stave to itself
    if (hasMultipleVoices(prevTrack, ctx) || hasMultipleVoices(nextTrack, ctx)) {
        return false;
    }

    std::vector<Note*> potentialUnisonNotes;

    for (Segment* segment : ctx.crSegmentsInRange()) {
        if (!sameInstrument(prevTrack, nextTrack, segment->tick(), ctx)) {
            return false;
        }
        ChordRest* cr1 = toChordRest(segment->element(prevTrack));
        ChordRest* cr2 = toChordRest(segment->element(nextTrack));
        if (bool(cr1) != bool(cr2)) {
            return false;
        }

        if (!cr1) {
            continue;
        }

        if (cr1->isChord() != cr2->isChord()) {
            return false;
        }

        if (cr1->durationType() != cr2->durationType() || cr1->actualTicks() != cr2->actualTicks()) {
            return false;
        }

        if (!cr1->isChord()) {
            continue;
        }

        Chord* c1 = toChord(cr1);
        Chord* c2 = toChord(cr2);

        // graceIdx is the index of c1 and c2 in their main chords' grace notes, or nidx for the main chords
        auto checkChordsForSameVoice = [&](Chord* c1, Chord* c2, size_t graceIdx) {
            if (c1->durationType() != c2->durationType() || c1->noteType() != c2->noteType()) {
                return false;
            }

            const std::vector<Note*>& notes1 = c1->notes();
            const std::vector<Note*>& notes2 = c2->notes();
            if (notes1.size() != notes2.size()) {
                return false;
            }

            // An instrument playing chords has a voice to itself, unless a user track map puts it with identical chords
            if (notes1.size() > 1) {
                if (!allowUnisonChords) {
                    return false;
                }
                for (size_t i = 0; i < notes1.size(); ++i) {
                    if (!notes2[i]->isExactUnison(notes1[i])) {
                        return false;
                    }
                }
            }

            for (size_t i = 0; i < notes1.size(); ++i) {
                Note* n1 = notes1[i];
                Note* n2 = notes2[i];

                if (n2->pitch() > n1->pitch()) {
                    return false;
                }

                if (!n2->isExactUnison(n1)) {
                    if (n2->pitch() == n1->pitch() || muse::contains(localUnisonNotes, n1)) {
                        return false;
                    }

                    continue;
                }

                if (!checkNoteSpannersForUnison(n1, n2)) {
                    return false;
                }

                for (track_idx_t track : curTrackGroup) {
                    if (track == prevTrack) {
                        continue;
                    }
                    ChordRest* cr = toChordRest(segment->element(track));
                    if (!cr || !cr->isChord()) {
                        continue;
                    }
                    // Compare with the chord in the same position: the main chord, or the grace chord at graceIdx
                    const Chord* chord = toChord(cr);
                    if (graceIdx != muse::nidx) {
                        const std::vector<Chord*>& graces = chord->graceNotes();
                        chord = graceIdx < graces.size() ? graces[graceIdx] : nullptr;
                    }
                    if (!chord || chord->notes().size() != notes2.size() || !n2->isExactUnison(chord->notes()[i])) {
                        return false;
                    }
                }

                potentialUnisonNotes.push_back(n2);
            }

            return true;
        };

        if (!checkChordsForSameVoice(c1, c2, muse::nidx)) {
            return false;
        }

        const std::vector<Chord*>& grace1 = c1->graceNotes();
        const std::vector<Chord*>& grace2 = c2->graceNotes();
        if (grace1.size() != grace2.size()) {
            return false;
        }
        for (size_t i = 0; i < grace1.size(); ++i) {
            if (!checkChordsForSameVoice(grace1[i], grace2[i], i)) {
                return false;
            }
        }

        if (!checkArticulationsForSameVoice(c1, c2)) {
            return false;
        }
    }

    if (!checkClefKeyTimeSigForSameVoice(prevTrack, nextTrack, ctx)) {
        return false;
    }

    for (Segment* segment : ctx.allSegmentsInRange()) {
        if (!checkSegmentForSameVoice(segment, prevTrack, nextTrack)) {
            return false;
        }
    }

    if (!checkSpannersForSameVoice(prevTrack, nextTrack, ctx)) {
        return false;
    }

    for (Note* unisonNote : potentialUnisonNotes) {
        localUnisonNotes.insert(unisonNote);
    }

    return true;
}

bool StaveSharingLayout::checkSegmentForSameVoice(Segment* segment, track_idx_t prevTrack, track_idx_t nextTrack)
{
    if (segment->header()) {
        return true;
    }

    if (segment->isBreathType()
        && !checkItemsForSameVoice(segment, prevTrack, nextTrack, [](const EngravingItem* item1, const EngravingItem* item2) {
        return toBreath(item1)->symId() == toBreath(item2)->symId();
    })) {
        return false;
    }

    if (!checkSegmentAnnotationsForSameVoice(segment, prevTrack, nextTrack)) {
        return false;
    }

    return true;
}

bool StaveSharingLayout::checkClefKeyTimeSigForSameVoice(track_idx_t prevTrack, track_idx_t nextTrack, const StaveSharingContext& ctx)
{
    if (ctx.crSegments.empty()) {
        return true;
    }

    const Staff* prevStaff = ctx.score->staff(track2staff(prevTrack));
    const Staff* nextStaff = ctx.score->staff(track2staff(nextTrack));

    for (Fraction tick = ctx.sTick; tick < ctx.eTick;
         tick = std::min(prevStaff->nextClefTick(tick), nextStaff->nextClefTick(tick))) {
        if (prevStaff->clefType(tick) != nextStaff->clefType(tick)) {
            return false;
        }
    }

    for (Fraction tick = ctx.sTick; tick < ctx.eTick;
         tick = std::min(prevStaff->nextKeyTick(tick), nextStaff->nextKeyTick(tick))) {
        if (!prevStaff->isDrumStaff(tick) && !nextStaff->isDrumStaff(tick)
            && prevStaff->keySigEvent(tick) != nextStaff->keySigEvent(tick)) {
            return false;
        }
    }

    for (const Measure* m = ctx.score->tick2measure(ctx.sTick); m && m->tick() < ctx.eTick; m = m->nextMeasure()) {
        const TimeSig* prevStaffTimeSig = prevStaff->timeSig(m->tick());
        const TimeSig* nextStaffTimeSig = nextStaff->timeSig(m->tick());
        if (prevStaffTimeSig && nextStaffTimeSig && *prevStaffTimeSig != *nextStaffTimeSig) {
            return false;
        }
    }

    return true;
}

bool StaveSharingLayout::checkSegmentAnnotationsForSameVoice(Segment* segment, track_idx_t prevTrack, track_idx_t nextTrack)
{
    std::multimap<ElementType, EngravingItem*> annotationsOnPrevTrack;
    std::multimap<ElementType, EngravingItem*> annotationsOnNextTrack;

    for (EngravingItem* annotation : segment->annotations()) {
        if (annotation->isInstrumentChange()) {
            // Instrument change labels should not prevent combining
            continue;
        }

        if (annotation->track() == prevTrack) {
            annotationsOnPrevTrack.insert({ annotation->type(), annotation });
        } else if (annotation->track() == nextTrack) {
            annotationsOnNextTrack.insert({ annotation->type(), annotation });
        }
    }

    if (annotationsOnPrevTrack.size() != annotationsOnNextTrack.size()) {
        return false;
    }

    for (auto [type, item] : annotationsOnPrevTrack) {
        auto range = annotationsOnNextTrack.equal_range(type);
        if (range.first == range.second) {
            // No annotation of this type exists in nextTrack
            return false;
        }

        if (muse::contains(TEXTBASE_TYPES, type)) {
            EngravingItem* matchingAnnotation = nullptr;
            for (auto i = range.first; i != range.second; ++i) {
                EngravingItem* nextItem = i->second;
                if (nextItem->type() == type && toTextBase(item)->xmlText() == toTextBase(nextItem)->xmlText()) {
                    matchingAnnotation = nextItem;
                    break;
                }
            }

            if (!matchingAnnotation) {
                return false;
            }
        }

        // TODO: other types will probably need other checks
    }

    return true;
}

bool StaveSharingLayout::checkItemsForSameVoice(Segment* segment, track_idx_t prevTrack, track_idx_t nextTrack,
                                                const std::function<bool(const EngravingItem*, const EngravingItem*)>& isEqual)
{
    EngravingItem* item1 = segment->element(prevTrack);
    EngravingItem* item2 = segment->element(nextTrack);

    if (bool(item1) != bool(item2)) {
        return false;
    }

    if (item1 && !isEqual(item1, item2)) {
        return false;
    }

    return true;
}

bool StaveSharingLayout::checkNoteSpannersForUnison(const Note* note1, const Note* note2)
{
    const Tie* tieBack1 = note1->tieBack();
    const Tie* tieBack2 = note2->tieBack();
    if (bool(tieBack1) != bool(tieBack2)) {
        return false;
    }
    if (tieBack1 && bool(tieBack1->startElement()) != bool(tieBack2->startElement())) {
        return false;
    }

    const Tie* tieFor1 = note1->tieFor();
    const Tie* tieFor2 = note2->tieFor();
    if (bool(tieFor1) != bool(tieFor2)) {
        return false;
    }
    if (tieFor1 && bool(tieFor1->endElement()) != bool(tieFor2->endElement())) {
        return false;
    }

    const std::vector<Spanner*>& spannerBack1 = note1->spannerBack();
    const std::vector<Spanner*>& spannerBack2 = note2->spannerBack();
    if (spannerBack1.size() != spannerBack2.size()) {
        return false;
    }

    for (Spanner* sp1 : spannerBack1) {
        auto i = std::find_if(spannerBack2.begin(), spannerBack2.end(), [sp1](Spanner* sp2) { return sp2->type() == sp1->type(); });
        if (i == spannerBack2.end()) {
            return false;
        }

        Spanner* sp2 = *i;
        if (bool(sp1->startElement()) != bool(sp2->startElement())) {
            return false;
        }
    }

    const std::vector<Spanner*>& spannerFor1 = note1->spannerFor();
    const std::vector<Spanner*>& spannerFor2 = note2->spannerFor();
    if (spannerFor1.size() != spannerFor2.size()) {
        return false;
    }

    for (Spanner* sp1 : spannerFor1) {
        auto i = std::find_if(spannerFor2.begin(), spannerFor2.end(), [sp1](Spanner* sp2) { return sp2->type() == sp1->type(); });
        if (i == spannerFor2.end()) {
            return false;
        }

        Spanner* sp2 = *i;
        if (bool(sp1->endElement()) != bool(sp2->endElement())) {
            return false;
        }
    }

    return true;
}

bool StaveSharingLayout::checkSpannersForSameVoice(track_idx_t prevTrack, track_idx_t nextTrack, StaveSharingContext& ctx)
{
    std::multimap<ElementType, Spanner*> spannersOnPrevTrack;
    std::multimap<ElementType, Spanner*> spannersOnNextTrack;

    for (Spanner* spanner : ctx.overlappingSpanners) {
        const bool hasOverlap = spanner->tick() < ctx.eTick && spanner->tick2() >= ctx.sTick;
        if (!hasOverlap) {
            continue;
        }
        if (spanner->track() == prevTrack) {
            spannersOnPrevTrack.insert({ spanner->type(), spanner });
        } else if (spanner->track() == nextTrack) {
            spannersOnNextTrack.insert({ spanner->type(), spanner });
        }
    }

    if (spannersOnPrevTrack.size() != spannersOnNextTrack.size()) {
        return false;
    }

    for (auto [type, spanner] : spannersOnPrevTrack) {
        auto range = spannersOnNextTrack.equal_range(type);
        if (range.first == range.second) {
            // No spanner of this type exists in nextTrack
            return false;
        }

        Spanner* matchingSpanner = nullptr;
        for (auto i = range.first; i != range.second; ++i) {
            Spanner* nextSpanner = i->second;
            if (nextSpanner->tick() == spanner->tick() && nextSpanner->ticks() == spanner->ticks()) {
                matchingSpanner = nextSpanner;
                break;
            }
        }

        if (!matchingSpanner) {
            return false;
        }
    }

    return true;
}

bool StaveSharingLayout::checkArticulationsForSameVoice(Chord* chord1, Chord* chord2)
{
    const std::vector<Articulation*>& articulations1 = chord1->articulations();
    const std::vector<Articulation*>& articulations2 = chord2->articulations();

    if (articulations1.size() != articulations2.size()) {
        return false;
    }

    for (size_t i = 0; i < articulations1.size(); ++i) {
        Articulation* art1 = articulations1[i];
        Articulation* art2 = articulations2[i];
        if (art1->subtype() != art2->subtype()) {
            return false;
        }
    }

    return true;
}

bool StaveSharingLayout::canGoToSameStave(track_idx_t prevTrack, track_idx_t nextTrack, bool allowVoiceCrossing, StaveSharingContext& ctx)
{
    // An instrument with multiple voices has a shared stave to itself
    if (hasMultipleVoices(prevTrack, ctx) || hasMultipleVoices(nextTrack, ctx)) {
        return false;
    }

    if (!checkClefKeyTimeSigForSameVoice(prevTrack, nextTrack, ctx)) {
        return false;
    }

    for (Segment* segment : ctx.allSegmentsInRange()) {
        if (!sameInstrument(prevTrack, nextTrack, segment->tick(), ctx)) {
            return false;
        }

        if (segment->header()) {
            continue;
        }

        if (!segment->isChordRestType() || allowVoiceCrossing) {
            continue;
        }
        ChordRest* cr1 = toChordRest(segment->element(prevTrack));
        ChordRest* cr2 = toChordRest(segment->element(nextTrack));
        if (cr1 && cr2 && cr1->isChord() && cr2->isChord()) {
            Chord* c1 = toChord(cr1);
            Chord* c2 = toChord(cr2);
            if (c2->upNote()->pitch() > c1->downNote()->pitch()) {
                return false;
            }
        }
    }

    return true;
}

void StaveSharingLayout::updateNotation(StaveSharingContext& ctx)
{
    // 0. Compute segments to update (if possible update only last measure)
    computeSegmentsToUpdate(ctx);

    // 1. Disconnect the shared notation from the origin
    disconnectAll(ctx);

    // 2. Recompute shared notation and reconnect
    makeSharedNotation(ctx);

    // 3. Remove from shared notation any item that wasn't reconnected
    cleanup(ctx);
}

void StaveSharingLayout::computeSegmentsToUpdate(StaveSharingContext& ctx)
{
    if (!ctx.updateForLastAdded || ctx.trackMapChanged) {
        ctx.segmentsToUpdate = ctx.allSegments;
        ctx.crSegmentsToUpdate = ctx.crSegments;
        return;
    }

    ctx.segmentsToUpdate.clear();
    ctx.crSegmentsToUpdate.clear();
    Measure* measure = ctx.measureToUpdate ? ctx.measureToUpdate : ctx.crSegments.back()->measure();
    for (Segment& seg : measure->segments()) {
        ctx.segmentsToUpdate.push_back(&seg);
        if (seg.isChordRestType()) {
            ctx.crSegmentsToUpdate.push_back(&seg);
        }
    }
}

void StaveSharingLayout::disconnectAll(StaveSharingContext& ctx)
{
    SharedPart* p = ctx.curSharedPart;

    const TrackRange range = p->trackRange();

    ctx.oldStaveSharingLabels.clear();
    ctx.updatedStaveSharingLabels.clear();
    ctx.oldStaveSharingChanges.clear();
    ctx.updatedStaveSharingChanges.clear();

    for (Segment* seg : ctx.segmentsToUpdate) {
        for (EngravingItem* item : seg->annotations()) {
            if (!item->systemFlag() && item->track() >= range.startTrack && item->track() < range.endTrack) {
                EngravingItem::disconnectAllOriginItems(item);

                // Non-unison labels are managed by updateNonUnisonLabels
                if (item->isStaveSharingLabel() && !toStaveSharingLabel(item)->isNonUnison()) {
                    ctx.oldStaveSharingLabels.push_back(toStaveSharingLabel(item));
                }
                if (item->isStaveSharingChange()) {
                    ctx.oldStaveSharingChanges.push_back(toStaveSharingChange(item));
                }
            }
        }

        if (isSystemHeaderSegment(seg, ctx.systemStartTick)) {
            continue;
        }

        if (seg->isType(SegmentType::Breath | SegmentType::Clef | SegmentType::TimeSig | SegmentType::KeySig)) {
            for (track_idx_t track = range.startTrack; track < range.endTrack; ++track) {
                EngravingItem* item = seg->element(track);
                if (!item) {
                    continue;
                }
                EngravingItem::disconnectAllOriginItems(item);
            }
            continue;
        }

        if (!seg->isChordRestType()) {
            continue;
        }

        for (track_idx_t track = range.startTrack; track < range.endTrack; ++track) {
            ChordRest* cr = toChordRest(seg->element(track));
            if (!cr) {
                continue;
            }

            for (DurationElement* de = cr; de;) {
                Tuplet* tuplet = de->tuplet();
                if (!tuplet) {
                    break;
                }

                if (de == tuplet->elements().front()) {
                    EngravingItem::disconnectAllOriginItems(tuplet);
                }
                de = tuplet;
            }

            if (cr->isRest()) {
                EngravingItem::disconnectAllOriginItems(cr);
            }

            if (cr->isChord()) {
                auto disconnectChord = [&](Chord* c) {
                    for (Note* note : c->notes()) {
                        EngravingItem::disconnectAllOriginItems(note);

                        if (Tie* tieFor = note->tieFor(); tieFor && !tieFor->endNote()) { // if it does have endNote it will be disconnected when we process that note
                            EngravingItem::disconnectAllOriginItems(tieFor);
                        }

                        for (Spanner* spannerFor : note->spannerFor()) {
                            if (!spannerFor->endElement()) {
                                EngravingItem::disconnectAllOriginItems(spannerFor); // if it does have endElement it will be disconnected when we process that note
                            }
                        }

                        if (Tie* tieBack = note->tieBack()) {
                            EngravingItem::disconnectAllOriginItems(tieBack);
                        }

                        for (Spanner* spannerBack : note->spannerBack()) {
                            EngravingItem::disconnectAllOriginItems(spannerBack);
                        }
                    }

                    for (Articulation* art : c->articulations()) {
                        EngravingItem::disconnectAllOriginItems(art);
                    }
                };

                Chord* c = toChord(cr);
                disconnectChord(c);

                for (Chord* grace : c->graceNotes()) {
                    disconnectChord(grace);
                }
            }
        }
    }

    for (Spanner* spanner : ctx.overlappingSpanners) {
        if (!spanner->systemFlag() && spanner->track() >= range.startTrack && spanner->track() < range.endTrack) {
            EngravingItem::disconnectAllOriginItems(spanner);
        }
    }
}

void StaveSharingLayout::makeSharedNotation(StaveSharingContext& ctx)
{
    syncSharedClefKeyTimeSigs(ctx);
    makeSharedChordRests(ctx);
    makeSharedBreaths(ctx);
    makeSharedAnnotations(ctx);
    makeSharedSpanners(ctx);
    makeStaveSharingLabels(ctx);
    makeStaveSharingChanges(ctx);
}

void StaveSharingLayout::syncSharedClefKeyTimeSigs(StaveSharingContext& ctx)
{
    // Removing a shared clef or key sig erases its entry from the shared staff's list,
    // so the lists can only be rebuilt once the stale items are gone
    removeStaleClefKeyTimeSigs(ctx);
    updateStaffClefKeyMaps(ctx);
    makeAllClefKeyTimeSigs(ctx);
}

std::vector<std::pair<Fraction, Fraction> > StaveSharingLayout::mappingRanges(const StaveSharingContext& ctx)
{
    // Split sTick -> eTick into ranges with a single track mapping
    std::vector<Fraction> starts { ctx.sTick };
    for (const auto& [tick, state] : ctx.curSharedPart->staveSharingStatesBetweenTicks(ctx.sTick, ctx.eTick)) {
        if (tick != ctx.sTick) {
            starts.push_back(tick);
        }
    }

    std::vector<std::pair<Fraction, Fraction> > ranges;
    for (size_t i = 0; i < starts.size(); ++i) {
        ranges.emplace_back(starts[i], i + 1 < starts.size() ? starts[i + 1] : ctx.eTick);
    }
    return ranges;
}

track_idx_t StaveSharingLayout::firstMappingInSystem(staff_idx_t sharedStaffIdx, const Fraction& tick, const StaveSharingContext& ctx)
{
    // The origin track mapped to the shared staff at tick, if nothing is mapped to it from the system start up to tick

    if (tick <= ctx.systemStartTick) {
        return muse::nidx;
    }

    auto originTrackForStaff = [sharedStaffIdx](const StaveSharingState& state) {
        for (const auto& [originTrack, sharedTrack] : state.sharedTrackMap()) {
            if (track2staff(sharedTrack) == sharedStaffIdx) {
                return originTrack;
            }
        }
        return muse::nidx;
    };

    if (originTrackForStaff(ctx.curStaveSharingState(ctx.systemStartTick)) != muse::nidx) {
        return muse::nidx;
    }
    for (const auto& [stateTick, state] : ctx.curSharedPart->staveSharingStatesBetweenTicks(ctx.systemStartTick, tick)) {
        if (originTrackForStaff(state) != muse::nidx) {
            return muse::nidx;
        }
    }
    return originTrackForStaff(ctx.curStaveSharingState(tick));
}

bool StaveSharingLayout::showsFirstMappingAtSystemStart(staff_idx_t sharedStaffIdx, const Fraction& tick, const StaveSharingContext& ctx)
{
    // True if the shared staff is first mapped in the system at tick, and that origin has no clef or key change
    // since the system start, so the system start can show its clef and key at tick

    const track_idx_t originTrack = firstMappingInSystem(sharedStaffIdx, tick, ctx);
    if (originTrack == muse::nidx) {
        return false;
    }
    const Staff* originStaff = ctx.score->staff(track2staff(originTrack));
    auto changesBefore = [&](const auto& list) {
        auto it = list.upper_bound(ctx.systemStartTick.ticks());
        return it != list.end() && it->first < tick.ticks();
    };
    return !changesBefore(originStaff->clefList()) && !changesBefore(originStaff->keyList());
}

void StaveSharingLayout::updateStaffClefKeyMaps(StaveSharingContext& ctx)
{
    // Rebuild the shared staves' clef and key lists over sTick -> eTick from their origin staves.
    // Erase the range first so we don't hold stale entries from a previous mapping.

    // Snapshot the system start, so we can tell whether the header needs updating
    std::vector<std::pair<ClefTypeList, KeySigEvent> > oldSystemStart;
    for (const Staff* sharedStaff : ctx.curSharedPart->staves()) {
        oldSystemStart.emplace_back(sharedStaff->clefType(ctx.systemStartTick), sharedStaff->keySigEvent(ctx.systemStartTick));
    }

    for (Staff* sharedStaff : ctx.curSharedPart->staves()) {
        ClefList& sharedClefList = sharedStaff->clefList();
        KeyList& sharedKeyList = sharedStaff->keyList();
        sharedClefList.erase(sharedClefList.lower_bound(ctx.sTick.ticks()), sharedClefList.lower_bound(ctx.eTick.ticks()));
        sharedKeyList.erase(sharedKeyList.lower_bound(ctx.sTick.ticks()), sharedKeyList.lower_bound(ctx.eTick.ticks()));
    }

    // A staff first mapped mid-system starts the system with the clef & key of its first origin
    std::set<staff_idx_t> stavesWithSystemStartSet;

    // Copy each range from the origin staves mapped in it
    for (const auto& [rangeStart, rangeEnd] : mappingRanges(ctx)) {
        auto copyRange = [&rangeStart, &rangeEnd](auto& sharedList, const auto& originList) {
            sharedList.insert(originList.upper_bound(rangeStart.ticks()), originList.lower_bound(rangeEnd.ticks()));
        };

        for (const auto& [originTrack, sharedTrack] : ctx.curStaveSharingState(rangeStart).sharedTrackMap()) {
            Staff* originStaff = ctx.score->staff(track2staff(originTrack));
            Staff* sharedStaff = ctx.score->staff(track2staff(sharedTrack));

            if (!muse::contains(stavesWithSystemStartSet, sharedStaff->idx())
                && firstMappingInSystem(sharedStaff->idx(), rangeStart, ctx) != muse::nidx) {
                // Take the clef & key the origin has at rangeStart, or at the system start if it changes them in between
                const Fraction originTick = showsFirstMappingAtSystemStart(sharedStaff->idx(), rangeStart, ctx)
                                            ? rangeStart : ctx.systemStartTick;
                // The system start may be outside the erased range, so overwrite it
                sharedStaff->clefList().insert_or_assign(ctx.systemStartTick.ticks(), originStaff->clefType(originTick));
                sharedStaff->keyList().insert_or_assign(ctx.systemStartTick.ticks(), originStaff->keySigEvent(originTick));
                stavesWithSystemStartSet.insert(sharedStaff->idx());
            }

            // Always set clef & key signature when a new mapping occurs
            sharedStaff->clefList().try_emplace(rangeStart.ticks(), originStaff->clefType(rangeStart));
            sharedStaff->keyList().try_emplace(rangeStart.ticks(), originStaff->keySigEvent(rangeStart));

            copyRange(sharedStaff->clefList(), originStaff->clefList());
            copyRange(sharedStaff->keyList(), originStaff->keyList());
        }
    }

    for (size_t i = 0; i < ctx.curSharedPart->nstaves(); ++i) {
        const Staff* sharedStaff = ctx.curSharedPart->staff(i);
        const std::pair<ClefTypeList, KeySigEvent> newSystemStart { sharedStaff->clefType(ctx.systemStartTick),
                                                                    sharedStaff->keySigEvent(ctx.systemStartTick) };
        if (newSystemStart != oldSystemStart.at(i)) {
            ctx.systemStartClefKeyChanged = true;
        }
    }
}

EngravingItem* StaveSharingLayout::makeSharedItem(EngravingItem* originItem, EngravingItem* possibleSharedItem, track_idx_t sharedTrack,
                                                  EngravingObject* sharedParent,
                                                  const std::function<bool(const EngravingItem*, const EngravingItem*)>& isEqual)
{
    // Get a shared item by either reusing an existing or creating a new one
    // Connect it to the origin item and return it
    Score* score = originItem->score();

    EngravingItem* sharedItem = nullptr;
    if (possibleSharedItem) {
        // A generated item isn't saved, and a generated clef or key sig doesn't update the staff's lists, so it can't stand in for a user's item
        if (!possibleSharedItem->generated() && isEqual(originItem, possibleSharedItem)) {
            sharedItem = possibleSharedItem;
        } else {
            score->undoRemoveElement(possibleSharedItem);
        }
    }

    if (!sharedItem) {
        sharedItem = originItem->clone();
        sharedItem->setTrack(sharedTrack);
        sharedItem->setOwnershipParent(sharedParent);
        score->undoAddElement(sharedItem);
    }

    EngravingItem::connectSharedItem(sharedItem, originItem);

    return sharedItem;
}

static Segment* findUserItemSegment(SegmentType type, const Fraction& tick, track_idx_t track, const Fraction& systemStartTick,
                                    const Score* score)
{
    // A clef at the start of a measure can be at the end of the previous one, unless that is in the previous system
    Measure* m = score->tick2measure(tick);
    if (!m) {
        return nullptr;
    }
    Measure* prevMeasure = m->prevMeasure();
    const bool checkPrevMeasure = type == SegmentType::Clef && tick == m->tick() && tick != systemStartTick && prevMeasure;
    auto hasUserItem = [track, systemStartTick](const Segment* seg) -> bool {
        if (!seg) {
            return false;
        }
        const EngravingItem* item = seg->element(track);
        return item && !item->generated() && !isSystemHeaderSegment(seg, systemStartTick);
    };
    Segment* prevMeasureSeg = checkPrevMeasure ? prevMeasure->findSegment(type, tick) : nullptr;
    if (hasUserItem(prevMeasureSeg)) {
        return prevMeasureSeg;
    }

    Segment* measureSeg = m->findSegment(type, tick);
    if (hasUserItem(measureSeg)) {
        return measureSeg;
    }

    return nullptr;
}

void StaveSharingLayout::removeStaleClefKeyTimeSigs(StaveSharingContext& ctx)
{
    // disconnectAll has run, so keep a real shared item only if its mapped origin has a user item in the same segment
    // makeAllClefKeyTimeSigs reconnects it, so it isn't removed and recreated on every layout

    const TrackRange range = ctx.curSharedPart->trackRange();

    for (Segment* seg : ctx.segmentsToUpdate) {
        if (!seg->isType(SegmentType::Clef | SegmentType::KeySig | SegmentType::TimeSig)
            || isSystemHeaderSegment(seg, ctx.systemStartTick)) {
            continue;
        }

        if (seg->isKeySigType() && seg->header()) {
            // Left over from when this measure started a system
            MeasureLayout::removeHeaderKeySigs(seg);
        }

        // An end of system clef belongs to the map before eTick, not the next system's
        const Fraction stateTick = seg->tick() == ctx.eTick ? seg->tick() - Fraction::eps() : seg->tick();
        std::unordered_map<track_idx_t, std::vector<track_idx_t> > originTracksForShared;
        std::unordered_set<staff_idx_t> mappedSharedStaves;
        for (const auto& [originTrack, sharedTrack] : ctx.curStaveSharingState(stateTick).sharedTrackMap()) {
            originTracksForShared[sharedTrack].push_back(originTrack);
            mappedSharedStaves.insert(track2staff(sharedTrack));
        }

        for (track_idx_t track = range.startTrack; track < range.endTrack; ++track) {
            EngravingItem* item = seg->element(track);
            if (!item) {
                continue;
            }
            if (item->generated()) {
                ctx.score->undoRemoveElement(item);
                continue;
            }
            const std::vector<track_idx_t> originTracks = muse::value(originTracksForShared, track, std::vector<track_idx_t> {});
            const bool originHasItem = muse::contains_if(originTracks, [seg](track_idx_t originTrack) {
                const EngravingItem* originItem = seg->element(originTrack);
                return originItem && !originItem->generated();
            });
            if (originHasItem) {
                // The system start already shows the origin's clef & key at the tick a staff is first mapped at
                if (!item->isTimeSig() && showsFirstMappingAtSystemStart(track2staff(track), seg->tick(), ctx)) {
                    ctx.score->undoRemoveElement(item);
                }
                continue;
            }
            // Keep key and time signatures applying to all staves
            // These will have no linked origin item but will not be generated (as they were created by the user at the same time as those on origin staves were)
            if ((item->isKeySig() || item->isTimeSig()) && !muse::contains(mappedSharedStaves, track2staff(track))) {
                continue;
            }
            ctx.score->undoRemoveElement(item);
        }
    }
}

static Segment* getGeneratedItemSegment(Measure* m, SegmentType type, const Fraction& tick)
{
    // A segment created here isn't on the undo stack, so mark it generated so that undoRemoveElement removes it without recording it
    Segment* seg = m->findSegment(type, tick);
    if (!seg) {
        seg = m->getSegment(type, tick);
        seg->setGenerated(true);
    }
    return seg;
}

void StaveSharingLayout::makeAllClefKeyTimeSigs(StaveSharingContext& ctx)
{
    // Create clefs, key and time signatures where needed. There are 3 kinds of these items
    // 1. Key & time signatures added by the user - these are added to all staves including shared at edit time. Leave these in place
    // 2. Local clef, key and time signatures - these must be copied from items on origin staves in the same segment
    // 3. Clef, key and time signature changes which happen due to sharing changes. There is no corresponding item on the origin stave, so create a generated one
    // Finally, clefs, keys and time signatures which are usually generated (courtesies and headers) will be created like normal later on in the layout

    for (const auto& [rangeStart, rangeEnd] : mappingRanges(ctx)) {
        Measure* m = ctx.score->tick2measure(rangeStart);
        if (!m) {
            continue;
        }
        const Fraction& tick = rangeStart;
        const bool atSystemStart = tick == ctx.systemStartTick;
        const bool atMeasureStart = tick == m->tick();
        Measure* prevMeasure = m->prevMeasure();
        const Fraction prevTick = tick - Fraction::eps();

        for (const auto& [originTrack, track] : ctx.curStaveSharingState(tick).sharedTrackMap()) {
            if (track2voice(track) != 0) {
                // Clefs, key, and time signatures can only appear in the 1st voice
                // At this point, any items in subsequent voices should match what is in voice 1
                continue;
            }
            Staff* originStaff = ctx.score->staff(track2staff(originTrack));
            Staff* sharedStaff = ctx.score->staff(track2staff(track));

            // A staff first mapped mid-system starts the system with its first origin's clef and key, even at the start of the score,
            // so they aren't restated at tick. Not if the origin changes either of them in between
            const bool arrivalShownAtSystemStart = showsFirstMappingAtSystemStart(sharedStaff->idx(), tick, ctx);

            // Copy the origin's items in this range
            std::set<Fraction> itemTicks { tick };
            auto addListTicks = [&](const auto& list) {
                for (auto it = list.lower_bound(tick.ticks()); it != list.end() && it->first < rangeEnd.ticks(); ++it) {
                    itemTicks.insert(Fraction::fromTicks(it->first));
                }
            };
            addListTicks(originStaff->clefList());
            addListTicks(originStaff->keyList());
            addListTicks(originStaff->timeSigList());

            auto copyOriginItem = [&](SegmentType type, const Fraction& itemTick,
                                      const std::function<bool(const EngravingItem*, const EngravingItem*)>& isEqual) {
                Segment* seg = findUserItemSegment(type, itemTick, originTrack, ctx.systemStartTick, ctx.score);
                if (seg) {
                    makeSharedItem(seg->element(originTrack), seg->element(track), track, seg, isEqual);
                }
            };
            for (const Fraction& itemTick : itemTicks) {
                if (!arrivalShownAtSystemStart || itemTick != tick) {
                    copyOriginItem(SegmentType::Clef, itemTick, clefsEqual);
                    copyOriginItem(SegmentType::KeySig, itemTick, keySigsEqual);
                }
                copyOriginItem(SegmentType::TimeSig, itemTick, timeSigsEqual);
            }

            // Generate an item where the new mapping changes the value and nothing was copied
            if (tick.isZero()) {
                continue;
            }

            if (!atSystemStart && sharedStaff->clefType(prevTick) != sharedStaff->clefType(tick)) {
                // A clef at the start of a measure goes at the end of the previous one
                Segment* endOfPrevSeg = atMeasureStart && prevMeasure ? prevMeasure->findSegment(SegmentType::Clef, tick) : nullptr;
                Segment* inMeasureSeg = m->findSegment(SegmentType::Clef, tick);
                const bool hasClef = (endOfPrevSeg && endOfPrevSeg->element(track)) || (inMeasureSeg && inMeasureSeg->element(track));
                if (!hasClef) {
                    Segment* seg = getGeneratedItemSegment(atMeasureStart && prevMeasure ? prevMeasure : m, SegmentType::Clef, tick);
                    Clef* clef = Factory::createClef(seg);
                    clef->setTrack(track);
                    clef->setGenerated(true);
                    clef->setSmall(true);
                    clef->setClefType(sharedStaff->clefType(tick));
                    seg->add(clef);
                    seg->setEnabled(true);
                }
            }

            const bool keyChanged = sharedStaff->keySigEvent(prevTick) != sharedStaff->keySigEvent(tick);
            if (!atSystemStart && sharedStaff->isPitchedStaff(tick) && keyChanged) {
                Segment* seg = getGeneratedItemSegment(m, SegmentType::KeySig, tick);
                const bool headerShowsKey = isSystemHeaderSegment(seg, ctx.systemStartTick);
                if (seg->header() && !headerShowsKey) {
                    MeasureLayout::removeHeaderKeySigs(seg);
                }
                if (!headerShowsKey && !seg->element(track)) {
                    KeySig* keySig = Factory::createKeySig(seg);
                    keySig->setTrack(track);
                    keySig->setGenerated(true);
                    keySig->setKeySigEvent(sharedStaff->keySigEvent(tick));
                    seg->add(keySig);
                    seg->setEnabled(true);
                }
            }

            const TimeSig* prevTimeSig = sharedStaff->timeSig(prevTick);
            // The shared stave's own time signatures before this range are already correct, but not those from tick on
            const TimeSig* timeSig = originStaff->timeSig(tick);
            const bool timeSigChanged = timeSig && prevTimeSig != timeSig && (!prevTimeSig || *prevTimeSig != *timeSig);
            if (atMeasureStart && timeSigChanged) {
                Segment* seg = getGeneratedItemSegment(m, SegmentType::TimeSig, tick);
                if (!seg->element(track)) {
                    TimeSig* sharedTimeSig = timeSig->clone();
                    sharedTimeSig->setTrack(track);
                    sharedTimeSig->setGenerated(true);
                    sharedTimeSig->setOwnershipParent(seg);
                    seg->add(sharedTimeSig);
                    seg->setEnabled(true);
                }
            }
        }
    }
}

void StaveSharingLayout::makeSharedChordRests(StaveSharingContext& ctx)
{
    Score* score = ctx.score;

    ctx.sharedUnisonNotes.clear();

    for (Segment* seg : ctx.crSegmentsToUpdate) {
        for (const auto& [originTrack, sharedTrack] : ctx.curStaveSharingState(seg->tick()).sharedTrackMap()) {
            ChordRest* originCR = toChordRest(seg->element(originTrack));
            if (!originCR) {
                continue;
            }

            ChordRest* sharedCR = toChordRest(seg->element(sharedTrack));
            if (sharedCR) {
                bool sameType = sharedCR->type() == originCR->type();
                bool sameDuration = sharedCR->durationType() == originCR->durationType()
                                    && sharedCR->actualTicks() == originCR->actualTicks();
                if (!(sameType && sameDuration)) {
                    score->undoRemoveElement(sharedCR);
                    sharedCR = nullptr;
                }
            }

            bool barRestInSecVoice = originCR->isRest() && toRest(originCR)->isFullMeasureRest() && track2voice(sharedTrack) != 0;
            if (barRestInSecVoice) {
                continue;
            }

            if (!sharedCR) {
                sharedCR = toChordRest(originCR->clone());
                sharedCR->setTrack(sharedTrack);
                sharedCR->setOwnershipParent(seg);
                score->undoAddElement(sharedCR);
            }

            DurationElement* sharedDE = sharedCR;
            for (DurationElement* originDE = originCR; originDE;) {
                Tuplet* originTuplet = originDE->tuplet();
                if (!originTuplet) {
                    break;
                }

                Tuplet* sharedTuplet = nullptr;
                if (originDE == originTuplet->elements().front()) {
                    sharedTuplet = sharedDE->tuplet();
                    if (!sharedTuplet) {
                        sharedTuplet = toTuplet(originTuplet->clone());
                        sharedTuplet->setTrack(sharedTrack);
                        sharedTuplet->setOwnershipParent(originTuplet->measure());
                        score->undoAddElement(sharedTuplet);
                    }
                } else {
                    sharedTuplet = toTuplet(originTuplet->sharedItem());
                }

                IF_ASSERT_FAILED(sharedTuplet) {
                    break;
                }

                EngravingItem::connectSharedItem(sharedTuplet, originTuplet);

                if (!sharedTuplet->contains(sharedDE)) {
                    sharedTuplet->add(sharedDE);
                }

                originDE = originTuplet;
                sharedDE = sharedTuplet;
            }

            if (originCR->isRest()) {
                EngravingItem::connectSharedItem(sharedCR, originCR);
            }

            if (!originCR->isChord()) {
                continue;
            }

            auto makeSharedNotes = [&](Chord* originChord, Chord* sharedChord) {
                // Each note of the origin chord needs its own shared note
                std::unordered_set<Note*> usedSharedNotes;
                for (Note* originNote : originChord->notes()) {
                    Note* sharedNote = nullptr;
                    for (Note* n : sharedChord->notes()) {
                        if (n->isExactUnison(originNote) && !muse::contains(usedSharedNotes, n)) {
                            sharedNote = n;
                            break;
                        }
                    }

                    if (!sharedNote) {
                        sharedNote = originNote->clone();
                        sharedNote->setTrack(sharedTrack);
                        sharedNote->setOwnershipParent(sharedChord);
                        score->undoAddElement(sharedNote);
                    }
                    usedSharedNotes.insert(sharedNote);

                    EngravingItem::connectSharedItem(sharedNote, originNote);

                    if (sharedNote->originItems().size() > 1) {
                        ctx.sharedUnisonNotes.insert(sharedNote);
                    }

                    makeSharedTiesAndNoteSpanners(originNote, sharedNote);
                }

                makeSharedArticulations(originChord, sharedChord);
            };

            Chord* originChord = toChord(originCR);
            Chord* sharedChord = toChord(sharedCR);

            makeSharedNotes(originChord, sharedChord);

            const std::vector<Chord*>& originGraces = originChord->graceNotes();
            const std::vector<Chord*>& sharedGraces = sharedChord->graceNotes();
            for (size_t i = 0; i < originGraces.size(); ++i) {
                Chord* originGrace = originGraces[i];
                Chord* sharedGrace = i < sharedGraces.size() ? sharedGraces[i] : nullptr;
                if (!sharedGrace) {
                    sharedGrace = toChord(originGrace->clone());
                    sharedGrace->setTrack(sharedTrack);
                    sharedGrace->setOwnershipParent(sharedChord);
                    score->undoAddElement(sharedGrace);
                }

                makeSharedNotes(originGrace, sharedGrace);
            }
        }
    }
}

void StaveSharingLayout::makeSharedBreaths(StaveSharingContext& ctx)
{
    for (Segment* seg : ctx.segmentsToUpdate) {
        std::vector<EngravingItem*> sharedBreaths;
        if (!seg->isBreathType()) {
            continue;
        }

        const SharedTrackMap& trackMap = ctx.curStaveSharingState(seg->tick()).sharedTrackMap();
        if (trackMap.empty()) {
            continue;
        }
        track_idx_t startOriginTrack = trackMap.begin()->first;
        track_idx_t endOriginTrack = trackMap.rbegin()->first;

        for (const auto& [originTrack, sharedTrack] : trackMap) {
            Breath* originBreath = toBreath(seg->element(originTrack));
            if (!originBreath) {
                continue;
            }

            EngravingItem* sharedBreath = makeSharedItem(originBreath, seg->element(sharedTrack), sharedTrack, seg,
                                                         [](const EngravingItem* origin, const EngravingItem* shared) {
                return toBreath(shared)->symId() == toBreath(origin)->symId();
            });
            sharedBreaths.push_back(sharedBreath);
        }
        manageVoicePropertyAndTrackForSharedItems(sharedBreaths, startOriginTrack, endOriginTrack, trackMap);
    }
}

void StaveSharingLayout::makeSharedArticulations(Chord* originChord, Chord* sharedChord)
{
    Score* score = originChord->score();

    for (Articulation* originArt : originChord->articulations()) {
        Articulation* sharedArt = nullptr;
        for (Articulation* possibleSharedArt : sharedChord->articulations()) {
            if (possibleSharedArt->subtype() == originArt->subtype()) {
                sharedArt = possibleSharedArt;
                break;
            }
        }

        if (!sharedArt) {
            sharedArt = originArt->clone();
            sharedArt->setTrack(sharedChord->track());
            sharedArt->setOwnershipParent(sharedChord);

            score->undoAddElement(sharedArt);
        }

        EngravingItem::connectSharedItem(sharedArt, originArt);
    }
}

void StaveSharingLayout::makeSharedTiesAndNoteSpanners(Note* originNote, Note* sharedNote)
{
    Score* score = originNote->score();

    Tie* tieBack = originNote->tieBack();
    if (tieBack) {
        Note* sharedStartNote = tieBack->startNote() ? toNote(tieBack->startNote()->sharedItem()) : nullptr;
        Tie* sharedTieBack = sharedNote->tieBack();

        // The start note has changed for this tie and it is stale, remove it first
        if (sharedTieBack && sharedTieBack->startNote() != sharedStartNote) {
            score->undoRemoveElement(sharedTieBack);
            sharedTieBack = nullptr;
        }

        if (!sharedTieBack) {
            // We are replacing a stale tie, remove it first
            if (Tie* staleTieFor = sharedStartNote ? sharedStartNote->tieFor() : nullptr) {
                score->undoRemoveElement(staleTieFor);
            }

            sharedTieBack = toTie(tieBack->clone());
            sharedTieBack->setNoteSpan(sharedStartNote, sharedNote);

            score->undoAddElement(sharedTieBack);
        }

        EngravingItem::connectSharedItem(sharedTieBack, tieBack);
    }

    Tie* tieFor = originNote->tieFor();
    if (tieFor && !tieFor->endNote()) { // If it does have an end note we add it when we process the end note
        Tie* sharedTieFor = sharedNote->tieFor();
        if (!sharedTieFor) {
            sharedTieFor = toTie(tieFor->clone());
            sharedTieFor->setNoteSpan(sharedNote, nullptr);

            score->undoAddElement(sharedTieFor);
        }

        EngravingItem::connectSharedItem(sharedTieFor, tieFor);
    }

    const std::vector<Spanner*>& originSpannerBack = originNote->spannerBack();
    const std::vector<Spanner*>& sharedSpannerBack = sharedNote->spannerBack();

    for (Spanner* spanner : originSpannerBack) {
        Spanner* sharedSpanner = nullptr;
        for (Spanner* sp : sharedSpannerBack) {
            if (sp && sp->type() == spanner->type()) {
                sharedSpanner = sp;
                break;
            }
        }

        if (!sharedSpanner) {
            sharedSpanner = toSpanner(spanner->clone());
            Note* startNote = spanner->startElement() ? toNote(spanner->startElement()->sharedItem()) : nullptr;
            sharedSpanner->setNoteSpan(startNote, sharedNote);

            score->undoAddElement(sharedSpanner);
        }

        EngravingItem::connectSharedItem(sharedSpanner, spanner);
    }

    for (Spanner* spanner : originNote->spannerFor()) {
        if (spanner->endElement()) { // If it does have an end note we add it when we process the end note
            continue;
        }

        Spanner* sharedSpanner = nullptr;
        for (Spanner* sp : sharedNote->spannerFor()) {
            if (sp->type() == spanner->type()) {
                sharedSpanner = sp;
                break;
            }
        }

        if (!sharedSpanner) {
            sharedSpanner = toSpanner(spanner->clone());
            sharedSpanner->setTrack(sharedNote->track());
            sharedSpanner->setStartElement(sharedNote);

            score->undoAddElement(sharedSpanner);
        }

        EngravingItem::connectSharedItem(sharedSpanner, spanner);
    }
}

void StaveSharingLayout::makeSharedAnnotations(StaveSharingContext& ctx)
{
    Score* score = ctx.score;

    for (Segment* seg : ctx.segmentsToUpdate) {
        std::vector<EngravingItem*> sharedAnnotations;
        const SharedTrackMap& trackMap = ctx.curStaveSharingState(seg->tick()).sharedTrackMap();
        if (trackMap.empty()) {
            continue;
        }
        track_idx_t startOriginTrack = trackMap.begin()->first;
        track_idx_t endOriginTrack = trackMap.rbegin()->first;
        std::vector<EngravingItem*> annotations = seg->annotations(); // Copy because we are about to add
        for (EngravingItem* originItem : annotations) {
            track_idx_t originTrack = originItem->track();
            if (originTrack < startOriginTrack || originTrack > endOriginTrack) {
                continue;
            }

            IF_ASSERT_FAILED(muse::contains(trackMap, originTrack)) {
                continue;
            }

            if (originItem->isFermata()) {
                EngravingItem* fermataOriginBaseItem = seg->element(originTrack);
                if (fermataOriginBaseItem && fermataOriginBaseItem->isChord()) {
                    fermataOriginBaseItem = toChord(fermataOriginBaseItem)->upNote();
                }
                if (fermataOriginBaseItem && !(fermataOriginBaseItem->sharedItem() || fermataOriginBaseItem->isBarLine())) {
                    // chordrests can't be linked, need to scan notes & check
                    continue;
                }
            }

            // Stave sharing text should never make it onto an origin stave
            IF_ASSERT_FAILED(!originItem->isStaveSharingLabel()) {
                continue;
            }

            track_idx_t sharedTrack = trackMap.at(originTrack);
            EngravingItem* sharedItem = nullptr;
            for (EngravingItem* item : seg->annotations()) {
                if (item->track() != sharedTrack || item->type() != originItem->type()) {
                    continue;
                }

                if (!item->isInstrumentChange() && item->isTextBase() && toTextBase(item)->xmlText() != toTextBase(originItem)->xmlText()) {
                    continue;
                }

                sharedItem = item;
                break;
            }

            if (!sharedItem) {
                sharedItem = originItem->clone();
                sharedItem->setTrack(sharedTrack);
                sharedItem->setOwnershipParent(seg);
                score->undoAddElement(sharedItem);
            }

            EngravingItem::connectSharedItem(sharedItem, originItem);

            sharedAnnotations.push_back(sharedItem);

            if (sharedItem->isInstrumentChange()) {
                InstrumentChange* originChange = toInstrumentChange(originItem);
                InstrumentChange* sharedChange = toInstrumentChange(sharedItem);
                String text = formatInstrumentChangeLabel(originChange, sharedChange, ctx);

                sharedChange->setXmlText(text);
            }
        }
        manageVoicePropertyAndTrackForSharedItems(sharedAnnotations, startOriginTrack, endOriginTrack, trackMap);
    }
}

void StaveSharingLayout::makeSharedSpanners(StaveSharingContext& ctx)
{
    std::vector<Spanner*> overlappingSpanners = ctx.overlappingSpanners; // copy because we may add
    for (Spanner* spanner : overlappingSpanners) {
        std::vector<EngravingItem*> sharedSpanners;
        const SharedTrackMap& sharedTrackMap = ctx.curStaveSharingState(spanner->tick()).sharedTrackMap();
        if (sharedTrackMap.empty()) {
            continue;
        }
        track_idx_t startOriginTrack = sharedTrackMap.begin()->first;
        track_idx_t endOriginTrack = sharedTrackMap.rbegin()->first;
        if (spanner->track() < startOriginTrack || spanner->track() > endOriginTrack) {
            continue;
        }

        track_idx_t originTrack = spanner->track();
        IF_ASSERT_FAILED(muse::contains(sharedTrackMap, originTrack)) {
            continue;
        }

        track_idx_t sharedTrack = sharedTrackMap.at(originTrack);

        Spanner* sharedSpanner = nullptr;
        for (Spanner* possibleSharedSpanner : ctx.overlappingSpanners) {
            if (possibleSharedSpanner->track() == sharedTrack && possibleSharedSpanner->type() == spanner->type()
                && possibleSharedSpanner->tick() == spanner->tick() && possibleSharedSpanner->ticks() == spanner->ticks()) {
                sharedSpanner = possibleSharedSpanner;
                break;
            }
        }

        if (!sharedSpanner) {
            sharedSpanner = toSpanner(spanner->clone());
            sharedSpanner->setTrack(sharedTrack);
            sharedSpanner->setTrack2(sharedTrack);
            sharedSpanner->setTick(spanner->tick());
            sharedSpanner->setTicks(spanner->ticks());
            sharedSpanner->setStartElement(nullptr);
            sharedSpanner->setEndElement(nullptr);

            ctx.score->undoAddElement(sharedSpanner);
            ctx.overlappingSpanners.push_back(sharedSpanner);
        }

        EngravingItem::connectSharedItem(sharedSpanner, spanner);

        sharedSpanners.push_back(sharedSpanner);
        manageVoicePropertyAndTrackForSharedItems(sharedSpanners, startOriginTrack, endOriginTrack, sharedTrackMap);
    }
}

String StaveSharingLayout::formatNonUnisonLabel(track_idx_t nonUnisonTrack, const SharedTrackMap& trackMap,
                                                bool needsRestateOnNewSystem, const Score* score, const MStyle& style)
{
    std::vector<const Instrument*> originInstruments;

    for (auto [originTrack, sharedTrack] : trackMap) {
        if (sharedTrack == nonUnisonTrack) {
            originInstruments.push_back(score->staff(track2staff(originTrack))->part()->instrument());
        }
    }

    String text = formatOnStaffNumerals(originInstruments, style);

    bool addParenthesis = needsRestateOnNewSystem
                          && style.styleV(Sid::unisonLabelRestateOnNewSystem).value<AutoOnOff>() == AutoOnOff::AUTO;

    if (addParenthesis) {
        text.prepend('(');
        text.append(')');
    }

    return text;
}

void StaveSharingLayout::makeStaveSharingLabels(StaveSharingContext& ctx)
{
    // Unison labels only: non-unison labels are made by updateNonUnisonLabels once the system is final
    for (Note* unisonNote : ctx.sharedUnisonNotes) {
        const SharedTrackMap& trackMap = ctx.curStaveSharingState(unisonNote->tick()).sharedTrackMap();
        Segment* segment = unisonNote->chord()->segment();
        const UnisonLabelState need = unisonNoteLabelState(unisonNote, ctx.style);
        if (need == UnisonLabelState::NO_LABEL) {
            continue;
        }
        if (need == UnisonLabelState::POSSIBLE_RESTATE) {
            // This measure may be moved to the next system
            // Decide whether to remove the restate label when we know the system's full set of measures
            for (EngravingItem* item : segment->annotations()) {
                if (item->isStaveSharingLabel() && item->track() == unisonNote->track() && !toStaveSharingLabel(item)->isNonUnison()) {
                    ctx.updatedStaveSharingLabels.push_back(toStaveSharingLabel(item));
                }
            }
            continue;
        }

        makeUnisonLabel(unisonNote, trackMap, need == UnisonLabelState::NEEDS_RESTATE, ctx);
    }
}

void StaveSharingLayout::makeUnisonLabel(Note* unisonNote, const SharedTrackMap& trackMap, bool needsRestateOnNewSystem,
                                         StaveSharingLayout::StaveSharingContext& ctx)
{
    const String text = formatUnisonLabel(unisonNote, trackMap, needsRestateOnNewSystem, ctx);
    Segment* segment = unisonNote->chord()->segment();
    const track_idx_t track = unisonNote->track();

    StaveSharingLabel* label = nullptr;
    for (EngravingItem* item : segment->annotations()) {
        if (item->isStaveSharingLabel() && item->track() == track && !toStaveSharingLabel(item)->isNonUnison()
            && toStaveSharingLabel(item)->xmlText() == text) {
            label = toStaveSharingLabel(item);
            break;
        }
    }

    if (!label) {
        label = Factory::createStaveSharingLabel(segment);
        label->setOwnershipParent(segment);
        label->setTrack(track);
        label->setGenerated(true);
        label->setXmlText(text);

        ctx.score->undoAddElement(label, /*addToLinkedStaves*/ false);
    }

    const TrackRange curSharedPartTrackRange = ctx.curSharedPart->trackRange();
    manageVoicePropertyAndTrackForSharedItems({ label }, curSharedPartTrackRange.startTrack, curSharedPartTrackRange.endTrack, trackMap);

    ctx.updatedStaveSharingLabels.push_back(label);
}

StaveSharingLayout::UnisonLabelState StaveSharingLayout::unisonNoteLabelState(Note* unisonNote, const MStyle& style)
{
    Note* prevNote = nullptr;
    const track_idx_t curTrack = unisonNote->track();
    const Segment* curSegment = unisonNote->chord()->segment();
    const Measure* lastMeasure = curSegment->measure();

    for (Segment* seg = curSegment->prev1(SegmentType::ChordRest); seg; seg = seg->prev1(SegmentType::ChordRest)) {
        // Treat a section break like the start of the score
        const Measure* measure = seg->measure();
        if (measure != lastMeasure) {
            if (lastMeasure->isFirstInSection()) {
                break;
            }
            lastMeasure = measure;
        }
        if (EngravingItem* el = seg->element(curTrack); el && el->isChord()) {
            for (Note* note : toChord(el)->notes()) {
                if (!note->originItems().empty()) {
                    prevNote = note;
                    break;
                }
            }
        }
        if (prevNote) {
            break;
        }
    }

    if (!prevNote) {
        return UnisonLabelState::NEEDS_LABEL;
    }

    std::vector<track_idx_t> originTracksOfThisNote;
    for (EngravingItem* originNote : unisonNote->originItems()) {
        originTracksOfThisNote.push_back(originNote->track());
    }

    std::vector<track_idx_t> originTracksOfPrevNote;
    for (EngravingItem* originNote : prevNote->originItems()) {
        originTracksOfPrevNote.push_back(originNote->track());
    }

    if (originTracksOfPrevNote != originTracksOfThisNote) {
        return UnisonLabelState::NEEDS_LABEL;
    }

    // A previous note in the same measure is always on the same system
    const bool couldRestate = style.styleV(Sid::unisonLabelRestateOnNewSystem).value<AutoOnOff>() != AutoOnOff::OFF
                              && prevNote->chord()->measure() != unisonNote->chord()->measure();
    if (!couldRestate) {
        return UnisonLabelState::NO_LABEL;
    }

    return curSegment->system()
           != prevNote->chord()->segment()->system() ? UnisonLabelState::NEEDS_RESTATE : UnisonLabelState::POSSIBLE_RESTATE;
}

String StaveSharingLayout::formatUnisonLabel(Note* unisonNote, const SharedTrackMap& trackMap, bool needsRestateOnNewSystem,
                                             const StaveSharingContext& ctx)
{
    const MStyle& style = ctx.style;

    String result;

    size_t originUnisonsCount = unisonNote->originItems().size();
    result += style.styleSt(Sid::textForUnisonLabel) + String::number(originUnisonsCount);
    bool trailingDot = false; // TODO: style
    if (trailingDot) {
        result += '.';
    }

    track_idx_t curTrack = unisonNote->track();
    staff_idx_t curStaff = track2staff(curTrack);

    std::vector<const Instrument*> originInstruments;
    originInstruments.reserve(originUnisonsCount);
    std::vector<track_idx_t> tracksMappedToThisStave;
    tracksMappedToThisStave.reserve(originUnisonsCount);

    for (auto [originTrack, sharedTrack] : trackMap) {
        if (track2staff(sharedTrack) == curStaff && track2voice(originTrack) == 0) {
            tracksMappedToThisStave.push_back(originTrack);
        }
        if (sharedTrack == curTrack) {
            originInstruments.push_back(ctx.score->staff(track2staff(originTrack))->part()->instrument());
        }
    }

    bool addParenthesis = needsRestateOnNewSystem
                          && ctx.style.styleV(Sid::unisonLabelRestateOnNewSystem).value<AutoOnOff>() == AutoOnOff::AUTO;

    if (tracksMappedToThisStave.size() <= originUnisonsCount) {
        if (addParenthesis) {
            result.prepend('(');
            result.append(')');
        }
        return result;
    }

    String prefix = formatOnStaffNumerals(originInstruments, style);

    result.prepend(prefix + ' ');

    if (addParenthesis) {
        result.prepend('(');
        result.append(')');
    }

    return result;
}

String StaveSharingLayout::formatInstrumentChangeLabel(const InstrumentChange* originChange, const InstrumentChange* sharedChange,
                                                       const StaveSharingContext& ctx)
{
    // Prefix the number to the string shown
    // TODO make these editable by the user
    const MStyle& style = ctx.style;

    if (sharedChange->originItems().empty() || !style.styleB(Sid::staveSharingInstrChangePlayerNum)) {
        return originChange->xmlText();
    }

    String prefix;
    std::vector<const Instrument*> originInstruments;
    for (const EngravingItem* sharedOriginChange : sharedChange->originItems()) {
        const Part* originPart = sharedOriginChange->part();
        originInstruments.push_back(originPart->instrument());
    }
    prefix = formatOnStaffNumerals(originInstruments, style);

    return prefix + u" " + originChange->xmlText();
}

void StaveSharingLayout::makeStaveSharingChanges(StaveSharingContext& ctx)
{
    Score* score = ctx.score;
    const track_idx_t track = ctx.curSharedPart->trackRange().startTrack;

    for (auto& [tick, state] : ctx.curSharedPart->staveSharingStatesBetweenTicks(ctx.sTick, ctx.eTick)) {
        if (!state.isUserModified()) {
            continue;
        }
        Measure* measure = score->tick2measure(tick);
        Segment* seg = measure ? measure->findSegment(SegmentType::ChordRest, tick) : nullptr;
        IF_ASSERT_FAILED(seg) {
            continue;
        }
        if (EngravingItem* existingChange = seg->findAnnotation(ElementType::STAVE_SHARING_CHANGE, track, track)) {
            ctx.updatedStaveSharingChanges.push_back(toStaveSharingChange(existingChange));
            continue;
        }

        StaveSharingChange* ssc = Factory::createStaveSharingChange(seg);
        ssc->setOwnershipParent(seg);
        ssc->setTrack(trackZeroVoice(track));
        score->undoAddElement(ssc, false);

        ctx.updatedStaveSharingChanges.push_back(ssc);
    }
}

void StaveSharingLayout::manageVoicePropertyAndTrackForSharedItems(const std::vector<EngravingItem*>& sharedItems,
                                                                   track_idx_t startOriginTrack, track_idx_t endOriginTrack,
                                                                   const SharedTrackMap& trackMap)
{
    for (EngravingItem* sharedItem : sharedItems) {
        // A shared stave whose origin stave has more than 1 voice must keep voice and direction the same
        const staff_idx_t sharedStaff = track2staff(sharedItem->track());
        const bool staveOfPartWithMultipleVoices = std::any_of(trackMap.begin(), trackMap.end(), [sharedStaff](const auto& entry) {
            return track2voice(entry.first) != 0 && track2staff(entry.second) == sharedStaff;
        });
        const EngravingItem* originItem = !sharedItem->originItems().empty() ? sharedItem->originItems().front() : nullptr;
        if (staveOfPartWithMultipleVoices && originItem) {
            if (sharedItem->hasVoiceAssignmentProperties()) {
                sharedItem->setProperty(Pid::VOICE_ASSIGNMENT, originItem->getProperty(Pid::VOICE_ASSIGNMENT));
                sharedItem->setProperty(Pid::DIRECTION, originItem->getProperty(Pid::DIRECTION));
            }
            sharedItem->setPlacement(originItem->placement());
            continue;
        }

        bool refersToVoice2 = track2voice(sharedItem->track()) != 0;
        bool voice2isUsed = refersToVoice2;
        if (!voice2isUsed) {
            const track_idx_t trackOfVoice2 = staff2track(track2staff(sharedItem->track()), 1);
            for (const auto& [originTrack, sharedTrack] : trackMap) {
                if (originTrack >= startOriginTrack && originTrack <= endOriginTrack && sharedTrack == trackOfVoice2) {
                    voice2isUsed = true;
                    break;
                }
            }
        }

        if (voice2isUsed) {
            if (sharedItem->hasVoiceAssignmentProperties()) {
                sharedItem->setProperty(Pid::VOICE_ASSIGNMENT, VoiceAssignment::CURRENT_VOICE_ONLY);
                sharedItem->setPlacementBasedOnVoiceAssignment(sharedItem->propertyDefault(Pid::DIRECTION).value<DirectionV>());
            } else {
                if (refersToVoice2) {
                    sharedItem->setPlacement(PlacementV::BELOW);
                } else {
                    sharedItem->setPlacement(PlacementV::ABOVE);
                }
            }
        } else {
            if (sharedItem->hasVoiceAssignmentProperties()) {
                sharedItem->setProperty(Pid::VOICE_ASSIGNMENT, VoiceAssignment::ALL_VOICE_IN_INSTRUMENT);
                sharedItem->setPlacementBasedOnVoiceAssignment(sharedItem->propertyDefault(Pid::DIRECTION).value<DirectionV>());
            } else {
                sharedItem->resetProperty(Pid::PLACEMENT);
            }
        }
    }
}

void StaveSharingLayout::cleanup(StaveSharingContext& ctx)
{
    SharedPart* p = ctx.curSharedPart;

    Score* score = ctx.score;

    const TrackRange range = p->trackRange();

    for (Segment* seg : ctx.segmentsToUpdate) {
        std::vector<EngravingItem*> annotations = seg->annotations(); // Copy because we may remove elements
        for (EngravingItem* item : annotations) {
            if (!item->systemFlag() && !item->isStaveSharingLabel() && !item->isStaveSharingChange() && item->track() >= range.startTrack
                && item->track() < range.endTrack
                && item->originItems().empty()) {
                score->undoRemoveElement(item);
            }
        }

        if (seg->header()) {
            continue;
        }

        // Clefs, key and time signatures are cleaned up in syncSharedClefKeyTimeSigs
        if (seg->isType(SegmentType::Breath)) {
            for (track_idx_t track = range.startTrack; track < range.endTrack; ++track) {
                EngravingItem* item = seg->element(track);
                if (item && !item->generated() && item->originItems().empty()) {
                    ctx.score->undoRemoveElement(item);
                }
            }
            continue;
        }

        if (!seg->isChordRestType()) {
            continue;
        }

        for (track_idx_t track = range.startTrack; track < range.endTrack; ++track) {
            ChordRest* cr = toChordRest(seg->element(track));
            if (!cr) {
                continue;
            }

            for (Tuplet* tuplet = cr->tuplet(); tuplet; tuplet = tuplet->tuplet()) {
                if (tuplet->originItems().empty()) {
                    score->undoRemoveElement(tuplet);
                }
            }

            if (cr->isRest()) {
                bool barRestOnFirstVoice = toRest(cr)->isFullMeasureRest() && cr->voice() == 0;
                if (barRestOnFirstVoice) {
                    continue;
                }
                if (cr->originItems().empty()) {
                    score->undoRemoveElement(cr);
                }
            }

            if (cr->isChord()) {
                auto cleanupChord = [&](Chord* c) {
                    std::vector<Articulation*> articulations = c->articulations(); // copy because may be removed
                    for (Articulation* art : articulations) {
                        if (art->originItems().empty()) {
                            score->undoRemoveElement(art);
                        }
                    }

                    std::vector<Note*> notes = c->notes();     // copy because may be removed
                    for (Note* note : notes) {
                        if (Tie* tieBack = note->tieBack(); tieBack && tieBack->originItems().empty()) {
                            score->undoRemoveElement(tieBack);
                        }

                        for (Spanner* sp : note->spannerBack()) {
                            if (sp->originItems().empty()) {
                                score->undoRemoveElement(sp);
                            }
                        }

                        if (Tie* tieFor = note->tieFor(); tieFor && !tieFor->endElement() && tieFor->originItems().empty()) {
                            score->undoRemoveElement(tieFor);
                        }

                        for (Spanner* sp : note->spannerFor()) {
                            if (!sp->endElement() && sp->originItems().empty()) {
                                score->undoRemoveElement(sp);
                            }
                        }

                        if (note->originItems().empty()) {
                            score->undoRemoveElement(note);
                        }
                    }
                    if (c->notes().empty()) {
                        score->undoRemoveElement(c);
                    }
                };

                Chord* c = toChord(cr);
                cleanupChord(c);

                std::vector<Chord*> graceNotes = c->graceNotes(); // copy because we may remove elements
                for (Chord* grace : graceNotes) {
                    cleanupChord(grace);
                }
            }
        }
    }

    fillRestsIfNeed(ctx);

    for (Spanner* spanner : ctx.overlappingSpanners) {
        if (!spanner->systemFlag() && spanner->track() >= range.startTrack && spanner->track() < range.endTrack
            && spanner->originItems().empty()) {
            score->undoRemoveElement(spanner);
        }
    }

    for (StaveSharingLabel* oldLabel : ctx.oldStaveSharingLabels) {
        if (!muse::contains(ctx.updatedStaveSharingLabels, oldLabel)) {
            ctx.score->undoRemoveElement(oldLabel);
        }
    }

    for (StaveSharingChange* oldChange : ctx.oldStaveSharingChanges) {
        if (!muse::contains(ctx.updatedStaveSharingChanges, oldChange)) {
            ctx.score->undoRemoveElement(oldChange);
        }
    }
}

void StaveSharingLayout::fillRestsIfNeed(StaveSharingContext& ctx)
{
    // Make sure voice 1 is filled with rests
    // Only as far as the measures being updated, which may end before eTick
    const Fraction fillEnd = std::min(ctx.eTick, ctx.crSegmentsToUpdate.back()->measure()->endTick());
    const TrackRange trackRange = ctx.curSharedPart->trackRange();
    for (track_idx_t track = trackRange.startTrack; track < trackRange.endTrack; track += VOICES) {
        Fraction filledUntil = ctx.crSegmentsToUpdate.front()->tick();
        ChordRest* prevCr = nullptr;
        for (const Segment* seg : ctx.crSegmentsToUpdate) {
            ChordRest* cr = toChordRest(seg->element(track));
            if (!cr) {
                continue;
            }
            if (seg->tick() > filledUntil) {
                ctx.score->setRest(filledUntil, track, seg->tick() - filledUntil, false, nullptr);
            } else if (seg->tick() < filledUntil && prevCr) {
                // The previous chordrest extends past this one
                // This should be a stale full measure rest from the last run of this function as cleanup skips full measure rests
                IF_ASSERT_FAILED(prevCr->isRest() && toRest(prevCr)->isFullMeasureRest()) {
                    continue;
                }
                // Replace the previous rest with rest of the correct length
                const Fraction prevTick = prevCr->tick();
                ctx.score->undoRemoveElement(prevCr);
                ctx.score->setRest(prevTick, track, seg->tick() - prevTick, false, nullptr);
                filledUntil = seg->tick();
            }
            filledUntil = std::max(filledUntil, seg->tick() + cr->actualTicks());
            prevCr = cr;
        }
        if (filledUntil < fillEnd) {
            ctx.score->setRest(filledUntil, track, fillEnd - filledUntil, false, nullptr);
        }
    }
}

std::span<Segment* const> StaveSharingLayout::StaveSharingContext::allSegmentsInRange() const
{
    auto begin = std::lower_bound(allSegments.begin(), allSegments.end(), sTick, [](const Segment* s, const Fraction& t) {
        return s->tick() < t;
    });
    auto end = std::lower_bound(begin, allSegments.end(), eTick, [](const Segment* s, const Fraction& t) {
        return s->tick() < t;
    });
    return { begin, end };
}

std::span<Segment* const> StaveSharingLayout::StaveSharingContext::crSegmentsInRange() const
{
    auto begin = std::lower_bound(crSegments.begin(), crSegments.end(), sTick, [](const Segment* s, const Fraction& t) {
        return s->tick() < t;
    });
    auto end = std::lower_bound(begin, crSegments.end(), eTick, [](const Segment* s, const Fraction& t) {
        return s->tick() < t;
    });
    return { begin, end };
}

const StaveSharingState& StaveSharingLayout::StaveSharingContext::curStaveSharingState(const Fraction& tick) const
{
    return curSharedPart->staveSharingStateAtTick(tick);
}

StaveSharingLayout::StaveSharingContext::StaveSharingContext(MeasureBase* first, MeasureBase* last, LayoutContext& ctx)
    : layoutCtx(ctx), style(ctx.conf().style())
{
    for (MeasureBase* mb = first; mb; mb = mb->next()) {
        if (!mb->isMeasure()) {
            continue;
        }

        for (Segment& seg : toMeasure(mb)->segments()) {
            allSegments.push_back(&seg);
            if (seg.isChordRestType()) {
                crSegments.push_back(&seg);
            }
        }

        if (mb == last) {
            break;
        }
    }

    if (crSegments.empty()) {
        return;
    }

    sTick = crSegments.front()->tick();
    eTick = crSegments.back()->measure()->endTick();
    systemStartTick = sTick;
    score = crSegments.front()->score();

    auto spanners = score->spannerMap().findOverlapping(sTick.ticks(), eTick.ticks());
    for (auto& i : spanners) {
        overlappingSpanners.push_back(i.value);
    }
}
}
