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

#include <QFile>
#include <QBuffer>
#include <memory>

#include "engraving/dom/layoutbreak.h"
#include "engraving/dom/lyrics.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/chordrest.h"
#include "../internal/brailleconfiguration.h"
#include "settings.h"
#include "../internal/louis.h"
#include "engraving/dom/system.h"
#include "engraving/dom/page.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"

#include "engraving/tests/utils/scorerw.h"
#include "engraving/tests/utils/scorecomp.h"

#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "../internal/braille.h"

using namespace mu::engraving;

static const muse::io::path_t BRAILLE_DIR("data/");

class Braille_Tests : public ::testing::Test
{
public:
    void brailleSaveTest(const muse::io::path_t& fileName);
};

static bool saveBraille(MasterScore* score, const muse::io::path_t& savePath)
{
    QFile file(savePath.toQString());
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }

    bool res = Braille(score).write(file);
    file.close();
    return res;
}

static bool saveCompareBrailleScore(MasterScore* score, const muse::io::path_t& savePath, const muse::io::path_t& compareWithLocalPath)
{
    EXPECT_TRUE(saveBraille(score, savePath));
    return ScoreComp::compareFiles(savePath, ScoreRW::rootPath().appendingComponent(compareWithLocalPath));
}

void Braille_Tests::brailleSaveTest(const muse::io::path_t& fileName)
{
    MasterScore* score = ScoreRW::readScore(BRAILLE_DIR + fileName + ".mscx", false);
    EXPECT_TRUE(score);
    score->doLayout();
    EXPECT_TRUE(saveCompareBrailleScore(score, fileName + ".brf", BRAILLE_DIR + fileName + "_ref.brf"));
    delete score;
}

// Explicit section data for focused rendering tests; production obtains
// globally numbered sections from Braille::sections().
static std::vector<BrailleSection> testSections(const std::vector<Measure*>& measures)
{
    std::vector<BrailleSection> sections;
    Measure* previous = nullptr;
    for (Measure* original : measures) {
        Measure* display = original->coveringMMRestOrThis();
        if (previous == display) {
            continue;
        }
        Measure* first = display->isMMRest() ? display->mmRestFirst() : original;
        Measure* last = display->isMMRest() ? display->mmRestLast() : original;
        if (sections.empty() || (previous && previous->sectionBreak())) {
            sections.push_back({ int(sections.size()) + 1, {} });
        }
        for (Measure* measure = first; measure; measure = measure->nextMeasure()) {
            sections.back().measures.push_back(measure);
            if (measure == last) {
                break;
            }
        }
        previous = display;
    }
    return sections;
}

