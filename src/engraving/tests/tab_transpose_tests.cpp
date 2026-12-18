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

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <memory>

#include "engraving/dom/chord.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/guitarbend.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transpose.h"

#include "engraving/compat/scoreaccess.h"
#include "engraving/compat/mscxcompat.h"
#include "engraving/infrastructure/localfileinfoprovider.h"

#include "mocks/engravingconfigurationmock.h"

#include "utils/scorerw.h"

#include "global/modularity/ioc.h"

using namespace mu::engraving;
using ECMock = ::testing::NiceMock<EngravingConfigurationMock>;

static const muse::io::path_t DATA_DIR("tab_transpose_data/");

struct TabNote {
    int string = -1;
    int fret = -1;
    int pitch = -1;
    bool dead = false;
};

static std::vector<TabNote> collectTabNotes(MasterScore* score)
{
    std::vector<TabNote> result;
    Measure* m = score->firstMeasure();
    if (!m) {
        return result;
    }
    for (Segment& seg : m->segments()) {
        if (!seg.isChordRestType()) {
            continue;
        }
        for (track_idx_t trk = 0; trk < VOICES; ++trk) {
            EngravingItem* el = seg.element(trk);
            if (!el || !el->isChord()) {
                continue;
            }
            Chord* chord = toChord(el);
            for (Note* note : chord->notes()) {
                result.push_back({ note->string(), note->fret(), note->pitch(), note->deadNote() });
            }
        }
    }
    return result;
}

static void transposeScore(MasterScore* score, int semitones)
{
    // allIntervals indices for semitones 0-11: P1 m2 M2 m3 M3 P4 TT P5 m6 M6 m7 M7
    // Mirrors the internal lookup table used by Interval::chromatic2diatonic.
    static constexpr int kIntervalIdx[12] = { 0, 3, 4, 7, 8, 11, 12, 14, 17, 18, 21, 22 };

    score->cmdSelectAll();
    score->transactionManager()->transaction(TranslatableString::untranslatable("fretting test"), [&](auto& tx) {
        const TransposeDirection dir = semitones < 0 ? TransposeDirection::DOWN : TransposeDirection::UP;
        const int abs = std::abs(semitones);
        const int remainder = abs % 12;
        const int octaves = abs / 12;

        if (remainder != 0) {
            Transpose::transpose(tx, score, TransposeMode::BY_INTERVAL, dir, Key::C,
                                 kIntervalIdx[remainder], true, true, true);
        }
        for (int i = 0; i < octaves; i++) {
            Transpose::transpose(tx, score, TransposeMode::BY_INTERVAL, dir, Key::C, 25, true, true, true);
        }
    });

    score->doLayout();
}

class Engraving_TabTransposeTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        auto mock = muse::modularity::globalIoc()->resolve<IEngravingConfiguration>("utests");
        m_mock = dynamic_cast<ECMock*>(mock.get());
        ASSERT_NE(m_mock, nullptr);
    }

    void TearDown() override
    {
        if (m_mock) {
            ON_CALL(*m_mock, preferSameStringForTranspose()).WillByDefault(::testing::Return(false));
            ON_CALL(*m_mock, negativeFretsAllowed()).WillByDefault(::testing::Return(false));
            ON_CALL(*m_mock, keepDeadNotesUnchangedOnTranspose()).WillByDefault(::testing::Return(false));
        }
    }

    void setFrettingFlags(bool preferSameStringForTranspose, bool negativeFretsAllowed)
    {
        ASSERT_NE(m_mock, nullptr);
        ON_CALL(*m_mock, preferSameStringForTranspose()).WillByDefault(::testing::Return(preferSameStringForTranspose));
        ON_CALL(*m_mock, negativeFretsAllowed()).WillByDefault(::testing::Return(negativeFretsAllowed));
    }

    void setKeepDeadNotes(bool keep)
    {
        ASSERT_NE(m_mock, nullptr);
        ON_CALL(*m_mock, keepDeadNotesUnchangedOnTranspose()).WillByDefault(::testing::Return(keep));
    }

    ECMock* m_mock = nullptr;
};

