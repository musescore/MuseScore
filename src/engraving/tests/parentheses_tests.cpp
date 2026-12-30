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

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "global/io/file.h"

#include "engraving/compat/engravingcompat.h"
#include "engraving/dom/accidental.h"
#include "engraving/dom/ambitus.h"
#include "engraving/dom/arpeggio.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/barline.h"
#include "engraving/dom/beam.h"
#include "engraving/dom/box.h"
#include "engraving/dom/breath.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/chordbracket.h"
#include "engraving/dom/clef.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/expression.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/fermata.h"
#include "engraving/dom/fingering.h"
#include "engraving/dom/fret.h"
#include "engraving/dom/glissando.h"
#include "engraving/dom/gradualtempochange.h"
#include "engraving/dom/guitarbend.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/hook.h"
#include "engraving/dom/keysig.h"
#include "engraving/dom/laissezvib.h"
#include "engraving/dom/layoutbreak.h"
#include "engraving/dom/lyrics.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/measurerepeat.h"
#include "engraving/dom/note.h"
#include "engraving/dom/notedot.h"
#include "engraving/dom/ornament.h"
#include "engraving/dom/ottava.h"
#include "engraving/dom/parenthesis.h"
#include "engraving/dom/part.h"
#include "engraving/dom/rehearsalmark.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/sig.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/stem.h"
#include "engraving/dom/symbol.h"
#include "engraving/dom/system.h"
#include "engraving/dom/systemtext.h"
#include "engraving/dom/tapping.h"
#include "engraving/dom/tempotext.h"
#include "engraving/dom/tie.h"
#include "engraving/dom/timesig.h"
#include "engraving/dom/tremolosinglechord.h"
#include "engraving/dom/tremolotwochord.h"
#include "engraving/dom/trill.h"
#include "engraving/dom/volta.h"

#include "engraving/editing/addremoveelement.h"
#include "engraving/editing/editdata.h"
#include "engraving/editing/editparentheses.h"
#include "engraving/editing/editpart.h"
#include "engraving/editing/editvoice.h"
#include "engraving/editing/paste.h"
#include "engraving/editing/transaction/transaction.h"

#include "engraving/rendering/paintoptions.h"
#include "engraving/rendering/score/layoutcontext.h"
#include "engraving/rendering/score/parenthesislayout.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

static const String PAREN_DATA(u"paren_data/");

class Engraving_ParenthesesTests : public ::testing::Test
{
protected:
    static std::unique_ptr<MasterScore> loadScore(const muse::io::path_t& filename)
    {
        return std::unique_ptr<MasterScore>(ScoreRW::readScore(PAREN_DATA + filename));
    }

    static std::unique_ptr<MasterScore> readXmlScore(const std::string& xml, const String& fileName)
    {
        muse::ByteArray data(xml.data(), xml.size());
        if (!muse::io::File::writeFile(fileName, data)) {
            return nullptr;
        }
        std::unique_ptr<MasterScore> score(ScoreRW::readScore(fileName, /*isAbsolutePath*/ true));
        muse::io::File::remove(fileName);
        return score;
    }

    static std::string makeScoreXml(const std::string& partsAndStavesXml, const char* version = "4.80")
    {
        return std::string("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<museScore version=\"")
               + version + "\">\n  <Score>\n    <Division>480</Division>\n"
               + partsAndStavesXml
               + "\n  </Score>\n</museScore>\n";
    }

    static std::string makeSingleStaffXml(const std::string& staffMeasuresXml, const char* version = "4.80")
    {
        return makeScoreXml(
            "    <Part id=\"1\">\n"
            "      <Staff id=\"1\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>\n"
            "      <Instrument id=\"piano\"/>\n"
            "    </Part>\n"
            "    <Staff id=\"1\">\n" + staffMeasuresXml + "\n    </Staff>",
            version);
    }

    static std::string makePianoXml(const std::string& rhMeasuresXml, const std::string& lhMeasuresXml, const char* version = "4.80")
    {
        return makeScoreXml(
            "    <Part id=\"1\">\n"
            "      <Staff id=\"1\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>\n"
            "      <Staff id=\"2\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType><defaultClef>F</defaultClef></Staff>\n"
            "      <Instrument id=\"piano\"/>\n"
            "    </Part>\n"
            "    <Staff id=\"1\">\n" + rhMeasuresXml + "\n    </Staff>\n"
                                                       "    <Staff id=\"2\">\n" + lhMeasuresXml + "\n    </Staff>",
            version);
    }

    template<typename Fn>
    static void inTx(Score* score, Fn&& fn)
    {
        score->transactionManager()->transaction(TranslatableString::untranslatable("Parentheses test"), std::forward<Fn>(fn));
    }

    static void toggleNotes(MasterScore* score, const std::vector<Note*>& notes,
                            std::optional<ParenthesisStyle> style = std::nullopt)
    {
        std::vector<EngravingItem*> items(notes.begin(), notes.end());
        score->deselectAll();
        score->select(items, SelectType::ADD);
        inTx(score, [&](Transaction& tx) {
            EditParentheses::toggleParentheses(tx, score, style);
        });
    }

    static std::unique_ptr<Parenthesis> makePrototype(Score* score, ParenthesesMode mode,
                                                      ElementType targetType = ElementType::INVALID,
                                                      ParenthesisStyle style = ParenthesisStyle::PARENTHESIS)
    {
        std::unique_ptr<Parenthesis> proto(Factory::createParenthesis(score->dummy()));
        proto->setDirection(mode == ParenthesesMode::RIGHT ? DirectionH::RIGHT : DirectionH::LEFT);
        proto->setSyncPair(mode == ParenthesesMode::BOTH);
        proto->setPaletteMode(mode);
        proto->setPaletteTargetType(targetType);
        proto->setParenthesisStyle(style);
        return proto;
    }

    static std::pair<std::unique_ptr<MasterScore>, std::string> saveAndReload(MasterScore* score, const String& tmpFile)
    {
        if (!ScoreRW::saveScore(score, tmpFile)) {
            return std::make_pair(std::unique_ptr<MasterScore>(), std::string());
        }
        muse::ByteArray bytes;
        muse::io::File::readFile(tmpFile, bytes);
        std::unique_ptr<MasterScore> reloaded(ScoreRW::readScore(tmpFile, /*isAbsolutePath*/ true));
        muse::io::File::remove(tmpFile);
        return { std::move(reloaded), std::string(bytes.constChar(), bytes.size()) };
    }

    static size_t countXmlOccurrences(const std::string& xml, const std::string& needle)
    {
        size_t count = 0;
        for (size_t pos = 0; (pos = xml.find(needle, pos)) != std::string::npos; pos += needle.size()) {
            ++count;
        }
        return count;
    }

    static size_t countChordNoteParenGroups(const Chord* chord)
    {
        std::set<const ParenthesisGroup*> groups;
        for (const Note* note : chord->notes()) {
            if (const ParenthesisGroup* group = note->elementParenthesisGroup()) {
                groups.insert(group);
            }
        }
        return groups.size();
    }

    static std::pair<const Parenthesis*, const Parenthesis*> hostParens(const EngravingItem* host)
    {
        if (const ParenthesisGroup* grp = host->elementParenthesisGroup()) {
            return { grp->leftParen(), grp->rightParen() };
        }
        return { host->leftParen(), host->rightParen() };
    }

    static void expectCenteredSmuflGrips(const Parenthesis* paren)
    {
        EditData ed;
        const std::vector<PointF> grips = paren->gripsPositions(ed);
        ASSERT_EQ(grips.size(), 3u);
        const RectF bbox = paren->ldata()->bbox();
        const PointF pp = paren->pagePos();
        EXPECT_NEAR(grips[0].x(), pp.x() + bbox.center().x(), 1e-4);
        EXPECT_NEAR(grips[0].y(), pp.y() + bbox.top(), 1e-4);
        EXPECT_NEAR(grips[1].x(), pp.x() + bbox.center().x(), 1e-4);
        EXPECT_NEAR(grips[1].y(), pp.y() + bbox.bottom(), 1e-4);
        EXPECT_NEAR(grips[2].x(), pp.x() + bbox.center().x(), 1e-4);
        EXPECT_NEAR(grips[2].y(), pp.y() + bbox.center().y(), 1e-4);
    }
};

TEST_F(Engraving_ParenthesesTests, elementEnablementCategoryStyleAndSmuflMatrix)
{
    std::unique_ptr<MasterScore> score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    auto checkTypes = [&](Sid categorySid, bool supportsOuterSmufl, std::initializer_list<ElementType> types) {
        for (ElementType type : types) {
            std::unique_ptr<EngravingItem> item(Factory::createItem(type, score->dummy()));
            ASSERT_TRUE(item) << static_cast<int>(type);
            EXPECT_TRUE(EditParentheses::canHaveParentheses(item.get())) << item->typeName();

            std::unique_ptr<Parenthesis> probe(Factory::createParenthesis(item.get()));
            EXPECT_EQ(probe->getPropertyStyle(Pid::PARENTHESIS_STYLE), categorySid) << item->typeName();
            EXPECT_EQ(probe->supportsSmuflSymbol(), supportsOuterSmufl) << item->typeName();
        }
    };

    checkTypes(Sid::parenthesisStyleNotesAndRests, false, {
        ElementType::NOTE, ElementType::REST, ElementType::STEM, ElementType::NOTEDOT
    });
    checkTypes(Sid::parenthesisStyleAccidentals, true, { ElementType::ACCIDENTAL });
    checkTypes(Sid::parenthesisStyleArticulations, false, { ElementType::FERMATA, ElementType::BREATH });
    checkTypes(Sid::parenthesisStyleDynamics, false, { ElementType::DYNAMIC });
    checkTypes(Sid::parenthesisStyleTempoAndExpression, false, {
        ElementType::TEMPO_TEXT, ElementType::EXPRESSION, ElementType::TRIPLET_FEEL, ElementType::GRADUAL_TEMPO_CHANGE
    });
    checkTypes(Sid::parenthesisStyleClefsSignaturesAndBarlines, false, {
        ElementType::CLEF, ElementType::KEYSIG, ElementType::TIMESIG, ElementType::BAR_LINE
    });
    checkTypes(Sid::parenthesisStyleChordSymbolsAndFretboards, true, { ElementType::HARMONY });
    checkTypes(Sid::parenthesisStyleChordSymbolsAndFretboards, false, { ElementType::FRET_DIAGRAM });
    checkTypes(Sid::parenthesisStyleLinesAndSlurs, false, {
        ElementType::TUPLET, ElementType::ARPEGGIO, ElementType::CHORD_BRACKET, ElementType::HAIRPIN, ElementType::PEDAL,
        ElementType::OTTAVA, ElementType::VOLTA, ElementType::TEXTLINE, ElementType::TRILL, ElementType::VIBRATO,
        ElementType::LET_RING, ElementType::PALM_MUTE, ElementType::WHAMMY_BAR, ElementType::PICK_SCRAPE, ElementType::RASGUEADO,
        ElementType::HARMONIC_MARK, ElementType::GLISSANDO, ElementType::NOTELINE, ElementType::LYRICSLINE,
        ElementType::GUITAR_BEND, ElementType::SLUR, ElementType::TIE, ElementType::PARTIAL_TIE, ElementType::LAISSEZ_VIB
    });
    checkTypes(Sid::parenthesisStyleOther, false, {
        ElementType::STAFF_TEXT, ElementType::SYSTEM_TEXT, ElementType::REHEARSAL_MARK, ElementType::MARKER, ElementType::JUMP,
        ElementType::LYRICS, ElementType::FINGERING, ElementType::STICKING, ElementType::PLAYTECH_ANNOTATION,
        ElementType::INSTRUMENT_CHANGE, ElementType::FIGURED_BASS, ElementType::PLAY_COUNT_TEXT, ElementType::CAPO,
        ElementType::SOUND_FLAG, ElementType::STRING_TUNINGS, ElementType::HARP_DIAGRAM, ElementType::SYMBOL,
        ElementType::FSYMBOL, ElementType::AMBITUS, ElementType::CHORDLINE, ElementType::TREMOLO_SINGLECHORD,
        ElementType::BAGPIPE_EMBELLISHMENT, ElementType::MEASURE_REPEAT
    });

    std::unique_ptr<GuitarBend> probeBend(toGuitarBend(Factory::createItem(ElementType::GUITAR_BEND, score->dummy())));
    std::unique_ptr<GuitarBendHold> probeHold(new GuitarBendHold(probeBend.get()));
    EXPECT_TRUE(EditParentheses::canHaveParentheses(probeHold.get()));
    EXPECT_EQ(std::unique_ptr<Parenthesis>(Factory::createParenthesis(probeHold.get()))->getPropertyStyle(Pid::PARENTHESIS_STYLE),
              Sid::parenthesisStyleLinesAndSlurs);

    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    Chord* chord = m1 ? m1->findChord(Fraction(0, 1), 0) : nullptr;
    ASSERT_TRUE(m1 && m2 && chord);

    for (ElementType articType : { ElementType::ARTICULATION, ElementType::ORNAMENT, ElementType::TAPPING }) {
        std::unique_ptr<Articulation> detached(toArticulation(Factory::createItem(articType, score->dummy())));
        EXPECT_FALSE(EditParentheses::canHaveParentheses(detached.get()));

        Articulation* attached = toArticulation(Factory::createItem(articType, chord));
        if (attached->isTapping()) {
            toTapping(attached)->setHand(TappingHand::RIGHT);
        } else if (attached->isOrnament()) {
            attached->setSymId(SymId::ornamentTurn);
        } else {
            attached->setSymId(SymId::articAccentAbove);
        }
        attached->setTrack(chord->track());
        chord->add(attached);
        EXPECT_TRUE(EditParentheses::canHaveParentheses(attached));
        std::unique_ptr<Parenthesis> probe(Factory::createParenthesis(attached));
        EXPECT_EQ(probe->getPropertyStyle(Pid::PARENTHESIS_STYLE), Sid::parenthesisStyleArticulations);
        EXPECT_FALSE(probe->supportsSmuflSymbol());
    }

    TimeSig* ts = toTimeSig(m1->first(SegmentType::TimeSig)->element(0));
    ASSERT_TRUE(ts);
    ts->setNumeratorString(u"(3+2)");
    ASSERT_EQ(ts->internalParentheses()->size(), 2u);
    EXPECT_TRUE(ts->internalParentheses()->items()[0].paren->supportsSmuflSymbol());

    Segment* seg1 = m1->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    Segment* seg2 = m2->findSegment(SegmentType::ChordRest, m2->tick());
    ASSERT_TRUE(seg1 && seg2);

    Harmony* hStyled = Factory::createHarmony(seg1);
    hStyled->setTrack(0);
    hStyled->setHarmony(u"C7(b9)");
    seg1->add(hStyled);
    ASSERT_EQ(hStyled->internalParentheses()->size(), 2u);
    EXPECT_TRUE(hStyled->internalParentheses()->items()[0].paren->supportsSmuflSymbol());

    for (ElementType excludedType : {
        ElementType::MMREST, ElementType::TEXT, ElementType::INSTRUMENT_NAME,
        ElementType::MEASURE_NUMBER, ElementType::MMREST_RANGE, ElementType::STAVE_SHARING_LABEL
    }) {
        std::unique_ptr<EngravingItem> item(Factory::createItem(excludedType, score->dummy()));
        ASSERT_TRUE(item);
        EXPECT_FALSE(EditParentheses::canHaveParentheses(item.get())) << item->typeName();
    }

    std::unique_ptr<Rest> gapRest(Factory::createRest(score->dummy()));
    gapRest->setGap(true);
    EXPECT_FALSE(EditParentheses::canHaveParentheses(gapRest.get()));

    std::unique_ptr<Trill> trill(Factory::createTrill(score->dummy()));
    if (trill->ornament()) {
        EXPECT_FALSE(EditParentheses::canHaveParentheses(trill->ornament()));
    }

    Harmony* hUnstyled = Factory::createHarmony(seg2);
    hUnstyled->setTrack(0);
    hUnstyled->setHarmony(u"Em");
    seg2->add(hUnstyled);

    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { hStyled, hUnstyled });
        hUnstyled->leftParen()->undoChangeProperty(Pid::PARENTHESIS_STYLE, ParenthesisStyle::PARENTHESIS, PropertyFlags::UNSTYLED);
    });
    score->style().set(Sid::parenthesisStyleChordSymbolsAndFretboards, ParenthesisStyle::BRACKET);
    score->styleChanged();
    EXPECT_EQ(hStyled->leftParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);
    EXPECT_EQ(hStyled->rightParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);
    EXPECT_EQ(hUnstyled->leftParen()->parenthesisStyle(), ParenthesisStyle::PARENTHESIS);
    EXPECT_EQ(hUnstyled->rightParen()->parenthesisStyle(), ParenthesisStyle::PARENTHESIS);
}