TEST_F(Braille_Tests, pitches) {
    brailleSaveTest("testPitches");
}
TEST_F(Braille_Tests, octaveMarks) {
    brailleSaveTest("testOctaveMarks");
}
TEST_F(Braille_Tests, tempo1) {
    brailleSaveTest("testTempo_Example_1.8.1.1_MBC2015");
}
TEST_F(Braille_Tests, tempo2) {
    brailleSaveTest("testTempo_Example_1.8.1.2_MBC2015");
}
TEST_F(Braille_Tests, sectionalBarline) {
    brailleSaveTest("testBarline_Example_1.10.3.2_MBC2015");
}
TEST_F(Braille_Tests, specialBarline) {
    brailleSaveTest("testBarline_Example_1.10.1.1_MBC2015");
}
TEST_F(Braille_Tests, notes) {
    brailleSaveTest("testNotes_Example_2.1_MBC2015");
}
TEST_F(Braille_Tests, octavesNoChords) {
    // TODO a,b,c section names not exported
    brailleSaveTest("testOctavesNoChords_Example_3.2.2.1_MBC2015");
}
TEST_F(Braille_Tests, clefs) {
    brailleSaveTest("testClefs_Example_4.2_MBC2015");
}
TEST_F(Braille_Tests, mmrests) {
    brailleSaveTest("testMMRests_Example_5.3.1_MBC2015");
}
TEST_F(Braille_Tests, accidentals) {
    brailleSaveTest("testAccidentals_Example_6.1_MBC2015");
}
TEST_F(Braille_Tests, quarterAccidentals) {
    brailleSaveTest("testQToneAccidentals_Example_6.3_MBC2015");
}
TEST_F(Braille_Tests, keySigs) {
    // a bit changed. the second key sig does not have naturals
    brailleSaveTest("testKeySig_Example_6.5_MBC2015");
}
TEST_F(Braille_Tests, timeSignature) {
    brailleSaveTest("testTimeSig_Example_7.1_MBC2015");
}
TEST_F(Braille_Tests, triplets) {
    brailleSaveTest("testTriplets_Example_8.4_MBC2015");
}
TEST_F(Braille_Tests, tuplets) {
    brailleSaveTest("testTuplets_Example_8.5_MBC2015");
}
TEST_F(Braille_Tests, chords1) {
    brailleSaveTest("testChords_Example_9.1.MBC2015");
}
TEST_F(Braille_Tests, chords2) {
// TODO 9.1.1.d octave mark in unison intervals
    brailleSaveTest("testChords_Example_9.1.1_MBC2015");
}
TEST_F(Braille_Tests, chords3) {
    brailleSaveTest("testChords_Example_9.2.1_MBC2015");
}
TEST_F(Braille_Tests, chords4) {
    brailleSaveTest("testChords_Example_9.2.2_MBC2015");
}
TEST_F(Braille_Tests, ties1) {
    brailleSaveTest("testTie");
}
TEST_F(Braille_Tests, ties2) {
    brailleSaveTest("testTie_Example_10.1_MBC2015");
}
TEST_F(Braille_Tests, tiesChords1) {
    brailleSaveTest("testTie_Example_10.2.1_MBC2015");
}
TEST_F(Braille_Tests, tiesChords2) {
    brailleSaveTest("testTie_Example_10.2.2_MBC2015");
}
TEST_F(Braille_Tests, tiesChords3) {
    brailleSaveTest("testTie_Example_10.2.3_MBC2015");
}
TEST_F(Braille_Tests, voices1) {
    brailleSaveTest("testVoices_Example_11.1.1.1_MBC2015");
}
TEST_F(Braille_Tests, voices2) {
    brailleSaveTest("testVoices_Example_11.1.1.2_MBC2015");
}
TEST_F(Braille_Tests, voices3) {
    brailleSaveTest("testVoices_Example_11.1.1.3_MBC2015");
}
TEST_F(Braille_Tests, voices4) {
    brailleSaveTest("testVoices_Example_11.1.1.4_MBC2015");
}
TEST_F(Braille_Tests, voices5) {
    brailleSaveTest("testVoices_Example_11.1.4.1_MBC2015");
}
TEST_F(Braille_Tests, slursShort) {
    brailleSaveTest("testSlur_Example_13.2_MBC2015");
}
TEST_F(Braille_Tests, slursLong) {
    brailleSaveTest("testSlur_Example_13.3.b_MBC2015");
}
TEST_F(Braille_Tests, slursWithRest) {
    // the Braille ref does not use part measure repeats
    brailleSaveTest("testSlur_Example_13.3.2_MBC2015");
}
TEST_F(Braille_Tests, slursLayered) {
    // the Braille ref uses bracket slurs even if layered instead of doubled-slur
    brailleSaveTest("testSlur_Example_13.3.3_MBC2015");
}
TEST_F(Braille_Tests, slursShortConvergence) {
    brailleSaveTest("testSlur_Example_13.4.1_MBC2015");
}
TEST_F(Braille_Tests, slursMixConvergence) {
    brailleSaveTest("testSlur_Example_13.4.2_b_MBC2015");
}
TEST_F(Braille_Tests, slursMixAndTies) {
    brailleSaveTest("testSlur_Example_13.5.1_b_MBC2015");
}
TEST_F(Braille_Tests, tremolo) {
    brailleSaveTest("testTremolo_Example_14.2.1_MBC2015");
}
TEST_F(Braille_Tests, tremoloAlt) {
    brailleSaveTest("testTremoloAlt_Example_14.3.1_MBC2015");
}
TEST_F(Braille_Tests, fingering1) {
    brailleSaveTest("testFingering_Example_15.1.1_MBC2015");
}
TEST_F(Braille_Tests, fingering2) {
    brailleSaveTest("testFingering_Example_15.2.1_MBC2015");
}
TEST_F(Braille_Tests, graceNotes) {
    // TODO: last measure with doubling grace mark for >4 grace notes
    brailleSaveTest("testGrace_Example_16.2.1_MBC2015");
}
TEST_F(Braille_Tests, graceChords) {
    brailleSaveTest("testGrace_Example_16.2.1.1_MBC2015");
}
TEST_F(Braille_Tests, ornaments) {
    brailleSaveTest("testOrnaments_Example_16.5_MBC2015");
}
TEST_F(Braille_Tests, glissando) {
    brailleSaveTest("testGlissando_Example_16.6.1_MBC2015");
}
TEST_F(Braille_Tests, repeats) {
    brailleSaveTest("testRepeats_Example_17.1.1_MBC2015");
}
TEST_F(Braille_Tests, voltas1) {
    brailleSaveTest("testVolta_Example_17.1.1.1_MBC2015");
}
TEST_F(Braille_Tests, voltas2) {
    brailleSaveTest("testVolta_Example_17.1.1.2_MBC2015");
}
TEST_F(Braille_Tests, voltas3) {
    brailleSaveTest("testVolta_Example_17.1.1.3_MBC2015");
}
TEST_F(Braille_Tests, testMarkersJumps) {
    brailleSaveTest("testJumps_Example_20.2.1_MBC2015");
}
TEST_F(Braille_Tests, breath) {
    brailleSaveTest("testBreaths_Example_22.2.1_MBC2015");
}
TEST_F(Braille_Tests, articulations) {
    brailleSaveTest("testArticulations_Example_22.1_MBC2015");
}
TEST_F(Braille_Tests, hairpins) {
    // removed the 4th measure from the example as MuseScore does not have a representations for mordents with accidentals
    brailleSaveTest("testHairpins_Example_22.3.3.2_MBC2015");
}
TEST_F(Braille_Tests, sectionBreak) {
    brailleSaveTest("testSectionBreak");
}

TEST_F(Braille_Tests, convertMeasureMatchesConvertMeasuresSingle) {
    MasterScore* score = ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false);
    EXPECT_TRUE(score);
    score->doLayout();

    Measure* m1 = score->firstMeasure();
    EXPECT_TRUE(m1);

    BrailleEngravingItemList viaConvertMeasure;
    Braille(score, false).convertMeasure(m1, &viaConvertMeasure);

    BrailleEngravingItemList viaConvertMeasures;
    Braille(score, false).convertMeasures({ m1 }, &viaConvertMeasures);

    EXPECT_EQ(viaConvertMeasure.brailleStr(), viaConvertMeasures.brailleStr());

    delete score;
}

