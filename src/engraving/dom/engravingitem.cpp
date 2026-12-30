/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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

/**
 \file
 Implementation of EngravingItem, ElementList
*/

#include "engravingitem.h"

#include <cmath>

#include "containers.h"
#include "io/buffer.h"
#include "translation.h"

#include "iengravingconfiguration.h"
#include "iengravingcontextconfiguration.h"
#include "iengravingfont.h"

#include "rw/rwregister.h"

#include "types/typesconv.h"

#include "rendering/iscorerenderer.h"
#include "rendering/score/autoplace.h"
#include "rendering/score/chordlayout.h"
#include "rendering/score/tlayout.h"

#ifndef ENGRAVING_NO_ACCESSIBILITY
#include "accessibility/accessibleitem.h"
#include "accessibility/accessibleroot.h"
#endif

#include "../editing/addremoveelement.h"
#include "../editing/editdata.h"
#include "../editing/editparentheses.h"
#include "../editing/editproperty.h"
#include "../editing/elementeditdata.h"
#include "../editing/navigation.h"

#include "chord.h"
#include "dummyparent.h"
#include "factory.h"
#include "linkedobjects.h"
#include "masterscore.h"
#include "measure.h"
#include "mscore.h"
#include "note.h"
#include "page.h"
#include "parenthesis.h"
#include "part.h"
#include "rootitem.h"
#include "score.h"
#include "segment.h"
#include "shape.h"
#include "sig.h"
#include "staff.h"
#include "stafflines.h"
#include "stafftype.h"
#include "system.h"

#include "log.h"
#define LOG_PROP() if (0) LOGD()

using namespace muse::io;
using namespace muse::draw;
using namespace mu::engraving;
using namespace mu::engraving::rendering::score;

