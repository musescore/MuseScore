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

#include "harmony.h"

#include <algorithm>

#include "containers.h"
#include "translation.h"

#include "draw/fontmetrics.h"

#include "iengravingconfiguration.h" // IWYU pragma: keep

#include "../editing/transpose.h"
#include "../editing/transaction/transaction.h"
#include "../editing/transaction/undostack.h"
#include "../editing/transaction/undoablecommand.h"
#include "../rendering/iscorerenderer.h"

#include "chordlist.h"
#include "fret.h"
#include "linkedobjects.h"
#include "measure.h"
#include "mscore.h"
#include "part.h"
#include "parenthesis.h"
#include "pitchspelling.h"
#include "repeatlist.h"
#include "score.h"
#include "segment.h"
#include "staff.h"
#include "textbase.h"
#include "utils.h"

#include "log.h"

using namespace muse::draw;
using namespace mu::engraving;

namespace mu::engraving {
static const char* FALLBACK_SYMBOLTEXT_FONT = "Bravura Text";

namespace {
class ChangeHarmonyInnerText final : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, ChangeHarmonyInnerText)

    Harmony* m_harmony = nullptr;
    String m_innerText;

    void flip()
    {
        if (!m_harmony) {
            return;
        }

        String prevInnerText = m_harmony->harmonyName();
        if (m_harmony->leftParen() && !prevInnerText.isEmpty()) {
            prevInnerText.remove(0, 1);
        }
        if (m_harmony->rightParen() && !prevInnerText.isEmpty()) {
            prevInnerText.remove(prevInnerText.size() - 1, 1);
        }

        const String curText = m_harmony->xmlText();
        m_harmony->setHarmony(m_innerText, /*parseOuterParens*/ false);

        const String newFullText = m_harmony->harmonyName();
        m_harmony->setPlainText(newFullText);
        if (newFullText != curText) {
            EngravingObject* parent = m_harmony->ownershipParent();
            FretDiagram* fretDiagram = (parent && parent->isFretDiagram()) ? toFretDiagram(parent) : nullptr;
            if (fretDiagram && !fretDiagram->isCustom(curText) && m_harmony->configuration()->autoUpdateFretboardDiagrams()) {
                fretDiagram->updateDiagram(m_harmony->plainText());
            }
            m_harmony->score()->rebuildFretBox();
        }
        m_harmony->triggerLayout();

        m_innerText = prevInnerText;
    }

public:
    ChangeHarmonyInnerText(Harmony* harmony, String innerText)
        : m_harmony(harmony), m_innerText(std::move(innerText))
    {
    }

    void undo() override { flip(); }
    void redo() override { flip(); }
    const char* name() const override { return "ChangeHarmonyInnerText"; }
};
}

//---------------------------------------------------------
//   descr
//    look up id in chord list
//    return chord description if found, or null
//---------------------------------------------------------

const ChordDescription* HarmonyInfo::descr() const
{
    if (!chordList()) {
        return nullptr;
    }
    return chordList()->description(id());
}

//---------------------------------------------------------
//   descr
//    look up name in chord list
//    optionally look up by parsed chord as fallback
//    return chord description if found, or null
//---------------------------------------------------------

const ChordDescription* HarmonyInfo::descr(const String& name, const ParsedChord* pc) const
{
    const ChordDescription* match = nullptr;
    if (!chordList()) {
        return nullptr;
    }
    for (const auto& p : *chordList()) {
        const ChordDescription& cd = p.second;
        for (const String& s : cd.names) {
            if (s == name) {
                return &cd;
            }
            if (!pc) {
                continue;
            }
            for (const ParsedChord& sParsed : cd.parsedChords) {
                if (sParsed == *pc) {
                    match = &cd;
                }
            }
        }
    }
    // exact match failed, so fall back on parsed match if one was found
    return match;
}

//---------------------------------------------------------
//   getDescription
//    look up id in chord list
//    return chord description if found
//    if not found, and chord is parseable,
//    generate a new chord description
//    and add to chord list
//---------------------------------------------------------

const ChordDescription* HarmonyInfo::getDescription()
{
    const ChordDescription* cd = descr();
    if (cd && !cd->names.empty()) {
        m_textName = cd->names.front();
    } else if (!m_textName.empty()) {
        cd = generateDescription();
        m_id = cd->id;
    }
    return cd;
}

//---------------------------------------------------------
//   getDescription
//    same but lookup by name and optionally parsed chord
//---------------------------------------------------------

const ChordDescription* HarmonyInfo::getDescription(const String& name, const ParsedChord* pc)
{
    const ChordDescription* cd = descr(name, pc);
    if (cd) {
        m_id = cd->id;
    } else {
        cd = generateDescription();
        m_id = cd->id;
    }
    return cd;
}

//---------------------------------------------------------
//   generateDescription
//    generate new chord description from _textName
//    add to chord list using private id
//---------------------------------------------------------

const ChordDescription* HarmonyInfo::generateDescription()
{
    ChordDescription cd(m_textName);
    cd.complete(getParsedChord(), chordList());
    // remove parsed chord from description
    // so we will only match it literally in the future
    cd.parsedChords.clear();
    chordList()->insert({ cd.id, cd });
    return &chordList()->at(cd.id);
}

ParsedChord* HarmonyInfo::getParsedChord()
{
    if (!m_parsedChord) {
        m_parsedChord = new ParsedChord();
        m_parsedChord->parse(m_textName, chordList(), false);
    }
    return m_parsedChord;
}

bool HarmonyInfo::hasModifiers() const
{
    return m_parsedChord ? m_parsedChord->modifiers().size() > 0 : false;
}

String Harmony::displayText() const
{
    // String representation of what the user sees on the score
    // Used in fretbox
    String name;
    for (const HarmonyRenderItem* segment : ldata()->renderItemList()) {
        if (const TextSegment* textSeg = dynamic_cast<const TextSegment*>(segment)) {
            String t = textSeg->text();
            t.replace(u"\uE87C", u"/");
            name += t;
        } else if (const ChordSymbolParen* parenSeg = dynamic_cast<const ChordSymbolParen*>(segment)) {
            const bool isBracket = parenSeg->parenItem->parenthesisStyle() == ParenthesisStyle::BRACKET;
            name += parenSeg->parenItem->direction() == DirectionH::LEFT
                    ? (isBracket ? u"[" : u"(")
                    : (isBracket ? u"]" : u")");
        }
    }

    return name;
}

//---------------------------------------------------------
//   harmonyName
//---------------------------------------------------------

