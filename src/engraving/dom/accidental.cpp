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

#include "accidental.h"

#include "types/symnames.h"
#include "types/translatablestring.h"

#include "actionicon.h"
#include "factory.h"
#include "measure.h"
#include "note.h"
#include "parenthesis.h"
#include "score.h"

#include "../editing/editnote.h"
#include "../editing/editparentheses.h"

#include "log.h"

using namespace mu::engraving;

namespace mu::engraving {
//---------------------------------------------------------
//   Acc
//---------------------------------------------------------

struct Acc {
    AccidentalVal offset;     // semitone offset
    double centOffset;
    SymId sym;
    Acc(AccidentalVal o, double o2, SymId s)
        : offset(o), centOffset(o2), sym(s) {}
};

// NOTE: keep this in sync with AccidentalType enum in types.h, watch out for isMicrotonal()
static const Acc ACC_LIST[] = {
    Acc(AccidentalVal::NATURAL,    0,   SymId::noSym),                  // NONE
    Acc(AccidentalVal::FLAT,       0,   SymId::accidentalFlat),         // FLAT
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalNatural),      // NATURAL
    Acc(AccidentalVal::SHARP,      0,   SymId::accidentalSharp),        // SHARP
    Acc(AccidentalVal::SHARP2,     0,   SymId::accidentalDoubleSharp),  // SHARP2
    Acc(AccidentalVal::FLAT2,      0,   SymId::accidentalDoubleFlat),   // FLAT2
    Acc(AccidentalVal::SHARP3,     0,   SymId::accidentalTripleSharp),  // SHARP3
    Acc(AccidentalVal::FLAT3,      0,   SymId::accidentalTripleFlat),   // FLAT3
    Acc(AccidentalVal::FLAT,       0,   SymId::accidentalNaturalFlat),  // NATURAL_FLAT
    Acc(AccidentalVal::SHARP,      0,   SymId::accidentalNaturalSharp), // NATURAL_SHARP
    Acc(AccidentalVal::SHARP2,     0,   SymId::accidentalSharpSharp),   // SHARP_SHARP

    // Gould arrow quartertone
    Acc(AccidentalVal::NATURAL,  -50,   SymId::accidentalQuarterToneFlatArrowUp),          // FLAT_ARROW_UP
    Acc(AccidentalVal::NATURAL, -150,   SymId::accidentalThreeQuarterTonesFlatArrowDown),  // FLAT_ARROW_DOWN
    Acc(AccidentalVal::NATURAL,   50,   SymId::accidentalQuarterToneSharpNaturalArrowUp),  // NATURAL_ARROW_UP
    Acc(AccidentalVal::NATURAL,  -50,   SymId::accidentalQuarterToneFlatNaturalArrowDown), // NATURAL_ARROW_DOWN
    Acc(AccidentalVal::NATURAL,  150,   SymId::accidentalThreeQuarterTonesSharpArrowUp),   // SHARP_ARROW_UP
    Acc(AccidentalVal::NATURAL,   50,   SymId::accidentalQuarterToneSharpArrowDown),       // SHARP_ARROW_DOWN
    Acc(AccidentalVal::NATURAL,  250,   SymId::accidentalFiveQuarterTonesSharpArrowUp),    // SHARP2_ARROW_UP
    Acc(AccidentalVal::NATURAL,  150,   SymId::accidentalThreeQuarterTonesSharpArrowDown), // SHARP2_ARROW_DOWN
    Acc(AccidentalVal::NATURAL, -150,   SymId::accidentalThreeQuarterTonesFlatArrowUp),    // FLAT2_ARROW_UP
    Acc(AccidentalVal::NATURAL, -250,   SymId::accidentalFiveQuarterTonesFlatArrowDown),   // FLAT2_ARROW_DOWN
    Acc(AccidentalVal::NATURAL,  -50,   SymId::accidentalArrowDown), // ARROW_DOWN
    Acc(AccidentalVal::NATURAL,   50,   SymId::accidentalArrowUp),   // ARROW_UP

