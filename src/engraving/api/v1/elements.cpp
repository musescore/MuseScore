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

#include "elements.h"

#include "engraving/dom/chord.h"
#include "engraving/dom/clef.h"
#include "engraving/dom/guitarbend.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/measurenumber.h"
#include "engraving/dom/mmrestrange.h"
#include "engraving/dom/property.h"
#include "engraving/dom/score.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/spacer.h"
#include "engraving/dom/system.h"
#include "engraving/dom/tremolotwochord.h"
#include "engraving/dom/trill.h"

#include "engraving/editing/editnote.h"
#include "engraving/editing/editsystemlocks.h"
#include "engraving/editing/transaction/transaction.h"

#include "engraving/style/style.h"

// api
#include "apistructs.h"
#include "part.h"

#include "log.h"

using namespace mu::engraving::apiv1;

//---------------------------------------------------------
//   EngravingItem::setOffsetX
//---------------------------------------------------------

void EngravingItem::setOffsetX(qreal offX)
{
    const qreal offY = element()->offset().y() / element()->spatium();
    set(mu::engraving::Pid::OFFSET, QPointF(offX, offY));
}

//---------------------------------------------------------
//   EngravingItem::setOffsetY
//---------------------------------------------------------

void EngravingItem::setOffsetY(qreal offY)
{
    const qreal offX = element()->offset().x() / element()->spatium();
    set(mu::engraving::Pid::OFFSET, QPointF(offX, offY));
}

//---------------------------------------------------------
//   Number positions of multimeasure rests
//---------------------------------------------------------

QVariant EngravingItem::mmRestNumberPos() const
{
    if (!element()->isMMRest()) {
        return QVariant();
    }
    return element()->style().styleS(Sid::mmRestNumberPos).val() + get(Pid::MMREST_NUMBER_OFFSET).toDouble();
}

void EngravingItem::setMmRestNumberPos(const QVariant& pos)
{
    if (!element()->isMMRest()) {
        return;
    }
    set(Pid::MMREST_NUMBER_OFFSET, pos.toDouble() - element()->style().styleS(Sid::mmRestNumberPos).val());
}

void EngravingItem::resetMmRestNumberPos()
{
    reset(Pid::MMREST_NUMBER_OFFSET);
}

//---------------------------------------------------------
//   Number positions of measure repeats
//---------------------------------------------------------

QVariant EngravingItem::measureRepeatNumberPos() const
{
    if (!element()->isMeasureRepeat()) {
        return QVariant();
    }
    return element()->style().styleS(Sid::measureRepeatNumberPos).val() + get(Pid::MEASURE_REPEAT_NUMBER_OFFSET).toDouble();
}

void EngravingItem::setMeasureRepeatNumberPos(const QVariant& pos)
{
    if (!element()->isMeasureRepeat()) {
        return;
    }
    set(Pid::MEASURE_REPEAT_NUMBER_OFFSET, pos.toDouble() - element()->style().styleS(Sid::measureRepeatNumberPos).val());
}

void EngravingItem::resetMeasureRepeatNumberPos()
{
    reset(Pid::MEASURE_REPEAT_NUMBER_OFFSET);
}

static QRectF scaleRect(const mu::engraving::RectF& rect, double spatium)
{
    return QRectF(rect.x() / spatium, rect.y() / spatium, rect.width() / spatium, rect.height() / spatium);
}

//---------------------------------------------------------
//   EngravingItem::bbox
//   return the element bbox in spatium units, rather than in raster units as stored internally
//---------------------------------------------------------

QRectF EngravingItem::bbox() const
{
    return scaleRect(element()->ldata()->bbox(), element()->spatium());
}

QRectF EngravingItem::pageBoundingRect() const
{
    return scaleRect(element()->pageBoundingRect(), element()->spatium());
}

bool EngravingItem::isHeader() const
{
    return element()->isClef() && toClef(element())->isHeader();
}