String Harmony::harmonyName() const
{
    String name;

    if (leftParen()) {
        name = leftParen()->parenthesisStyle() == ParenthesisStyle::BRACKET ? u"[" : u"(";
    }

    for (size_t i = 0; i < m_chords.size(); i++) {
        const HarmonyInfo* info = m_chords.at(i);
        HChord hc = info->descr() ? info->descr()->chord : HChord();
        String s, r, e, b;

        if (i != 0) {
            name += u"|";
        }

        if (m_harmonyType == HarmonyType::STANDARD && tpcIsValid(info->rootTpc())) {
            NoteSpellingType spelling = style().styleV(Sid::chordSymbolSpelling).value<NoteSpellingType>();
            r = tpc2name(info->rootTpc(), spelling, m_rootCase);
        } else if (m_harmonyType == HarmonyType::NASHVILLE && tpcIsValid(info->rootTpc())) {
            const Staff* st = staff();
            Key key = st ? st->key(tick()) : Key::INVALID;
            r = tpc2Function(info->rootTpc(), key);
        }

        if (!info->textName().empty()) {
            e = info->textName();
            if (m_harmonyType != HarmonyType::ROMAN) {
                e.remove(u'=');
            }
        } else if (!m_degreeList.empty()) {
            hc.add(m_degreeList);
            // try to find the chord in chordList
            const ChordDescription* newExtension = nullptr;
            const ChordList* cl = score()->chordList();
            for (const auto& p : *cl) {
                const ChordDescription& cd = p.second;
                if (cd.chord == hc && !cd.names.empty()) {
                    newExtension = &cd;
                    break;
                }
            }
            // now determine the chord name
            if (newExtension) {
                e = newExtension->names.front();
            } else {
                // not in table, fallback to using HChord.name()
                r = hc.name(info->rootTpc());
                e = u"";
            }
        }

        if (tpcIsValid(info->bassTpc())) {
            NoteSpellingType spelling = style().styleV(Sid::chordSymbolSpelling).value<NoteSpellingType>();
            b = u"/" + tpc2name(info->bassTpc(), spelling, m_bassCase);
        }

        s += r + e + b;

        name += s;
    }

    if (rightParen()) {
        name += rightParen()->parenthesisStyle() == ParenthesisStyle::BRACKET ? u"]" : u")";
    }

    return name;
}

bool Harmony::isRealizable() const
{
    if (m_chords.empty()) {
        return false;
    }
    for (const HarmonyInfo* info : m_chords) {
        if (!tpcIsValid(info->rootTpc())) {
            return false;
        }
    }
    return true;
}

int Harmony::bassTpc() const
{
    if (m_chords.empty()) {
        return Tpc::TPC_INVALID;
    }
    return m_chords.front()->bassTpc();
}

int Harmony::rootTpc() const
{
    if (m_chords.empty()) {
        return Tpc::TPC_INVALID;
    }
    return m_chords.front()->rootTpc();
}

bool Harmony::isInFretBox() const
{
    EngravingObject* parent = ownershipParent();
    if (!parent) {
        return false;
    }

    if (parent->isFretDiagram()) {
        return toFretDiagram(parent)->isInFretBox();
    }

    return parent->isFBox();
}

//---------------------------------------------------------
//   chordSymbolStyle
//---------------------------------------------------------

const ElementStyle chordSymbolStyle {
    { Sid::harmonyPlacement, Pid::PLACEMENT },
    { Sid::minHarmonyDistance, Pid::MIN_DISTANCE },
    { Sid::chordBassNoteScale, Pid::HARMONY_BASS_SCALE },
    { Sid::harmonyVoiceLiteral, Pid::HARMONY_VOICE_LITERAL },
    { Sid::harmonyVoicing, Pid::HARMONY_VOICING },
    { Sid::harmonyDuration, Pid::HARMONY_DURATION },
};

//---------------------------------------------------------
//   Harmony
//---------------------------------------------------------

Harmony::Harmony(DummyParentOr<Segment, FretDiagram> parent)
    : TextBase(ElementType::HARMONY, parent, TextStyleType::HARMONY_A, ElementFlag::MOVABLE | ElementFlag::ON_STAFF)
{
    m_rootCase   = NoteCaseType::CAPITAL;
    m_bassCase   = NoteCaseType::CAPITAL;
    m_harmonyType = HarmonyType::STANDARD;
    m_play = true;
    m_realizedHarmony = RealizedHarmony(this);
    initElementStyle(&chordSymbolStyle);
}

Harmony::Harmony(const Harmony& h)
    : TextBase(h)
{
    m_rootCase   = h.m_rootCase;
    m_bassCase   = h.m_bassCase;
    m_bassScale = h.m_bassScale;
    m_degreeList = h.m_degreeList;
    m_harmonyType = h.m_harmonyType;
    m_play       = h.m_play;
    m_realizedHarmony = h.m_realizedHarmony;
    m_realizedHarmony.setHarmony(this);
    for (const HarmonyInfo* hi : h.m_chords) {
        HarmonyInfo* newInfo = new HarmonyInfo(*hi);
        m_chords.push_back(newInfo);
    }

    m_fontFamily = h.m_fontFamily;
    m_fontStyle  = h.m_fontStyle;
    m_fontSize   = h.m_fontSize;
    m_internalParens.cloneFrom(h.m_internalParens, this);
}

//---------------------------------------------------------
//   ~Harmony
//---------------------------------------------------------

Harmony::~Harmony()
{
    for (const HarmonyRenderItem* renderItem : mutldata()->renderItemList()) {
        delete renderItem;
    }
    for (const HarmonyInfo* info : m_chords) {
        delete info;
    }
}

int Harmony::id() const
{
    if (m_chords.empty()) {
        return -1;
    }
    return m_chords.front()->id();
}

//---------------------------------------------------------
//   getParentSeg
///   gets the parent segment of this harmony
//---------------------------------------------------------

Segment* Harmony::getParentSeg() const
{
    Segment* seg = nullptr;
    if (!ownershipParent()) {
        return nullptr;
    }

    if (ownershipParent()->isFretDiagram()) {
        // When this harmony is the child of a fret diagram, we need to go up twice
        // to get to the parent seg.
        seg = toFretDiagram(ownershipParent())->segment();
    } else {
        seg = toSegment(ownershipParent());
    }
    return seg;
}

FretDiagram* Harmony::getParentFretDiagram() const
{
    if (ownershipParent() && ownershipParent()->isFretDiagram()) {
        return toFretDiagram(ownershipParent());
    }

    return nullptr;
}

void Harmony::afterRead()
{
    // TODO: now that we can render arbitrary chords,
    // we could try to construct a full representation from a degree list.
    // These will typically only exist for chords imported from MusicXML prior to MuseScore 2.0
    // or constructed in the Chord Symbol Properties dialog.

    for (HarmonyInfo* info : m_chords) {
        if (tpcIsValid(info->rootTpc())) {
            if (info->id() > 0) {
                // positive id will happen only for scores that were created with explicit chord lists
                // lookup id in chord list and generate new description if necessary
                info->getDescription();
            } else {
                // default case: look up by name
                // description will be found for any chord already read in this score
                // and we will generate a new one if necessary
                info->getDescription(info->textName());
            }
        } else if (info->textName().empty()) {
            // unrecognized chords prior to 2.0 were stored as text with markup
            // we need to strip away the markup
            // this removes any user-applied formatting,
            // but we no longer support user-applied formatting for chord symbols anyhow
            // with any luck, the resulting text will be parseable now, so give it a shot
            createBlocks();
            String s = plainText();
            if (!s.isEmpty()) {
                setHarmony(s);
                return;
            }
            // empty text could also indicate a root-less slash chord ("/E")
            // we'll fall through and render it normally
        }
    }

    syncInternalParentheses();

    // render chord from description (or _textName)
    setPlainText(harmonyName());
}

