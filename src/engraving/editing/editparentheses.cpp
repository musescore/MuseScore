/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include "editparentheses.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <tuple>
#include <utility>

#include "../dom/accidental.h"
#include "../dom/articulation.h"
#include "../dom/barline.h"
#include "../dom/chord.h"
#include "../dom/clef.h"
#include "../dom/engravingitem.h"
#include "../dom/factory.h"
#include "../dom/keysig.h"
#include "../dom/measure.h"
#include "../dom/note.h"
#include "../dom/ornament.h"
#include "../dom/parenthesis.h"
#include "../dom/part.h"
#include "../dom/rest.h"
#include "../dom/score.h"
#include "../dom/segment.h"
#include "../dom/select.h"
#include "../dom/spanner.h"
#include "../dom/staff.h"
#include "../dom/timesig.h"
#include "../dom/trill.h"
#include "../dom/utils.h"
#include "../types/symnames.h"

#include "log.h"

using namespace mu::engraving;

namespace {
struct MeasureGroupKey {
    Measure* measure = nullptr;
    Fraction tick;
    Part* part = nullptr;
    const Chord* graceChord = nullptr;

    bool operator<(const MeasureGroupKey& o) const
    {
        return std::tie(measure, tick, part, graceChord) < std::tie(o.measure, o.tick, o.part, o.graceChord);
    }
};

const Chord* graceChordKeyForElement(const EngravingItem* el)
{
    if (!el) {
        return nullptr;
    }
    const Note* note = el->isNote()
                       ? toNote(el)
                       : ((el->isAccidental() && el->ownershipParent() && el->ownershipParent()->isNote())
                          ? toNote(el->ownershipParent())
                          : nullptr);
    return (note && (note->isGrace() || note->isTrillCueNote())) ? note->chord() : nullptr;
}

bool isNoteOwnedAccidental(const EngravingItem* el)
{
    return el && el->isAccidental() && el->ownershipParent() && el->ownershipParent()->isNote();
}

bool isSignature(const EngravingItem* el)
{
    return el && (el->isClef() || el->isKeySig() || el->isTimeSig());
}

// MeasureRepeat inherits from Rest, but behaves as a standalone direct host rather than a Note/Rest group member
bool isNoteOrRestGroupItem(const EngravingItem* el)
{
    return el && !el->isMeasureRepeat() && (el->isNote() || el->isRest());
}

bool segmentHasVisibleElementOnStaff(const Segment* seg, staff_idx_t staffIdx)
{
    if (!seg || !seg->enabled()) {
        return false;
    }
    const track_idx_t startTrack = staffIdx * VOICES;
    const track_idx_t endTrack = startTrack + VOICES;
    for (track_idx_t t = startTrack; t < endTrack; ++t) {
        const EngravingItem* el = seg->element(t);
        if (!el || !el->visible() || el->ldata()->isSkipDraw()) {
            continue;
        }
        if (el->isTimeSig()) {
            const TimeSig* ts = toTimeSig(el);
            if (!ts->showOnThisStaff() || ts->timeSigPlacement() != TimeSigPlacement::NORMAL) {
                continue;
            }
        }
        if (el->isClef() && el->ldata()->isSetShape() && toClef(el)->ldata()->symId == SymId::noSym) {
            continue;
        }
        if (el->isKeySig()) {
            const KeySig* ks = toKeySig(el);
            // C-major / A-minor key signatures produce an empty shape whose bbox is invalid
            if (ks->ldata()->isSetShape()
                ? ks->ldata()->keySymbols.empty()
                : (ks->key() == Key::C && !ks->isCustom() && !ks->isAtonal())) {
                continue;
            }
        }
        return true;
    }
    return false;
}

struct MeasureElementGroup {
    Measure* measure = nullptr;
    std::vector<EngravingItem*> elements;
};

// Partition selected Clef/KeySig/TimeSig items into maximal contiguous same-measure, same-staff neighbor runs.
std::vector<MeasureElementGroup> getSignatureGroups(const std::vector<EngravingItem*>& items,
                                                    bool forExistingGroupValidation = false)
{
    std::vector<MeasureElementGroup> result;
    std::map<std::pair<Measure*, staff_idx_t>, std::set<EngravingItem*> > byMeasureStaff;

    for (EngravingItem* el : items) {
        if (!isSignature(el)) {
            continue;
        }
        Measure* m = el->findMeasure();
        if (!m || el->staffIdx() == muse::nidx) {
            continue;
        }
        byMeasureStaff[{ m, el->staffIdx() }].insert(el);
    }

    for (const auto& [key, selected] : byMeasureStaff) {
        Measure* m = key.first;
        const staff_idx_t staffIdx = key.second;
        const track_idx_t track = staffIdx * VOICES;
        std::vector<EngravingItem*> currentRun;

        auto flushRun = [&result, m, &currentRun]() {
            if (!currentRun.empty()) {
                result.push_back({ m, std::move(currentRun) });
                currentRun.clear();
            }
        };

        for (Segment* s = m->first(); s; s = s->next()) {
            EngravingItem* el = s->element(track);
            const bool isSelectedMember = el && selected.count(el) > 0;
            if (!s->enabled() && !(forExistingGroupValidation && isSelectedMember)) {
                continue;
            }
            if (isSelectedMember) {
                if (el->isTimeSig() && toTimeSig(el)->timeSigPlacement() != TimeSigPlacement::NORMAL) {
                    flushRun();
                    result.push_back({ m, { el } });
                } else {
                    currentRun.push_back(el);
                }
            } else if (!currentRun.empty()) {
                if (forExistingGroupValidation && !s->isChordRestType() && s->rtick() == currentRun.back()->rtick()) {
                    continue;
                }
                if (s->isChordRestType() || segmentHasVisibleElementOnStaff(s, staffIdx)) {
                    flushRun();
                }
            }
        }
        flushRun();
    }

    return result;
}

// Group selected BarLine items per Segment (single staff or multi-staff).
std::vector<MeasureElementGroup> getBarLineGroups(const std::vector<EngravingItem*>& items)
{
    std::vector<MeasureElementGroup> result;
    std::map<Segment*, std::vector<EngravingItem*> > barLinesBySeg;

    for (EngravingItem* el : items) {
        if (!el || !el->isBarLine() || !el->ownershipParent() || !el->ownershipParent()->isSegment()) {
            continue;
        }
        Measure* m = el->findMeasure();
        if (!m || el->staffIdx() == muse::nidx) {
            continue;
        }
        Segment* seg = toSegment(el->ownershipParent());
        auto& vec = barLinesBySeg[seg];
        if (!muse::contains(vec, el)) {
            vec.push_back(el);
        }
    }

    for (auto& [seg, barLines] : barLinesBySeg) {
        Measure* m = seg ? seg->measure() : nullptr;
        if (!m || barLines.empty()) {
            continue;
        }
        std::sort(barLines.begin(), barLines.end(), ParenthesisGroup::elementIsBefore);
        result.push_back({ m, std::move(barLines) });
    }

    return result;
}

std::map<MeasureGroupKey, std::vector<EngravingItem*> > getNoteRestGroups(const std::vector<EngravingItem*>& items,
                                                                          bool expandBetweenChordNotes)
{
    std::map<MeasureGroupKey, std::vector<EngravingItem*> > groups;

    for (EngravingItem* el : items) {
        if (!el || el->isMeasureRepeat() || (!el->isNote() && !el->isRest())) {
            continue;
        }
        if (el->isRest() && (toRest(el)->isMMRest() || toRest(el)->isGap())) {
            continue;
        }
        Measure* m = el->findMeasure();
        if (!m) {
            continue;
        }
        MeasureGroupKey key { m, el->tick(), el->part(), graceChordKeyForElement(el) };
        auto& vec = groups[key];
        if (!muse::contains(vec, el)) {
            vec.push_back(el);
        }
    }

    for (auto& [key, vec] : groups) {
        if (expandBetweenChordNotes) {
            // Preserve intra-chord span rule: selecting two notes in the same chord includes intermediate notes
            std::map<Chord*, std::pair<size_t, size_t> > chordSpans;
            for (EngravingItem* el : vec) {
                if (!el->isNote()) {
                    continue;
                }
                Chord* chord = toNote(el)->chord();
                if (!chord) {
                    continue;
                }
                const std::vector<Note*>& chordNotes = chord->notes();
                auto it = std::find(chordNotes.begin(), chordNotes.end(), toNote(el));
                if (it == chordNotes.end()) {
                    continue;
                }
                const size_t idx = static_cast<size_t>(std::distance(chordNotes.begin(), it));
                auto spanIt = chordSpans.find(chord);
                if (spanIt == chordSpans.end()) {
                    chordSpans.emplace(chord, std::make_pair(idx, idx));
                } else {
                    spanIt->second.first = std::min(spanIt->second.first, idx);
                    spanIt->second.second = std::max(spanIt->second.second, idx);
                }
            }
            for (const auto& [chord, span] : chordSpans) {
                if (span.first >= span.second) {
                    continue;
                }
                const std::vector<Note*>& chordNotes = chord->notes();
                for (size_t idx = span.first; idx <= span.second && idx < chordNotes.size(); ++idx) {
                    EngravingItem* intermediate = chordNotes[idx];
                    if (intermediate && !muse::contains(vec, intermediate)) {
                        vec.push_back(intermediate);
                    }
                }
            }
        }

        std::sort(vec.begin(), vec.end(), ParenthesisGroup::elementIsBefore);
        vec.erase(std::unique(vec.begin(), vec.end()), vec.end());
    }

    return groups;
}

std::map<MeasureGroupKey, std::vector<EngravingItem*> > getAccidentalGroups(const std::vector<EngravingItem*>& accidentals)
{
    std::map<MeasureGroupKey, std::vector<EngravingItem*> > groups;

    for (EngravingItem* el : accidentals) {
        if (!isNoteOwnedAccidental(el)) {
            continue;
        }
        Measure* m = el->findMeasure();
        if (!m) {
            continue;
        }
        MeasureGroupKey key { m, el->tick(), el->part(), graceChordKeyForElement(el) };
        auto& vec = groups[key];
        if (!muse::contains(vec, el)) {
            vec.push_back(el);
        }
    }

    for (auto& [key, vec] : groups) {
        std::sort(vec.begin(), vec.end(), ParenthesisGroup::elementIsBefore);
        vec.erase(std::unique(vec.begin(), vec.end()), vec.end());
    }

    return groups;
}

bool isArticulationUp(const Articulation* a)
{
    if (!a) {
        return true;
    }
    if (a->ldata()->isValid()) {
        return a->up();
    }
    if (a->anchor() == ArticulationAnchor::TOP) {
        return true;
    }
    if (a->anchor() == ArticulationAnchor::BOTTOM) {
        return false;
    }
    if (a->direction() == DirectionV::UP) {
        return true;
    }
    if (a->direction() == DirectionV::DOWN) {
        return false;
    }
    const String symName = String::fromAscii(SymNames::nameForSymId(a->symId()).ascii());
    if (symName.endsWith(u"Below")) {
        return false;
    }
    if (symName.endsWith(u"Above")) {
        return true;
    }
    if (const ChordRest* cr = a->chordRest()) {
        return !cr->up();
    }
    return true;
}

// Group chord articulations per chord and staff side when adding parentheses,
// include unselected articulations stacked between selected ones
std::map<std::pair<Chord*, bool>, std::vector<EngravingItem*> > getChordArticulationGroups(
    const std::vector<Articulation*>& articulations, bool expandBetweenSelected)
{
    std::map<std::pair<Chord*, bool>, std::vector<Articulation*> > selectedBySide;
    for (Articulation* artic : articulations) {
        if (!artic || !artic->ownershipParent() || !artic->ownershipParent()->isChord()) {
            continue;
        }
        Chord* chord = toChord(artic->ownershipParent());
        selectedBySide[{ chord, isArticulationUp(artic) }].push_back(artic);
    }

    std::map<std::pair<Chord*, bool>, std::vector<EngravingItem*> > result;
    for (auto& [key, selected] : selectedBySide) {
        Chord* chord = key.first;
        const bool isUp = key.second;
        const std::vector<Articulation*>& chordArtics = chord->articulations();

        if (!expandBetweenSelected || selected.size() <= 1) {
            std::vector<EngravingItem*> items;
            items.reserve(selected.size());
            for (Articulation* a : selected) {
                if (!muse::contains(items, static_cast<EngravingItem*>(a))) {
                    items.push_back(a);
                }
            }
            std::sort(items.begin(), items.end(), ParenthesisGroup::elementIsBefore);
            result.emplace(key, std::move(items));
            continue;
        }

        size_t minIdx = chordArtics.size();
        size_t maxIdx = 0;
        for (Articulation* a : selected) {
            auto it = std::find(chordArtics.begin(), chordArtics.end(), a);
            if (it != chordArtics.end()) {
                const size_t idx = static_cast<size_t>(std::distance(chordArtics.begin(), it));
                minIdx = std::min(minIdx, idx);
                maxIdx = std::max(maxIdx, idx);
            }
        }

        std::vector<EngravingItem*> items;
        if (minIdx <= maxIdx && maxIdx < chordArtics.size()) {
            for (size_t idx = minIdx; idx <= maxIdx; ++idx) {
                Articulation* candidate = chordArtics[idx];
                if (isArticulationUp(candidate) == isUp) {
                    items.push_back(candidate);
                }
            }
        } else {
            for (Articulation* a : selected) {
                items.push_back(a);
            }
            std::sort(items.begin(), items.end(), ParenthesisGroup::elementIsBefore);
        }

        if (!items.empty()) {
            result.emplace(key, std::move(items));
        }
    }

    return result;
}

bool parenPairMatchesStyle(const Parenthesis* left, const Parenthesis* right, std::optional<ParenthesisStyle> targetStyle)
{
    if (!left || !right) {
        return false;
    }
    if (!targetStyle.has_value()) {
        return true;
    }
    return left->parenthesisStyle() == *targetStyle && right->parenthesisStyle() == *targetStyle;
}

bool itemHasParenthesisPair(const EngravingItem* el, std::optional<ParenthesisStyle> targetStyle = std::nullopt)
{
    el = EditParentheses::canonicalTarget(el);
    if (!el) {
        return false;
    }
    if (const ParenthesisGroup* group = el->elementParenthesisGroup()) {
        return parenPairMatchesStyle(group->leftParen(), group->rightParen(), targetStyle);
    }
    return parenPairMatchesStyle(el->leftParen(), el->rightParen(), targetStyle);
}

void applyStyleToParenthesis(Parenthesis* paren, ParenthesisStyle targetStyle)
{
    if (!paren) {
        return;
    }

    const PropertyValue defVal = paren->propertyDefault(Pid::PARENTHESIS_STYLE);
    const ParenthesisStyle defaultStyle = defVal.isValid()
                                          ? defVal.value<ParenthesisStyle>()
                                          : ParenthesisStyle::PARENTHESIS;
    if (targetStyle == defaultStyle) {
        if (paren->propertyFlags(Pid::PARENTHESIS_STYLE) != PropertyFlags::STYLED
            || paren->parenthesisStyle() != defaultStyle) {
            paren->undoResetProperty(Pid::PARENTHESIS_STYLE);
        }
    } else if (paren->parenthesisStyle() != targetStyle
               || paren->propertyFlags(Pid::PARENTHESIS_STYLE) != PropertyFlags::UNSTYLED) {
        paren->undoChangeProperty(Pid::PARENTHESIS_STYLE, targetStyle, PropertyFlags::UNSTYLED);
    }
}

void applyStyledProperty(Parenthesis* paren, Pid pid, const PropertyValue& val, PropertyFlags flags)
{
    if (paren->generated()) {
        const PropertyFlags resolvedFlags = flags == PropertyFlags::STYLED
                                            ? PropertyFlags::STYLED
                                            : PropertyFlags::UNSTYLED;
        paren->setPropertyFlags(pid, resolvedFlags);
        if (resolvedFlags != PropertyFlags::STYLED) {
            paren->setProperty(pid, val);
        }
        return;
    }

    if (flags == PropertyFlags::STYLED) {
        paren->undoResetProperty(pid);
    } else {
        paren->undoChangeProperty(pid, val, PropertyFlags::UNSTYLED);
    }
}

bool matchesPaletteTargetType(const EngravingItem* el, ElementType targetType)
{
    el = EditParentheses::canonicalTarget(el);
    if (!el) {
        return false;
    }
    if (targetType == ElementType::INVALID) {
        return true;
    }
    if (el->isParenthesis()) {
        const EngravingItem* target = toParenthesis(el)->targetItem();
        return target && matchesPaletteTargetType(target, targetType);
    }
    switch (targetType) {
    case ElementType::ARTICULATION:
        // Separate Articulations & Tapping from Ornaments (which have their own palette)
        return el->type() == ElementType::ARTICULATION || el->type() == ElementType::TAPPING;
    case ElementType::ORNAMENT:
        return el->type() == ElementType::ORNAMENT;
    case ElementType::FERMATA:
        // Shared "Breaths & pauses" palette prototype accepts both Fermata and Breath
        return el->type() == ElementType::FERMATA || el->type() == ElementType::BREATH;
    default:
        return el->type() == targetType;
    }
}

bool haveSameSyncedProperties(const Parenthesis* a, const Parenthesis* b)
{
    if (!a || !b) {
        return false;
    }

    if (a->parenthesisStyle() != b->parenthesisStyle()
        || a->useSmuflSymbol() != b->useSmuflSymbol()
        || a->propertyFlags(Pid::PARENTHESIS_USE_SMUFL_SYMBOL) != b->propertyFlags(Pid::PARENTHESIS_USE_SMUFL_SYMBOL)
        || a->propertyFlags(Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK) != b->propertyFlags(Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK)
        || a->topExtension() != b->topExtension()
        || a->bottomExtension() != b->bottomExtension()
        || a->spanStaff() != b->spanStaff()
        || a->spanStavesAbove() != b->spanStavesAbove()
        || a->spanStavesBelow() != b->spanStavesBelow()
        || a->repeatAtSystemBreak() != b->repeatAtSystemBreak()
        || a->visible() != b->visible()
        || a->autoplace() != b->autoplace()
        || a->offset() != b->offset()
        || a->color() != b->color()
        || a->z() != b->z()) {
        return false;
    }

    if (a->parenthesisStyle() == ParenthesisStyle::BRACKET) {
        return a->bracketLineWidth() == b->bracketLineWidth()
               && a->propertyFlags(Pid::PARENTHESIS_BRACKET_LINE_WIDTH) == b->propertyFlags(Pid::PARENTHESIS_BRACKET_LINE_WIDTH)
               && a->bracketHookLen() == b->bracketHookLen()
               && a->propertyFlags(Pid::PARENTHESIS_BRACKET_HOOK_LEN) == b->propertyFlags(Pid::PARENTHESIS_BRACKET_HOOK_LEN)
               && a->bracketHookPos() == b->bracketHookPos();
    }

    return a->midWidth() == b->midWidth()
           && a->propertyFlags(Pid::PARENTHESIS_MID_WIDTH) == b->propertyFlags(Pid::PARENTHESIS_MID_WIDTH)
           && a->endWidth() == b->endWidth()
           && a->propertyFlags(Pid::PARENTHESIS_END_WIDTH) == b->propertyFlags(Pid::PARENTHESIS_END_WIDTH)
           && muse::RealIsEqual(a->curvature(), b->curvature())
           && a->propertyFlags(Pid::PARENTHESIS_CURVATURE) == b->propertyFlags(Pid::PARENTHESIS_CURVATURE);
}

void applyPrototypeToParenthesis(Parenthesis* target, const Parenthesis* prototype)
{
    if (!target || !prototype) {
        return;
    }

    applyStyleToParenthesis(target, prototype->parenthesisStyle());

    if (target->supportsSmuflSymbol() && !prototype->isStyled(Pid::PARENTHESIS_USE_SMUFL_SYMBOL)) {
        target->undoChangeProperty(Pid::PARENTHESIS_USE_SMUFL_SYMBOL, prototype->useSmuflSymbol(), PropertyFlags::UNSTYLED);
    }

    if (target->supportsRepeatAtSystemBreak() && !prototype->isStyled(Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK)) {
        target->undoChangeProperty(Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK, prototype->repeatAtSystemBreak(), PropertyFlags::UNSTYLED);
    }

    if (prototype->topExtension() != 0.0_sp) {
        target->undoChangeProperty(Pid::PARENTHESIS_TOP_EXTENSION, prototype->topExtension());
    }
    if (prototype->bottomExtension() != 0.0_sp) {
        target->undoChangeProperty(Pid::PARENTHESIS_BOTTOM_EXTENSION, prototype->bottomExtension());
    }

    if (target->parenthesisStyle() == ParenthesisStyle::BRACKET) {
        if (!prototype->isStyled(Pid::PARENTHESIS_BRACKET_LINE_WIDTH)) {
            target->undoChangeProperty(Pid::PARENTHESIS_BRACKET_LINE_WIDTH, prototype->bracketLineWidth(), PropertyFlags::UNSTYLED);
        }
        if (!prototype->isStyled(Pid::PARENTHESIS_BRACKET_HOOK_LEN)) {
            target->undoChangeProperty(Pid::PARENTHESIS_BRACKET_HOOK_LEN, prototype->bracketHookLen(), PropertyFlags::UNSTYLED);
        }
        if (prototype->bracketHookPos() != DirectionV::AUTO) {
            target->undoChangeProperty(Pid::BRACKET_HOOK_POS, prototype->bracketHookPos());
        }
    } else {
        if (!prototype->isStyled(Pid::PARENTHESIS_MID_WIDTH)) {
            target->undoChangeProperty(Pid::PARENTHESIS_MID_WIDTH, prototype->midWidth(), PropertyFlags::UNSTYLED);
        }
        if (!prototype->isStyled(Pid::PARENTHESIS_END_WIDTH)) {
            target->undoChangeProperty(Pid::PARENTHESIS_END_WIDTH, prototype->endWidth(), PropertyFlags::UNSTYLED);
        }
        if (!prototype->isStyled(Pid::PARENTHESIS_CURVATURE)) {
            target->undoChangeProperty(Pid::PARENTHESIS_CURVATURE, prototype->curvature(), PropertyFlags::UNSTYLED);
        }
    }

    if (!prototype->visible()) {
        target->undoSetVisible(false);
    }
    if (prototype->autoplace() != prototype->propertyDefault(Pid::AUTOPLACE).toBool()) {
        target->undoChangeProperty(Pid::AUTOPLACE, prototype->autoplace());
    }
    if (prototype->color().isValid() && prototype->color() != prototype->propertyDefault(Pid::COLOR).value<Color>()) {
        target->undoChangeProperty(Pid::COLOR, prototype->color());
    }
    if (prototype->z() != prototype->propertyDefault(Pid::Z).toInt()) {
        target->undoChangeProperty(Pid::Z, prototype->z());
    }
    if (!prototype->offset().isNull()) {
        target->undoChangeProperty(Pid::OFFSET, prototype->offset());
    }
}

void updatePairSyncAfterSingleSideEdit(Parenthesis* editedParen, Parenthesis* partner, bool wasCompleted)
{
    if (!editedParen || !partner) {
        return;
    }

    const bool identical = haveSameSyncedProperties(editedParen, partner);
    if (wasCompleted) {
        if (editedParen->syncPair() != identical || partner->syncPair() != identical) {
            editedParen->undoChangeProperty(Pid::PARENTHESIS_SYNC_PAIR, identical);
        }
    } else if (editedParen->syncPair() && !identical) {
        editedParen->undoChangeProperty(Pid::PARENTHESIS_SYNC_PAIR, false);
    }
}

Parenthesis* primaryParenForSelection(Parenthesis* leftParen, Parenthesis* rightParen, DirectionH preferredSide)
{
    if (preferredSide == DirectionH::RIGHT) {
        return rightParen ? rightParen : leftParen;
    }
    return leftParen ? leftParen : rightParen;
}

void markNotesHideGeneratedParens(const std::vector<EngravingItem*>& elements)
{
    for (EngravingItem* el : elements) {
        if (el && el->isNote() && !toNote(el)->hideGeneratedParens()) {
            el->undoChangeProperty(Pid::HIDE_GENERATED_PARENTHESES, true);
        }
    }
}

using ParenPair = std::pair<Parenthesis*, Parenthesis*>;

struct ParenthesisTargetOps {
    std::function<ParenPair()> existingUserPair;
    std::function<ParenPair()> createPair;
    std::function<Parenthesis* (DirectionH side)> createSingleSide;
    std::function<ParenPair(DirectionH missingSide, const EditParentheses::ParenthesisState& keptState)> completePair;
};

ParenthesisTargetOps makeGroupTargetOps(EngravingItem* owner, const std::vector<EngravingItem*>& groupItems)
{
    ParenthesisTargetOps ops;

    ops.existingUserPair = [owner, &groupItems]() -> ParenPair {
        const ParenthesisGroup* existing = owner->findParenthesisGroupForItem(groupItems.front());
        const Parenthesis* anyExisting = existing ? existing->anyParen() : nullptr;
        if (existing && existing->elements() == groupItems && anyExisting && !anyExisting->generated()) {
            return { existing->leftParen(), existing->rightParen() };
        }
        return { nullptr, nullptr };
    };

    ops.createPair = [owner, &groupItems]() -> ParenPair {
        markNotesHideGeneratedParens(groupItems);
        for (EngravingItem* item : groupItems) {
            if (item->leftParen() || item->rightParen()) {
                item->undoChangeProperty(Pid::HAS_PARENTHESES, ParenthesesMode::NONE);
            }
        }
        EditParentheses::removeElementsFromParenthesisGroup(owner, groupItems);
        EditParentheses::addParenthesisGroup(owner, groupItems);
        const ParenthesisGroup* created = owner->findParenthesisGroupForItem(groupItems.front());
        return created ? ParenPair { created->leftParen(), created->rightParen() } : ParenPair { nullptr, nullptr };
    };

    ops.createSingleSide = [owner, createPair = ops.createPair](DirectionH side) -> Parenthesis* {
        auto [left, right] = createPair();
        Parenthesis* keepParen = (side == DirectionH::LEFT) ? left : right;
        Parenthesis* dropParen = (side == DirectionH::LEFT) ? right : left;
        if (dropParen) {
            EditParentheses::removeSingleGroupParenthesis(owner, dropParen);
        }
        return keepParen;
    };

    ops.completePair = [createPair = ops.createPair](DirectionH missingSide,
                                                     const EditParentheses::ParenthesisState& keptState) -> ParenPair {
        auto [left, right] = createPair();
        Parenthesis* keptParen = (missingSide == DirectionH::LEFT) ? right : left;
        if (keptParen) {
            keptState.applyPropertiesTo(keptParen, /*applySyncPair*/ false);
        }
        return { left, right };
    };

    return ops;
}

void clearGeneratedDirectParens(EngravingItem* el)
{
    if (!el) {
        return;
    }

    const bool hasGenerated = (el->leftParen() && el->leftParen()->generated())
                              || (el->rightParen() && el->rightParen()->generated());
    if (!hasGenerated) {
        return;
    }

    el->undoChangeProperty(Pid::HIDE_GENERATED_PARENTHESES, true);
    el->setParenthesesMode(ParenthesesMode::NONE, /*addToLinked*/ true, /*generated*/ true);
}

void removeDirectParentheses(EngravingItem* el)
{
    if (!el) {
        return;
    }

    clearGeneratedDirectParens(el);
    if ((el->leftParen() && !el->leftParen()->generated()) || (el->rightParen() && !el->rightParen()->generated())) {
        el->undoChangeProperty(Pid::HAS_PARENTHESES, ParenthesesMode::NONE);
    }
}

ParenthesisTargetOps makeItemTargetOps(EngravingItem* el)
{
    ParenthesisTargetOps ops;

    ops.existingUserPair = [el]() -> ParenPair {
        Parenthesis* left = el->leftParen();
        Parenthesis* right = el->rightParen();
        return {
            (left && !left->generated()) ? left : nullptr,
            (right && !right->generated()) ? right : nullptr
        };
    };

    ops.createPair = [el]() -> ParenPair {
        clearGeneratedDirectParens(el);
        el->undoChangeProperty(Pid::HAS_PARENTHESES, ParenthesesMode::BOTH);
        return { el->leftParen(), el->rightParen() };
    };

    ops.createSingleSide = [el](DirectionH side) -> Parenthesis* {
        clearGeneratedDirectParens(el);
        const ParenthesesMode mode = (side == DirectionH::LEFT) ? ParenthesesMode::LEFT : ParenthesesMode::RIGHT;
        el->undoChangeProperty(Pid::HAS_PARENTHESES, mode);
        return (side == DirectionH::LEFT) ? el->leftParen() : el->rightParen();
    };

    ops.completePair = [el](DirectionH, const EditParentheses::ParenthesisState&) -> ParenPair {
        clearGeneratedDirectParens(el);
        el->undoChangeProperty(Pid::HAS_PARENTHESES, ParenthesesMode::BOTH);
        return { el->leftParen(), el->rightParen() };
    };

    return ops;
}

void ensureCompletedPairSynced(Parenthesis* keptParen, Parenthesis* createdParen,
                               const EditParentheses::ParenthesisState& existingState)
{
    if (createdParen) {
        existingState.applyPropertiesTo(createdParen, /*applySyncPair*/ false);
    }
    if (keptParen && !keptParen->syncPair()) {
        keptParen->undoChangeProperty(Pid::PARENTHESIS_SYNC_PAIR, true);
    }
    if (createdParen && !createdParen->syncPair()) {
        createdParen->undoChangeProperty(Pid::PARENTHESIS_SYNC_PAIR, true);
    }
}

void addParenthesesToTarget(const ParenthesisTargetOps& ops, std::optional<ParenthesisStyle> style)
{
    auto [existingLeft, existingRight] = ops.existingUserPair();

    if (existingLeft && existingRight) {
        if (style.has_value()) {
            Parenthesis::ScopedPairSyncGuard guard;
            applyStyleToParenthesis(existingLeft, *style);
            applyStyleToParenthesis(existingRight, *style);
        }
        return;
    }

    if (existingLeft || existingRight) {
        const DirectionH missingSide = existingLeft ? DirectionH::RIGHT : DirectionH::LEFT;
        const EditParentheses::ParenthesisState existingState
            = EditParentheses::ParenthesisState::capture(existingLeft ? existingLeft : existingRight);

        auto [left, right] = ops.completePair(missingSide, existingState);
        Parenthesis* keptParen = (missingSide == DirectionH::LEFT) ? right : left;
        Parenthesis* createdParen = (missingSide == DirectionH::LEFT) ? left : right;

        ensureCompletedPairSynced(keptParen, createdParen, existingState);

        if (style.has_value()) {
            Parenthesis::ScopedPairSyncGuard guard;
            applyStyleToParenthesis(left, *style);
            applyStyleToParenthesis(right, *style);
        }
        return;
    }

    auto [left, right] = ops.createPair();
    if (style.has_value()) {
        Parenthesis::ScopedPairSyncGuard guard;
        applyStyleToParenthesis(left, *style);
        applyStyleToParenthesis(right, *style);
    }
}

EngravingItem* applyPrototypeToTarget(const ParenthesisTargetOps& ops, const Parenthesis* prototype, ParenthesesMode mode)
{
    const bool applyAsPair = mode == ParenthesesMode::BOTH;
    const DirectionH side = (mode == ParenthesesMode::RIGHT)
                            ? DirectionH::RIGHT
                            : (mode == ParenthesesMode::LEFT ? DirectionH::LEFT : prototype->direction());

    auto [existingLeft, existingRight] = ops.existingUserPair();

    if (applyAsPair) {
        if (existingLeft && existingRight) {
            Parenthesis::ScopedPairSyncGuard guard;
            applyPrototypeToParenthesis(existingLeft, prototype);
            applyPrototypeToParenthesis(existingRight, prototype);
            return primaryParenForSelection(existingLeft, existingRight, side);
        }

        if (existingLeft || existingRight) {
            const DirectionH missingSide = existingLeft ? DirectionH::RIGHT : DirectionH::LEFT;
            const EditParentheses::ParenthesisState existingState
                = EditParentheses::ParenthesisState::capture(existingLeft ? existingLeft : existingRight);

            auto [left, right] = ops.completePair(missingSide, existingState);
            Parenthesis* keptParen = (missingSide == DirectionH::LEFT) ? right : left;
            Parenthesis* createdParen = (missingSide == DirectionH::LEFT) ? left : right;

            ensureCompletedPairSynced(keptParen, createdParen, existingState);

            {
                Parenthesis::ScopedPairSyncGuard guard;
                applyPrototypeToParenthesis(left, prototype);
                applyPrototypeToParenthesis(right, prototype);
            }
            return primaryParenForSelection(left, right, side);
        }

        auto [left, right] = ops.createPair();
        {
            Parenthesis::ScopedPairSyncGuard guard;
            applyPrototypeToParenthesis(left, prototype);
            applyPrototypeToParenthesis(right, prototype);
        }
        return primaryParenForSelection(left, right, side);
    }

    // Single-sided apply
    Parenthesis* existingSide = (side == DirectionH::LEFT) ? existingLeft : existingRight;
    Parenthesis* existingOpposite = (side == DirectionH::LEFT) ? existingRight : existingLeft;

    if (existingSide) {
        {
            Parenthesis::ScopedPairSyncGuard guard;
            applyPrototypeToParenthesis(existingSide, prototype);
        }
        updatePairSyncAfterSingleSideEdit(existingSide, existingOpposite, /*wasCompleted*/ false);
        return existingSide;
    }

    if (existingOpposite) {
        const EditParentheses::ParenthesisState oppositeState = EditParentheses::ParenthesisState::capture(existingOpposite);
        auto [left, right] = ops.completePair(side, oppositeState);
        Parenthesis* newSide = (side == DirectionH::LEFT) ? left : right;
        Parenthesis* keptOpposite = (side == DirectionH::LEFT) ? right : left;

        if (newSide) {
            oppositeState.applyCommonPropertiesTo(newSide);
            {
                Parenthesis::ScopedPairSyncGuard guard;
                applyStyleToParenthesis(newSide, prototype->parenthesisStyle());
                if (newSide->parenthesisStyle() == oppositeState.style) {
                    oppositeState.applyStyleSpecificPropertiesTo(newSide);
                }
                applyPrototypeToParenthesis(newSide, prototype);
            }
            updatePairSyncAfterSingleSideEdit(newSide, keptOpposite, /*wasCompleted*/ true);
        }
        return newSide;
    }

    Parenthesis* created = ops.createSingleSide(side);
    if (created) {
        Parenthesis::ScopedPairSyncGuard guard;
        applyPrototypeToParenthesis(created, prototype);
    }
    return created;
}

struct LinkedGroupTarget {
    EngravingItem* owner = nullptr;
    std::vector<EngravingItem*> elements;
};

// Resolve linked target groups for both Chord-owned (1:1 per linked chord) and Measure-owned groups
// (handling same-score linked staves sharing one Measure as well as cross-staff groups in Excerpts)
std::vector<LinkedGroupTarget> resolveLinkedGroupTargets(EngravingItem* owner, const std::vector<EngravingItem*>& elements)
{
    std::vector<LinkedGroupTarget> targets;
    if (!owner || elements.empty()) {
        return targets;
    }

    if (!owner->isMeasure()) {
        for (EngravingObject* linkedObj : owner->linkList()) {
            if (linkedObj == owner) {
                continue;
            }
            EngravingItem* linkedOwner = toEngravingItem(linkedObj);
            if (!linkedOwner || !linkedOwner->parenthesisGroups()) {
                continue;
            }
            Staff* linkedStaff = linkedOwner->staff();
            std::vector<EngravingItem*> linkedElements;
            linkedElements.reserve(elements.size());
            for (EngravingItem* el : elements) {
                EngravingItem* linkedEl = el ? el->findLinkedInStaff(linkedStaff) : nullptr;
                if (linkedEl) {
                    linkedElements.push_back(linkedEl);
                }
            }
            if (!linkedElements.empty()) {
                targets.push_back({ linkedOwner, std::move(linkedElements) });
            }
        }
        return targets;
    }

    Staff* srcStaff = elements.front()->staff();
    if (!srcStaff) {
        return targets;
    }

    for (Staff* targetAnchorStaff : srcStaff->staffList()) {
        if (!targetAnchorStaff || targetAnchorStaff == srcStaff) {
            continue;
        }

        Score* targetScore = targetAnchorStaff->score();
        Part* targetPart = targetAnchorStaff->part();
        if (!targetScore || !targetPart) {
            continue;
        }

        std::vector<EngravingItem*> linkedElements;
        linkedElements.reserve(elements.size());
        for (EngravingItem* el : elements) {
            if (!el) {
                continue;
            }
            EngravingItem* linkedEl = nullptr;
            if (el->staff() == srcStaff) {
                linkedEl = el->findLinkedInStaff(targetAnchorStaff);
            } else if (el->staff()) {
                // Cross-staff group member: match its linked counterpart within targetPart on targetScore
                for (EngravingObject* candObj : el->linkList()) {
                    EngravingItem* cand = toEngravingItem(candObj);
                    if (cand && cand != el && cand->score() == targetScore && cand->part() == targetPart
                        && cand->staff() != targetAnchorStaff) {
                        linkedEl = cand;
                        break;
                    }
                }
            }
            if (linkedEl && !muse::contains(elements, linkedEl) && !muse::contains(linkedElements, linkedEl)) {
                linkedElements.push_back(linkedEl);
            }
        }

        if (linkedElements.empty()) {
            continue;
        }

        Measure* targetMeasure = linkedElements.front()->findMeasure();
        if (!targetMeasure) {
            continue;
        }

        std::sort(linkedElements.begin(), linkedElements.end(), ParenthesisGroup::elementIsBefore);
        bool duplicate = false;
        for (const LinkedGroupTarget& existing : targets) {
            if (existing.owner == targetMeasure && existing.elements == linkedElements) {
                duplicate = true;
                break;
            }
        }

        if (!duplicate) {
            targets.push_back({ targetMeasure, std::move(linkedElements) });
        }
    }

    return targets;
}

std::vector<Parenthesis*> snapshotLinkedParens(Parenthesis* paren)
{
    std::vector<Parenthesis*> result;
    if (!paren) {
        return result;
    }
    for (EngravingObject* obj : paren->linkList()) {
        if (obj && obj->isParenthesis()) {
            result.push_back(toParenthesis(obj));
        }
    }
    return result;
}

struct PartStaffSlice {
    Part* part = nullptr;
    staff_idx_t firstStaff = 0;
    staff_idx_t lastStaff = 0;
};

struct SliceRangeAnchor {
    PartStaffSlice slice;
    Measure* startMeasure = nullptr;
    Fraction startTick;
    std::vector<EngravingItem*> startElements;
    Measure* endMeasure = nullptr;
    Fraction endTick;
    std::vector<EngravingItem*> endElements;