TEST_F(Engraving_ParenthesesTests, noteAndChordGroupEditingAndSplitting)
{
    std::unique_ptr<MasterScore> score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    Chord* singleChord = m1 ? m1->findChord(Fraction(0, 1), 0) : nullptr;
    Chord* multiChord = m2 ? m2->findChord(Fraction(1, 1), 0) : nullptr;
    ASSERT_TRUE(singleChord && !singleChord->notes().empty() && multiChord && multiChord->notes().size() >= 5u);

    // 1) Single-note toggle + Undo
    Note* singleNote = singleChord->notes().front();
    toggleNotes(score.get(), { singleNote });
    EXPECT_EQ(countChordNoteParenGroups(singleChord), 1u);
    EXPECT_TRUE(singleNote->elementParenthesisGroup());
    score->undoRedo(true, nullptr);
    EXPECT_EQ(countChordNoteParenGroups(singleChord), 0u);

    // 2) Multi-note chord toggle, middle-note split + Undo, and bottom-notes removal
    const std::vector<Note*>& notes = multiChord->notes();
    toggleNotes(score.get(), notes);
    EXPECT_EQ(countChordNoteParenGroups(multiChord), 1u);

    toggleNotes(score.get(), { notes[2] });
    EXPECT_EQ(countChordNoteParenGroups(multiChord), 2u);
    EXPECT_FALSE(notes[2]->elementParenthesisGroup());
    EXPECT_EQ(notes[0]->elementParenthesisGroup(), notes[1]->elementParenthesisGroup());
    EXPECT_EQ(notes[3]->elementParenthesisGroup(), notes[4]->elementParenthesisGroup());
    EXPECT_NE(notes[0]->elementParenthesisGroup(), notes[4]->elementParenthesisGroup());

    score->undoRedo(true, nullptr);
    EXPECT_EQ(countChordNoteParenGroups(multiChord), 1u);

    score->deselectAll();
    score->select(std::vector<EngravingItem*> { notes[notes.size() - 2], notes[notes.size() - 1] }, SelectType::ADD);
    inTx(score.get(), [&](Transaction& tx) { EditParentheses::removeParenthesesFromNotes(tx, score.get()); });
    EXPECT_FALSE(notes[notes.size() - 2]->elementParenthesisGroup() || notes[notes.size() - 1]->elementParenthesisGroup());
    EXPECT_TRUE(notes.front()->elementParenthesisGroup());

    // 3) Articulation group middle split + multi-cycle Undo/Redo preserving properties
    std::vector<Articulation*> artics;
    for (SymId sym : { SymId::articStaccatoAbove, SymId::articTenutoAbove, SymId::articAccentAbove }) {
        Articulation* a = Factory::createArticulation(singleChord);
        a->setSymId(sym);
        a->setAnchor(ArticulationAnchor::TOP);
        a->setTrack(singleChord->track());
        singleChord->add(a);
        artics.push_back(a);
    }

    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { artics[0], artics[1], artics[2] }, ParenthesisStyle::BRACKET);
        singleChord->findParenthesisGroupForItem(artics[0])->leftParen()->undoChangeProperty(Pid::PARENTHESIS_TOP_EXTENSION, 0.35_sp);
    });
    inTx(score.get(), [&](Transaction& tx) { EditParentheses::removeParenthesesFromItems(tx, { artics[1] }); });

    for (int cycle = 0; cycle < 2; ++cycle) {
        ASSERT_EQ(singleChord->parenthesisGroups()->size(), 2u);
        const ParenthesisGroup* g0 = singleChord->findParenthesisGroupForItem(artics[0]);
        const ParenthesisGroup* g2 = singleChord->findParenthesisGroupForItem(artics[2]);
        ASSERT_TRUE(g0 && g2 && g0 != g2 && !singleChord->findParenthesisGroupForItem(artics[1]));
        EXPECT_EQ(g0->leftParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);
        EXPECT_EQ(g2->leftParen()->topExtension(), 0.35_sp);

        score->undoRedo(true, nullptr);
        ASSERT_EQ(singleChord->parenthesisGroups()->size(), 1u);
        EXPECT_EQ(singleChord->parenthesisGroups()->front()->size(), 3u);

        score->undoRedo(false, nullptr);
    }
}

TEST_F(Engraving_ParenthesesTests, linkedStaffGroupSyncUnlinkAndCloning)
{
    std::unique_ptr<MasterScore> score = loadScore("linked_staff.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    Chord* singleStd = m1 ? m1->findChord(Fraction(0, 1), 0) : nullptr;
    Chord* singleTab = m1 ? m1->findChord(Fraction(0, 1), 4) : nullptr;
    Chord* multiStd = m2 ? m2->findChord(Fraction(1, 1), 0) : nullptr;
    Chord* multiTab = m2 ? m2->findChord(Fraction(1, 1), 4) : nullptr;
    ASSERT_TRUE(singleStd && singleTab && multiStd && multiTab && multiStd->notes().size() >= 5u);

    // 1) Linked single-note & multi-note toggle, middle split, and Undo across standard + TAB staves
    toggleNotes(score.get(), { singleStd->notes().front() });
    ASSERT_TRUE(singleStd->notes().front()->elementParenthesisGroup() && singleTab->notes().front()->elementParenthesisGroup());
    EXPECT_TRUE(singleStd->notes().front()->elementParenthesisGroup()->leftParen()->isLinked(
                    singleTab->notes().front()->elementParenthesisGroup()->leftParen()));

    toggleNotes(score.get(), multiStd->notes());
    EXPECT_EQ(countChordNoteParenGroups(multiStd), 1u);
    EXPECT_EQ(countChordNoteParenGroups(multiTab), 1u);

    toggleNotes(score.get(), { multiStd->notes()[2] });
    EXPECT_EQ(countChordNoteParenGroups(multiStd), 2u);
    EXPECT_EQ(countChordNoteParenGroups(multiTab), 2u);
    EXPECT_FALSE(multiTab->notes()[2]->elementParenthesisGroup());

    score->undoRedo(true, nullptr);
    EXPECT_EQ(countChordNoteParenGroups(multiStd), 1u);
    EXPECT_EQ(countChordNoteParenGroups(multiTab), 1u);

    // 2) Linked articulation group, isolated single-side removal sync, Chord::clone / Measure::clone track preservation, and undoUnlink
    Articulation* articStd = Factory::createArticulation(singleStd);
    articStd->setSymId(SymId::articAccentAbove);
    articStd->setTrack(singleStd->track());
    inTx(score.get(), [&](Transaction&) {
        score->undoAddElement(articStd, /*addToLinkedStaves*/ true);
    });
    Articulation* articTab = toArticulation(articStd->findLinkedInStaff(singleTab->staff()));
    ASSERT_TRUE(articTab);

    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { articStd }, ParenthesisStyle::BRACKET);
    });
    const ParenthesisGroup* grpStd = singleStd->findParenthesisGroupForItem(articStd);
    const ParenthesisGroup* grpTab = singleTab->findParenthesisGroupForItem(articTab);
    ASSERT_TRUE(grpStd && grpTab);
    EXPECT_EQ(grpTab->leftParen()->track(), singleTab->track());
    EXPECT_EQ(grpTab->leftParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);

    // Chord::clone & Measure::clone preserve track and remap group member pointers
    std::unique_ptr<Chord> clonedChord(toChord(singleTab->clone()));
    ASSERT_EQ(clonedChord->parenthesisGroups()->size(), 1u);
    EXPECT_EQ(clonedChord->parenthesisGroups()->front()->leftParen()->track(), singleTab->track());

    std::unique_ptr<Measure> clonedMeasure(toMeasure(m1->clone()));
    Chord* clonedTabChord = clonedMeasure->findChord(Fraction(0, 1), 4);
    ASSERT_TRUE(clonedTabChord && !clonedTabChord->notes().empty());
    const ParenthesisGroup* clonedNoteGrp = clonedMeasure->findParenthesisGroupForItem(clonedTabChord->notes().front());
    ASSERT_TRUE(clonedNoteGrp && clonedNoteGrp->leftParen());
    EXPECT_EQ(clonedNoteGrp->leftParen()->track(), singleTab->track());

    // Isolated single-side delete propagates to linked staff; Undo restores both
    score->select(grpStd->leftParen());
    score->selection().setParenthesisIsolated(grpStd->leftParen(), true);
    inTx(score.get(), [&](Transaction&) {
        score->deleteItem(grpStd->leftParen());
    });
    EXPECT_FALSE(grpStd->leftParen() || grpTab->leftParen());
    EXPECT_TRUE(grpStd->rightParen() && grpTab->rightParen());
    score->undoRedo(true, nullptr);
    ASSERT_TRUE(grpStd->leftParen() && grpTab->leftParen());

    // Unlinking detaches parenthesis links
    inTx(score.get(), [&](Transaction&) {
        singleTab->undoUnlink();
    });
    EXPECT_FALSE(grpStd->leftParen()->isLinked(grpTab->leftParen()));
    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::removeParenthesesFromItems(tx, { articStd });
    });
    EXPECT_TRUE(singleStd->parenthesisGroups()->empty());
    EXPECT_EQ(singleTab->parenthesisGroups()->size(), 1u);
}

TEST_F(Engraving_ParenthesesTests, crossVoiceCrossStaffAndRestParentheses)
{
    const std::string xml = makeScoreXml(
        "<Part id=\"1\">"
        "<Staff id=\"1\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>"
        "<Staff id=\"2\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType><defaultClef>F</defaultClef></Staff>"
        "<Instrument id=\"piano\"/></Part>"
        "<Part id=\"2\"><Staff id=\"3\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>"
        "<Instrument id=\"violin\"/></Part>"
        "<Staff id=\"1\">"
        "<Measure><voice><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><dots>1</dots><durationType>half</durationType><Note><pitch>72</pitch><tpc>14</tpc></Note></Chord>"
        "<Rest><durationType>quarter</durationType></Rest></voice>"
        "<voice><Chord><durationType>16th</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
        "<Rest><durationType>16th</durationType></Rest><Rest><durationType>eighth</durationType></Rest>"
        "<Rest><durationType>quarter</durationType></Rest><Rest><durationType>half</durationType></Rest></voice></Measure>"
        "<Measure><voice><Rest><durationType>measure</durationType><duration>4/4</duration></Rest></voice></Measure>"
        "<Measure><voice><Rest><durationType>whole</durationType></Rest></voice>"
        "<voice><Chord><durationType>whole</durationType><Note><pitch>76</pitch><tpc>18</tpc></Note></Chord></voice></Measure>"
        "</Staff>"
        "<Staff id=\"2\">"
        "<Measure><voice><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><durationType>quarter</durationType><Note><pitch>48</pitch><tpc>14</tpc></Note></Chord>"
        "<Rest><durationType>quarter</durationType></Rest><Rest><durationType>half</durationType></Rest></voice></Measure>"
        "<Measure><voice><Rest><durationType>measure</durationType><duration>4/4</duration></Rest></voice></Measure>"
        "<Measure><voice><Rest><durationType>measure</durationType><duration>4/4</duration></Rest></voice></Measure>"
        "</Staff>"
        "<Staff id=\"3\">"
        "<Measure><voice><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><durationType>quarter</durationType><Note><pitch>67</pitch><tpc>15</tpc></Note></Chord>"
        "<Rest><durationType>quarter</durationType></Rest><Rest><durationType>half</durationType></Rest></voice></Measure>"
        "<Measure><voice><Rest><durationType>measure</durationType><duration>4/4</duration></Rest></voice></Measure>"
        "<Measure><voice><Rest><durationType>measure</durationType><duration>4/4</duration></Rest></voice></Measure>"
        "</Staff>");

    std::unique_ptr<MasterScore> score = readXmlScore(xml, u"cross_staff_rests.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    Measure* m3 = m2 ? m2->nextMeasure() : nullptr;
    ASSERT_TRUE(m1 && m2 && m3);

    Note* nV1 = m1->findChord(Fraction(0, 1), 0)->notes().front();
    Note* nV2 = m1->findChord(Fraction(0, 1), 1)->notes().front();
    Note* nS1 = m1->findChord(Fraction(0, 1), 4)->notes().front();
    Note* nP2 = m1->findChord(Fraction(0, 1), 8)->notes().front();
    Rest* fullRest = toRest(m2->first(SegmentType::ChordRest)->element(0));
    Rest* shiftedRest = toRest(m3->first(SegmentType::ChordRest)->element(0));

    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { nV1, nV2, nS1, nP2 });
        EditParentheses::addParenthesesToItems(tx, { fullRest });
        EditParentheses::addParenthesesToItems(tx, { shiftedRest });
    });
    score->doLayout();

    const ParenthesisGroup* pianoGrp = nV1->elementParenthesisGroup();
    const ParenthesisGroup* violinGrp = nP2->elementParenthesisGroup();
    ASSERT_TRUE(pianoGrp && violinGrp && pianoGrp != violinGrp);
    EXPECT_EQ(pianoGrp->size(), 3u);
    EXPECT_EQ(violinGrp->size(), 1u);

    const RectF topHead = nV1->ldata()->bbox().translated(nV1->pagePos());
    const RectF botHead = nS1->ldata()->bbox().translated(nS1->pagePos());
    EXPECT_NEAR(pianoGrp->leftParen()->ldata()->height(),
                (botHead.bottom() - topHead.top()) + 0.4 * pianoGrp->leftParen()->spatium(),
                0.35 * pianoGrp->leftParen()->spatium());
    EXPECT_GT(pianoGrp->rightParen()->ldata()->bbox().translated(pianoGrp->rightParen()->pagePos()).right(),
              nV1->dots().front()->ldata()->bbox().translated(nV1->dots().front()->pagePos()).right());
    EXPECT_LT(pianoGrp->leftParen()->ldata()->bbox().translated(pianoGrp->leftParen()->pagePos()).right(),
              std::min(topHead.left(), botHead.left()));

    const ParenthesisGroup* fullGrp = fullRest->elementParenthesisGroup();
    const RectF fullBox = fullRest->ldata()->bbox().translated(fullRest->pagePos());
    const RectF fLBox = fullGrp->leftParen()->ldata()->bbox().translated(fullGrp->leftParen()->pagePos());
    const RectF fRBox = fullGrp->rightParen()->ldata()->bbox().translated(fullGrp->rightParen()->pagePos());
    EXPECT_NEAR(fullBox.left() - fLBox.right(), fRBox.left() - fullBox.right(), 0.25 * fullRest->spatium());

    const ParenthesisGroup* shiftGrp = shiftedRest->elementParenthesisGroup();
    EXPECT_EQ(shiftedRest->ldata()->sym, SymId::restWholeLegerLine);
    const RectF shiftBox = shiftedRest->ldata()->bbox().translated(shiftedRest->pagePos());
    EXPECT_LT(shiftGrp->leftParen()->ldata()->bbox().translated(shiftGrp->leftParen()->pagePos()).right(), shiftBox.left());
    EXPECT_GT(shiftGrp->rightParen()->ldata()->bbox().translated(shiftGrp->rightParen()->pagePos()).left(), shiftBox.right());
}

TEST_F(Engraving_ParenthesesTests, groupAutoSplitOnTickDivergenceAndUndo)
{
    const std::string xml = makeSingleStaffXml(
        "      <Measure>\n"
        "        <voice>\n"
        "          <TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>\n"
        "          <Chord><durationType>quarter</durationType>\n"
        "            <Note><pitch>72</pitch><tpc>14</tpc></Note><Note><pitch>76</pitch><tpc>18</tpc></Note>\n"
        "          </Chord>\n"
        "          <Rest><durationType>quarter</durationType></Rest><Rest><durationType>half</durationType></Rest>\n"
        "        </voice>\n"
        "        <voice>\n"
        "          <Chord><durationType>quarter</durationType><Note><pitch>60</pitch><tpc>14</tpc></Note></Chord>\n"
        "          <Rest><durationType>quarter</durationType></Rest><Rest><durationType>half</durationType></Rest>\n"
        "        </voice>\n"
        "      </Measure>");

    std::unique_ptr<MasterScore> score = readXmlScore(xml, u"auto_split.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Chord* chV1 = m1->findChord(Fraction(0, 1), 0);
    Chord* chV2 = m1->findChord(Fraction(0, 1), 1);
    Segment* seg0 = m1->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    Segment* segQ = m1->findSegment(SegmentType::ChordRest, Fraction(1, 4));
    ASSERT_TRUE(chV1 && chV2 && seg0 && segQ);
    Rest* restV2 = toRest(segQ->element(1));
    Note* nV1Low = chV1->notes()[0];
    Note* nV1High = chV1->notes()[1];
    Note* nV2 = chV2->notes().front();

    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { nV1Low, nV1High, nV2 }, ParenthesisStyle::BRACKET);
        const ParenthesisGroup* grp = nV1Low->elementParenthesisGroup();
        grp->leftParen()->undoChangeProperty(Pid::PARENTHESIS_TOP_EXTENSION, 0.3_sp);
        grp->leftParen()->undoChangeProperty(Pid::PARENTHESIS_BRACKET_LINE_WIDTH, 0.14_sp, PropertyFlags::UNSTYLED);
        EditParentheses::setParenthesisSyncPair({ grp->leftParen() }, false);
    });

    inTx(score.get(), [&](Transaction&) {
        score->undo(new RemoveElement(restV2));
        score->undo(new ChangeParent(chV2, segQ, 0));
        Rest* newRest0 = Factory::createRest(seg0, TDuration(DurationType::V_QUARTER));
        newRest0->setTrack(1);
        score->undo(new AddElement(newRest0));
        m1->triggerLayout();
    });

    const ParenthesisGroup* gV1 = nV1Low->elementParenthesisGroup();
    const ParenthesisGroup* gV2 = nV2->elementParenthesisGroup();
    ASSERT_TRUE(gV1 && gV2 && gV1 != gV2);
    EXPECT_EQ(gV1->size(), 2u);
    EXPECT_EQ(gV2->size(), 1u);
    for (const ParenthesisGroup* grp : { gV1, gV2 }) {
        EXPECT_EQ(grp->leftParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);
        EXPECT_EQ(grp->leftParen()->topExtension(), 0.3_sp);
        EXPECT_EQ(grp->leftParen()->bracketLineWidth(), 0.14_sp);
        EXPECT_EQ(grp->leftParen()->propertyFlags(Pid::PARENTHESIS_BRACKET_LINE_WIDTH), PropertyFlags::UNSTYLED);
        EXPECT_FALSE(grp->leftParen()->syncPair() || grp->rightParen()->syncPair());
    }

    score->undoRedo(true, nullptr);
    ASSERT_TRUE(nV1Low->elementParenthesisGroup());
    EXPECT_EQ(nV1Low->elementParenthesisGroup(), nV2->elementParenthesisGroup());
    EXPECT_EQ(nV1Low->elementParenthesisGroup()->size(), 3u);

    score->undoRedo(false, nullptr);
    EXPECT_NE(nV1Low->elementParenthesisGroup(), nV2->elementParenthesisGroup());
    score->undoRedo(true, nullptr);

    inTx(score.get(), [&](Transaction&) { score->undoRemoveElement(nV1High); });
    EXPECT_EQ(nV1Low->elementParenthesisGroup()->size(), 2u);
    inTx(score.get(), [&](Transaction&) { score->deleteItem(nV1Low); });
    EXPECT_EQ(nV2->elementParenthesisGroup()->size(), 1u);
    inTx(score.get(), [&](Transaction&) { score->deleteItem(nV2); });
    EXPECT_TRUE(m1->parenthesisGroups()->empty());
}