TEST_F(Braille_Tests, convertMeasuresCarriesOctaveContextAcrossGroup) {
    MasterScore* score = ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false);
    EXPECT_TRUE(score);
    score->doLayout();

    Measure* m1 = score->firstMeasure();
    EXPECT_TRUE(m1);
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    EXPECT_TRUE(m2);

    // Render m1 alone, to know the exact length of its contribution within the group.
    BrailleEngravingItemList m1Solo;
    Braille(score, false).convertMeasure(m1, &m1Solo);

    // Render m2 alone: a fresh Braille instance has no previous-note context,
    // so the first note of m2 always gets an explicit (unconditional) octave mark.
    BrailleEngravingItemList m2Solo;
    Braille(score, false).convertMeasure(m2, &m2Solo);

    // Render m1+m2 as one group: octave/clef/key context must carry from m1 into
    // m2, so m2's first note is marked based on the actual interval from m1's last
    // note instead of unconditionally - i.e. m2's rendering differs from m2Solo.
    BrailleEngravingItemList group;
    Braille(score, false).convertMeasures({ m1, m2 }, &group);

    QString groupStr = group.brailleStr();
    QString m1InGroup = groupStr.left(m1Solo.brailleStr().length());
    QString m2InGroup = groupStr.mid(m1Solo.brailleStr().length() + 1); // +1 skips the newline separator

    EXPECT_EQ(m1InGroup, m1Solo.brailleStr());
    EXPECT_NE(m2InGroup, m2Solo.brailleStr());

    delete score;
}

TEST_F(Braille_Tests, convertMeasuresSectionBySectionRunsBarsHorizontally) {
    MasterScore* score = ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false);
    EXPECT_TRUE(score);
    score->doLayout();

    Measure* m1 = score->firstMeasure();
    EXPECT_TRUE(m1);
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    EXPECT_TRUE(m2);

    // Bar-over-bar (today's behavior): each measure on its own line.
    BrailleEngravingItemList barOverBar;
    Braille(score, false).convertMeasures({ m1, m2 }, &barOverBar);
    EXPECT_TRUE(barOverBar.brailleStr().contains(QChar('\n')));

    // Section-by-section: consecutive bars of the same (single) staff run
    // together on one continuous line instead of one bar per newline. Both
    // modes carry the same octave/clef/key context across the group (see
    // convertMeasuresCarriesOctaveContextAcrossGroup), so with a single
    // staff and no lyrics, the only difference from bar-over-bar here is
    // the newline bar-over-bar inserts between the two measures.
    BrailleEngravingItemList sectionBySection;
    Braille(score, false).convertSections(testSections({ m1, m2 }), &sectionBySection);

    QString expected = barOverBar.brailleStr();
    expected.remove(QChar('\n'));

    EXPECT_FALSE(sectionBySection.brailleStr().contains(QChar('\n')));
    EXPECT_EQ(sectionBySection.brailleStr(), expected);

    delete score;
}

static std::vector<BrailleEngravingItem> measureNumbers(BrailleEngravingItemList& list)
{
    std::vector<BrailleEngravingItem> result;
    for (auto item : *list.items()) {
        if (item.type() == BEIType::MeasureNumber) {
            result.push_back(item);
        }
    }
    return result;
}

TEST_F(Braille_Tests, measureNumberDigitsAndRoutingBounds)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    Measure* measure = score->firstMeasure();
    const std::vector<std::pair<int, QString> > cases {
        { 0, QString::fromUtf8("⠼⠚") },
        { 1, QString::fromUtf8("⠼⠁") },
        { 9, QString::fromUtf8("⠼⠊") },
        { 10, QString::fromUtf8("⠼⠁⠚") },
        { 99, QString::fromUtf8("⠼⠊⠊") },
        { 100, QString::fromUtf8("⠼⠁⠚⠚") },
    };
    for (const auto& entry : cases) {
        measure->setMeasureNumber(entry.first - 1);
        BrailleEngravingItemList list;
        ASSERT_TRUE(Braille(score.get()).convertMeasure(measure, &list));
        auto numbers = measureNumbers(list);
        ASSERT_EQ(numbers.size(), 1);
        EXPECT_EQ(numbers[0].braille(), entry.second);
        EXPECT_EQ(numbers[0].start(), 0);
        EXPECT_EQ(numbers[0].end(), entry.second.size() - 1);
        ASSERT_NE(list.getItem(0), nullptr);
        EXPECT_EQ(list.getItem(0)->el(), measure);
        EXPECT_EQ(list.getItem(numbers[0].end())->el(), measure);
        ASSERT_NE(list.getItem(numbers[0].end() + 1), nullptr);
        EXPECT_EQ(list.getItem(numbers[0].end() + 1)->el(), nullptr);
        EXPECT_EQ(list.brailleStr().left(entry.second.size() + 1), entry.second + " ");
    }
}