    bool empty() const { return startElements.empty(); }
    bool isSinglePosition() const { return !empty() && startTick == endTick; }
    bool isMultiPosition() const { return !empty() && startTick < endTick; }
};

std::vector<PartStaffSlice> partitionSelectionByPart(const Score* score, const Selection& sel)
{
    std::vector<PartStaffSlice> slices;
    if (!score || !sel.isRange()) {
        return slices;
    }

    const staff_idx_t endStaff = std::min(sel.staffEnd(), score->nstaves());
    for (staff_idx_t s = sel.staffStart(); s < endStaff; ++s) {
        Staff* staff = score->staff(s);
        Part* part = staff ? staff->part() : nullptr;
        if (!part) {
            continue;
        }
        if (!slices.empty() && slices.back().part == part && slices.back().lastStaff + 1 == s) {
            slices.back().lastStaff = s;
        } else {
            slices.push_back({ part, s, s });
        }
    }

    return slices;
}

staff_idx_t anchorStaffForElements(const std::vector<EngravingItem*>& elements)
{
    staff_idx_t anchor = muse::nidx;
    for (const EngravingItem* el : elements) {
        if (!el) {
            continue;
        }
        const staff_idx_t idx = el->vStaffIdx() != muse::nidx ? el->vStaffIdx() : el->staffIdx();
        if (idx != muse::nidx && (anchor == muse::nidx || idx < anchor)) {
            anchor = idx;
        }
    }
    return anchor;
}

std::pair<int, int> spanOffsetsForSlice(const PartStaffSlice& slice, const std::vector<EngravingItem*>& elements)
{
    const staff_idx_t anchor = anchorStaffForElements(elements);
    if (anchor == muse::nidx) {
        return { 0, 0 };
    }
    const int above = (anchor > slice.firstStaff) ? static_cast<int>(anchor - slice.firstStaff) : 0;
    const int below = (slice.lastStaff > anchor) ? static_cast<int>(slice.lastStaff - anchor) : 0;
    return { above, below };
}

SliceRangeAnchor resolveSliceRangeAnchor(const Score* score, const Selection& sel, const PartStaffSlice& slice)
{
    SliceRangeAnchor anchor;
    anchor.slice = slice;
    if (!score || !sel.isRange() || !sel.startSegment()) {
        return anchor;
    }

    const Fraction rangeStart = sel.tickStart();
    const Fraction rangeEnd = sel.tickEnd();
    if (rangeStart < Fraction(0, 1) || rangeStart >= rangeEnd) {
        return anchor;
    }

    const track_idx_t trackStart = staff2track(slice.firstStaff);
    const track_idx_t trackEnd = staff2track(slice.lastStaff + 1);

    for (Segment* s = sel.startSegment(); s && s != sel.endSegment(); s = s->next1()) {
        if (s->tick() < rangeStart) {
            continue;
        }
        if (s->tick() >= rangeEnd) {
            break;
        }
        if (!s->isChordRestType()) {
            continue;
        }
        Measure* m = s->measure();
        if (!m) {
            continue;
        }

        std::vector<EngravingItem*> segItems;
        for (track_idx_t track = trackStart; track < trackEnd; ++track) {
            if (!score->selectionFilter().canSelectVoice(track)) {
                continue;
            }
            EngravingItem* e = s->element(track);
            if (!e || e->isMeasureRepeat()) {
                continue;
            }
            if (e->isChord()) {
                for (Note* note : toChord(e)->notes()) {
                    if (note) {
                        segItems.push_back(note);
                    }
                }
            } else if (e->isRest()) {
                Rest* rest = toRest(e);
                if (!rest->isMMRest() && !rest->isGap()) {
                    segItems.push_back(rest);
                }
            }
        }

        if (segItems.empty()) {
            continue;
        }

        std::sort(segItems.begin(), segItems.end(), ParenthesisGroup::elementIsBefore);
        segItems.erase(std::unique(segItems.begin(), segItems.end()), segItems.end());

        if (anchor.startElements.empty()) {
            anchor.startMeasure = m;
            anchor.startTick = s->tick();
            anchor.startElements = segItems;
        }
        anchor.endMeasure = m;
        anchor.endTick = s->tick();
        anchor.endElements = std::move(segItems);
    }

    return anchor;
}

bool hasMatchingPassageBoundary(const Measure* measure, const std::vector<EngravingItem*>& elements, DirectionH side,
                                int expectedAbove, int expectedBelow, std::optional<ParenthesisStyle> targetStyle)
{
    if (!measure || elements.empty()) {
        return false;
    }

    const ParenthesisGroup* group = measure->findParenthesisGroupForItem(elements.front());
    if (!group || group->elements() != elements) {
        return false;
    }

    const Parenthesis* sideParen = (side == DirectionH::LEFT) ? group->leftParen() : group->rightParen();
    const Parenthesis* otherParen = (side == DirectionH::LEFT) ? group->rightParen() : group->leftParen();
    if (!sideParen || otherParen || sideParen->generated()) {
        return false;
    }

    if (!sideParen->spanStaff()
        || sideParen->spanStavesAbove() != expectedAbove
        || sideParen->spanStavesBelow() != expectedBelow) {
        return false;
    }

    if (targetStyle.has_value() && sideParen->parenthesisStyle() != *targetStyle) {
        return false;
    }

    return true;
}

Parenthesis* applyPassageBoundary(Measure* measure, const std::vector<EngravingItem*>& elements, DirectionH side,
                                  int spanAbove, int spanBelow, const Parenthesis* prototype,
                                  std::optional<ParenthesisStyle> style)
{
    if (!measure || elements.empty()) {
        return nullptr;
    }

    // Reuse an existing single-sided group on the same elements and side in place
    const ParenthesisGroup* existing = measure->findParenthesisGroupForItem(elements.front());
    Parenthesis* existingSide = nullptr;
    if (existing && existing->elements() == elements) {
        Parenthesis* candidate = (side == DirectionH::LEFT) ? existing->leftParen() : existing->rightParen();
        Parenthesis* opposite = (side == DirectionH::LEFT) ? existing->rightParen() : existing->leftParen();
        if (candidate && !opposite && !candidate->generated()) {
            existingSide = candidate;
        }
    }

    const staff_idx_t anchorStaff = anchorStaffForElements(elements);
    const track_idx_t passageTrack = (anchorStaff != muse::nidx)
                                     ? staff2track(anchorStaff)
                                     : trackZeroVoice(elements.front()->track());

    if (existingSide) {
        const bool wasSpanStaff = existingSide->spanStaff();
        Parenthesis::ScopedPairSyncGuard guard;
        if (!wasSpanStaff) {
            if (existingSide->topExtension() != 0.0_sp) {
                existingSide->undoChangeProperty(Pid::PARENTHESIS_TOP_EXTENSION, 0.0_sp);
            }
            if (existingSide->bottomExtension() != 0.0_sp) {
                existingSide->undoChangeProperty(Pid::PARENTHESIS_BOTTOM_EXTENSION, 0.0_sp);
            }
            existingSide->undoChangeProperty(Pid::PARENTHESIS_SPAN_STAFF, true);
        }
        if (existingSide->spanStavesAbove() != spanAbove) {
            existingSide->undoChangeProperty(Pid::PARENTHESIS_SPAN_STAVES_ABOVE, spanAbove);
        }
        if (existingSide->spanStavesBelow() != spanBelow) {
            existingSide->undoChangeProperty(Pid::PARENTHESIS_SPAN_STAVES_BELOW, spanBelow);
        }
        if (existingSide->track() != passageTrack) {
            existingSide->undoChangeProperty(Pid::TRACK, passageTrack);
        }
        if (prototype) {
            applyPrototypeToParenthesis(existingSide, prototype);
        } else if (style.has_value()) {
            applyStyleToParenthesis(existingSide, *style);
        }
        return existingSide;
    }

    markNotesHideGeneratedParens(elements);
    for (EngravingItem* item : elements) {
        if (item && (item->leftParen() || item->rightParen())) {
            item->undoChangeProperty(Pid::HAS_PARENTHESES, ParenthesesMode::NONE);
        }
    }
    EditParentheses::removeElementsFromParenthesisGroup(measure, elements);

    const bool anyVisible = std::any_of(elements.begin(), elements.end(), [](const EngravingItem* el) {
        return el && el->visible();
    });

    Parenthesis* paren = Factory::createParenthesis(measure);
    paren->setTrack(passageTrack);
    paren->setDirection(side);
    paren->setVisible(anyVisible);
    paren->setSpanStaff(true);
    paren->setSpanStavesAbove(spanAbove);
    paren->setSpanStavesBelow(spanBelow);

    EditParentheses::undoAddParenthesisGroup(measure,
                                             side == DirectionH::LEFT ? paren : nullptr,
                                             side == DirectionH::RIGHT ? paren : nullptr,
                                             elements, /*addToLinked*/ true);

    {
        Parenthesis::ScopedPairSyncGuard guard;
        if (prototype) {
            applyPrototypeToParenthesis(paren, prototype);
        } else if (style.has_value()) {
            applyStyleToParenthesis(paren, *style);
        }
    }

    return paren;
}

void clampSpanStavesForLinkedTarget(Parenthesis* paren, const EngravingItem* targetOwner, const EngravingItem* srcOwner,
                                    const std::vector<EngravingItem*>& targetElements)
{
    if (!paren || !targetOwner || !targetOwner->isMeasure()) {
        return;
    }

    paren->clampSpanStavesToTarget(targetOwner->score(), anchorStaffForElements(targetElements),
                                   /*singleLinkedStaff*/ targetOwner == srcOwner);
}

void enableRepeatAtSystemBreakForRedirectedHeaders(const std::set<const EngravingItem*>& redirectedHeaderSigs)
{
    for (const EngravingItem* el : redirectedHeaderSigs) {
        const ParenthesisGroup* grp = el ? el->elementParenthesisGroup() : nullptr;
        if (!grp) {
            continue;
        }
        bool changed = false;
        {
            Parenthesis::ScopedPairSyncGuard guard;
            for (Parenthesis* p : { grp->leftParen(), grp->rightParen() }) {
                if (p && !p->generated() && p->supportsRepeatAtSystemBreak() && !p->repeatAtSystemBreak()) {
                    p->undoChangeProperty(Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK, true, PropertyFlags::UNSTYLED);
                    changed = true;
                }
            }
        }
        if (changed) {
            if (const Parenthesis* any = grp->anyParen()) {
                EditParentheses::triggerLayoutForGroup(any->ownershipParentItem(), grp);
            }
        }
    }
}

const EngravingItem* resolveCanonicalHeaderSignature(const EngravingItem* item)
{
    if (!item || !item->generated() || (!item->isClef() && !item->isKeySig())) {
        return item;
    }
    const EngravingObject* parentObj = item->ownershipParent();
    const Segment* seg = (parentObj && parentObj->isSegment()) ? toSegment(parentObj) : nullptr;
    const Measure* m = seg ? seg->measure() : nullptr;
    if (!seg || !m || m->tick() <= Fraction(0, 1)) {
        return item;
    }
    if (item->isClef() && !seg->isHeaderClefType()) {
        return item;
    }
    if (item->isKeySig() && !(seg->isKeySigType() && seg->header())) {
        return item;
    }

    const Staff* staff = item->staff();
    const Score* score = item->score();
    if (!staff || !score || item->staffIdx() == muse::nidx) {
        return item;
    }

    const track_idx_t track = item->staffIdx() * VOICES;
    const bool useMM = score->style().styleB(Sid::createMultiMeasureRests);

    auto findInMeasureOrMM = [&](const Measure* baseM, SegmentType segTypes, const Fraction& tick, bool checkClef) -> const EngravingItem* {
        if (!baseM) {
            return nullptr;
        }
        const std::array<const Measure*, 2> candidates = (useMM && baseM->hasMMRest())
                                                         ? std::array<const Measure*, 2> { baseM->mmRest(), baseM }
        : std::array<const Measure*, 2> { baseM, nullptr };
        for (const Measure* cand : candidates) {
            if (!cand) {
                continue;
            }
            if (const Segment* s = cand->findSegment(segTypes, tick)) {
                if (const EngravingItem* el = s->element(track);
                    el && el != item && (checkClef ? el->isClef() : el->isKeySig())) {
                    return el;
                }
            }
        }
        return nullptr;
    };

    if (item->isClef()) {
        const Fraction srcTick = staff->currentClefTick(m->tick());
        if (const Measure* srcM = score->tick2measure(srcTick)) {
            if (const EngravingItem* el = findInMeasureOrMM(srcM, SegmentType::Clef | SegmentType::HeaderClef, srcTick, true)) {
                return el;
            }
            if (const Measure* prevMM = srcM->prevMeasureMM()) {
                if (const EngravingItem* el = findInMeasureOrMM(prevMM, SegmentType::Clef, srcTick, true)) {
                    return el;
                }
            }
            if (const Measure* prevM = srcM->prevMeasure(); prevM&& prevM != srcM->prevMeasureMM()) {
                if (const EngravingItem* el = findInMeasureOrMM(prevM, SegmentType::Clef, srcTick, true)) {
                    return el;
                }
            }
        }
        if (const Measure* firstM = score->firstMeasure(); firstM&& firstM != m) {
            if (const EngravingItem* el = findInMeasureOrMM(firstM, SegmentType::HeaderClef | SegmentType::Clef, Fraction(0, 1), true)) {
                return el;
            }
        }
        return item;
    }

    const Fraction srcTick = staff->currentKeyTick(m->tick());
    if (const Measure* srcM = score->tick2measure(srcTick)) {
        if (const EngravingItem* el = findInMeasureOrMM(srcM, SegmentType::KeySig, srcTick, false)) {
            return el;
        }
    }
    if (const Measure* firstM = score->firstMeasure(); firstM&& firstM != m) {
        if (const EngravingItem* el = findInMeasureOrMM(firstM, SegmentType::KeySig, Fraction(0, 1), false)) {
            return el;
        }
    }
    return item;
}

void deselectGroupParentheses(const EngravingItem* owner, const ParenthesisGroup* group)
{
    if (!owner || !owner->score() || !group) {
        return;
    }
    if (group->leftParen() && group->leftParen()->selected()) {
        owner->score()->deselect(group->leftParen());
    }
    if (group->rightParen() && group->rightParen()->selected()) {
        owner->score()->deselect(group->rightParen());
    }
}
} // namespace