    // Stein-Zimmermann
    Acc(AccidentalVal::NATURAL,  -50,   SymId::accidentalQuarterToneFlatStein),   // MIRRORED_FLAT
    Acc(AccidentalVal::NATURAL, -150,   SymId::accidentalThreeQuarterTonesFlatZimmermann),   // MIRRORED_FLAT2
    Acc(AccidentalVal::NATURAL,   50,   SymId::accidentalQuarterToneSharpStein),         // SHARP_SLASH
    Acc(AccidentalVal::NATURAL,  150,   SymId::accidentalThreeQuarterTonesSharpStein),   // SHARP_SLASH4

    // Arel-Ezgi-Uzdilek (AEU)
    Acc(AccidentalVal::NATURAL,  -89,   SymId::accidentalBuyukMucennebFlat),    // FLAT_SLASH2
    Acc(AccidentalVal::NATURAL,  -44,   SymId::accidentalBakiyeFlat),           // FLAT_SLASH
    Acc(AccidentalVal::NATURAL,   56,   SymId::accidentalKucukMucennebSharp),   // SHARP_SLASH3
    Acc(AccidentalVal::NATURAL,   89,   SymId::accidentalBuyukMucennebSharp),   // SHARP_SLASH2

    // Extended Helmholtz-Ellis accidentals (just intonation)
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleFlatOneArrowDown),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalFlatOneArrowDown),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalNaturalOneArrowDown),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalSharpOneArrowDown),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleSharpOneArrowDown),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleFlatOneArrowUp),

    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalFlatOneArrowUp),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalNaturalOneArrowUp),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalSharpOneArrowUp),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleSharpOneArrowUp),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleFlatTwoArrowsDown),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalFlatTwoArrowsDown),

    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalNaturalTwoArrowsDown),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalSharpTwoArrowsDown),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleSharpTwoArrowsDown),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleFlatTwoArrowsUp),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalFlatTwoArrowsUp),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalNaturalTwoArrowsUp),

    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalSharpTwoArrowsUp),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleSharpTwoArrowsUp),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleFlatThreeArrowsDown),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalFlatThreeArrowsDown),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalNaturalThreeArrowsDown),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalSharpThreeArrowsDown),

    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleSharpThreeArrowsDown),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleFlatThreeArrowsUp),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalFlatThreeArrowsUp),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalNaturalThreeArrowsUp),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalSharpThreeArrowsUp),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleSharpThreeArrowsUp),

    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalLowerOneSeptimalComma),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalRaiseOneSeptimalComma),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalLowerTwoSeptimalCommas),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalRaiseTwoSeptimalCommas),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalLowerOneUndecimalQuartertone),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalRaiseOneUndecimalQuartertone),

    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalLowerOneTridecimalQuartertone),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalRaiseOneTridecimalQuartertone),

    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleFlatEqualTempered),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalFlatEqualTempered),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalNaturalEqualTempered),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalSharpEqualTempered),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalDoubleSharpEqualTempered),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalQuarterFlatEqualTempered),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalQuarterSharpEqualTempered),

    Acc(AccidentalVal::NATURAL,   -6.8, SymId::accidentalCombiningLower17Schisma),
    Acc(AccidentalVal::NATURAL,    6.8, SymId::accidentalCombiningRaise17Schisma),
    Acc(AccidentalVal::NATURAL,   -3.4, SymId::accidentalCombiningLower19Schisma),
    Acc(AccidentalVal::NATURAL,    3.4, SymId::accidentalCombiningRaise19Schisma),
    Acc(AccidentalVal::NATURAL,  -16.5, SymId::accidentalCombiningLower23Limit29LimitComma),
    Acc(AccidentalVal::NATURAL,   16.5, SymId::accidentalCombiningRaise23Limit29LimitComma),
    Acc(AccidentalVal::NATURAL,   -1.7, SymId::accidentalCombiningLower31Schisma),
    Acc(AccidentalVal::NATURAL,    1.7, SymId::accidentalCombiningRaise31Schisma),
    Acc(AccidentalVal::NATURAL,  -10.9, SymId::accidentalCombiningLower53LimitComma),
    Acc(AccidentalVal::NATURAL,   10.9, SymId::accidentalCombiningRaise53LimitComma),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalEnharmonicAlmostEqualTo),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalEnharmonicEquals),
    Acc(AccidentalVal::NATURAL,    0,   SymId::accidentalEnharmonicTilde),

    // Persian
    Acc(AccidentalVal::NATURAL,   33,   SymId::accidentalSori),                            // SORI
    Acc(AccidentalVal::NATURAL,  -67,   SymId::accidentalKoron),                           // KORON

    // Wyschnegradsky
    Acc(AccidentalVal::NATURAL, -167,   SymId::accidentalWyschnegradsky10TwelfthsFlat),
    Acc(AccidentalVal::NATURAL,  167,   SymId::accidentalWyschnegradsky10TwelfthsSharp),
    Acc(AccidentalVal::NATURAL, -183,   SymId::accidentalWyschnegradsky11TwelfthsFlat),
    Acc(AccidentalVal::NATURAL,  183,   SymId::accidentalWyschnegradsky11TwelfthsSharp),
    Acc(AccidentalVal::NATURAL,  -17,   SymId::accidentalWyschnegradsky1TwelfthsFlat),
    Acc(AccidentalVal::NATURAL,   17,   SymId::accidentalWyschnegradsky1TwelfthsSharp),
    Acc(AccidentalVal::NATURAL,  -33,   SymId::accidentalWyschnegradsky2TwelfthsFlat),
    Acc(AccidentalVal::NATURAL,   33,   SymId::accidentalWyschnegradsky2TwelfthsSharp),
    Acc(AccidentalVal::NATURAL,  -50,   SymId::accidentalWyschnegradsky3TwelfthsFlat),
    Acc(AccidentalVal::NATURAL,   50,   SymId::accidentalWyschnegradsky3TwelfthsSharp),
    Acc(AccidentalVal::NATURAL,  -67,   SymId::accidentalWyschnegradsky4TwelfthsFlat),
    Acc(AccidentalVal::NATURAL,   67,   SymId::accidentalWyschnegradsky4TwelfthsSharp),
    Acc(AccidentalVal::NATURAL,  -83,   SymId::accidentalWyschnegradsky5TwelfthsFlat),
    Acc(AccidentalVal::NATURAL,   83,   SymId::accidentalWyschnegradsky5TwelfthsSharp),
    Acc(AccidentalVal::FLAT,       0,   SymId::accidentalWyschnegradsky6TwelfthsFlat),
    Acc(AccidentalVal::SHARP,      0,   SymId::accidentalWyschnegradsky6TwelfthsSharp),
    Acc(AccidentalVal::NATURAL, -117,   SymId::accidentalWyschnegradsky7TwelfthsFlat),
    Acc(AccidentalVal::NATURAL,  117,   SymId::accidentalWyschnegradsky7TwelfthsSharp),
    Acc(AccidentalVal::NATURAL, -133,   SymId::accidentalWyschnegradsky8TwelfthsFlat),
    Acc(AccidentalVal::NATURAL,  133,   SymId::accidentalWyschnegradsky8TwelfthsSharp),
    Acc(AccidentalVal::NATURAL, -150,   SymId::accidentalWyschnegradsky9TwelfthsFlat),
    Acc(AccidentalVal::NATURAL,  150,   SymId::accidentalWyschnegradsky9TwelfthsSharp),

    // the most important (Spartan) Sagittal accidentals
    Acc(AccidentalVal::NATURAL,  -17,   SymId::accSagittal5v7KleismaDown),
    Acc(AccidentalVal::NATURAL,   17,   SymId::accSagittal5v7KleismaUp),
    Acc(AccidentalVal::NATURAL,  -17,   SymId::accSagittal5CommaDown),
    Acc(AccidentalVal::NATURAL,   17,   SymId::accSagittal5CommaUp),
    Acc(AccidentalVal::NATURAL,  -33,   SymId::accSagittal7CommaDown),
    Acc(AccidentalVal::NATURAL,   33,   SymId::accSagittal7CommaUp),
    Acc(AccidentalVal::NATURAL,  -33,   SymId::accSagittal25SmallDiesisDown),
    Acc(AccidentalVal::NATURAL,   33,   SymId::accSagittal25SmallDiesisUp),
    Acc(AccidentalVal::NATURAL,  -50,   SymId::accSagittal35MediumDiesisDown),
    Acc(AccidentalVal::NATURAL,   50,   SymId::accSagittal35MediumDiesisUp),
    Acc(AccidentalVal::NATURAL,  -50,   SymId::accSagittal11MediumDiesisDown),
    Acc(AccidentalVal::NATURAL,   50,   SymId::accSagittal11MediumDiesisUp),
    Acc(AccidentalVal::NATURAL,  -50,   SymId::accSagittal11LargeDiesisDown),
    Acc(AccidentalVal::NATURAL,   50,   SymId::accSagittal11LargeDiesisUp),
    Acc(AccidentalVal::NATURAL,  -50,   SymId::accSagittal35LargeDiesisDown),
    Acc(AccidentalVal::NATURAL,   50,   SymId::accSagittal35LargeDiesisUp),
    Acc(AccidentalVal::NATURAL,  -67,   SymId::accSagittalFlat25SUp),
    Acc(AccidentalVal::NATURAL,   67,   SymId::accSagittalSharp25SDown),
    Acc(AccidentalVal::NATURAL,  -67,   SymId::accSagittalFlat7CUp),
    Acc(AccidentalVal::NATURAL,   67,   SymId::accSagittalSharp7CDown),
    Acc(AccidentalVal::NATURAL,  -83,   SymId::accSagittalFlat5CUp),
    Acc(AccidentalVal::NATURAL,   83,   SymId::accSagittalSharp5CDown),
    Acc(AccidentalVal::NATURAL,  -83,   SymId::accSagittalFlat5v7kUp),
    Acc(AccidentalVal::NATURAL,   83,   SymId::accSagittalSharp5v7kDown),
    Acc(AccidentalVal::NATURAL, -100,   SymId::accSagittalFlat),
    Acc(AccidentalVal::NATURAL,  100,   SymId::accSagittalSharp),

    // Turkish folk music accidentals
    Acc(AccidentalVal::NATURAL, -22.2, SymId::accidental1CommaFlat),
    Acc(AccidentalVal::NATURAL,  22.2, SymId::accidental1CommaSharp),
    Acc(AccidentalVal::NATURAL, -44.4, SymId::accidental2CommaFlat),
    Acc(AccidentalVal::NATURAL,  44.4, SymId::accidental2CommaSharp),
    Acc(AccidentalVal::NATURAL, -66.7, SymId::accidental3CommaFlat),
    Acc(AccidentalVal::NATURAL,  66.7, SymId::accidental3CommaSharp),
    Acc(AccidentalVal::NATURAL, -88.9, SymId::accidental4CommaFlat),
    //Acc(AccidentalVal::NATURAL,  88.9, SymId::accidentalSharp),
    Acc(AccidentalVal::NATURAL, 111.1, SymId::accidental5CommaSharp),
};