namespace mu::engraving {
EngravingItem::EngravingItem(const ElementType& type, EngravingObject* parent, ElementFlags f)
    : EngravingObject(type, parent)
{
    m_flags         = f;
    m_color         = configuration()->defaultColor();
    m_z             = -1;
    m_minDistance   = 0.0_sp;
}

EngravingItem::EngravingItem(const EngravingItem& e, bool link)
    : EngravingObject(e)
{
    m_offset     = e.m_offset;
    m_track      = e.m_track;
    m_flags      = e.m_flags;
    setFlag(ElementFlag::SELECTED, false);
    m_z          = e.m_z;
    m_color      = e.m_color;
    m_minDistance = e.m_minDistance;
    m_excludeVerticalAlign = e.m_excludeVerticalAlign;
    itemDiscovered = false;

    m_accessibleEnabled = e.m_accessibleEnabled;

    if (e.m_leftParenthesis) {
        m_leftParenthesis = e.m_leftParenthesis->clone();
        m_leftParenthesis->setOwnershipParent(this);
        m_leftParenthesis->setTrack(track());
        if (link && !e.m_leftParenthesis->generated()) {
            score()->undo(new Link(m_leftParenthesis, e.m_leftParenthesis));
        }
    }
    if (e.m_rightParenthesis) {
        m_rightParenthesis = e.m_rightParenthesis->clone();
        m_rightParenthesis->setOwnershipParent(this);
        m_rightParenthesis->setTrack(track());
        if (link && !e.m_rightParenthesis->generated()) {
            score()->undo(new Link(m_rightParenthesis, e.m_rightParenthesis));
        }
    }
}

EngravingItem::~EngravingItem()
{
    delete m_leftParenthesis;
    m_leftParenthesis = nullptr;
    delete m_rightParenthesis;
    m_rightParenthesis = nullptr;

    Score::onElementDestruction(this);

    delete m_layoutData;
}

#ifndef ENGRAVING_NO_ACCESSIBILITY
void EngravingItem::setupAccessible()
{
    if (m_accessible) {
        return;
    }

    static const std::set<ElementType> accessibleDisabled = {
        ElementType::LEDGER_LINE
    };

    if (score() && !score()->isPaletteScore()) {
        if (!muse::contains(accessibleDisabled, type())) {
            m_accessible = createAccessible();
            m_accessible->setup();
        }
    }
}

#endif

bool EngravingItem::accessibleEnabled() const
{
    return m_accessibleEnabled;
}

void EngravingItem::setAccessibleEnabled(bool enabled)
{
    m_accessibleEnabled = enabled;
}

EngravingItem* EngravingItem::accessibleParentItem() const
{
    if (EngravingItem* p = layoutParent()) {
        return p;
    }

    if (ownershipParent()) {
        // attached to something, but not placed anywhere: in neither tree
        return nullptr;
    }

    // not attached to anything: head of the tree those objects form
    return score() && score()->dummy() ? score()->dummy()->rootItem() : nullptr;
}

EngravingItemList EngravingItem::accessibleChildren() const
{
    return childrenItems();
}

EngravingItem* EngravingItem::ownershipParentItem() const
{
    EngravingObject* p = ownershipParent();
    if (p && p->isEngravingItem()) {
        return toEngravingItem(p);
    }

    return nullptr;
}

EngravingItem* EngravingItem::layoutParent() const
{
    return ownershipParentItem();
}

const std::shared_ptr<IEngravingConfiguration>& EngravingItem::configuration() const
{
    return score()->configuration.get();
}

const muse::modularity::ContextPtr& EngravingItem::iocContext() const
{
    return score()->iocContext();
}

const std::shared_ptr<IEngravingContextConfiguration>& EngravingItem::contextConfiguration() const
{
    return score()->contextConfiguration.get();
}

const std::shared_ptr<rendering::IScoreRenderer>& EngravingItem::renderer() const
{
    return score()->renderer.get();
}

#ifndef ENGRAVING_NO_ACCESSIBILITY
AccessibleItemPtr EngravingItem::createAccessible()
{
    return std::make_shared<AccessibleItem>(this);
}

void EngravingItem::notifyAboutNameChanged()
{
    if (!selected()) {
        return;
    }

    if (m_accessible) {
        doInitAccessible();
        m_accessible->accessibleRoot()->notifyAboutFocusedElementNameChanged();
    }
}

#endif

//---------------------------------------------------------
//   spatiumChanged
//---------------------------------------------------------

void EngravingItem::spatiumChanged(double oldValue, double newValue)
{
    if (offsetIsSpatiumDependent()) {
        m_offset *= (newValue / oldValue);
    }
}

//---------------------------------------------------------
//   localSpatiumChanged
//    the scale of a staff changed
//---------------------------------------------------------

void EngravingItem::localSpatiumChanged(double oldValue, double newValue)
{
    if (offsetIsSpatiumDependent()) {
        m_offset *= (newValue / oldValue);
    }
}

//---------------------------------------------------------
//   spatium
//---------------------------------------------------------

double EngravingItem::spatium() const
{
    EngravingItem* p = layoutParent();
    if (systemFlag() || (p && p->systemFlag())) {
        return style().spatium();
    }
    Staff* s = staff();
    return s ? s->spatium(this) : style().spatium();
}

double EngravingItem::defaultSpatium() const
{
    return style().defaultSpatium();
}

bool EngravingItem::isInteractionAvailable() const
{
    if (!getProperty(Pid::VISIBLE).toBool() && (score()->printing() || !score()->isShowInvisible())) {
        return false;
    }

    return true;
}

//---------------------------------------------------------
//   offsetIsSpatiumDependent
//---------------------------------------------------------

bool EngravingItem::offsetIsSpatiumDependent() const
{
    return sizeIsSpatiumDependent() || (m_flags & ElementFlag::ON_STAFF);
}

Sid EngravingItem::defaultPosSid() const
{
    return Sid::NOSTYLE;
}

PointF EngravingItem::defaultPos() const
{
    Sid styleId = defaultPosSid();

    if (styleId == Sid::NOSTYLE) {
        return PointF();
    }

    PointF offsetPos = style().value(styleId).value<PointF>();
    if (offsetIsSpatiumDependent()) {
        offsetPos *= spatium();
    } else {
        offsetPos *= DPMM;
    }

    return offsetPos;
}

PlacementV EngravingItem::placement() const
{
    return flag(ElementFlag::PLACE_ABOVE) && !isSystemObjectBelowBottomStaff() ? PlacementV::ABOVE : PlacementV::BELOW;
}

//---------------------------------------------------------
//   magS
//---------------------------------------------------------

double EngravingItem::magS() const
{
    return mag() * (style().spatium() / defaultSpatium());
}

//---------------------------------------------------------
//   name
//---------------------------------------------------------

TranslatableString EngravingItem::subtypeUserName() const
{
    return {};
}

String EngravingItem::translatedSubtypeUserName() const
{
    return subtypeUserName().translated();
}

//---------------------------------------------------------
//   linkedClone
//---------------------------------------------------------

EngravingItem* EngravingItem::linkedClone()
{
    EngravingItem* e = clone();
    score()->undo(new Link(e, this));
    if (m_leftParenthesis && e->m_leftParenthesis && !m_leftParenthesis->generated() && !e->m_leftParenthesis->links()) {
        score()->undo(new Link(e->m_leftParenthesis, m_leftParenthesis));
    }
    if (m_rightParenthesis && e->m_rightParenthesis && !m_rightParenthesis->generated() && !e->m_rightParenthesis->links()) {
        score()->undo(new Link(e->m_rightParenthesis, m_rightParenthesis));
    }
    return e;
}

//---------------------------------------------------------
//   setScore
//---------------------------------------------------------

void EngravingItem::setScore(Score* s)
{
    EngravingObject::setScore(s);
    if (m_leftParenthesis) {
        m_leftParenthesis->setScore(s);
    }
    if (m_rightParenthesis) {
        m_rightParenthesis->setScore(s);
    }
    if (InternalParenthesisList* internalParens = internalParentheses()) {
        internalParens->setScore(s);
    }
}

//---------------------------------------------------------
//   undoUnlink
//---------------------------------------------------------

void EngravingItem::undoUnlink()
{
    EngravingObject::undoUnlink();
    if (m_leftParenthesis) {
        m_leftParenthesis->undoUnlink();
    }
    if (m_rightParenthesis) {
        m_rightParenthesis->undoUnlink();
    }
    if (InternalParenthesisList* internalParens = internalParentheses()) {
        internalParens->undoUnlink();
    }
}

//---------------------------------------------------------
//   deleteLater
//---------------------------------------------------------

void EngravingItem::deleteLater()
{
    if (selected()) {
        score()->deselect(this);
    }
    masterScore()->cmdState().deleteLater(this);
}

//---------------------------------------------------------
//   scanElements
/// If leaf node, apply `func` on this element (after checking if it is visible).
/// Otherwise, recurse over all children (see ScoreElement::scanElements).
/// Note: This function is overridden in some classes to skip certain children,
/// or to apply `func` even to non-leaf nodes.
//---------------------------------------------------------

void EngravingItem::scanElements(std::function<void(EngravingItem*)> func)
{
    if (m_leftParenthesis) {
        m_leftParenthesis->scanElements(func);
    }

    if (m_rightParenthesis) {
        m_rightParenthesis->scanElements(func);
    }

    if (InternalParenthesisList* internalParens = internalParentheses()) {
        internalParens->scanElements(func);
    }

    func(this);
}

bool EngravingItem::collectForDrawing() const
{
    if (!visible() && !score()->isShowInvisible()) {
        return false;
    }

    return true;
}

//---------------------------------------------------------
//   reset
//---------------------------------------------------------

void EngravingItem::reset()
{
    undoResetProperty(Pid::AUTOPLACE);
    undoResetProperty(Pid::PLACEMENT);
    undoResetProperty(Pid::MIN_DISTANCE);
    undoResetProperty(Pid::OFFSET);
    undoResetProperty(Pid::LEADING_SPACE);
    EngravingObject::reset();
}

//---------------------------------------------------------
//   change
//---------------------------------------------------------

void EngravingItem::change(EngravingItem* o, EngravingItem* n)
{
    remove(o);
    add(n);
}

//---------------------------------------------------------
//   staff
//---------------------------------------------------------

Staff* EngravingItem::staff() const
{
    if (!hasStaff() || score()->staves().empty()) {
        return nullptr;
    }

    return score()->staff(staffIdx());
}

bool EngravingItem::hasStaff() const
{
    return m_track != muse::nidx;
}

//---------------------------------------------------------
//   staffType
//---------------------------------------------------------

const StaffType* EngravingItem::staffType() const
{
    Staff* s = staff();
    return s ? s->staffTypeForElement(this) : nullptr;
}

//---------------------------------------------------------
//   onTabStaff
//---------------------------------------------------------

bool EngravingItem::onTabStaff() const
{
    const StaffType* stt = staffType();
    return stt ? stt->isTabStaff() : false;
}

bool EngravingItem::onJianpuStaff() const
{
    const Staff* st = staff();
    return st ? st->isJianpuStaff(tick()) : false;
}

bool EngravingItem::hasGrips() const
{
    return gripsCount() > 0;
}

track_idx_t EngravingItem::track() const
{
    return m_track;
}

void EngravingItem::setTrack(track_idx_t val)
{
    IF_ASSERT_FAILED(val < m_score->ntracks() || val == 0 || val == muse::nidx || m_score->isPaletteScore()) {
        // Zero and muse::nidx have special use cases.
        // In all other cases the track can't be larger than the total track count.
        return;
    }

    m_track = val;

    if (m_leftParenthesis) {
        m_leftParenthesis->setTrack(val);
    }
    if (m_rightParenthesis) {
        m_rightParenthesis->setTrack(val);
    }
    if (InternalParenthesisList* internalParens = internalParentheses()) {
        internalParens->setTrack(val);
    }
}

//---------------------------------------------------------
//   z
//---------------------------------------------------------

int EngravingItem::z() const
{
    if (m_z == -1) {
        m_z = int(type()) * 100;
    }
    return m_z;
}

void EngravingItem::setZ(int val)
{
    m_z = val;
}

staff_idx_t EngravingItem::staffIdx() const
{
    return track2staff(m_track);
}

void EngravingItem::setStaffIdx(staff_idx_t val)
{
    voice_idx_t voiceIdx = voice();
    setTrack(staff2track(val, voiceIdx == muse::nidx ? 0 : voiceIdx));
}

staff_idx_t EngravingItem::effectiveStaffIdx() const
{
    if (!systemFlag()) {
        return vStaffIdx();
    }

    const System* system = toSystem(findAncestor(ElementType::SYSTEM));
    if (!system || system->vbox()) {
        return vStaffIdx();
    }

    if (isSystemObjectBelowBottomStaff()) {
        return system->lastVisibleStaff();
    }

    staff_idx_t originalStaffIdx = staffIdx();
    if (originalStaffIdx == muse::nidx) {
        return muse::nidx;
    }

    const Measure* m = findMeasure();

    // TODO - make more system markings ignore empty cutaway measures
    auto cutawayMeasureNo =[&](staff_idx_t staffIdx) {
        if (!m) {
            return false;
        }
        bool measureNo = isMeasureNumber();
        bool staffVisible = m->mstaves()[staffIdx]->visible();
        bool cutaway = score()->staff(staffIdx)->cutaway() && m->isEmpty(staffIdx);
        return (cutaway || !staffVisible) && measureNo;
    };

    const std::vector<Staff*>& systemObjectStaves = m_score->systemObjectStaves(); // CAUTION: may not be ordered
    if (originalStaffIdx > 0) {
        staff_idx_t prevSysObjStaffIdx = 0;
        for (Staff* sysObjStaff : systemObjectStaves) {
            staff_idx_t sysObjStaffIdx = sysObjStaff->idx();
            if (sysObjStaffIdx > prevSysObjStaffIdx && sysObjStaffIdx < originalStaffIdx) {
                prevSysObjStaffIdx = sysObjStaffIdx;
            }
        }

        bool omitObject = true;
        for (staff_idx_t stfIdx = prevSysObjStaffIdx; stfIdx < originalStaffIdx; ++stfIdx) {
            if (m_score->staff(stfIdx)->show() && system->staff(stfIdx)->show() && !cutawayMeasureNo(stfIdx)) {
                omitObject = false;
                break;
            }
        }

        if (omitObject) {
            // If all staves between this and the previous system object are hidden
            // we omit this object because it will be replaced by the upper one
            return muse::nidx;
        }
    }

    if (m_score->staff(originalStaffIdx)->show() && system->staff(originalStaffIdx)->show() && !cutawayMeasureNo(originalStaffIdx)) {
        return originalStaffIdx;
    }

    return system->nextVisibleStaff(originalStaffIdx);
}

bool EngravingItem::isTopSystemObject() const
{
    return systemFlag() && track() == 0;
}

staff_idx_t EngravingItem::vStaffIdx() const
{
    return staffIdx();
}

voice_idx_t EngravingItem::voice() const
{
    return track2voice(m_track);
}

void EngravingItem::setVoice(voice_idx_t v)
{
    setTrack((m_track / VOICES) * VOICES + v);
}

//---------------------------------------------------------
//   tick
//---------------------------------------------------------

Fraction EngravingItem::tick() const
{
    // walks EngravingObject, because the chain leaves EngravingItem at the score
    for (const EngravingObject* e = ownershipParent(); e; e = e->ownershipParent()) {
        if (e->isSegment()) {
            return toSegment(e)->tick();
        } else if (e->isMeasureBase()) {
            return toMeasureBase(e)->tick();
        }
    }
    return Fraction(0, 1);
}

//---------------------------------------------------------
//   rtick
//---------------------------------------------------------

Fraction EngravingItem::rtick() const
{
    for (const EngravingObject* e = ownershipParent(); e; e = e->ownershipParent()) {
        if (e->isSegment()) {
            return toSegment(e)->rtick();
        }
    }
    return Fraction(0, 1);
}

//---------------------------------------------------------
//   beat
//---------------------------------------------------------

Fraction EngravingItem::beat() const
{
    // Returns an appropriate fraction of ticks for use as a "Beat" reference
    // in the Select All Similar filter.
    int bar, beat, ticks;
    TimeSigMap* tsm = score()->sigmap();
    tsm->tickValues(tick().ticks(), &bar, &beat, &ticks);
    int ticksB = ticks_beat(tsm->timesig(tick().ticks()).timesig().denominator());

    Fraction complexFraction((++beat * ticksB) + ticks, ticksB);
    return complexFraction.reduced();
}

//---------------------------------------------------------
//   part
//---------------------------------------------------------

Part* EngravingItem::part() const
{
    Staff* s = staff();
    return s ? s->part() : 0;
}

Part* EngravingItem::originPart() const
{
    Part* p = part();
    return p ? p->originPart(track(), tick()) : nullptr;
}

void EngravingItem::setColor(const Color& c)
{
    m_color = c;
}

Color EngravingItem::color() const
{
    return m_color;
}

//---------------------------------------------------------
//   curColor
//---------------------------------------------------------

Color EngravingItem::curColor(const rendering::PaintOptions& opt) const
{
    return curColor(getProperty(Pid::VISIBLE).toBool(), opt);
}

//---------------------------------------------------------
//   curColor
//---------------------------------------------------------

Color EngravingItem::curColor(bool isVisible, const rendering::PaintOptions& opt) const
{
    return curColor(isVisible, color(), opt);
}

Color EngravingItem::curColor(bool isVisible, Color normalColor, const rendering::PaintOptions& opt) const
{
    if (opt.isPrinting) {
        // For printing, always use the actual color of the item (default black unless overridden by the user)
        return normalColor;
    }

    if (flag(ElementFlag::DROP_TARGET)) {
        return configuration()->highlightSelectionColor(track() == muse::nidx ? 0 : voice());
    }

    bool marked = false;
    if (isNote()) {
        marked = toNote(this)->mark();
    }

    auto maybeOverrideColor = [&](Color c) -> Color {
        if (opt.overrideItemColor) {
            return opt.overrideItemColor(this, c);
        }
        return c;
    };

    if (selected() || marked) {
        voice_idx_t voiceForColorChoice = track() == muse::nidx ? 0 : voice();
        if (hasVoiceAssignmentProperties()) {
            VoiceAssignment voiceAssignment = getProperty(Pid::VOICE_ASSIGNMENT).value<VoiceAssignment>();
            if (voiceAssignment != VoiceAssignment::CURRENT_VOICE_ONLY) {
                voiceForColorChoice = VOICES;
            }
        }
        return maybeOverrideColor(
            configuration()->selectionColor(voiceForColorChoice, isVisible, isUnlinkedFromMaster()));
    }

    if (!isVisible) {
        return configuration()->invisibleColor();
    }

    if (!opt.ignoreDisplayedDefaultColor && normalColor == configuration()->defaultColor()) {
        return maybeOverrideColor(configuration()->displayedDefaultColor(opt.invertColors));
    }

    if (opt.invertColors) {
        return maybeOverrideColor(normalColor.inverted());
    }
    return maybeOverrideColor(normalColor);
}

PointF EngravingItem::systemPos() const
{
    // Returns position in system coordinates. Only applicable to items
    // that have a System ancestor.

    IF_ASSERT_FAILED(findAncestor(ElementType::SYSTEM)) {
        return PointF();
    }

    PointF result = pos();
    EngravingItem* ancestor = layoutParent();
    while (ancestor && !ancestor->isSystem()) {
        result += ancestor->pos();
        ancestor = ancestor->layoutParent();
    }

    return result;
}

//---------------------------------------------------------
//   pagePos
//    return position in canvas coordinates
//---------------------------------------------------------

PointF EngravingItem::pagePos() const
{
    PointF p(pos());
    EngravingItem* parent = layoutParent();
    if (parent == nullptr) {
        return p;
    }

    staff_idx_t idx = effectiveStaffIdx();

    if (idx == muse::nidx) {
        idx = vStaffIdx();
    }

    auto measureStaffY = [this](const Measure* measure, staff_idx_t idx) -> double {
        if (!measure) {
            return 0.0;
        }
        if (measure->mstaves().size() <= idx) {
            LOGD("staffIdx out of bounds: %s", typeName());
            return 0.0;
        }
        return measure->staffLines(idx)->y();
    };

    auto systemStaffY = [this](const System* system, staff_idx_t idx) -> double {
        if (!system) {
            return 0.0;
        }
        if (system->staves().size() <= idx) {
            LOGD("staffIdx out of bounds: %s", typeName());
            return 0.0;
        }
        return system->staffYpage(idx);
    };

    if (m_flags & ElementFlag::ON_STAFF) {
        // Segments, measures and systems all contain multiple staves
        // Find the position of the stave that this item is on
        if (parent->isSegment()) {
            Segment* segment = toSegment(parent);
            Measure* measure = segment ? segment->measure() : nullptr;
            System* system = measure ? measure->system() : nullptr;
            p.ry() += measureStaffY(measure, idx) + systemStaffY(system, idx);
        } else if (parent->isMeasure()) {
            Measure* measure = toMeasure(parent);
            System* system = measure->system();
            p.ry() += measureStaffY(measure, idx) + systemStaffY(system, idx);
        } else if (parent->isSystem()) {
            System* system = toSystem(parent);
            p.ry() += systemStaffY(system, idx);
        } else {
            return p + parent->pagePos();
        }
        p.rx() = pageX();
    } else {
        if (parent->layoutParent()) {
            p += parent->pagePos();
        }
    }
    return p;
}

//---------------------------------------------------------
//   canvasPos
//---------------------------------------------------------

PointF EngravingItem::canvasPos() const
{
    PointF p(pos());
    EngravingItem* parent = layoutParent();
    if (parent == nullptr) {
        return p;
    }

    staff_idx_t idx = effectiveStaffIdx();

    if (idx == muse::nidx) {
        idx = vStaffIdx();
    }

    auto measureStaffY = [this](const Measure* measure, staff_idx_t idx) -> double {
        if (!measure) {
            return 0.0;
        }
        if (measure->mstaves().size() <= idx) {
            LOGD("staffIdx out of bounds: %s", typeName());
            return 0.0;
        }
        return measure->staffLines(idx)->y();
    };

    auto systemStaffY = [this](const System* system, staff_idx_t idx) -> double {
        if (!system) {
            return 0.0;
        }
        if (system->staves().size() <= idx) {
            LOGD("staffIdx out of bounds: %s", typeName());
            return 0.0;
        }
        return system->staffYpage(idx);
    };

    auto pageY = [](const Page* page) -> double {
        if (!page) {
            return 0.0;
        }
        return page->y();
    };

    if (m_flags & ElementFlag::ON_STAFF) {
        // Segments, measures and systems all contain multiple staves
        // Find the position of the stave that this item is on
        if (parent->isSegment()) {
            Segment* segment = toSegment(parent);
            Measure* measure = segment ? segment->measure() : nullptr;
            System* system = measure ? measure->system() : nullptr;
            Page* page = system ? system->page() : nullptr;
            p.ry() += measureStaffY(measure, idx) + systemStaffY(system, idx) + pageY(page);
        } else if (parent->isMeasure()) {
            Measure* measure = toMeasure(parent)->coveringMMRestOrThis();
            System* system = measure->system();
            Page* page = system->page();
            p.ry() += measureStaffY(measure, idx) + systemStaffY(system, idx) + pageY(page);
        } else if (parent->isSystem()) {
            System* system = toSystem(parent);
            p.ry() += systemStaffY(system, idx);
        } else {
            return p + parent->canvasPos();
        }
        p.rx() = canvasX();
    } else {
        p += parent->canvasPos();
    }
    return p;
}

//---------------------------------------------------------
//   pageX
//---------------------------------------------------------

double EngravingItem::pageX() const
{
    double xp = x();
    for (EngravingItem* e = layoutParent(); e && e->layoutParent(); e = e->layoutParent()) {
        xp += e->x();
    }
    return xp;
}

//---------------------------------------------------------
//    canvasX
//---------------------------------------------------------

double EngravingItem::canvasX() const
{
    double xp = x();
    for (EngravingItem* e = layoutParent(); e; e = e->layoutParent()) {
        xp += e->x();
    }
    return xp;
}

//---------------------------------------------------------
//   contains
//    Return true if p is inside the shape of the object.
//    Note: p is in page coordinates
//---------------------------------------------------------

bool EngravingItem::contains(const PointF& p) const
{
    return shape().contains(p - pagePos());
}

//---------------------------------------------------------
//  intersects
//    Return true if \a rr intersects bounding box of object.
//    Note: \a rr is in page coordinates
//---------------------------------------------------------

bool EngravingItem::intersects(const RectF& rr) const
{
    return shape().intersects(rr.translated(-pagePos()));
}

bool EngravingItem::hitShapeContains(const PointF& p) const
{
    return hitShape().contains(p - pagePos());
}

bool EngravingItem::hitShapeIntersects(const RectF& rr) const
{
    return hitShape().intersects(rr.translated(-pagePos()));
}

//---------------------------------------------------------
//   remove
///   Remove \a el from the list. Return true on success.
//---------------------------------------------------------

bool ElementList::remove(EngravingItem* el)
{
    auto i = find(begin(), end(), el);
    if (i == end()) {
        return false;
    }
    erase(i);
    return true;
}

//---------------------------------------------------------
//   replace
//---------------------------------------------------------

void ElementList::replace(EngravingItem* o, EngravingItem* n)
{
    auto i = find(begin(), end(), o);
    if (i == end()) {
        LOGD("ElementList::replace: element not found");
        return;
    }
    *i = n;
}

//---------------------------------------------------------
//   dump
//---------------------------------------------------------

void EngravingItem::dump() const
{
    const LayoutData* ldata = this->ldata();
    LOGD("---EngravingItem: %s, pos(%4.2f,%4.2f)"
         "\n   bbox(%g,%g,%g,%g)"
         "\n   abox(%g,%g,%g,%g)"
         "\n  parent: %p",
         typeName(), ldata->pos().x(), ldata->pos().y(),
         ldata->bbox().x(), ldata->bbox().y(), ldata->bbox().width(), ldata->bbox().height(),
         pageBoundingRect().x(), pageBoundingRect().y(), pageBoundingRect().width(), pageBoundingRect().height(),
         ownershipParent());
}

//---------------------------------------------------------
//   mimeData
//---------------------------------------------------------

muse::ByteArray EngravingItem::mimeData(const PointF& dragOffset) const
{
    auto buffer = Buffer::opened(IODevice::WriteOnly);
    XmlWriter xml(&buffer);

    xml.startElement("EngravingItem");
    if (isNote()) {
        xml.tagFraction("duration", toNote(this)->chord()->ticks());
    }
    if (!dragOffset.isNull()) {
        xml.tagPoint("dragOffset", dragOffset);
    }

    rw::RWRegister::writer()->writeItem(this, xml);

    xml.endElement();
    xml.flush();
    buffer.close();
    return buffer.data();
}

//---------------------------------------------------------
//   readType
//    return new position of QDomElement in e
//---------------------------------------------------------

ElementType EngravingItem::readType(XmlReader& e, PointF* dragOffset, Fraction* duration)
{
    while (e.readNextStartElement()) {
        if (e.name() == "EngravingItem") {
            while (e.readNextStartElement()) {
                const AsciiStringView tag = e.name();
                if (tag == "dragOffset") {
                    *dragOffset = e.readPoint();
                } else if (tag == "duration") {
                    *duration = e.readFraction();
                } else {
                    ElementType type = TConv::fromXml(tag, ElementType::INVALID);
                    if (type == ElementType::INVALID) {
                        break;
                    }
                    return type;
                }
            }
        } else {
            e.unknown();
        }
    }
    return ElementType::INVALID;
}

//---------------------------------------------------------
//   readMimeData
//---------------------------------------------------------

EngravingItem* EngravingItem::readMimeData(Score* score, const muse::ByteArray& data, PointF* dragOffset, Fraction* duration)
{
    XmlReader e(data);

    const ElementType type = EngravingItem::readType(e, dragOffset, duration);
    if (type == ElementType::INVALID) {
        LOGD("cannot read type");
        return nullptr;
    }

    EngravingItem* el = Factory::createItem(type, score->dummy(), false);
    if (el) {
        rw::RWRegister::reader()->readItem(el, e);
    }

    return el;
}

//---------------------------------------------------------
//   add
//---------------------------------------------------------

void EngravingItem::add(EngravingItem* e)
{
    switch (e->type()) {
    case ElementType::PARENTHESIS: {
        Parenthesis* p = toParenthesis(e);
        if (track() != muse::nidx) {
            p->setTrack(track());
        }
        if (!visible()) {
            p->setVisible(false);
        }
        if (p->direction() == DirectionH::LEFT) {
            if (m_leftParenthesis && m_leftParenthesis != p) {
                delete m_leftParenthesis;
            }
            m_leftParenthesis = p;
        } else if (p->direction() == DirectionH::RIGHT) {
            if (m_rightParenthesis && m_rightParenthesis != p) {
                delete m_rightParenthesis;
            }
            m_rightParenthesis = p;
        }
        p->styleChanged();
        break;
    }
    default:
        LOGD("EngravingItem: cannot add %s to %s", e->typeName(), typeName());
    }
}

//---------------------------------------------------------
//   remove
//---------------------------------------------------------

void EngravingItem::remove(EngravingItem* e)
{
    switch (e->type()) {
    case ElementType::PARENTHESIS: {
        if (e == m_leftParenthesis) {
            m_leftParenthesis = nullptr;
        }
        if (e == m_rightParenthesis) {
            m_rightParenthesis = nullptr;
        }
        break;
    }
    default:
        ASSERT_X(String(u"EngravingItem: cannot remove %1 from %2").arg(String::fromAscii(e->typeName()), String::fromAscii(typeName())));
    }
}

//---------------------------------------------------------
//   acceptDrop
//---------------------------------------------------------

bool EngravingItem::acceptDrop(EditData& data) const
{
    const EngravingItem* e = data.dropElement;
    if (e && e->isParenthesis()) {
        return EditParentheses::canAcceptParenthesisPrototype(this, toParenthesis(e));
    }

    return false;
}

//---------------------------------------------------------
//   drop
//---------------------------------------------------------

EngravingItem* EngravingItem::drop(Transaction& tx, EditData& data)
{
    EngravingItem* e = data.dropElement;
    if (!e || !e->isParenthesis()) {
        return nullptr;
    }

    const std::vector<EngravingItem*> applied = EditParentheses::applyParenthesisToItems(tx, { this }, toParenthesis(e));
    delete e;
    data.dropElement = nullptr;

    return applied.empty() ? nullptr : applied.front();
}

//---------------------------------------------------------
//   elementLessThan
//---------------------------------------------------------

bool elementLessThan(const EngravingItem* const e1, const EngravingItem* const e2)
{
    if (e1->z() == e2->z()) {
        if (e1->selected() && !e2->selected()) {
            return false;
        }
        if (!e1->selected() && e2->selected()) {
            return true;
        }
        if (e1->visible() && !e2->visible()) {
            return false;
        }
        if (!e1->visible() && e2->visible()) {
            return true;
        }

        return e1->track() < e2->track();
    }

    return e1->z() < e2->z();
}

//---------------------------------------------------------
//   autoplace
//---------------------------------------------------------

bool EngravingItem::autoplace() const
{
    if (!score() || !style().styleB(Sid::autoplaceEnabled)) {
        return false;
    }
    return !flag(ElementFlag::NO_AUTOPLACE);
}

//---------------------------------------------------------
//   getProperty
//---------------------------------------------------------

PropertyValue EngravingItem::getProperty(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::TICK:
        return tick();
    case Pid::TRACK:
        return track();
    case Pid::VOICE:
        return voice();
    case Pid::GENERATED:
        return generated();
    case Pid::COLOR:
        return PropertyValue::fromValue(color());
    case Pid::VISIBLE:
        return visible();
    case Pid::SELECTED:
        return selected();
    case Pid::OFFSET:
        return PropertyValue::fromValue(m_offset);
    case Pid::MIN_DISTANCE:
        return m_minDistance;
    case Pid::PLACEMENT:
        return placement();
    case Pid::AUTOPLACE:
        return autoplace();
    case Pid::Z:
        return z();
    case Pid::SYSTEM_FLAG:
        return systemFlag();
    case Pid::SIZE_SPATIUM_DEPENDENT:
        return sizeIsSpatiumDependent();
    case Pid::POSITION_LINKED_TO_MASTER:
        return _isPositionLinkedToMaster;
    case Pid::APPEARANCE_LINKED_TO_MASTER:
        return _isAppearanceLinkedToMaster;
    case Pid::EXCLUDE_FROM_OTHER_PARTS:
        return _excludeFromOtherParts;
    case Pid::EXCLUDE_VERTICAL_ALIGN:
        return m_excludeVerticalAlign;
    case Pid::HAS_PARENTHESES:
        return parenthesesMode();
    default:
        if (ownershipParent()) {
            return ownershipParent()->getProperty(propertyId);
        }

        return PropertyValue();
    }
}