TEST_F(Braille_Tests, measureNumbersAlignAndPreserveMusicPositions)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    Measure* first = score->firstMeasure();
    Measure* second = first->nextMeasure();
    ASSERT_NE(second, nullptr);
    first->setMeasureNumber(8);
    second->setMeasureNumber(9);
    BrailleEngravingItemList numbered;
    BrailleEngravingItemList plain;
    Braille(score.get()).convertMeasures({ first, second }, &numbered);
    Braille(score.get(), false).convertMeasures({ first, second }, &plain);
    auto numbers = measureNumbers(numbered);
    ASSERT_EQ(numbers.size(), 2);
    EXPECT_EQ(numbers[0].start(), 1);
    EXPECT_TRUE(numbered.brailleStr().startsWith(QString::fromUtf8(" ⠼⠊ ")));
    EXPECT_EQ(numbers[1].braille(), QString::fromUtf8("⠼⠁⠚"));
    EXPECT_EQ(numbered.getItem(0)->el(), nullptr);
    EXPECT_TRUE(measureNumbers(plain).empty());
    for (auto item : *plain.items()) {
        if (item.el()) {
            auto mapped = numbered.getItem(item.el());
            ASSERT_NE(mapped, nullptr);
            EXPECT_EQ(mapped->braille(), item.braille());
            EXPECT_EQ(numbered.brailleStr().mid(mapped->start(), mapped->end() - mapped->start() + 1), item.braille());
        }
    }
    BrailleEngravingItemList single;
    BrailleEngravingItemList group;
    Braille(score.get()).convertMeasure(first, &single);
    Braille(score.get()).convertMeasures({ first }, &group);
    EXPECT_EQ(single.brailleStr(), group.brailleStr());
}

TEST_F(Braille_Tests, multipleStavesUseExportNumberSignAndAlignStaffLines)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testFingering_Example_15.1.1_MBC2015.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    ASSERT_EQ(score->nstaves(), 2);
    Measure* measure = score->firstMeasure();
    measure->setMeasureNumber(99999);
    BrailleEngravingItemList list;
    Braille(score.get()).convertMeasure(measure, &list);
    auto numbers = measureNumbers(list);
    ASSERT_EQ(numbers.size(), 1);
    EXPECT_EQ(numbers[0].braille(), QString::fromUtf8("⠁⠚⠚⠚⠚⠚"));
    EXPECT_TRUE(list.brailleStr().split('\n').at(1).startsWith(QString(7, QChar(' '))));
    QByteArray bytes;
    QBuffer buffer(&bytes);
    ASSERT_TRUE(buffer.open(QIODevice::WriteOnly));
    ASSERT_TRUE(Braille(score.get()).write(buffer));
    EXPECT_TRUE(bytes.contains("\n#ajjjjj "));
    EXPECT_TRUE(bytes.contains("\n        "));
}

TEST_F(Braille_Tests, wrappedMeasureRetainsClefChange)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testClefs_Example_4.2_MBC2015.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    // Widen the number column so the second bar, which introduces the tenor clef, wraps.
    score->lastMeasure()->setMeasureNumber(999999998);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    ASSERT_TRUE(buffer.open(QIODevice::WriteOnly));
    ASSERT_TRUE(Braille(score.get()).write(buffer));
    for (const QByteArray& line : bytes.split('\n')) {
        if (line.trimmed().startsWith("#b ")) {
            EXPECT_TRUE(line.contains(">+\"l"));
            return;
        }
    }
    FAIL() << "Expected the second measure to start a new line";
}

TEST_F(Braille_Tests, pickupZeroAndExplicitNumbering)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    Measure* measure = score->firstMeasure();
    measure->setTicks(Fraction(1, 4));
    measure->setMeasureNumber(0);
    BrailleEngravingItemList pickup;
    Braille(score.get()).convertMeasure(measure, &pickup);
    ASSERT_EQ(measureNumbers(pickup).size(), 1);
    EXPECT_EQ(measureNumbers(pickup)[0].braille(), QString::fromUtf8("⠼⠚"));
    measure->setMeasureNumberOffset(9);
    score->doLayout();
    BrailleEngravingItemList offset;
    Braille(score.get()).convertMeasure(measure, &offset);
    EXPECT_EQ(measureNumbers(offset)[0].braille(), QString::fromUtf8("⠼⠁⠚"));
    Measure* excluded = measure->nextMeasure();
    ASSERT_NE(excluded, nullptr);
    excluded->setExcludeFromNumbering(true);
    excluded->setMeasureNumber(24);
    BrailleEngravingItemList uncounted;
    Braille(score.get()).convertMeasure(excluded, &uncounted);
    EXPECT_EQ(measureNumbers(uncounted)[0].braille(), QString::fromUtf8("⠼⠃⠑"));
}

TEST_F(Braille_Tests, sectionHeadingDoesNotConsumeMusicWidth)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    std::vector<Measure*> measures;
    for (Measure* measure = score->firstMeasure(); measure && measures.size() < 3; measure = measure->nextMeasure()) {
        measures.push_back(measure);
    }
    ASSERT_EQ(measures.size(), 3);
    measures.back()->setMeasureNumber(99999999);
    BrailleEngravingItemList plain;
    BrailleEngravingItemList numbered;
    Braille(score.get(), false).convertSections(testSections(measures), &plain);
    Braille(score.get()).convertSections(testSections(measures), &numbered);
    EXPECT_FALSE(plain.brailleStr().contains('\n'));
    EXPECT_EQ(numbered.brailleStr().split('\n').size(), 2);
    EXPECT_EQ(numbered.brailleStr().split('\n').last(), plain.brailleStr());
    auto numbers = measureNumbers(numbered);
    ASSERT_EQ(numbers.size(), 2);
    EXPECT_EQ(numbers[0].el(), measures[0]);
    EXPECT_EQ(numbers[1].el(), measures[2]);
    for (const auto& line : numbered.brailleStr().split('\n')) {
        EXPECT_LE(line.size(), 40);
    }
}