bool EngravingItem::up() const
{
    if (element()->isChordRest()) {
        return toChordRest(element())->ldata()->up;
    } else if (element()->isStem()) {
        return toStem(element())->up();
    } else if (element()->isSlur()) {
        return toSlur(element())->up();
    } else if (element()->isTie()) {
        return toTie(element())->up();
    } else if (element()->isSlurTieSegment()) {
        return toSlurTieSegment(element())->slurTie()->up();
    } else if (element()->isArticulation()) {
        return toArticulation(element())->ldata()->up;
    } else if (element()->isGuitarBend()) {
        return toGuitarBend(element())->ldata()->up();
    } else if (element()->isGuitarBendSegment()) {
        return toGuitarBendSegment(element())->guitarBend()->ldata()->up();
    } else if (element()->isBeam()) {
        return toBeam(element())->up();
    } else if (element()->isTuplet()) {
        return toTuplet(element())->isUp();
    } else if (element()->type() == mu::engraving::ElementType::TREMOLO_TWOCHORD) {
        return item_cast<const TremoloTwoChord*>(element())->up();
    }
    return false;
}

Fraction* EngravingItem::tick() const
{
    return wrap(element()->tick());
}

Fraction* EngravingItem::beat() const
{
    return wrap(element()->beat());
}

//---------------------------------------------------------
//   ChordRest::actualBeamMode
//---------------------------------------------------------

int ChordRest::actualBeamMode(bool beamRests)
{
    if (chordRest()->isRest() && !beamRests && chordRest()->beamMode() == mu::engraving::BeamMode::AUTO) {
        return int(mu::engraving::BeamMode::NONE);
    }
    mu::engraving::ChordRest* prev = nullptr;
    if (!(chordRest()->isChord() && toChord(chordRest())->isGrace())) {
        mu::engraving::Segment* seg = chordRest()->segment();
        mu::engraving::Measure* m = seg->measure();
        while (seg && seg->measure()->system() == m->system()) {
            seg = seg->prev1(mu::engraving::SegmentType::ChordRest);
            if (seg && seg->element(chordRest()->track())) {
                prev = toChordRest(seg->element(chordRest()->track()));
                break;
            }
        }
    }
    return int(mu::engraving::Groups::actualBeamMode(chordRest(), prev));
}

//---------------------------------------------------------
//   Segment::elementAt
//---------------------------------------------------------

EngravingItem* Segment::elementAt(int track)
{
    mu::engraving::EngravingItem* el = segment()->element(track);
    if (!el) {
        return nullptr;
    }
    return wrap(el);
}

Fraction* Segment::fraction() const
{
    return wrap(segment()->tick());
}

//---------------------------------------------------------
//   Note::setTpc
//---------------------------------------------------------

void Note::setTpc(int val)
{
    if (!tpcIsValid(val)) {
        LOGW("PluginAPI::Note::setTpc: invalid tpc: %d", val);
        return;
    }

    if (note()->concertPitch()) {
        set(Pid::TPC1, val);
    } else {
        set(Pid::TPC2, val);
    }
}

//---------------------------------------------------------
//   Note::isChildAllowed
///   Check if element type can be a child of note.
///   \since MuseScore 3.3.3
//---------------------------------------------------------

bool Note::isChildAllowed(mu::engraving::ElementType elementType)
{
    switch (elementType) {
    case ElementType::NOTEHEAD:
    case ElementType::NOTEDOT:
    case ElementType::FINGERING:
    case ElementType::SYMBOL:
    case ElementType::IMAGE:
    case ElementType::TEXT:
    case ElementType::BEND:
    case ElementType::TIE:
    case ElementType::PARTIAL_TIE:
    case ElementType::LAISSEZ_VIB:
    case ElementType::ACCIDENTAL:
    case ElementType::TEXTLINE:
    case ElementType::NOTELINE:
    case ElementType::GLISSANDO:
    case ElementType::HAMMER_ON_PULL_OFF:
        return true;
    default:
        return false;
    }
}

//---------------------------------------------------------
//   Note::add
///   \since MuseScore 3.3.3
//---------------------------------------------------------