TEST_F(Engraving_ParenthesesTests, lifecycleDeletionSingleSideAndDummySafety)
{
    std::unique_ptr<MasterScore> score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Segment* seg = m1 ? m1->findSegment(SegmentType::ChordRest, Fraction(0, 1)) : nullptr;
    Chord* chord = m1 ? m1->findChord(Fraction(0, 1), 0) : nullptr;
    ASSERT_TRUE(seg && chord && !chord->notes().empty());

    // 1) Direct host (Harmony): synced deleteItem vs unsynced single-side deleteItem + Undo
    Harmony* harmony = Factory::createHarmony(seg);
    harmony->setTrack(0);
    harmony->setHarmony(u"Cmaj7");
    seg->add(harmony);
    inTx(score.get(), [&](Transaction& tx) { EditParentheses::addParenthesesToItems(tx, { harmony }); });
    inTx(score.get(), [&](Transaction&) { score->deleteItem(harmony->leftParen()); });
    EXPECT_FALSE(harmony->leftParen() || harmony->rightParen());
    score->undoRedo(true, nullptr);
    ASSERT_TRUE(harmony->leftParen() && harmony->rightParen());

    inTx(score.get(), [&](Transaction&) {
        harmony->leftParen()->undoChangeProperty(Pid::PARENTHESIS_SYNC_PAIR, false);
        score->deleteItem(harmony->leftParen());
    });
    EXPECT_FALSE(harmony->leftParen());
    ASSERT_TRUE(harmony->rightParen());
    EXPECT_FALSE(harmony->rightParen()->syncPair());

    // 2) Measure-owned Note group & Chord-owned Articulation group: synced undoRemoveElement, isolated single-side, and last-paren dissolution
    Note* note = chord->notes().front();
    toggleNotes(score.get(), { note });
    EXPECT_EQ(note->elementParenthesisGroup()->leftParen()->targetItem(), note);

    inTx(score.get(), [&](Transaction&) { score->undoRemoveElement(note->elementParenthesisGroup()->leftParen()); });
    EXPECT_FALSE(note->elementParenthesisGroup());
    score->undoRedo(true, nullptr);
    ASSERT_TRUE(note->elementParenthesisGroup());

    Parenthesis* noteLeft = note->elementParenthesisGroup()->leftParen();
    score->select(noteLeft);
    score->selection().setParenthesisIsolated(noteLeft, true);
    inTx(score.get(), [&](Transaction&) { score->undoRemoveElement(noteLeft); });
    ASSERT_TRUE(note->elementParenthesisGroup());
    EXPECT_FALSE(note->elementParenthesisGroup()->leftParen());
    ASSERT_TRUE(note->elementParenthesisGroup()->rightParen());
    EXPECT_FALSE(note->elementParenthesisGroup()->rightParen()->syncPair());

    inTx(score.get(), [&](Transaction&) { score->deleteItem(note->elementParenthesisGroup()->rightParen()); });
    EXPECT_FALSE(note->elementParenthesisGroup());
    score->undoRedo(true, nullptr);
    ASSERT_TRUE(note->elementParenthesisGroup() && note->elementParenthesisGroup()->rightParen());

    // 3) Multi-element articulation group shrinks on member removal and parks generated parens on score->dummy()
    std::vector<Articulation*> artics;
    for (SymId sym : { SymId::articStaccatoAbove, SymId::articTenutoAbove }) {
        Articulation* a = Factory::createArticulation(chord);
        a->setSymId(sym);
        a->setAnchor(ArticulationAnchor::TOP);
        a->setTrack(chord->track());
        chord->add(a);
        artics.push_back(a);
    }
    inTx(score.get(), [&](Transaction& tx) { EditParentheses::addParenthesesToItems(tx, { artics[0], artics[1] }); });
    ASSERT_EQ(chord->parenthesisGroups()->front()->size(), 2u);

    inTx(score.get(), [&](Transaction&) { score->undoRemoveElement(artics[0]); });
    ASSERT_EQ(chord->parenthesisGroups()->front()->size(), 1u);
    inTx(score.get(), [&](Transaction&) { score->undoRemoveElement(artics[1]); });
    EXPECT_TRUE(chord->parenthesisGroups()->empty());
    score->undoRedo(true, nullptr);
    score->undoRedo(true, nullptr);
    ASSERT_EQ(chord->parenthesisGroups()->front()->size(), 2u);
    inTx(score.get(), [&](Transaction&) { score->undoRemoveElement(chord->parenthesisGroups()->front()->leftParen()); });
    EXPECT_TRUE(chord->parenthesisGroups()->empty());

    EditParentheses::addParenthesisGroup(chord, { artics[0] }, /*addToLinked*/ false, /*generated*/ true);
    Parenthesis* genLeft = chord->parenthesisGroups()->front()->leftParen();
    Parenthesis* genRight = chord->parenthesisGroups()->front()->rightParen();
    EditParentheses::removeSingleGroupParenthesis(chord, genLeft, /*removeFromLinked*/ false);
    EXPECT_EQ(genLeft->parent(), score->dummy());
    EditParentheses::removeElementsFromParenthesisGroup(chord, { artics[0] }, /*removeFromLinked*/ false, /*generated*/ true);
    EXPECT_EQ(genRight->parent(), score->dummy());
    EXPECT_TRUE(chord->parenthesisGroups()->empty());
}

TEST_F(Engraving_ParenthesesTests, pairSyncIsolationResyncAndPrototypeCompletion)
{
    std::unique_ptr<MasterScore> score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    Segment* seg1 = m1 ? m1->findSegment(SegmentType::ChordRest, Fraction(0, 1)) : nullptr;
    Segment* seg2 = m2 ? m2->findSegment(SegmentType::ChordRest, m2->tick()) : nullptr;
    Chord* chord = m1 ? m1->findChord(Fraction(0, 1), 0) : nullptr;
    ASSERT_TRUE(seg1 && seg2 && chord);

    Articulation* artic = Factory::createArticulation(chord);
    artic->setSymId(SymId::articAccentAbove);
    artic->setTrack(chord->track());
    chord->add(artic);

    inTx(score.get(), [&](Transaction& tx) { EditParentheses::addParenthesesToItems(tx, { artic }); });
    const ParenthesisGroup* group = chord->findParenthesisGroupForItem(artic);
    Parenthesis* left = group->leftParen();
    Parenthesis* right = group->rightParen();

    // 1) Mirroring of synced properties vs excluded properties
    inTx(score.get(), [&](Transaction&) {
        left->undoChangeProperty(Pid::PARENTHESIS_STYLE, ParenthesisStyle::BRACKET, PropertyFlags::UNSTYLED);
        left->undoChangeProperty(Pid::PARENTHESIS_BRACKET_LINE_WIDTH, 0.18_sp, PropertyFlags::UNSTYLED);
        left->undoChangeProperty(Pid::PARENTHESIS_BRACKET_HOOK_LEN, 0.45_sp, PropertyFlags::UNSTYLED);
        left->undoChangeProperty(Pid::PARENTHESIS_TOP_EXTENSION, 0.3_sp);
        left->undoChangeProperty(Pid::COLOR, Color::RED);
        left->undoChangeProperty(Pid::OFFSET, PointF(2.0, -1.0));
        left->undoChangeProperty(Pid::EXCLUDE_FROM_OTHER_PARTS, true);
    });
    EXPECT_EQ(right->parenthesisStyle(), ParenthesisStyle::BRACKET);
    EXPECT_EQ(right->bracketLineWidth(), 0.18_sp);
    EXPECT_EQ(right->bracketHookLen(), 0.45_sp);
    EXPECT_EQ(right->topExtension(), 0.3_sp);
    EXPECT_EQ(right->color(), Color::RED);
    EXPECT_EQ(right->offset(), PointF(2.0, -1.0));
    EXPECT_FALSE(right->excludeFromOtherParts());
    EXPECT_EQ(right->direction(), DirectionH::RIGHT);

    // 2) Temporary isolation preserves syncPair until mutated, and resync adopts partner / left reference
    score->select(left);
    score->selection().setParenthesisIsolated(left, true);
    score->selection().clearParenthesisIsolation();
    EXPECT_TRUE(left->syncPair() && right->syncPair());

    score->select(left);
    score->selection().setParenthesisIsolated(left, true);
    inTx(score.get(), [&](Transaction&) { left->undoChangeProperty(Pid::PARENTHESIS_TOP_EXTENSION, 0.8_sp); });
    EXPECT_FALSE(left->syncPair() || right->syncPair());
    EXPECT_EQ(right->topExtension(), 0.3_sp);
    score->undoRedo(true, nullptr);
    EXPECT_TRUE(left->syncPair() && right->syncPair());

    inTx(score.get(), [&](Transaction&) {
        EditParentheses::setParenthesisSyncPair({ left }, false);
        left->undoChangeProperty(Pid::PARENTHESIS_STYLE, ParenthesisStyle::BRACKET, PropertyFlags::UNSTYLED);
        right->undoChangeProperty(Pid::PARENTHESIS_STYLE, ParenthesisStyle::PARENTHESIS, PropertyFlags::UNSTYLED);
    });
    inTx(score.get(), [&](Transaction&) { EditParentheses::setParenthesisSyncPair({ right }, true); });
    EXPECT_TRUE(left->syncPair() && right->syncPair());
    EXPECT_EQ(right->parenthesisStyle(), ParenthesisStyle::BRACKET);
    score->undoRedo(true, nullptr);
    inTx(score.get(), [&](Transaction&) { EditParentheses::setParenthesisSyncPair({ right, left }, true); });
    EXPECT_EQ(right->parenthesisStyle(), ParenthesisStyle::BRACKET);

    // 3) Single-sided prototype completion (matching -> synced; differing -> unsynced) & mixed selection toggle
    Harmony* h1 = Factory::createHarmony(seg1);
    h1->setTrack(0);
    h1->setHarmony(u"C");
    seg1->add(h1);
    Harmony* h2 = Factory::createHarmony(seg2);
    h2->setTrack(0);
    h2->setHarmony(u"G");
    seg2->add(h2);

    auto leftBracket = makePrototype(score.get(), ParenthesesMode::LEFT, ElementType::INVALID, ParenthesisStyle::BRACKET);
    leftBracket->setTopExtension(0.3_sp);
    auto rightBracket = makePrototype(score.get(), ParenthesesMode::RIGHT, ElementType::INVALID, ParenthesisStyle::BRACKET);
    auto leftRound = makePrototype(score.get(), ParenthesesMode::LEFT, ElementType::INVALID, ParenthesisStyle::PARENTHESIS);

    inTx(score.get(), [&](Transaction& tx) { EditParentheses::applyParenthesisToItems(tx, { h1 }, leftBracket.get()); });
    ASSERT_TRUE(h1->leftParen() && !h1->rightParen());
    inTx(score.get(), [&](Transaction& tx) { EditParentheses::applyParenthesisToItems(tx, { h1 }, rightBracket.get()); });
    ASSERT_TRUE(h1->leftParen() && h1->rightParen());
    EXPECT_TRUE(h1->leftParen()->syncPair() && h1->rightParen()->syncPair());
    EXPECT_EQ(h1->rightParen()->topExtension(), 0.3_sp);

    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::applyParenthesisToItems(tx, { h2 }, leftRound.get());
        EditParentheses::applyParenthesisToItems(tx, { h2 }, rightBracket.get());
    });
    EXPECT_FALSE(h2->leftParen()->syncPair() || h2->rightParen()->syncPair());

    inTx(score.get(), [&](Transaction& tx) { EditParentheses::removeParenthesesFromItems(tx, { h1 }); });
    score->deselectAll();
    score->select(std::vector<EngravingItem*> { h1, h2 }, SelectType::ADD);
    inTx(score.get(), [&](Transaction& tx) { EditParentheses::toggleParentheses(tx, score.get(), ParenthesisStyle::BRACKET); });
    EXPECT_EQ(h1->leftParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);
    EXPECT_EQ(h2->leftParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);
    inTx(score.get(), [&](Transaction& tx) { EditParentheses::toggleParentheses(tx, score.get(), ParenthesisStyle::BRACKET); });
    EXPECT_FALSE(h1->leftParen() || h2->leftParen());
}