bool Harmony::hasModifiers() const
{
    for (const HarmonyInfo* info : m_chords) {
        if (info->hasModifiers()) {
            return true;
        }
    }

    return false;
}

//---------------------------------------------------------
//   parseHarmony
//    determine root and bass tpc & case
//    compare body of chordname against chord list
//    return true if chord is recognized
//---------------------------------------------------------

const std::vector<const ChordDescription*> Harmony::parseHarmony(const String& ss, bool syntaxOnly, bool parseOuterParens)
{
    // pre-process for outer parentheses / brackets
    String s = ss.simplified();
    if (parseOuterParens) {
        bool hasOuterLeft = false;
        bool hasOuterRight = false;
        ParenthesisStyle outerLeftStyle = ParenthesisStyle::PARENTHESIS;
        ParenthesisStyle outerRightStyle = ParenthesisStyle::PARENTHESIS;

        if (s.startsWith(u'(')) {
            hasOuterLeft = true;
            outerLeftStyle = ParenthesisStyle::PARENTHESIS;
            s.remove(0, 1);
        } else if (s.startsWith(u'[')) {
            hasOuterLeft = true;
            outerLeftStyle = ParenthesisStyle::BRACKET;
            s.remove(0, 1);
        }

        auto hasUnmatchedTrailingClose = [](const String& str, Char openCh, Char closeCh) -> bool {
            if (!str.endsWith(closeCh)) {
                return false;
            }
            const size_t lastPipe = str.lastIndexOf(u'|');
            const String lastSection = (lastPipe != muse::nidx) ? str.mid(lastPipe + 1) : str;
            if (lastSection.empty()) {
                return false;
            }
            int openDepth = 0;
            for (size_t i = 0; i + 1 < lastSection.size(); ++i) {
                const Char ch = lastSection.at(i);
                if (ch == openCh) {
                    ++openDepth;
                } else if (ch == closeCh && openDepth > 0) {
                    --openDepth;
                }
            }
            return openDepth == 0;
        };

        if (hasUnmatchedTrailingClose(s, u'(', u')')) {
            hasOuterRight = true;
            outerRightStyle = ParenthesisStyle::PARENTHESIS;
            s.remove(s.size() - 1, 1);
        } else if (hasUnmatchedTrailingClose(s, u'[', u']')) {
            hasOuterRight = true;
            outerRightStyle = ParenthesisStyle::BRACKET;
            s.remove(s.size() - 1, 1);
        }

        // Do not mutate DOM parentheses during live-typing syntax checks (syntaxOnly == true)
        if (!syntaxOnly) {
            const ParenthesesMode mode = (hasOuterLeft && hasOuterRight)
                                         ? ParenthesesMode::BOTH
                                         : (hasOuterLeft ? ParenthesesMode::LEFT
                                            : (hasOuterRight ? ParenthesesMode::RIGHT : ParenthesesMode::NONE));
            setParenthesesMode(mode, true, false);

            auto applyOuterStyle = [](Parenthesis* paren, ParenthesisStyle desiredStyle) {
                if (!paren) {
                    return;
                }
                const PropertyValue defVal = paren->propertyDefault(Pid::PARENTHESIS_STYLE);
                const ParenthesisStyle defStyle = defVal.isValid() ? defVal.value<ParenthesisStyle>() : ParenthesisStyle::PARENTHESIS;
                if (desiredStyle == defStyle) {
                    paren->setParenthesisStyle(defStyle);
                    paren->setPropertyFlags(Pid::PARENTHESIS_STYLE, PropertyFlags::STYLED);
                } else {
                    paren->setParenthesisStyle(desiredStyle);
                    paren->setPropertyFlags(Pid::PARENTHESIS_STYLE, PropertyFlags::UNSTYLED);
                }
            };
            if (hasOuterLeft) {
                applyOuterStyle(leftParen(), outerLeftStyle);
            }
            if (hasOuterRight) {
                applyOuterStyle(rightParen(), outerRightStyle);
            }
        }

        if (hasOuterLeft && hasOuterRight) {
            s = s.simplified();         // in case of spaces inside parentheses
        }
    }

    muse::DeleteAll(m_chords);
    m_chords.clear();

    std::vector<const ChordDescription*> descriptions;
    if (s.isEmpty()) {
        return descriptions;
    }

    StringList chords = s.split('|');

    for (const String& subChord : chords) {
        if (subChord.empty()) {
            continue;
        }
        HarmonyInfo* info = new HarmonyInfo(score());
        const ChordDescription* cd = parseSingleHarmony(subChord, info, syntaxOnly);
        descriptions.push_back(cd);
        m_chords.push_back(info);
    }

    return descriptions;
}

const ChordDescription* Harmony::parseSingleHarmony(const String& ss, HarmonyInfo* info, bool syntaxOnly)
{
    String s = ss.simplified();

    if (m_harmonyType == HarmonyType::ROMAN) {
        info->setTextName(s);
        info->setRootTpc(Tpc::TPC_INVALID);
        info->setBassTpc(Tpc::TPC_INVALID);
        return nullptr;
    }

    bool useLiteral = false;
    if (ss.endsWith(' ')) {
        useLiteral = true;
    }

    // pre-process for lower case minor chords
    bool preferMinor;
    if (style().styleB(Sid::lowerCaseMinorChords) && s.at(0).isLower()) {
        preferMinor = true;
    } else {
        preferMinor = false;
    }

    size_t idx = 0;
    const Staff* st = staff();
    Key key = st ? st->key(tick()) : Key::INVALID;
    NoteSpellingType spelling = style().styleV(Sid::chordSymbolSpelling).value<NoteSpellingType>();

    int r = Tpc::TPC_INVALID;
    if (m_harmonyType == HarmonyType::STANDARD) {
        r = convertNote(s, spelling, m_rootCase, idx);
    } else if (m_harmonyType == HarmonyType::NASHVILLE) {
        r = function2Tpc(s, key, idx);
    }
    if (!tpcIsValid(r)) {
        if (s.at(0) == '/') {
            idx = 0;
        } else {
            LOGD("failed <%s>", muPrintable(ss));
            info->setTextName(s);
            return 0;
        }
    }
    info->setRootTpc(r);
    info->setBassTpc(Tpc::TPC_INVALID);
    size_t slash = s.lastIndexOf(u'/');
    if (slash != muse::nidx) {
        String bs = s.mid(slash + 1).simplified();
        s = s.mid(idx, slash - idx).simplified();
        size_t idx2 = 0;
        if (m_harmonyType == HarmonyType::STANDARD) {
            info->setBassTpc(convertNote(bs, spelling, m_bassCase, idx2));
        } else if (m_harmonyType == HarmonyType::NASHVILLE) {
            info->setBassTpc(function2Tpc(bs, key, idx2));
        }

        if (idx2 != bs.size()) {
            info->setBassTpc(Tpc::TPC_INVALID);
        }
        if (!tpcIsValid(info->bassTpc())) {
            // if what follows after slash is not (just) a TPC
            // then reassemble chord and try to parse with the slash
            s = s + u"/" + bs;
        }
    } else {
        s = s.mid(idx);             // don't simplify; keep leading space before extension if present
    }

    const ChordList* cl = score()->chordList();
    const ChordDescription* cd = 0;
    if (useLiteral) {
        cd = info->descr(s);
    } else {
        ParsedChord* pc = new ParsedChord();
        pc->parse(s, cl, syntaxOnly, preferMinor);
        // parser prepends "=" to name of implied minor chords
        // use this here as well
        if (preferMinor) {
            s = pc->name();
        }
        // look up to see if we already have a descriptor (chord has been used before)
        cd = info->descr(s, pc);
        info->setParsedChord(pc);
    }
    if (cd) {
        // descriptor found; use its information
        info->setId(cd->id);
        if (!cd->names.empty()) {
            info->setTextName(cd->names.front());
        }
    } else {
        // no descriptor yet; just set textname
        // we will generate descriptor later if necessary (when we are done editing this chord)
        info->setTextName(s);
    }
    return cd;
}