TEST_F(Braille_Tests, sectionBreakStartsNumberedLine)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testSectionBreak.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    std::vector<Measure*> measures;
    for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
        measures.push_back(measure);
    }
    BrailleEngravingItemList list;
    Braille(score.get()).convertSections(testSections(measures), &list);
    auto numbers = measureNumbers(list);
    ASSERT_EQ(numbers.size(), 4);
    EXPECT_EQ(numbers[0].braille(), QString::fromUtf8("⠼⠂"));
    EXPECT_EQ(numbers[2].braille(), QString::fromUtf8("⠼⠂"));
    EXPECT_EQ(numbers[2].el(), measures[2]);
    measures[2]->setTicks(Fraction(1, 4));
    BrailleEngravingItemList pickup;
    Braille(score.get()).convertMeasure(measures[2], &pickup);
    EXPECT_EQ(measureNumbers(pickup)[0].braille(), QString::fromUtf8("⠼⠚"));
}

TEST_F(Braille_Tests, exportNumbersCanBeDisabled)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    QByteArray bytes;
    QBuffer buffer(&bytes);
    ASSERT_TRUE(buffer.open(QIODevice::WriteOnly));
    ASSERT_TRUE(Braille(score.get(), false).write(buffer));
    EXPECT_TRUE(bytes.contains("\n>/l#d4"));
    EXPECT_FALSE(bytes.contains("\n#a >/l"));
}

TEST_F(Braille_Tests, frontInsertionUsesInclusiveEnd)
{
    BrailleEngravingItemList list;
    list.insert(0, BrailleEngravingItem(BEIType::MeasureNumber, nullptr, "12"));
    list.insert(MAX_LIVE_BRAILLE_LENGTH, BrailleEngravingItem(BEIType::Undefined, nullptr, " "));
    ASSERT_NE(list.getItem(2), nullptr);
    EXPECT_EQ(list.getItem(2)->type(), BEIType::Undefined);
    EXPECT_EQ(list.getItem(1)->type(), BEIType::MeasureNumber);
}

TEST_F(Braille_Tests, overlongFirstMeasureHasNoEmptyNumberLine)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testTuplets_Example_8.5_MBC2015.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    Measure* first = score->firstMeasure();
    BrailleEngravingItemList list;
    Braille(score.get()).convertSections(testSections({ first, first->nextMeasure() }), &list);
    auto numbers = measureNumbers(list);
    ASSERT_EQ(numbers.size(), 2);
    const auto lines = list.brailleStr().split('\n');
    ASSERT_EQ(lines.size(), 3);
    EXPECT_LE(lines[0].size(), 40);
    EXPECT_GT(lines[1].size(), 40);
    EXPECT_TRUE(lines[2].startsWith("  "));
    QByteArray bytes;
    QBuffer buffer(&bytes);
    ASSERT_TRUE(buffer.open(QIODevice::WriteOnly));
    ASSERT_TRUE(Braille(score.get()).write(buffer));
    EXPECT_FALSE(bytes.contains("\n#a \n"));
    EXPECT_TRUE(bytes.contains("\n#a >#l%#d4"));
}

TEST_F(Braille_Tests, multiMeasureRestRoutesToFirstOriginalMeasure)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testMMRests_Example_5.3.1_MBC2015.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    Measure* first = score->firstMeasure();
    ASSERT_NE(first, nullptr);
    while (first && !first->hasMMRest()) {
        first = first->nextMeasure();
    }
    ASSERT_NE(first, nullptr);
    ASSERT_NE(first->mmRest(), nullptr);
    BrailleEngravingItemList single;
    BrailleEngravingItemList horizontal;
    Braille(score.get()).convertMeasure(first, &single);
    Braille(score.get()).convertSections(testSections({ first }), &horizontal);
    BrailleEngravingItemList group;
    Measure* covered = first->nextMeasure();
    ASSERT_NE(covered, nullptr);
    ASSERT_EQ(covered->coveringMMRestOrThis(), first->mmRest());
    Braille(score.get()).convertMeasures({ first, covered, first->mmRest() }, &group);
    EXPECT_EQ(group.brailleStr(), single.brailleStr());
    ASSERT_EQ(measureNumbers(group).size(), 1);
    EXPECT_EQ(measureNumbers(group)[0].el(), first);
    for (auto list : { &single, &horizontal }) {
        auto numbers = measureNumbers(*list);
        ASSERT_EQ(numbers.size(), list == &single ? 1 : 2);
        if (list == &horizontal) {
            EXPECT_EQ(numbers[1].el(), first->mmRest()->mmRestLast());
        }
        EXPECT_EQ(numbers[0].el(), first);
        EXPECT_NE(numbers[0].el(), first->mmRest());
        EXPECT_EQ(list->getItem(numbers[0].start())->el(), first);
    }
}