TEST_F(Engraving_ParenthesesTests, vectorGeometryExtensionsClampingAndHookPos)
{
    std::unique_ptr<MasterScore> score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Chord* chord = m1 ? m1->findChord(Fraction(0, 1), 0) : nullptr;
    ASSERT_TRUE(chord && !chord->notes().empty());

    // 1) Chord note parentheses: extensions, MIN_CLAMPED_HEIGHT clamping, local & score-level overrides, HookPos roundtrip
    toggleNotes(score.get(), { chord->notes().front() });
    score->doLayout();
    const ParenthesisGroup* noteGrp = chord->notes().front()->elementParenthesisGroup();
    ASSERT_TRUE(noteGrp && noteGrp->leftParen() && noteGrp->rightParen());
    Parenthesis* nLeft = noteGrp->leftParen();
    Parenthesis* nRight = noteGrp->rightParen();

    const double scale = nLeft->spatium() * nLeft->ldata()->intrinsicMag();
    const double baseStartY = nLeft->ldata()->startY();
    const double baseHeight = nLeft->ldata()->height();
    EXPECT_NEAR(nLeft->ldata()->endPointThickness(), Parenthesis::DEFAULT_END_WIDTH.val(), 1e-6);
    EXPECT_GT(nLeft->minTopExtension().val(), -99.0);

    nLeft->setTopExtension(0.5_sp);
    nLeft->setBottomExtension(0.25_sp);
    score->doLayout();
    EXPECT_NEAR(nLeft->ldata()->startY(), baseStartY - 0.5 * scale, 1e-5);
    EXPECT_NEAR(nLeft->ldata()->height(), baseHeight + 0.75 * scale, 1e-5);

    nLeft->setTopExtension(-5.0_sp);
    nLeft->setBottomExtension(-5.0_sp);
    score->doLayout();
    EXPECT_NEAR(nLeft->ldata()->height(), Parenthesis::MIN_CLAMPED_HEIGHT.val() * scale, 1e-5);

    nLeft->setTopExtension(0.0_sp);
    nLeft->setBottomExtension(0.0_sp);
    nLeft->setProperty(Pid::PARENTHESIS_END_WIDTH, 0.09_sp);
    nLeft->setPropertyFlags(Pid::PARENTHESIS_END_WIDTH, PropertyFlags::UNSTYLED);
    score->style().set(Sid::parenthesisCurvature, 0.35);
    score->styleChanged();
    score->doLayout();
    EXPECT_TRUE(nLeft->ldata()->hasShoulderWidth && nRight->ldata()->hasShoulderWidth);
    EXPECT_NEAR(nLeft->ldata()->endPointThickness(), 0.09, 1e-6);

    const double sp = nLeft->spatium();
    const double visMidBefore = 1.5 * nLeft->ldata()->midPointThickness.value() + nLeft->ldata()->endPointThickness.value() * sp;
    inTx(score.get(), [&](Transaction&) { nLeft->undoChangeProperty(Pid::PARENTHESIS_END_WIDTH, 0.04_sp); });
    score->doLayout();
    const double visMidAfter = 1.5 * nLeft->ldata()->midPointThickness.value() + nLeft->ldata()->endPointThickness.value() * sp;
    EXPECT_NEAR(visMidBefore, visMidAfter, 1e-4);
    inTx(score.get(), [&](Transaction&) { nLeft->undoResetProperty(Pid::PARENTHESIS_END_WIDTH); });

    inTx(score.get(), [&](Transaction&) {
        nLeft->undoChangeProperty(Pid::PARENTHESIS_STYLE, ParenthesisStyle::BRACKET, PropertyFlags::UNSTYLED);
        nLeft->undoChangeProperty(Pid::BRACKET_HOOK_POS, PropertyValue::fromValue(DirectionV::UP));
    });
    score->doLayout();
    EXPECT_EQ(nRight->bracketHookPos(), DirectionV::UP);
    EXPECT_EQ(nLeft->shape().elements().size(), 2u);

    inTx(score.get(), [&](Transaction&) {
        nLeft->undoChangeProperty(Pid::BRACKET_HOOK_POS, PropertyValue::fromValue(DirectionV::DOWN));
    });
    auto [reloaded, xml] = saveAndReload(score.get(), u"hookpos_roundtrip.mscx");
    ASSERT_TRUE(reloaded);
    const ParenthesisGroup* rNoteGrp = reloaded->firstMeasure()->findChord(Fraction(0, 1), 0)->notes().front()->elementParenthesisGroup();
    ASSERT_TRUE(rNoteGrp && rNoteGrp->leftParen());
    EXPECT_EQ(rNoteGrp->leftParen()->bracketHookPos(), DirectionV::DOWN);

    // 2) Articulation: narrow-symbol centering, curvature == 0.0, degenerate bracket clamping (lineWidth > 0.5*h, hookLen == 0)
    Articulation* staccato = Factory::createArticulation(chord);
    staccato->setSymId(SymId::articStaccatoAbove);
    staccato->setAnchor(ArticulationAnchor::TOP);
    staccato->setTrack(chord->track());
    chord->add(staccato);
    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { staccato }, ParenthesisStyle::PARENTHESIS);
    });
    score->doLayout();
    Parenthesis* aLeft = chord->findParenthesisGroupForItem(staccato)->leftParen();
    Parenthesis* aRight = chord->findParenthesisGroupForItem(staccato)->rightParen();

    const RectF symBox = staccato->ldata()->bbox().translated(staccato->pos());
    const RectF rLBox = aLeft->ldata()->bbox().translated(aLeft->pos());
    const RectF rRBox = aRight->ldata()->bbox().translated(aRight->pos());
    EXPECT_NEAR(symBox.center().x() - rLBox.left(), rRBox.right() - symBox.center().x(), 0.1 * aLeft->spatium());

    for (Parenthesis* p : { aLeft, aRight }) {
        p->setProperty(Pid::PARENTHESIS_CURVATURE, 0.0);
        p->setPropertyFlags(Pid::PARENTHESIS_CURVATURE, PropertyFlags::UNSTYLED);
        p->setProperty(Pid::PARENTHESIS_MID_WIDTH, 0.02_sp);
        p->setPropertyFlags(Pid::PARENTHESIS_MID_WIDTH, PropertyFlags::UNSTYLED);
        p->setProperty(Pid::PARENTHESIS_END_WIDTH, 0.12_sp);
        p->setPropertyFlags(Pid::PARENTHESIS_END_WIDTH, PropertyFlags::UNSTYLED);
    }
    score->doLayout();
    EXPECT_GT(aLeft->ldata()->bbox().width(), 0.0);
    EXPECT_FALSE(aLeft->ldata()->path.value().isEmpty());

    for (Parenthesis* p : { aLeft, aRight }) {
        p->setParenthesisStyle(ParenthesisStyle::BRACKET);
        p->setTopExtension(-5.0_sp);
        p->setBottomExtension(-5.0_sp);
        p->setProperty(Pid::PARENTHESIS_BRACKET_LINE_WIDTH, 0.50_sp);
        p->setPropertyFlags(Pid::PARENTHESIS_BRACKET_LINE_WIDTH, PropertyFlags::UNSTYLED);
        p->setProperty(Pid::PARENTHESIS_BRACKET_HOOK_LEN, 0.0_sp);
        p->setPropertyFlags(Pid::PARENTHESIS_BRACKET_HOOK_LEN, PropertyFlags::UNSTYLED);
    }
    score->doLayout();
    const double clampedH = Parenthesis::MIN_CLAMPED_HEIGHT.val() * aLeft->spatium() * aLeft->ldata()->intrinsicMag();
    EXPECT_NEAR(aLeft->ldata()->height(), clampedH, 1e-5);
    EXPECT_NEAR(aLeft->ldata()->midPointThickness(), 0.5 * clampedH, 1e-5);
    EXPECT_EQ(aLeft->shape().elements().size(), 3u);
}

TEST_F(Engraving_ParenthesesTests, gripsKeyboardEditSelectionTintAndPalettePreview)
{
    std::unique_ptr<MasterScore> score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Chord* chord = m1 ? m1->findChord(Fraction(0, 1), 0) : nullptr;
    ASSERT_TRUE(chord && !chord->notes().empty());

    // 1) Vector 3-grip editing, keyboard arrows, resetEditMode, and SMuFL 0-grip guard
    toggleNotes(score.get(), { chord->notes().front() });
    score->doLayout();
    const ParenthesisGroup* grp = chord->notes().front()->elementParenthesisGroup();
    Parenthesis* left = grp->leftParen();
    Parenthesis* right = grp->rightParen();
    const double sp = left->spatium();

    EXPECT_TRUE(left->isEditable());
    EXPECT_EQ(left->gripsCount(), 3);
    EXPECT_EQ(left->initialEditModeGrip(), Grip::END);
    EXPECT_EQ(left->defaultGrip(), Grip::MIDDLE);
    EXPECT_EQ(left->gripsPositions(EditData()).size(), 3u);

    auto dragParenGrip = [&](Grip grip, const PointF& delta) {
        EditData ed;
        ed.element = left;
        ed.curGrip = grip;
        ed.delta = delta;
        ed.moveDelta = delta;
        left->startDragGrip(ed);
        left->dragGrip(ed);
        left->endDragGrip(ed);
    };

    inTx(score.get(), [&](Transaction&) {
        dragParenGrip(Grip::START, PointF(0.0, -0.5 * sp));
        dragParenGrip(Grip::END, PointF(0.0, 0.25 * sp));
        dragParenGrip(Grip::MIDDLE, PointF(-0.4 * sp, 0.0));
    });
    EXPECT_NEAR(left->topExtension().val(), 0.5, 1e-4);
    EXPECT_NEAR(right->topExtension().val(), 0.5, 1e-4);
    EXPECT_NEAR(left->bottomExtension().val(), 0.25, 1e-4);
    EXPECT_NEAR(left->offset().x(), -0.4 * sp, 1e-3);
    EXPECT_NEAR(right->offset().x(), -0.4 * sp, 1e-3);

    inTx(score.get(), [&](Transaction&) { left->reset(); });
    EXPECT_NEAR(left->topExtension().val(), 0.0, 1e-6);

    Note* accNote = chord->notes().front();
    Accidental* acc = Factory::createAccidental(accNote);
    acc->setAccidentalType(AccidentalType::NATURAL);
    acc->setRole(AccidentalRole::USER);
    acc->setTrack(accNote->track());
    accNote->add(acc);
    inTx(score.get(), [&](Transaction& tx) { EditParentheses::addParenthesesToItems(tx, { acc }); });
    score->setLayoutAll();
    score->doLayout();
    const ParenthesisGroup* accGrp = acc->elementParenthesisGroup();
    ASSERT_TRUE(accGrp && accGrp->leftParen() && accGrp->leftParen()->ldata()->symId() != SymId::noSym);
    expectCenteredSmuflGrips(accGrp->leftParen());

    // 2) Synced partner tint in curColor vs isolated vs unsynced
    rendering::PaintOptions paintOpt;
    score->deselectAll();
    const Color normalCol = left->curColor(paintOpt);
    score->select(left, SelectType::SINGLE);
    const Color selColor = left->curColor(paintOpt);
    EXPECT_NE(selColor, normalCol);
    const Color partnerTint = right->curColor(paintOpt);
    EXPECT_NE(partnerTint, normalCol);
    EXPECT_NE(partnerTint, selColor);

    score->selection().setParenthesisIsolated(left, true);
    EXPECT_EQ(right->curColor(paintOpt), normalCol);

    score->selection().clearParenthesisIsolation();
    inTx(score.get(), [&](Transaction&) { EditParentheses::setParenthesisSyncPair({ left }, false); });
    EXPECT_EQ(right->curColor(paintOpt), normalCol);

    // 3) Dummy-parented palette preview layout (universal + typed ghost symbols) & target collection across ranges
    rendering::score::LayoutContext layoutCtx(score.get());
    for (ParenthesisStyle st : { ParenthesisStyle::PARENTHESIS, ParenthesisStyle::BRACKET }) {
        auto proto = makePrototype(score.get(), ParenthesesMode::BOTH, ElementType::DYNAMIC, st);
        rendering::score::ParenthesisLayout::layoutPaletteParenthesis(proto.get(), proto->mutldata(), layoutCtx);
        EXPECT_GT(proto->ldata()->bbox().width(), 0.0);
        EXPECT_GT(proto->ldata()->bbox().height(), 0.0);
        ASSERT_EQ(proto->ldata()->paletteGhostSymbols.value().size(), 1u);
        EXPECT_EQ(proto->ldata()->paletteGhostSymbols.value()[0].symId, SymId::dynamicForte);
    }

    auto bothBracket = makePrototype(score.get(), ParenthesesMode::BOTH, ElementType::INVALID, ParenthesisStyle::BRACKET);
    score->select(m1, SelectType::RANGE, 0);
    EXPECT_FALSE(EditParentheses::collectTargetsForPrototype(score.get(), score->selection(), bothBracket.get(), true).empty());
    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::applyParenthesisToRange(tx, score.get(), score->selection(), bothBracket.get());
    });
    EXPECT_TRUE(std::any_of(m1->parenthesisGroups()->begin(), m1->parenthesisGroups()->end(), [](const auto& g) {
        return g->leftParen() && g->leftParen()->spanStaff();
    }));
}

TEST_F(Engraving_ParenthesesTests, multiStaffPassageParenthesesSpanClampingAndParts)
{
    const std::string xml = makeScoreXml(
        "<Part id=\"1\">"
        "<Staff id=\"1\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>"
        "<Staff id=\"2\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType><defaultClef>F</defaultClef></Staff>"
        "<Instrument id=\"piano\"/></Part>"
        "<Part id=\"2\"><Staff id=\"3\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>"
        "<Instrument id=\"violin\"/></Part>"
        "<Staff id=\"1\">"
        "<Measure><voice><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><durationType>quarter</durationType><Note><pitch>72</pitch><tpc>14</tpc></Note></Chord>"
        "<Chord><durationType>quarter</durationType><Note><pitch>74</pitch><tpc>16</tpc></Note></Chord>"
        "<Rest><durationType>half</durationType></Rest></voice></Measure>"
        "<Measure><voice>"
        "<Chord><durationType>half</durationType><Note><pitch>76</pitch><tpc>18</tpc></Note></Chord>"
        "<Chord><durationType>half</durationType><Note><pitch>79</pitch><tpc>15</tpc></Note></Chord>"
        "</voice></Measure></Staff>"
        "<Staff id=\"2\">"
        "<Measure><voice><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><durationType>quarter</durationType><Note><pitch>48</pitch><tpc>14</tpc></Note></Chord>"
        "<Rest><durationType>quarter</durationType></Rest><Rest><durationType>half</durationType></Rest></voice></Measure>"
        "<Measure><voice><Chord><durationType>whole</durationType><Note><pitch>43</pitch><tpc>15</tpc></Note></Chord></voice></Measure>"
        "</Staff>"
        "<Staff id=\"3\">"
        "<Measure><voice><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><durationType>whole</durationType><Note><pitch>96</pitch><tpc>15</tpc></Note></Chord></voice></Measure>"
        "<Measure><voice><Chord><durationType>whole</durationType><Note><pitch>69</pitch><tpc>17</tpc></Note></Chord></voice></Measure>"
        "</Staff>");

    std::unique_ptr<MasterScore> score = readXmlScore(xml, u"passage_multistaff.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    ASSERT_TRUE(m1 && m2);

    // 1) Cross-measure multi-staff passage brackets + roundtrip without duplicate <ParenGroup>
    auto bothBracket = makePrototype(score.get(), ParenthesesMode::BOTH, ElementType::INVALID, ParenthesisStyle::BRACKET);
    score->select(m1->first(SegmentType::ChordRest)->element(0), SelectType::RANGE, 0);
    score->selection().setStaffEnd(3);
    score->selection().extendRangeSelection(toChordRest(m2->last(SegmentType::ChordRest)->element(0)));

    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::applyParenthesisToRange(tx, score.get(), score->selection(), bothBracket.get());
    });
    score->doLayout();

    ASSERT_EQ(m1->parenthesisGroups()->size(), 2u);
    ASSERT_EQ(m2->parenthesisGroups()->size(), 2u);
    const ParenthesisGroup* startGrp = m1->findChord(Fraction(0, 1), 0)->notes().front()->elementParenthesisGroup();
    const ParenthesisGroup* endGrp = m2->findChord(Fraction(3, 2), 0)->notes().front()->elementParenthesisGroup();
    ASSERT_TRUE(startGrp && startGrp->leftParen() && !startGrp->rightParen());
    ASSERT_TRUE(endGrp && !endGrp->leftParen() && endGrp->rightParen());
    EXPECT_TRUE(startGrp->leftParen()->spanStaff() && endGrp->rightParen()->spanStaff());
    EXPECT_EQ(startGrp->leftParen()->spanStavesBelow(), 1);
    EXPECT_EQ(endGrp->rightParen()->spanStavesBelow(), 1);

    const double twoStaffSpan = (score->systems().front()->staff(1)->y() - score->systems().front()->staff(0)->y())
                                + 4.0 * startGrp->leftParen()->spatium();
    EXPECT_GE(startGrp->leftParen()->ldata()->height(), twoStaffSpan * 0.9);

    // Passage boundaries normalize track to voice 1, strictly follow staff height (ignoring high ledger notes),
    // couple via partnerEid, sync edits, delete jointly, and strip dangling partnerEid on partial paste.
    Note* violinM1Note = m1->findChord(Fraction(0, 1), 8)->notes().front();
    Note* violinM2Note = m2->findChord(m2->tick(), 8)->notes().front();
    Parenthesis* vStartParen = violinM1Note->elementParenthesisGroup() ? violinM1Note->elementParenthesisGroup()->leftParen() : nullptr;
    Parenthesis* vEndParen = violinM2Note->elementParenthesisGroup() ? violinM2Note->elementParenthesisGroup()->rightParen() : nullptr;
    ASSERT_TRUE(vStartParen && vEndParen);
    EXPECT_EQ(vStartParen->track(), staff2track(2));
    EXPECT_EQ(vEndParen->track(), staff2track(2));
    EXPECT_NEAR(vStartParen->ldata()->height() / vStartParen->spatium(), 4.4, 0.05);
    EXPECT_EQ(startGrp->leftParen()->matchingParenthesis(), endGrp->rightParen());
    EXPECT_EQ(endGrp->rightParen()->matchingParenthesis(), startGrp->leftParen());
    EXPECT_EQ(vStartParen->matchingParenthesis(), vEndParen);

    inTx(score.get(), [&](Transaction&) { vStartParen->undoChangeProperty(Pid::PARENTHESIS_STYLE, ParenthesisStyle::PARENTHESIS); });
    EXPECT_EQ(vEndParen->parenthesisStyle(), ParenthesisStyle::PARENTHESIS);

    auto [reloaded, savedXml] = saveAndReload(score.get(), u"passage_roundtrip.mscx");
    ASSERT_TRUE(reloaded);
    EXPECT_EQ(countXmlOccurrences(savedXml, "<ParenGroup"), 4u);
    EXPECT_EQ(countXmlOccurrences(savedXml, "<partner>"), 4u);

    inTx(score.get(), [&](Transaction&) { EXPECT_TRUE(EditParentheses::removeManagedParenthesis(vStartParen, true)); });
    EXPECT_FALSE(violinM1Note->elementParenthesisGroup() || violinM2Note->elementParenthesisGroup());
    score->undoRedo(true, nullptr);
    score->doLayout();
    vStartParen = violinM1Note->elementParenthesisGroup() ? violinM1Note->elementParenthesisGroup()->leftParen() : nullptr;
    vEndParen = violinM2Note->elementParenthesisGroup() ? violinM2Note->elementParenthesisGroup()->rightParen() : nullptr;
    ASSERT_TRUE(vStartParen && vEndParen);
    EXPECT_EQ(vStartParen->matchingParenthesis(), vEndParen);

    score->deselectAll();
    score->select(m2, SelectType::RANGE, 2);
    muse::ByteArray m2ViolinClip = score->selection().mimeData();
    ASSERT_FALSE(m2ViolinClip.empty());
    inTx(score.get(), [&](Transaction& tx) { Paste::pasteStaffList(tx, score.get(), m2ViolinClip); });
    score->doLayout();
    Parenthesis* pastedRight = m2->findChord(m2->tick(), 8)->notes().front()->elementParenthesisGroup()->rightParen();
    ASSERT_TRUE(pastedRight);
    EXPECT_FALSE(pastedRight->partnerEid().isValid());
    EXPECT_FALSE(pastedRight->syncPair());
    EXPECT_EQ(reloaded->firstMeasure()->parenthesisGroups()->size(), 2u);
    EXPECT_EQ(reloaded->firstMeasure()->nextMeasure()->parenthesisGroups()->size(), 2u);

    // 2) Excerpt cloning: extending spanStavesBelow to 2 on Piano clamps 2 -> 1 in 2-staff Piano excerpt
    startGrp->leftParen()->setSpanStavesBelow(2);
    Excerpt* pianoExcerpt = Excerpt::createExcerptsFromParts({ score->parts().front() }, score.get()).front();
    ASSERT_TRUE(pianoExcerpt);
    inTx(score.get(), [&](Transaction&) { score->initAndAddExcerpt(pianoExcerpt, false); });
    Score* exScore = pianoExcerpt->excerptScore();
    ASSERT_TRUE(exScore);
    exScore->doLayout();
    ASSERT_EQ(exScore->firstMeasure()->parenthesisGroups()->size(), 1u);
    const Parenthesis* exStartParen = exScore->firstMeasure()->parenthesisGroups()->front()->leftParen();
    ASSERT_TRUE(exStartParen);
    EXPECT_TRUE(exStartParen->spanStaff());
    EXPECT_EQ(exStartParen->spanStavesBelow(), 1);

    // 3) Partial single-staff range copy/paste of a 2-staff cross-staff note group drops uncopied staff member cleanly + Undo
    Note* rhN0 = m1->findChord(Fraction(0, 1), 0)->notes().front();
    Note* lhN0 = m1->findChord(Fraction(0, 1), 4)->notes().front();
    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::removeParenthesesFromItems(tx, { rhN0 });
        EditParentheses::addParenthesesToItems(tx, { rhN0, lhN0 }, ParenthesisStyle::BRACKET);
    });
    ASSERT_EQ(rhN0->elementParenthesisGroup()->size(), 2u);

    score->deselectAll();
    score->select(m1, SelectType::RANGE, 0);
    muse::ByteArray clipData = score->selection().mimeData();
    ASSERT_FALSE(clipData.empty());

    score->deselectAll();
    score->select(m2, SelectType::RANGE, 0);
    inTx(score.get(), [&](Transaction& tx) { Paste::pasteStaffList(tx, score.get(), clipData); });
    score->doLayout();
    Chord* pastedCh = m2->findChord(m2->tick(), 0);
    ASSERT_TRUE(pastedCh && !pastedCh->notes().empty() && pastedCh->notes().front()->elementParenthesisGroup());
    EXPECT_EQ(pastedCh->notes().front()->elementParenthesisGroup()->size(), 1u);
    score->undoRedo(true, nullptr);

    // 4) Chord::staffMove cross-staff note grouping within Piano part
    Chord* rhBeat2 = m1->findChord(Fraction(1, 4), 0);
    ASSERT_TRUE(rhBeat2 && !rhBeat2->notes().empty());
    rhBeat2->setStaffMove(1);
    toggleNotes(score.get(), { rhBeat2->notes().front() });
    score->doLayout();
    const ParenthesisGroup* movedGrp = rhBeat2->notes().front()->elementParenthesisGroup();
    ASSERT_TRUE(movedGrp && movedGrp->leftParen());
    const RectF movedNotePage = rhBeat2->notes().front()->ldata()->bbox().translated(rhBeat2->notes().front()->pagePos());
    const RectF movedParenPage = movedGrp->leftParen()->ldata()->bbox().translated(movedGrp->leftParen()->pagePos());
    EXPECT_NEAR(movedParenPage.center().y(), movedNotePage.center().y(), 0.35 * movedGrp->leftParen()->spatium());
}

