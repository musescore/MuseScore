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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "readcontext.h"

#include <algorithm>

#include "global/containers.h"

#include "dom/chord.h"
#include "dom/factory.h"
#include "dom/linkedobjects.h"
#include "dom/masterscore.h"
#include "dom/measure.h"
#include "dom/note.h"
#include "dom/parenthesis.h"
#include "dom/score.h"
#include "dom/segment.h"
#include "editing/editparentheses.h"

#include "log.h"

using namespace mu::engraving;
using namespace mu::engraving::read480;

ReadContext::ReadContext(Score* score, bool pasteMode)
    : m_score(score), _pasteMode(pasteMode)
{
}

ReadContext::~ReadContext()
{
    IF_ASSERT_FAILED(m_incompleteNoteAnchoredSpanners.empty()) {
        for (auto& [spanner, startEndEIDs] : m_incompleteNoteAnchoredSpanners) {
            delete spanner;
        }

        m_incompleteNoteAnchoredSpanners.clear();
    }
    for (PendingParenGroup& pending : m_pendingParenGroups) {
        delete pending.leftParen;
        delete pending.rightParen;
    }
    m_pendingParenGroups.clear();
}

Score* ReadContext::score() const
{
    return m_score;
}

void ReadContext::setScore(Score* score)
{
    m_score = score;
}

const MStyle& ReadContext::style() const
{
    return score()->style();
}

std::shared_ptr<IEngravingFontsProvider> ReadContext::engravingFonts() const
{
    return score()->engravingFonts();
}

String ReadContext::mscoreVersion() const
{
    return m_score->mscoreVersion();
}

int ReadContext::mscVersion() const
{
    return m_score->mscVersion();
}

int ReadContext::fileDivision() const
{
    return m_score->fileDivision();
}

int ReadContext::fileDivision(int t) const
{
    return m_score->fileDivision(t);
}

double ReadContext::spatium() const
{
    return m_score->style().spatium();
}

void ReadContext::setSpatium(double v)
{
    m_score->style().set(Sid::spatium, v);
}

DummyParent* ReadContext::dummy() const
{
    return m_score->dummy();
}

Staff* ReadContext::staff(staff_idx_t n)
{
    return m_score->staff(n);
}

bool ReadContext::isSameScore(const EngravingObject* obj) const
{
    return obj->score() == m_score;
}

Fraction ReadContext::rtick() const
{
    return _curMeasure ? _tick - _curMeasure->tick() : _tick;
}

void ReadContext::setTick(const Fraction& f)
{
    _tick = f.reduced();
    _intTick = _tick.ticks();
}

void ReadContext::incTick(const Fraction& f)
{
    _tick += f;
    _tick.reduce();
    _intTick += f.ticks();
}

Location ReadContext::location(bool forceAbsFrac) const
{
    Location l = Location::absolute();
    fillLocation(l, forceAbsFrac);
    return l;
}

//---------------------------------------------------------
//   fillLocation
//    fills location fields which have default values with
//    values relevant for the current reader's position.
//    When in paste mode (or forceAbsFrac is true) absolute
//    fraction values are used and measure number is set to
//    zero.
//---------------------------------------------------------

void ReadContext::fillLocation(Location& l, bool forceAbsFrac) const
{
    constexpr Location defaults = Location::absolute();
    const bool absFrac = (pasteMode() || forceAbsFrac);
    if (l.track() == defaults.track()) {
        l.setTrack(static_cast<int>(track()));
    }
    if (l.frac() == defaults.frac()) {
        l.setFrac(absFrac ? tick() : rtick());
    }
    if (l.measure() == defaults.measure()) {
        l.setMeasure(absFrac ? 0 : currentMeasureIndex());
    }
}

//---------------------------------------------------------
//   setLocation
//    sets a new reading location, taking into account its
//    type (absolute or relative).
//---------------------------------------------------------