NoteCaseType Harmony::rootRenderCase(HarmonyInfo* info) const
{
    // case
    // always use case as typed if automatic capitalization is off
    NoteCaseType noteCase = m_rootCase;
    if (!style().styleB(Sid::automaticCapitalization)) {
        return noteCase;
    }

    // set default
    if (style().styleB(Sid::allCapsNoteNames)) {
        noteCase = NoteCaseType::UPPER;
    } else {
        noteCase = NoteCaseType::CAPITAL;
    }

    // override for minor chords
    if (style().styleB(Sid::lowerCaseMinorChords)) {
        const ChordDescription* cd = info->descr();
        String quality;
        if (cd) {
            // use chord description if possible
            // this is the usual case
            quality = cd->quality();
        } else if (info->getParsedChord()) {
            // this happens on load of new chord list
            // for chord symbols that were added/edited since the score was loaded
            // or read aloud with screenreader
            // parsed form is usable even if out of date with respect to chord list
            quality = info->getParsedChord()->quality();
        } else {
            // this happens on load of new chord list
            // for chord symbols that have not been edited since the score was loaded
            // we need to parse this chord for now to determine quality
            // but don't keep the parsed form around as we're not ready for it yet
            quality = info->getParsedChord()->quality();
            delete info->parsedChord();
            info->setParsedChord(nullptr);
        }
        if (quality == "minor" || quality == "diminished" || quality == "half-diminished") {
            noteCase = NoteCaseType::LOWER;
        }
    }

    return noteCase;
}

NoteCaseType Harmony::bassRenderCase() const
{
    // case
    // always use case as typed if automatic capitalization is off
    NoteCaseType noteCase = m_bassCase;
    if (!style().styleB(Sid::automaticCapitalization)) {
        return noteCase;
    }

    // set default
    if (style().styleB(Sid::allCapsNoteNames)) {
        noteCase = NoteCaseType::UPPER;
    } else {
        noteCase = NoteCaseType::CAPITAL;
    }

    // override for bass note
    if (style().styleB(Sid::lowerCaseBassNotes)) {
        noteCase = NoteCaseType::LOWER;
    }

    return noteCase;
}

//---------------------------------------------------------
//   startEdit
//---------------------------------------------------------

void Harmony::startEdit(EditData& ed)
{
    if (!ldata()->renderItemList().empty()) {
        // convert chord symbol to plain text
        setPlainText(harmonyName());
        // clear rendering
        for (const HarmonyRenderItem* renderItem : mutldata()->renderItemList()) {
            delete renderItem;
        }
        mutldata()->renderItemList.mut_value().clear();
    }

    if (leftParen()) {
        leftParen()->mutldata()->reset();
    }
    if (rightParen()) {
        rightParen()->mutldata()->reset();
    }
    m_internalParens.resetLayoutData(/*skipDraw*/ true);

    // layout as text, without position reset
    renderer()->layoutText1(this, true);
    triggerLayout();

    TextBase::startEdit(ed);
}

bool Harmony::isEditAllowed(EditData& ed) const
{
    if (isTextNavigationKey(ed.key, ed.modifiers)) {
        return false;
    }

    if (ed.key == Key_Semicolon || ed.key == Key_Colon) {
        return false;
    }

    if ((ed.key == Key_Left || ed.key == Key_Right) && (ed.modifiers & ControlModifier)) {
        return false;
    }

    if (ed.key == Key_Return || ed.key == Key_Enter) {
        // This "edit" is actually handled in NotationInteraction::editElement
        return true;
    }

    return TextBase::isEditAllowed(ed);
}

//---------------------------------------------------------
//   edit
//---------------------------------------------------------

bool Harmony::edit(EditData& ed)
{
    if (!isEditAllowed(ed)) {
        return false;
    }

    bool rv = TextBase::edit(ed);

    // layout as text, without position reset
    renderer()->layoutText1(this, true);
    triggerLayout();

    // check spelling
    String str = xmlText();

    std::vector<const ChordDescription*> descriptions = parseHarmony(str, true);
    bool descriptionsValid = true;
    for (const ChordDescription* cd : descriptions) {
        if (!cd) {
            descriptionsValid = false;
        }
    }

    bool tpcsValid = true;
    for (const HarmonyInfo* info : m_chords) {
        tpcsValid &= tpcIsValid(info->rootTpc());
    }

    m_isMisspelled = !str.isEmpty()
                     && !descriptionsValid
                     && !tpcsValid
                     && m_harmonyType == HarmonyType::STANDARD;

    if (m_isMisspelled) {
        LOGD("bad spell");
    }

    return rv;
}

//---------------------------------------------------------
//   endEdit
//---------------------------------------------------------