// Helpers for same-string / negative-fret tests

static const TabNote* findNoteByString(const std::vector<TabNote>& notes, int string)
{
    for (const auto& n : notes) {
        if (n.string == string) {
            return &n;
        }
    }
    return nullptr;
}

static void assertDeadNotesUnchangedByTransposeImpl(MasterScore* score)
{
    ASSERT_TRUE(score);

    auto notesBefore = collectTabNotes(score);
    ASSERT_EQ(notesBefore.size(), 4u);

    // Snapshot all dead notes before transpose.
    std::vector<TabNote> deadBefore;
    std::vector<TabNote> liveBefore;
    for (const auto& n : notesBefore) {
        if (n.dead) {
            deadBefore.push_back(n);
        } else {
            liveBefore.push_back(n);
        }
    }
    ASSERT_EQ(deadBefore.size(), 2u) << "fixture must contain 2 dead notes";
    ASSERT_EQ(liveBefore.size(), 2u) << "fixture must contain 2 live notes";

    constexpr int kSemitones = 2;
    transposeScore(score, kSemitones);

    auto notesAfter = collectTabNotes(score);
    ASSERT_EQ(notesAfter.size(), 4u);

    // All dead notes must still exist and remain unchanged.
    std::vector<TabNote> deadAfter;
    std::vector<TabNote> liveAfter;
    for (const auto& n : notesAfter) {
        if (n.dead) {
            deadAfter.push_back(n);
        } else {
            liveAfter.push_back(n);
        }
    }
    ASSERT_EQ(deadAfter.size(), deadBefore.size()) << "dead notes count changed after transpose";
    ASSERT_EQ(liveAfter.size(), liveBefore.size()) << "live notes count changed after transpose";

    std::vector<TabNote> deadAfterRemaining = deadAfter;
    for (const auto& db : deadBefore) {
        auto it = std::find_if(deadAfterRemaining.begin(), deadAfterRemaining.end(), [&](const TabNote& da) {
            return da.string == db.string && da.fret == db.fret && da.pitch == db.pitch && da.dead == db.dead;
        });
        EXPECT_NE(it, deadAfterRemaining.end())
            << "dead note changed or disappeared after transpose (string=" << db.string
            << ", fret=" << db.fret << ", pitch=" << db.pitch << ")";
        if (it != deadAfterRemaining.end()) {
            deadAfterRemaining.erase(it);
        }
    }

    // Live notes must all be transposed by the expected interval.
    std::vector<int> livePitchesBefore, livePitchesAfter;
    for (const auto& n : liveBefore) {
        livePitchesBefore.push_back(n.pitch);
    }
    for (const auto& n : liveAfter) {
        livePitchesAfter.push_back(n.pitch);
    }
    std::sort(livePitchesBefore.begin(), livePitchesBefore.end());
    std::sort(livePitchesAfter.begin(),  livePitchesAfter.end());
    for (size_t i = 0; i < livePitchesBefore.size(); ++i) {
        EXPECT_EQ(livePitchesAfter[i], livePitchesBefore[i] + kSemitones)
            << "live note pitch did not change by expected transpose interval";
    }
}

// When keepDeadNotesUnchangedOnTranspose is enabled, dead notes must be
// completely ignored — their string, fret, and pitch must not change.
// Verify across both fretting-flag combinations.
TEST_F(Engraving_TabTransposeTests, deadNotesUnchangedByTranspose)
{
    setKeepDeadNotes(true);

    struct FlagCase {
        bool preferSameString;
        bool negativeFretsAllowed;
    };
    constexpr FlagCase flagCases[] = {
        { false, false },
        { true,  true },
    };

    for (const auto& c : flagCases) {
        setFrettingFlags(c.preferSameString, c.negativeFretsAllowed);
        MasterScore* score = ScoreRW::readScore(DATA_DIR + "dead_notes.mscx");
        assertDeadNotesUnchangedByTransposeImpl(score);
        delete score;
    }
}