//---------------------------------------------------------
//   setProperty
//---------------------------------------------------------

bool EngravingItem::setProperty(Pid propertyId, const PropertyValue& v)
{
    switch (propertyId) {
    case Pid::TRACK:
        setTrack(v.value<track_idx_t>());
        break;
    case Pid::VOICE:
        setVoice(v.value<voice_idx_t>());
        break;
    case Pid::GENERATED:
        setGenerated(v.toBool());
        break;
    case Pid::COLOR:
        setColor(v.value<Color>());
        break;
    case Pid::VISIBLE:
        setVisible(v.toBool());
        break;
    case Pid::SELECTED:
        setSelected(v.toBool());
        break;
    case Pid::OFFSET:
        m_offset = v.value<PointF>();
        break;
    case Pid::MIN_DISTANCE:
        setMinDistance(v.value<Spatium>());
        break;
    case Pid::PLACEMENT:
        setPlacement(v.value<PlacementV>());
        break;
    case Pid::AUTOPLACE:
        setAutoplace(v.toBool());
        break;
    case Pid::Z:
        setZ(v.toInt());
        break;
    case Pid::SYSTEM_FLAG:
        setSystemFlag(v.toBool());
        break;
    case Pid::SIZE_SPATIUM_DEPENDENT:
        setSizeIsSpatiumDependent(v.toBool());
        break;
    case Pid::POSITION_LINKED_TO_MASTER:
        if (_isPositionLinkedToMaster == v.toBool()) {
            break;
        }
        if (!_isPositionLinkedToMaster) {
            relinkPropertiesToMaster(PropertyGroup::POSITION);
        }
        setPositionLinkedToMaster(v.toBool());
        break;
    case Pid::APPEARANCE_LINKED_TO_MASTER:
        if (_isAppearanceLinkedToMaster == v.toBool()) {
            break;
        }
        if (!_isAppearanceLinkedToMaster) {
            relinkPropertiesToMaster(PropertyGroup::APPEARANCE);
        }
        setAppearanceLinkedToMaster(v.toBool());
        break;
    case Pid::EXCLUDE_FROM_OTHER_PARTS:
        setExcludeFromOtherParts(v.toBool());
        break;
    case Pid::EXCLUDE_VERTICAL_ALIGN:
        setExcludeVerticalAlign(v.toBool());
        break;
    case Pid::HAS_PARENTHESES:
        setParenthesesMode(v.value<ParenthesesMode>());
        break;
    default:
        if (ownershipParent()) {
            return ownershipParent()->setProperty(propertyId, v);
        }

        LOG_PROP() << typeName() << " unknown <" << propertyName(propertyId) << ">(" << int(propertyId) << "), data: " << v.value<String>();
        return false;
    }
    triggerLayout();
    return true;
}