EditParentheses::ParenthesisState EditParentheses::ParenthesisState::capture(const Parenthesis* paren)
{
    ParenthesisState state;
    if (!paren) {
        return state;
    }
    state.exists = true;
    state.visible = paren->visible();
    state.autoplace = paren->autoplace();
    state.offset = paren->offset();
    state.color = paren->color();
    if (paren->propertyFlags(Pid::Z) == PropertyFlags::NOSTYLE) {
        state.z = paren->z();
    }
    state.style = paren->parenthesisStyle();
    state.styleFlags = paren->propertyFlags(Pid::PARENTHESIS_STYLE);
    state.topExtension = paren->topExtension();
    state.bottomExtension = paren->bottomExtension();
    state.midWidth = paren->midWidth();
    state.midWidthFlags = paren->propertyFlags(Pid::PARENTHESIS_MID_WIDTH);
    state.endWidth = paren->endWidth();
    state.endWidthFlags = paren->propertyFlags(Pid::PARENTHESIS_END_WIDTH);
    state.curvature = paren->curvature();
    state.curvatureFlags = paren->propertyFlags(Pid::PARENTHESIS_CURVATURE);
    state.bracketLineWidth = paren->bracketLineWidth();
    state.bracketLineWidthFlags = paren->propertyFlags(Pid::PARENTHESIS_BRACKET_LINE_WIDTH);
    state.bracketHookLen = paren->bracketHookLen();
    state.bracketHookLenFlags = paren->propertyFlags(Pid::PARENTHESIS_BRACKET_HOOK_LEN);
    state.bracketHookPos = paren->bracketHookPos();
    state.useSmuflSymbol = paren->useSmuflSymbol();
    state.useSmuflSymbolFlags = paren->propertyFlags(Pid::PARENTHESIS_USE_SMUFL_SYMBOL);
    state.repeatAtSystemBreak = paren->repeatAtSystemBreak();
    state.repeatAtSystemBreakFlags = paren->propertyFlags(Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK);
    state.syncPair = paren->syncPair();
    state.spanStaff = paren->spanStaff();
    state.spanStavesAbove = paren->spanStavesAbove();
    state.spanStavesBelow = paren->spanStavesBelow();
    return state;
}