TEST_F(Engraving_ParenthesesTests, legacyParenthesesAndAccidentalBracketCompat)
{
    // 1) Legacy <NoteParenGroup><NoteIdx>, <Accidental><bracket> 1/2/3 (3=BRACE ignored), pre-4.7 <Note><Parenthesis>, detached Accidental
    const std::string legacyXml
        ="<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
         "<museScore version=\"4.60\">\n"
         "  <Score>\n"
         "    <Division>480</Division>\n"
         "    <Part id=\"1\"><Staff id=\"1\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>"
         "<Instrument id=\"piano\"/></Part>\n"
         "    <Staff id=\"1\">\n"
         "      <Measure>\n"
         "        <voice>\n"
         "          <TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>\n"
         "          <Chord><durationType>quarter</durationType>\n"
         "            <Note><pitch>60</pitch><tpc>14</tpc></Note>\n"
         "            <Note><pitch>64</pitch><tpc>18</tpc></Note>\n"
         "            <NoteParenGroup><Parenthesis><horizontalDirection>left</horizontalDirection></Parenthesis>"
         "<Parenthesis><horizontalDirection>right</horizontalDirection></Parenthesis>"
         "<Notes><NoteIdx>0</NoteIdx><NoteIdx>1</NoteIdx></Notes></NoteParenGroup>\n"
         "          </Chord>\n"
         "          <Chord><durationType>quarter</durationType><Note><Accidental><bracket>1</bracket><subtype>accidentalSharp</subtype></Accidental>"
         "<pitch>61</pitch><tpc>21</tpc></Note></Chord>\n"
         "          <Chord><durationType>quarter</durationType><Note><Accidental><bracket>2</bracket><subtype>accidentalFlat</subtype></Accidental>"
         "<pitch>63</pitch><tpc>11</tpc></Note></Chord>\n"
         "          <Chord><durationType>quarter</durationType><Note><Accidental><bracket>3</bracket><subtype>accidentalNatural</subtype><role>1</role></Accidental>"
         "<pitch>62</pitch><tpc>16</tpc>"
         "<Parenthesis><horizontalDirection>left</horizontalDirection></Parenthesis>"
         "<Parenthesis><horizontalDirection>right</horizontalDirection></Parenthesis></Note></Chord>\n"
         "        </voice>\n"
         "      </Measure>\n"
         "    </Staff>\n"
         "  </Score>\n"
         "</museScore>\n";

    std::unique_ptr<MasterScore> score = readXmlScore(legacyXml, u"legacy_460_compat.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Chord* c0 = m1->findChord(Fraction(0, 1), 0);
    Chord* c1 = m1->findChord(Fraction(1, 4), 0);
    Chord* c2 = m1->findChord(Fraction(2, 4), 0);
    Chord* c3 = m1->findChord(Fraction(3, 4), 0);
    ASSERT_TRUE(c0 && c1 && c2 && c3);

    ASSERT_TRUE(c0->notes()[0]->elementParenthesisGroup());
    EXPECT_EQ(c0->notes()[0]->elementParenthesisGroup(), c0->notes()[1]->elementParenthesisGroup());
    EXPECT_EQ(c0->notes()[0]->elementParenthesisGroup()->size(), 2u);

    Accidental* a1 = c1->notes().front()->accidental();
    Accidental* a2 = c2->notes().front()->accidental();
    Accidental* a3 = c3->notes().front()->accidental();
    ASSERT_TRUE(a1 && a1->hasParentheses() && a2 && a2->hasParentheses() && a3);
    EXPECT_EQ(a1->parenthesisStyle(), ParenthesisStyle::PARENTHESIS);
    EXPECT_EQ(a1->getProperty(Pid::ACCIDENTAL_BRACKET).toInt(), int(AccidentalBracket::PARENTHESIS));
    EXPECT_EQ(a2->parenthesisStyle(), ParenthesisStyle::BRACKET);
    EXPECT_EQ(a2->getProperty(Pid::ACCIDENTAL_BRACKET).toInt(), int(AccidentalBracket::BRACKET));
    EXPECT_FALSE(a3->hasParentheses());
    EXPECT_EQ(a3->getProperty(Pid::ACCIDENTAL_BRACKET).toInt(), int(AccidentalBracket::NONE));

    // Pre-4.7 <Note><Parenthesis> read-compat migration to Measure-owned ParenthesisGroup
    const std::string directNoteParenXml = makeSingleStaffXml(
        "<Measure><voice><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><durationType>whole</durationType><Note><pitch>62</pitch><tpc>16</tpc>"
        "<Parenthesis><horizontalDirection>left</horizontalDirection></Parenthesis>"
        "<Parenthesis><horizontalDirection>right</horizontalDirection></Parenthesis>"
        "</Note></Chord></voice></Measure>",
        "4.60");
    std::unique_ptr<MasterScore> migratedNoteScore = readXmlScore(directNoteParenXml, u"direct_note_paren.mscx");
    ASSERT_TRUE(migratedNoteScore);
    compat::EngravingCompat::doPreLayoutCompatIfNeeded(migratedNoteScore.get());
    migratedNoteScore->doLayout();
    Note* migNote = migratedNoteScore->firstMeasure()->findChord(Fraction(0, 1), 0)->notes().front();
    EXPECT_FALSE(migNote->leftParen() || migNote->rightParen());
    EXPECT_TRUE(migNote->elementParenthesisGroup());

    // Stateless Pid::ACCIDENTAL_BRACKET Undo/Redo symmetry & detached Accidental promotion
    inTx(score.get(), [&](Transaction&) { a1->undoChangeProperty(Pid::ACCIDENTAL_BRACKET, int(AccidentalBracket::BRACKET)); });
    EXPECT_EQ(a1->getProperty(Pid::ACCIDENTAL_BRACKET).toInt(), int(AccidentalBracket::BRACKET));
    score->undoRedo(true, nullptr);
    EXPECT_EQ(a1->getProperty(Pid::ACCIDENTAL_BRACKET).toInt(), int(AccidentalBracket::PARENTHESIS));

    std::unique_ptr<Accidental> detached(Factory::createAccidental(score->dummy()));
    detached->setAccidentalType(AccidentalType::SHARP);
    detached->setProperty(Pid::ACCIDENTAL_BRACKET, int(AccidentalBracket::BRACKET));
    ASSERT_TRUE(detached->leftParen() && detached->rightParen());
    EXPECT_EQ(detached->leftParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);

    // 4.80 write emits modern <ParenGroup> / <Parenthesis> and omits legacy <NoteParenGroup> / <bracket>
    auto [reloaded, saved480] = saveAndReload(score.get(), u"modern_480.mscx");
    ASSERT_TRUE(reloaded);
    EXPECT_EQ(saved480.find("<NoteParenGroup"), std::string::npos);
    EXPECT_EQ(saved480.find("<bracket>"), std::string::npos);
    EXPECT_NE(saved480.find("<ParenGroup"), std::string::npos);

    // 2) Legacy 2.06 <Symbol><name>noteheadParenthesisLeft</name></Symbol> conversion
    const std::string legacy206Xml
        ="<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
         "<museScore version=\"2.06\">\n"
         "  <Score>\n"
         "    <Division>480</Division>\n"
         "    <Part><Staff id=\"1\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>"
         "<Instrument><trackName>Piano</trackName></Instrument></Part>\n"
         "    <Staff id=\"1\">\n"
         "      <Measure number=\"1\">\n"
         "        <TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>\n"
         "        <Chord><durationType>whole</durationType><Note>"
         "<Symbol><name>noteheadParenthesisLeft</name></Symbol><pitch>60</pitch><tpc>14</tpc></Note></Chord>\n"
         "      </Measure>\n"
         "    </Staff>\n"
         "  </Score>\n"
         "</museScore>\n";

    std::unique_ptr<MasterScore> score206 = readXmlScore(legacy206Xml, u"legacy_206_compat.mscx");
    ASSERT_TRUE(score206);
    Note* n206 = score206->firstMeasure()->findChord(Fraction(0, 1), 0)->notes().front();
    ASSERT_TRUE(n206->elementParenthesisGroup());
    EXPECT_TRUE(n206->elementParenthesisGroup()->leftParen());
    EXPECT_FALSE(n206->elementParenthesisGroup()->rightParen());
}

TEST_F(Engraving_ParenthesesTests, accidentalParenthesesStackingSmuflAndVectorFallback)
{
    const std::string xml = makeSingleStaffXml(
        "<Measure><voice><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><durationType>quarter</durationType>"
        "<Note><Accidental><subtype>accidentalSharp</subtype></Accidental><pitch>61</pitch><tpc>21</tpc></Note>"
        "<Note><Accidental><subtype>accidentalSharp</subtype></Accidental><pitch>66</pitch><tpc>20</tpc></Note>"
        "</Chord>"
        "<Chord><durationType>quarter</durationType>"
        "<Note><Accidental><subtype>accidentalFlat</subtype></Accidental><pitch>70</pitch><tpc>12</tpc></Note>"
        "</Chord>"
        "<Chord><durationType>half</durationType>"
        "<Note><Accidental><subtype>accidentalNatural</subtype></Accidental><pitch>60</pitch><tpc>14</tpc></Note>"
        "<Note><Accidental><subtype>accidentalFlat</subtype></Accidental><pitch>63</pitch><tpc>11</tpc></Note>"
        "<Note><Accidental><subtype>accidentalNatural</subtype></Accidental><pitch>65</pitch><tpc>13</tpc></Note>"
        "<Note><Accidental><subtype>accidentalFlat</subtype></Accidental><pitch>68</pitch><tpc>10</tpc></Note>"
        "</Chord></voice></Measure>");

    std::unique_ptr<MasterScore> score = readXmlScore(xml, u"acc_stack_smufl.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Chord* ch0 = m1->findChord(Fraction(0, 1), 0);
    Chord* ch1 = m1->findChord(Fraction(1, 4), 0);
    ASSERT_TRUE(ch0 && ch0->notes().size() == 2u && ch1 && !ch1->notes().empty());

    Accidental* a0 = ch0->notes()[0]->accidental();
    Accidental* a0Top = ch0->notes()[1]->accidental();
    Accidental* a1 = ch1->notes()[0]->accidental();
    ASSERT_TRUE(a0 && a0Top && a1);

    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { a0, a0Top }, ParenthesisStyle::PARENTHESIS);
        EditParentheses::addParenthesesToItems(tx, { a1 }, ParenthesisStyle::BRACKET);
    });
    score->doLayout();

    // 1) SMuFL round (multi-accidental group) vs SMuFL bracket symbols + clearance from noteheads
    const ParenthesisGroup* g0 = a0->elementParenthesisGroup();
    const ParenthesisGroup* g1 = a1->elementParenthesisGroup();
    ASSERT_TRUE(g0 && g0->leftParen() && g0->rightParen() && g1 && g1->leftParen());
    EXPECT_EQ(g0, a0Top->elementParenthesisGroup());
    EXPECT_EQ(g0->leftParen()->ldata()->symId(), SymId::accidentalParensLeft);
    EXPECT_EQ(g1->leftParen()->ldata()->symId(), SymId::accidentalBracketLeft);
    EXPECT_LT(g0->rightParen()->ldata()->bbox().translated(g0->rightParen()->pagePos()).left(),
              ch0->notes()[0]->ldata()->bbox().translated(ch0->notes()[0]->pagePos()).left());

    // Two multi-accidental groups on the same chord never overlap each other
    Chord* ch2 = m1->findChord(Fraction(1, 2), 0);
    ASSERT_TRUE(ch2 && ch2->notes().size() == 4u);
    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { ch2->notes()[0]->accidental(), ch2->notes()[1]->accidental() });
        EditParentheses::addParenthesesToItems(tx, { ch2->notes()[2]->accidental(), ch2->notes()[3]->accidental() });
    });
    score->doLayout();
    const ParenthesisGroup* accG1 = ch2->notes()[0]->accidental()->elementParenthesisGroup();
    const ParenthesisGroup* accG2 = ch2->notes()[2]->accidental()->elementParenthesisGroup();
    ASSERT_TRUE(accG1 && accG2 && accG1 != accG2);
    const RectF g1Box(accG1->leftParen()->pageBoundingRect().united(accG1->rightParen()->pageBoundingRect()));
    const RectF g2Box(accG2->leftParen()->pageBoundingRect().united(accG2->rightParen()->pageBoundingRect()));
    EXPECT_FALSE(g1Box.adjusted(0.5, 0.5, -0.5, -0.5).intersects(g2Box.adjusted(0.5, 0.5, -0.5, -0.5)));

    // 2) Disabling SMuFL falls back to vector path centered on accidental
    score->style().set(Sid::parenthesisAccidentalUseSmuflSym, false);
    score->styleChanged();
    score->doLayout();
    EXPECT_EQ(g0->leftParen()->ldata()->symId(), SymId::noSym);
    EXPECT_FALSE(g0->leftParen()->ldata()->path.value().isEmpty());
}

