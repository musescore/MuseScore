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

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/iengravingfont.h"
#include "engraving/iengravingfontsprovider.h"

using namespace mu::engraving;

class Engraving_OversizedNoteheadsTests : public ::testing::Test
{
protected:
    IEngravingFontPtr font(const std::string& name) const
    {
        return engravingFonts()->fontByName(name);
    }

    bool turnedOnByFontDefaults(const std::string& fontName) const
    {
        return font(fontName)->engravingDefaults().at(Sid::oversizedNoteheads).toBool();
    }

    // One staff, one bar, a quarter note C4 at the start
    static std::unique_ptr<MasterScore> createScore(const String& fontName)
    {
        std::unique_ptr<MasterScore> score(compat::ScoreAccess::createMasterScoreWithBaseStyle(nullptr));
        Part* part = new Part(score.get());
        score->appendPart(part);
        score->appendStaff(Factory::createStaff(part));
        score->transactionManager()->transaction(TranslatableString::untranslatable("Create score"), [&](Transaction&) {
            score->appendMeasures(1);
            score->undoChangeStyleVal(Sid::musicalSymbolFont, fontName);
            Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest);
            score->setNoteRest(segment, 0, NoteVal(60), Fraction(1, 4));
        });
        return score;
    }

    static Note* firstNote(MasterScore* score)
    {
        Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest);
        EngravingItem* item = segment ? segment->element(0) : nullptr;
        return item && item->isChord() ? toChord(item)->upNote() : nullptr;
    }

    static void setOversizedNoteheads(MasterScore* score, bool use)
    {
        score->transactionManager()->transaction(TranslatableString::untranslatable("Use oversized noteheads"), [&](Transaction&) {
            score->undoChangeStyleVal(Sid::oversizedNoteheads, use);
        });
    }

    muse::GlobalInject<IEngravingFontsProvider> engravingFonts;
};

// An oversized notehead takes the anchors it lacks from the regular one.
// Petaluma's oversized noteheads have no anchors at all.
TEST_F(Engraving_OversizedNoteheadsTests, missingAnchors)
{
    const IEngravingFontPtr petaluma = font("Petaluma");
    const PointF regularStem = petaluma->smuflAnchor(SymId::noteheadBlack, SmuflAnchorId::stemUpSE, 1.0);
    EXPECT_FALSE(regularStem.isNull());
    EXPECT_EQ(petaluma->smuflAnchor(SymId::noteheadBlackOversized, SmuflAnchorId::stemUpSE, 1.0), regularStem);
}

// Choosing Bravura with its engraving defaults turns oversized noteheads on
TEST_F(Engraving_OversizedNoteheadsTests, bravuraDefaults)
{
    EXPECT_TRUE(turnedOnByFontDefaults("Bravura"));
}

// Choosing another font with its engraving defaults turns them off, also when it has oversized noteheads
TEST_F(Engraving_OversizedNoteheadsTests, otherFontDefaults)
{
    EXPECT_TRUE(font("Petaluma")->hasOversizedNoteheadsSupport());
    EXPECT_FALSE(turnedOnByFontDefaults("Petaluma"));

    EXPECT_FALSE(font("Leland")->hasOversizedNoteheadsSupport());
    EXPECT_FALSE(turnedOnByFontDefaults("Leland"));
}

// A new score uses regular noteheads, and oversized ones when turned on
TEST_F(Engraving_OversizedNoteheadsTests, turnOnAndUndo)
{
    std::unique_ptr<MasterScore> score = createScore(u"Bravura");
    EXPECT_FALSE(score->style().styleB(Sid::oversizedNoteheads));
    Note* note = firstNote(score.get());
    ASSERT_TRUE(note);
    ASSERT_EQ(note->noteHead(), SymId::noteheadBlack);
    EXPECT_EQ(score->resolveSym(note->noteHead()), SymId::noteheadBlack);
    const double regularWidth = note->headWidth();

    setOversizedNoteheads(score.get(), true);
    EXPECT_EQ(score->resolveSym(note->noteHead()), SymId::noteheadBlackOversized);
    EXPECT_GT(note->headWidth(), regularWidth);

    score->undoRedo(true, nullptr);
    EXPECT_EQ(score->resolveSym(note->noteHead()), SymId::noteheadBlack);
    EXPECT_DOUBLE_EQ(note->headWidth(), regularWidth);
}