void EditParentheses::ParenthesisState::applyPropertiesTo(Parenthesis* paren, bool applySyncPair) const
{
    if (!exists || !paren) {
        return;
    }

    auto applyAllStyled = [this](Parenthesis* target) {
        applyStyledProperty(target, Pid::PARENTHESIS_STYLE, style, styleFlags);
        applyStyledProperty(target, Pid::PARENTHESIS_USE_SMUFL_SYMBOL, useSmuflSymbol, useSmuflSymbolFlags);
        applyStyledProperty(target, Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK, repeatAtSystemBreak, repeatAtSystemBreakFlags);
        applyStyledProperty(target, Pid::PARENTHESIS_MID_WIDTH, midWidth, midWidthFlags);
        applyStyledProperty(target, Pid::PARENTHESIS_END_WIDTH, endWidth, endWidthFlags);
        applyStyledProperty(target, Pid::PARENTHESIS_CURVATURE, curvature, curvatureFlags);
        applyStyledProperty(target, Pid::PARENTHESIS_BRACKET_LINE_WIDTH, bracketLineWidth, bracketLineWidthFlags);
        applyStyledProperty(target, Pid::PARENTHESIS_BRACKET_HOOK_LEN, bracketHookLen, bracketHookLenFlags);
    };

    if (paren->generated()) {
        for (EngravingObject* obj : paren->linkList()) {
            Parenthesis* linkedParen = toParenthesis(obj);
            linkedParen->setVisible(visible);
            linkedParen->setAutoplace(autoplace);
            linkedParen->setOffset(offset);
            if (color.isValid()) {
                linkedParen->setColor(color);
            }
            if (z.has_value() && linkedParen->z() != *z) {
                linkedParen->setZ(*z);
            }
            linkedParen->setTopExtension(topExtension);
            linkedParen->setBottomExtension(bottomExtension);
            linkedParen->setBracketHookPos(bracketHookPos);
            linkedParen->setSpanStaff(spanStaff);
            linkedParen->setSpanStavesAbove(spanStavesAbove);
            linkedParen->setSpanStavesBelow(spanStavesBelow);
            if (applySyncPair) {
                linkedParen->setSyncPair(syncPair);
            }
            applyAllStyled(linkedParen);
            linkedParen->styleChanged();
        }
        return;
    }

    Parenthesis::ScopedPairSyncGuard guard;

    if (applySyncPair) {
        paren->undoChangeProperty(Pid::PARENTHESIS_SYNC_PAIR, syncPair);
    }
    applyCommonPropertiesTo(paren);
    paren->undoChangeProperty(Pid::BRACKET_HOOK_POS, bracketHookPos);
    applyAllStyled(paren);
}

void EditParentheses::ParenthesisState::applyCommonPropertiesTo(Parenthesis* paren) const
{
    if (!exists || !paren || paren->generated()) {
        return;
    }

    Parenthesis::ScopedPairSyncGuard guard;
    paren->undoSetVisible(visible);
    paren->undoChangeProperty(Pid::AUTOPLACE, autoplace);
    paren->undoChangeProperty(Pid::OFFSET, offset);
    if (color.isValid()) {
        paren->undoChangeProperty(Pid::COLOR, color);
    }
    if (z.has_value() && paren->z() != *z) {
        paren->undoChangeProperty(Pid::Z, *z);
    }
    paren->undoChangeProperty(Pid::PARENTHESIS_TOP_EXTENSION, topExtension);
    paren->undoChangeProperty(Pid::PARENTHESIS_BOTTOM_EXTENSION, bottomExtension);
    if (paren->spanStaff() != spanStaff) {
        paren->undoChangeProperty(Pid::PARENTHESIS_SPAN_STAFF, spanStaff);
    }
    if (paren->spanStavesAbove() != spanStavesAbove) {
        paren->undoChangeProperty(Pid::PARENTHESIS_SPAN_STAVES_ABOVE, spanStavesAbove);
    }
    if (paren->spanStavesBelow() != spanStavesBelow) {
        paren->undoChangeProperty(Pid::PARENTHESIS_SPAN_STAVES_BELOW, spanStavesBelow);
    }
    applyStyledProperty(paren, Pid::PARENTHESIS_USE_SMUFL_SYMBOL, useSmuflSymbol, useSmuflSymbolFlags);
    applyStyledProperty(paren, Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK, repeatAtSystemBreak, repeatAtSystemBreakFlags);
}

void EditParentheses::ParenthesisState::applyStyleSpecificPropertiesTo(Parenthesis* paren) const
{
    if (!exists || !paren || paren->generated()) {
        return;
    }

    Parenthesis::ScopedPairSyncGuard guard;
    if (paren->parenthesisStyle() == ParenthesisStyle::BRACKET) {
        applyStyledProperty(paren, Pid::PARENTHESIS_BRACKET_LINE_WIDTH, bracketLineWidth, bracketLineWidthFlags);
        applyStyledProperty(paren, Pid::PARENTHESIS_BRACKET_HOOK_LEN, bracketHookLen, bracketHookLenFlags);
        paren->undoChangeProperty(Pid::BRACKET_HOOK_POS, bracketHookPos);
    } else {
        applyStyledProperty(paren, Pid::PARENTHESIS_MID_WIDTH, midWidth, midWidthFlags);
        applyStyledProperty(paren, Pid::PARENTHESIS_END_WIDTH, endWidth, endWidthFlags);
        applyStyledProperty(paren, Pid::PARENTHESIS_CURVATURE, curvature, curvatureFlags);
    }
}

EditParentheses::ParenthesisPairState EditParentheses::ParenthesisPairState::capture(const ParenthesisGroup* group)
{
    ParenthesisPairState state;
    if (!group) {
        return state;
    }
    if (const Parenthesis* anyParen = group->anyParen()) {
        state.generated = anyParen->generated();
    }
    state.left = ParenthesisState::capture(group->leftParen());
    state.right = ParenthesisState::capture(group->rightParen());
    return state;
}

EngravingItem* EditParentheses::canonicalTarget(EngravingItem* item)
{
    if (item && item->isSpannerSegment()) {
        return toSpannerSegment(item)->spanner();
    }
    return const_cast<EngravingItem*>(resolveCanonicalHeaderSignature(item));
}

const EngravingItem* EditParentheses::canonicalTarget(const EngravingItem* item)
{
    if (item && item->isSpannerSegment()) {
        return toSpannerSegment(item)->spanner();
    }
    return resolveCanonicalHeaderSignature(item);
}

bool EditParentheses::canHaveParentheses(const EngravingItem* item)
{
    item = canonicalTarget(item);
    if (!item) {
        return false;
    }

    switch (item->type()) {
    case ElementType::PARENTHESIS:
    case ElementType::NOTE:
    case ElementType::ACCIDENTAL:
    case ElementType::STEM:
    case ElementType::NOTEDOT:
    case ElementType::HARMONY:
    case ElementType::FRET_DIAGRAM:
    case ElementType::CLEF:
    case ElementType::KEYSIG:
    case ElementType::TIMESIG:
    case ElementType::BAR_LINE:
    case ElementType::FERMATA:
    case ElementType::BREATH:
    case ElementType::DYNAMIC:
    case ElementType::TEMPO_TEXT:
    case ElementType::EXPRESSION:
    case ElementType::TRIPLET_FEEL:
    case ElementType::STAFF_TEXT:
    case ElementType::SYSTEM_TEXT:
    case ElementType::REHEARSAL_MARK:
    case ElementType::MARKER:
    case ElementType::JUMP:
    case ElementType::LYRICS:
    case ElementType::FINGERING:
    case ElementType::STICKING:
    case ElementType::PLAYTECH_ANNOTATION:
    case ElementType::INSTRUMENT_CHANGE:
    case ElementType::FIGURED_BASS:
    case ElementType::PLAY_COUNT_TEXT:
    case ElementType::CAPO:
    case ElementType::SOUND_FLAG:
    case ElementType::STRING_TUNINGS:
    case ElementType::HARP_DIAGRAM:
    case ElementType::TUPLET:
    case ElementType::ARPEGGIO:
    case ElementType::CHORD_BRACKET:
    case ElementType::SYMBOL:
    case ElementType::FSYMBOL:
    case ElementType::AMBITUS:
    case ElementType::CHORDLINE:
    case ElementType::TREMOLO_SINGLECHORD:
    case ElementType::BAGPIPE_EMBELLISHMENT:
    case ElementType::MEASURE_REPEAT:
    case ElementType::HAIRPIN:
    case ElementType::PEDAL:
    case ElementType::OTTAVA:
    case ElementType::VOLTA:
    case ElementType::TEXTLINE:
    case ElementType::GRADUAL_TEMPO_CHANGE:
    case ElementType::TRILL:
    case ElementType::VIBRATO:
    case ElementType::LET_RING:
    case ElementType::PALM_MUTE:
    case ElementType::WHAMMY_BAR:
    case ElementType::PICK_SCRAPE:
    case ElementType::RASGUEADO:
    case ElementType::HARMONIC_MARK:
    case ElementType::GLISSANDO:
    case ElementType::NOTELINE:
    case ElementType::LYRICSLINE:
    case ElementType::GUITAR_BEND:
    case ElementType::GUITAR_BEND_HOLD:
    case ElementType::SLUR:
    case ElementType::TIE:
    case ElementType::PARTIAL_TIE:
    case ElementType::LAISSEZ_VIB:
        return true;
    case ElementType::REST:
        return !toRest(item)->isMMRest() && !toRest(item)->isGap();
    case ElementType::ARTICULATION:
    case ElementType::ORNAMENT:
    case ElementType::TAPPING: {
        // Only chord-attached articulations (not Trill-owned internal ornaments) have layout/rendering support
        if (!item->ownershipParent() || !item->ownershipParent()->isChord()) {
            return false;
        }
        const auto& artics = toChord(item->ownershipParent())->articulations();
        return std::find(artics.cbegin(), artics.cend(), item) != artics.cend();
    }
    default:
        return false;
    }
}

bool EditParentheses::canAcceptParenthesisPrototype(const EngravingItem* item, const Parenthesis* prototype)
{
    item = canonicalTarget(item);
    if (!item || !prototype || item->isParenthesis() || !canHaveParentheses(item)) {
        return false;
    }

    const ParenthesesMode resolvedMode = prototype->effectiveApplyMode();
    if (resolvedMode == ParenthesesMode::NONE) {
        return false;
    }

    if (!matchesPaletteTargetType(item, prototype->paletteTargetType())) {
        return false;
    }

    return true;
}