// With the default configuration (keepDeadNotesUnchangedOnTranspose disabled),
// dead notes are transposed like any other note
TEST_F(Engraving_TabTransposeTests, deadNotesTransposedWithNormalFlow)
{
    // keepDeadNotesUnchangedOnTranspose defaults to false — no explicit setup needed.
    MasterScore* score = ScoreRW::readScore(DATA_DIR + "dead_notes.mscx");
    ASSERT_TRUE(score);

    auto notesBefore = collectTabNotes(score);
    std::vector<int> deadPitchesBefore;
    for (const auto& n : notesBefore) {
        if (n.dead) {
            deadPitchesBefore.push_back(n.pitch);
        }
    }
    ASSERT_EQ(deadPitchesBefore.size(), 2u) << "fixture must contain 2 dead notes";

    constexpr int kSemitones = 2;
    transposeScore(score, kSemitones);

    auto notesAfter = collectTabNotes(score);
    std::vector<int> deadPitchesAfter;
    for (const auto& n : notesAfter) {
        if (n.dead) {
            deadPitchesAfter.push_back(n.pitch);
        }
    }
    ASSERT_EQ(deadPitchesAfter.size(), 2u);

    std::sort(deadPitchesBefore.begin(), deadPitchesBefore.end());
    std::sort(deadPitchesAfter.begin(),  deadPitchesAfter.end());
    for (size_t i = 0; i < deadPitchesBefore.size(); ++i) {
        EXPECT_EQ(deadPitchesAfter[i], deadPitchesBefore[i] + kSemitones)
            << "dead note pitch should change with default (MuseScore) configuration";
    }

    delete score;
}

// Not tested: capo STANDARD_ONLY/TAB_ONLY transpose mode interaction with
// hasNonNegativeAlternative. That path requires a fixture with an active capo
// whose fret offset shifts the pitch enough to change the convertPitch result,
// plus mock support for CapoParams.transposeMode — disproportionate complexity
// for a GuitarPro-specific edge case.

// Transpose +1: notes on strings 2 and 3 (fret 5 each) should stay on their
// original strings with fret bumped to 6.
TEST_F(Engraving_TabTransposeTests, preferSameStringKeepsOriginalStrings)
{
    setFrettingFlags(true, true);

    MasterScore* score = ScoreRW::readScore(DATA_DIR + "same_string.mscx");
    ASSERT_TRUE(score);

    transposeScore(score, 1);

    auto notes = collectTabNotes(score);
    ASSERT_EQ(notes.size(), 2u);

    const TabNote* str2 = findNoteByString(notes, 2);
    const TabNote* str3 = findNoteByString(notes, 3);

    ASSERT_NE(str2, nullptr) << "note should remain on string 2";
    EXPECT_EQ(str2->fret, 6);
    ASSERT_NE(str3, nullptr) << "note should remain on string 3";
    EXPECT_EQ(str3->fret, 6);

    delete score;
}

// same_string_high: str2/fret 13, str3/fret 14 — same-string transpose; frets may exceed maxFrets.
TEST_F(Engraving_TabTransposeTests, sameStringPreservesNotesAboveMaxFret)
{
    setFrettingFlags(true, true);

    struct {
        int semitones;
        int fret2;
        int fret3;
    } const cases[] = {
        { 6, 19, 20 },
        { 7, 20, 21 },
        { 12, 25, 26 },
    };

    for (const auto& c : cases) {
        MasterScore* score = ScoreRW::readScore(DATA_DIR + "same_string_high.mscx");
        ASSERT_TRUE(score) << "semitones=" << c.semitones;
        transposeScore(score, c.semitones);
        auto notes = collectTabNotes(score);
        ASSERT_EQ(notes.size(), 2u) << "semitones=" << c.semitones;
        const TabNote* str2 = findNoteByString(notes, 2);
        const TabNote* str3 = findNoteByString(notes, 3);
        ASSERT_NE(str2, nullptr) << "semitones=" << c.semitones;
        ASSERT_NE(str3, nullptr) << "semitones=" << c.semitones;
        EXPECT_EQ(str2->fret, c.fret2);
        EXPECT_EQ(str3->fret, c.fret3);
        delete score;
    }
}