//---------------------------------------------------------
//   sym2accidentalVal
//---------------------------------------------------------

AccidentalVal sym2accidentalVal(SymId id)
{
    for (const Acc& a : ACC_LIST) {
        if (a.sym == id) {
            return a.offset;
        }
    }
    return AccidentalVal::NATURAL;
}

//---------------------------------------------------------
//   Accidental
//---------------------------------------------------------

Accidental::Accidental(DummyParentOr<Note, Ambitus, Ornament, Trill, TrillSegment> parent)
    : EngravingItem(ElementType::ACCIDENTAL, parent, ElementFlag::MOVABLE)
{
}

Note* Accidental::note() const
{
    EngravingObject* owner = ownershipParent();
    return owner && owner->isNote() ? toNote(owner) : nullptr;
}

//---------------------------------------------------------
//   subTypeUserName
//---------------------------------------------------------

TranslatableString Accidental::subtypeUserName() const
{
    return SymNames::userNameForSymId(symId());
}

//---------------------------------------------------------
//   symbol
//---------------------------------------------------------

SymId Accidental::symId() const
{
    return ACC_LIST[int(accidentalType())].sym;
}

bool Accidental::hasParentheses() const
{
    if (const ParenthesisGroup* group = elementParenthesisGroup()) {
        return group->anyParen() != nullptr;
    }
    return leftParen() != nullptr || rightParen() != nullptr;
}