void Harmony::endEdit(EditData& ed)
{
    // get plain text
    String s = plainText();

    // if user explicitly added symbols to the text,
    // convert them back to their respective replacement texts
    if (harmonyType() != HarmonyType::ROMAN) {
        s.replace(u"\u1d12b", u"bb");     // double-flat
        s.replace(u"\u266d",  u"b");      // flat
        s.replace(u"\ue260",  u"b");      // flat
        // do not replace natural sign
        // (right now adding the symbol explicitly is the only way to force a natural sign to appear at all)
        //s.replace("\u266e",  "n");  // natural, if one day we support that too
        //s.replace("\ue261",  "n");  // natural, if one day we support that too
        s.replace(u"\u266f",  u"#");      // sharp
        s.replace(u"\ue262",  u"#");      // sharp
        s.replace(u"\u1d12a", u"x");      // double-sharp
        s.replace(u"\u0394",  u"^");      // &Delta;
        s.replace(u"\u00d0",  u"o");      // &deg;
        s.replace(u"\u00f8",  u"0");      // &oslash;
        s.replace(u"\u00d8",  u"0");      // &Oslash;
    } else {
        s.replace(u"\ue260",  u"\u266d");         // flat
        s.replace(u"\ue261",  u"\u266e");         // natural
        s.replace(u"\ue262",  u"\u266f");         // sharp
    }

    //play chord on edit and set dirty
    score()->setPlayChord(true);

    setHarmony(s);
    setPlainText(harmonyName());

    // disable spell check
    m_isMisspelled = false;

    const bool textEdited = textWasEdited(ed);

    TextBase::endEdit(ed);

    if (!links() || !textEdited) {
        return;
    }

    const bool thisConcertPitch = style().styleB(Sid::concertPitch);
    const Interval thisInterval = thisConcertPitch ? Interval(0, 0) : staff()->transpose(tick());

    for (EngravingObject* e : *links()) {
        if (e == this) {
            continue;
        }
        Harmony* h = toHarmony(e);
        // transpose if necessary
        // at this point chord will already have been rendered in same key as original
        // (as a result of TextBase::endEdit() calling setText() for linked elements)
        // we may now need to change the TPC's and the text, and re-render
        const bool linkedConcertPitch = h->style().styleB(Sid::concertPitch);
        if (thisConcertPitch == linkedConcertPitch) {
            continue;
        }

        Score* linkedScore = h->score();
        const Staff* linkedStaff = h->staff();
        const Interval linkedInterval = linkedConcertPitch ? Interval(0, 0) : linkedStaff->transpose(h->tick());
        const Interval transposeDiff(thisInterval.diatonic - linkedInterval.diatonic, thisInterval.chromatic - linkedInterval.chromatic);
        if (transposeDiff.isZero()) {
            continue;
        }

        UndoStack* undoStack = linkedScore->undoStack();
        const size_t undoIdx = undoStack->currentIndex();

        score()->transactionManager()->transaction(TranslatableString("undoableAction", "Transpose harmony"), [&](auto& tx) {
            Transpose::undoTransposeHarmony(tx, h, transposeDiff);
        });

        // Merge with end of text editing
        if (undoIdx != undoStack->currentIndex() && undoStack->currentIndex() >= 2) {
            const size_t penultimateCmdIdx = undoStack->currentIndex() - 2;
            undoStack->mergeTransactions(penultimateCmdIdx);
        }
    }
}

bool Harmony::isPlayable() const
{
    return !isInFretBox();
}

//---------------------------------------------------------
//   setHarmony
//---------------------------------------------------------

void Harmony::setHarmony(const String& s, bool parseOuterParens)
{
    m_realizedHarmony.setDirty(true);

    std::vector<const ChordDescription*> descriptions = parseHarmony(s, /*syntaxOnly*/ false, parseOuterParens);
    for (size_t i = 0; i < m_chords.size(); i++) {
        HarmonyInfo* info = m_chords.at(i);
        const ChordDescription* cd = i < descriptions.size() ? descriptions.at(i) : nullptr;

        if (!cd && info->getParsedChord()->parseable()) {
            // our first time encountering this chord
            // generate a descriptor and use it
            cd = info->generateDescription();
            info->setId(cd->id);
        }
        if (!cd) {
            // unparseable chord or roman numeral, render as plain text
            info->setRootTpc(Tpc::TPC_INVALID);
            info->setBassTpc(Tpc::TPC_INVALID);
            info->setId(-1);
        }
    }

    syncInternalParentheses();
}

//---------------------------------------------------------
//   baseLine
//---------------------------------------------------------

double Harmony::baseLine() const
{
    if (ldata()->renderItemList().empty() || !ldata()->baseline.has_value()) {
        return TextBase::baseLine();
    }

    return ldata()->baseline.value();
}

//---------------------------------------------------------
//   text
//---------------------------------------------------------

String HDegree::text() const
{
    if (m_type == HDegreeType::UNDEF) {
        return String();
    }
    String degree;
    switch (m_type) {
    case HDegreeType::UNDEF: break;
    case HDegreeType::ADD:         degree = u"add";
        break;
    case HDegreeType::ALTER:       degree = u"alt";
        break;
    case HDegreeType::SUBTRACT:    degree = u"sub";
        break;
    }

    switch (m_alter) {
    case -1:          degree += u"b";
        break;
    case 1:           degree += u"#";
        break;
    default:          break;
    }
    String s = String::number(m_value);
    String ss = degree + s;
    return ss;
}

//---------------------------------------------------------
//   findInSeg
///   find a Harmony in a given segment on the same track as this harmony.
///
///   returns 0 if there is none
//---------------------------------------------------------

Harmony* Harmony::findInSeg(Segment* seg) const
{
    // Find harmony as parent of fret diagram on same track
    EngravingItem* fde = seg->findAnnotation(ElementType::FRET_DIAGRAM, track(), track());
    if (fde) {
        FretDiagram* fd = toFretDiagram(fde);
        if (fd->harmony()) {
            return toHarmony(fd->harmony());
        }
    }

    // Find harmony on same track
    EngravingItem* e = seg->findAnnotation(ElementType::HARMONY, track(), track());
    if (e) {
        return toHarmony(e);
    }
    return nullptr;
}

//---------------------------------------------------------
//   findNext
///   find the next Harmony in the score
///
///   returns 0 if there is none
//---------------------------------------------------------

Harmony* Harmony::findNext() const
{
    const Segment* segment = getParentSeg();
    Segment* cur = segment ? segment->next1() : nullptr;
    while (cur) {
        Harmony* h = findInSeg(cur);
        if (h) {
            return h;
        }
        cur = cur->next1();
    }
    return nullptr;
}

//---------------------------------------------------------
//   findPrev
///   find the previous Harmony in the score
///
///   returns 0 if there is none
//---------------------------------------------------------

Harmony* Harmony::findPrev() const
{
    const Segment* segment = getParentSeg();
    Segment* cur = segment ? segment->prev1() : nullptr;
    while (cur) {
        Harmony* h = findInSeg(cur);
        if (h) {
            return h;
        }
        cur = cur->prev1();
    }
    return nullptr;
}

//---------------------------------------------------------
//   ticksTillNext
///   finds ticks until the next chord symbol or end of score
///
///   utick is our current playback position to start from
///
///   stopAtMeasureEnd being set to true will have the loop
///   stop at measure end.
//---------------------------------------------------------
Fraction Harmony::ticksTillNext(int utick, bool stopAtMeasureEnd) const
{
    const Segment* seg = getParentSeg();
    if (!seg) {
        return Fraction(-1, 1);
    }

    Fraction duration = seg->ticks();

    const RepeatList& repeats = score()->repeatList();
    auto rsIt = repeats.findRepeatSegmentFromUTick(utick);
    if (rsIt == repeats.cend()) {
        return duration;
    }

    Segment* cur = seg->next();
    Measure const* currentMeasure = seg->measure();
    Measure const* endMeasure = (stopAtMeasureEnd) ? currentMeasure : (*rsIt)->lastMeasure();
    Harmony const* nextHarmony = nullptr;

    do {
        // Loop over segments of this measure
        while (cur) {
            //find harmony on same track
            EngravingItem* e = cur->findAnnotation(ElementType::HARMONY, track(), track());
            if (e) {
                nextHarmony = toHarmony(e);
            } else {
                // no harmony; look for fret diagram
                e = cur->findAnnotation(ElementType::FRET_DIAGRAM, track(), track());
                if (e) {
                    nextHarmony = toFretDiagram(e)->harmony();
                }
            }
            if (nextHarmony != nullptr) {
                //we have found the next chord symbol
                break;
            }
            //keep adding the duration of the current segment
            //in case we are not able to find a next
            //chord symbol
            duration += cur->ticks();
            cur = cur->next();
        }
        // Move segment reference to next measure
        if (currentMeasure != endMeasure) {
            currentMeasure = currentMeasure->nextMeasure();
            if (currentMeasure && currentMeasure->mmRest()) {
                duration += currentMeasure->mmRest()->ticks();
                currentMeasure = currentMeasure->mmRest()->nextMeasure();
            }
            cur = (currentMeasure) ? currentMeasure->first() : nullptr;
        } else {
            // End of repeatSegment or search boundary reached
            if (stopAtMeasureEnd) {
                break;
            } else if (!nextHarmony) {
                // move to next RepeatSegment
                if (++rsIt != repeats.end()) {
                    currentMeasure = (*rsIt)->firstMeasure();
                    endMeasure     = (*rsIt)->lastMeasure();
                    cur = currentMeasure->first();
                }
            }
        }
    } while ((nextHarmony == nullptr) && (cur != nullptr));

    if (nextHarmony && rsIt != repeats.end()) {
        int tickOffset = (*rsIt)->utick - (*rsIt)->tick;
        int nextHarmonyUtick = nextHarmony->tick().ticks() + tickOffset;
        duration = Fraction::fromTicks(nextHarmonyUtick - utick);
    }

    return duration;
}