std::vector<EngravingItem*> EditParentheses::collectTargetsForPrototype(const Score* score, const Selection& sel,
                                                                        const Parenthesis* prototype, bool allowRangeNotes)
{
    std::vector<EngravingItem*> targets;
    if (!score || !prototype) {
        return targets;
    }

    const ElementType targetType = prototype->paletteTargetType();
    std::set<const EngravingItem*> seenCanons;
    auto appendUnique = [&targets, &seenCanons](EngravingItem* item) {
        EngravingItem* canon = canonicalTarget(item);
        if (!canon || !seenCanons.insert(canon).second) {
            return;
        }
        targets.push_back((item != canon && isSignature(canon)) ? item : canon);
    };

    // Universal prototype: RANGE passage bracketing is routed via applyParenthesisToRange (clipboard paste may still target range notes)
    if (targetType == ElementType::INVALID) {
        if (sel.isRange()) {
            if (allowRangeNotes) {
                for (Note* note : sel.uniqueNotes(muse::nidx, false)) {
                    appendUnique(note);
                }
            }
            return targets;
        }

        if (sel.isList()) {
            for (Note* note : sel.uniqueNotes(muse::nidx, false)) {
                appendUnique(note);
            }
            for (EngravingItem* el : sel.elements()) {
                if (el && !el->isNote() && canHaveParentheses(el)) {
                    appendUnique(el);
                }
            }
        }
        return targets;
    }

    if (sel.isRange()) {
        const track_idx_t track1 = staff2track(sel.staffStart());
        const track_idx_t track2 = staff2track(sel.staffEnd());

        if (targetType == ElementType::NOTE) {
            for (Note* note : sel.uniqueNotes(muse::nidx, false)) {
                if (canHaveParentheses(note)) {
                    appendUnique(note);
                }
            }
            return targets;
        }

        if (targetType == ElementType::ACCIDENTAL) {
            for (Note* note : sel.uniqueNotes(muse::nidx, false)) {
                if (Accidental* acc = note ? note->accidental() : nullptr) {
                    if (canHaveParentheses(acc)) {
                        appendUnique(acc);
                    }
                }
            }
            return targets;
        }

        if (targetType == ElementType::ARTICULATION || targetType == ElementType::ORNAMENT) {
            for (Segment* s = sel.startSegment(); s && s != sel.endSegment(); s = s->next1()) {
                if (!s->isChordRestType()) {
                    continue;
                }
                for (track_idx_t track = track1; track < track2; ++track) {
                    if (!score->selectionFilter().canSelectVoice(track)) {
                        continue;
                    }
                    EngravingItem* e = s->element(track);
                    if (!e || !e->isChord()) {
                        continue;
                    }
                    Chord* chord = toChord(e);
                    for (Articulation* artic : chord->articulations()) {
                        if (artic && score->selectionFilter().canSelect(artic)
                            && canHaveParentheses(artic) && matchesPaletteTargetType(artic, targetType)) {
                            appendUnique(artic);
                        }
                    }
                    for (Chord* grace : chord->graceNotes()) {
                        for (Articulation* artic : grace->articulations()) {
                            if (artic && score->selectionFilter().canSelect(artic)
                                && canHaveParentheses(artic) && matchesPaletteTargetType(artic, targetType)) {
                                appendUnique(artic);
                            }
                        }
                    }
                }
            }
            return targets;
        }

        if (targetType == ElementType::FERMATA) {
            for (Segment* s = sel.startSegment(); s && s != sel.endSegment(); s = s->next1()) {
                for (EngravingItem* a : s->annotations()) {
                    if (a && a->track() >= track1 && a->track() < track2
                        && score->selectionFilter().canSelect(a)
                        && canHaveParentheses(a) && matchesPaletteTargetType(a, ElementType::FERMATA)) {
                        appendUnique(a);
                    }
                }
                if (s->isBreathType()) {
                    for (track_idx_t track = track1; track < track2; ++track) {
                        EngravingItem* e = s->element(track);
                        if (e && e->isBreath() && score->selectionFilter().canSelect(e) && canHaveParentheses(e)) {
                            appendUnique(e);
                        }
                    }
                }
            }
            return targets;
        }

        if (targetType == ElementType::DYNAMIC) {
            for (Segment* s = sel.startSegment(); s && s != sel.endSegment(); s = s->next1()) {
                for (EngravingItem* a : s->annotations()) {
                    if (a && a->isDynamic() && a->track() >= track1 && a->track() < track2
                        && score->selectionFilter().canSelect(a) && canHaveParentheses(a)) {
                        appendUnique(a);
                    }
                }
            }
            return targets;
        }

        // A full-measure range starts at first(ChordRest) and ends at the measure's EndBarLine;
        // include measure-leading signature/barline segments and the closing EndBarLine when the range spans them.
        Segment* walkStart = sel.startSegment();
        if (walkStart && walkStart->measure() && walkStart == walkStart->measure()->first(SegmentType::ChordRest)) {
            walkStart = walkStart->measure()->first();
        }
        Segment* walkEnd = sel.endSegment();
        if (targetType == ElementType::BAR_LINE && walkEnd && walkEnd->isEndBarLineType()) {
            walkEnd = walkEnd->next1();
        }
        for (Segment* s = walkStart; s && s != walkEnd; s = s->next1()) {
            for (track_idx_t track = track1; track < track2; ++track) {
                EngravingItem* e = s->element(track);
                if (e && canHaveParentheses(e) && matchesPaletteTargetType(e, targetType)
                    && score->selectionFilter().canSelect(e)) {
                    appendUnique(e);
                }
            }
        }
        return targets;
    }

    if (sel.isList()) {
        for (EngravingItem* el : sel.elements()) {
            if (el && canHaveParentheses(el) && matchesPaletteTargetType(el, targetType)) {
                appendUnique(el);
            }
        }

        if (!targets.empty()) {
            return targets;
        }

        // Convenience fallback: clicking a typed palette button while a note/chord/segment item is selected
        if (targetType == ElementType::NOTE) {
            for (EngravingItem* el : sel.elements()) {
                if (el && el->isChord()) {
                    for (Note* note : toChord(el)->notes()) {
                        if (canHaveParentheses(note)) {
                            appendUnique(note);
                        }
                    }
                }
            }
        } else if (targetType == ElementType::ACCIDENTAL) {
            for (EngravingItem* el : sel.elements()) {
                if (!el) {
                    continue;
                }
                if (el->isNote()) {
                    if (Accidental* acc = toNote(el)->accidental(); canHaveParentheses(acc)) {
                        appendUnique(acc);
                    }
                } else if (el->isChord()) {
                    for (Note* note : toChord(el)->notes()) {
                        if (Accidental* acc = note ? note->accidental() : nullptr; canHaveParentheses(acc)) {
                            appendUnique(acc);
                        }
                    }
                } else if (el->isOrnament()) {
                    Ornament* orn = toOrnament(el);
                    if (Accidental* acc = orn->accidentalAbove(); canHaveParentheses(acc)) {
                        appendUnique(acc);
                    }
                    if (Accidental* acc = orn->accidentalBelow(); canHaveParentheses(acc)) {
                        appendUnique(acc);
                    }
                }
            }
        } else if (targetType == ElementType::ARTICULATION || targetType == ElementType::ORNAMENT) {
            std::vector<Chord*> chords;
            for (EngravingItem* el : sel.elements()) {
                if (!el) {
                    continue;
                }
                Chord* chord = nullptr;
                if (el->isNote()) {
                    chord = toNote(el)->chord();
                } else if (el->isChord()) {
                    chord = toChord(el);
                }
                if (chord && !muse::contains(chords, chord)) {
                    chords.push_back(chord);
                }
            }

            for (Chord* chord : chords) {
                for (Articulation* artic : chord->articulations()) {
                    if (canHaveParentheses(artic) && matchesPaletteTargetType(artic, targetType)) {
                        appendUnique(artic);
                    }
                }
            }
        } else if (targetType == ElementType::FERMATA) {
            for (EngravingItem* el : sel.elements()) {
                if (!el) {
                    continue;
                }
                Segment* seg = nullptr;
                if (el->isNote() && toNote(el)->chord()) {
                    seg = toNote(el)->chord()->segment();
                } else if (el->isChordRest()) {
                    seg = toChordRest(el)->segment();
                } else if (el->isBarLine()) {
                    seg = toBarLine(el)->segment();
                }
                if (!seg) {
                    continue;
                }
                const staff_idx_t staffIdx = el->staffIdx();
                for (EngravingItem* a : seg->annotations()) {
                    if (a && a->staffIdx() == staffIdx
                        && canHaveParentheses(a) && matchesPaletteTargetType(a, ElementType::FERMATA)) {
                        appendUnique(a);
                    }
                }
            }
        } else if (targetType == ElementType::DYNAMIC) {
            for (EngravingItem* el : sel.elements()) {
                if (!el) {
                    continue;
                }
                Segment* seg = toSegment(el->findAncestor(ElementType::SEGMENT));
                if (!seg) {
                    continue;
                }
                const staff_idx_t staffIdx = el->staffIdx();
                for (EngravingItem* a : seg->annotations()) {
                    if (a && a->isDynamic() && a->staffIdx() == staffIdx && canHaveParentheses(a)) {
                        appendUnique(a);
                    }
                }
            }
        }
    }

    return targets;
}

void EditParentheses::applyPairStateToParenthesisGroup(EngravingItem* owner, const ParenthesisGroup* group,
                                                       const ParenthesisPairState& state, bool syncLinked)
{
    if (!owner || !group) {
        return;
    }

    if (Parenthesis* leftParen = group->leftParen()) {
        if (state.left.exists) {
            state.left.applyPropertiesTo(leftParen);
        } else {
            removeSingleGroupParenthesis(owner, leftParen, syncLinked);
        }
    }

    if (Parenthesis* rightParen = group->rightParen()) {
        if (state.right.exists) {
            state.right.applyPropertiesTo(rightParen);
        } else {
            removeSingleGroupParenthesis(owner, rightParen, syncLinked);
        }
    }
}

void EditParentheses::syncParenthesisToPartner(Parenthesis* target, const Parenthesis* source)
{
    if (!target || !source || target == source) {
        return;
    }

    const ParenthesisState state = ParenthesisState::capture(source);
    state.applyPropertiesTo(target, /*applySyncPair*/ false);
}

void EditParentheses::setParenthesisSyncPair(const std::vector<Parenthesis*>& parens, bool sync)
{
    std::set<const Parenthesis*> selectedSet;
    for (Parenthesis* paren : parens) {
        if (paren) {
            selectedSet.insert(paren);
        }
    }

    std::set<const Parenthesis*> processed;
    for (Parenthesis* paren : parens) {
        if (!paren || processed.count(paren) > 0) {
            continue;
        }

        Parenthesis* partner = paren->matchingParenthesis();
        processed.insert(paren);
        if (partner) {
            processed.insert(partner);
        }

        if (!sync) {
            paren->undoChangeProperty(Pid::PARENTHESIS_SYNC_PAIR, false);
            continue;
        }

        if (partner) {
            const bool partnerSelected = selectedSet.count(partner) > 0;
            if (partnerSelected) {
                // Both sides selected: deterministically use the left parenthesis as reference
                Parenthesis* ref = (paren->direction() == DirectionH::LEFT) ? paren : partner;
                Parenthesis* target = (ref == paren) ? partner : paren;
                syncParenthesisToPartner(target, ref);
            } else {
                // Single side selected: adopt all properties from the matching partner
                syncParenthesisToPartner(paren, partner);
            }
        }

        paren->undoChangeProperty(Pid::PARENTHESIS_SYNC_PAIR, true);
    }
}

std::vector<EngravingItem*> EditParentheses::applyParenthesisToItems(Transaction&, const std::vector<EngravingItem*>& items,
                                                                     const Parenthesis* prototype,
                                                                     std::optional<ParenthesesMode> mode)
{
    std::vector<EngravingItem*> result;
    if (!prototype) {
        return result;
    }

    const ParenthesesMode resolvedMode = prototype->effectiveApplyMode(mode);
    if (resolvedMode == ParenthesesMode::NONE) {
        return result;
    }

    const ElementType paletteTargetType = prototype->paletteTargetType();
    const bool applyAsPair = resolvedMode == ParenthesesMode::BOTH;
    std::vector<EngravingItem*> noteRestItems;
    std::vector<EngravingItem*> accidentals;
    std::vector<EngravingItem*> signatureItems;
    std::vector<EngravingItem*> barLineItems;
    std::vector<Articulation*> articulations;
    std::set<const Parenthesis*> handledParens;
    std::set<const EngravingItem*> handledDirectItems;
    std::set<const EngravingItem*> redirectedHeaderSigs;

    for (EngravingItem* rawEl : items) {
        EngravingItem* el = canonicalTarget(rawEl);
        if (!canHaveParentheses(el) || !matchesPaletteTargetType(el, paletteTargetType)) {
            continue;
        }
        if (rawEl != el && isSignature(el)) {
            redirectedHeaderSigs.insert(el);
        }
        if (el->isParenthesis()) {
            Parenthesis* targetParen = toParenthesis(el);
            if (handledParens.count(targetParen) > 0) {
                continue;
            }
            handledParens.insert(targetParen);

            Parenthesis* partner = targetParen->matchingParenthesis();
            if (applyAsPair) {
                if (partner && targetParen->syncPair() && !targetParen->isIsolatedInSelection()) {
                    handledParens.insert(partner);
                }
                applyPrototypeToParenthesis(targetParen, prototype);
            } else {
                {
                    Parenthesis::ScopedPairSyncGuard guard;
                    applyPrototypeToParenthesis(targetParen, prototype);
                }
                updatePairSyncAfterSingleSideEdit(targetParen, partner, /*wasCompleted*/ false);
            }
            result.push_back(targetParen);
            continue;
        }
        if (isNoteOrRestGroupItem(el)) {
            noteRestItems.push_back(el);
        } else if (el->isAccidental()) {
            accidentals.push_back(el);
        } else if (isSignature(el)) {
            signatureItems.push_back(el);
        } else if (el->isBarLine()) {
            barLineItems.push_back(el);
        } else if (el->isArticulationFamily()) {
            articulations.push_back(toArticulation(el));
        } else if (handledDirectItems.insert(el).second) {
            if (EngravingItem* applied = applyPrototypeToTarget(makeItemTargetOps(el), prototype, resolvedMode)) {
                result.push_back(applied);
            }
        }
    }

    if (!noteRestItems.empty()) {
        std::vector<EngravingItem*> applied = applyParenthesisToNoteRestItems(noteRestItems, prototype, resolvedMode);
        result.insert(result.end(), applied.begin(), applied.end());
    }
    if (!accidentals.empty()) {
        std::vector<EngravingItem*> applied = applyParenthesisToAccidentals(accidentals, prototype, resolvedMode);
        result.insert(result.end(), applied.begin(), applied.end());
    }
    if (!signatureItems.empty()) {
        std::vector<EngravingItem*> applied = applyParenthesisToSignatureGroups(signatureItems, prototype, resolvedMode);
        result.insert(result.end(), applied.begin(), applied.end());
    }
    if (!barLineItems.empty()) {
        std::vector<EngravingItem*> applied = applyParenthesisToBarLineGroups(barLineItems, prototype, resolvedMode);
        result.insert(result.end(), applied.begin(), applied.end());
    }
    if (!articulations.empty()) {
        std::vector<EngravingItem*> applied = applyParenthesisToArticulations(articulations, prototype, resolvedMode);
        result.insert(result.end(), applied.begin(), applied.end());
    }

    enableRepeatAtSystemBreakForRedirectedHeaders(redirectedHeaderSigs);

    return result;
}

std::vector<EngravingItem*> EditParentheses::applyParenthesisToRange(Transaction&, Score* score, const Selection& sel,
                                                                     const Parenthesis* prototype,
                                                                     std::optional<ParenthesesMode> modeOverride)
{
    std::vector<EngravingItem*> result;
    if (!score || !prototype || !sel.isRange()) {
        return result;
    }

    const ParenthesesMode resolvedMode = prototype->effectiveApplyMode(modeOverride);
    if (resolvedMode == ParenthesesMode::NONE) {
        return result;
    }

    for (const PartStaffSlice& slice : partitionSelectionByPart(score, sel)) {
        SliceRangeAnchor anchor = resolveSliceRangeAnchor(score, sel, slice);
        if (anchor.empty()) {
            continue;
        }

        if (anchor.isSinglePosition()) {
            std::vector<EngravingItem*> applied = applyParenthesisToNoteRestItems(anchor.startElements, prototype, resolvedMode);
            result.insert(result.end(), applied.begin(), applied.end());
            continue;
        }

        Parenthesis* appliedLeft = nullptr;
        Parenthesis* appliedRight = nullptr;
        if (resolvedMode == ParenthesesMode::BOTH || resolvedMode == ParenthesesMode::LEFT) {
            const auto [spanAbove, spanBelow] = spanOffsetsForSlice(anchor.slice, anchor.startElements);
            if (Parenthesis* applied = applyPassageBoundary(anchor.startMeasure, anchor.startElements, DirectionH::LEFT,
                                                            spanAbove, spanBelow, prototype, std::nullopt)) {
                appliedLeft = applied;
                result.push_back(applied);
            }
        }
        if (resolvedMode == ParenthesesMode::BOTH || resolvedMode == ParenthesesMode::RIGHT) {
            const auto [spanAbove, spanBelow] = spanOffsetsForSlice(anchor.slice, anchor.endElements);
            if (Parenthesis* applied = applyPassageBoundary(anchor.endMeasure, anchor.endElements, DirectionH::RIGHT,
                                                            spanAbove, spanBelow, prototype, std::nullopt)) {
                appliedRight = applied;
                result.push_back(applied);
            }
        }
        if (resolvedMode == ParenthesesMode::BOTH && appliedLeft && appliedRight) {
            couplePassageBoundaryPair(appliedLeft, appliedRight);
        }
    }

    return result;
}