std::optional<ParenthesisStyle> Accidental::parenthesisStyle() const
{
    const Parenthesis* paren = nullptr;
    if (const ParenthesisGroup* group = elementParenthesisGroup()) {
        paren = group->anyParen();
    } else {
        paren = leftParen() ? leftParen() : rightParen();
    }
    return paren ? std::optional<ParenthesisStyle>(paren->parenthesisStyle()) : std::nullopt;
}

void Accidental::promoteDirectParenthesesToMeasure()
{
    // Detached importers (MusicXML/MEI/MNX/OVE, legacy readers) set Pid::ACCIDENTAL_BRACKET
    // before attaching to a Note/Measure; promote those direct parens once inside a Measure.
    if (!note() || (!leftParen() && !rightParen())) {
        return;
    }

    Measure* m = findMeasure();
    if (!m || m->findParenthesisGroupForItem(this)) {
        return;
    }

    Parenthesis* lp = leftParen();
    Parenthesis* rp = rightParen();
    if (lp) {
        remove(lp);
        lp->setOwnershipParent(m);
        lp->setTrack(track());
    }
    if (rp) {
        remove(rp);
        rp->setOwnershipParent(m);
        rp->setTrack(track());
    }
    m->addParenthesisGroup(new ParenthesisGroup(lp, rp, { this }));
}

