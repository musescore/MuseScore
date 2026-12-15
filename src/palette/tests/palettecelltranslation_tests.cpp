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

#include <QTranslator>
#include <QCoreApplication>

#include "modularity/ioc.h"

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/textbase.h"
#include "engraving/dom/textline.h"
#include "engraving/ipalettescoreprovider.h"
#include "engraving/dom/engravingitem.h"

#include "palette/internal/palettecell.h"
#include "palette/internal/palettecompat.h"
#include "palette/internal/palettecreator.h"

using namespace muse;
using namespace mu::engraving;
using namespace mu::palette;

namespace {
const std::string TEST_MODULE("palette_utests");
constexpr modularity::IoCID TEST_CONTEXT_ID = 2;

class FakePaletteScoreProvider : public IPaletteScoreProvider
{
public:
    explicit FakePaletteScoreProvider(MasterScore* score)
        : m_score(score) {}
    MasterScore* paletteScore() const override { return m_score; }

private:
    MasterScore* m_score = nullptr;
};

//! Fake "locale": translates palette strings to upper case
class UpperCaseTranslator : public QTranslator
{
public:
    QString translate(const char* context, const char* sourceText, const char*, int) const override
    {
        if (QByteArray(context) != "palette") {
            return QString();
        }
        return QString::fromUtf8(sourceText).toUpper();
    }

    bool isEmpty() const override { return false; }
};
}

class Palette_CellTranslationTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);
        m_score.reset(compat::ScoreAccess::createMasterScore(m_iocCtx));
        m_provider = std::make_shared<FakePaletteScoreProvider>(m_score.get());
        modularity::ioc(m_iocCtx)->registerExport<IPaletteScoreProvider>(TEST_MODULE, m_provider);
    }

    void TearDown() override
    {
        QCoreApplication::removeTranslator(&m_translator);
        modularity::ioc(m_iocCtx)->unregister<IPaletteScoreProvider>(TEST_MODULE);
        m_provider.reset();
        m_score.reset();
        modularity::removeIoC(m_iocCtx);
    }

    void installTranslator()
    {
        QCoreApplication::installTranslator(&m_translator);
    }

    PaletteCellPtr makeTextLineCell(const String& beginText, bool system = false)
    {
        auto line = std::make_shared<TextLine>(m_score->dummy(), system);
        line->setBeginText(beginText);
        auto cell = std::make_shared<PaletteCell>(m_iocCtx, line, QString("line"));
        cell->setElementTranslated(true);
        return cell;
    }

    static String beginTextOf(const ElementPtr& e)
    {
        return toTextLine(e.get())->beginText();
    }

    //! A cell as an older build saved it (no trElement attribute), read back
    PaletteCellPtr loadOldTextLineCell(const String& beginText, bool system = false, bool custom = false)
    {
        auto line = std::make_shared<TextLine>(m_score->dummy(), system);
        line->setBeginText(beginText);
        PaletteCell cell(m_iocCtx, line, QString("line"));
        cell.custom = custom;
        const QByteArray data = cell.toMimeData();
        EXPECT_EQ(data.contains("custom=\"1\""), custom);
        EXPECT_FALSE(data.contains("trElement"));
        return PaletteCell::fromMimeData(data, m_iocCtx);
    }

    //! A translated cell, written and read back while the translation is active
    PaletteCellPtr writeAndReadTranslatedCell()
    {
        installTranslator();
        const QByteArray data = makeTextLineCell(u"Staff")->toMimeData();
        EXPECT_TRUE(data.contains("trElement=\"1\""));
        return PaletteCell::fromMimeData(data, m_iocCtx);
    }

    void checkRetranslate(const PaletteCellPtr& cell, const String& english)
    {
        installTranslator();
        cell->retranslate();

        ASSERT_TRUE(cell->untranslatedElement);
        EXPECT_EQ(beginTextOf(cell->element), english.toUpper());
        EXPECT_EQ(beginTextOf(cell->untranslatedElement), english);
    }

    void checkOldCellIsTranslatedOnRead(const String& english, bool system)
    {
        installTranslator();
        PaletteCellPtr cell = loadOldTextLineCell(english, system);

        ASSERT_TRUE(cell);
        ASSERT_TRUE(cell->element->isTextLine());
        ASSERT_TRUE(cell->untranslatedElement);
        EXPECT_EQ(beginTextOf(cell->element), english.toUpper());
        EXPECT_EQ(beginTextOf(cell->untranslatedElement), english);
    }

    void checkCreatorTextLines(const PalettePtr& palette)
    {
        std::vector<std::pair<PaletteCellPtr, String> > lines;
        for (const PaletteCellPtr& cell : palette->cells()) {
            if (!cell->element->isTextLine()) {
                continue;
            }
            const String text = beginTextOf(cell->element);
            if (text == u"Staff" || text == u"System") {
                lines.emplace_back(cell, text);
            }
        }
        ASSERT_EQ(lines.size(), 2);

        installTranslator();
        for (const auto& [cell, text] : lines) {
            cell->retranslate();
            ASSERT_TRUE(cell->untranslatedElement);
            EXPECT_EQ(beginTextOf(cell->untranslatedElement), text);
            EXPECT_EQ(beginTextOf(cell->element), text.toUpper());
        }
    }

    modularity::ContextPtr m_iocCtx;
    std::unique_ptr<MasterScore> m_score;
    std::shared_ptr<FakePaletteScoreProvider> m_provider;
    UpperCaseTranslator m_translator;
};

