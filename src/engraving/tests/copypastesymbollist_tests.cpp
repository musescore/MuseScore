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

#include <gtest/gtest.h>

#include <QMimeData>

#include "engraving/internal/qmimedataadapter.h"

#include "engraving/dom/breath.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/layoutbreak.h"
#include "engraving/dom/lyrics.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/slur.h"

#include "engraving/editing/paste.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

#include "log.h"

using namespace mu::engraving;

static const muse::io::path_t CPSYMBOLLIST_DATA_DIR("copypastesymbollist_data/");

class Engraving_CopyPasteSymbolListTests : public ::testing::Test
{
protected:
    void copypastecommon(MasterScore*, const muse::io::path_t&);
    void copypaste(const muse::io::path_t&, ElementType);
    void copypastepart(const muse::io::path_t&, ElementType);
    void copypastedifferentvoice(const muse::io::path_t&, ElementType);
    void copypasteLyricsAcrossSymbol(const std::function<EngravingItem* (MasterScore*, Chord*)>& addSymbol);
};

//---------------------------------------------------------
//   copy and paste to first chord in measure 4
//---------------------------------------------------------
void Engraving_CopyPasteSymbolListTests::copypastecommon(MasterScore* score, const muse::io::path_t& filename)
{
    // copy selection to clipboard
    EXPECT_TRUE(score->selection().canCopy());
    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeType, score->selection().mimeData().toQByteArray());

    // select first chord in 5th measure
    Measure* m = score->firstMeasure();
    for (int i=0; i < 4; i++) {
        m = m->nextMeasure();
    }
    score->select(m->first()->element(0));

    score->startCmd(TranslatableString::untranslatable("Copy/paste symbol tests"));
    if (!mimeData->hasFormat(mimeSymbolListFormat)) {
        LOGD("wrong type mime data");
        return;
    }

    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();
    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, filename + ".mscx",
                                            CPSYMBOLLIST_DATA_DIR + filename + "-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
//    select all elements of type and copy paste
//---------------------------------------------------------
void Engraving_CopyPasteSymbolListTests::copypaste(const muse::io::path_t& filename, ElementType type)
{
    MasterScore* score = ScoreRW::readScore(CPSYMBOLLIST_DATA_DIR + filename + ".mscx");
    ASSERT_TRUE(score);

    EngravingItem* el = Factory::createItem(type, score->dummy());
    score->selectSimilar(el, false);
    delete el;

    copypastecommon(score, filename);
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteArticulation)
{
    copypaste("copypastesymbollist-articulation", ElementType::ARTICULATION);
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteOrnament)
{
    copypaste("copypastesymbollist-ornament", ElementType::ORNAMENT);
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteChordNames)
{
    copypaste("copypastesymbollist-chordnames", ElementType::HARMONY);
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteChordNames1)
{
    copypaste("copypastesymbollist-chordnames-01", ElementType::HARMONY);
}

TEST_F(Engraving_CopyPasteSymbolListTests, DISABLED_copypasteFiguredBass)
{
    copypaste("copypastesymbollist-figuredbass", ElementType::FIGURED_BASS);
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteLyrics)
{
    copypaste("copypastesymbollist-lyrics", ElementType::LYRICS);
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteStaffText)
{
    copypaste("copypastesymbollist-stafftext", ElementType::STAFF_TEXT);
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteSticking)
{
    copypaste("copypastesymbollist-sticking", ElementType::STICKING);
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteTremoloSingleChord)
{
    copypaste("copypastesymbollist-tremolo-single-chord", ElementType::TREMOLO_SINGLECHORD);
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteArticulationRest)
{
    copypaste("copypastesymbollist-articulation-rest", ElementType::ARTICULATION);
}

TEST_F(Engraving_CopyPasteSymbolListTests, DISABLED_copypasteFermataRest)
{
    copypaste("copypastesymbollist-fermata-rest", ElementType::ARTICULATION);
}