// Transpose -1: string 3/fret 9 → fret 8 (valid), string 5/fret 0 → fret -1.
// The note on string 3 must NOT be displaced to another string just because
// its chord-mate landed on a negative fret.
TEST_F(Engraving_TabTransposeTests, validFretNotDisplacedByNegativeFretInChord)
{
    setFrettingFlags(true, true);

    MasterScore* score = ScoreRW::readScore(DATA_DIR + "valid_fret_not_displaced.mscx");
    ASSERT_TRUE(score);

    transposeScore(score, -1);

    auto notes = collectTabNotes(score);
    ASSERT_EQ(notes.size(), 2u);

    const TabNote* str3 = findNoteByString(notes, 3);
    const TabNote* str5 = findNoteByString(notes, 5);

    ASSERT_NE(str3, nullptr) << "note should remain on string 3";
    EXPECT_EQ(str3->fret, 8);
    ASSERT_NE(str5, nullptr) << "note should remain on string 5";
    EXPECT_EQ(str5->fret, -1);

    delete score;
}

// A note already at a negative fret must still have its fret updated on a
// subsequent transpose; it must not be "frozen" at the old negative value.
// Two consecutive -1 transposes: str5/fret0 → fret-1 → fret-2 (NOT stays at -1).
TEST_F(Engraving_TabTransposeTests, negativeFretUpdatesOnFurtherTranspose)
{
    setFrettingFlags(true, true);

    MasterScore* score = ScoreRW::readScore(DATA_DIR + "valid_fret_not_displaced.mscx");
    ASSERT_TRUE(score);

    transposeScore(score, -1);
    transposeScore(score, -1);

    auto notes = collectTabNotes(score);
    ASSERT_EQ(notes.size(), 2u);

    const TabNote* str3 = findNoteByString(notes, 3);
    const TabNote* str5 = findNoteByString(notes, 5);

    ASSERT_NE(str3, nullptr) << "note should remain on string 3";
    EXPECT_EQ(str3->fret, 7);
    ASSERT_NE(str5, nullptr) << "note should remain on string 5";
    EXPECT_EQ(str5->fret, -2);

    delete score;
}

// Transpose -6: both notes land on negative frets on their original strings,
// but valid (non-negative) frets exist on lower strings. The detection pass
// resets the chord and fretChords places both notes with non-negative frets.
TEST_F(Engraving_TabTransposeTests, noNegativeFretWhenLowerStringAvailable)
{
    setFrettingFlags(true, true);

    MasterScore* score = ScoreRW::readScore(DATA_DIR + "same_string.mscx");
    ASSERT_TRUE(score);

    transposeScore(score, -6);

    auto notes = collectTabNotes(score);
    ASSERT_EQ(notes.size(), 2u);
    for (size_t i = 0; i < notes.size(); ++i) {
        EXPECT_GE(notes[i].fret, 0)
            << "note " << i << " got negative fret " << notes[i].fret
            << " but lower strings are available";
    }

    delete score;
}

// low_frets: two notes on str4/str5; after -7 both get the same negative fret on their original strings
// (pitch 41 @ 45-4, pitch 36 @ 40-4). They must stay on different strings — no accidental merge onto one string.
TEST_F(Engraving_TabTransposeTests, chordNotesOnDifferentStringsWithNegativeFrets)
{
    setFrettingFlags(true, true);

    MasterScore* score = ScoreRW::readScore(DATA_DIR + "low_frets.mscx");
    ASSERT_TRUE(score);

    transposeScore(score, -7);

    auto notes = collectTabNotes(score);
    ASSERT_EQ(notes.size(), 2u);
    const TabNote* n4 = findNoteByString(notes, 4);
    const TabNote* n5 = findNoteByString(notes, 5);
    ASSERT_NE(n4, nullptr);
    ASSERT_NE(n5, nullptr);
    EXPECT_EQ(n4->fret, -4);
    EXPECT_EQ(n5->fret, -4);

    delete score;
}