//---------------------------------------------------------
//   getRealizedHarmony
//    get realized harmony or create one for the current symbol
//    also updates the realized harmony and accounts for
//    transposition. RealizedHarmony objects cannot be cached
//    since the notes generated depends on context rather than
//    just root, bass, chord symbol, and voicing.
//---------------------------------------------------------

const RealizedHarmony& Harmony::getRealizedHarmony() const
{
    const Staff* st = staff();
    IF_ASSERT_FAILED(st) {
        return m_realizedHarmony;
    }

    const Fraction tick = this->tick();
    const CapoParams& capo = st->capo(tick);

    int offset = 0;
    if (capo.active && CapoParams::TransposeMode::TAB_ONLY != capo.transposeMode) {
        offset = capo.fretPosition;
    }

    Interval interval = originPart()->instrument(tick)->transpose();
    if (!style().styleB(Sid::concertPitch)) {
        offset += interval.chromatic;
    }

    HarmonyInfo* info = m_chords.empty() ? nullptr : m_chords.front();
    int root = info ? info->rootTpc() : Tpc::TPC_INVALID;
    int bass = info ? info->bassTpc() : Tpc::TPC_INVALID;

    m_realizedHarmony.update(root, bass, offset);

    return m_realizedHarmony;
}

//---------------------------------------------------------
//   realizedHarmony
//    get realized harmony or create one for the current symbol
//    without updating the realized harmony
//---------------------------------------------------------

RealizedHarmony& Harmony::realizedHarmony()
{
    return m_realizedHarmony;
}

const ParsedChord* Harmony::parsedForm()const
{
    if (m_chords.empty()) {
        return nullptr;
    }
    return m_chords.front()->getParsedChord();
}

Color Harmony::curColor(const rendering::PaintOptions& opt) const
{
    if (!opt.isPrinting && m_isMisspelled) {
        return configuration()->criticalColor();
    }

    return EngravingItem::curColor(opt);
}

void Harmony::setColor(const Color& color)
{
    EngravingItem::setColor(color);
    m_internalParens.setColor(color);

    for (HarmonyRenderItem* item : ldata()->renderItemList()) {
        if (ChordSymbolParen* paren = dynamic_cast<ChordSymbolParen*>(item)) {
            if (paren->ownsParen && paren->parenItem) {
                paren->parenItem->setColor(color);
            }
        }
    }
}

void Harmony::syncInternalParentheses()
{
    std::vector<InternalParenthesisSpec> specs;
    if (m_harmonyType != HarmonyType::ROMAN) {
        for (size_t chordIdx = 0; chordIdx < m_chords.size(); ++chordIdx) {
            const HarmonyInfo* info = m_chords[chordIdx];
            if (!info) {
                continue;
            }
            InternalParenthesisList::collectSpecsFromString(info->textName(), static_cast<int>(chordIdx), specs,
                                                            /*includeSquareBrackets*/ false);
        }
    }
    m_internalParens.sync(this, specs);
}

bool Harmony::removeInternalParenthesis(Parenthesis* paren, bool removePair, bool removeLinked)
{
    const InternalParenthesisSlot* slot = m_internalParens.findSlot(paren);
    if (!slot || slot->section < 0 || static_cast<size_t>(slot->section) >= m_chords.size()) {
        return false;
    }

    const size_t sectionIdx = static_cast<size_t>(slot->section);
    HarmonyInfo* targetInfo = m_chords[sectionIdx];
    const String origTextName = targetInfo->textName();
    String modifiedTextName = origTextName;
    if (!m_internalParens.eraseCharsForParenthesis(score(), paren, removePair, modifiedTextName)) {
        return false;
    }

    auto computeInnerText = [sectionIdx, &modifiedTextName](const Harmony* h) -> String {
        HarmonyInfo* info = h->chords().at(sectionIdx);
        const String saved = info->textName();
        info->setTextName(modifiedTextName);
        String inner = h->harmonyName();
        info->setTextName(saved);
        if (h->leftParen() && !inner.isEmpty()) {
            inner.remove(0, 1);
        }
        if (h->rightParen() && !inner.isEmpty()) {
            inner.remove(inner.size() - 1, 1);
        }
        return inner;
    };

    if (removeLinked && links()) {
        for (EngravingObject* obj : *links()) {
            if (!obj || !obj->isHarmony()) {
                continue;
            }
            Harmony* lh = toHarmony(obj);
            if (sectionIdx >= lh->chords().size() || lh->chords().at(sectionIdx)->textName() != origTextName) {
                continue;
            }
            score()->undo(new ChangeHarmonyInnerText(lh, computeInnerText(lh)));
        }
    } else {
        score()->undo(new ChangeHarmonyInnerText(this, computeInnerText(this)));
    }

    return true;
}

//---------------------------------------------------------
//   width
//---------------------------------------------------------

double TextSegment::width() const
{
    return FontMetrics::width(m_font, m_text);
}

double TextSegment::capHeight() const
{
    return FontMetrics::capHeight(m_font);
}

RectF TextSegment::tightBoundingRect() const
{
    return FontMetrics::tightBoundingRect(m_font, m_text);
}

RectF TextSegment::boundingRect() const
{
    return FontMetrics::boundingRect(m_font, m_text);
}

void TextSegment::setFont(const muse::draw::Font& f)
{
    m_font = f;
    if (f.type() != Font::Type::MusicSymbolText) {
        return;
    }

    // Check all symbols in string are available in this font
    FontMetrics fm(f);
    bool fail = false;
    for (size_t i = 0; i < m_text.size(); ++i) {
        const Char& c = m_text.at(i);
        if (c.isHighSurrogate()) {
            if (i + 1 == m_text.size()) {
                ASSERT_X("bad string");
            }
            const Char& c2 = m_text.at(i + 1);
            ++i;
            char32_t v = Char::surrogateToUcs4(c, c2);
            if (!fm.inFont(v)) {
                fail = true;
                break;
            }
        } else {
            if (!fm.inFont(c.unicode())) {
                fail = true;
                break;
            }
        }
    }
    // Fallback to default musical text font
    if (fail) {
        m_font.setFamily(String::fromUtf8(FALLBACK_SYMBOLTEXT_FONT), Font::Type::MusicSymbolText);
    }
}