void EditParentheses::toggleParentheses(Transaction& tx, Score* score, std::optional<ParenthesisStyle> style)
{
    if (!score) {
        return;
    }

    if (score->selection().isRange()) {
        const Selection& sel = score->selection();
        std::vector<SliceRangeAnchor> anchors;
        for (const PartStaffSlice& slice : partitionSelectionByPart(score, sel)) {
            SliceRangeAnchor anchor = resolveSliceRangeAnchor(score, sel, slice);
            if (!anchor.empty()) {
                anchors.push_back(std::move(anchor));
            }
        }
        if (anchors.empty()) {
            return;
        }

        bool allMatch = true;
        for (const SliceRangeAnchor& anchor : anchors) {
            if (anchor.isSinglePosition()) {
                for (const EngravingItem* el : anchor.startElements) {
                    if (!itemHasParenthesisPair(el, style)) {
                        allMatch = false;
                        break;
                    }
                }
            } else {
                const auto [startAbove, startBelow] = spanOffsetsForSlice(anchor.slice, anchor.startElements);
                const auto [endAbove, endBelow] = spanOffsetsForSlice(anchor.slice, anchor.endElements);
                if (!hasMatchingPassageBoundary(anchor.startMeasure, anchor.startElements, DirectionH::LEFT,
                                                startAbove, startBelow, style)
                    || !hasMatchingPassageBoundary(anchor.endMeasure, anchor.endElements, DirectionH::RIGHT,
                                                   endAbove, endBelow, style)) {
                    allMatch = false;
                }
            }
            if (!allMatch) {
                break;
            }
        }

        if (allMatch) {
            for (const SliceRangeAnchor& anchor : anchors) {
                if (anchor.isSinglePosition()) {
                    removeParenthesesFromItems(tx, anchor.startElements);
                } else {
                    markNotesHideGeneratedParens(anchor.startElements);
                    removeElementsFromParenthesisGroup(anchor.startMeasure, anchor.startElements);
                    markNotesHideGeneratedParens(anchor.endElements);
                    removeElementsFromParenthesisGroup(anchor.endMeasure, anchor.endElements);
                }
            }
        } else {
            for (const SliceRangeAnchor& anchor : anchors) {
                if (anchor.isSinglePosition()) {
                    addParenthesesToItems(tx, anchor.startElements, style);
                } else {
                    const auto [startAbove, startBelow] = spanOffsetsForSlice(anchor.slice, anchor.startElements);
                    const auto [endAbove, endBelow] = spanOffsetsForSlice(anchor.slice, anchor.endElements);
                    Parenthesis* appliedLeft = applyPassageBoundary(anchor.startMeasure, anchor.startElements, DirectionH::LEFT,
                                                                    startAbove, startBelow, /*prototype*/ nullptr, style);
                    Parenthesis* appliedRight = applyPassageBoundary(anchor.endMeasure, anchor.endElements, DirectionH::RIGHT,
                                                                     endAbove, endBelow, /*prototype*/ nullptr, style);
                    if (appliedLeft && appliedRight) {
                        couplePassageBoundaryPair(appliedLeft, appliedRight);
                    }
                }
            }
        }
        return;
    }

    const std::vector<Note*> notes = score->selection().uniqueNotes(muse::nidx, false);
    std::vector<EngravingItem*> items;
    items.reserve(notes.size() + score->selection().elements().size());
    items.insert(items.end(), notes.begin(), notes.end());

    std::set<const EngravingItem*> redirectedHeaderSigs;
    for (EngravingItem* rawEl : score->selection().elements()) {
        EngravingItem* el = canonicalTarget(rawEl);
        if (!el || el->isNote()) {
            continue;
        }
        if (el->isParenthesis()) {
            if (style.has_value()) {
                applyStyleToParenthesis(toParenthesis(el), *style);
            }
            continue;
        }
        if (canHaveParentheses(el)) {
            if (rawEl != el && isSignature(el)) {
                redirectedHeaderSigs.insert(el);
            }
            if (!muse::contains(items, el)) {
                items.push_back(el);
            }
        }
    }

    if (items.empty()) {
        return;
    }

    bool add = false;
    for (const EngravingItem* el : items) {
        if (!el || !itemHasParenthesisPair(el, style)) {
            add = true;
            break;
        }
        if (redirectedHeaderSigs.count(el) > 0) {
            const ParenthesisGroup* grp = el->elementParenthesisGroup();
            if (!grp || !grp->leftParen() || !grp->rightParen()
                || !grp->leftParen()->repeatAtSystemBreak()
                || !grp->rightParen()->repeatAtSystemBreak()) {
                add = true;
                break;
            }
        }
    }

    if (add) {
        addParenthesesToItems(tx, items, style);
        enableRepeatAtSystemBreakForRedirectedHeaders(redirectedHeaderSigs);
    } else {
        removeParenthesesFromItems(tx, items);
    }
}

void EditParentheses::addParenthesesToItems(Transaction& tx, const std::vector<EngravingItem*>& items,
                                            std::optional<ParenthesisStyle> style)
{
    std::vector<EngravingItem*> noteRestItems;
    std::vector<EngravingItem*> accidentals;
    std::vector<EngravingItem*> signatureItems;
    std::vector<EngravingItem*> barLineItems;
    std::vector<Articulation*> articulations;
    std::set<const EngravingItem*> handledDirectItems;
    std::set<const EngravingItem*> redirectedHeaderSigs;

    for (EngravingItem* rawEl : items) {
        EngravingItem* el = canonicalTarget(rawEl);
        if (!canHaveParentheses(el)) {
            continue;
        }
        if (rawEl != el && isSignature(el)) {
            redirectedHeaderSigs.insert(el);
        }
        if (el->isParenthesis()) {
            if (style.has_value()) {
                applyStyleToParenthesis(toParenthesis(el), *style);
            }
            continue;
        }
        if (isNoteOrRestGroupItem(el)) {
            noteRestItems.push_back(el);
        } else if (el->isAccidental()) {
            accidentals.push_back(el);
        } else if (isSignature(el)) {
            signatureItems.push_back(el);
        } else if (el->isBarLine()) {
            barLineItems.push_back(el);
        } else if (el->isArticulationFamily()) {
            articulations.push_back(toArticulation(el));
        } else if (handledDirectItems.insert(el).second) {
            addParenthesesToTarget(makeItemTargetOps(el), style);
        }
    }

    if (!noteRestItems.empty()) {
        auto groups = getNoteRestGroups(noteRestItems, /*expandBetweenChordNotes*/ true);
        for (auto& [key, groupItems] : groups) {
            if (key.measure && !groupItems.empty()) {
                addParenthesesToTarget(makeGroupTargetOps(key.measure, groupItems), style);
            }
        }
    }

    if (!accidentals.empty()) {
        auto accGroups = getAccidentalGroups(accidentals);
        for (auto& [key, groupItems] : accGroups) {
            if (key.measure && !groupItems.empty()) {
                addParenthesesToTarget(makeGroupTargetOps(key.measure, groupItems), style);
            }
        }
        for (EngravingItem* acc : accidentals) {
            if (!isNoteOwnedAccidental(acc)) {
                addParenthesesToTarget(makeItemTargetOps(acc), style);
            }
        }
    }

    if (!signatureItems.empty()) {
        for (MeasureElementGroup& group : getSignatureGroups(signatureItems)) {
            if (group.measure && !group.elements.empty()) {
                addParenthesesToTarget(makeGroupTargetOps(group.measure, group.elements), style);
            }
        }
    }

    if (!barLineItems.empty()) {
        for (MeasureElementGroup& group : getBarLineGroups(barLineItems)) {
            if (group.measure && !group.elements.empty()) {
                addParenthesesToTarget(makeGroupTargetOps(group.measure, group.elements), style);
            }
        }
    }

    enableRepeatAtSystemBreakForRedirectedHeaders(redirectedHeaderSigs);

    if (!articulations.empty()) {
        addParenthesesToArticulations(tx, articulations, style);
    }
}

void EditParentheses::removeParenthesesFromItems(Transaction& tx, const std::vector<EngravingItem*>& items)
{
    std::vector<EngravingItem*> noteRestItems;
    std::vector<EngravingItem*> accidentals;
    std::map<Measure*, std::vector<EngravingItem*> > signaturesByMeasure;
    std::map<Measure*, std::vector<EngravingItem*> > barLinesByMeasure;
    std::vector<Articulation*> articulations;
    std::set<const EngravingItem*> handledDirectItems;

    for (EngravingItem* rawEl : items) {
        EngravingItem* el = canonicalTarget(rawEl);
        if (!el || el->isParenthesis()) {
            continue;
        }
        if (isNoteOrRestGroupItem(el)) {
            noteRestItems.push_back(el);
        } else if (el->isAccidental()) {
            accidentals.push_back(el);
        } else if (isSignature(el)) {
            if (Measure* m = el->findMeasure()) {
                auto& vec = signaturesByMeasure[m];
                if (!muse::contains(vec, el)) {
                    vec.push_back(el);
                }
            }
        } else if (el->isBarLine()) {
            if (Measure* m = el->findMeasure()) {
                auto& vec = barLinesByMeasure[m];
                if (!muse::contains(vec, el)) {
                    vec.push_back(el);
                }
            }
        } else if (el->isArticulationFamily()) {
            articulations.push_back(toArticulation(el));
        } else if (handledDirectItems.insert(el).second) {
            removeDirectParentheses(el);
        }
    }

    if (!noteRestItems.empty()) {
        auto groups = getNoteRestGroups(noteRestItems, /*expandBetweenChordNotes*/ false);
        for (auto& [key, groupItems] : groups) {
            markNotesHideGeneratedParens(groupItems);
            bool anyGenerated = false;
            for (const EngravingItem* el : groupItems) {
                if (const ParenthesisGroup* g = key.measure->findParenthesisGroupForItem(el);
                    g && g->anyParen() && g->anyParen()->generated()) {
                    anyGenerated = true;
                    break;
                }
            }
            removeElementsFromParenthesisGroup(key.measure, std::move(groupItems), /*removeFromLinked*/ true, anyGenerated);
        }
    }

    if (!accidentals.empty()) {
        auto accGroups = getAccidentalGroups(accidentals);
        for (auto& [key, groupItems] : accGroups) {
            removeElementsFromParenthesisGroup(key.measure, std::move(groupItems));
        }
        for (EngravingItem* acc : accidentals) {
            if (!isNoteOwnedAccidental(acc)) {
                removeDirectParentheses(acc);
            }
        }
    }

    auto removeMeasureItems = [](std::map<Measure*, std::vector<EngravingItem*> >& byMeasure) {
        for (auto& [measure, groupItems] : byMeasure) {
            bool anyGenerated = false;
            for (EngravingItem* el : groupItems) {
                removeDirectParentheses(el);
                if (const ParenthesisGroup* g = measure->findParenthesisGroupForItem(el);
                    g && g->anyParen() && g->anyParen()->generated()) {
                    anyGenerated = true;
                }
            }
            removeElementsFromParenthesisGroup(measure, std::move(groupItems), /*removeFromLinked*/ true, anyGenerated);
        }
    };
    removeMeasureItems(signaturesByMeasure);
    removeMeasureItems(barLinesByMeasure);

    if (!articulations.empty()) {
        removeParenthesesFromArticulations(tx, articulations);
    }
}

bool EditParentheses::removeManagedParenthesis(Parenthesis* paren, bool removeLinked)
{
    if (!paren) {
        return false;
    }

    static thread_local bool s_removingExternalPartner = false;

    paren->commitIsolationUnlinkIfNeeded();

    EngravingItem* owner = paren->ownershipParentItem();
    if (!owner) {
        return false;
    }

    if (paren->isInternalParenthesis()) {
        const bool removePair = paren->syncPair() && paren->matchingParenthesis() != nullptr;
        return owner->removeInternalParenthesis(paren, removePair, removeLinked);
    }

    if (const ParenthesisGroup* group = owner->findParenthesisGroup(paren)) {
        Parenthesis* match = paren->matchingParenthesis();
        const bool isExternalPartner = match && match->enclosingGroup() != group;
        const bool shouldRemoveExternalPartner = isExternalPartner && paren->syncPair() && !s_removingExternalPartner;

        if (isExternalPartner && !paren->syncPair() && match->syncPair()) {
            Parenthesis::ScopedPairSyncGuard guard;
            match->undoChangeProperty(Pid::PARENTHESIS_SYNC_PAIR, false);
        }

        const bool hasSameGroupPartner = match && !isExternalPartner;
        const bool dissolveGroup = (paren->syncPair() && hasSameGroupPartner) || !hasSameGroupPartner;
        if (dissolveGroup) {
            markNotesHideGeneratedParens(group->elements());
            removeElementsFromParenthesisGroup(owner, group->elements(), removeLinked, paren->generated());
        } else {
            removeSingleGroupParenthesis(owner, paren, removeLinked);
        }

        if (shouldRemoveExternalPartner && match->ownershipParentItem()
            && match->ownershipParentItem()->type() != ElementType::DUMMY) {
            s_removingExternalPartner = true;
            removeManagedParenthesis(match, removeLinked);
            s_removingExternalPartner = false;
        }
        return true;
    }

    return false;
}

void EditParentheses::detachElementFromGroupIfNeeded(EngravingItem* item, bool removeLinked)
{
    if (!item) {
        return;
    }

    std::vector<EngravingItem*> candidates;
    auto appendCandidate = [&candidates](EngravingItem* el) {
        if (el && !muse::contains(candidates, el)) {
            candidates.push_back(el);
        }
    };
    auto collectChordMembers = [&](Chord* chord, const auto& self) -> void {
        if (!chord) {
            return;
        }
        for (Note* note : chord->notes()) {
            if (note) {
                appendCandidate(note);
                appendCandidate(note->accidental());
            }
        }
        for (Chord* grace : chord->graceNotes()) {
            self(grace, self);
        }
    };

    appendCandidate(item);
    if (item->isNote()) {
        appendCandidate(toNote(item)->accidental());
    } else if (item->isChord()) {
        collectChordMembers(toChord(item), collectChordMembers);
    } else if (item->isOrnament() || item->isTrill()) {
        Ornament* orn = item->isTrill() ? toTrill(item)->ornament() : toOrnament(item);
        if (orn) {
            appendCandidate(orn->accidentalAbove());
            appendCandidate(orn->accidentalBelow());
            collectChordMembers(orn->cueNoteChord(), collectChordMembers);
        }
    }

    std::map<std::pair<EngravingItem*, bool>, std::vector<EngravingItem*> > byOwnerAndGen;
    for (EngravingItem* cand : candidates) {
        const ParenthesisGroup* group = cand->elementParenthesisGroup();
        if (!group) {
            continue;
        }
        const Parenthesis* paren = group->anyParen();
        EngravingItem* owner = paren ? paren->ownershipParentItem() : cand->ownershipParentItem();
        if (!owner || owner == item) {
            continue;
        }
        const bool isGenerated = paren && paren->generated();
        byOwnerAndGen[{ owner, isGenerated }].push_back(cand);
    }

    for (auto& [key, batch] : byOwnerAndGen) {
        removeElementsFromParenthesisGroup(key.first, std::move(batch), removeLinked, key.second);
    }
}

void EditParentheses::addParenthesesToNotes(Transaction&, const std::vector<Note*>& notes, std::optional<ParenthesisStyle> style)
{
    std::vector<EngravingItem*> items(notes.begin(), notes.end());
    auto groups = getNoteRestGroups(items, /*expandBetweenChordNotes*/ true);
    for (auto& [key, groupItems] : groups) {
        if (key.measure && !groupItems.empty()) {
            addParenthesesToTarget(makeGroupTargetOps(key.measure, groupItems), style);
        }
    }
}

void EditParentheses::addParenthesesToNotes(Transaction& tx, Score* score, std::optional<ParenthesisStyle> style)
{
    if (!score) {
        return;
    }
    addParenthesesToNotes(tx, score->selection().uniqueNotes(muse::nidx, false), style);
}

void EditParentheses::removeParenthesesFromNotes(Transaction& tx, const std::vector<Note*>& notes)
{
    std::vector<EngravingItem*> items(notes.begin(), notes.end());
    removeParenthesesFromItems(tx, items);
}

void EditParentheses::removeParenthesesFromNotes(Transaction& tx, Score* score)
{
    if (!score) {
        return;
    }
    removeParenthesesFromNotes(tx, score->selection().uniqueNotes(muse::nidx, false));
}

void EditParentheses::toggleParenthesesOnNotes(Transaction& tx, Score* score, std::optional<ParenthesisStyle> style)
{
    if (!score) {
        return;
    }
    std::vector<Note*> notes = score->selection().uniqueNotes(muse::nidx, false);
    if (notes.empty()) {
        return;
    }

    bool add = false;
    for (const Note* note : notes) {
        if (note && !itemHasParenthesisPair(note, style)) {
            add = true;
            break;
        }
    }

    if (add) {
        addParenthesesToNotes(tx, notes, style);
    } else {
        removeParenthesesFromNotes(tx, notes);
    }
}