// Lowest string: transpose by -8 must keep the note on that string (fret -1), not
// move it to a thinner string because convertPitch found an in-range alternative.
TEST_F(Engraving_TabTransposeTests, lowestStringStaysOnTransposePastOpenString)
{
    setFrettingFlags(true, true);

    MasterScore* score = ScoreRW::readScore(DATA_DIR + "fret_low_string_transpose.mscx");
    ASSERT_TRUE(score);

    transposeScore(score, -8);

    auto notes = collectTabNotes(score);
    ASSERT_EQ(notes.size(), 1u);
    const TabNote* n5 = findNoteByString(notes, 5);
    ASSERT_NE(n5, nullptr) << "note must remain on the lowest string";
    EXPECT_EQ(n5->fret, -1);
    EXPECT_EQ(n5->pitch, 39);

    delete score;
}

// Same-string transpose can yield a deep negative fret on an inner string while the
// lowest string plays the same pitch with a shallower negative fret; prefer bass.
TEST_F(Engraving_TabTransposeTests, preferBassWhenShallowerNegativeOnLowestString)
{
    setFrettingFlags(true, true);

    MasterScore* score = ScoreRW::readScore(DATA_DIR + "prefer_bass_inner_negative.mscx");
    ASSERT_TRUE(score);

    transposeScore(score, -12);

    auto notes = collectTabNotes(score);
    ASSERT_EQ(notes.size(), 1u);
    const TabNote* n5 = findNoteByString(notes, 5);
    ASSERT_NE(n5, nullptr) << "expected note to move to lowest string";
    EXPECT_EQ(n5->fret, -1);
    EXPECT_EQ(n5->pitch, 39);

    delete score;
}

// neg_fret_chord: path-independent assignment for -7 vs direct -8 (same strings, frets differ by one semitone step).
TEST_F(Engraving_TabTransposeTests, negFretChordAssignmentIsPathIndependent)
{
    setFrettingFlags(true, true);

    {
        MasterScore* score = ScoreRW::readScore(DATA_DIR + "neg_fret_chord.mscx");
        ASSERT_TRUE(score);
        transposeScore(score, -7);

        auto notes = collectTabNotes(score);
        ASSERT_EQ(notes.size(), 3u);

        const TabNote* n5 = findNoteByString(notes, 5);
        const TabNote* n4 = findNoteByString(notes, 4);
        const TabNote* n3 = findNoteByString(notes, 3);
        ASSERT_NE(n5, nullptr) << "no note on string 5 at -7";
        ASSERT_NE(n4, nullptr) << "no note on string 4 at -7";
        ASSERT_NE(n3, nullptr) << "no note on string 3 at -7";
        EXPECT_EQ(n5->fret, -7);
        EXPECT_EQ(n4->fret,  2);
        EXPECT_EQ(n3->fret,  0);

        delete score;
    }

    {
        MasterScore* score = ScoreRW::readScore(DATA_DIR + "neg_fret_chord.mscx");
        ASSERT_TRUE(score);
        transposeScore(score, -8);

        auto notes = collectTabNotes(score);
        ASSERT_EQ(notes.size(), 3u);

        const TabNote* n5 = findNoteByString(notes, 5);
        const TabNote* n4 = findNoteByString(notes, 4);
        const TabNote* n3 = findNoteByString(notes, 3);
        ASSERT_NE(n5, nullptr) << "no note on string 5 at -8";
        ASSERT_NE(n4, nullptr) << "no note on string 4 at -8";
        ASSERT_NE(n3, nullptr) << "no note on string 3 at -8";
        EXPECT_EQ(n5->fret, -8);
        EXPECT_EQ(n4->fret,  1);
        EXPECT_EQ(n3->fret, -1);

        delete score;
    }
}