void Note::add(apiv1::EngravingItem* wrapped)
{
    mu::engraving::EngravingItem* s = wrapped ? wrapped->element() : nullptr;
    if (s) {
        if (wrapped->addedToScore()) {
            LOGW("Note::add: Cannot add this element. The element is already part of the score.");
            return;              // Don't allow operation.
        }
        wrapped->setAddedToScore(true);

        addInternal(note(), s);
    }
}

//---------------------------------------------------------
//   Note::addInternal
///   \since MuseScore 3.3.3
//---------------------------------------------------------

void Note::addInternal(mu::engraving::Note* note, mu::engraving::EngravingItem* s)
{
    // Provide parentage for element.
    s->setScore(note->score());
    s->setOwnershipParent(note);
    s->setTrack(note->track());

    if (s && isChildAllowed(s->type())) {
        // Create undo op and add the element.
        toScore(note->score())->undoAddElement(s);
    } else if (s) {
        LOGD("Note::add() not impl. %s", s->typeName());
    }
}

//---------------------------------------------------------
//   Note::remove
///   \since MuseScore 3.3.3
//---------------------------------------------------------

void Note::remove(apiv1::EngravingItem* wrapped)
{
    mu::engraving::EngravingItem* s = wrapped->element();
    if (!s) {
        LOGW("PluginAPI::Note::remove: Unable to retrieve element. %s", qPrintable(wrapped->name()));
    } else if (s->ownershipParent() != note()) {
        LOGW("PluginAPI::Note::remove: The element is not a child of this note. Use removeElement() instead.");
    } else if (isChildAllowed(s->type())) {
        note()->score()->deleteItem(s);     // Create undo op and remove the element.
    } else {
        LOGD("Note::remove() not impl. %s", s->typeName());
    }
}

//---------------------------------------------------------
//   DurationElement::ticks
//---------------------------------------------------------

Fraction* DurationElement::ticks() const
{
    return wrap(durationElement()->ticks());
}

//---------------------------------------------------------
//   DurationElement::changeCRlen
//---------------------------------------------------------

void DurationElement::changeCRlen(Fraction* len)
{
    if (!durationElement()->isChordRest()) {
        LOGW("DurationElement::changeCRlen: can only change length for chords or rests");
        return;
    }
    const mu::engraving::Fraction f = len->fraction();
    if (!f.isValid() || f.isZero() || f.negative()) {
        LOGW("DurationElement::changeCRlen: invalid parameter values: %s", qPrintable(f.toString()));
        return;
    }
    if (durationElement()->isChord() && toChord(durationElement())->isGrace()) {
        durationElement()->score()->undoChangeChordRestLen(toChord(durationElement()), f);
    } else {
        durationElement()->score()->changeCRlen(toChordRest(durationElement()), f);
    }
}

//---------------------------------------------------------
//   DurationElement::globalDuration
//---------------------------------------------------------

Fraction* DurationElement::globalDuration() const
{
    return wrap(durationElement()->globalTicks());
}

//---------------------------------------------------------
//   DurationElement::actualDuration
//---------------------------------------------------------

Fraction* DurationElement::actualDuration() const
{
    return wrap(durationElement()->actualTicks());
}

//---------------------------------------------------------
//   DurationElement::parentTuplet
//---------------------------------------------------------

Tuplet* DurationElement::parentTuplet()
{
    return wrap<Tuplet>(durationElement()->tuplet());
}

//---------------------------------------------------------
//   Chord::setPlayEventType
//---------------------------------------------------------

void Chord::setPlayEventType(mu::engraving::PlayEventType v)
{
    // Only create undo operation if the value has changed.
    if (v != chord()->playEventType()) {
        chord()->score()->undo(new ChangeChordPlayEventType(chord(), v));
    }
}

//---------------------------------------------------------
//   Chord::add
//---------------------------------------------------------

void Chord::add(apiv1::EngravingItem* wrapped)
{
    mu::engraving::EngravingItem* s = wrapped ? wrapped->element() : nullptr;
    if (s) {
        if (wrapped->addedToScore()) {
            LOGW("Chord::add: Cannot add this element. The element is already part of the score.");
            return;              // Don't allow operation.
        }
        wrapped->setAddedToScore(true);

        addInternal(chord(), s);
    }
}

