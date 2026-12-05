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

#include "global/io/buffer.h"

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/symbol.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/iengravingfont.h"
#include "engraving/iengravingfontsprovider.h"
#include "engraving/rw/compat/compatutils.h"
#include "engraving/style/defaultstyle.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

static const String OVERSIZED_NOTEHEADS_DATA_DIR(u"oversizednoteheads_data/");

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
        score->transactionManager()->transaction(TranslatableString::untranslatable("Create score"), [&](Transaction& tx) {
            score->appendMeasures(tx, 1);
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

    // Reads a style file that has the given font and doesn't mention the setting
    static bool turnedOnByStyleFile(const char* version, const char* fontName)
    {
        MStyle style = DefaultStyle::baseStyle();
        muse::ByteArray data(String(u"<museScore version=\"%1\"><Style><musicalSymbolFont>%2</musicalSymbolFont></Style></museScore>")
                             .arg(String::fromAscii(version), String::fromAscii(fontName)).toUtf8());
        muse::io::Buffer buffer(&data);
        buffer.open(muse::io::IODevice::ReadOnly);
        EXPECT_TRUE(style.read(&buffer));
        return style.styleB(Sid::oversizedNoteheads);
    }

    // The symbol with the given font of its own, attached to a note in the first bar
    static const Symbol* findSymbol(const MasterScore* score, const std::string& fontName)
    {
        for (const Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest); segment;
             segment = segment->next(SegmentType::ChordRest)) {
            const EngravingItem* item = segment->element(0);
            if (!item || !item->isChord()) {
                continue;
            }
            for (const EngravingItem* child : toChord(item)->upNote()->el()) {
                if (child->isSymbol() && toSymbol(child)->scoreFont() && toSymbol(child)->scoreFont()->name() == fontName) {
                    return toSymbol(child);
                }
            }
        }
        return nullptr;
    }

    muse::GlobalInject<IEngravingFontsProvider> engravingFonts;
};

// An oversized notehead doesn't take anchors from the regular one, which has another size
TEST_F(Engraving_OversizedNoteheadsTests, anchorsNotShared)
{
    const IEngravingFontPtr bravura = font("Bravura");
    const PointF regularCutOut = bravura->smuflAnchor(SymId::noteheadBlack, SmuflAnchorId::cutOutNW, 1.0);
    EXPECT_FALSE(regularCutOut.isNull());
    EXPECT_NE(bravura->smuflAnchor(SymId::noteheadBlackOversized, SmuflAnchorId::cutOutNW, 1.0), regularCutOut);
}

// Petaluma always uses its regular noteheads: its oversized ones are identical, but have no anchors
TEST_F(Engraving_OversizedNoteheadsTests, petalumaStaysRegular)
{
    std::unique_ptr<MasterScore> score = createScore(u"Petaluma");
    setOversizedNoteheads(score.get(), true);
    EXPECT_EQ(score->resolveSym(SymId::noteheadBlack), SymId::noteheadBlack);
}

// Choosing Bravura with its engraving defaults turns oversized noteheads on
TEST_F(Engraving_OversizedNoteheadsTests, bravuraDefaults)
{
    EXPECT_TRUE(turnedOnByFontDefaults("Bravura"));
}

// Choosing another font with its engraving defaults turns them off
TEST_F(Engraving_OversizedNoteheadsTests, otherFontDefaults)
{
    EXPECT_FALSE(font("Petaluma")->hasOversizedNoteheadsSupport());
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

// A style file from before 4.8 turns oversized noteheads on if its font has them
TEST_F(Engraving_OversizedNoteheadsTests, olderStyleFile)
{
    EXPECT_TRUE(turnedOnByStyleFile("4.70", "Bravura"));
}

// A style file from before 4.8 leaves them off if its font doesn't have them
TEST_F(Engraving_OversizedNoteheadsTests, olderStyleFileWithoutOversized)
{
    EXPECT_FALSE(turnedOnByStyleFile("4.70", "Leland"));
}

// A current style file gets the default when it doesn't mention the setting
TEST_F(Engraving_OversizedNoteheadsTests, currentStyleFile)
{
    EXPECT_FALSE(turnedOnByStyleFile("4.80", "Bravura"));
}

// A font without oversized noteheads draws its regular ones in their place
TEST_F(Engraving_OversizedNoteheadsTests, regularInPlaceOfOversized)
{
    const IEngravingFontPtr leland = font("Leland");
    EXPECT_TRUE(leland->isValid(SymId::noteheadBlackOversized));
    EXPECT_EQ(leland->symCode(SymId::noteheadBlackOversized), leland->symCode(SymId::noteheadBlack));
    EXPECT_EQ(leland->bbox(SymId::noteheadBlackOversized, 1.0), leland->bbox(SymId::noteheadBlack, 1.0));
}

// In a 4.7.6 score, a notehead symbol with Bravura as its own font becomes the oversized notehead
TEST_F(Engraving_OversizedNoteheadsTests, olderSymbolWithOversizedFont)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(OVERSIZED_NOTEHEADS_DATA_DIR + u"notehead-symbols-476.mscz"));
    ASSERT_TRUE(score);
    const Symbol* symbol = findSymbol(score.get(), "Bravura");
    ASSERT_TRUE(symbol);
    EXPECT_EQ(symbol->sym(), SymId::noteheadBlackOversized);
}

// An older notehead symbol without a font of its own stays regular: it follows the score's font and setting
TEST_F(Engraving_OversizedNoteheadsTests, olderSymbolWithoutFont)
{
    std::unique_ptr<MasterScore> score = createScore(u"Bravura");
    std::unique_ptr<Symbol> symbol(Factory::createSymbol(score->dummy()));
    symbol->setSym(SymId::noteheadBlack);
    compat::CompatUtils::useOversizedNoteheadSymbol(symbol.get());
    EXPECT_EQ(symbol->sym(), SymId::noteheadBlack);
}