TEST_F(Engraving_ParenthesesTests, clefsSignaturesBarlinesCourtesyAndTimeSigTokens)
{
    const std::string xml = makeSingleStaffXml(
        "<Measure><voice>"
        "<Clef><concertClefType>G</concertClefType><transposingClefType>G</transposingClefType></Clef>"
        "<KeySig><concertKey>1</concertKey></KeySig>"
        "<TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><durationType>whole</durationType><Note><pitch>67</pitch><tpc>15</tpc></Note></Chord>"
        "</voice><LayoutBreak><subtype>line</subtype></LayoutBreak></Measure>"
        "<Measure><voice>"
        "<Clef><concertClefType>F</concertClefType><transposingClefType>F</transposingClefType></Clef>"
        "<KeySig><concertKey>-2</concertKey></KeySig>"
        "<TimeSig><sigN>3</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><dots>1</dots><durationType>half</durationType>"
        "<Note><pitch>50</pitch><tpc>16</tpc></Note></Chord>"
        "</voice></Measure>");

    std::unique_ptr<MasterScore> score = readXmlScore(xml, u"courtesy_sigs.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    ASSERT_TRUE(m1 && m2);

    // 1) Measure-owned user parentheses on Clef, KeySig, TimeSig, BarLine
    Clef* m2Clef = toClef(m2->findSegmentR(SegmentType::Clef, Fraction(0, 1))
                          ? m2->findSegmentR(SegmentType::Clef, Fraction(0, 1))->element(0)
                          : m2->findSegmentR(SegmentType::HeaderClef, Fraction(0, 1))->element(0));
    KeySig* m2Key = toKeySig(m2->findSegmentR(SegmentType::KeySig, Fraction(0, 1))->element(0));
    TimeSig* m2Ts = toTimeSig(m2->findSegmentR(SegmentType::TimeSig, Fraction(0, 1))->element(0));
    BarLine* m1EndBar = toBarLine(m1->findSegmentR(SegmentType::EndBarLine, m1->ticks())->element(0));
    ASSERT_TRUE(m2Clef && m2Key && m2Ts && m1EndBar);

    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { m2Clef, m2Key, m2Ts, m1EndBar }, ParenthesisStyle::BRACKET);
    });
    score->doLayout();
    for (EngravingItem* sig : std::initializer_list<EngravingItem*> { m2Clef, m2Key, m2Ts, m1EndBar }) {
        ASSERT_TRUE(sig->elementParenthesisGroup() && sig->elementParenthesisGroup()->leftParen());
        EXPECT_EQ(sig->elementParenthesisGroup()->leftParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);
    }

    // 2) Repeat courtesy signature generated parentheses + HIDE_GENERATED_PARENTHESES + repeat-end removal cleanup
    score->staff(0)->setKey(m1->tick(), KeySigEvent());
    score->staff(0)->setKey(m2->tick(), m2Key->keySigEvent());
    m2->setRepeatEnd(true);
    score->invalidateRepeatList();
    score->style().set(Sid::showCourtesiesRepeats, true);
    score->style().set(Sid::useParensRepeatCourtesies, true);
    score->styleChanged();
    score->doLayout();

    Segment* courtTsSeg = m2->findSegmentR(SegmentType::TimeSigRepeatAnnounce, m2->ticks());
    ASSERT_TRUE(courtTsSeg && courtTsSeg->element(0));
    TimeSig* courtTs = toTimeSig(courtTsSeg->element(0));
    ASSERT_TRUE(courtTs->elementParenthesisGroup() && courtTs->elementParenthesisGroup()->leftParen());
    EXPECT_TRUE(courtTs->elementParenthesisGroup()->leftParen()->generated());

    // User override on courtesy signature replaces generated parens and survives relayout; Note Pid::HIDE_GENERATED_PARENTHESES roundtrips
    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { courtTs }, ParenthesisStyle::BRACKET);
    });
    score->doLayout();
    ASSERT_TRUE(courtTs->elementParenthesisGroup() && courtTs->elementParenthesisGroup()->leftParen());
    EXPECT_FALSE(courtTs->elementParenthesisGroup()->leftParen()->generated());
    EXPECT_EQ(courtTs->elementParenthesisGroup()->leftParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);

    score->undoRedo(true, nullptr); // restore generated courtesy parens before testing repeat-end removal cleanup

    Note* m1Note = m1->findChord(Fraction(0, 1), 0)->notes().front();
    inTx(score.get(), [&](Transaction&) { m1Note->undoChangeProperty(Pid::HIDE_GENERATED_PARENTHESES, true); });
    EXPECT_TRUE(m1Note->hideGeneratedParens());
    score->undoRedo(true, nullptr);
    EXPECT_FALSE(m1Note->hideGeneratedParens());

    // Disabling repeat courtesies cleans up generated courtesy signature groups cleanly
    m2->setRepeatEnd(false);
    score->invalidateRepeatList();
    m2->triggerLayout();
    score->doLayout();
    Segment* afterSeg = m2->findSegmentR(SegmentType::TimeSigRepeatAnnounce, m2->ticks());
    EXPECT_TRUE(!afterSeg || !afterSeg->enabled() || !afterSeg->element(0));

    // 3) Interactive internal TimeSig tokens: (3+2)/(8), [3+2]/8, zero-XML hygiene, override roundtrip, delete -> string update + Undo
    TimeSig* ts1 = toTimeSig(m1->findSegmentR(SegmentType::TimeSig, Fraction(0, 1))->element(0));
    ASSERT_TRUE(ts1);
    ts1->setNumeratorString(u"[3+2]");
    score->doLayout();
    ASSERT_EQ(ts1->internalParentheses()->size(), 2u);
    EXPECT_EQ(ts1->internalParentheses()->items()[0].paren->parenthesisStyle(), ParenthesisStyle::BRACKET);
    EXPECT_EQ(ts1->internalParentheses()->items()[0].paren->ldata()->symId(), SymId::timeSigBracketLeftSmall);

    ts1->setNumeratorString(u"(3+2)");
    ts1->setDenominatorString(u"(8)");
    score->doLayout();
    ASSERT_EQ(ts1->internalParentheses()->size(), 4u);
    {
        auto [reloadedClean, cleanXml] = saveAndReload(score.get(), u"ts_clean.mscx");
        ASSERT_TRUE(reloadedClean);
        EXPECT_EQ(cleanXml.find("<InternalParenthesis"), std::string::npos);
    }

    Parenthesis* tsP0 = ts1->internalParentheses()->items()[0].paren;
    Parenthesis* tsP1 = ts1->internalParentheses()->items()[1].paren;
    tsP0->setParenthesisStyle(ParenthesisStyle::BRACKET);
    tsP0->setPropertyFlags(Pid::PARENTHESIS_STYLE, PropertyFlags::UNSTYLED);
    tsP0->setTopExtension(0.35_sp);
    tsP0->setUseSmuflSymbol(false);
    tsP0->setPropertyFlags(Pid::PARENTHESIS_USE_SMUFL_SYMBOL, PropertyFlags::UNSTYLED);
    tsP1->setOffset(PointF(2.0, -1.0));
    {
        auto [reloadedOv, ovXml] = saveAndReload(score.get(), u"ts_override.mscx");
        ASSERT_TRUE(reloadedOv);
        EXPECT_NE(ovXml.find("<InternalParenthesis"), std::string::npos);
        TimeSig* rTs = toTimeSig(reloadedOv->firstMeasure()->findSegmentR(SegmentType::TimeSig, Fraction(0, 1))->element(0));
        ASSERT_TRUE(rTs && rTs->internalParentheses()->size() == 4u);
        EXPECT_EQ(rTs->internalParentheses()->items()[0].paren->parenthesisStyle(), ParenthesisStyle::BRACKET);
        EXPECT_EQ(rTs->internalParentheses()->items()[0].paren->topExtension(), 0.35_sp);
        EXPECT_FALSE(rTs->internalParentheses()->items()[0].paren->useSmuflSymbol());
        EXPECT_NEAR(rTs->internalParentheses()->items()[1].paren->offset().x(), 2.0, 1e-4);
    }

    ts1->setNumeratorString(u"(3+2)");
    ts1->setDenominatorString(u"(8)");
    score->doLayout();
    inTx(score.get(), [&](Transaction&) { score->deleteItem(ts1->internalParentheses()->items()[0].paren); });
    EXPECT_EQ(ts1->numeratorString(), u"3+2");
    EXPECT_EQ(ts1->denominatorString(), u"(8)");
    ASSERT_EQ(ts1->internalParentheses()->size(), 2u);
    score->undoRedo(true, nullptr);
    EXPECT_EQ(ts1->numeratorString(), u"(3+2)");
    ASSERT_EQ(ts1->internalParentheses()->size(), 4u);
}

TEST_F(Engraving_ParenthesesTests, harmonyOuterSyntaxInternalNestedAndFretDiagram)
{
    std::unique_ptr<MasterScore> score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    Segment* seg1 = m1 ? m1->findSegment(SegmentType::ChordRest, Fraction(0, 1)) : nullptr;
    Segment* seg2 = m2 ? m2->findSegment(SegmentType::ChordRest, m2->tick()) : nullptr;
    ASSERT_TRUE(seg1 && seg2);

    // 1) Outer [C7] / (C7) parsing, syntaxOnly live-edit non-mutation, and HarmonyLayout SMuFL/bracket/round transitions
    Harmony* hOuter = Factory::createHarmony(seg1);
    hOuter->setTrack(0);
    hOuter->setHarmony(u"C7");
    seg1->add(hOuter);
    score->doLayout();
    EXPECT_FALSE(hOuter->leftParen() || hOuter->rightParen());

    {
        EditData liveEd;
        hOuter->startEdit(liveEd);
        liveEd.key = Key_Home;
        hOuter->edit(liveEd);
        liveEd.key = Key_ParenLeft;
        liveEd.s = u"(";
        hOuter->edit(liveEd);
        EXPECT_FALSE(hOuter->leftParen() || hOuter->rightParen());
        hOuter->endEdit(liveEd);
    }

    hOuter->setHarmony(u"[C7(b9)]");
    score->doLayout();
    ASSERT_TRUE(hOuter->leftParen() && hOuter->rightParen());
    EXPECT_EQ(hOuter->leftParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);
    EXPECT_EQ(hOuter->leftParen()->ldata()->symId(), SymId::noSym);
    ASSERT_EQ(hOuter->internalParentheses()->size(), 2u);

    Parenthesis* intL = hOuter->internalParentheses()->items()[0].paren;
    Parenthesis* intR = hOuter->internalParentheses()->items()[1].paren;
    score->style().set(Sid::harmonyParenUseSmuflSym, true);
    score->styleChanged();
    score->doLayout();
    const SymId roundSmuflSym = intL->ldata()->symId();
    EXPECT_NE(roundSmuflSym, SymId::noSym);
    EXPECT_TRUE(intL->ldata()->path.value().isEmpty());

    inTx(score.get(), [&](Transaction&) {
        intL->undoChangeProperty(Pid::PARENTHESIS_STYLE, ParenthesisStyle::BRACKET, PropertyFlags::UNSTYLED);
    });
    score->doLayout();
    EXPECT_NE(intL->ldata()->symId(), SymId::noSym);
    EXPECT_NE(intL->ldata()->symId(), roundSmuflSym);
    EXPECT_EQ(intR->parenthesisStyle(), ParenthesisStyle::BRACKET);

    inTx(score.get(), [&](Transaction&) {
        intL->undoChangeProperty(Pid::PARENTHESIS_STYLE, ParenthesisStyle::PARENTHESIS, PropertyFlags::UNSTYLED);
        intL->undoChangeProperty(Pid::PARENTHESIS_USE_SMUFL_SYMBOL, false, PropertyFlags::UNSTYLED);
    });
    score->doLayout();
    EXPECT_EQ(intL->ldata()->symId(), SymId::noSym);
    EXPECT_FALSE(intL->ldata()->path.value().isEmpty());
    EXPECT_EQ(intL->gripsCount(), 3);

    // 2) Nested C7(#11(#13)) & polychord A7(b9)|G(b13): scanElements, zero-XML hygiene, override roundtrip, delete -> text update + Undo
    Harmony* hInt = Factory::createHarmony(seg2);
    hInt->setTrack(0);
    hInt->setHarmony(u"C7(#11(#13))");
    seg2->add(hInt);
    score->doLayout();
    ASSERT_EQ(hInt->internalParentheses()->size(), 4u);

    size_t scannedInternalCount = 0;
    hInt->scanElements([&](EngravingItem* item) {
        if (item->isParenthesis() && toParenthesis(item)->isInternalParenthesis()) {
            ++scannedInternalCount;
        }
    });
    EXPECT_EQ(scannedInternalCount, 4u);

    hInt->setHarmony(u"C7(b9)/G");
    score->doLayout();
    ASSERT_EQ(hInt->internalParentheses()->size(), 2u);
    {
        auto [cleanReload, cleanXml] = saveAndReload(score.get(), u"harm_clean.mscx");
        ASSERT_TRUE(cleanReload);
        // hInt has unmodified internal parens while hOuter has modified internal parens -> exactly 2 overrides
        EXPECT_EQ(countXmlOccurrences(cleanXml, "<InternalParenthesis"), 2u);
    }

    Parenthesis* isoLeft = hInt->internalParentheses()->items()[0].paren;
    score->select(isoLeft);
    score->selection().setParenthesisIsolated(isoLeft, true);
    inTx(score.get(), [&](Transaction&) { score->deleteItem(isoLeft); });
    EXPECT_EQ(hInt->harmonyName(), u"C7b9)/G");
    ASSERT_EQ(hInt->internalParentheses()->size(), 1u);
    score->undoRedo(true, nullptr);
    EXPECT_EQ(hInt->harmonyName(), u"C7(b9)/G");
    ASSERT_EQ(hInt->internalParentheses()->size(), 2u);

    inTx(score.get(), [&](Transaction&) { score->deleteItem(hInt->internalParentheses()->items()[0].paren); });
    EXPECT_EQ(hInt->harmonyName(), u"C7b9/G");
    EXPECT_EQ(hInt->internalParentheses()->size(), 0u);
    score->undoRedo(true, nullptr);

    hInt->setHarmony(u"A7(b9)|G(b13)");
    score->doLayout();
    ASSERT_EQ(hInt->internalParentheses()->size(), 4u);
    for (const InternalParenthesisSlot& slot : hInt->internalParentheses()->items()) {
        ASSERT_TRUE(slot.paren);
        EXPECT_FALSE(slot.paren->ldata()->isSkipDraw());
        EXPECT_GT(slot.paren->ldata()->bbox().height(), 0.0);
    }

    // Polychord "(C7(b9)|Am(#11))" preserves outer rightParen when upper inner ')' is deleted
    Harmony* poly = Factory::createHarmony(seg2);
    poly->setTrack(0);
    poly->setHarmony(u"(C7(b9)|Am(#11))");
    seg2->add(poly);
    ASSERT_TRUE(poly->leftParen() && poly->rightParen());
    ASSERT_TRUE(poly->internalParentheses() && poly->internalParentheses()->size() >= 2u);
    Parenthesis* upperInnerClose = poly->internalParentheses()->items()[1].paren;
    ASSERT_TRUE(upperInnerClose);
    inTx(score.get(), [&](Transaction&) {
        score->selection().setParenthesisIsolated(upperInnerClose, true);
        EXPECT_TRUE(EditParentheses::removeManagedParenthesis(upperInnerClose, false));
    });
    EXPECT_TRUE(poly->leftParen() != nullptr);
    EXPECT_TRUE(poly->rightParen() != nullptr);

    // 3) FretDiagram outer parentheses & embedded Harmony non-overlap
    FretDiagram* fd = Factory::createFretDiagram(seg1);
    fd->setTrack(0);
    fd->setDot(0, 3);
    fd->setMarker(5, FretMarkerType::CIRCLE);
    fd->setHarmony(u"C");
    seg1->add(fd);
    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { fd, fd->harmony() }, ParenthesisStyle::BRACKET);
    });
    score->doLayout();
    ASSERT_TRUE(fd->leftParen() && fd->rightParen() && fd->harmony()->leftParen());
    EXPECT_GT(fd->leftParen()->ldata()->bbox().height(), 0.0);
    EXPECT_FALSE(fd->leftParen()->ldata()->bbox().translated(fd->leftParen()->pagePos()).intersects(
                     fd->harmony()->leftParen()->ldata()->bbox().translated(fd->harmony()->leftParen()->pagePos())));
}