//---------------------------------------------------------
//   Chord::addInternal
//---------------------------------------------------------

void Chord::addInternal(mu::engraving::Chord* chord, mu::engraving::EngravingItem* s)
{
    // Provide parentage for element.
    s->setScore(chord->score());
    s->setOwnershipParent(chord);
    // If a note, ensure the element has proper Tpc values. (Will crash otherwise)
    if (s->isNote()) {
        s->setTrack(chord->track());
        toNote(s)->setTpcFromPitch();
    }
    // Create undo op and add the element.
    chord->score()->undoAddElement(s);
}

//---------------------------------------------------------
//   Chord::remove
//---------------------------------------------------------

void Chord::remove(apiv1::EngravingItem* wrapped)
{
    mu::engraving::EngravingItem* s = wrapped->element();
    if (!s) {
        LOGW("PluginAPI::Chord::remove: Unable to retrieve element. %s", qPrintable(wrapped->name()));
    } else if (s->ownershipParent() != chord()) {
        LOGW("PluginAPI::Chord::remove: The element is not a child of this chord. Use removeElement() instead.");
    } else if (chord()->notes().size() <= 1 && s->isNote()) {
        LOGW("PluginAPI::Chord::remove: Removal of final note is not allowed.");
    } else {
        chord()->score()->deleteItem(s);     // Create undo op and remove the element.
    }
}

EngravingItem* Measure::vspacerUp(int staffIdx)
{
    return wrap(measure()->vspacerUp(static_cast<staff_idx_t>(staffIdx)));
}

EngravingItem* Measure::vspacerDown(int staffIdx)
{
    return wrap(measure()->vspacerDown(static_cast<staff_idx_t>(staffIdx)));
}

EngravingItem* Measure::measureNumber(int staffIdx)
{
    return wrap(measure()->measureNumber(static_cast<staff_idx_t>(staffIdx)));
}

EngravingItem* Measure::mmRangeText(int staffIdx)
{
    return wrap(measure()->mmRangeText(static_cast<staff_idx_t>(staffIdx)));
}

bool Measure::corrupted(int staffIdx)
{
    return measure()->corrupted(static_cast<staff_idx_t>(staffIdx));
}

bool Measure::visible(int staffIdx)
{
    return measure()->visible(static_cast<staff_idx_t>(staffIdx));
}

bool Measure::stemless(int staffIdx)
{
    return measure()->stemless(static_cast<staff_idx_t>(staffIdx));
}

Fraction* MeasureBase::tick() const
{
    return wrap(measureBase()->tick());
}

Fraction* MeasureBase::ticks() const
{
    return wrap(measureBase()->ticks());
}

void MeasureBase::add(apiv1::EngravingItem* wrapped)
{
    mu::engraving::EngravingItem* s = wrapped ? wrapped->element() : nullptr;
    if (s) {
        if (wrapped->addedToScore()) {
            LOGW("MeasureBase::add: Cannot add this element. The element is already part of the score.");
            return;              // Don't allow operation.
        }
        wrapped->setAddedToScore(true);

        addInternal(measureBase(), s);
    }
}

void MeasureBase::addInternal(mu::engraving::MeasureBase* measureBase, mu::engraving::EngravingItem* s)
{
    s->setScore(measureBase->score());
    s->setOwnershipParent(measureBase);
    measureBase->score()->undoAddElement(s);
}

void MeasureBase::remove(apiv1::EngravingItem* wrapped)
{
    mu::engraving::EngravingItem* s = wrapped->element();
    if (!s) {
        LOGW("PluginAPI::MeasureBase::remove: Unable to retrieve element. %s", qPrintable(wrapped->name()));
    } else if (s->ownershipParent() != measureBase()) {
        LOGW("PluginAPI::MeasureBase::remove: The element is not a child of this measure base. Use removeElement() instead.");
    } else {
        measureBase()->score()->deleteItem(s);     // Create undo op and remove the element.
    }
}