// two_strings_different_frets: str2/fr5 + str3/fr7, transpose -6.
// One note gets a negative fret (-1 on str2), the other stays positive (fr1 on str3).
// The negative-fret note should move to str3/fr4 and displace the positive note to str4/fr6,
// not leave the positive note on str3 and push the higher pitch to str4/fr9.
TEST_F(Engraving_TabTransposeTests, negFretNoteDisplacesPositiveFretToOptimalString)
{
    setFrettingFlags(true, true);

    MasterScore* score = ScoreRW::readScore(DATA_DIR + "two_strings_different_frets.mscx");
    ASSERT_TRUE(score);

    transposeScore(score, -6);

    auto notes = collectTabNotes(score);
    ASSERT_EQ(notes.size(), 2u);

    const TabNote* n3 = findNoteByString(notes, 3);
    const TabNote* n4 = findNoteByString(notes, 4);
    ASSERT_NE(n3, nullptr) << "expected a note on string 3";
    ASSERT_NE(n4, nullptr) << "expected a note on string 4";
    EXPECT_EQ(n3->pitch, 54) << "pitch 54 should be on str3";
    EXPECT_EQ(n3->fret, 4) << "pitch 54 should be on str3/fr4";
    EXPECT_EQ(n4->pitch, 51) << "pitch 51 should be on str4";
    EXPECT_EQ(n4->fret, 6) << "pitch 51 should be on str4/fr6";

    delete score;
}

// Capo TAB_ONLY + two notes on string 5 (one unfrettable with capo).
// Without the fix, pitch 47 gets displaced to string 0 / fret -18.
TEST_F(Engraving_TabTransposeTests, capoTabOnlyDoesNotCascadeNegativeFrets)
{
    setFrettingFlags(true, true);

    // updateCapo must run before doLayout (ScoreRW::readScore doesn't do this).
    static const muse::modularity::ContextPtr ctx = std::make_shared<muse::modularity::Context>(1);
    muse::io::path_t path = ScoreRW::rootPath().appendingComponent(DATA_DIR) + "capo_tab_only_same_string.mscx";
    MasterScore* score = compat::ScoreAccess::createMasterScoreWithBaseStyle(ctx);
    score->setFileInfoProvider(std::make_shared<LocalFileInfoProvider>(path));
    {
        ScoreLoad sl;
        auto rv = compat::loadMsczOrMscx(score, path.toString(), false);
        ASSERT_TRUE(rv) << "failed to load fixture";
    }
    score->updateCapo();
    score->doLayout();

    auto notes = collectTabNotes(score);
    ASSERT_EQ(notes.size(), 6u);

    const TabNote* n1 = findNoteByString(notes, 1);
    const TabNote* n2 = findNoteByString(notes, 2);
    const TabNote* n3 = findNoteByString(notes, 3);
    const TabNote* n4 = findNoteByString(notes, 4);
    ASSERT_NE(n1, nullptr);
    ASSERT_NE(n2, nullptr);
    ASSERT_NE(n3, nullptr);
    ASSERT_NE(n4, nullptr);
    EXPECT_EQ(n1->fret, 4);
    EXPECT_EQ(n2->fret, 3);
    EXPECT_EQ(n3->fret, 5);
    EXPECT_EQ(n4->fret, 6);

    // pitch 47 must stay on string 5 / fret 6, not be displaced to string 0 / fret -18
    bool found47onStr5 = false;
    for (const auto& n : notes) {
        if (n.pitch == 47) {
            EXPECT_EQ(n.string, 5) << "pitch 47 should stay on string 5, not be displaced";
            EXPECT_EQ(n.fret, 6) << "pitch 47 should keep fret 6";
            found47onStr5 = true;
        }
    }
    EXPECT_TRUE(found47onStr5) << "pitch 47 note not found";

    delete score;
}