//---------------------------------------------------------
//    select all elements of type in 2 first measures
//    in the first staff and copy paste
//---------------------------------------------------------
void Engraving_CopyPasteSymbolListTests::copypastepart(const muse::io::path_t& filename, ElementType type)
{
    MasterScore* score = ScoreRW::readScore(CPSYMBOLLIST_DATA_DIR + filename + ".mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    //select all
    score->select(score->firstMeasure());
    score->select(score->firstMeasure()->nextMeasure(), SelectType::RANGE);

    EngravingItem* el = Factory::createItem(type, score->dummy());
    score->selectSimilarInRange(el);
    delete el;

    copypastecommon(score, filename);
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteRange)
{
    copypastepart("copypastesymbollist-range", ElementType::ARTICULATION);
}

//---------------------------------------------------------
//    select all elements of type in 2 first measures
//    in both staves and copy paste
//---------------------------------------------------------
void Engraving_CopyPasteSymbolListTests::copypastedifferentvoice(const muse::io::path_t& filename, ElementType type)
{
    MasterScore* score = ScoreRW::readScore(CPSYMBOLLIST_DATA_DIR + filename + ".mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    //select all
    score->select(score->firstMeasure());
    score->select(score->firstMeasure()->nextMeasure(), SelectType::RANGE, 1);

    EngravingItem* el = Factory::createItem(type, score->dummy());
    score->selectSimilarInRange(el);
    delete el;

    copypastecommon(score, filename);
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteRange1)
{
    copypastedifferentvoice("copypastesymbollist-range-01", ElementType::ARTICULATION);
}

//---------------------------------------------------------
//    Lyrics are pasted by chord distance (segDelta). Another symbol selected
//    between two lyrics must not shift the second lyric to an earlier chord,
//    nor make it be dropped (e.g. a Breath on a non-ChordRest segment).
//
//    Source (measure 1): half note (lyric "Nel"), quarter (the symbol), quarter (lyric "zo").
//    Destination (measure 5): four quarters; "zo" must land on the 3rd one.
//---------------------------------------------------------
void Engraving_CopyPasteSymbolListTests::copypasteLyricsAcrossSymbol(
    const std::function<EngravingItem* (MasterScore*, Chord*)>& addSymbol)
{
    MasterScore* score = ScoreRW::readScore(CPSYMBOLLIST_DATA_DIR + "copypastesymbollist-lyrics.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Segment* s0 = m1->first(SegmentType::ChordRest);
    Segment* s1 = s0->next(SegmentType::ChordRest);
    Segment* s2 = s1->next(SegmentType::ChordRest);
    ASSERT_TRUE(s0 && s1 && s2);
    Lyrics* lyricA = toChord(s0->element(0))->lyrics().front();
    Lyrics* lyricB = toChord(s2->element(0))->lyrics().front();

    score->startCmd(TranslatableString::untranslatable("Copy/paste symbol tests"));
    EngravingItem* symbol = addSymbol(score, toChord(s1->element(0)));
    score->endCmd();
    ASSERT_TRUE(symbol);

    score->select(lyricA, SelectType::SINGLE);
    score->select(symbol, SelectType::ADD);
    score->select(lyricB, SelectType::ADD);
    ASSERT_EQ(score->selection().mimeType(), mimeSymbolListFormat);

    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeSymbolListFormat, score->selection().mimeData().toQByteArray());

    Measure* m5 = m1;
    for (int i = 0; i < 4; ++i) {
        m5 = m5->nextMeasure();
        ASSERT_TRUE(m5);
    }
    score->select(m5->first(SegmentType::ChordRest)->element(0));

    score->startCmd(TranslatableString::untranslatable("Copy/paste symbol tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    std::vector<std::pair<String, Fraction> > pasted;
    for (Segment* s = m5->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        ChordRest* cr = s->cr(0);
        if (cr && cr->isChord()) {
            for (Lyrics* l : toChord(cr)->lyrics()) {
                pasted.emplace_back(l->plainText(), s->rtick());
            }
        }
    }

    ASSERT_EQ(pasted.size(), 2);
    EXPECT_EQ(pasted[0].first, u"Nel");
    EXPECT_EQ(pasted[0].second, Fraction(0, 1));
    EXPECT_EQ(pasted[1].first, u"zo");
    EXPECT_EQ(pasted[1].second, Fraction(1, 2));

    delete mimeData;
    delete score;
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteLyricsAcrossDynamic)
{
    copypasteLyricsAcrossSymbol([](MasterScore* score, Chord* chord) -> EngravingItem* {
        Dynamic* dynamic = Factory::createDynamic(score->dummy());
        dynamic->setDynamicType(DynamicType::F);
        dynamic->setTrack(0);
        dynamic->setOwnershipParent(chord->segment());
        score->undoAddElement(dynamic);
        return dynamic;
    });
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteLyricsAcrossBreath)
{
    copypasteLyricsAcrossSymbol([](MasterScore* score, Chord* chord) -> EngravingItem* {
        // Breath segment is not a ChordRest segment
        Segment* breathSeg = chord->measure()->undoGetSegment(SegmentType::Breath, chord->tick());
        Breath* breath = Factory::createBreath(breathSeg);
        breath->setSymId(SymId::breathMarkComma);
        breath->setTrack(0);
        breath->setOwnershipParent(breathSeg);
        score->undoAddElement(breath);
        return breath;
    });
}

//---------------------------------------------------------
//    copying several segments of the same spanner must
//    write (and therefore paste) the spanner only once
//---------------------------------------------------------
TEST_F(Engraving_CopyPasteSymbolListTests, copypasteSpannerAcrossSystemBreak)
{
    MasterScore* score = ScoreRW::readScore(CPSYMBOLLIST_DATA_DIR + "copypastesymbollist-articulation.mscx");
    ASSERT_TRUE(score);

    // Hairpin over measures 1-3, with a line break after measure 1
    Hairpin* hairpin = Factory::createHairpin(score->dummy());
    hairpin->setTrack(0);
    hairpin->setTrack2(0);
    hairpin->setTick(Fraction(0, 1));
    hairpin->setTicks(Fraction(3, 1));
    score->addSpanner(hairpin);

    Measure* first = score->firstMeasure();
    LayoutBreak* lineBreak = Factory::createLayoutBreak(first);
    lineBreak->setLayoutBreakType(LayoutBreakType::LINE);
    lineBreak->setTrack(0);
    score->undoAddElement(lineBreak);
    score->doLayout();

    ASSERT_GE(hairpin->spannerSegments().size(), 2u);

    // Select both segments (as "Select similar" does)
    score->select(hairpin->spannerSegments().at(0), SelectType::SINGLE);
    score->select(hairpin->spannerSegments().at(1), SelectType::ADD);
    ASSERT_EQ(score->selection().elements().size(), 2u);

    const String mimeType = score->selection().mimeType();
    ASSERT_EQ(mimeType, String::fromAscii(mimeSymbolListFormat));
    const muse::ByteArray data = score->selection().mimeData();

    const String xml = String::fromUtf8(data);
    size_t count = 0;
    for (size_t pos = xml.indexOf(u"<HairPin"); pos != muse::nidx; pos = xml.indexOf(u"<HairPin", pos + 1)) {
        ++count;
    }
    EXPECT_EQ(count, 1u);

    // Paste at measure 5: exactly one new hairpin
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(mimeType, data.toQByteArray());

    Measure* m = first;
    for (int i = 0; i < 4; ++i) {
        m = m->nextMeasure();
    }
    score->select(m->first()->element(0));

    score->startCmd(TranslatableString::untranslatable("Copy/paste symbol tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    size_t hairpins = 0;
    for (const auto& [tick, sp] : score->spanner()) {
        if (sp->isHairpin()) {
            ++hairpins;
        }
    }
    EXPECT_EQ(hairpins, 2u);

    delete mimeData;
    delete score;
}

static EngravingItem* selectableElement(ChordRest* chordRest)
{
    if (chordRest->isChord()) {
        return toChord(chordRest)->upNote();
    }
    return chordRest;
}

//! Add a slur from start to end and copy it as a list
static QMimeData* copySlur(MasterScore* score, ChordRest* start, ChordRest* end)
{
    score->startCmd(TranslatableString::untranslatable("Copy/paste symbol tests - add slur"));
    Slur* slur = score->addSlur(start, end, nullptr);
    score->endCmd();
    score->doLayout();

    // one selected element would be copied as itself instead of as a list
    score->select(selectableElement(start), SelectType::ADD);
    score->select(slur->frontSegment(), SelectType::ADD);

    QMimeData* mimeData = new QMimeData;
    mimeData->setData(score->selection().mimeType(), score->selection().mimeData().toQByteArray());
    return mimeData;
}

//! Copy a list with a slur over the first three chords of the score
static QMimeData* copySlur(MasterScore* score)
{
    Segment* first = score->firstMeasure()->first(SegmentType::ChordRest);
    Segment* third = first->next(SegmentType::ChordRest)->next(SegmentType::ChordRest);
    return copySlur(score, toChordRest(first->element(0)), toChordRest(third->element(0)));
}

static void pasteAt(MasterScore* score, const QMimeData* mimeData, EngravingItem* destination)
{
    score->deselectAll();
    score->select(destination);
    score->startCmd(TranslatableString::untranslatable("Copy/paste symbol tests - paste"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();
    score->doLayout();
}

static std::vector<const Slur*> slursStartingAt(const Score* score, const Fraction& tick)
{
    std::vector<const Slur*> slurs;
    for (const auto& [startTick, spanner] : score->spanner()) {
        if (spanner->isSlur() && spanner->tick() == tick) {
            slurs.push_back(toSlur(spanner));
        }
    }
    return slurs;
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteSlur)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();
    QMimeData* mimeData = copySlur(score);
    ASSERT_TRUE(mimeData->hasFormat(mimeSymbolListFormat));

    Segment* first = score->firstMeasure()->nextMeasure()->nextMeasure()->nextMeasure()->first(SegmentType::ChordRest);
    Segment* third = first->next(SegmentType::ChordRest)->next(SegmentType::ChordRest);
    pasteAt(score, mimeData, toChord(first->element(0))->upNote());

    //! [EXPECT] A slur over the first three chords of the fourth measure
    const std::vector<const Slur*> slurs = slursStartingAt(score, first->tick());
    ASSERT_EQ(slurs.size(), 1u);
    EXPECT_EQ(slurs.front()->startElement(), first->element(0));
    EXPECT_EQ(slurs.front()->endElement(), third->element(0));
    EXPECT_EQ(slurs.front()->tick2(), third->tick());

    delete mimeData;
    delete score;
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteSlurWithoutPlaceForItsEnd)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();
    QMimeData* mimeData = copySlur(score);
    ASSERT_TRUE(mimeData->hasFormat(mimeSymbolListFormat));
    const size_t spannerCount = score->spanner().size();

    Segment* lastSegment = score->lastMeasure()->last(SegmentType::ChordRest);
    ASSERT_TRUE(lastSegment);
    ChordRest* last = toChordRest(lastSegment->element(0));
    ASSERT_TRUE(last);
    pasteAt(score, mimeData, last->isChord() ? static_cast<EngravingItem*>(toChord(last)->upNote()) : last);

    //! [EXPECT] No slur is added: there is no chord where it would end
    EXPECT_EQ(score->spanner().size(), spannerCount);

    delete mimeData;
    delete score;
}

//! The first three segments of the measure
static std::vector<Segment*> threeSegments(const Measure* measure)
{
    Segment* first = measure->first(SegmentType::ChordRest);
    Segment* second = first->next(SegmentType::ChordRest);
    return { first, second, second->next(SegmentType::ChordRest) };
}

static void makeRests(MasterScore* score, const std::vector<Segment*>& segments, const std::vector<size_t>& indexes)
{
    score->startCmd(TranslatableString::untranslatable("Copy/paste symbol tests - add rests"));
    for (size_t index : indexes) {
        score->deleteItem(toChord(segments.at(index)->element(0))->upNote());
    }
    score->endCmd();
    score->doLayout();
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteSlurOntoRests)
{
    //! The first and the last of the three chords, then each of them alone. They are rests
    //! at the destination only, or at the source too
    const std::vector<std::vector<size_t> > restCases { { 0, 2 }, { 0 }, { 2 } };

    for (const bool restsInSource : { false, true }) {
        for (const std::vector<size_t>& restIndexes : restCases) {
            SCOPED_TRACE(testing::Message() << "rests in source: " << restsInSource << ", rest indexes starting with "
                                            << restIndexes.front() << ", count " << restIndexes.size());

            MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
            ASSERT_TRUE(score);
            score->doLayout();

            const std::vector<Segment*> source = threeSegments(score->firstMeasure());
            const std::vector<Segment*> destination = threeSegments(score->firstMeasure()->nextMeasure()->nextMeasure()->nextMeasure());
            makeRests(score, destination, restIndexes);
            if (restsInSource) {
                makeRests(score, source, restIndexes);
                for (size_t index : restIndexes) {
                    ASSERT_TRUE(source.at(index)->element(0)->isRest());
                }
            }
            for (size_t index : restIndexes) {
                ASSERT_TRUE(destination.at(index)->element(0)->isRest());
            }

            QMimeData* mimeData = copySlur(score, toChordRest(source.front()->element(0)), toChordRest(source.back()->element(0)));
            pasteAt(score, mimeData, selectableElement(toChordRest(destination.front()->element(0))));

            //! [EXPECT] The slur is attached to whatever is there, chord or rest
            const std::vector<const Slur*> slurs = slursStartingAt(score, destination.front()->tick());
            ASSERT_EQ(slurs.size(), 1u);
            EXPECT_EQ(slurs.front()->startElement(), destination.front()->element(0));
            EXPECT_EQ(slurs.front()->endElement(), destination.back()->element(0));
            EXPECT_EQ(slurs.front()->tick2(), destination.back()->tick());

            delete mimeData;
            delete score;
        }
    }
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteCrossStaffSlur)
{
    //! A piano, a flute and an oboe. The slur goes from the upper to the lower piano staff
    MasterScore* score = ScoreRW::readScore(CPSYMBOLLIST_DATA_DIR + u"copypastesymbollist-slur-parts.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    const track_idx_t lowerPianoTrack = VOICES;
    const track_idx_t fluteTrack = 2 * VOICES;

    Segment* first = score->firstMeasure()->first(SegmentType::ChordRest);
    Segment* second = first->next(SegmentType::ChordRest);
    QMimeData* mimeData = copySlur(score, toChordRest(first->element(0)), toChordRest(second->element(lowerPianoTrack)));

    Segment* destination = score->firstMeasure()->nextMeasure()->first(SegmentType::ChordRest);
    Segment* destinationEnd = destination->next(SegmentType::ChordRest);
    const size_t spannerCount = score->spanner().size();

    pasteAt(score, mimeData, toChord(destination->element(fluteTrack))->upNote());

    //! [EXPECT] No slur is added: it would go from the flute to the oboe
    EXPECT_EQ(score->spanner().size(), spannerCount);

    pasteAt(score, mimeData, toChord(destination->element(0))->upNote());

    //! [EXPECT] Within the piano the slur still crosses staves
    const std::vector<const Slur*> slurs = slursStartingAt(score, destination->tick());
    ASSERT_EQ(slurs.size(), 1u);
    EXPECT_EQ(slurs.front()->startElement(), destination->element(0));
    EXPECT_EQ(slurs.front()->endElement(), destinationEnd->element(lowerPianoTrack));
    EXPECT_EQ(slurs.front()->track2(), lowerPianoTrack);

    delete mimeData;
    delete score;
}

//! Add a grace chord to each of the chords
static void addGraceNotes(MasterScore* score, const std::vector<Segment*>& segments, NoteType noteType = NoteType::APPOGGIATURA)
{
    score->startCmd(TranslatableString::untranslatable("Copy/paste symbol tests - add grace notes"));
    for (Segment* segment : segments) {
        Chord* chord = toChord(segment->element(0));
        score->setGraceNote(chord, chord->upNote()->pitch(), noteType, Constants::DIVISION / 2);
    }
    score->endCmd();
    score->doLayout();
}

static Chord* graceChordAt(const Segment* segment)
{
    return toChord(segment->element(0))->graceNotes().at(0);
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteSlurFromGraceNote)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    const Measure* source = score->firstMeasure();
    const Measure* destination = source->nextMeasure()->nextMeasure()->nextMeasure();
    const std::vector<Segment*> from = threeSegments(source);
    const std::vector<Segment*> to = threeSegments(destination);
    addGraceNotes(score, { from[0], to[0] });

    //! [GIVEN] A slur from a grace note to a later chord, copied as a list
    QMimeData* mimeData = copySlur(score, graceChordAt(from[0]), toChordRest(from[2]->element(0)));

    //! [WHEN] Pasting it where there is a grace note too
    pasteAt(score, mimeData, toChord(to[0]->element(0))->upNote());

    //! [EXPECT] The slur starts on the grace note
    const std::vector<const Slur*> slurs = slursStartingAt(score, to[0]->tick());
    ASSERT_EQ(slurs.size(), 1u);
    EXPECT_EQ(slurs.front()->startElement(), graceChordAt(to[0]));
    EXPECT_EQ(slurs.front()->endElement(), to[2]->element(0));

    delete mimeData;
    delete score;
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteSlurFromGraceNoteToItsChord)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    const Measure* source = score->firstMeasure();
    const Measure* destination = source->nextMeasure()->nextMeasure()->nextMeasure();
    const std::vector<Segment*> from = threeSegments(source);
    const std::vector<Segment*> to = threeSegments(destination);
    addGraceNotes(score, { from[0], to[0] });

    //! [GIVEN] A slur from a grace note to its chord, copied as a list
    QMimeData* mimeData = copySlur(score, graceChordAt(from[0]), toChordRest(from[0]->element(0)));
    const size_t spannerCount = score->spanner().size();

    //! [WHEN] Pasting it where there is no grace note
    pasteAt(score, mimeData, toChord(to[1]->element(0))->upNote());

    //! [EXPECT] No slur is added
    EXPECT_EQ(score->spanner().size(), spannerCount);

    //! [WHEN] Pasting it where there is one
    pasteAt(score, mimeData, toChord(to[0]->element(0))->upNote());

    //! [EXPECT] A slur from the grace note to its chord
    const std::vector<const Slur*> slurs = slursStartingAt(score, to[0]->tick());
    ASSERT_EQ(slurs.size(), 1u);
    EXPECT_EQ(slurs.front()->startElement(), graceChordAt(to[0]));
    EXPECT_EQ(slurs.front()->endElement(), to[0]->element(0));

    delete mimeData;
    delete score;
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteSlurFromGraceNoteBeforeSkipsGraceNoteAfter)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    const Measure* source = score->firstMeasure();
    const Measure* destination = source->nextMeasure()->nextMeasure()->nextMeasure();
    const std::vector<Segment*> from = threeSegments(source);
    const std::vector<Segment*> to = threeSegments(destination);
    addGraceNotes(score, { from[0] });
    addGraceNotes(score, { to[0], to[1] }, NoteType::GRACE8_AFTER);
    addGraceNotes(score, { to[1] });
    ASSERT_EQ(toChord(to[0]->element(0))->graceNotesAfter().size(), 1u);

    //! [GIVEN] A slur from a grace note to its chord, copied as a list
    QMimeData* mimeData = copySlur(score, graceChordAt(from[0]), toChordRest(from[0]->element(0)));
    const size_t spannerCount = score->spanner().size();

    //! [WHEN] Pasting it where the only grace note follows the chord
    pasteAt(score, mimeData, toChord(to[0]->element(0))->upNote());

    //! [EXPECT] No slur is added: it would go backwards
    EXPECT_EQ(score->spanner().size(), spannerCount);

    //! [WHEN] Pasting it where there is a grace note before the chord too, added after the other one
    pasteAt(score, mimeData, toChord(to[1]->element(0))->upNote());

    //! [EXPECT] The slur starts on the grace note before the chord
    const std::vector<const Slur*> slurs = slursStartingAt(score, to[1]->tick());
    ASSERT_EQ(slurs.size(), 1u);
    EXPECT_EQ(slurs.front()->startElement(), toChord(to[1]->element(0))->graceNotesBefore().at(0));
    EXPECT_EQ(slurs.front()->endElement(), to[1]->element(0));

    delete mimeData;
    delete score;
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteSlurToGraceNoteAfter)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    const Measure* source = score->firstMeasure();
    const Measure* destination = source->nextMeasure()->nextMeasure()->nextMeasure();
    const std::vector<Segment*> from = threeSegments(source);
    const std::vector<Segment*> to = threeSegments(destination);
    addGraceNotes(score, { from[0], to[1] }, NoteType::GRACE8_AFTER);
    addGraceNotes(score, { to[0] });
    ASSERT_EQ(toChord(to[0]->element(0))->graceNotesBefore().size(), 1u);

    //! [GIVEN] A slur from a chord to the grace note which follows it, copied as a list
    QMimeData* mimeData = copySlur(score, toChordRest(from[0]->element(0)), graceChordAt(from[0]));
    const size_t spannerCount = score->spanner().size();

    //! [WHEN] Pasting it where the only grace note precedes the chord
    pasteAt(score, mimeData, toChord(to[0]->element(0))->upNote());

    //! [EXPECT] No slur is added
    EXPECT_EQ(score->spanner().size(), spannerCount);

    //! [WHEN] Pasting it where a grace note follows the chord
    pasteAt(score, mimeData, toChord(to[1]->element(0))->upNote());

    //! [EXPECT] The slur ends on it
    const std::vector<const Slur*> slurs = slursStartingAt(score, to[1]->tick());
    ASSERT_EQ(slurs.size(), 1u);
    EXPECT_EQ(slurs.front()->startElement(), to[1]->element(0));
    EXPECT_EQ(slurs.front()->endElement(), graceChordAt(to[1]));

    delete mimeData;
    delete score;
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteSlurBetweenGraceNotesAfter)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    const Measure* source = score->firstMeasure();
    const Measure* destination = source->nextMeasure()->nextMeasure()->nextMeasure();
    const std::vector<Segment*> from = threeSegments(source);
    const std::vector<Segment*> to = threeSegments(destination);
    addGraceNotes(score, { from[0], from[0], to[0], to[1], to[1] }, NoteType::GRACE8_AFTER);

    //! [GIVEN] A slur between two grace notes which follow one chord, copied as a list
    const GraceNotesGroup& fromGraces = toChord(from[0]->element(0))->graceNotesAfter();
    QMimeData* mimeData = copySlur(score, fromGraces.at(0), fromGraces.at(1));
    const size_t spannerCount = score->spanner().size();

    //! [WHEN] Pasting it where only one grace note follows the chord
    pasteAt(score, mimeData, toChord(to[0]->element(0))->upNote());

    //! [EXPECT] No slur is added: it would go from the grace note back to its chord
    EXPECT_EQ(score->spanner().size(), spannerCount);

    //! [WHEN] Pasting it where two grace notes follow the chord
    pasteAt(score, mimeData, toChord(to[1]->element(0))->upNote());

    //! [EXPECT] A slur between them
    const std::vector<const Slur*> slurs = slursStartingAt(score, to[1]->tick());
    ASSERT_EQ(slurs.size(), 1u);
    const GraceNotesGroup& toGraces = toChord(to[1]->element(0))->graceNotesAfter();
    EXPECT_EQ(slurs.front()->startElement(), toGraces.at(0));
    EXPECT_EQ(slurs.front()->endElement(), toGraces.at(1));

    delete mimeData;
    delete score;
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteSlurToGraceNoteChordAfterAnotherSlur)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    const Measure* source = score->firstMeasure();
    const Measure* destination = source->nextMeasure()->nextMeasure()->nextMeasure();
    const std::vector<Segment*> from = threeSegments(source);
    const std::vector<Segment*> to = threeSegments(destination);
    addGraceNotes(score, { from[2], to[2] });

    //! [GIVEN] A list of a slur over two chords, followed by a slur from a grace note to its chord, which has no duration
    score->startCmd(TranslatableString::untranslatable("Copy/paste symbol tests - add slurs"));
    Slur* first = score->addSlur(toChordRest(from[0]->element(0)), toChordRest(from[1]->element(0)), nullptr);
    Slur* second = score->addSlur(graceChordAt(from[2]), toChordRest(from[2]->element(0)), nullptr);
    score->endCmd();
    score->doLayout();
    score->select(toChord(from[0]->element(0))->upNote(), SelectType::ADD);
    score->select(first->frontSegment(), SelectType::ADD);
    score->select(second->frontSegment(), SelectType::ADD);
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(score->selection().mimeType(), score->selection().mimeData().toQByteArray());

    pasteAt(score, mimeData, toChord(to[0]->element(0))->upNote());

    //! [EXPECT] The second slur does not take the duration of the first one
    const std::vector<const Slur*> slurs = slursStartingAt(score, to[2]->tick());
    ASSERT_EQ(slurs.size(), 1u);
    EXPECT_EQ(slurs.front()->startElement(), graceChordAt(to[2]));
    EXPECT_EQ(slurs.front()->endElement(), to[2]->element(0));
    EXPECT_EQ(slurs.front()->tick2(), to[2]->tick());

    delete mimeData;
    delete score;
}

TEST_F(Engraving_CopyPasteSymbolListTests, copypasteSlurWithGraceNotesMissingAtDestination)
{
    MasterScore* score = ScoreRW::readScore(String(u"slur_data/addSlurs.mscx"));
    ASSERT_TRUE(score);
    score->doLayout();

    const Measure* source = score->firstMeasure();
    const Measure* destination = source->nextMeasure()->nextMeasure()->nextMeasure();
    const std::vector<Segment*> from = threeSegments(source);
    const std::vector<Segment*> to = threeSegments(destination);
    addGraceNotes(score, { from[0] });
    addGraceNotes(score, { from[2] }, NoteType::GRACE8_AFTER);

    //! [GIVEN] A slur from a grace note to a grace note of a later chord, copied as a list
    Chord* endChord = toChord(from[2]->element(0));
    QMimeData* mimeData = copySlur(score, graceChordAt(from[0]), endChord->graceNotesAfter().at(0));

    //! [WHEN] Pasting it where there are no grace notes
    pasteAt(score, mimeData, toChord(to[0]->element(0))->upNote());

    //! [EXPECT] The slur goes between the main chords
    const std::vector<const Slur*> slurs = slursStartingAt(score, to[0]->tick());
    ASSERT_EQ(slurs.size(), 1u);
    EXPECT_EQ(slurs.front()->startElement(), to[0]->element(0));
    EXPECT_EQ(slurs.front()->endElement(), to[2]->element(0));

    delete mimeData;
    delete score;
}