QRectF System::bbox(int staffIdx)
{
    mu::engraving::SysStaff* ss = muse::value(system()->staves(), static_cast<staff_idx_t>(staffIdx));
    return ss ? scaleRect(ss->bbox(), system()->spatium()) : QRectF();
}

qreal System::yOffset(int staffIdx)
{
    mu::engraving::SysStaff* ss = muse::value(system()->staves(), static_cast<staff_idx_t>(staffIdx));
    return ss ? ss->yOffset() / system()->spatium() : 0.0;
}

bool System::show(int staffIdx)
{
    mu::engraving::SysStaff* ss = muse::value(system()->staves(), static_cast<staff_idx_t>(staffIdx));
    return ss ? ss->show() : false;
}

void System::setHideStaffIfEmpty(int staffIdx, int hide)
{
    system()->score()->cmdSetHideStaffIfEmptyOverride(static_cast<staff_idx_t>(staffIdx), system(), AutoOnOff(hide));
}

void System::setIsLocked(bool locked)
{
    if (locked == isLocked()) {
        return;
    }
    Transaction& tx = system()->score()->transactionManager()->currentOrDummyTransaction();
    const mu::engraving::RangeLock* currentLock = system()->systemLock();
    if (currentLock && !locked) {
        EditSystemLocks::undoRemoveSystemLock(tx, currentLock);
    } else if (!currentLock && locked) {
        EditSystemLocks::undoAddSystemLock(tx, new mu::engraving::RangeLock(system()->first(), system()->last()));
    }
}

//---------------------------------------------------------
//   Page::pageNumber
//---------------------------------------------------------

int Page::pageNumber() const
{
    return static_cast<int>(page()->pageNumber());
}

//---------------------------------------------------------
//   Staff::part
//---------------------------------------------------------

Part* Staff::part()
{
    return wrap<Part>(staff()->part());
}

static const std::vector<mu::engraving::BracketItem*>& staffBrackets(QQmlListProperty<EngravingItem>* l)
{
    static const std::vector<mu::engraving::BracketItem*> EMPTY;
    const mu::engraving::Staff* staff = static_cast<const mu::engraving::Staff*>(l->data);
    const mu::engraving::staff_idx_t idx = staff->idx();
    if (idx == muse::nidx) {
        return EMPTY;
    }
    const mu::engraving::Score* score = staff->score();
    return score->brackets(idx);
}

QQmlListProperty<EngravingItem> Staff::bracketsProperty(QObject* obj, mu::engraving::Staff* staff)
{
    return QQmlListProperty<EngravingItem>(obj, staff,
                                           [](QQmlListProperty<EngravingItem>* l) -> qsizetype {
        return staffBrackets(l).size();
    },
                                           [](QQmlListProperty<EngravingItem>* l, qsizetype i) -> EngravingItem* {
        return wrap(staffBrackets(l).at(i));
    });
}

int Staff::clefType(Fraction* tick)
{
    return int(staff()->clef(tick->fraction()));
}

Fraction* Staff::timeStretch(Fraction* tick)
{
    return wrap(staff()->timeStretch(tick->fraction()));
}

EngravingItem* Staff::timeSig(Fraction* tick)
{
    return wrap(staff()->timeSig(tick->fraction()));
}

int Staff::key(Fraction* tick)
{
    return int(staff()->key(tick->fraction()));
}

IntervalWrapper* Staff::transpose(Fraction* tick)
{
    return wrap(staff()->transpose(tick->fraction()));
}

QVariantMap Staff::swing(Fraction* f)
{
    mu::engraving::SwingParameters swingParams = staff()->swing(f->fraction());
    QVariantMap pluginSwingParams;
    pluginSwingParams["swingUnit"] = swingParams.swingUnit;
    pluginSwingParams["swingRatio"] = swingParams.swingRatio;
    pluginSwingParams["isOn"] = swingParams.isOn();
    return pluginSwingParams;
}