void EngravingItem::manageExclusionFromParts(bool exclude)
{
    if (exclude) {
        const std::list<EngravingObject*> links = linkList();
        for (EngravingObject* linkedObject : links) {
            if (linkedObject->score() == score()) {
                continue;
            }
            EngravingItem* linkedItem = toEngravingItem(linkedObject);
            if (linkedItem->selected()) {
                linkedItem->score()->deselect(linkedItem);
            }
            linkedItem->score()->undoRemoveElement(linkedItem, false);
            linkedItem->undoUnlink();
        }
    } else {
        score()->undoAddElement(this, /*addToLinkedStaves*/ true, /*ctrlModifier*/ false, this);
    }
}

EngravingItem* EngravingItem::sharedItem() const
{
    return ldata()->m_sharedItem;
}

const std::vector<EngravingItem*>& EngravingItem::originItems() const
{
    return ldata()->m_originItems;
}

void EngravingItem::connectSharedItem(EngravingItem* sharedItem, EngravingItem* originItem)
{
    if (originItem->ldata()->m_sharedItem == sharedItem) {
        return;
    }

    IF_ASSERT_FAILED(sharedItem->type() == originItem->type()) {
        return;
    }

    IF_ASSERT_FAILED(!sharedItem->isChord() && !originItem->isChord()) {
        // Notes are connected, not chords
        return;
    }

    IF_ASSERT_FAILED(sharedItem->ldata()->m_sharedItem == nullptr && originItem->ldata()->m_originItems.empty()) {
        return;
    }

    originItem->mutldata()->m_sharedItem = sharedItem;

    std::vector<EngravingItem*>& curOriginItems = sharedItem->mutldata()->m_originItems;
    auto it = std::lower_bound(curOriginItems.begin(), curOriginItems.end(), originItem, [](EngravingItem* item1, EngravingItem* item2) {
        return item1->track() < item2->track();
    });

    curOriginItems.insert(it, originItem);
}

void EngravingItem::disconnectSharedItem(EngravingItem* sharedItem, EngravingItem* originItem)
{
    IF_ASSERT_FAILED(originItem->m_layoutData->m_sharedItem == sharedItem) {
        return;
    }

    originItem->m_layoutData->m_sharedItem = nullptr;

    DO_ASSERT(muse::remove(sharedItem->m_layoutData->m_originItems, originItem));
}

void EngravingItem::disconnectAllOriginItems(EngravingItem* sharedItem)
{
    for (EngravingItem* originItem : sharedItem->originItems()) {
        originItem->m_layoutData->m_sharedItem = nullptr;
    }

    sharedItem->m_layoutData->m_originItems.clear();
}

void EngravingItem::disconnectSharedTree(EngravingItem* item)
{
    auto disconnect = [](EngravingItem* item) {
        if (EngravingItem* sharedItem = item->sharedItem()) {
            disconnectSharedItem(sharedItem, item);
        }

        disconnectAllOriginItems(item);
    };

    if (item->isSpanner()) {
        disconnect(item);
        for (SpannerSegment* ss : toSpanner(item)->spannerSegments()) {
            ss->scanElements(disconnect);
        }
        return;
    }

    item->scanElements(disconnect);
}

bool EngravingItem::isBefore(const EngravingItem* item) const
{
    if (!item) {
        return false;
    }
    if (tick() != item->tick()) {
        return tick() < item->tick();
    }

    const Measure* thisMeasure = findMeasure();
    const Measure* otherMeasure = item->findMeasure();
    if (thisMeasure != otherMeasure) {
        return thisMeasure->isBefore(otherMeasure);
    }

    const EngravingItem* thisSeg = findAncestor(ElementType::SEGMENT);
    const EngravingItem* otherSeg = item->findAncestor(ElementType::SEGMENT);
    if (!thisSeg || !otherSeg || !thisSeg->isSegment() || !otherSeg->isSegment()) {
        return false;
    }

    return toSegment(thisSeg)->goesBefore(toSegment(otherSeg));
}

const Staff* EngravingItem::staffToCenterAgainst(bool above, const System* system) const
{
    const Part* thisPart = part();
    const Staff* thisStaff = staff();
    if (!thisPart || !thisStaff) {
        return nullptr;
    }

    const Fraction itemTick = tick();
    const Instrument* thisPartInstrument = thisPart->instrument(itemTick);
    const bool thisInstrumentIsVocal = thisPartInstrument && thisPartInstrument->isVocalInstrument();
    const bool participatesInStaffCentering = thisPart->nstaves() > 1 || thisInstrumentIsVocal;
    if (!participatesInStaffCentering) {
        return nullptr;
    }

    if (!system) {
        if (isSpanner()) {
            const Segment* startSeg = toSpanner(this)->startSegment();
            system = startSeg ? startSeg->measure()->system() : nullptr;
        } else {
            system = toSystem(findAncestor(ElementType::SYSTEM));
        }
    }

    if (!system) {
        return nullptr;
    }

    const staff_idx_t thisIdx = thisStaff->idx();
    const staff_idx_t otherIdx = above ? system->prevVisibleStaff(thisIdx) : system->nextVisibleStaff(thisIdx);
    if (otherIdx == muse::nidx) {
        return nullptr;
    }

    const Staff* otherStaff = score()->staff(otherIdx);
    if (!otherStaff) {
        return nullptr;
    }

    const Part* otherPart = otherStaff->part();
    if (otherPart == thisPart) {
        return otherStaff;
    }

    const Instrument* otherPartInstrument = otherPart->instrument(itemTick);
    const bool otherInstrumentIsVocal = otherPartInstrument && otherPartInstrument->isVocalInstrument();

    // If the staves are not of the same part, only allow centering if they are both vocal parts:
    return thisInstrumentIsVocal && otherInstrumentIsVocal ? otherStaff : nullptr;
}

bool EngravingItem::appliesToAllVoicesInInstrument() const
{
    return hasVoiceAssignmentProperties()
           && getProperty(Pid::VOICE_ASSIGNMENT).value<VoiceAssignment>() == VoiceAssignment::ALL_VOICE_IN_INSTRUMENT;
}

void EngravingItem::setInitialTrackAndVoiceAssignment(track_idx_t track, bool curVoiceOnlyOverride)
{
    IF_ASSERT_FAILED(track != muse::nidx) {
        return;
    }

    if (configuration()->dynamicsApplyToAllVoices() && !curVoiceOnlyOverride) {
        setTrack(trackZeroVoice(track));
        setProperty(Pid::VOICE_ASSIGNMENT, VoiceAssignment::ALL_VOICE_IN_INSTRUMENT);
    } else {
        setTrack(track);
        setProperty(Pid::VOICE_ASSIGNMENT, VoiceAssignment::CURRENT_VOICE_ONLY);
    }
}

void EngravingItem::checkVoiceAssignmentCompatibleWithTrack()
{
    voice_idx_t currentVoice = voice();
    VoiceAssignment voiceAssignment = getProperty(Pid::VOICE_ASSIGNMENT).value<VoiceAssignment>();

    if (voiceAssignment != VoiceAssignment::CURRENT_VOICE_ONLY && currentVoice != 0) {
        setProperty(Pid::TRACK, trackZeroVoice(track()));
    }
}

bool EngravingItem::elementAppliesToTrack(const track_idx_t refTrack) const
{
    if (!hasVoiceAssignmentProperties()) {
        return refTrack == track();
    }
    const VoiceAssignment voiceAssignment = getProperty(Pid::VOICE_ASSIGNMENT).value<VoiceAssignment>();

    return elementAppliesToTrack(track(), refTrack, voiceAssignment, part());
}

void EngravingItem::setPlacementBasedOnVoiceAssignment(DirectionV styledDirection)
{
    PlacementV oldPlacement = placement();
    PlacementV newPlacement = PlacementV::BELOW;

    DirectionV internalDirectionProperty = getProperty(Pid::DIRECTION).value<DirectionV>();
    const bool directionIsAuto = internalDirectionProperty == DirectionV::AUTO && styledDirection == DirectionV::AUTO;
    const bool centerBetweenStaves = getProperty(Pid::CENTER_BETWEEN_STAVES).value<AutoOnOff>() == AutoOnOff::ON;
    const bool gapAbove = directionIsAuto && centerBetweenStaves && staffToCenterAgainst(true);
    const bool gapBelow = directionIsAuto && centerBetweenStaves && staffToCenterAgainst(false);

    if (internalDirectionProperty != DirectionV::AUTO) {
        newPlacement = internalDirectionProperty == DirectionV::UP ? PlacementV::ABOVE : PlacementV::BELOW;
    } else if (styledDirection != DirectionV::AUTO) {
        newPlacement = styledDirection == DirectionV::UP ? PlacementV::ABOVE : PlacementV::BELOW;
    } else if (centerBetweenStaves && part()->nstaves() > 1 && (gapAbove || gapBelow)) {
        bool isOnLastStaffOfInstrument = staffIdx() == part()->staves().back()->idx();
        newPlacement = isOnLastStaffOfInstrument ? PlacementV::ABOVE : PlacementV::BELOW;
    } else {
        VoiceAssignment voiceAssignment = getProperty(Pid::VOICE_ASSIGNMENT).value<VoiceAssignment>();
        if (voiceAssignment == VoiceAssignment::ALL_VOICE_IN_INSTRUMENT || voiceAssignment == VoiceAssignment::ALL_VOICE_IN_STAFF) {
            if (style().styleB(Sid::dynamicsHairpinsAboveForVocalStaves) && originPart()->instrument(tick())->isVocalInstrument()) {
                newPlacement = PlacementV::ABOVE;
            } else {
                newPlacement = PlacementV::BELOW;
            }
        } else if (voice() == 0) {
            // Put above the staff only in case of multiple voices at this tick (similar to stem directions)
            const Measure* measure = score()->tick2measure(tick());
            Fraction startTick = Fraction(-1, 1);
            Fraction length = Fraction(-1, 1);
            if (isSpanner()) {
                startTick = tick();
                length = toSpanner(this)->ticks();
            } else if (const Segment* segment = toSegment(findAncestor(ElementType::SEGMENT))) {
                if (segment && segment->isTimeTickType() && segment->measure() != measure) {
                    // Edge case: this is a TimeTick segment at the end of previous measure. Happens only
                    // when dynamic is anchorToEndOfPrevious. In this case look for preceding segment.
                    segment = segment->prev1(SegmentType::Duration);
                    assert(segment);
                    measure = segment->measure();
                }
                startTick = segment->tick();
                length = segment->ticks();
            } else if (measure) {
                startTick = measure->tick();
                length = measure->ticks();
            }
            if (measure && measure->hasVoices(staffIdx(), startTick, length)) {
                newPlacement = PlacementV::ABOVE;
            } else {
                newPlacement = PlacementV::BELOW;
            }
        } else {
            newPlacement = voice() % 2 ? PlacementV::BELOW : PlacementV::ABOVE;
        }
    }

    if (directionIsAuto && centerBetweenStaves) {
        /* If the preferred side has no staff to center against but the other side has one, place
         * the item on that side instead. If neither side has one, leave the placement alone: */
        const bool preferAbove = newPlacement == PlacementV::ABOVE;
        const bool preferredGap = preferAbove ? gapAbove : gapBelow;
        const bool otherGap = preferAbove ? gapBelow : gapAbove;
        if (!preferredGap && otherGap) {
            newPlacement = preferAbove ? PlacementV::BELOW : PlacementV::ABOVE;
        }
    }

    if (newPlacement != oldPlacement) {
        setPlacement(newPlacement);
    }
}