//---------------------------------------------------------
//   spatiumChanged
//---------------------------------------------------------

void Harmony::spatiumChanged(double oldValue, double newValue)
{
    TextBase::spatiumChanged(oldValue, newValue);
}

//---------------------------------------------------------
//   localSpatiumChanged
//---------------------------------------------------------

void Harmony::localSpatiumChanged(double oldValue, double newValue)
{
    TextBase::localSpatiumChanged(oldValue, newValue);
}

//---------------------------------------------------------
//   addDegree
//---------------------------------------------------------

void Harmony::addDegree(const HDegree& d)
{
    m_degreeList.push_back(d);
}

//---------------------------------------------------------
//   degreeList
//---------------------------------------------------------

const std::vector<HDegree>& Harmony::degreeList() const
{
    return m_degreeList;
}

//---------------------------------------------------------
//   setHarmonyType
//---------------------------------------------------------

void Harmony::setHarmonyType(HarmonyType val)
{
    m_harmonyType = val;
    setPlacement(propertyDefault(Pid::PLACEMENT).value<PlacementV>());
    switch (m_harmonyType) {
    case HarmonyType::STANDARD:
        initTextStyleType(TextStyleType::HARMONY_A);
        break;
    case HarmonyType::ROMAN:
        initTextStyleType(TextStyleType::HARMONY_ROMAN);
        break;
    case HarmonyType::NASHVILLE:
        initTextStyleType(TextStyleType::HARMONY_NASHVILLE);
        break;
    }
    // TODO: convert text
}

//---------------------------------------------------------
//   typeUserName
//---------------------------------------------------------

TranslatableString Harmony::typeUserName() const
{
    switch (m_harmonyType) {
    case HarmonyType::ROMAN:
        return TranslatableString("engraving", "Roman numeral");
    case HarmonyType::NASHVILLE:
        return TranslatableString("engraving", "Nashville number");
    case HarmonyType::STANDARD:
        break;
    }
    return EngravingItem::typeUserName();
}

//---------------------------------------------------------
//   accessibleInfo
//---------------------------------------------------------

String Harmony::accessibleInfo() const
{
    return String(u"%1: %2").arg(translatedTypeUserName(), harmonyName());
}

//---------------------------------------------------------
//   screenReaderInfo
//---------------------------------------------------------

String Harmony::screenReaderInfo() const
{
    return String(u"%1 %2").arg(translatedTypeUserName(), generateScreenReaderInfo());
}

//---------------------------------------------------------
//   generateScreenReaderInfo
//---------------------------------------------------------

String Harmony::generateScreenReaderInfo() const
{
    String rez;
    for (size_t i = 0; i < m_chords.size(); i++) {
        HarmonyInfo* info = m_chords.at(i);
        if (!tpcIsValid(info->rootTpc())) {
            continue;
        }
        if (i != 0) {
            rez += u" | ";
        }

        switch (m_harmonyType) {
        case HarmonyType::ROMAN: {
            if (m_chords.empty()) {
                return u"";
            }
            String aux = info->textName();
            bool hasUpper = aux.contains(u'I') || aux.contains(u'V');
            bool hasLower = aux.contains(u'i') || aux.contains(u'v');
            if (hasLower && !hasUpper) {
                rez = String(u"%1 %2").arg(rez, muse::mtrc("engraving", "lower case"));
            }
            aux = aux.toLower();
            static const std::vector<std::pair<String, String> > rnaReplacements {
                { u"vii", u"7" },
                { u"vi", u"6" },
                { u"iv", u"4" },
                { u"v", u"5" },
                { u"iii", u"3" },
                { u"ii", u"2" },
                { u"i", u"1" },
            };
            static const std::vector<std::pair<String, String> > symbolReplacements {
                { u"bb", u"𝄫" },
                { u"##", u"𝄪" },
                { u"h", u"♮" },
                { u"\\♮", u"h" }, // \h should be h, so need to correct replacing in the previous step
                { u"#", u"♯" },
                { u"\\♯", u"#" }, // \# should be #, so need to correct replacing in the previous step
                { u"b", u"♭" },
                { u"\\♭", u"b" }, // \b should be b, so need to correct replacing in the previous step
                // TODO: use SMuFL glyphs and translate
                //{ "o", ""},
                //{ "0", ""},
                //{ "\+", ""},
                //{ "\^", ""},
            };
            for (auto const& r : rnaReplacements) {
                aux.replace(r.first, r.second);
            }
            for (auto const& r : symbolReplacements) {
                aux.replace(r.first, r.second);
            }
            // construct string one  character at a time
            for (size_t j = 0; j < aux.size(); ++j) {
                rez = String(u"%1 %2").arg(rez).arg(aux.at(j));
            }
        }
            return rez;
        case HarmonyType::NASHVILLE: {
            const Staff* st = staff();
            Key key = st ? st->key(tick()) : Key::INVALID;
            rez = String(u"%1 %2").arg(rez, tpc2Function(info->rootTpc(), key));
            break;
        }
        case HarmonyType::STANDARD:
        default:
            rez = String(u"%1 %2").arg(rez, tpc2name(info->rootTpc(), NoteSpellingType::STANDARD, NoteCaseType::AUTO, true));
        }

        if (!info->textName().isEmpty()) {
            String aux = info->getParsedChord()->handle();
            aux = aux.replace(u"#", u"♯").replace(u"<", u"");
            String extension;

            for (String s : aux.split(u'>', muse::SkipEmptyParts)) {
                if (!s.contains(u"blues")) {
                    s.replace(u"b", u"♭");
                }
                extension += s + u' ';
            }
            rez = String(u"%1 %2").arg(rez, extension);
        } else {
            rez = String(u"%1 %2").arg(rez, info->textName());
        }

        if (tpcIsValid(info->bassTpc())) {
            rez = String(u"%1 / %2").arg(rez, tpc2name(info->bassTpc(), NoteSpellingType::STANDARD, NoteCaseType::AUTO, true));
        }
    }

    return rez;
}

//---------------------------------------------------------
//   acceptDrop
//---------------------------------------------------------

bool Harmony::acceptDrop(EditData& data) const
{
    EngravingItem* e = data.dropElement;
    if (e->isFretDiagram()) {
        EngravingObject* parent = ownershipParent();
        return parent && parent->isSegment();
    } else if (e->isSymbol() || e->isFSymbol()) {
        // symbols can be added in edit mode
        if (data.getData(this)) {
            return true;
        } else {
            return false;
        }
    }
    return EngravingItem::acceptDrop(data);
}

//---------------------------------------------------------
//   drop
//---------------------------------------------------------