TEST_F(Engraving_ParenthesesTests, stemNoteDotAndDirectNonSpannerHosts)
{
    const std::string xml = makeSingleStaffXml(
        "<Measure><voice><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><dots>1</dots><durationType>quarter</durationType>"
        "<Note><pitch>71</pitch><tpc>19</tpc></Note><Note><pitch>72</pitch><tpc>14</tpc></Note></Chord>"
        "<Rest><dots>1</dots><durationType>quarter</durationType></Rest>"
        "<Beam id=\"1\"/>"
        "<Chord><BeamMode>begin</BeamMode><durationType>eighth</durationType><Note><pitch>67</pitch><tpc>15</tpc></Note></Chord>"
        "<Chord><BeamMode>end</BeamMode><durationType>eighth</durationType><Note><pitch>69</pitch><tpc>17</tpc></Note></Chord>"
        "<Chord><durationType>eighth</durationType><Note><pitch>74</pitch><tpc>16</tpc></Note></Chord>"
        "<Rest><durationType>eighth</durationType></Rest>"
        "</voice></Measure>"
        "<Measure><voice><Rest><durationType>measure</durationType><duration>4/4</duration></Rest></voice></Measure>");

    std::unique_ptr<MasterScore> score = readXmlScore(xml, u"stem_dot_hosts.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    Chord* secChord = m1->findChord(Fraction(0, 1), 0);
    Rest* dottedRest = toRest(m1->findSegment(SegmentType::ChordRest, Fraction(3, 8))->element(0));
    Chord* beamC1 = m1->findChord(Fraction(3, 4), 0);
    Chord* flagChord = m1->findChord(Fraction(7, 8), 0);
    ASSERT_TRUE(m1 && m2 && secChord && dottedRest && dottedRest->dot(0) && beamC1 && flagChord);

    // 1) Stem parentheses clear second-interval notehead cluster, beam, and hook/flag; NoteDot parens on Note & Rest + nested group clearance
    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, {
            secChord->stem(), beamC1->stem(), flagChord->stem(),
            secChord->notes()[0]->dots().front(), dottedRest->dot(0),
            secChord->notes()[0], secChord->notes()[1], dottedRest
        });
    });
    score->doLayout();

    for (Chord* c : { secChord, beamC1, flagChord }) {
        ASSERT_TRUE(c->stem() && c->stem()->leftParen() && c->stem()->rightParen());
        const RectF stemBox = c->stem()->ldata()->bbox().translated(c->stem()->pagePos());
        EXPECT_LT(c->stem()->leftParen()->ldata()->bbox().translated(c->stem()->leftParen()->pagePos()).right(), stemBox.left() + 0.2);
        EXPECT_GT(c->stem()->rightParen()->ldata()->bbox().translated(c->stem()->rightParen()->pagePos()).left(), stemBox.right() - 0.2);
    }

    NoteDot* nDot = secChord->notes()[0]->dots().front();
    NoteDot* rDot = dottedRest->dot(0);
    ASSERT_TRUE(nDot->leftParen() && nDot->rightParen() && rDot->leftParen() && rDot->rightParen());
    const ParenthesisGroup* chordGrp = secChord->notes()[0]->elementParenthesisGroup();
    const ParenthesisGroup* restGrp = dottedRest->elementParenthesisGroup();
    ASSERT_TRUE(chordGrp && restGrp);
    EXPECT_GT(chordGrp->rightParen()->ldata()->bbox().translated(chordGrp->rightParen()->pagePos()).left(),
              nDot->rightParen()->ldata()->bbox().translated(nDot->rightParen()->pagePos()).left());
    EXPECT_GT(restGrp->rightParen()->ldata()->bbox().translated(restGrp->rightParen()->pagePos()).left(),
              rDot->rightParen()->ldata()->bbox().translated(rDot->rightParen()->pagePos()).left());

    // 2) Direct non-spanner hosts, horizontal neighbor spacing, XML roundtrip, and range copy/paste safety
    Segment* seg0 = m1->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    Segment* segRest = m1->findSegment(SegmentType::ChordRest, Fraction(3, 8));
    ASSERT_TRUE(seg0 && segRest);

    Dynamic* dyn = Factory::createDynamic(seg0);
    dyn->setDynamicType(u"mf");
    dyn->setTrack(0);
    seg0->add(dyn);

    StaffText* st = Factory::createStaffText(seg0);
    st->setXmlText(u"dolce");
    st->setFrameType(FrameType::RECTANGLE);
    st->setTrack(0);
    seg0->add(st);

    Lyrics* lyr1 = Factory::createLyrics(beamC1);
    lyr1->setPlainText(u"longword");
    lyr1->setTrack(0);
    beamC1->add(lyr1);

    Lyrics* lyr2 = Factory::createLyrics(flagChord);
    lyr2->setPlainText(u"nextword");
    lyr2->setTrack(0);
    flagChord->add(lyr2);

    Fingering* fing = Factory::createFingering(secChord->notes()[0]);
    fing->setPlainText(u"3");
    secChord->notes()[0]->add(fing);

    Arpeggio* arp = Factory::createArpeggio(secChord);
    arp->setTrack(0);
    secChord->add(arp);

    TremoloSingleChord* trem = Factory::createTremoloSingleChord(flagChord);
    trem->setTremoloType(TremoloType::R16);
    trem->setTrack(0);
    flagChord->add(trem);

    Fermata* restFerm = Factory::createFermata(segRest);
    restFerm->setFermataType(FermataType::Normal);
    restFerm->setTrack(0);
    segRest->add(restFerm);

    TempoText* tempo = Factory::createTempoText(seg0);
    tempo->setXmlText(u"Allegro");
    tempo->setTrack(0);
    seg0->add(tempo);

    RehearsalMark* reh = Factory::createRehearsalMark(seg0);
    reh->setXmlText(u"A");
    reh->setTrack(0);
    seg0->add(reh);

    score->doLayout();

    std::vector<EngravingItem*> directHosts { dyn, st, lyr1, lyr2, fing, arp, trem, restFerm, tempo, reh };
    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, directHosts, ParenthesisStyle::BRACKET);
    });
    score->doLayout();

    for (EngravingItem* host : directHosts) {
        ASSERT_TRUE(host->leftParen() && host->rightParen()) << host->typeName();
        EXPECT_GT(host->leftParen()->ldata()->bbox().height(), 0.0) << host->typeName();
        const RectF hostBox = host->ldata()->bbox().translated(host->pagePos());
        const RectF lBox = host->leftParen()->ldata()->bbox().translated(host->leftParen()->pagePos());
        const RectF rBox = host->rightParen()->ldata()->bbox().translated(host->rightParen()->pagePos());
        EXPECT_LE(lBox.left(), hostBox.left() + 1e-4) << host->typeName();
        EXPECT_GE(rBox.right(), hostBox.right() - 1e-4) << host->typeName();
        EXPECT_LT(lBox.right(), rBox.left()) << host->typeName();
    }

    // Right-side ChordBracket with parentheses does not drift rightward across layout passes
    ChordBracket* cb = Factory::createChordBracket(secChord);
    cb->setTrack(secChord->track());
    cb->setProperty(Pid::BRACKET_RIGHT_SIDE, true);
    secChord->add(cb);
    inTx(score.get(), [&](Transaction& tx) { EditParentheses::addParenthesesToItems(tx, { cb }); });
    score->doLayout();
    const double cbXPass1 = cb->pos().x();
    score->setLayoutAll();
    score->doLayout();
    EXPECT_NEAR(cb->pos().x(), cbXPass1, 1e-3);

    // Range copy/paste into Measure 2 + XML roundtrip
    score->deselectAll();
    score->select(m1, SelectType::RANGE, 0);
    muse::ByteArray clipData = score->selection().mimeData();
    ASSERT_FALSE(clipData.empty());
    score->deselectAll();
    score->select(m2, SelectType::RANGE, 0);
    inTx(score.get(), [&](Transaction& tx) { Paste::pasteStaffList(tx, score.get(), clipData); });
    score->doLayout();

    auto [reloaded, savedXml] = saveAndReload(score.get(), u"direct_hosts_roundtrip.mscx");
    ASSERT_TRUE(reloaded);
    reloaded->doLayout();
    Segment* rSeg0 = reloaded->firstMeasure()->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(rSeg0);
    bool foundReloadedDyn = false;
    for (EngravingItem* a : rSeg0->annotations()) {
        if (a && a->isDynamic()) {
            ASSERT_TRUE(a->leftParen() && a->rightParen());
            EXPECT_EQ(a->leftParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);
            foundReloadedDyn = true;
        }
    }
    EXPECT_TRUE(foundReloadedDyn);
}

TEST_F(Engraving_ParenthesesTests, spannersEndpointsLinesBendsAndSystemBreakRepeat)
{
    const std::string xml = makeSingleStaffXml(
        "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><durationType>half</durationType><Note><pitch>60</pitch><tpc>14</tpc></Note></Chord>"
        "<Chord><durationType>half</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
        "</voice></Measure>"
        "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
        "<Chord><durationType>half</durationType><Note><pitch>67</pitch><tpc>15</tpc></Note></Chord>"
        "<Chord><durationType>half</durationType><Note><pitch>67</pitch><tpc>15</tpc></Note></Chord>"
        "</voice></Measure>"
        "<Measure><voice>"
        "<Chord><durationType>whole</durationType><Note><pitch>72</pitch><tpc>14</tpc></Note></Chord>"
        "</voice></Measure>");

    std::unique_ptr<MasterScore> score = readXmlScore(xml, u"spanners_multibreak.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    Measure* m3 = m2 ? m2->nextMeasure() : nullptr;
    Chord* c1 = m1->findChord(Fraction(0, 1), 0);
    Chord* c2 = m1->findChord(Fraction(1, 2), 0);
    Chord* c3 = m2->findChord(Fraction(1, 1), 0);
    Chord* c4 = m2->findChord(Fraction(3, 2), 0);
    ASSERT_TRUE(c1 && c2 && c3 && c4 && m3);

    // 1) Slur, Tie, LaissezVib, Glissando, Hairpin, Ottava
    Slur* slur = Factory::createSlur(score->dummy());
    slur->setTrack(0);
    slur->setTrack2(0);
    slur->setTick(c1->tick());
    slur->setTick2(c2->tick());
    slur->setStartElement(c1);
    slur->setEndElement(c2);
    score->addElement(slur);

    Tie* tie = Factory::createTie(c3->notes().front());
    tie->setTrack(0);
    tie->setStartNote(c3->notes().front());
    tie->setEndNote(c4->notes().front());
    c3->notes().front()->setTieFor(tie);
    c4->notes().front()->setTieBack(tie);

    LaissezVib* lv = Factory::createLaissezVib(c2->notes().front());
    lv->setTrack(0);
    lv->setStartNote(c2->notes().front());
    c2->notes().front()->setTieFor(lv);

    Glissando* gliss = Factory::createGlissando(c2->notes().front());
    gliss->setStartElement(c1->notes().front());
    gliss->setEndElement(c2->notes().front());
    gliss->setTick(c1->tick());
    gliss->setTick2(c2->tick());
    gliss->setTrack(0);
    gliss->setTrack2(0);
    score->addElement(gliss);

    Hairpin* hp = Factory::createHairpin(score->dummy());
    hp->setHairpinType(HairpinType::CRESC_HAIRPIN);
    hp->setTick(m1->tick());
    hp->setTick2(m3->endTick());
    hp->setTrack(0);
    hp->setTrack2(0);
    score->addElement(hp);

    Ottava* ottava = Factory::createOttava(score->dummy());
    ottava->setOttavaType(OttavaType::OTTAVA_8VA);
    ottava->setTick(m1->tick());
    ottava->setTick2(m3->endTick());
    ottava->setTrack(0);
    ottava->setTrack2(0);
    score->addElement(ottava);

    score->doLayout();
    ASSERT_FALSE(slur->spannerSegments().empty());
    const PointF slurBaseEnd = slur->frontSegment()->ups(Grip::END).p;

    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { slur, tie, lv, gliss, hp, ottava }, ParenthesisStyle::BRACKET);
    });
    score->doLayout();

    for (EngravingItem* sp : std::initializer_list<EngravingItem*> { slur, tie, lv, gliss, hp, ottava }) {
        ASSERT_TRUE(sp->leftParen() && sp->rightParen()) << sp->typeName();
        EXPECT_GT(sp->leftParen()->ldata()->bbox().height(), 0.0) << sp->typeName();
    }
    EXPECT_NEAR(slur->frontSegment()->ups(Grip::END).p.x(), slurBaseEnd.x(), 1e-4);

    // 2) Sid::parenthesisRepeatAtSystemBreak & per-parenthesis Pid override across BEGIN / MIDDLE / END segments
    ASSERT_GE(hp->spannerSegments().size(), 3u);
    EXPECT_FALSE(score->style().styleB(Sid::parenthesisRepeatAtSystemBreak));
    for (SpannerSegment* seg : hp->spannerSegments()) {
        EXPECT_FALSE(seg->leftParen() || seg->rightParen());
    }

    score->style().set(Sid::parenthesisRepeatAtSystemBreak, true);
    score->styleChanged();
    score->doLayout();
    EXPECT_TRUE(hp->spannerSegments()[0]->rightParen());
    EXPECT_TRUE(hp->spannerSegments()[1]->leftParen() && hp->spannerSegments()[1]->rightParen());
    EXPECT_TRUE(hp->spannerSegments()[2]->leftParen());

    score->style().set(Sid::parenthesisRepeatAtSystemBreak, false);
    score->styleChanged();
    score->doLayout();
    for (SpannerSegment* seg : hp->spannerSegments()) {
        EXPECT_FALSE(seg->leftParen() || seg->rightParen());
    }

    inTx(score.get(), [&](Transaction&) {
        hp->leftParen()->undoChangeProperty(Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK, true, PropertyFlags::UNSTYLED);
    });
    score->doLayout();
    EXPECT_TRUE(hp->spannerSegments()[0]->rightParen());
    EXPECT_TRUE(hp->spannerSegments()[1]->leftParen() && hp->spannerSegments()[1]->rightParen());
    EXPECT_TRUE(hp->spannerSegments()[2]->leftParen());

    inTx(score.get(), [&](Transaction&) {
        hp->leftParen()->undoResetProperty(Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK);
    });
    score->doLayout();
    for (SpannerSegment* seg : hp->spannerSegments()) {
        EXPECT_FALSE(seg->leftParen() || seg->rightParen());
    }

    // 3) Paste copied parenthesis onto SpannerSegment & .mscx roundtrip
    inTx(score.get(), [&](Transaction& tx) { EditParentheses::removeParenthesesFromItems(tx, { hp }); });
    EXPECT_FALSE(hp->leftParen());
    muse::ByteArray clipData = slur->leftParen()->mimeData(PointF());
    score->deselectAll();
    score->select(hp->frontSegment());
    inTx(score.get(), [&](Transaction& tx) { Paste::pasteSymbol(tx, score.get(), clipData, nullptr); });
    ASSERT_TRUE(hp->leftParen() && hp->rightParen());

    auto [reloaded, savedXml] = saveAndReload(score.get(), u"spanners_roundtrip.mscx");
    ASSERT_TRUE(reloaded);
    reloaded->doLayout();
    bool foundReloadedHairpin = false;
    for (const auto& [tick, sp] : reloaded->spanner()) {
        if (sp && sp->isHairpin()) {
            EXPECT_TRUE(sp->leftParen() && sp->rightParen());
            foundReloadedHairpin = true;
        }
    }
    EXPECT_TRUE(foundReloadedHairpin);
}

TEST_F(Engraving_ParenthesesTests, editVoiceFBoxAndNavigationOrder)
{
    std::unique_ptr<MasterScore> score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Chord* chord = m1 ? m1->findChord(Fraction(0, 1), 0) : nullptr;
    ASSERT_TRUE(m1 && chord && !chord->notes().empty());

    // 1) Score::nextElement() / Score::prevElement() symmetric traversal across leftParen -> host -> rightParen
    Note* note = chord->notes().front();
    toggleNotes(score.get(), { note });
    score->doLayout();
    const ParenthesisGroup* grp = note->elementParenthesisGroup();
    ASSERT_TRUE(grp && grp->leftParen() && grp->rightParen());

    score->select(grp->leftParen());
    EngravingItem* fwd1 = score->nextElement();
    ASSERT_TRUE(fwd1);
    score->select(fwd1);
    EngravingItem* bwd1 = score->prevElement();
    EXPECT_EQ(bwd1, grp->leftParen());

    score->select(grp->rightParen());
    EngravingItem* bwdFromRight = score->prevElement();
    ASSERT_TRUE(bwdFromRight);
    score->select(bwdFromRight);
    EXPECT_EQ(score->nextElement(), grp->rightParen());

    // 2) EditVoice::changeSelectedElementsVoice preserves Measure-owned parenthesis group + Undo
    score->select(note);
    inTx(score.get(), [&](Transaction& tx) { EditVoice::changeSelectedElementsVoice(tx, score.get(), 1); });
    score->doLayout();
    Chord* movedVoiceChord = m1->findChord(Fraction(0, 1), 1);
    ASSERT_TRUE(movedVoiceChord && !movedVoiceChord->notes().empty());
    EXPECT_TRUE(movedVoiceChord->notes().front()->elementParenthesisGroup());
    score->undoRedo(true, nullptr);
    score->doLayout();
    EXPECT_TRUE(m1->findChord(Fraction(0, 1), 0)->notes().front()->elementParenthesisGroup());

    // 3) FBox support: parenthesized FretDiagram + embedded Harmony lays out cleanly inside FBox
    MeasureBase* insertedBox = nullptr;
    inTx(score.get(), [&](Transaction& tx) { insertedBox = score->insertBox(tx, ElementType::FBOX, m1); });
    ASSERT_TRUE(insertedBox && insertedBox->isFBox());
    FBox* fbox = toFBox(insertedBox);
    if (fbox->el().empty()) {
        FretDiagram* newFd = Factory::createFretDiagram(fbox);
        newFd->setHarmony(u"C");
        fbox->add(newFd);
    }
    score->doLayout();
    FretDiagram* boxFd = toFretDiagram(fbox->el().front());
    ASSERT_TRUE(boxFd);
    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { boxFd });
        if (boxFd->harmony()) {
            EditParentheses::addParenthesesToItems(tx, { boxFd->harmony() });
        }
    });
    score->doLayout();
    ASSERT_TRUE(boxFd->leftParen() && boxFd->rightParen());
    EXPECT_TRUE(boxFd->leftParen()->ldata()->bbox().isValid());
    EXPECT_GT(fbox->ldata()->bbox().height(), 0.0);
}