TEST_F(Palette_CellTranslationTests, StaffTextLineCell_Retranslate_TranslatesBeginTextKeepsOriginal)
{
    //! [GIVEN] A translated Staff text line cell
    PaletteCellPtr cell = makeTextLineCell(u"Staff");
    EXPECT_EQ(beginTextOf(cell->element), u"Staff");

    //! [WHEN] The language changes
    //! [THEN] The displayed begin text is translated, the original stays English
    checkRetranslate(cell, u"Staff");
}

TEST_F(Palette_CellTranslationTests, SystemTextLineCell_Retranslate_TranslatesBeginTextKeepsOriginal)
{
    //! [GIVEN] A translated System text line cell
    PaletteCellPtr cell = makeTextLineCell(u"System", true);

    //! [WHEN] The language changes
    //! [THEN] The displayed begin text is translated, the original stays English
    checkRetranslate(cell, u"System");
}

TEST_F(Palette_CellTranslationTests, TextLineCell_LanguageSwitchedBack_RestoresEnglish)
{
    //! [GIVEN] A cell which shows the translation
    PaletteCellPtr cell = makeTextLineCell(u"Staff");
    checkRetranslate(cell, u"Staff");

    //! [WHEN] The language changes back
    QCoreApplication::removeTranslator(&m_translator);
    cell->retranslate();

    //! [THEN] The English text is restored
    EXPECT_EQ(beginTextOf(cell->element), u"Staff");
}

TEST_F(Palette_CellTranslationTests, TextLineCell_NotMarkedTranslated_IsNotTranslated)
{
    //! [GIVEN] A custom text line cell without the translation flag
    auto line = std::make_shared<TextLine>(m_score->dummy());
    line->setBeginText(u"Staff");
    PaletteCell cell(m_iocCtx, line, QString("line"));

    //! [WHEN]
    installTranslator();
    cell.retranslate();

    //! [THEN] User text is left alone
    EXPECT_FALSE(cell.untranslatedElement);
    EXPECT_EQ(beginTextOf(cell.element), u"Staff");
}

TEST_F(Palette_CellTranslationTests, TextLineCell_WriteRead_KeepsTranslationFlagAndEnglishOriginal)
{
    //! [WHEN] A translated text line cell is written and read back
    PaletteCellPtr loaded = writeAndReadTranslatedCell();

    //! [THEN] The flag and the English original survive, and the display is translated
    ASSERT_TRUE(loaded);
    ASSERT_TRUE(loaded->element->isTextLine());
    ASSERT_TRUE(loaded->untranslatedElement);
    EXPECT_EQ(beginTextOf(loaded->untranslatedElement), u"Staff");
    EXPECT_EQ(beginTextOf(loaded->element), u"STAFF");
}

TEST_F(Palette_CellTranslationTests, ReadTextLineCell_LanguageSwitchedOff_RestoresEnglish)
{
    //! [GIVEN] A translated text line cell which was written and read back
    PaletteCellPtr loaded = writeAndReadTranslatedCell();
    ASSERT_TRUE(loaded);
    ASSERT_TRUE(loaded->element->isTextLine());

    //! [WHEN] Language is switched off
    QCoreApplication::removeTranslator(&m_translator);
    loaded->retranslate();

    //! [THEN]
    EXPECT_EQ(beginTextOf(loaded->element), u"Staff");
}

TEST_F(Palette_CellTranslationTests, MigratedInstrumentChangeCell_IsTranslated)
{
    //! [GIVEN] An old palette cell with an instrument change
    InstrumentChange* old = Factory::createInstrumentChange(m_score->dummy());
    old->setXmlText(u"Whatever the old file had");
    PaletteCell cell(m_iocCtx, ElementPtr(old), QString("instr"));

    //! [WHEN] The cell is migrated while a translation is active
    installTranslator();
    PaletteCompat::migrateOldPaletteCellIfNeeded(&cell, m_score.get());

    //! [THEN] The new element keeps the English original and shows the translation
    ASSERT_TRUE(cell.untranslatedElement);
    ASSERT_TRUE(cell.element->isInstrumentChange());
    EXPECT_EQ(toTextBase(cell.untranslatedElement.get())->xmlText(), u"Change instr.");
    EXPECT_EQ(toTextBase(cell.element.get())->xmlText(), u"CHANGE INSTR.");
}