// high_frets: same-string +9; second fret can exceed maxFrets without changing strings.
TEST_F(Engraving_TabTransposeTests, sameStringTransposeKeepsStringsWithFretAboveMax)
{
    setFrettingFlags(true, true);

    MasterScore* score = ScoreRW::readScore(DATA_DIR + "high_frets.mscx");
    ASSERT_TRUE(score);

    transposeScore(score, 9);

    auto notes = collectTabNotes(score);
    ASSERT_EQ(notes.size(), 2u);

    const TabNote* n0 = findNoteByString(notes, 0);
    const TabNote* n1 = findNoteByString(notes, 1);
    ASSERT_NE(n0, nullptr) << "note should remain on string 0";
    ASSERT_NE(n1, nullptr) << "note should remain on string 1";
    EXPECT_EQ(n0->fret, 23);
    EXPECT_EQ(n1->fret, 29);

    delete score;
}

TEST_F(Engraving_TabTransposeTests, bendFretsSurviveExcerptLayoutAndTranspose)
{
    for (bool preferSameString : { false, true }) {
        for (bool allowNegativeFrets : { false, true }) {
            SCOPED_TRACE(preferSameString);
            SCOPED_TRACE(allowNegativeFrets);
            setFrettingFlags(preferSameString, allowNegativeFrets);
            std::unique_ptr<MasterScore> score(ScoreRW::readScore(u"../../../vtest/scores/vibrato-2.mscz"));
            ASSERT_TRUE(score);
            score->doLayout();

            Score* part = score->createScore();
            Excerpt* excerpt = new Excerpt(score.get());
            excerpt->setExcerptScore(part);
            part->setExcerpt(excerpt);
            score->excerpts().push_back(excerpt);
            excerpt->setName(u"Guitar");
            excerpt->setParts({ score->parts().front() });
            Excerpt::createExcerpt(excerpt);

            std::array<std::array<Note*, 3>, 2> chains {};
            const std::array<Score*, 2> scores { score.get(), part };
            for (size_t i = 0; i < scores.size(); ++i) {
                Note* end = nullptr;
                for (Segment& segment : scores[i]->firstMeasure()->segments()) {
                    EngravingItem* item = segment.element(4);
                    if (item && item->isChord() && toChord(item)->upNote()->pitch() == 62) {
                        ASSERT_EQ(end, nullptr);
                        end = toChord(item)->upNote();
                    }
                }
                ASSERT_TRUE(end);
                ASSERT_TRUE(end->bendBack());
                Note* middle = end->bendBack()->startNote();
                ASSERT_TRUE(middle);
                ASSERT_TRUE(middle->bendBack());
                Note* start = middle->bendBack()->startNote();
                ASSERT_TRUE(start);
                chains[i] = { start, middle, end };
            }

            auto checkFrets = [&](int semitones) {
                const std::array<int, 3> pitches { 59, 60, 62 };
                for (const auto& chain : chains) {
                    for (size_t i = 0; i < chain.size(); ++i) {
                        EXPECT_EQ(chain[i]->pitch(), pitches[i] + semitones);
                        EXPECT_EQ(chain[i]->string(), 1);
                        EXPECT_EQ(chain[i]->fret(), semitones);
                    }
                }
            };

            score->doLayout();
            part->doLayout();
            checkFrets(0);

            // Bend starts must still refret when transposed; continuation notes share that fret.
            transposeScore(score.get(), 2);
            part->doLayout();
            checkFrets(2);

            EditData editData;
            score->transactionManager()->undoRedo(true, &editData);
            score->doLayout();
            part->doLayout();
            checkFrets(0);

            score->transactionManager()->undoRedo(false, &editData);
            score->doLayout();
            part->doLayout();
            checkFrets(2);
        }
    }
}