QVariantMap Staff::capo(Fraction* f)
{
    const mu::engraving::CapoParams& capoParams = staff()->capo(f->fraction());
    QVariantMap pluginCapoParams;
    pluginCapoParams["active"] = capoParams.active;
    pluginCapoParams["fretPosition"] = capoParams.fretPosition;
    QVariantList ignoredStrings;
    ignoredStrings.reserve(static_cast<int>(capoParams.ignoredStrings.size()));
    for (size_t string : capoParams.ignoredStrings) {
        ignoredStrings.append(static_cast<int>(string));
    }
    pluginCapoParams["ignoredStrings"] = ignoredStrings;
    return pluginCapoParams;
}

bool Staff::stemless(Fraction* tick)
{
    return staff()->stemless(tick->fraction());
}

qreal Staff::staffHeight(Fraction* tick)
{
    return staff()->staffHeight(tick->fraction());
}

bool Staff::isPitchedStaff(Fraction* tick)
{
    return staff()->isPitchedStaff(tick->fraction());
}

bool Staff::isTabStaff(Fraction* tick)
{
    return staff()->isTabStaff(tick->fraction());
}

bool Staff::isDrumStaff(Fraction* tick)
{
    return staff()->isDrumStaff(tick->fraction());
}

int Staff::lines(Fraction* tick)
{
    return staff()->lines(tick->fraction());
}

qreal Staff::lineDistance(Fraction* tick)
{
    return staff()->lineDistance(tick->fraction());
}

bool Staff::isLinesInvisible(Fraction* tick)
{
    return staff()->isLinesInvisible(tick->fraction());
}

int Staff::middleLine(Fraction* tick)
{
    return staff()->middleLine(tick->fraction());
}

int Staff::bottomLine(Fraction* tick)
{
    return staff()->bottomLine(tick->fraction());
}

qreal Staff::staffMag(Fraction* tick)
{
    return staff()->staffMag(tick->fraction());
}

qreal Staff::spatium(Fraction* tick)
{
    return staff()->spatium(tick->fraction());
}

int Staff::pitchOffset(Fraction* tick)
{
    return staff()->pitchOffset(tick->fraction());
}

bool Staff::isVoiceVisible(int voice)
{
    return staff()->isVoiceVisible(voice);
}

//---------------------------------------------------------
//   Spanner::ornament
//---------------------------------------------------------

Ornament* Spanner::ornament() const
{
    if (spanner()->isTrill()) {
        return wrap<Ornament>(toTrill(spanner())->ornament());
    }
    return nullptr;
}

//---------------------------------------------------------
//   FretDiagram::setDot
//   FretDiagram::setMarker
//   FretDiagram::setBarre
//   FretDiagram::clear
///   When the element is owned by the score, use the undo-aware DOM methods
///   so that modifications are recorded on the undo stack and propagated to
///   all linked clones. When the element is plugin-owned (not yet added to
///   a score), use the direct setters to avoid accessing an invalid undo
///   stack (see ScoreElement::set() in scoreelement.cpp for the same pattern).
//---------------------------------------------------------

void FretDiagram::setDot(int string, int fret, bool add, int dotType)
{
    if (string < 0 || string >= fretDiagram()->strings()) {
        LOGW("PluginAPI::FretDiagram::setDot: string %d is out of range (0..%d)", string, fretDiagram()->strings() - 1);
        return;
    }
    if (fret < 0) {
        LOGW("PluginAPI::FretDiagram::setDot: fret %d is negative", fret);
        return;
    }
    if (dotType < int(mu::engraving::FretDotType::NORMAL)
        || dotType > int(mu::engraving::FretDotType::TRIANGLE)) {
        LOGW("PluginAPI::FretDiagram::setDot: dotType %d is out of range", dotType);
        return;
    }
    if (addedToScore()) {
        fretDiagram()->undoSetFretDot(string, fret, add,
                                      static_cast<mu::engraving::FretDotType>(dotType));
    } else {
        fretDiagram()->setDot(string, fret, add,
                              static_cast<mu::engraving::FretDotType>(dotType));
    }
}