void EngravingItem::relinkPropertiesToMaster(PropertyGroup propGroup)
{
    assert(!score()->isMaster());

    const std::list<EngravingObject*> linkedElements = linkListForPropertyPropagation();
    EngravingObject* masterElement = nullptr;
    for (EngravingObject* element : linkedElements) {
        if (element->score()->isMaster()) {
            masterElement = element;
            break;
        }
    }

    if (!masterElement) {
        return;
    }

    for (int i = 0; i < static_cast<int>(Pid::END); ++i) {
        const Pid propertyId = static_cast<Pid>(i);
        if (propertyGroup(propertyId) != propGroup) {
            continue;
        }
        const PropertyValue masterValue = masterElement->getProperty(propertyId);
        const PropertyFlags masterFlags = masterElement->propertyFlags(propertyId);
        if (getProperty(propertyId) != masterValue) {
            setProperty(propertyId, masterValue);
        }
        if (propertyFlags(propertyId) != masterFlags) {
            setPropertyFlags(propertyId, masterFlags);
        }
    }
}

void EngravingItem::relinkPropertyToMaster(Pid propertyId)
{
    assert(!score()->isMaster());

    const std::list<EngravingObject*> linkedElements = linkListForPropertyPropagation();
    EngravingObject* masterElement = nullptr;
    for (EngravingObject* element : linkedElements) {
        if (element->score()->isMaster()) {
            masterElement = element;
            break;
        }
    }

    if (!masterElement) {
        return;
    }

    setProperty(propertyId, masterElement->getProperty(propertyId));
    setPropertyFlags(propertyId, masterElement->propertyFlags(propertyId));
}

PropertyPropagation EngravingItem::propertyPropagation(const EngravingItem* destinationItem, Pid propertyId) const
{
    assert(destinationItem != this);

    if (propertyLink(propertyId)) {
        return PropertyPropagation::PROPAGATE; // These properties are always linked, no matter what
    }

    if (propertyGroup(propertyId) == PropertyGroup::NONE) {
        return PropertyPropagation::NONE;
    }

    const Score* sourceScore = score();
    const Score* destinationScore = destinationItem->score();
    const Staff* sourceStaff = staff();
    const Staff* destinationStaff = destinationItem->staff();

    if (sourceScore == destinationScore) {
        const bool diffStaff = sourceStaff != destinationStaff;
        const bool visiblePositionOrColor = propertyId == Pid::VISIBLE || propertyId == Pid::COLOR
                                            || propertyGroup(propertyId) == PropertyGroup::POSITION;
        const bool hasParens = propertyId == Pid::HAS_PARENTHESES && isNote() && toNote(this)->ghost()
                               && !toNote(this)->hideGeneratedParens();
        const bool linkSameScore = propertyLinkSameScore(propertyId);
        if ((diffStaff && (visiblePositionOrColor || hasParens)) || !linkSameScore) {
            // Allow visibility and position to stay independent
            return PropertyPropagation::NONE;
        }
        // Maintain every other property synced
        return PropertyPropagation::PROPAGATE;
    }

    const bool isTextProperty = propertyGroup(propertyId) == PropertyGroup::TEXT;
    if (isTextProperty) {
        if (sourceScore->isMaster() && destinationItem->isPropertyLinkedToMaster(propertyId)) {
            // From master score - check if destination part follows master
            return PropertyPropagation::PROPAGATE;
        }

        if (!sourceScore->isMaster() && isPropertyLinkedToMaster(propertyId)) {
            // From part - check if source part follows master
            return PropertyPropagation::PROPAGATE;
        }
    }

    if (!sourceScore->isMaster()) {
        // Properties are only propagated when being edited from master. If this is being edited
        // from a part score, we mark it as unlinked so it becomes independent in the part.
        return PropertyPropagation::UNLINK;
    }

    if (systemFlag() && !isTopSystemObject()) {
        // Let only the top system object propagate
        return PropertyPropagation::NONE;
    }

    if (destinationItem->isPropertyLinkedToMaster(propertyId)) {
        return PropertyPropagation::PROPAGATE;
    }

    return PropertyPropagation::NONE;
}

//---------------------------------------------------------
//   undoChangeProperty
//---------------------------------------------------------

void EngravingItem::undoChangeProperty(Pid pid, const PropertyValue& val, PropertyFlags ps)
{
    if (pid == Pid::AUTOPLACE && (val.toBool() == true && !autoplace())) {
        // Switching autoplacement on. Save user-defined
        // placement properties to undo stack.
        undoPushProperty(Pid::PLACEMENT);
        undoPushProperty(Pid::OFFSET);
    }
    EngravingObject::undoChangeProperty(pid, val, ps);
}

//---------------------------------------------------------
//   propertyDefault
//---------------------------------------------------------

PropertyValue EngravingItem::propertyDefault(Pid pid) const
{
    switch (pid) {
    case Pid::GENERATED:
        return false;
    case Pid::VISIBLE:
        return true;
    case Pid::COLOR:
        return PropertyValue::fromValue(configuration()->defaultColor());
    case Pid::PLACEMENT: {
        PropertyValue v = EngravingObject::propertyDefault(pid);
        if (v.isValid()) {        // if it's a styled property
            return v;
        }
        return PlacementV::BELOW;
    }
    case Pid::SELECTED:
        return false;
    case Pid::OFFSET:
        return PropertyValue::fromValue(PointF());
    case Pid::MIN_DISTANCE: {
        PropertyValue v = EngravingObject::propertyDefault(pid);
        if (v.isValid()) {
            return v;
        }
        return 0.0_sp;
    }
    case Pid::AUTOPLACE:
        return true;
    case Pid::Z:
        return int(type()) * 100;
    case Pid::POSITION_LINKED_TO_MASTER:
        return true;
    case Pid::APPEARANCE_LINKED_TO_MASTER:
        return true;
    case Pid::EXCLUDE_FROM_OTHER_PARTS:
        return false;
    case Pid::EXCLUDE_VERTICAL_ALIGN:
        return false;
    case Pid::HAS_PARENTHESES:
        return ParenthesesMode::NONE;
    default: {
        PropertyValue v = EngravingObject::propertyDefault(pid);

        if (v.isValid()) {
            return v;
        }

        if (ownershipParent()) {
            return ownershipParent()->propertyDefault(pid);
        }

        return PropertyValue();
    }
    }
}

//---------------------------------------------------------
//   custom
//    check if property is != default
//---------------------------------------------------------

bool EngravingItem::custom(Pid id) const
{
    return propertyDefault(id) != getProperty(id);
}

//---------------------------------------------------------
//   isPrintable
//---------------------------------------------------------

bool EngravingItem::isPrintable() const
{
    switch (type()) {
    case ElementType::PAGE:
    case ElementType::SYSTEM:
    case ElementType::MEASURE:
    case ElementType::SEGMENT:
    case ElementType::VBOX:
    case ElementType::HBOX:
    case ElementType::TBOX:
    case ElementType::FBOX:
    case ElementType::SPACER:
    case ElementType::SHADOW_NOTE:
    case ElementType::LASSO:
        return false;
    default:
        return true;
    }
}

bool EngravingItem::isPlayable() const
{
    switch (type()) {
    case ElementType::NOTE:
    case ElementType::CHORD:
        return true;
    case ElementType::HARMONY:
        return ownershipParent() && ownershipParent()->isSegment();
    default:
        return false;
    }
}

bool EngravingItem::isSystemObjectBelowBottomStaff() const
{
    return systemFlag() && staff() && staff()->hasSystemObjectsBelowBottomStaff();
}

//---------------------------------------------------------
//   findAncestor
//---------------------------------------------------------

EngravingItem* EngravingItem::findAncestor(ElementType t)
{
    EngravingItem* e = this;
    while (e && e->type() != t) {
        e = e->layoutParent();
    }
    return e;
}

const EngravingItem* EngravingItem::findAncestor(ElementType t) const
{
    const EngravingItem* e = this;
    while (e && e->type() != t) {
        e = e->layoutParent();
    }
    return e;
}

//---------------------------------------------------------
//   findMeasure
//---------------------------------------------------------

Measure* EngravingItem::findMeasure()
{
    if (isMeasure()) {
        return toMeasure(this);
    } else if (EngravingItem* p = layoutParent()) {
        return p->findMeasure();
    } else {
        return 0;
    }
}

//---------------------------------------------------------
//   findMeasure
//---------------------------------------------------------

const Measure* EngravingItem::findMeasure() const
{
    EngravingItem* e = const_cast<EngravingItem*>(this);
    return e->findMeasure();
}

//---------------------------------------------------------
//   findMeasureBase
//---------------------------------------------------------

MeasureBase* EngravingItem::findMeasureBase()
{
    if (isMeasureBase()) {
        return toMeasureBase(this);
    } else if (EngravingItem* p = layoutParent()) {
        return p->findMeasureBase();
    } else {
        return 0;
    }
}

//---------------------------------------------------------
//   findMeasureBase
//---------------------------------------------------------

const MeasureBase* EngravingItem::findMeasureBase() const
{
    EngravingItem* e = const_cast<EngravingItem*>(this);
    return e->findMeasureBase();
}

//---------------------------------------------------------
//   undoSetVisible
//---------------------------------------------------------

void EngravingItem::undoSetVisible(bool v)
{
    undoChangeProperty(Pid::VISIBLE, v);
}

void EngravingItem::undoAddElement(EngravingItem* element, bool addToLinkedStaves)
{
    score()->undoAddElement(element, addToLinkedStaves);
}

//---------------------------------------------------------
//   drawSymbol
//---------------------------------------------------------

void EngravingItem::drawSymbol(SymId id, Painter* p, const PointF& o, double scale) const
{
    score()->engravingFont()->draw(score()->resolveSym(id), p, magS() * scale, o);
}

void EngravingItem::drawSymbols(const SymIdList& symbols, Painter* p, const PointF& o, double scale) const
{
    score()->engravingFont()->draw(score()->resolveSyms(symbols), p, magS() * scale, o);
}

void EngravingItem::drawSymbols(const SymIdList& symbols, Painter* p, const PointF& o, const SizeF& scale) const
{
    score()->engravingFont()->draw(score()->resolveSyms(symbols), p, SizeF(magS() * scale), o);
}

//---------------------------------------------------------
//   symHeight
//---------------------------------------------------------

double EngravingItem::symHeight(SymId id) const
{
    return score()->engravingFont()->height(score()->resolveSym(id), magS());
}

//---------------------------------------------------------
//   symWidth
//---------------------------------------------------------

double EngravingItem::symWidth(SymId id) const
{
    return score()->engravingFont()->width(score()->resolveSym(id), magS());
}

double EngravingItem::symWidth(const SymIdList& symbols) const
{
    return score()->engravingFont()->width(score()->resolveSyms(symbols), magS());
}

//---------------------------------------------------------
//   symAdvance
//---------------------------------------------------------

double EngravingItem::symAdvance(SymId id) const
{
    return score()->engravingFont()->advance(score()->resolveSym(id), magS());
}

//---------------------------------------------------------
//   symBbox
//---------------------------------------------------------

RectF EngravingItem::symBbox(SymId id) const
{
    return score()->engravingFont()->bbox(score()->resolveSym(id), magS());
}

RectF EngravingItem::symBbox(const SymIdList& symbols) const
{
    return score()->engravingFont()->bbox(score()->resolveSyms(symbols), magS());
}

Shape EngravingItem::symShapeWithCutouts(SymId id) const
{
    Shape shape = score()->engravingFont()->shapeWithCutouts(score()->resolveSym(id), magS());
    for (ShapeElement& element : shape.elements()) {
        element.setItem(this);
    }

    return shape;
}

//---------------------------------------------------------
//   symSmuflAnchor
//---------------------------------------------------------

PointF EngravingItem::symSmuflAnchor(SymId symId, SmuflAnchorId anchorId) const
{
    return score()->engravingFont()->smuflAnchor(score()->resolveSym(symId), anchorId, magS());
}

//---------------------------------------------------------
//   symIsValid
//---------------------------------------------------------

bool EngravingItem::symIsValid(SymId id) const
{
    return score()->engravingFont()->isValid(score()->resolveSym(id));
}

//---------------------------------------------------------
//   concertPitch
//---------------------------------------------------------

bool EngravingItem::concertPitch() const
{
    return style().styleB(Sid::concertPitch);
}

//---------------------------------------------------------
//   nextElement
//   selects the next score element
//---------------------------------------------------------