void ReadContext::setLocation(const Location& l)
{
    if (l.isRelative()) {
        Location newLoc = l;
        newLoc.toAbsolute(location());
        int intTicks = l.frac().ticks();
        if (_tick == Fraction::fromTicks(_intTick + intTicks)) {
            _intTick += intTicks;
            setTrack(newLoc.track() - _trackOffset);
            return;
        }
        setLocation(newLoc); // recursion
        return;
    }
    setTrack(l.track() - _trackOffset);
    setTick(l.frac() - _tickOffset);
    if (!pasteMode()) {
        assert(l.measure() == currentMeasureIndex());
        incTick(currentMeasure()->tick());
    }
}

void ReadContext::addPartAudioSettingCompat(PartAudioSettingsCompat partAudioSetting)
{
    if (_settingsCompat.audioSettings.count(partAudioSetting.instrumentId.partId) == 0) {
        _settingsCompat.audioSettings.insert({ partAudioSetting.instrumentId.partId, partAudioSetting });
    }
}

void ReadContext::addMMRestEndMeasureEID(Measure* mmrest, EID lastMeasureEID)
{
    DO_ASSERT(lastMeasureEID.isValid());
    m_mmRestEndMeasures.emplace(mmrest, lastMeasureEID);
}

void ReadContext::setMMRestEndMeasures()
{
    EIDRegister* eidRegister = score()->masterScore()->eidRegister();
    for (auto& [mmrest, lastMeasureEID] : m_mmRestEndMeasures) {
        EngravingObject* linkedElement = eidRegister->itemFromEID(lastMeasureEID);
        IF_ASSERT_FAILED(linkedElement && linkedElement->isMeasure()) {
            LOGE() << "No valid end measure found for MMRest at " << mmrest->tick().toString();
            continue;
        }

        Measure* lastMeasure = toMeasure(linkedElement);
        MeasureBase* nextMB = lastMeasure->next();
        mmrest->setNext(nextMB);
    }
}

void ReadContext::registerPastedEID(const EID& clipboardEid, const EID& fileEid)
{
    m_pastedEIDs.emplace(clipboardEid, fileEid);
}

EID ReadContext::resolvePastedEID(const EID& clipboardEid) const
{
    if (!_pasteMode) {
        return clipboardEid;
    }

    auto it = m_pastedEIDs.find(clipboardEid);
    IF_ASSERT_FAILED(it != m_pastedEIDs.end()) {
        return clipboardEid;
    }

    return it->second;
}

void ReadContext::addNoteAnchoredSpannerStartEl(Spanner* spanner, EID startElementEID)
{
    auto it = m_incompleteNoteAnchoredSpanners.find(spanner);
    if (it != m_incompleteNoteAnchoredSpanners.end()) {
        it->second.first = startElementEID;
    } else {
        m_incompleteNoteAnchoredSpanners.emplace(spanner, std::make_pair(startElementEID, EID::invalid()));
    }
}

void ReadContext::addNoteAnchoredSpannerEndEl(Spanner* spanner, EID endElementEID)
{
    auto it = m_incompleteNoteAnchoredSpanners.find(spanner);
    if (it != m_incompleteNoteAnchoredSpanners.end()) {
        it->second.second = endElementEID;
    } else {
        m_incompleteNoteAnchoredSpanners.emplace(spanner, std::make_pair(EID::invalid(), endElementEID));
    }
}

void ReadContext::connectNoteAnchoredSpanners()
{
    EIDRegister* eidRegister = score()->masterScore()->eidRegister();
    for (auto& [spanner, startEndEIDs] : m_incompleteNoteAnchoredSpanners) {
        EID startElementEID = startEndEIDs.first;
        EID endElementEID = startEndEIDs.second;
        EngravingItem* startElement = toEngravingItem(eidRegister->itemFromEID(startElementEID));
        EngravingItem* endElement = toEngravingItem(eidRegister->itemFromEID(endElementEID));
        IF_ASSERT_FAILED(startElement && startElement->isNote()) {
            LOGD() << "Could not find note element for " << spanner->typeName();
            delete spanner;
            continue;
        }
        IF_ASSERT_FAILED(endElement && endElement->isNote()) {
            LOGD() << "Could not find end note for " << spanner->typeName();
            delete spanner;
            continue;
        }

        Note* startNote = toNote(startElement);
        Note* endNote = toNote(endElement);
        spanner->setNoteSpan(startNote, endNote);

        if (spanner->isTie()) {
            Tie* tie = toTie(spanner);
            startNote->setTieFor(tie);
            endNote->setTieBack(tie);
        } else {
            score()->addElement(spanner);
        }
    }
    m_incompleteNoteAnchoredSpanners.clear();
}