//---------------------------------------------------------
//   subtype2value
//    returns the resulting pitch offset
//---------------------------------------------------------

AccidentalVal Accidental::subtype2value(AccidentalType st)
{
    return ACC_LIST[int(st)].offset;
}

//---------------------------------------------------------
//   subtype2name
//---------------------------------------------------------

AsciiStringView Accidental::subtype2name(AccidentalType st)
{
    return SymNames::nameForSymId(ACC_LIST[int(st)].sym);
}

//---------------------------------------------------------
//   subtype2symbol
//---------------------------------------------------------

SymId Accidental::subtype2symbol(AccidentalType st)
{
    return ACC_LIST[int(st)].sym;
}

//---------------------------------------------------------
//   subtype2centoffset
//---------------------------------------------------------

double Accidental::subtype2centOffset(AccidentalType st)
{
    return ACC_LIST[int(st)].centOffset;
}

AccidentalType Accidental::centOffset2Subtype(double centOffset)
{
    for (int i = 0; i < static_cast<int>(AccidentalType::END); ++i) {
        if (muse::RealIsEqual(ACC_LIST[i].centOffset, centOffset)) {
            return static_cast<AccidentalType>(i);
        }
    }

    return AccidentalType::NONE;
}

AccidentalType Accidental::value2MicrotonalSubtype(AccidentalVal val, int quarterOff)
{
    if (quarterOff == 0) {
        return value2subtype(val);
    }

    if (quarterOff < -1 || quarterOff > 1) {
        // TODO: more general implementation
        return value2subtype(val);
    }

    switch (val) {
    case AccidentalVal::NATURAL:
        return quarterOff == 1 ? AccidentalType::SHARP_ARROW_DOWN : AccidentalType::FLAT_ARROW_UP;
    case AccidentalVal::FLAT:
        return quarterOff == 1 ? AccidentalType::FLAT_ARROW_UP : AccidentalType::FLAT_ARROW_DOWN;
    case AccidentalVal::SHARP:
        return quarterOff == 1 ? AccidentalType::SHARP_ARROW_UP : AccidentalType::SHARP_ARROW_DOWN;
    case AccidentalVal::FLAT2:
        return quarterOff == 1 ? AccidentalType::FLAT2_ARROW_UP : AccidentalType::FLAT2_ARROW_DOWN;
    case AccidentalVal::SHARP2:
        return quarterOff == 1 ? AccidentalType::SHARP2_ARROW_UP : AccidentalType::SHARP2_ARROW_DOWN;
    default:
        return value2subtype(val);
    }
}

int Accidental::line() const
{
    Note* n = note();
    return n ? n->line() : 0;
}

//---------------------------------------------------------
//   name2subtype
//---------------------------------------------------------

AccidentalType Accidental::name2subtype(const AsciiStringView& tag)
{
    SymId symId = SymNames::symIdByName(tag);
    if (symId == SymId::noSym) {
        // LOGD("no symbol found");
    } else {
        int i = 0;
        for (const Acc& acc : ACC_LIST) {
            if (acc.sym == symId) {
                return AccidentalType(i);
            }
            ++i;
        }
    }
    return AccidentalType::NONE;
}