EngravingItem* EngravingItem::nextElement()
{
    EngravingItem* e = score()->selection().element();
    if (!e && !score()->selection().elements().empty()) {
        e = score()->selection().elements().front();
    }
    if (e) {
        switch (e->type()) {
        case ElementType::SEGMENT: {
            Segment* s = toSegment(e);
            return s->nextElement(staffIdx());
        }
        case ElementType::MEASURE: {
            Measure* m = toMeasure(e);
            return m->nextElementStaff(staffIdx());
        }
        case ElementType::CLEF:
        case ElementType::KEYSIG:
        case ElementType::TIMESIG:
        case ElementType::BAR_LINE:
            return nextSegmentElement();
        default: {
            return e->layoutParent()->nextElement();
        }
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   prevElement
//   selects the previous score element
//---------------------------------------------------------

EngravingItem* EngravingItem::prevElement()
{
    EngravingItem* e = score()->selection().element();
    if (!e && !score()->selection().elements().empty()) {
        e = score()->selection().elements().back();
    }
    if (e) {
        switch (e->type()) {
        case ElementType::SEGMENT: {
            Segment* s = toSegment(e);
            return s->prevElement(staffIdx());
        }
        case ElementType::MEASURE: {
            Measure* m = toMeasure(e);
            return m->prevElementStaff(staffIdx());
        }
        case ElementType::CLEF:
        case ElementType::KEYSIG:
        case ElementType::TIMESIG:
        case ElementType::BAR_LINE:
            return prevSegmentElement();
        default: {
            return e->layoutParent()->prevElement();
        }
        }
    }
    return nullptr;
}

//------------------------------------------------------------------------------------------
//   nextSegmentElement
//   This function is used in for the next-element command to navigate between main elements
//   of segments. (Note, Rest, Clef, Time Signature, Key Signature, Barline, Ambitus, Breath, etc.)
//   The default implementation is to look for the first such element. After it is found each
//   element knows how to find the next one and overrides this method
//------------------------------------------------------------------------------------------

EngravingItem* EngravingItem::nextSegmentElement()
{
    EngravingItem* p = this;
    while (p) {
        switch (p->type()) {
        case ElementType::NOTE:
            if (toNote(p)->chord()->isGrace()) {
                break;
            }
            return p;
        case ElementType::REST:
        case ElementType::MMREST:
            return p;
        case ElementType::CHORD: {
            Chord* c = toChord(p);
            if (!c->isGrace()) {
                return c->notes().back();
            }
        }
        break;
        case ElementType::SEGMENT: {
            Segment* s = toSegment(p);
            return s->firstElementForNavigation(staffIdx());
        }
        case ElementType::MEASURE: {
            Measure* m = toMeasure(p);
            return m->nextElementStaff(staffIdx());
        }
        case ElementType::SYSTEM: {
            System* sys = toSystem(p);
            return sys->nextSegmentElement();
        }
        default:
            break;
        }
        p = p->layoutParent();
    }
    return Navigation::firstElement(score());
}

//------------------------------------------------------------------------------------------
//   prevSegmentElement
//   This function is used in for the prev-element command to navigate between main elements
//   of segments. (Note, Rest, Clef, Time Signature, Key Signature, Barline, Ambitus, Breath, etc.)
//   The default implementation is to look for the first such element. After it is found each
//   element knows how to find the previous one and overrides this method
//------------------------------------------------------------------------------------------

EngravingItem* EngravingItem::prevSegmentElement()
{
    EngravingItem* p = this;
    while (p) {
        switch (p->type()) {
        case ElementType::NOTE:
            if (toNote(p)->chord()->isGrace()) {
                break;
            }
            return p;
        case ElementType::REST:
        case ElementType::MMREST:
            return p;
        case ElementType::CHORD: {
            Chord* c = toChord(p);
            if (!c->isGrace()) {
                return c->notes().front();
            }
        }
        break;
        case ElementType::SEGMENT: {
            Segment* s = toSegment(p);
            return s->lastElementForNavigation(staffIdx());
        }
        case ElementType::MEASURE: {
            Measure* m = toMeasure(p);
            return m->prevElementStaff(staffIdx());
        }
        case ElementType::SYSTEM: {
            System* sys = toSystem(p);
            return sys->prevSegmentElement();
        }
        default:
            break;
        }
        p = p->layoutParent();
    }
    return Navigation::firstElement(score());
}

#ifndef ENGRAVING_NO_ACCESSIBILITY
AccessibleItemPtr EngravingItem::accessible() const
{
    return m_accessible;
}

#endif

String EngravingItem::accessibleInfo() const
{
    return EngravingItem::translatedTypeUserName();
}

//---------------------------------------------------------
//   nextGrip
//---------------------------------------------------------

bool EngravingItem::nextGrip(EditData& ed) const
{
    int i = int(ed.curGrip) + 1;
    if (i >= ed.grips) {
        ed.curGrip = Grip(0);
        return false;
    }
    ed.curGrip = Grip(i);
    return true;
}

//---------------------------------------------------------
//   prevGrip
//---------------------------------------------------------

bool EngravingItem::prevGrip(EditData& ed) const
{
    int i = int(ed.curGrip) - 1;
    if (i < 0) {
        ed.curGrip = Grip(ed.grips - 1);
        return false;
    }
    ed.curGrip = Grip(i);
    return true;
}

//---------------------------------------------------------
//   isUserModified
//    Check if this element was modified by user and
//    therefore must be saved.
//---------------------------------------------------------

bool EngravingItem::isUserModified() const
{
    for (const StyledProperty& spp : *styledProperties()) {
        Pid pid = spp.pid;
        PropertyValue val = getProperty(pid);
        PropertyValue defaultValue = propertyDefault(pid);

        if (propertyType(pid) == P_TYPE::ABSOLUTE) {
            if (std::abs(val.value<double>() - defaultValue.value<double>()) > 0.0001) {         // we don’t care spatium diffs that small
                return true;
            }
        } else {
            if (getProperty(pid) != propertyDefault(pid)) {
                return true;
            }
        }
    }
    for (Pid p : { Pid::VISIBLE, Pid::OFFSET, Pid::COLOR, Pid::Z, Pid::AUTOPLACE }) {
        if (getProperty(p) != propertyDefault(p)) {
            return true;
        }
    }
    if ((m_leftParenthesis && !m_leftParenthesis->generated())
        || (m_rightParenthesis && !m_rightParenthesis->generated())) {
        return true;
    }
    return false;
}

//---------------------------------------------------------
//   triggerLayout
//---------------------------------------------------------

void EngravingItem::triggerLayout() const
{
    if (isInScoreTree()) {
        score()->setLayout(tick(), staffIdx(), this);
    }
}

//----------------------------------------------------------------------
//   triggerLayoutAll
//
//   *************************** CAUTION *******************************
//   This causes a layout of the entire score: extremely expensive and
//   likely unnecessary! Consider overriding triggerLayout() instead.
//----------------------------------------------------------------------

void EngravingItem::triggerLayoutAll() const
{
    if (isInScoreTree()) {
        score()->setLayoutAll(staffIdx(), this);
    }
}

void EngravingItem::triggerLayoutToEnd() const
{
    if (isInScoreTree()) {
        score()->setLayout(tick(), score()->endTick(), staffIdx(), staffIdx(), this);
    }
}

//---------------------------------------------------------
//   addData
//---------------------------------------------------------

void EditData::addData(std::shared_ptr<ElementEditData> ed)
{
    m_data.push_back(ed);
}

//---------------------------------------------------------
//   startDrag
//---------------------------------------------------------

void EngravingItem::startDrag(EditData& ed)
{
    if (!isMovable()) {
        return;
    }
    std::shared_ptr<ElementEditData> eed = std::make_shared<ElementEditData>();
    eed->e = this;
    eed->pushProperty(Pid::OFFSET);
    eed->pushProperty(Pid::AUTOPLACE);
    ed.addData(eed);
    if (ed.modifiers & AltModifier) {
        setAutoplace(false);
    }
}

//---------------------------------------------------------
//   drag
///   Return update Rect relative to canvas.
//---------------------------------------------------------

RectF EngravingItem::drag(EditData& ed)
{
    if (!isMovable()) {
        return RectF();
    }

    const RectF r0(canvasBoundingRect());

    const PointF offset0 = ed.evtDelta + offset();
    double x = offset0.x();
    double y = offset0.y();

    double _spatium = spatium();
    if (ed.hRaster) {
        double hRaster = _spatium / MScore::hRaster();
        int n = lrint(x / hRaster);
        x = hRaster * n;
    }
    if (ed.vRaster) {
        double vRaster = _spatium / MScore::vRaster();
        int n = lrint(y / vRaster);
        y = vRaster * n;
    }

    setOffset(PointF(x, y));
//      setGenerated(false);

    if (isTextBase()) {           // TODO: check for other types
        //
        // restrict move to page boundaries
        //
        const RectF r(canvasBoundingRect());
        Page* p = 0;
        EngravingItem* e = this;
        while (e) {
            if (e->isPage()) {
                p = toPage(e);
                break;
            }
            e = e->layoutParent();
        }
        if (p) {
            bool move = false;
            RectF pr(p->canvasBoundingRect());
            if (r.right() > pr.right()) {
                x -= r.right() - pr.right();
                move = true;
            } else if (r.left() < pr.left()) {
                x += pr.left() - r.left();
                move = true;
            }
            if (r.bottom() > pr.bottom()) {
                y -= r.bottom() - pr.bottom();
                move = true;
            } else if (r.top() < pr.top()) {
                y += pr.top() - r.top();
                move = true;
            }
            if (move) {
                setOffset(PointF(x, y));
            }
        }
    }
    return canvasBoundingRect().united(r0);
}

//---------------------------------------------------------
//   endDrag
//---------------------------------------------------------

void EngravingItem::endDrag(EditData& ed)
{
    if (!isMovable()) {
        return;
    }
    ElementEditDataPtr eed = ed.getData(this);
    if (!eed) {
        return;
    }
    for (const auto& [id, v, f] : eed->propertyData) {
        setPropertyFlags(id, f);     // reset initial property flags state

        // Commit on the property's owner, so propagation uses its link list
        EngravingObject* owner = propertyDelegate(id);
        EngravingItem* target = owner && owner->isEngravingItem() ? toEngravingItem(owner) : this;
        score()->undoPropertyChanged(target, id, v,
                                     f == PropertyFlags::STYLED ? PropertyFlags::UNSTYLED : f);
        setGenerated(false);
    }
    score()->hideAnchors();
}

//---------------------------------------------------------
//   genericDragAnchorLines
//---------------------------------------------------------

std::vector<LineF> EngravingItem::genericDragAnchorLines() const
{
    double xp = 0.0;
    for (EngravingItem* e = layoutParent(); e; e = e->layoutParent()) {
        xp += e->x();
    }
    double yp;
    if (ownershipParent()->isSegment() || ownershipParent()->isMeasure()) {
        Measure* meas = ownershipParent()->isSegment() ? toSegment(ownershipParent())->measure() : toMeasure(ownershipParent());
        System* system = meas->system();
        const staff_idx_t stIdx = effectiveStaffIdx();
        if (stIdx == muse::nidx) {
            return { LineF() };
        }
        yp = system ? system->staffCanvasYpage(stIdx) : 0.0;
        if (placement() == PlacementV::BELOW) {
            yp += system ? system->staff(stIdx)->bbox().height() : 0.0;
        }
        //adjust anchor Y positions to staffType offset
        if (staff()) {
            yp += staff()->staffTypeForElement(this)->yoffset().val() * spatium();
        }
    } else {
        yp = layoutParent()->canvasPos().y();
    }
    PointF p1(xp, yp);
    LineF anchorLine(p1, canvasPos());
    return { anchorLine };
}

//---------------------------------------------------------
//   updateGrips
//---------------------------------------------------------

void EngravingItem::updateGrips(EditData& ed) const
{
    const auto positions(gripsPositions(ed));
    const size_t ngrips = positions.size();
    for (int i = 0; i < int(ngrips); ++i) {
        ed.grip[i].translate(positions[i]);
    }
}

//---------------------------------------------------------
//   startEdit
//---------------------------------------------------------

void EngravingItem::startEdit(EditData& ed)
{
    std::shared_ptr<ElementEditData> elementData = std::make_shared<ElementEditData>();
    elementData->e = this;
    ed.addData(elementData);
}

//---------------------------------------------------------
//   isEditAllowed
//---------------------------------------------------------

bool EngravingItem::isEditAllowed(EditData& ed) const
{
    return ed.key == Key_Home;
}

//---------------------------------------------------------
//   edit
//    return true if event is accepted
//---------------------------------------------------------

bool EngravingItem::edit(EditData& ed)
{
    if (ed.key == Key_Home) {
        setOffset(PointF());
        return true;
    }
    return false;
}

//---------------------------------------------------------
//   startDragGrip
//---------------------------------------------------------

void EngravingItem::startDragGrip(EditData& ed)
{
    ElementEditDataPtr eed = ed.getData(this);
    if (!eed) {
        eed = std::make_shared<ElementEditData>();
        eed->e = this;
        ed.addData(eed);
    }
    eed->pushProperty(Pid::OFFSET);
    eed->pushProperty(Pid::AUTOPLACE);
    if (ed.modifiers & AltModifier) {
        setAutoplace(false);
    }
}

//---------------------------------------------------------
//   dragGrip
//---------------------------------------------------------

void EngravingItem::dragGrip(EditData& ed)
{
    IF_ASSERT_FAILED(ed.curGrip != Grip::NO_GRIP) {
        return;
    }

    score()->addRefresh(canvasBoundingRect());
    setOffset(offset() + ed.delta);
    score()->addRefresh(canvasBoundingRect());
}

//---------------------------------------------------------
//   endDragGrip
//---------------------------------------------------------

void EngravingItem::endDragGrip(EditData& ed)
{
    ElementEditDataPtr eed = ed.getData(this);
    bool changed = false;
    if (eed) {
        for (const auto& [id, data, flags] : eed->propertyData) {
            setPropertyFlags(id, flags);       // reset initial property flags state
            PropertyFlags f = flags;
            if (f == PropertyFlags::STYLED) {
                f = PropertyFlags::UNSTYLED;
            }
            // Commit on the property's owner, so propagation uses its link list
            EngravingObject* owner = propertyDelegate(id);
            EngravingItem* target = owner && owner->isEngravingItem() ? toEngravingItem(owner) : this;
            if (score()->undoPropertyChanged(target, id, data, f)) {
                changed = true;
            }
        }
        eed->propertyData.clear();
    }
    if (changed) {
        undoChangeProperty(Pid::GENERATED, false);
    }
    score()->hideAnchors();
}

//---------------------------------------------------------
//   endEdit
//---------------------------------------------------------

void EngravingItem::endEdit(EditData&)
{
    score()->hideAnchors();
}

//---------------------------------------------------------
//   styleP
//---------------------------------------------------------

double EngravingItem::styleP(Sid idx) const
{
    return style().styleAbsolute(idx);
}

void EngravingItem::setParenthesesMode(const ParenthesesMode& v, bool addToLinked, bool generated)
{
    setHasLeftParenthesis(v & ParenthesesMode::LEFT, addToLinked, generated);
    setHasRightParenthesis(v & ParenthesesMode::RIGHT, addToLinked, generated);
}

ParenthesesMode EngravingItem::parenthesesMode() const
{
    if (const ParenthesisGroup* group = elementParenthesisGroup()) {
        return group->parenthesesMode();
    }

    ParenthesesMode p = ParenthesesMode::NONE;
    if (m_leftParenthesis) {
        p |= ParenthesesMode::LEFT;
    }
    if (m_rightParenthesis) {
        p |= ParenthesesMode::RIGHT;
    }

    return p;
}

const ParenthesisGroup* EngravingItem::findParenthesisGroupForItem(const EngravingItem* item) const
{
    const ParenthesisGroupList* groups = parenthesisGroups();
    if (!groups || !item) {
        return nullptr;
    }

    for (const ParenthesisGroup* group : *groups) {
        if (group && group->contains(item)) {
            return group;
        }
    }

    return nullptr;
}

const ParenthesisGroup* EngravingItem::findParenthesisGroup(const Parenthesis* paren) const
{
    const ParenthesisGroupList* groups = parenthesisGroups();
    if (!groups || !paren) {
        return nullptr;
    }

    for (const ParenthesisGroup* group : *groups) {
        if (group && group->hasParen(paren)) {
            return group;
        }
    }

    return nullptr;
}

ParenthesisGroup* EngravingItem::findParenthesisGroup(const Parenthesis* paren)
{
    const ParenthesisGroupList* groups = parenthesisGroups();
    if (!groups || !paren) {
        return nullptr;
    }

    for (ParenthesisGroup* group : *groups) {
        if (group && group->hasParen(paren)) {
            return group;
        }
    }

    return nullptr;
}

void EngravingItem::addParenthesisGroup(ParenthesisGroup* group)
{
    LOGD("EngravingItem::addParenthesisGroup: unsupported on <%s>", typeName());
    delete group;
}

void EngravingItem::removeParenthesisGroup(const ParenthesisGroup*)
{
    LOGD("EngravingItem::removeParenthesisGroup: unsupported on <%s>", typeName());
}

void EngravingItem::addElementToParenthesisGroup(EngravingItem* item, const Parenthesis* paren)
{
    if (ParenthesisGroup* group = findParenthesisGroup(paren)) {
        group->insertElement(item);
    }
}

void EngravingItem::removeElementFromParenthesisGroup(EngravingItem* item, const Parenthesis* paren)
{
    if (ParenthesisGroup* group = findParenthesisGroup(paren)) {
        group->removeElement(item);
    }
}

const ParenthesisGroup* EngravingItem::elementParenthesisGroup() const
{
    for (const EngravingItem* owner = ownershipParentItem(); owner; owner = owner->ownershipParentItem()) {
        if (const ParenthesisGroup* group = owner->findParenthesisGroupForItem(this)) {
            return group;
        }
        if (owner->isMeasure()) {
            break;
        }
    }
    return nullptr;
}

Parenthesis* EngravingItem::matchingInternalParenthesis(const Parenthesis* paren) const
{
    const InternalParenthesisList* list = internalParentheses();
    return list ? list->matchingParenthesis(paren) : nullptr;
}

void EngravingItem::setHasLeftParenthesis(bool v, bool addToLinked, bool generated)
{
    const bool hasGeneratedParen = m_leftParenthesis && m_leftParenthesis->generated();
    const bool hasUserParen = m_leftParenthesis && !m_leftParenthesis->generated();

    if (generated && v == hasGeneratedParen) {
        return;
    }

    if (!generated && v == hasUserParen) {
        return;
    }

    if (v) {
        if (!m_leftParenthesis) {
            Parenthesis* paren = Factory::createParenthesis(this);
            paren->setTrack(track());
            paren->setDirection(DirectionH::LEFT);
            paren->setGenerated(generated);
            paren->setVisible(visible());

            score()->undoAddElement(paren, addToLinked);
        }
    } else {
        Parenthesis* paren = m_leftParenthesis;
        for (EngravingObject* ee : paren->linkList()) {
            EngravingItem* e = static_cast<EngravingItem*>(ee);
            if (e == paren || addToLinked) {
                score()->doUndoRemoveElement(e);
            }
        }
        assert(m_leftParenthesis == nullptr);
    }
}

void EngravingItem::setHasRightParenthesis(bool v, bool addToLinked, bool generated)
{
    const bool hasGeneratedParen = m_rightParenthesis && m_rightParenthesis->generated();
    const bool hasUserParen = m_rightParenthesis && !m_rightParenthesis->generated();

    if (generated && v == hasGeneratedParen) {
        return;
    }

    if (!generated && v == hasUserParen) {
        return;
    }

    if (v) {
        if (!m_rightParenthesis) {
            Parenthesis* paren = Factory::createParenthesis(this);
            paren->setTrack(track());
            paren->setDirection(DirectionH::RIGHT);
            paren->setGenerated(generated);
            paren->setVisible(visible());

            score()->undoAddElement(paren, addToLinked);
        }
    } else {
        Parenthesis* paren = m_rightParenthesis;
        for (EngravingObject* ee : paren->linkList()) {
            EngravingItem* e = static_cast<EngravingItem*>(ee);
            if (e == paren || addToLinked) {
                score()->doUndoRemoveElement(e);
            }
        }
        assert(m_rightParenthesis == nullptr);
    }
}

EngravingItem::BarBeat EngravingItem::barbeat() const
{
    EngravingItem::BarBeat barBeat = { 0, 0, 0.0F };
    const EngravingItem* parent = this;
    while (parent && !parent->isSegment() && !parent->isMeasure()) {
        parent = parent->layoutParent();
    }

    if (!parent) {
        return barBeat;
    }

    int bar = 0;
    int displayedBar = 0;
    int beat = 0;
    int ticks = 0;
    const Measure* measure = nullptr;

    const TimeSigMap* timeSigMap = score()->sigmap();
    int ticksB = ticks_beat(timeSigMap->timesig(0).timesig().denominator());

    if (parent->isSegment()) {
        const Segment* segment = toSegment(parent);
        timeSigMap->tickValues(segment->tick().ticks(), &bar, &beat, &ticks);
        ticksB = ticks_beat(timeSigMap->timesig(segment->tick().ticks()).timesig().denominator());
        measure = segment->findMeasure();
        if (measure) {
            displayedBar = measure->measureNumber();
        }
    } else if (parent->isMeasure()) {
        measure = toMeasure(parent);
        bar = measure->measureNumber();
        displayedBar = bar;
        beat = -1;
        ticks = 0;
    }

    barBeat = { bar + 1, displayedBar + 1, beat + 1 + ticks / static_cast<float>(ticksB) };
    return barBeat;
}

EngravingItem* EngravingItem::findLinkedInScore(const Score* score) const
{
    if (!score || !staff() || !links() || links()->empty()) {
        return nullptr;
    }

    // If this is a system element it may not be on the same stave, so just check if linked elements are in the score
    if (systemFlag() && track() == 0) {
        for (EngravingObject* linked : *links()) {
            if (linked != this && linked->score() == score) {
                return toEngravingItem(linked);
            }
        }
        return nullptr;
    }

    Staff* linkedStaffInScore = staff()->findLinkedInScore(score);

    if (!linkedStaffInScore) {
        return nullptr;
    }

    return findLinkedInStaff(linkedStaffInScore);
}

EngravingItem* EngravingItem::findLinkedInStaff(const Staff* staff) const
{
    if (!links() || links()->empty()) {
        return nullptr;
    }

    for (EngravingObject* linked : *links()) {
        if (toEngravingItem(linked)->staff() == staff) {
            return toEngravingItem(linked);
        }
    }
    return nullptr;
}

bool EngravingItem::selected() const
{
    return flag(ElementFlag::SELECTED);
}

void EngravingItem::setSelected(bool f)
{
    setFlag(ElementFlag::SELECTED, f);
}

void EngravingItem::setVisible(bool f)
{
    const bool visibilityChanged = visible() != f;
    const ParenthesisGroup* group = visibilityChanged ? elementParenthesisGroup() : nullptr;
    const bool hadOtherVisibleElements = group ? group->hasVisibleElements(this) : false;

    setFlag(ElementFlag::INVISIBLE, !f);
    if (m_leftParenthesis) {
        m_leftParenthesis->setVisible(f);
    }
    if (m_rightParenthesis) {
        m_rightParenthesis->setVisible(f);
    }

    // Hide group parentheses once all grouped elements are hidden/show them when one becomes visible again
    if (group && !hadOtherVisibleElements) {
        if (group->leftParen()) {
            group->leftParen()->setVisible(f);
        }
        if (group->rightParen()) {
            group->rightParen()->setVisible(f);
        }
    }
}

#ifndef ENGRAVING_NO_ACCESSIBILITY
void EngravingItem::initAccessibleIfNeed()
{
    if (!contextConfiguration() || !contextConfiguration()->isAccessibleEnabled()) {
        return;
    }

    if (!m_accessibleEnabled) {
        return;
    }

    doInitAccessible();
}

void EngravingItem::doInitAccessible()
{
    EngravingItemList parents;
    EngravingItem* parent = accessibleParentItem();
    while (parent) {
        parents.push_back(parent);
        parent = parent->accessibleParentItem();
    }

    for (auto it = parents.rbegin(); it != parents.rend(); ++it) {
        (*it)->setupAccessible();
    }

    setupAccessible();
}

#endif // ENGRAVING_NO_ACCESSIBILITY

String EngravingItem::formatBarsAndBeats() const
{
    String result;
    EngravingItem::BarBeat barbeat = this->barbeat();

    if (barbeat.bar != 0) {
        result = muse::mtrc("engraving", "Measure: %1").arg(barbeat.bar);

        if (barbeat.displayedBar != barbeat.bar) {
            result += u"; " + muse::mtrc("engraving", "Displayed measure: %1").arg(barbeat.displayedBar);
        }

        if (!muse::RealIsNull(barbeat.beat)) {
            result += u"; " + muse::mtrc("engraving", "Beat: %1").arg(barbeat.beat);
        }
    }

    return result;
}

bool EngravingItem::isPropertyLinkedToMaster(Pid id) const
{
    if (propertyGroup(id) == PropertyGroup::POSITION) {
        return isPositionLinkedToMaster();
    }

    if (propertyGroup(id) == PropertyGroup::APPEARANCE) {
        return isAppearanceLinkedToMaster();
    }

    return true;
}

bool EngravingItem::isUnlinkedFromMaster() const
{
    return !(getProperty(Pid::POSITION_LINKED_TO_MASTER).toBool()
             && getProperty(Pid::APPEARANCE_LINKED_TO_MASTER).toBool());
}

void EngravingItem::unlinkPropertyFromMaster(Pid id)
{
    if (propertyGroup(id) == PropertyGroup::POSITION) {
        score()->undo(new ChangeProperty(this, Pid::POSITION_LINKED_TO_MASTER, false));
    } else if (propertyGroup(id) == PropertyGroup::APPEARANCE) {
        score()->undo(new ChangeProperty(this, Pid::APPEARANCE_LINKED_TO_MASTER, false));
    }
}

EngravingItem::LayoutData* EngravingItem::createLayoutData() const
{
    return new EngravingItem::LayoutData();
}

const EngravingItem::LayoutData* EngravingItem::ldata() const
{
    return ldataInternal();
}

EngravingItem::LayoutData* EngravingItem::mutldata()
{
    return mutldataInternal();
}

const EngravingItem::LayoutData* EngravingItem::ldataInternal() const
{
    if (!m_layoutData) {
        m_layoutData = createLayoutData();
        m_layoutData->m_item = this;
    }
    return m_layoutData;
}

EngravingItem::LayoutData* EngravingItem::mutldataInternal()
{
    if (!m_layoutData) {
        m_layoutData = createLayoutData();
        m_layoutData->m_item = this;
    }
    return m_layoutData;
}

bool EngravingItem::elementAppliesToTrack(const track_idx_t elementTrack, const track_idx_t refTrack,
                                          const VoiceAssignment voiceAssignment, const Part* part)
{
    if (voiceAssignment == VoiceAssignment::CURRENT_VOICE_ONLY && elementTrack == refTrack) {
        return true;
    }

    if (voiceAssignment == VoiceAssignment::ALL_VOICE_IN_STAFF && track2staff(elementTrack) == track2staff(refTrack)) {
        return true;
    }

    if (!part) {
        return false;
    }

    if (voiceAssignment == VoiceAssignment::ALL_VOICE_IN_INSTRUMENT) {
        const TrackRange range = part->trackRange();
        if (range.startTrack <= refTrack && range.endTrack - 1 >= refTrack) {
            return true;
        }
    }
    return false;
}

void EngravingItem::LayoutData::setBbox(const RectF& r)
{
    DO_ASSERT(!std::isnan(r.x()) && !std::isinf(r.x()));
    DO_ASSERT(!std::isnan(r.y()) && !std::isinf(r.y()));
    DO_ASSERT(!std::isnan(r.width()) && !std::isinf(r.width()));
    DO_ASSERT(!std::isnan(r.height()) && !std::isinf(r.height()));

    //DO_ASSERT(!isShapeComposite());
    m_shape.set_value(Shape(r, m_item, Shape::Type::Fixed));
}

void EngravingItem::LayoutData::connectItemSnappedBefore(EngravingItem* itemBefore)
{
    IF_ASSERT_FAILED(itemBefore && itemBefore != m_item && itemBefore != m_itemSnappedAfter
                     && itemBefore->ldata()->itemSnappedBefore() != m_item) {
        return;
    }
    m_itemSnappedBefore = itemBefore;
    itemBefore->mutldata()->m_itemSnappedAfter = const_cast<EngravingItem*>(m_item);
}

void EngravingItem::LayoutData::disconnectItemSnappedBefore()
{
    if (!m_itemSnappedBefore) {
        return;
    }
    m_itemSnappedBefore->mutldata()->m_itemSnappedAfter = nullptr;
    m_itemSnappedBefore = nullptr;
}

void EngravingItem::LayoutData::connectItemSnappedAfter(EngravingItem* itemAfter)
{
    IF_ASSERT_FAILED(itemAfter && itemAfter != m_item && itemAfter != m_itemSnappedBefore
                     && itemAfter->ldata()->itemSnappedAfter() != m_item) {
        return;
    }
    m_itemSnappedAfter = itemAfter;
    itemAfter->mutldata()->m_itemSnappedBefore = const_cast<EngravingItem*>(m_item);
}

void EngravingItem::LayoutData::disconnectItemSnappedAfter()
{
    if (!m_itemSnappedAfter) {
        return;
    }
    m_itemSnappedAfter->mutldata()->m_itemSnappedBefore = nullptr;
    m_itemSnappedAfter = nullptr;
}

void EngravingItem::LayoutData::scanConnectedItemsInSnappingChain(const System* system,
                                                                  const std::function<void(EngravingItem*)>& func) const
{
    EngravingItem* item = const_cast<EngravingItem*>(m_item);
    func(item);

    std::vector<EngravingItem*> visited = { item }; // To break out of circular snap chains

    EngravingItem* snappedBefore = m_itemSnappedBefore;
    while (snappedBefore && snappedBefore->findAncestor(ElementType::SYSTEM) == system) {
        IF_ASSERT_FAILED(!muse::contains(visited, snappedBefore)) {
            break;
        }
        visited.push_back(snappedBefore);
        func(snappedBefore);
        snappedBefore = snappedBefore->ldata()->itemSnappedBefore();
    }

    EngravingItem* snappedAfter = m_itemSnappedAfter;
    while (snappedAfter && snappedAfter->findAncestor(ElementType::SYSTEM) == system) {
        IF_ASSERT_FAILED(!muse::contains(visited, snappedAfter)) {
            break;
        }
        visited.push_back(snappedAfter);
        func(snappedAfter);
        snappedAfter = snappedAfter->ldata()->itemSnappedAfter();
    }
}

const RectF& EngravingItem::LayoutData::bbox(LD_ACCESS mode) const
{
    //! NOTE Temporary disabled CHECK - a lot of messages
    UNUSED(mode);
    const Shape& sh = m_shape.value(LD_ACCESS::MAYBE_NOTINITED);

    //! NOTE Temporary
    {
        static const RectF _dummy;

        switch (m_item->type()) {
        case ElementType::NOTE:
        case ElementType::ORNAMENT:
            return !sh.elements().empty() ? sh.elements().at(0) : _dummy;
        default:
            break;
        }
    }

    return sh.bbox();
}

Shape EngravingItem::LayoutData::shape(LD_ACCESS mode) const
{
    // Ensure elements that lazily populate m_shape in the switch below also include attached parentheses
    auto addParensToShape = [this](Shape s) -> Shape {
        if (m_item->isChord()) {
            // Chord parentheses are already added in ChordLayout::fillShape
            return s;
        }
        const Parenthesis* leftParen = m_item->leftParen();
        if (leftParen && leftParen->addToSkyline()) {
            s.add(leftParen->ldata()->shape().translated(leftParen->pos()));
        }
        const Parenthesis* rightParen = m_item->rightParen();
        if (rightParen && rightParen->addToSkyline()) {
            s.add(rightParen->ldata()->shape().translated(rightParen->pos()));
        }
        return s;
    };

    //! NOTE Temporary disabled CHECK - a lot of messages
    Shape sh = addParensToShape(m_shape.value(LD_ACCESS::MAYBE_NOTINITED));

    //! NOTE Temporary
    //! Reimplementation: done
    {
        switch (m_item->type()) {
        case ElementType::BEAM:
        case ElementType::GRACE_NOTES_GROUP:
        case ElementType::ORNAMENT:
        case ElementType::OTTAVA_SEGMENT:
        case ElementType::VOLTA_SEGMENT:
        case ElementType::PEDAL_SEGMENT:
        case ElementType::TEXTLINE_SEGMENT:
        case ElementType::HARMONIC_MARK_SEGMENT:
        case ElementType::PALM_MUTE_SEGMENT:
        case ElementType::LET_RING_SEGMENT:
        case ElementType::GRADUAL_TEMPO_CHANGE_SEGMENT:
        case ElementType::RASGUEADO_SEGMENT:
        case ElementType::WHAMMY_BAR_SEGMENT:
        case ElementType::SLUR_SEGMENT:
        case ElementType::TIE_SEGMENT:
        case ElementType::LAISSEZ_VIB_SEGMENT:
        case ElementType::PARTIAL_TIE_SEGMENT:
        case ElementType::NOTE:
            return sh;
        case ElementType::CHORD:
        case ElementType::REST:
        case ElementType::MEASURE_REPEAT:
        case ElementType::MMREST: {
            if (mode == LD_ACCESS::CHECK) {
                //! NOTE Temporary fix
                //! We can remove it the moment we figure out the layout order of the elements
                LayoutContext ctx(m_item->score());
                ChordRest::LayoutData* ldata = static_cast<ChordRest::LayoutData*>(const_cast<LayoutData*>(this));
                ChordLayout::checkAndFillShape(toChordRest(m_item), ldata, ctx.conf());
            }
            return addParensToShape(m_shape.value(LD_ACCESS::CHECK));
        } break;
        case ElementType::GUITAR_BEND_SEGMENT: {
            //! NOTE Temporary fix
            //! We can remove it the moment we figure out the layout order of the elements
            TLayout::fillGuitarBendSegmentShape(toGuitarBendSegment(m_item),
                                                static_cast<GuitarBendSegment::LayoutData*>(const_cast<LayoutData*>(this)));
            return addParensToShape(m_shape.value(LD_ACCESS::CHECK));
        } break;
        case ElementType::HAIRPIN_SEGMENT: {
            //! To be removed when we're confident enough...
            IF_ASSERT_FAILED(m_shape.has_value()) {
                const_cast<LayoutData*>(this)->setShape(TLayout::recalculateTextLineBaseSegmentShape(toHairpinSegment(m_item)));
            }
            return addParensToShape(m_shape.value(LD_ACCESS::CHECK));
        } break;
        case ElementType::TRILL_SEGMENT: {
            //! NOTE Temporary fix
            //! We can remove it the moment we figure out the layout order of the elements
            LayoutContext ctx(m_item->score());
            TLayout::fillTrillSegmentShape(toTrillSegment(m_item),
                                           static_cast<HairpinSegment::LayoutData*>(const_cast<LayoutData*>(this)),
                                           ctx.conf());
            return addParensToShape(m_shape.value(LD_ACCESS::CHECK));
        } break;
        case ElementType::TUPLET: {
            //! NOTE Temporary fix
            //! We can remove it the moment we figure out the layout order of the elements
            TLayout::fillTupletShape(toTuplet(m_item), static_cast<Tuplet::LayoutData*>(const_cast<LayoutData*>(this)));
            return addParensToShape(m_shape.value(LD_ACCESS::CHECK));
        } break;
        default:
            break;
        }
    }

    return sh;
}

#ifndef NDEBUG
void EngravingItem::LayoutData::doSetPosDebugHook(double x, double y)
{
    UNUSED(x);
    UNUSED(y);
}

void EngravingItem::LayoutData::setWidthDebugHook(double w)
{
    UNUSED(w);
}

#endif

void EngravingItem::LayoutData::dump(std::stringstream& ss) const
{
    ss << "\n";
    ss << m_item->typeName() << " id: " << m_item->eid().toStdString() << "\n";

    ss << "skip: " << (m_isSkipDraw ? "yes" : "no") << "\n";
    ss << "mag: " << m_mag << "\n";

    ss << "pos: ";
    mu::engraving::dump(m_pos, ss);
    ss << "\n";

    ss << "shape: ";
    mu::engraving::dump(m_shape, ss);
    ss << "\n";

    supDump(ss);
}

double EngravingItem::mag() const
{
    if (!ldata()) {
        //LOGD() << "no layout data, will be returned default (1.0)";
        return 1.0;
    }
    return ldata()->mag();
}

PointF EngravingItem::staffOffset() const
{
    const StaffType* st = staffType();
    const double yOffset = st ? st->yoffset().val() * spatium() : 0.0;
    return PointF(0.0, yOffset);
}
}