TEST_F(Braille_Tests, measureNumberSettingDefaultsAndNotifies)
{
    BrailleConfiguration configuration;
    configuration.init();
    const muse::Settings::Key key("braille", "score/braille/showMeasureNumbers");
    EXPECT_TRUE(muse::settings()->defaultValue(key).toBool());
    // Exercise the shared setting without writing the user's preferences.
    muse::settings()->beginTransaction(false);
    configuration.setShowMeasureNumbers(true);
    int changes = 0;
    configuration.showMeasureNumbersChanged().onNotify(&configuration, [&changes]() { ++changes; });
    configuration.setShowMeasureNumbers(false);
    EXPECT_FALSE(configuration.showMeasureNumbers());
    {
        BrailleConfiguration secondInstance;
        secondInstance.init();
        EXPECT_FALSE(secondInstance.showMeasureNumbers());
    }
    configuration.setShowMeasureNumbers(true);
    EXPECT_TRUE(configuration.showMeasureNumbers());
    EXPECT_EQ(changes, 2);
    muse::settings()->rollbackTransaction(false);
}

TEST_F(Braille_Tests, measureNumbersPreserveLyricsMapping)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    Measure* measure = score->firstMeasure();
    ChordRest* chordRest = measure->firstChordRest(0);
    ASSERT_NE(chordRest, nullptr);
    Lyrics* lyrics = Factory::createLyrics(chordRest);
    lyrics->setXmlText(u"do");
    chordRest->add(lyrics);
    BrailleEngravingItemList plain;
    BrailleEngravingItemList numbered;
    Braille(score.get(), false).convertMeasure(measure, &plain);
    Braille(score.get()).convertMeasure(measure, &numbered);
    auto original = plain.getItem(lyrics);
    auto mapped = numbered.getItem(lyrics);
    ASSERT_NE(original, nullptr);
    ASSERT_NE(mapped, nullptr);
    EXPECT_EQ(mapped->braille(), original->braille());
    EXPECT_EQ(mapped->start(), original->start() + 3);
    EXPECT_EQ(numbered.getItem(mapped->start())->el(), lyrics);
    EXPECT_EQ(numbered.getItem(mapped->end())->el(), lyrics);
}

static QString sectionAscii(BrailleEngravingItemList& list)
{
    return QString::fromStdString(braille_multi_line_translate(table_unicode_to_ascii.c_str(), list.brailleStr().toStdString())).toLower();
}

static QByteArray exportSections(Score* score, bool numbers = true)
{
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly)
        || !Braille(score, numbers).write(buffer, mu::braille::BrailleBarAlignment::SectionBySection)) {
        ADD_FAILURE() << "Section-by-section export failed";
    }
    return bytes;
}

TEST_F(Braille_Tests, sectionHeadingExactCellsAndRouting)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    Measure* first = score->firstMeasure();
    Measure* last = first->nextMeasure();
    BrailleSection section { 2, { first, last }, 1, 2, 3 };
    BrailleEngravingItemList list;
    ASSERT_TRUE(Braille(score.get()).convertSections({ section }, &list));
    QString expected = "#b #1-2 \"3#a'b-c";
    QString heading = sectionAscii(list).split('\n').first();
    EXPECT_EQ(heading.trimmed(), expected);
    EXPECT_EQ(heading.indexOf('#'), (40 - expected.size()) / 2);
    auto numbers = measureNumbers(list);
    ASSERT_EQ(numbers.size(), 2);
    EXPECT_EQ(numbers[0].braille(), QString::fromUtf8("⠼⠂"));
    EXPECT_EQ(numbers[1].braille(), QString::fromUtf8("⠆"));
    EXPECT_EQ(list.getItem(numbers[0].start())->el(), first);
    EXPECT_EQ(list.getItem(numbers[0].end())->el(), first);
    EXPECT_EQ(list.getItem(numbers[1].start())->el(), last);
    EXPECT_EQ(list.getItem(numbers[1].end())->el(), last);
    EXPECT_EQ(list.getItem(numbers[0].end() + 1)->el(), nullptr);
    for (int position = 0; position < heading.size(); ++position) {
        auto item = list.getItem(position);
        ASSERT_NE(item, nullptr);
        if (item->type() != BEIType::MeasureNumber) {
            EXPECT_EQ(item->el(), nullptr);
        }
    }
}

TEST_F(Braille_Tests, sectionHeadingBoundariesAndSingleton)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    Measure* first = score->firstMeasure();
    Measure* last = first->nextMeasure();
    for (const auto& entry : std::vector<std::pair<int, QString> > { { 9, "#a #9-1)" }, { 99, "#a #99-1))" } }) {
        first->setMeasureNumber(entry.first - 1);
        last->setMeasureNumber(entry.first);
        BrailleEngravingItemList list;
        Braille(score.get()).convertSections({ { 1, { first, last } } }, &list);
        EXPECT_EQ(sectionAscii(list).split('\n').first().trimmed(), entry.second);
    }
    first->setMeasureNumber(7);
    BrailleEngravingItemList singleton;
    Braille(score.get()).convertSections({ { 3, { first } } }, &singleton);
    EXPECT_EQ(sectionAscii(singleton).split('\n').first().trimmed(), "#c #8");
    EXPECT_EQ(measureNumbers(singleton).size(), 1);
    first->setMeasureNumber(0);
    first->setTicks(Fraction(1, 4));
    last->setMeasureNumber(1);
    last->setTicks(Fraction(1, 4));
    BrailleEngravingItemList partial;
    Braille(score.get()).convertSections({ { 1, { first, last } } }, &partial);
    EXPECT_EQ(sectionAscii(partial).split('\n').first().trimmed(), "#a #)-2'");
}