//---------------------------------------------------------
//   setSubtype
//---------------------------------------------------------

void Accidental::setSubtype(const AsciiStringView& tag)
{
    setAccidentalType(name2subtype(tag));
}

void Accidental::setAccidentalType(AccidentalType t)
{
    m_accidentalType = t;
    if (note()) {
        note()->setCentOffset(Accidental::subtype2centOffset(t));
    }
}

void Accidental::computeMag()
{
    double m = layoutParent() ? layoutParent()->mag() : 1.0;
    if (isSmall()) {
        m *= style().styleD(Sid::smallNoteMag);
    }
    mutldata()->setMag(m);
}

//---------------------------------------------------------
//   value2subtype
//---------------------------------------------------------

AccidentalType Accidental::value2subtype(AccidentalVal v)
{
    switch (v) {
    case AccidentalVal::NATURAL: return AccidentalType::NONE;
    case AccidentalVal::SHARP:   return AccidentalType::SHARP;
    case AccidentalVal::SHARP2:  return AccidentalType::SHARP2;
    case AccidentalVal::SHARP3:  return AccidentalType::SHARP3;
    case AccidentalVal::FLAT:    return AccidentalType::FLAT;
    case AccidentalVal::FLAT2:   return AccidentalType::FLAT2;
    case AccidentalVal::FLAT3:   return AccidentalType::FLAT3;
    default:
        ASSERT_X(u"value2subtype: illegal accidental val: " + String::number(int(v)));
    }
    return AccidentalType::NONE;
}

//---------------------------------------------------------
//   acceptDrop
//---------------------------------------------------------

bool Accidental::acceptDrop(EditData& data) const
{
    const EngravingItem* e = data.dropElement;

    if (e->isAccidental()) {
        return note();
    }

    if (e->isActionIcon()) {
        ActionIconType type = toActionIcon(e)->actionType();
        return type == ActionIconType::PARENTHESES
               || type == ActionIconType::BRACKETS;
    }

    return EngravingItem::acceptDrop(data);
}

//---------------------------------------------------------
//   drop
//---------------------------------------------------------

EngravingItem* Accidental::drop(Transaction& tx, EditData& data)
{
    EngravingItem* e = data.dropElement;
    switch (e->type()) {
    case ElementType::ACCIDENTAL:
        EditNote::changeAccidental(score(), note(), toAccidental(e)->accidentalType());
        break;
    case ElementType::ACTION_ICON:
        switch (toActionIcon(e)->actionType()) {
        case ActionIconType::PARENTHESES:
            EditParentheses::addParenthesesToItems(tx, { this }, ParenthesisStyle::PARENTHESIS);
            break;
        case ActionIconType::BRACKETS:
            EditParentheses::addParenthesesToItems(tx, { this }, ParenthesisStyle::BRACKET);
            break;
        default:
            LOGD("unknown icon type");
            break;
        }
        break;
    case ElementType::PARENTHESIS:
        return EngravingItem::drop(tx, data);
    default:
        break;
    }
    delete e;
    return nullptr;
}

//---------------------------------------------------------
//   getProperty
//---------------------------------------------------------

PropertyValue Accidental::getProperty(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::ACCIDENTAL_TYPE:    return int(m_accidentalType);
    case Pid::SMALL:              return m_isSmall;
    case Pid::ACCIDENTAL_BRACKET: {
        const std::optional<ParenthesisStyle> style = parenthesisStyle();
        if (!style.has_value()) {
            return int(AccidentalBracket::NONE);
        }
        return int(*style == ParenthesisStyle::BRACKET ? AccidentalBracket::BRACKET : AccidentalBracket::PARENTHESIS);
    }
    case Pid::ACCIDENTAL_ROLE:    return role();
    case Pid::ACCIDENTAL_STACKING_ORDER_OFFSET: return stackingOrderOffset();
    default:
        return EngravingItem::getProperty(propertyId);
    }
}

//---------------------------------------------------------
//   propertyDefault
//---------------------------------------------------------