TEST_F(Palette_CellTranslationTests, SavedStaffTextLineCell_IsTranslatedOnRead)
{
    //! [WHEN] A Staff text line cell saved by an older build is read
    //! [THEN] It shows the translation and keeps the English original
    checkOldCellIsTranslatedOnRead(u"Staff", false);
}

TEST_F(Palette_CellTranslationTests, SavedSystemTextLineCell_IsTranslatedOnRead)
{
    //! [WHEN] A System text line cell saved by an older build is read
    //! [THEN] It shows the translation and keeps the English original
    checkOldCellIsTranslatedOnRead(u"System", true);
}

TEST_F(Palette_CellTranslationTests, SavedCustomTextLineCell_IsNotTranslatedOnRead)
{
    //! [GIVEN] A translation is active
    installTranslator();

    //! [WHEN] A saved cell with the user's own text is read
    PaletteCellPtr cell = loadOldTextLineCell(u"My line");
    ASSERT_TRUE(cell);
    ASSERT_TRUE(cell->element->isTextLine());

    //! [THEN] It is left alone
    EXPECT_FALSE(cell->untranslatedElement);
    EXPECT_EQ(beginTextOf(cell->element), u"My line");
}

TEST_F(Palette_CellTranslationTests, SavedUserTextLineCell_WithSystemText_IsNotTranslatedOnRead)
{
    //! [GIVEN] A translation is active
    installTranslator();

    //! [WHEN] A saved custom cell whose text happens to be "System" is read
    PaletteCellPtr cell = loadOldTextLineCell(u"System", false, true);
    ASSERT_TRUE(cell);
    ASSERT_TRUE(cell->element->isTextLine());
    EXPECT_TRUE(cell->custom);

    //! [THEN] It is left alone
    EXPECT_FALSE(cell->untranslatedElement);
    EXPECT_EQ(beginTextOf(cell->element), u"System");
}

TEST_F(Palette_CellTranslationTests, DroppedTextLineCell_WithStaffText_IsNotTranslatedOnRead)
{
    //! [GIVEN] A translation is active
    installTranslator();

    //! [GIVEN] A score line with the user's own text, which happens to be "Staff"
    TextLine line(m_score->dummy());
    line.setBeginText(u"Staff");
    const QByteArray elementData = line.mimeData().toQByteArray();
    ASSERT_FALSE(elementData.isEmpty());

    //! [GIVEN] A cell made by dropping it on a palette
    PaletteCellPtr dropped = PaletteCell::fromElementMimeData(elementData, m_iocCtx);
    ASSERT_TRUE(dropped);
    ASSERT_TRUE(dropped->element->isTextLine());
    EXPECT_EQ(beginTextOf(dropped->element), u"Staff");
    EXPECT_TRUE(dropped->custom);

    //! [WHEN] The cell is passed on to the palette model, as on drop
    const QByteArray cellData = dropped->toMimeData();
    EXPECT_TRUE(cellData.contains("custom=\"1\""));
    PaletteCellPtr inserted = PaletteCell::fromMimeData(cellData, m_iocCtx);
    ASSERT_TRUE(inserted);

    //! [THEN] The user's text is left alone
    EXPECT_FALSE(inserted->untranslatedElement);
    EXPECT_EQ(beginTextOf(inserted->element), u"Staff");
}

TEST_F(Palette_CellTranslationTests, CreatorDefaultLinesPalette_StaffAndSystemLinesAreTranslated)
{
    PaletteCreator creator(m_iocCtx);
    checkCreatorTextLines(creator.newLinesPalette(true));
}

TEST_F(Palette_CellTranslationTests, CreatorFullLinesPalette_StaffAndSystemLinesAreTranslated)
{
    PaletteCreator creator(m_iocCtx);
    checkCreatorTextLines(creator.newLinesPalette(false));
}

TEST_F(Palette_CellTranslationTests, CreatorDefaultTextPalette_StaffAndSystemLinesAreTranslated)
{
    PaletteCreator creator(m_iocCtx);
    checkCreatorTextLines(creator.newTextPalette(true));
}

TEST_F(Palette_CellTranslationTests, CreatorFullTextPalette_StaffAndSystemLinesAreTranslated)
{
    PaletteCreator creator(m_iocCtx);
    checkCreatorTextLines(creator.newTextPalette(false));
}