TEST_F(Braille_Tests, sectionHeadingWrapsOnlyBetweenFields)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    Measure* first = score->firstMeasure();
    Measure* last = first->nextMeasure();
    first->setMeasureNumber(1999999998);
    last->setMeasureNumber(1999999999);
    BrailleSection section { 1999999999, { first, last }, 1999999999, 1999999998, 1999999999 };
    BrailleEngravingItemList list;
    Braille(score.get()).convertSections({ section }, &list);
    auto lines = sectionAscii(list).split('\n');
    ASSERT_GE(lines.size(), 3);
    EXPECT_TRUE(lines[0].contains("#1999999999-2)))))))))"));
    EXPECT_TRUE(lines[1].trimmed().startsWith("\"3#"));
    EXPECT_LE(lines[0].size(), 40);
    EXPECT_LE(lines[1].size(), 40);
    EXPECT_EQ(measureNumbers(list).size(), 2);
}

TEST_F(Braille_Tests, sectionsPartitionGloballyAndRetainNumberingResets)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testSectionBreak.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    auto sections = Braille::sections(score.get(), mu::braille::BrailleBarsToShow::Three);
    ASSERT_EQ(sections.size(), 3);
    EXPECT_EQ(sections[0].measures.size(), 2);
    EXPECT_EQ(sections[1].measures.size(), 1);
    EXPECT_EQ(sections[2].measures.size(), 1);
    for (int i = 0; i < int(sections.size()); ++i) {
        EXPECT_EQ(sections[i].number, i + 1);
    }
    BrailleEngravingItemList isolated;
    Braille(score.get()).convertSections({ sections[1] }, &isolated);
    EXPECT_TRUE(sectionAscii(isolated).split('\n').first().trimmed().startsWith("#b #1 "));
    EXPECT_EQ(Braille::sections(score.get(), mu::braille::BrailleBarsToShow::Three)[1].number, 2);
}

TEST_F(Braille_Tests, sectionPrintReferencesAndPageBoundaries)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    Measure* second = score->firstMeasure()->nextMeasure();
    LayoutBreak* pageBreak = Factory::createLayoutBreak(second);
    pageBreak->setLayoutBreakType(LayoutBreakType::PAGE);
    second->add(pageBreak);
    score->setPageNumberOffset(4);
    score->setLayoutMode(LayoutMode::PAGE);
    score->doLayout();
    auto sections = Braille::sections(score.get(), mu::braille::BrailleBarsToShow::Six);
    ASSERT_GE(sections.size(), 2);
    EXPECT_EQ(sections[0].measures.size(), 2);
    EXPECT_EQ(sections[0].page, 5);
    EXPECT_EQ(sections[1].page, 6);
    EXPECT_EQ(sections[0].firstSystem, 1);
    EXPECT_EQ(sections[1].firstSystem, 1);
    EXPECT_EQ(sections[0].measures.back(), second);
    score->setLayoutMode(LayoutMode::LINE);
    score->doLayout();
    for (const auto& section : Braille::sections(score.get(), mu::braille::BrailleBarsToShow::Six)) {
        EXPECT_EQ(section.page, 0);
        EXPECT_EQ(section.firstSystem, 0);
        BrailleEngravingItemList list;
        Braille(score.get()).convertSections({ section }, &list);
        EXPECT_FALSE(sectionAscii(list).split('\n').first().contains("\"3"));
    }
}

TEST_F(Braille_Tests, sectionRendersAllOfOneStaffBeforeNext)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testFingering_Example_15.1.1_MBC2015.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    std::vector<Measure*> measures;
    for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
        measures.push_back(measure);
    }
    ASSERT_GE(measures.size(), 2);
    BrailleEngravingItemList list;
    Braille(score.get()).convertSections({ { 1, measures } }, &list);
    int lastFirstStaff = -1;
    int firstSecondStaff = int(list.brailleStr().size());
    for (auto item : *list.items()) {
        if (!item.el() || item.type() == BEIType::MeasureNumber) {
            continue;
        }
        if (item.el()->staffIdx() == 0) {
            lastFirstStaff = std::max(lastFirstStaff, item.end());
        } else if (item.el()->staffIdx() == 1) {
            firstSecondStaff = std::min(firstSecondStaff, item.start());
        }
    }
    EXPECT_GE(lastFirstStaff, 0);
    EXPECT_LT(firstSecondStaff, list.brailleStr().size());
    EXPECT_LT(lastFirstStaff, firstSecondStaff);
}

TEST_F(Braille_Tests, sectionWrappingDoesNotRepeatHeading)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    std::vector<Measure*> measures;
    for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
        measures.push_back(measure);
    }
    BrailleEngravingItemList list;
    Braille(score.get()).convertSections({ { 1, measures } }, &list);
    EXPECT_EQ(measureNumbers(list).size(), 2);
    auto lines = list.brailleStr().split('\n');
    ASSERT_GE(lines.size(), 4);
    for (int i = 2; i < lines.size(); ++i) {
        EXPECT_TRUE(lines[i].startsWith("  "));
        EXPECT_LE(lines[i].size(), 40);
    }
}