void EditParentheses::addParenthesesToArticulations(Transaction&, const std::vector<Articulation*>& articulations,
                                                    std::optional<ParenthesisStyle> style)
{
    auto chordGroups = getChordArticulationGroups(articulations, /*expandBetweenSelected*/ true);
    for (auto& [key, groupItems] : chordGroups) {
        if (key.first && !groupItems.empty() && key.first->parenthesisGroups()) {
            addParenthesesToTarget(makeGroupTargetOps(key.first, groupItems), style);
        }
    }

    for (Articulation* artic : articulations) {
        if (!artic || (artic->ownershipParent() && artic->ownershipParent()->isChord())) {
            continue;
        }
        addParenthesesToTarget(makeItemTargetOps(artic), style);
    }
}

void EditParentheses::removeParenthesesFromArticulations(Transaction&, const std::vector<Articulation*>& articulations)
{
    auto chordGroups = getChordArticulationGroups(articulations, /*expandBetweenSelected*/ false);
    for (auto& [key, groupItems] : chordGroups) {
        Chord* chord = key.first;
        for (EngravingItem* item : groupItems) {
            if (item->leftParen() || item->rightParen()) {
                item->undoChangeProperty(Pid::HAS_PARENTHESES, ParenthesesMode::NONE);
            }
        }
        removeElementsFromParenthesisGroup(chord, std::move(groupItems));
    }

    for (Articulation* artic : articulations) {
        if (!artic || (artic->ownershipParent() && artic->ownershipParent()->isChord())) {
            continue;
        }
        artic->undoChangeProperty(Pid::HAS_PARENTHESES, ParenthesesMode::NONE);
    }
}

void EditParentheses::addParenthesisGroup(EngravingItem* owner, std::vector<EngravingItem*> elements, bool addToLinked, bool generated)
{
    if (!owner || elements.empty() || !owner->parenthesisGroups()) {
        return;
    }

    std::sort(elements.begin(), elements.end(), ParenthesisGroup::elementIsBefore);
    elements.erase(std::unique(elements.begin(), elements.end()), elements.end());

    undoAddParenthesisGroup(owner, std::move(elements), addToLinked, generated);
}

void EditParentheses::undoAddParenthesisGroup(EngravingItem* owner, Parenthesis* leftParen, Parenthesis* rightParen,
                                              std::vector<EngravingItem*> elements, bool addToLinked)
{
    if (!owner || elements.empty() || !owner->parenthesisGroups() || (!leftParen && !rightParen)) {
        delete leftParen;
        delete rightParen;
        return;
    }

    std::sort(elements.begin(), elements.end(), ParenthesisGroup::elementIsBefore);
    elements.erase(std::unique(elements.begin(), elements.end()), elements.end());

    const bool generated = (leftParen && leftParen->generated()) || (rightParen && rightParen->generated());
    if (!generated && owner->isMeasure() && toMeasure(owner)->tick() == Fraction(0, 1)) {
        // Ensure initial Measure 1 header Clef/KeySig persists with an EID when targeted by a canonical user ParenthesisGroup
        for (EngravingItem* el : elements) {
            if (el && el->generated() && (el->isClef() || el->isKeySig())) {
                el->undoChangeProperty(Pid::GENERATED, false);
            }
        }
    }
    if (leftParen) {
        leftParen->setOwnershipParent(owner);
    }
    if (rightParen) {
        rightParen->setOwnershipParent(owner);
    }

    doAddParenthesisGroup(owner, elements, leftParen, rightParen);
    if (!addToLinked) {
        return;
    }

    auto cloneLinkedParen = [generated](Parenthesis* src) -> Parenthesis* {
        if (!src) {
            return nullptr;
        }
        if (generated) {
            Parenthesis* copy = src->clone();
            copy->linkTo(src);
            return copy;
        }
        return toParenthesis(src->linkedClone());
    };

    for (LinkedGroupTarget& target : resolveLinkedGroupTargets(owner, elements)) {
        const track_idx_t linkedTrack = target.owner->isMeasure() ? target.elements.front()->track() : target.owner->track();
        const staff_idx_t linkedAnchorStaff = target.owner->isMeasure() ? anchorStaffForElements(target.elements) : muse::nidx;
        const track_idx_t linkedSpanTrack = (linkedAnchorStaff != muse::nidx)
                                            ? staff2track(linkedAnchorStaff)
                                            : trackZeroVoice(linkedTrack);
        const bool linkedAnyVisible = std::any_of(target.elements.begin(), target.elements.end(), [](const EngravingItem* el) {
            return el && el->visible();
        });

        Parenthesis* linkedLeft = cloneLinkedParen(leftParen);
        if (linkedLeft) {
            linkedLeft->setScore(target.owner->score());
            linkedLeft->setOwnershipParent(target.owner);
            linkedLeft->setTrack(linkedLeft->spanStaff() ? linkedSpanTrack : linkedTrack);
            linkedLeft->setVisible(linkedAnyVisible);
            clampSpanStavesForLinkedTarget(linkedLeft, target.owner, owner, target.elements);
        }

        Parenthesis* linkedRight = cloneLinkedParen(rightParen);
        if (linkedRight) {
            linkedRight->setScore(target.owner->score());
            linkedRight->setOwnershipParent(target.owner);
            linkedRight->setTrack(linkedRight->spanStaff() ? linkedSpanTrack : linkedTrack);
            linkedRight->setVisible(linkedAnyVisible);
            clampSpanStavesForLinkedTarget(linkedRight, target.owner, owner, target.elements);
        }

        doAddParenthesisGroup(target.owner, std::move(target.elements), linkedLeft, linkedRight);
    }
}

void EditParentheses::removeElementsFromParenthesisGroup(EngravingItem* owner, std::vector<EngravingItem*> elements, bool removeFromLinked,
                                                         bool generated)
{
    if (!owner || elements.empty() || !owner->parenthesisGroups()) {
        return;
    }

    std::map<const ParenthesisGroup*, std::vector<EngravingItem*> > elementsByGroup;
    for (EngravingItem* el : elements) {
        const ParenthesisGroup* group = owner->findParenthesisGroupForItem(el);
        if (!group) {
            continue;
        }
        auto& vec = elementsByGroup[group];
        if (!muse::contains(vec, el)) {
            vec.push_back(el);
        }
    }

    for (auto& [group, subset] : elementsByGroup) {
        std::sort(subset.begin(), subset.end(), ParenthesisGroup::elementIsBefore);

        if (subset.size() == group->size()) {
            undoRemoveParenthesisGroup(owner, group->leftParen(), group->rightParen(), removeFromLinked);
            continue;
        }

        for (EngravingItem* el : subset) {
            const ParenthesisGroup* curGroup = owner->findParenthesisGroupForItem(el);
            if (!curGroup) {
                continue;
            }
            const std::vector<EngravingItem*> curElements = curGroup->elements();
            Parenthesis* leftParen = curGroup->leftParen();
            Parenthesis* rightParen = curGroup->rightParen();
            Parenthesis* parenKey = curGroup->anyParen();
            auto pos = std::find(curElements.begin(), curElements.end(), el);

            // Split group when removing a middle element
            if (pos != curElements.end() && std::next(pos) != curElements.end() && pos != curElements.begin()) {
                const ParenthesisPairState splitState = ParenthesisPairState::capture(curGroup);
                std::vector<EngravingItem*> splitElements(pos + 1, curElements.end());

                for (EngravingItem* itemToRemove : splitElements) {
                    if (curGroup->size() == 1) {
                        undoRemoveParenthesisGroup(owner, leftParen, rightParen, removeFromLinked);
                    } else {
                        undoRemoveElementFromParenthesisGroup(owner, itemToRemove, parenKey, removeFromLinked);
                    }
                }

                const bool splitGenerated = parenKey ? parenKey->generated() : generated;
                undoAddParenthesisGroup(owner, splitElements, removeFromLinked, splitGenerated);
                applyPairStateToParenthesisGroup(owner, owner->findParenthesisGroupForItem(splitElements.front()), splitState,
                                                 removeFromLinked);
            }

            if (curGroup->size() == 1) {
                undoRemoveParenthesisGroup(owner, leftParen, rightParen, removeFromLinked);
            } else {
                undoRemoveElementFromParenthesisGroup(owner, el, parenKey, removeFromLinked);
            }
        }
    }
}

void EditParentheses::removeSingleGroupParenthesis(EngravingItem* owner, Parenthesis* paren, bool removeFromLinked)
{
    IF_ASSERT_FAILED(owner && paren) {
        return;
    }

    ParenthesisGroup* group = owner->findParenthesisGroup(paren);
    IF_ASSERT_FAILED(group) {
        LOGD() << "removeSingleGroupParenthesis: parenthesis does not belong to owner";
        return;
    }

    Parenthesis* otherParen = (paren == group->leftParen()) ? group->rightParen() : group->leftParen();
    if (!otherParen) {
        markNotesHideGeneratedParens(group->elements());
        removeElementsFromParenthesisGroup(owner, group->elements(), removeFromLinked, paren->generated());
        return;
    }

    auto removeOne = [](EngravingItem* targetOwner, ParenthesisGroup* targetGroup, Parenthesis* targetParen) {
        if (targetParen->generated()) {
            if (targetParen->selected() && targetOwner->score()) {
                targetOwner->score()->deselect(targetParen);
            }
            if (targetParen == targetGroup->leftParen()) {
                targetGroup->setLeftParen(nullptr);
            } else if (targetParen == targetGroup->rightParen()) {
                targetGroup->setRightParen(nullptr);
            }
            // Park on dummy instead of deleting synchronously (PropertiesPanel may still reference it)
            targetParen->moveToDummy();
            targetOwner->triggerLayout();
        } else {
            targetOwner->score()->undo(new RemoveSingleGroupParenthesis(targetOwner, targetGroup, targetParen));
        }
    };

    if (!removeFromLinked) {
        removeOne(owner, group, paren);
        return;
    }

    for (Parenthesis* linkedParen : snapshotLinkedParens(paren)) {
        EngravingItem* linkedOwner = linkedParen->ownershipParentItem();
        if (!linkedOwner) {
            continue;
        }
        ParenthesisGroup* linkedGroup = linkedOwner->findParenthesisGroup(linkedParen);
        if (!linkedGroup) {
            continue;
        }

        Parenthesis* linkedOther = (linkedParen == linkedGroup->leftParen()) ? linkedGroup->rightParen() : linkedGroup->leftParen();
        if (linkedOther) {
            removeOne(linkedOwner, linkedGroup, linkedParen);
        } else {
            doRemoveParenthesisGroup(linkedOwner, linkedParen);
        }
    }
}

void EditParentheses::detachGeneratedParenthesisGroup(EngravingItem* owner, ParenthesisGroup* group)
{
    if (!owner || !group) {
        return;
    }

    // Park generated parentheses on dummy instead of deleting synchronously (PropertiesPanel may still reference them)
    auto detachParen = [owner](Parenthesis* paren) {
        if (!paren) {
            return;
        }
        if (paren->selected() && owner->score()) {
            owner->score()->deselect(paren);
        }
        if (paren->score() && paren->score()->dummy()) {
            paren->moveToDummy();
        } else {
            delete paren;
        }
    };

    detachParen(group->leftParen());
    detachParen(group->rightParen());
    group->setLeftParen(nullptr);
    group->setRightParen(nullptr);

    owner->removeParenthesisGroup(group);
    delete group;
}

void EditParentheses::couplePassageBoundaryPair(Parenthesis* leftParen, Parenthesis* rightParen)
{
    if (!leftParen || !rightParen || leftParen == rightParen || leftParen->enclosingGroup() == rightParen->enclosingGroup()) {
        return;
    }
    if (!leftParen->eid().isValid()) {
        leftParen->assignNewEID();
    }
    if (!rightParen->eid().isValid()) {
        rightParen->assignNewEID();
    }
    leftParen->setPartnerEid(rightParen->eid());
    rightParen->setPartnerEid(leftParen->eid());

    for (EngravingObject* lo : leftParen->linkList()) {
        Parenthesis* lp = (lo && lo != leftParen && lo->isEngravingItem() && toEngravingItem(lo)->isParenthesis())
                          ? toParenthesis(toEngravingItem(lo))
                          : nullptr;
        if (!lp || !lp->score()) {
            continue;
        }
        for (EngravingObject* ro : rightParen->linkList()) {
            Parenthesis* rp = (ro && ro != rightParen && ro->isEngravingItem() && toEngravingItem(ro)->isParenthesis())
                              ? toParenthesis(toEngravingItem(ro))
                              : nullptr;
            if (rp && rp->score() == lp->score() && rp->staffIdx() == lp->staffIdx()
                && lp->enclosingGroup() != rp->enclosingGroup()) {
                if (!lp->eid().isValid()) {
                    lp->assignNewEID();
                }
                if (!rp->eid().isValid()) {
                    rp->assignNewEID();
                }
                lp->setPartnerEid(rp->eid());
                rp->setPartnerEid(lp->eid());
                break;
            }
        }
    }
}

void EditParentheses::validateAndSplitParenthesisGroups(Measure* measure)
{
    if (!measure || !measure->parenthesisGroups() || measure->parenthesisGroups()->empty()) {
        return;
    }

    Score* score = measure->score();
    if (!score) {
        return;
    }
    const DummyParent* dummy = score->dummy();
    const ParenthesisGroupList groupsSnapshot = *measure->parenthesisGroups();

    for (ParenthesisGroup* group : groupsSnapshot) {
        // Re-check membership because splitting/removing a group may also remove its linked twin on the same Measure
        if (!group || !muse::contains(*measure->parenthesisGroups(), group)) {
            continue;
        }
        const Parenthesis* anyParen = group->anyParen();
        if (!anyParen || anyParen->generated()) {
            continue;
        }

        auto isLiveNote = [dummy](const Note* note) -> bool {
            if (!note) {
                return false;
            }
            const Chord* ch = note->chord();
            if (!ch || !ch->ownershipParent() || ch->ownershipParent() == dummy
                || !muse::contains(ch->notes(), const_cast<Note*>(note))) {
                return false;
            }
            const Segment* seg = ch->segment();
            if (ch->isGrace()) {
                const EngravingItem* parentChord = ch->ownershipParentItem();
                if (!parentChord || !parentChord->isChord()
                    || !muse::contains(toChord(parentChord)->graceNotes(), const_cast<Chord*>(ch))) {
                    return false;
                }
                ch = toChord(parentChord);
            }
            if (ch->isTrillCueNote()) {
                return seg && seg->measure() != nullptr;
            }
            return seg && seg->measure() && seg->element(ch->track()) == ch;
        };

        std::vector<EngravingItem*> liveElements;
        liveElements.reserve(group->size());
        for (EngravingItem* el : group->elements()) {
            if (!el || !el->ownershipParent() || el->ownershipParent() == dummy || !el->findMeasure()) {
                continue;
            }
            if (el->isNote() && !isLiveNote(toNote(el))) {
                continue;
            }
            if (el->isRest()) {
                const Segment* seg = toRest(el)->segment();
                if (!seg || !seg->measure() || seg->element(el->track()) != el) {
                    continue;
                }
            }
            if (el->isAccidental()) {
                const Note* note = toAccidental(el)->note();
                if (!note || note->accidental() != el || !isLiveNote(note)) {
                    continue;
                }
            }
            if (isSignature(el) || el->isBarLine()) {
                if (!el->ownershipParent() || !el->ownershipParent()->isSegment()) {
                    continue;
                }
                const Segment* seg = toSegment(el->ownershipParent());
                if (!seg->measure() || seg->element(el->track()) != el) {
                    continue;
                }
            }
            liveElements.push_back(el);
        }

        if (liveElements.empty()) {
            undoRemoveParenthesisGroup(measure, group->leftParen(), group->rightParen(), /*removeFromLinked*/ true);
            continue;
        }

        auto rebuildSplitGroups = [measure, group](std::vector<MeasureElementGroup>& splitGroups) {
            const ParenthesisPairState state = ParenthesisPairState::capture(group);
            undoRemoveParenthesisGroup(measure, group->leftParen(), group->rightParen(), /*removeFromLinked*/ true);

            for (MeasureElementGroup& splitGroup : splitGroups) {
                Measure* dstMeasure = splitGroup.measure;
                if (!dstMeasure) {
                    continue;
                }
                splitGroup.elements.erase(std::remove_if(splitGroup.elements.begin(), splitGroup.elements.end(),
                                                         [dstMeasure](const EngravingItem* el) {
                    return !el || dstMeasure->findParenthesisGroupForItem(el) != nullptr;
                }), splitGroup.elements.end());
                if (splitGroup.elements.empty()) {
                    continue;
                }

                addParenthesisGroup(dstMeasure, splitGroup.elements, /*addToLinked*/ true, state.generated);
                applyPairStateToParenthesisGroup(dstMeasure, dstMeasure->findParenthesisGroupForItem(splitGroup.elements.front()), state,
                                                 /*syncLinked*/ true);
            }
        };

        const bool isSigGroup = std::all_of(liveElements.begin(), liveElements.end(), [](const EngravingItem* el) {
            return isSignature(el);
        });
        if (isSigGroup) {
            std::vector<MeasureElementGroup> runs = getSignatureGroups(liveElements, /*forExistingGroupValidation*/ true);
            if (runs.size() == 1 && runs.front().measure == measure
                && runs.front().elements.size() == liveElements.size() && liveElements.size() == group->size()) {
                continue;
            }

            rebuildSplitGroups(runs);
            continue;
        }

        const bool isBlGroup = std::all_of(liveElements.begin(), liveElements.end(), [](const EngravingItem* el) {
            return el->isBarLine();
        });
        if (isBlGroup) {
            std::vector<MeasureElementGroup> barLineGroups = getBarLineGroups(liveElements);
            if (barLineGroups.size() == 1 && barLineGroups.front().measure == measure
                && barLineGroups.front().elements.size() == liveElements.size() && liveElements.size() == group->size()) {
                continue;
            }

            rebuildSplitGroups(barLineGroups);
            continue;
        }

        const bool isTickGrouped = std::all_of(liveElements.begin(), liveElements.end(), [](const EngravingItem* el) {
            return el->isNote() || el->isRest() || el->isAccidental();
        });
        if (!isTickGrouped) {
            continue;
        }

        std::map<MeasureGroupKey, std::vector<EngravingItem*> > buckets;
        for (EngravingItem* el : liveElements) {
            MeasureGroupKey key { el->findMeasure(), el->tick(), el->part(), graceChordKeyForElement(el) };
            buckets[key].push_back(el);
        }

        if (buckets.size() == 1 && buckets.begin()->first.measure == measure && liveElements.size() == group->size()) {
            continue;
        }

        std::vector<MeasureElementGroup> splitGroups;
        splitGroups.reserve(buckets.size());
        for (auto& [key, bucketElements] : buckets) {
            splitGroups.push_back({ key.measure, std::move(bucketElements) });
        }
        rebuildSplitGroups(splitGroups);
    }
}