void ReadContext::addPendingParenGroup(EngravingItem* owner, Parenthesis* leftParen, Parenthesis* rightParen,
                                       std::vector<EID> elementEIDs, std::vector<EngravingItem*> directElements)
{
    PendingParenGroup pending;
    pending.owner = owner;
    pending.leftParen = leftParen;
    pending.rightParen = rightParen;
    pending.elementEIDs = std::move(elementEIDs);
    pending.directElements = std::move(directElements);
    m_pendingParenGroups.push_back(std::move(pending));
}

void ReadContext::addPendingPartnerParen(EID parenEid)
{
    if (parenEid.isValid() && !muse::contains(m_pendingPartnerParenEids, parenEid)) {
        m_pendingPartnerParenEids.push_back(parenEid);
    }
}

void ReadContext::resolvePendingParenGroups()
{
    EIDRegister* eidRegister = score()->masterScore()->eidRegister();
    std::vector<PendingParenGroup> pendingGroups = std::move(m_pendingParenGroups);
    m_pendingParenGroups.clear();

    for (PendingParenGroup& pending : pendingGroups) {
        std::vector<EngravingItem*> elements;
        elements.reserve(pending.directElements.size() + pending.elementEIDs.size());

        for (EngravingItem* el : pending.directElements) {
            if (el) {
                elements.push_back(el);
            }
        }
        for (const EID& rawEid : pending.elementEIDs) {
            EID eid = rawEid;
            if (_pasteMode) {
                auto it = m_pastedEIDs.find(rawEid);
                if (it == m_pastedEIDs.end()) {
                    continue;
                }
                eid = it->second;
            }
            EngravingObject* obj = eidRegister->itemFromEID(eid);
            if (!obj || !obj->isEngravingItem()) {
                LOGW() << "ParenGroup ElementEID not found or not an EngravingItem: " << eid.toStdString();
                continue;
            }
            elements.push_back(toEngravingItem(obj));
        }

        EngravingItem* owner = pending.owner;
        if (!owner && !elements.empty()) {
            owner = elements.front()->findMeasure();
        }

        if (!owner || !owner->parenthesisGroups() || elements.empty()) {
            delete pending.leftParen;
            delete pending.rightParen;
            continue;
        }

        elements.erase(std::remove_if(elements.begin(), elements.end(), [owner, this](const EngravingItem* el) {
            if (!el || owner->findParenthesisGroupForItem(el) != nullptr) {
                return true;
            }
            if (owner->isMeasure() && el->findMeasure() != owner) {
                return true;
            }
            if (_pasteMode && owner->isMeasure()) {
                // Guard against elements read and then removed before group resolution (e.g. overwritten by makeGapVoice)
                const Segment* seg = toSegment(el->findAncestor(ElementType::SEGMENT));
                if (!seg || seg->measure() != owner) {
                    return true;
                }
                if (el->isNote() || el->isAccidental()) {
                    const Note* note = el->isNote() ? toNote(el) : (el->ownershipParent()
                                                                    && el->ownershipParent()->isNote() ? toNote(el->ownershipParent())
                                                                    : nullptr);
                    const Chord* chord = note ? note->chord() : nullptr;
                    if (chord && chord->isTrillCueNote()) {
                        return false;
                    }
                    const Chord* rootChord = (chord && chord->isGrace() && chord->ownershipParent()
                                              && chord->ownershipParent()->isChord()) ? toChord(chord->ownershipParent()) : chord;
                    if (!rootChord || seg->element(rootChord->track()) != rootChord) {
                        return true;
                    }
                } else if (el->ownershipParent() == seg) {
                    if (seg->element(el->track()) != el && !muse::contains(seg->annotations(), const_cast<EngravingItem*>(el))) {
                        return true;
                    }
                }
            }
            return false;
        }), elements.end());

        if (elements.empty()) {
            delete pending.leftParen;
            delete pending.rightParen;
            continue;
        }

        const track_idx_t groupTrack = elements.front()->track();
        Parenthesis* leftParen = pending.leftParen;
        Parenthesis* rightParen = pending.rightParen;
        if (!leftParen && !rightParen) {
            leftParen = Factory::createParenthesis(owner);
            leftParen->setTrack(groupTrack);
            rightParen = Factory::createParenthesis(owner);
            rightParen->setDirection(DirectionH::RIGHT);
            rightParen->setTrack(groupTrack);
        } else {
            if (leftParen) {
                leftParen->setOwnershipParent(owner);
                if (_pasteMode || leftParen->track() == muse::nidx) {
                    leftParen->setTrack(groupTrack);
                }
            }
            if (rightParen) {
                rightParen->setOwnershipParent(owner);
                if (_pasteMode || rightParen->track() == muse::nidx) {
                    rightParen->setTrack(groupTrack);
                }
            }
        }

        if (_pasteMode) {
            EditParentheses::undoAddParenthesisGroup(owner, leftParen, rightParen, std::move(elements));
        } else {
            owner->addParenthesisGroup(new ParenthesisGroup(leftParen, rightParen, std::move(elements)));
        }
    }

    std::vector<EID> pendingPartnerEids = std::move(m_pendingPartnerParenEids);
    m_pendingPartnerParenEids.clear();
    for (const EID& parenEid : pendingPartnerEids) {
        EngravingObject* selfObj = parenEid.isValid() ? eidRegister->itemFromEID(parenEid) : nullptr;
        Parenthesis* p = (selfObj && selfObj->isEngravingItem() && toEngravingItem(selfObj)->isParenthesis())
                         ? toParenthesis(toEngravingItem(selfObj))
                         : nullptr;
        if (!p) {
            continue;
        }
        EID resolvedEid = p->partnerEid();
        if (_pasteMode) {
            auto it = m_pastedEIDs.find(resolvedEid);
            resolvedEid = (it != m_pastedEIDs.end()) ? it->second : EID::invalid();
        }
        EngravingObject* partnerObj = resolvedEid.isValid() ? eidRegister->itemFromEID(resolvedEid) : nullptr;
        Parenthesis* partner = (partnerObj && partnerObj->isEngravingItem() && toEngravingItem(partnerObj)->isParenthesis())
                               ? toParenthesis(toEngravingItem(partnerObj))
                               : nullptr;
        if (!partner || partner == p || partner->score() != p->score()) {
            Parenthesis::ScopedPairSyncGuard guard;
            p->setPartnerEid(EID::invalid());
            p->setSyncPair(false);
            continue;
        }
        p->setPartnerEid(resolvedEid);
        if (_pasteMode) {
            for (EngravingObject* lo : p->linkList()) {
                Parenthesis* lp = (lo && lo != p && lo->isEngravingItem() && toEngravingItem(lo)->isParenthesis())
                                  ? toParenthesis(toEngravingItem(lo))
                                  : nullptr;
                if (!lp || !lp->score()) {
                    continue;
                }
                for (EngravingObject* ro : partner->linkList()) {
                    Parenthesis* rp = (ro && ro != partner && ro->isEngravingItem() && toEngravingItem(ro)->isParenthesis())
                                      ? toParenthesis(toEngravingItem(ro))
                                      : nullptr;
                    if (rp && rp->score() == lp->score() && rp->staffIdx() == lp->staffIdx()) {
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
    }
}