PropertyValue Accidental::propertyDefault(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::ACCIDENTAL_TYPE:    return int(AccidentalType::NONE);
    case Pid::SMALL:              return false;
    case Pid::ACCIDENTAL_BRACKET: return int(AccidentalBracket::NONE);
    case Pid::ACCIDENTAL_ROLE:    return AccidentalRole::AUTO;
    case Pid::ACCIDENTAL_STACKING_ORDER_OFFSET: return 0;
    default:
        return EngravingItem::propertyDefault(propertyId);
    }
}

//---------------------------------------------------------
//   setProperty
//---------------------------------------------------------

bool Accidental::setProperty(Pid propertyId, const PropertyValue& v)
{
    switch (propertyId) {
    case Pid::ACCIDENTAL_TYPE:
        setAccidentalType(AccidentalType(v.toInt()));
        break;
    case Pid::SMALL:
        m_isSmall = v.toBool();
        break;
    case Pid::ACCIDENTAL_BRACKET: {
        // Stateless compatibility adapter for Plugin API v1 (accidentalBracket) and extensions;
        // mutates DOM directly without pushing nested undo commands so ChangeProperty undo/redo stays symmetric.
        const int val = v.toInt();
        Measure* m = note() ? findMeasure() : nullptr;

        auto clearExisting = [this, m]() {
                if (m) {
                    if (const ParenthesisGroup* cgroup = m->findParenthesisGroupForItem(this)) {
                        if (ParenthesisGroup* group = m->findParenthesisGroup(cgroup->anyParen())) {
                            if (group->size() == 1) {
                                m->removeParenthesisGroup(group);
                                delete group;
                            } else {
                                group->removeElement(this);
                            }
                        }
                    }
                }
                if (Parenthesis* lp = leftParen()) {
                    remove(lp);
                    delete lp;
                }
                if (Parenthesis* rp = rightParen()) {
                    remove(rp);
                    delete rp;
                }
            };

        if (val == int(AccidentalBracket::NONE)) {
            clearExisting();
            break;
        }
        if (val != int(AccidentalBracket::PARENTHESIS) && val != int(AccidentalBracket::BRACKET)) {
            break;
        }

        const ParenthesisStyle targetStyle = (val == int(AccidentalBracket::BRACKET))
                                             ? ParenthesisStyle::BRACKET
                                             : ParenthesisStyle::PARENTHESIS;
        const ParenthesisStyle defaultStyle = style().styleV(Sid::parenthesisStyleAccidentals).value<ParenthesisStyle>();
        auto configureParen = [this, targetStyle, defaultStyle](Parenthesis* p, DirectionH dir) {
                p->setDirection(dir);
                p->setTrack(track());
                p->setParenthesisStyle(targetStyle);
                p->setPropertyFlags(Pid::PARENTHESIS_STYLE, targetStyle == defaultStyle ? PropertyFlags::STYLED : PropertyFlags::UNSTYLED);
            };

        clearExisting();
        if (m) {
            Parenthesis* lp = Factory::createParenthesis(m);
            Parenthesis* rp = Factory::createParenthesis(m);
            configureParen(lp, DirectionH::LEFT);
            configureParen(rp, DirectionH::RIGHT);
            m->addParenthesisGroup(new ParenthesisGroup(lp, rp, { this }));
        } else {
            Parenthesis* lp = Factory::createParenthesis(this);
            Parenthesis* rp = Factory::createParenthesis(this);
            configureParen(lp, DirectionH::LEFT);
            configureParen(rp, DirectionH::RIGHT);
            add(lp);
            add(rp);
            lp->styleChanged();
            rp->styleChanged();
        }
        break;
    }
    case Pid::ACCIDENTAL_ROLE:
        m_role = v.value<AccidentalRole>();
        break;
    case Pid::ACCIDENTAL_STACKING_ORDER_OFFSET:
        setStackingOrderOffset(v.toInt());
        break;
    default:
        return EngravingItem::setProperty(propertyId, v);
    }
    triggerLayout();
    return true;
}

//---------------------------------------------------------
//   accessibleInfo
//---------------------------------------------------------

String Accidental::accessibleInfo() const
{
    return String(u"%1: %2").arg(EngravingItem::accessibleInfo(), translatedSubtypeUserName());
}
}