TEST_F(Engraving_ParenthesesTests, systemHeaderMirroringAndMultiStaffSignatures)
{
    const std::string xml = makeScoreXml(
        "<Part id=\"1\">"
        "<Staff id=\"1\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>"
        "<Staff id=\"2\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType><defaultClef>F</defaultClef></Staff>"
        "<Instrument id=\"piano\"/></Part>"
        "<Part id=\"2\"><Staff id=\"3\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>"
        "<Instrument id=\"violin\"/></Part>"
        "<Staff id=\"1\">"
        "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
        "<KeySig><concertKey>2</concertKey></KeySig><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><durationType>whole</durationType><Note><pitch>72</pitch><tpc>14</tpc></Note></Chord>"
        "</voice></Measure>"
        "<Measure><voice>"
        "<Chord><durationType>whole</durationType><Note><pitch>74</pitch><tpc>16</tpc></Note></Chord>"
        "</voice></Measure>"
        "<Measure><voice>"
        "<Chord><durationType>whole</durationType><Note><pitch>76</pitch><tpc>18</tpc></Note></Chord>"
        "</voice></Measure></Staff>"
        "<Staff id=\"2\">"
        "<Measure><voice><KeySig><concertKey>2</concertKey></KeySig><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><durationType>whole</durationType><Note><pitch>48</pitch><tpc>14</tpc></Note></Chord></voice></Measure>"
        "<Measure><voice><Chord><durationType>whole</durationType><Note><pitch>43</pitch><tpc>15</tpc></Note></Chord></voice></Measure>"
        "<Measure><voice><Chord><durationType>whole</durationType><Note><pitch>45</pitch><tpc>17</tpc></Note></Chord></voice></Measure>"
        "</Staff>"
        "<Staff id=\"3\">"
        "<Measure><voice><KeySig><concertKey>2</concertKey></KeySig><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Rest><durationType>measure</durationType><duration>4/4</duration></Rest></voice></Measure>"
        "<Measure><voice><Rest><durationType>measure</durationType><duration>4/4</duration></Rest></voice></Measure>"
        "<Measure><voice><Chord><durationType>whole</durationType><Note><pitch>69</pitch><tpc>17</tpc></Note></Chord></voice></Measure>"
        "</Staff>");

    std::unique_ptr<MasterScore> score = readXmlScore(xml, u"sys_header_mirroring.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    ASSERT_TRUE(m1 && m2);
    const double sp = score->style().spatium();

    // 1) Cross-instrument EndBarLine group at system end aligns barline with measure right edge
    Segment* endBlSeg = m1->findSegmentR(SegmentType::EndBarLine, m1->ticks());
    ASSERT_TRUE(endBlSeg);
    EngravingItem* blStaff0 = endBlSeg->element(0);
    EngravingItem* blStaff2 = endBlSeg->element(2 * VOICES);
    ASSERT_TRUE(blStaff0 && blStaff2);
    inTx(score.get(), [&](Transaction& tx) { EditParentheses::addParenthesesToItems(tx, { blStaff0, blStaff2 }); });
    score->doLayout();
    const ParenthesisGroup* blGrp = m1->findParenthesisGroupForItem(blStaff0);
    ASSERT_TRUE(blGrp && blGrp == m1->findParenthesisGroupForItem(blStaff2));
    EXPECT_GT(blGrp->leftParen()->ldata()->height(), 8.0 * sp);
    EXPECT_LE(endBlSeg->x() + blStaff0->ldata()->bbox().right(), m1->width() + 0.05 * sp);
    EXPECT_GT(blGrp->rightParen()->pageBoundingRect().right(), m1->pageBoundingRect().right());

    // 2) System-header mirroring: canonical Measure 1 defaults to repeatAtSystemBreak=false;
    //    targeting System 2's generated HeaderClef/KeySig redirects to Measure 1 and enables repeatAtSystemBreak=true
    Segment* sys2HdrClefSeg = m2->findFirstR(SegmentType::HeaderClef, Fraction(0, 1));
    Segment* sys2HdrKsSeg = m2->findFirstR(SegmentType::KeySig, Fraction(0, 1));
    ASSERT_TRUE(sys2HdrClefSeg && sys2HdrKsSeg);
    EngravingItem* sys2Clef = sys2HdrClefSeg->element(0);
    EngravingItem* sys2Ks = sys2HdrKsSeg->element(0);
    ASSERT_TRUE(sys2Clef && sys2Ks && sys2Clef->generated() && sys2Ks->generated());
    EngravingItem* srcClef = EditParentheses::canonicalTarget(sys2Clef);
    EngravingItem* srcKs = EditParentheses::canonicalTarget(sys2Ks);
    EXPECT_NE(srcClef, sys2Clef);
    EXPECT_NE(srcKs, sys2Ks);
    EXPECT_EQ(srcClef->findMeasure(), m1);

    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { srcClef, srcKs }, ParenthesisStyle::BRACKET);
    });
    score->doLayout();
    EXPECT_TRUE(m1->findParenthesisGroupForItem(srcClef));
    EXPECT_FALSE(m2->findParenthesisGroupForItem(sys2Clef));

    inTx(score.get(), [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { sys2Clef, sys2Ks }, ParenthesisStyle::BRACKET);
    });
    score->doLayout();
    const ParenthesisGroup* canonHdrGrp = m1->findParenthesisGroupForItem(srcClef);
    const ParenthesisGroup* mirrorHdrGrp = m2->findParenthesisGroupForItem(sys2Clef);
    ASSERT_TRUE(canonHdrGrp && mirrorHdrGrp);
    EXPECT_FALSE(canonHdrGrp->leftParen()->generated());
    EXPECT_TRUE(canonHdrGrp->leftParen()->repeatAtSystemBreak());
    EXPECT_TRUE(mirrorHdrGrp->leftParen()->generated());
    EXPECT_FALSE(mirrorHdrGrp->leftParen()->selectable());
    EXPECT_EQ(mirrorHdrGrp->leftParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);

    auto [reloaded, savedXml] = saveAndReload(score.get(), u"sys_header_mirror_roundtrip.mscx");
    ASSERT_TRUE(reloaded);
    // Only the 2 canonical Measure 1 groups (EndBarLine + HeaderClef/KeySig) are serialized; System 2 mirror is regenerated
    EXPECT_EQ(countXmlOccurrences(savedXml, "<ParenGroup"), 2u);
    reloaded->doLayout();
    Measure* rM2 = reloaded->firstMeasure()->nextMeasure();
    ASSERT_TRUE(rM2 && rM2->parenthesisGroups()->size() == 1u);
    EXPECT_TRUE(rM2->parenthesisGroups()->front()->anyParen()->generated());

    // 3) Part / Excerpt with a leading MultiMeasureRest in System 1 still mirrors HeaderClef + KeySig onto System 2
    Excerpt* violinExcerpt = Excerpt::createExcerptsFromParts({ score->parts().back() }, score.get()).front();
    ASSERT_TRUE(violinExcerpt);
    inTx(score.get(), [&](Transaction&) { score->initAndAddExcerpt(violinExcerpt, false); });
    Score* exScore = violinExcerpt->excerptScore();
    ASSERT_TRUE(exScore && exScore->style().styleB(Sid::createMultiMeasureRests));

    Measure* exM1 = exScore->firstMeasure();
    Measure* exM2 = exM1 ? exM1->nextMeasure() : nullptr;
    Measure* exM3 = exM2 ? exM2->nextMeasure() : nullptr;
    ASSERT_TRUE(exM1 && exM2 && exM3);
    LayoutBreak* lb = Factory::createLayoutBreak(exM2);
    lb->setTrack(0);
    lb->setLayoutBreakType(LayoutBreakType::LINE);
    exM2->add(lb);
    exScore->setLayoutAll();
    exScore->doLayout();
    ASSERT_TRUE(exM1->hasMMRest());
    ASSERT_GE(exScore->systems().size(), 2u);

    Segment* exSys2ClefSeg = exM3->findFirstR(SegmentType::HeaderClef, Fraction(0, 1));
    Segment* exSys2KsSeg = exM3->findFirstR(SegmentType::KeySig, Fraction(0, 1));
    ASSERT_TRUE(exSys2ClefSeg && exSys2KsSeg && exSys2ClefSeg->element(0) && exSys2KsSeg->element(0));
    inTx(exScore, [&](Transaction& tx) {
        EditParentheses::addParenthesesToItems(tx, { exSys2ClefSeg->element(0), exSys2KsSeg->element(0) }, ParenthesisStyle::BRACKET);
    });
    exScore->doLayout();
    const ParenthesisGroup* exMirrorGrp = exM3->findParenthesisGroupForItem(exSys2ClefSeg->element(0));
    ASSERT_TRUE(exMirrorGrp && exMirrorGrp->leftParen());
    EXPECT_TRUE(exMirrorGrp->leftParen()->generated());
    EXPECT_EQ(exMirrorGrp->leftParen()->parenthesisStyle(), ParenthesisStyle::BRACKET);

    // 4) Courtesy group Clef + KeySig + TimeSig (with internal parens) retains all 3 elements across styleChanged()
    Segment* m2TsSeg = m2->getSegmentR(SegmentType::TimeSig, Fraction(0, 1));
    TimeSig* m2Ts = Factory::createTimeSig(m2TsSeg);
    m2Ts->setSig(Fraction(5, 8), TimeSigType::NORMAL);
    m2Ts->setNumeratorString(u"(3+2)");
    m2Ts->setTrack(0);
    m2TsSeg->add(m2Ts);
    Segment* m1ClefSeg = m1->getSegmentR(SegmentType::Clef, m1->ticks());
    Clef* m2Clef = Factory::createClef(m1ClefSeg);
    m2Clef->setClefType(ClefType::G_1);
    m2Clef->setTrack(0);
    m1ClefSeg->add(m2Clef);
    KeySig* m2NewKs = Factory::createKeySig(sys2HdrKsSeg);
    m2NewKs->setKey(Key::A);
    m2NewKs->setTrack(0);
    m2NewKs->setGenerated(false);
    sys2HdrKsSeg->remove(sys2Ks);
    sys2HdrKsSeg->add(m2NewKs);
    score->setLayoutAll();
    score->doLayout();

    Segment* ksAnn = m1->findSegmentR(SegmentType::KeySigAnnounce, m1->ticks());
    Segment* tsAnn = m1->findSegmentR(SegmentType::TimeSigAnnounce, m1->ticks());
    ASSERT_TRUE(ksAnn && tsAnn && ksAnn->element(0) && tsAnn->element(0));
    inTx(score.get(), [&](Transaction&) {
        EditParentheses::addParenthesisGroup(m1, { m2Clef, ksAnn->element(0), tsAnn->element(0) }, false, false);
    });
    score->style().set(Sid::smallParens, true);
    score->styleChanged();
    score->doLayout();
    score->style().set(Sid::parenthesisTimeSigUseSmuflSym, false);
    score->styleChanged();
    score->doLayout();
    const ParenthesisGroup* courtesyGrp = m1->findParenthesisGroupForItem(m2Clef);
    ASSERT_TRUE(courtesyGrp);
    EXPECT_EQ(courtesyGrp->size(), 3u);
}

TEST_F(Engraving_ParenthesesTests, slurHairpinAndCrossStaffArpeggioLayout)
{
    const std::string xml = makeScoreXml(
        "<Part id=\"1\">"
        "<Staff id=\"1\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>"
        "<Staff id=\"2\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType><defaultClef>F</defaultClef></Staff>"
        "<Instrument id=\"piano\"/></Part>"
        "<Part id=\"2\"><Staff id=\"3\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>"
        "<Instrument id=\"violin\"/></Part>"
        "<Staff id=\"1\">"
        "<Measure><voice><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Beam id=\"1\"/>"
        "<Chord><BeamMode>begin</BeamMode><durationType>eighth</durationType><Note><pitch>72</pitch><tpc>14</tpc></Note></Chord>"
        "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>74</pitch><tpc>16</tpc></Note></Chord>"
        "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>76</pitch><tpc>18</tpc></Note></Chord>"
        "<Chord><BeamMode>end</BeamMode><durationType>eighth</durationType><Note><pitch>77</pitch><tpc>13</tpc></Note></Chord>"
        "<Chord><durationType>quarter</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
        "<Chord><durationType>quarter</durationType><Note><pitch>67</pitch><tpc>15</tpc></Note></Chord>"
        "</voice></Measure></Staff>"
        "<Staff id=\"2\">"
        "<Measure><voice><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><durationType>half</durationType><Note><pitch>48</pitch><tpc>14</tpc></Note></Chord>"
        "<Rest><durationType>half</durationType></Rest></voice></Measure></Staff>"
        "<Staff id=\"3\">"
        "<Measure><voice><TimeSig><sigN>4</sigN><sigD>4</sigD></TimeSig>"
        "<Chord><durationType>whole</durationType><Note><pitch>67</pitch><tpc>15</tpc></Note></Chord></voice></Measure></Staff>");

    std::unique_ptr<MasterScore> score = readXmlScore(xml, u"slur_hairpin_arpeggio.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    const double sp = score->style().spatium();

    // 1) Hairpin parentheses do not alter single-staff Y or grand-staff gap centering
    Hairpin* hp = Factory::createHairpin(score->dummy());
    hp->setTrack(0);
    hp->setTick(m1->tick());
    hp->setTicks(m1->ticks());
    Hairpin* hpSingle = Factory::createHairpin(score->dummy());
    hpSingle->setTrack(2 * VOICES);
    hpSingle->setTick(m1->tick());
    hpSingle->setTicks(m1->ticks());
    inTx(score.get(), [&](Transaction&) {
        score->undoAddElement(hp);
        score->undoAddElement(hpSingle);
    });
    score->doLayout();
    ASSERT_FALSE(hp->spannerSegments().empty() || hpSingle->spannerSegments().empty());
    const System* sys1 = score->systems().front();
    const double hpGapRelBefore = hp->frontSegment()->pos().y() - 0.5 * (sys1->staff(1)->y() - sys1->staff(0)->y());
    const double hpSingleYBefore = hpSingle->frontSegment()->pos().y();
    inTx(score.get(), [&](Transaction& tx) { EditParentheses::addParenthesesToItems(tx, { hp, hpSingle }); });
    score->doLayout();
    sys1 = score->systems().front();
    const double hpGapRelAfter = hp->frontSegment()->pos().y() - 0.5 * (sys1->staff(1)->y() - sys1->staff(0)->y());
    EXPECT_NEAR(hpGapRelAfter, hpGapRelBefore, 1e-3);
    EXPECT_NEAR(hpSingle->frontSegment()->pos().y(), hpSingleYBefore, 1e-3);

    // 2) Cross-staff Arpeggio with parentheses spans both staves without inflating inter-staff spacing
    Chord* chBeamStart = m1->findChord(Fraction(0, 1), 0);
    Chord* chBeamEnd = m1->findChord(Fraction(3, 8), 0);
    Chord* chStemStart = m1->findChord(Fraction(1, 2), 0);
    Chord* chStemEnd = m1->findChord(Fraction(3, 4), 0);
    ASSERT_TRUE(chBeamStart && chBeamEnd && chStemStart && chStemEnd);

    Arpeggio* crossArp = Factory::createArpeggio(chBeamStart);
    crossArp->setTrack(chBeamStart->track());
    crossArp->setSpan(VOICES + 1);
    chBeamStart->add(crossArp);
    score->setLayoutAll();
    score->doLayout();
    const double staffGapBeforeArpParens = score->systems().front()->staff(1)->y() - score->systems().front()->staff(0)->y();

    inTx(score.get(), [&](Transaction& tx) { EditParentheses::addParenthesesToItems(tx, { crossArp }); });
    score->setLayoutAll();
    score->doLayout();
    ASSERT_TRUE(crossArp->leftParen() && crossArp->rightParen());
    EXPECT_GT(crossArp->leftParen()->ldata()->height(), 8.0 * sp);
    const double staffGapAfterArpParens = score->systems().front()->staff(1)->y() - score->systems().front()->staff(0)->y();
    EXPECT_NEAR(staffGapAfterArpParens, staffGapBeforeArpParens, 0.5 * sp);

    // 3) Slur over beam lifts endpoints cleanly for parentheses while preserving user drag offsets,
    //    and stem-side unbeamed slurs clear stems and noteheads
    Slur* beamSlur = Factory::createSlur(score->dummy());
    beamSlur->setTrack(0);
    beamSlur->setTrack2(0);
    beamSlur->setTick(chBeamStart->tick());
    beamSlur->setTick2(chBeamEnd->tick());
    beamSlur->setStartElement(chBeamStart);
    beamSlur->setEndElement(chBeamEnd);
    beamSlur->setSlurDirection(DirectionV::DOWN); // same side as downward stems & beam

    Slur* stemSlur = Factory::createSlur(score->dummy());
    stemSlur->setTrack(0);
    stemSlur->setTrack2(0);
    stemSlur->setTick(chStemStart->tick());
    stemSlur->setTick2(chStemEnd->tick());
    stemSlur->setStartElement(chStemStart);
    stemSlur->setEndElement(chStemEnd);
    stemSlur->setSlurDirection(DirectionV::UP); // same side as upward stems

    inTx(score.get(), [&](Transaction&) {
        score->undoAddElement(beamSlur);
        score->undoAddElement(stemSlur);
    });
    score->doLayout();
    const double beamSlurStartYBefore = beamSlur->frontSegment()->ups(Grip::START).p.y();

    inTx(score.get(), [&](Transaction& tx) { EditParentheses::addParenthesesToItems(tx, { beamSlur, stemSlur }); });
    score->doLayout();
    ASSERT_TRUE(beamSlur->leftParen() && beamSlur->rightParen());
    ASSERT_TRUE(stemSlur->leftParen() && stemSlur->rightParen());
    EXPECT_GT(beamSlur->frontSegment()->ups(Grip::START).p.y(), beamSlurStartYBefore);
    EXPECT_FALSE(stemSlur->leftParen()->pageBoundingRect().intersects(chStemStart->notes().back()->pageBoundingRect()));

    // Manual endpoint drag moves the parenthesis with the slur endpoint instead of snapping away
    const double leftParenYBeforeDrag = beamSlur->leftParen()->pageBoundingRect().center().y();
    beamSlur->frontSegment()->ups(Grip::START).off = PointF(0.0, -1.5 * sp);
    score->setLayoutAll();
    score->doLayout();
    EXPECT_NEAR(beamSlur->leftParen()->pageBoundingRect().center().y(), leftParenYBeforeDrag - 1.5 * sp, 0.25 * sp);
}