TEST_F(Braille_Tests, sectionRestPartitionHasNoDuplicateOriginals)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testMMRests_Example_5.3.1_MBC2015.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    auto sections = Braille::sections(score.get(), mu::braille::BrailleBarsToShow::Two);
    std::vector<Measure*> originals;
    for (const auto& section : sections) {
        originals.insert(originals.end(), section.measures.begin(), section.measures.end());
        BrailleEngravingItemList list;
        Braille(score.get()).convertSections({ section }, &list);
        auto numbers = measureNumbers(list);
        ASSERT_FALSE(numbers.empty());
        EXPECT_EQ(numbers.front().el(), section.measures.front());
        EXPECT_EQ(numbers.back().el(), section.measures.back());
    }
    int index = 0;
    for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure(), ++index) {
        ASSERT_LT(index, originals.size());
        EXPECT_EQ(originals[index], measure);
    }
    EXPECT_EQ(index, originals.size());
}

TEST_F(Braille_Tests, sectionExportUsesIndependentPageLayout)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    score->setPageNumberOffset(2);
    score->setLayoutMode(LayoutMode::PAGE);
    score->doLayout();
    QByteArray pageExport = exportSections(score.get());
    ASSERT_FALSE(pageExport.isEmpty());
    EXPECT_TRUE(pageExport.toLower().contains("\"3#c'a"));
    score->setLayoutMode(LayoutMode::LINE);
    score->doLayout();
    score->select(score->firstMeasure()->firstChordRest(0));
    auto selected = score->selection().element();
    auto system = score->firstMeasure()->system();
    QByteArray lineExport = exportSections(score.get());
    EXPECT_EQ(lineExport, pageExport);
    EXPECT_EQ(score->layoutMode(), LayoutMode::LINE);
    EXPECT_EQ(score->firstMeasure()->system(), system);
    EXPECT_EQ(score->selection().element(), selected);
    EXPECT_EQ(score->pageNumberOffset(), 2);
    EXPECT_EQ(exportSections(score.get()), lineExport);
    QByteArray plain = exportSections(score.get(), false);
    EXPECT_FALSE(plain.contains("\"3#"));
    EXPECT_FALSE(plain.toLower().contains("#1-"));
    EXPECT_TRUE(plain.toLower().contains("<k"));
}

TEST_F(Braille_Tests, emptySectionsHaveNoHeading)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    BrailleEngravingItemList list;
    EXPECT_FALSE(Braille(score.get()).convertSections({}, &list));
    EXPECT_TRUE(Braille(score.get()).convertSections({ { 1, {} } }, &list));
    EXPECT_TRUE(list.isEmpty());
}

TEST_F(Braille_Tests, sectionExportRetainsExcerptInstrumentationAndPageOffset)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testSectionParts.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    ASSERT_EQ(score->parts().size(), 2);
    auto excerpts = Excerpt::createExcerptsFromParts({ score->parts()[0] }, score.get());
    ASSERT_EQ(excerpts.size(), 1);
    score->initAndAddExcerpt(excerpts[0], true);
    Score* part = excerpts[0]->excerptScore();
    ASSERT_NE(part, nullptr);
    ASSERT_EQ(part->parts().size(), 1);
    part->setPageNumberOffset(9);
    part->setLayoutMode(LayoutMode::LINE);
    part->doLayout();
    auto count = score->excerpts().size();
    QByteArray bytes = exportSections(part).toLower();
    EXPECT_TRUE(bytes.contains("flute"));
    EXPECT_FALSE(bytes.contains("clarinet"));
    EXPECT_TRUE(bytes.contains("\"3#aj'a"));
    EXPECT_EQ(part->layoutMode(), LayoutMode::LINE);
    EXPECT_EQ(part->pageNumberOffset(), 9);
    EXPECT_EQ(score->pageNumberOffset(), 0);
    EXPECT_EQ(score->parts().size(), 2);
    EXPECT_EQ(score->excerpts().size(), count);
}

TEST_F(Braille_Tests, sectionLyricsKeepWordSpacesAndRouting)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BRAILLE_DIR + u"testPitches.mscx", false));
    ASSERT_TRUE(score);
    score->doLayout();
    Measure* measure = score->firstMeasure();
    std::vector<Lyrics*> lyrics;
    for (Segment* segment = measure->first(); segment && lyrics.size() < 2; segment = segment->next()) {
        if (!segment->isChordRestType() || !segment->cr(0)) {
            continue;
        }
        auto lyric = Factory::createLyrics(segment->cr(0));
        lyric->setXmlText(lyrics.empty() ? u"do" : u"re");
        segment->cr(0)->add(lyric);
        lyrics.push_back(lyric);
    }
    ASSERT_EQ(lyrics.size(), 2);
    BrailleEngravingItemList expectedVerse;
    expectedVerse.addLyricsItem(lyrics[0]);
    expectedVerse.addLyricsItem(lyrics[1]);
    BrailleEngravingItemList list;
    Braille(score.get()).convertSections({ { 1, { measure } } }, &list);
    EXPECT_TRUE(list.brailleStr().contains(expectedVerse.brailleStr()));
    ASSERT_EQ(list.brailleStr().split('\n').size(), 3);
    for (Lyrics* lyric : lyrics) {
        auto item = list.getItem(lyric);
        ASSERT_NE(item, nullptr);
        EXPECT_EQ(list.getItem(item->start())->el(), lyric);
        EXPECT_EQ(list.getItem(item->end())->el(), lyric);
    }
}