void EditParentheses::triggerLayoutForGroup(const EngravingItem* owner, const ParenthesisGroup* group)
{
    if (!owner) {
        return;
    }

    owner->triggerLayout();

    if (!owner->isMeasure() || !group) {
        return;
    }

    const Measure* measure = toMeasure(owner);
    // Clef and KeySig parentheses mirror onto generated system headers of subsequent systems;
    // extend the layout dirty range through the end of their scope so HorizontalSpacing re-runs there.
    const Measure* furthestMeasure = nullptr;
    for (const EngravingItem* el : group->elements()) {
        if (!el || (!el->isClef() && !el->isKeySig()) || el->staffIdx() == muse::nidx) {
            continue;
        }

        const track_idx_t track = el->staffIdx() * VOICES;
        const bool isClef = el->isClef();
        const Measure* lastAffected = measure;

        auto hasUserChangeIn = [isClef, track](const Measure* cand) -> bool {
            if (!cand) {
                return false;
            }
            if (isClef) {
                for (const Segment* s = cand->first(SegmentType::Clef | SegmentType::HeaderClef);
                     s; s = s->next(SegmentType::Clef | SegmentType::HeaderClef)) {
                    if (const EngravingItem* c = s->element(track); c && !c->generated()) {
                        return true;
                    }
                }
                return false;
            }
            const Segment* seg = cand->findFirstR(SegmentType::KeySig, Fraction(0, 1));
            const EngravingItem* ks = seg ? seg->element(track) : nullptr;
            return ks && !ks->generated();
        };

        for (const Measure* cur = measure->nextMeasure(); cur; cur = cur->nextMeasure()) {
            lastAffected = cur;
            if (hasUserChangeIn(cur) || (cur->hasMMRest() && hasUserChangeIn(cur->mmRest()))) {
                break;
            }
        }

        if (lastAffected && (!furthestMeasure || lastAffected->tick() > furthestMeasure->tick())) {
            furthestMeasure = lastAffected;
        }
    }

    if (furthestMeasure && furthestMeasure != measure) {
        furthestMeasure->triggerLayout();
    }
}

std::vector<EngravingItem*> EditParentheses::applyParenthesisToNoteRestItems(const std::vector<EngravingItem*>& items,
                                                                             const Parenthesis* prototype, ParenthesesMode mode)
{
    std::vector<EngravingItem*> result;
    auto groups = getNoteRestGroups(items, /*expandBetweenChordNotes*/ true);

    for (auto& [key, groupItems] : groups) {
        if (!key.measure || groupItems.empty()) {
            continue;
        }
        if (EngravingItem* applied = applyPrototypeToTarget(makeGroupTargetOps(key.measure, groupItems), prototype, mode)) {
            result.push_back(applied);
        }
    }

    return result;
}

std::vector<EngravingItem*> EditParentheses::applyParenthesisToAccidentals(const std::vector<EngravingItem*>& accidentals,
                                                                           const Parenthesis* prototype, ParenthesesMode mode)
{
    std::vector<EngravingItem*> result;
    auto accGroups = getAccidentalGroups(accidentals);

    for (auto& [key, groupItems] : accGroups) {
        if (!key.measure || groupItems.empty()) {
            continue;
        }
        if (EngravingItem* applied = applyPrototypeToTarget(makeGroupTargetOps(key.measure, groupItems), prototype, mode)) {
            result.push_back(applied);
        }
    }

    for (EngravingItem* acc : accidentals) {
        if (!acc || isNoteOwnedAccidental(acc)) {
            continue;
        }
        if (EngravingItem* applied = applyPrototypeToTarget(makeItemTargetOps(acc), prototype, mode)) {
            result.push_back(applied);
        }
    }

    return result;
}

std::vector<EngravingItem*> EditParentheses::applyParenthesisToSignatureGroups(const std::vector<EngravingItem*>& items,
                                                                               const Parenthesis* prototype, ParenthesesMode mode)
{
    std::vector<EngravingItem*> result;
    for (MeasureElementGroup& group : getSignatureGroups(items)) {
        if (!group.measure || group.elements.empty()) {
            continue;
        }
        if (EngravingItem* applied = applyPrototypeToTarget(makeGroupTargetOps(group.measure, group.elements), prototype, mode)) {
            result.push_back(applied);
        }
    }

    return result;
}

std::vector<EngravingItem*> EditParentheses::applyParenthesisToBarLineGroups(const std::vector<EngravingItem*>& items,
                                                                             const Parenthesis* prototype, ParenthesesMode mode)
{
    std::vector<EngravingItem*> result;
    for (MeasureElementGroup& group : getBarLineGroups(items)) {
        if (!group.measure || group.elements.empty()) {
            continue;
        }
        if (EngravingItem* applied = applyPrototypeToTarget(makeGroupTargetOps(group.measure, group.elements), prototype, mode)) {
            result.push_back(applied);
        }
    }

    return result;
}

std::vector<EngravingItem*> EditParentheses::applyParenthesisToArticulations(const std::vector<Articulation*>& articulations,
                                                                             const Parenthesis* prototype, ParenthesesMode mode)
{
    std::vector<EngravingItem*> result;
    if (!prototype) {
        return result;
    }

    auto chordGroups = getChordArticulationGroups(articulations, /*expandBetweenSelected*/ true);
    for (auto& [key, groupItems] : chordGroups) {
        if (!key.first || groupItems.empty() || !key.first->parenthesisGroups()) {
            continue;
        }
        if (EngravingItem* applied = applyPrototypeToTarget(makeGroupTargetOps(key.first, groupItems), prototype, mode)) {
            result.push_back(applied);
        }
    }

    for (Articulation* artic : articulations) {
        if (!artic || (artic->ownershipParent() && artic->ownershipParent()->isChord())) {
            continue;
        }
        if (EngravingItem* applied = applyPrototypeToTarget(makeItemTargetOps(artic), prototype, mode)) {
            result.push_back(applied);
        }
    }

    return result;
}

void EditParentheses::undoAddParenthesisGroup(EngravingItem* owner, std::vector<EngravingItem*> elements, bool addToLinked, bool generated)
{
    const bool anyVisible = std::any_of(elements.begin(), elements.end(), [](const EngravingItem* el) {
        return el && el->visible();
    });

    const track_idx_t track = owner->isMeasure() ? elements.front()->track() : owner->track();
    Parenthesis* leftParen = Factory::createParenthesis(owner);
    leftParen->setTrack(track);
    leftParen->setDirection(DirectionH::LEFT);
    leftParen->setGenerated(generated);
    leftParen->setVisible(anyVisible);

    Parenthesis* rightParen = Factory::createParenthesis(owner);
    rightParen->setTrack(track);
    rightParen->setDirection(DirectionH::RIGHT);
    rightParen->setGenerated(generated);
    rightParen->setVisible(anyVisible);

    undoAddParenthesisGroup(owner, leftParen, rightParen, std::move(elements), addToLinked);
}

void EditParentheses::undoRemoveElementFromParenthesisGroup(EngravingItem* owner, EngravingItem* element, Parenthesis* parenKey,
                                                            bool removeFromLinked)
{
    if (!parenKey) {
        return;
    }

    if (!removeFromLinked) {
        doRemoveElementFromParenthesisGroup(owner, element, parenKey);
        return;
    }

    for (Parenthesis* linkedParen : snapshotLinkedParens(parenKey)) {
        EngravingItem* linkedOwner = linkedParen->ownershipParentItem();
        if (!linkedOwner) {
            continue;
        }
        if (linkedParen == parenKey && linkedOwner == owner) {
            doRemoveElementFromParenthesisGroup(owner, element, parenKey);
            continue;
        }

        const ParenthesisGroup* linkedGroup = linkedOwner->findParenthesisGroup(linkedParen);
        if (!linkedGroup) {
            continue;
        }
        EngravingItem* linkedElement = nullptr;
        for (EngravingItem* cand : linkedGroup->elements()) {
            if (cand && element && (cand == element || element->isLinked(cand))) {
                linkedElement = cand;
                break;
            }
        }
        if (linkedElement) {
            doRemoveElementFromParenthesisGroup(linkedOwner, linkedElement, linkedParen);
        }
    }
}

void EditParentheses::undoRemoveParenthesisGroup(EngravingItem* owner, Parenthesis* leftParen, Parenthesis* rightParen,
                                                 bool removeFromLinked)
{
    Parenthesis* parenKey = leftParen ? leftParen : rightParen;
    if (!parenKey) {
        return;
    }

    if (!removeFromLinked) {
        doRemoveParenthesisGroup(owner, parenKey);
        return;
    }

    for (Parenthesis* linkedParen : snapshotLinkedParens(parenKey)) {
        EngravingItem* linkedOwner = linkedParen->ownershipParentItem();
        if (!linkedOwner) {
            continue;
        }
        doRemoveParenthesisGroup(linkedOwner, linkedParen);
    }
}

void EditParentheses::doAddParenthesisGroup(EngravingItem* owner, std::vector<EngravingItem*> elements, Parenthesis* leftParen,
                                            Parenthesis* rightParen)
{
    ParenthesisGroup* group = new ParenthesisGroup(leftParen, rightParen, std::move(elements));
    Parenthesis* parenKey = group->anyParen();
    if (parenKey && parenKey->generated()) {
        owner->addParenthesisGroup(group);
        owner->triggerLayout();
    } else {
        owner->score()->undo(new AddParenthesisGroup(owner, group));
    }
}

void EditParentheses::doRemoveElementFromParenthesisGroup(EngravingItem* owner, EngravingItem* element, Parenthesis* parenKey)
{
    if (!parenKey) {
        return;
    }
    if (parenKey->generated()) {
        owner->removeElementFromParenthesisGroup(element, parenKey);
        owner->triggerLayout();
    } else {
        owner->score()->undo(new RemoveElementFromParenthesisGroup(owner, element, parenKey));
    }
}

void EditParentheses::doRemoveParenthesisGroup(EngravingItem* owner, Parenthesis* parenKey)
{
    if (!parenKey) {
        return;
    }
    ParenthesisGroup* group = owner->findParenthesisGroup(parenKey);
    if (!group) {
        return;
    }

    if (parenKey->generated()) {
        detachGeneratedParenthesisGroup(owner, group);
        owner->triggerLayout();
    } else {
        owner->score()->undo(new RemoveParenthesisGroup(owner, group));
    }
}

MoveParenthesisGroup::MoveParenthesisGroup(EngravingItem* src, EngravingItem* dst, ParenthesisGroup* group)
    : m_src(src), m_dst(dst), m_group(group)
{
}

void MoveParenthesisGroup::moveGroup(EngravingItem* from, EngravingItem* to)
{
    if (!from || !to || !m_group) {
        return;
    }
    from->removeParenthesisGroup(m_group);
    if (Parenthesis* lp = m_group->leftParen()) {
        lp->setOwnershipParent(to);
    }
    if (Parenthesis* rp = m_group->rightParen()) {
        rp->setOwnershipParent(to);
    }
    to->addParenthesisGroup(m_group);
}

void MoveParenthesisGroup::redo()
{
    moveGroup(m_src, m_dst);
}

void MoveParenthesisGroup::undo()
{
    moveGroup(m_dst, m_src);
}

AddParenthesisGroup::AddParenthesisGroup(EngravingItem* owner, ParenthesisGroup* group)
    : m_owner(owner), m_group(group)
{
}

void AddParenthesisGroup::redo()
{
    m_owner->addParenthesisGroup(m_group);
    EditParentheses::triggerLayoutForGroup(m_owner, m_group);
}

void AddParenthesisGroup::undo()
{
    deselectGroupParentheses(m_owner, m_group);
    m_owner->removeParenthesisGroup(m_group);
    EditParentheses::triggerLayoutForGroup(m_owner, m_group);
}

void AddParenthesisGroup::cleanup(bool wasDone)
{
    if (!wasDone) {
        delete m_group;
        m_group = nullptr;
    }
}

RemoveParenthesisGroup::RemoveParenthesisGroup(EngravingItem* owner, ParenthesisGroup* group)
    : m_owner(owner), m_group(group)
{
}

void RemoveParenthesisGroup::redo()
{
    deselectGroupParentheses(m_owner, m_group);
    m_owner->removeParenthesisGroup(m_group);
    EditParentheses::triggerLayoutForGroup(m_owner, m_group);
}

void RemoveParenthesisGroup::undo()
{
    m_owner->addParenthesisGroup(m_group);
    EditParentheses::triggerLayoutForGroup(m_owner, m_group);
}

void RemoveParenthesisGroup::cleanup(bool wasDone)
{
    if (wasDone) {
        delete m_group;
        m_group = nullptr;
    }
}

RemoveElementFromParenthesisGroup::RemoveElementFromParenthesisGroup(EngravingItem* owner, EngravingItem* element, Parenthesis* paren)
    : m_owner(owner), m_element(element), m_paren(paren)
{
}

void RemoveElementFromParenthesisGroup::redo()
{
    EditParentheses::triggerLayoutForGroup(m_owner, m_owner->findParenthesisGroup(m_paren));
    m_owner->removeElementFromParenthesisGroup(m_element, m_paren);
}

void RemoveElementFromParenthesisGroup::undo()
{
    m_owner->addElementToParenthesisGroup(m_element, m_paren);
    EditParentheses::triggerLayoutForGroup(m_owner, m_owner->findParenthesisGroup(m_paren));
}

RemoveSingleGroupParenthesis::RemoveSingleGroupParenthesis(EngravingItem* owner, ParenthesisGroup* group, Parenthesis* paren)
    : m_owner(owner), m_group(group), m_paren(paren), m_direction(paren ? paren->direction() : DirectionH::LEFT)
{
}

void RemoveSingleGroupParenthesis::redo()
{
    if (m_direction == DirectionH::LEFT) {
        m_group->setLeftParen(nullptr);
    } else {
        m_group->setRightParen(nullptr);
    }

    if (m_paren && m_paren->selected() && m_owner->score()) {
        m_owner->score()->deselect(m_paren);
    }

    EditParentheses::triggerLayoutForGroup(m_owner, m_group);
}

void RemoveSingleGroupParenthesis::undo()
{
    if (m_direction == DirectionH::LEFT) {
        m_group->setLeftParen(m_paren);
    } else {
        m_group->setRightParen(m_paren);
    }

    EditParentheses::triggerLayoutForGroup(m_owner, m_group);
}

void RemoveSingleGroupParenthesis::cleanup(bool wasDone)
{
    if (wasDone) {
        delete m_paren;
        m_paren = nullptr;
    }
}