EngravingItem* Harmony::drop(Transaction& tx, EditData& data)
{
    EngravingItem* e = data.dropElement;
    EngravingObject* parent = ownershipParent();
    if (e->isFretDiagram() && parent && parent->isSegment()) {
        FretDiagram* fd = toFretDiagram(e);
        fd->setOwnershipParent(toSegment(parent));
        fd->setTrack(track());
        score()->undoAddElement(fd);
    } else if (e->isSymbol() || e->isFSymbol()) {
        TextBase::drop(tx, data);
        renderer()->layoutText1(this);
        e = 0;          // cannot select
    } else if (e->isParenthesis()) {
        return EngravingItem::drop(tx, data);
    } else {
        LOGW("Harmony: cannot drop <%s>\n", e->typeName());
        delete e;
        e = 0;
    }
    return e;
}

void Harmony::undoChangeProperty(Pid id, const PropertyValue& v, PropertyFlags ps)
{
    if (id == Pid::FONT_STYLE || id == Pid::FONT_FACE || id == Pid::FONT_SIZE) {
        EngravingItem::undoChangeProperty(id, v, ps);
    } else if (id == Pid::EXCLUDE_VERTICAL_ALIGN) {
        TextBase::undoChangeProperty(id, v, ps);

        bool val = v.toBool();
        FretDiagram* fd = getParentFretDiagram();
        if (fd && fd->excludeVerticalAlign() != val) {
            fd->undoChangeProperty(Pid::EXCLUDE_VERTICAL_ALIGN, val, ps);
        }
        Segment* parentSeg = getParentSeg();
        if (!parentSeg) {
            return;
        }
        for (EngravingItem* item : parentSeg->annotations()) {
            if ((!item->isFretDiagram() && !item->isHarmony()) || item == this || track2staff(item->track()) != staffIdx()) {
                continue;
            }

            if (item->excludeVerticalAlign() != val) {
                item->undoChangeProperty(Pid::EXCLUDE_VERTICAL_ALIGN, val, ps);
            }
        }
        return;
    }

    TextBase::undoChangeProperty(id, v, ps);
}

//---------------------------------------------------------
//   getProperty
//---------------------------------------------------------

PropertyValue Harmony::getProperty(Pid pid) const
{
    switch (pid) {
    case Pid::PLAY:
        return PropertyValue(m_play);
    case Pid::HARMONY_TYPE:
        return PropertyValue(int(m_harmonyType));
    case Pid::HARMONY_BASS_SCALE:
        return m_bassScale;
    case Pid::HARMONY_VOICE_LITERAL:
        return m_realizedHarmony.literal();
    case Pid::HARMONY_VOICING:
        return int(m_realizedHarmony.voicing());
    case Pid::HARMONY_DURATION:
        return int(m_realizedHarmony.duration());
    case Pid::HARMONY_DO_NOT_STACK_MODIFIERS:
        return m_doNotStackModifiers;
    case Pid::FONT_SIZE:
        return m_fontSize;
    case Pid::FONT_STYLE:
        return static_cast<int>(m_fontStyle);
    case Pid::FONT_FACE:
        return m_fontFamily;
    default:
        return TextBase::getProperty(pid);
    }
}

//---------------------------------------------------------
//   setProperty
//---------------------------------------------------------

bool Harmony::setProperty(Pid pid, const PropertyValue& v)
{
    switch (pid) {
    case Pid::PLAY:
        m_play = v.toBool();
        break;
    case Pid::HARMONY_TYPE:
        setHarmonyType(HarmonyType(v.toInt()));
        break;
    case Pid::HARMONY_BASS_SCALE:
        setBassScale(v.toDouble());
        break;
    case Pid::HARMONY_VOICE_LITERAL:
        m_realizedHarmony.setLiteral(v.toBool());
        break;
    case Pid::HARMONY_VOICING:
        m_realizedHarmony.setVoicing(Voicing(v.toInt()));
        break;
    case Pid::HARMONY_DURATION:
        m_realizedHarmony.setDuration(HDuration(v.toInt()));
        break;
    case Pid::EXCLUDE_VERTICAL_ALIGN: {
        setExcludeVerticalAlign(v.toBool());
        break;
    }
    case Pid::HARMONY_DO_NOT_STACK_MODIFIERS:
        m_doNotStackModifiers = v.toBool();
        break;
    case Pid::TEXT:
    {
        String curText = xmlText();
        TextBase::setProperty(pid, v);
        setHarmony(v.value<String>());
        String newText = xmlText();
        if (newText != curText) {
            FretDiagram* fretDiagram = ownershipParent()->isFretDiagram() ? toFretDiagram(ownershipParent()) : nullptr;
            if (fretDiagram && !fretDiagram->isCustom(curText) && configuration()->autoUpdateFretboardDiagrams()) {
                fretDiagram->updateDiagram(plainText());
            }
            score()->rebuildFretBox();
        }
        break;
    }
    default:
        return TextBase::setProperty(pid, v);
    }
    triggerLayout();
    return true;
}

//---------------------------------------------------------
//   propertyDefault
//---------------------------------------------------------

PropertyValue Harmony::propertyDefault(Pid id) const
{
    PropertyValue v;
    switch (id) {
    case Pid::HARMONY_TYPE:
        v = int(HarmonyType::STANDARD);
        break;
    case Pid::TEXT_STYLE: {
        switch (m_harmonyType) {
        case HarmonyType::STANDARD:
            v = TextStyleType::HARMONY_A;
            break;
        case HarmonyType::ROMAN:
            v = TextStyleType::HARMONY_ROMAN;
            break;
        case HarmonyType::NASHVILLE:
            v = TextStyleType::HARMONY_NASHVILLE;
            break;
        }
    }
    break;
    case Pid::HARMONY_BASS_SCALE:
        v = style().styleV(Sid::chordBassNoteScale).toDouble();
        break;
    case Pid::HARMONY_DO_NOT_STACK_MODIFIERS:
        return false;
    case Pid::PLAY:
        v = true;
        break;
    // fall-through
    default:
        v = TextBase::propertyDefault(id);
        break;
    }
    return v;
}

bool Harmony::positionRelativeToNoteheadRest() const
{
    return !parent()->isFretDiagram();
}

//---------------------------------------------------------
//   getPropertyStyle
//---------------------------------------------------------

Sid Harmony::getPropertyStyle(Pid pid) const
{
    if (pid == Pid::PLACEMENT) {
        switch (m_harmonyType) {
        case HarmonyType::STANDARD:
            return Sid::harmonyPlacement;
        case HarmonyType::ROMAN:
            return Sid::romanNumeralPlacement;
        case HarmonyType::NASHVILLE:
            return Sid::nashvilleNumberPlacement;
        }
    }
    return TextBase::getPropertyStyle(pid);
}

double Harmony::mag() const
{
    return EngravingItem::mag();
}

HarmonyInfo::HarmonyInfo(const HarmonyInfo& h)
{
    m_id = h.m_id;
    m_bassTpc = h.m_bassTpc;
    m_rootTpc = h.m_rootTpc;
    m_textName = h.m_textName;
    m_score = h.m_score;
    m_parsedChord = h.m_parsedChord ? new ParsedChord(*h.m_parsedChord) : 0;
}

HarmonyInfo::~HarmonyInfo()
{
    if (m_parsedChord) {
        delete m_parsedChord;
    }
}
}