void FretDiagram::setMarker(int string, int marker)
{
    if (string < 0 || string >= fretDiagram()->strings()) {
        LOGW("PluginAPI::FretDiagram::setMarker: string %d is out of range (0..%d)", string, fretDiagram()->strings() - 1);
        return;
    }
    if (marker < int(mu::engraving::FretMarkerType::NONE)
        || marker > int(mu::engraving::FretMarkerType::CROSS)) {
        LOGW("PluginAPI::FretDiagram::setMarker: marker %d is out of range", marker);
        return;
    }
    if (addedToScore()) {
        fretDiagram()->undoSetFretMarker(string,
                                         static_cast<mu::engraving::FretMarkerType>(marker));
    } else {
        fretDiagram()->setMarker(string,
                                 static_cast<mu::engraving::FretMarkerType>(marker));
    }
}

void FretDiagram::setBarre(int string, int fret, bool add)
{
    if (string < 0 || string >= fretDiagram()->strings()) {
        LOGW("PluginAPI::FretDiagram::setBarre: string %d is out of range (0..%d)", string, fretDiagram()->strings() - 1);
        return;
    }
    if (fret <= 0) {
        LOGW("PluginAPI::FretDiagram::setBarre: fret %d must be > 0", fret);
        return;
    }
    if (addedToScore()) {
        fretDiagram()->undoSetFretBarre(string, fret, add);
    } else {
        fretDiagram()->setBarre(string, fret, add);
    }
}

void FretDiagram::clear()
{
    if (addedToScore()) {
        fretDiagram()->undoFretClear();
    } else {
        fretDiagram()->clear();
    }
}

QVariantList FretDiagram::dots() const
{
    QVariantList result;
    for (const auto& [string, dotVec] : fretDiagram()->dots()) {
        for (const mu::engraving::FretItem::Dot& d : dotVec) {
            if (!d.exists()) {
                continue;
            }
            QVariantMap entry;
            entry["string"] = string;
            entry["fret"] = d.fret;
            entry["dotType"] = int(d.dtype);
            result.append(entry);
        }
    }
    return result;
}

QVariantList FretDiagram::markers() const
{
    QVariantList result;
    for (const auto& [string, m] : fretDiagram()->markers()) {
        if (!m.exists()) {
            continue;
        }
        QVariantMap entry;
        entry["string"] = string;
        entry["markerType"] = int(m.mtype);
        result.append(entry);
    }
    return result;
}

QVariantList FretDiagram::barres() const
{
    QVariantList result;
    for (const auto& [fret, b] : fretDiagram()->barres()) {
        if (!b.exists()) {
            continue;
        }
        QVariantMap entry;
        entry["fret"] = fret;
        entry["startString"] = b.startString;
        entry["endString"] = b.endString;
        result.append(entry);
    }
    return result;
}

//---------------------------------------------------------
//   wrap
///   \cond PLUGIN_API \private \endcond
///   Wraps mu::engraving::EngravingItem choosing the correct wrapper type
///   at runtime based on the actual element type.
//---------------------------------------------------------

EngravingItem* mu::engraving::apiv1::wrap(mu::engraving::EngravingItem* e, bool addedToScore)
{
    if (!e) {
        return nullptr;
    }

#define API_WRAP(type) \
    if (e->is##type()) { return wrap<type>(to##type(e), addedToScore); }

    API_WRAP(Tie)
    API_WRAP(Ornament)
    API_WRAP(Note)
    API_WRAP(Chord)
    API_WRAP(ChordRest)
    API_WRAP(Tuplet)
    API_WRAP(DurationElement)
    API_WRAP(Beam)
    API_WRAP(Lyrics)
    API_WRAP(Harmony)
    API_WRAP(FretDiagram)
    API_WRAP(Segment)
    API_WRAP(Measure)
    API_WRAP(MeasureBase)
    API_WRAP(System)
    API_WRAP(Page)
    API_WRAP(SpannerSegment)
    API_WRAP(Spanner)
    return wrap<EngravingItem>(e, addedToScore);

#undef API_WRAP
}
