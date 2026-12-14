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

#if (defined (_MSCVER) || defined (_MSC_VER))
#pragma warning(disable: 4459) // _t hides global declaration
#endif

#include <gtest/gtest.h>

#include <QImage>
#include <QPainter>
#include <QTextDocument>
#include <QtMath>

#include "draw/painter.h"

#include "engraving/dom/chordrest.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/page.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/text.h"
#include "engraving/editing/textedit.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"
#include "engraving/rendering/iscorerenderer.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t TEXTBASE_DATA_DIR("textbase_data/");

class Engraving_TextBaseTests : public ::testing::Test
{
public:
    Dynamic* addDynamic(MasterScore* score);
    StaffText* addStaffText(MasterScore* score);
};

Dynamic* Engraving_TextBaseTests::addDynamic(MasterScore* score)
{
    Dynamic* dynamic = new Dynamic(score->dummy());
    dynamic->setXmlText("<sym>dynamicForte</sym>");
    ChordRest* chordRest = score->firstSegment(SegmentType::ChordRest)->nextChordRest(0);
    EditData ed;
    ed.dropElement = dynamic;
    chordRest->drop(score->transactionManager()->currentOrDummyTransaction(), ed);
    return dynamic;
}

TEST_F(Engraving_TextBaseTests, createDynamic)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    addDynamic(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "createDynamic.mscx", TEXTBASE_DATA_DIR + "createDynamic-ref.mscx"));
}

TEST_F(Engraving_TextBaseTests, dynamicAddTextBefore)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    Dynamic* dynamic = addDynamic(score);
    EditData ed;
    dynamic->startEdit(ed);
    score->startCmd(TranslatableString::untranslatable("Edit dynamic text (test)"));
    score->undo(new InsertText(dynamic->cursor(), String(u"poco ")));
    score->endCmd();
    dynamic->endEdit(ed);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "dynamicAddTextBefore.mscx", TEXTBASE_DATA_DIR + "dynamicAddTextBefore-ref.mscx"));
}

TEST_F(Engraving_TextBaseTests, dynamicAddTextAfter)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    Dynamic* dynamic = addDynamic(score);
    EditData ed;
    ed.s = String(u" ma non troppo");
    dynamic->startEdit(ed);
    score->startCmd(TranslatableString::untranslatable("Edit dynamic text (test)"));
    dynamic->cursor()->moveCursorToEnd();
    dynamic->edit(ed);
    score->endCmd();
    dynamic->endEdit(ed);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "dynamicAddTextAfter.mscx", TEXTBASE_DATA_DIR + "dynamicAddTextAfter-ref.mscx"));
}

TEST_F(Engraving_TextBaseTests, dynamicAddTextNoItalic)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    Dynamic* dynamic = addDynamic(score);
    EditData ed;
    dynamic->startEdit(ed);
    score->startCmd(TranslatableString::untranslatable("Edit dynamic text (test)"));
    dynamic->setProperty(Pid::FONT_STYLE, PropertyValue::fromValue(0));
    score->undo(new InsertText(dynamic->cursor(), String(u"moderately ")));
    score->endCmd();
    dynamic->endEdit(ed);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "dynamicAddTextNoItalic.mscx", TEXTBASE_DATA_DIR + "dynamicAddTextNoItalic-ref.mscx"));
}

StaffText* Engraving_TextBaseTests::addStaffText(MasterScore* score)
{
    StaffText* staffText = new StaffText(score->dummy());
    ChordRest* chordRest = score->firstSegment(SegmentType::ChordRest)->nextChordRest(0);
    EditData ed;
    ed.dropElement = staffText;
    chordRest->drop(score->transactionManager()->currentOrDummyTransaction(), ed);
    return staffText;
}

TEST_F(Engraving_TextBaseTests, getFontStyleProperty)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    StaffText* staffText = addStaffText(score);
    EditData ed;
    staffText->startEdit(ed);
    score->undo(new InsertText(staffText->cursor(), String(u"normal ")));
    staffText->setProperty(Pid::FONT_STYLE, PropertyValue::fromValue(static_cast<int>(FontStyle::Bold)));
    score->undo(new InsertText(staffText->cursor(), String(u"bold")));
    staffText->cursor()->moveCursorToStart();
    EXPECT_EQ(staffText->getProperty(Pid::FONT_STYLE), PropertyValue::fromValue(0));
    staffText->cursor()->movePosition(TextCursor::MoveOperation::NextWord, TextCursor::MoveMode::KeepAnchor);
    EXPECT_EQ(staffText->getProperty(Pid::FONT_STYLE), PropertyValue::fromValue(0));
    staffText->cursor()->movePosition(TextCursor::MoveOperation::End, TextCursor::MoveMode::KeepAnchor);
    EXPECT_EQ(staffText->getProperty(Pid::FONT_STYLE), PropertyValue::fromValue(0));
    staffText->cursor()->movePosition(TextCursor::MoveOperation::WordLeft, TextCursor::MoveMode::MoveAnchor);
    EXPECT_EQ(staffText->getProperty(Pid::FONT_STYLE), PropertyValue::fromValue(static_cast<int>(FontStyle::Normal)));
    staffText->cursor()->movePosition(TextCursor::MoveOperation::NextWord, TextCursor::MoveMode::KeepAnchor);
    EXPECT_EQ(staffText->getProperty(Pid::FONT_STYLE), PropertyValue::fromValue(static_cast<int>(FontStyle::Bold)));
    staffText->endEdit(ed);
    EXPECT_EQ(staffText->getProperty(Pid::FONT_STYLE), PropertyValue::fromValue(0));
}

TEST_F(Engraving_TextBaseTests, undoChangeFontStyleProperty)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    StaffText* staffText = addStaffText(score);
    staffText->setXmlText(u"normal <b>bold</b> <u>underline</u> <i>italic</i>");
    score->renderer()->layoutItem(staffText);
    score->startCmd(TranslatableString::untranslatable("Engraving text base tests"));
    staffText->undoChangeProperty(Pid::FONT_STYLE, PropertyValue::fromValue(0), PropertyFlags::UNSTYLED);
    score->endCmd();
    EXPECT_EQ(staffText->xmlText(), u"normal <b>bold</b> <u>underline</u> <i>italic</i>");
    score->startCmd(TranslatableString::untranslatable("Engraving text base tests"));
    staffText->undoChangeProperty(Pid::FONT_STYLE, PropertyValue::fromValue(static_cast<int>(FontStyle::Bold)),
                                  PropertyFlags::UNSTYLED);
    score->endCmd();
    EXPECT_EQ(staffText->xmlText(), u"<b>normal bold <u>underline</u> <i>italic</i></b>");
    EditData ed;
    score->undoStack()->undo(&ed);
    EXPECT_EQ(staffText->xmlText(), u"normal <b>bold</b> <u>underline</u> <i>italic</i>");
    score->undoStack()->redo();
    EXPECT_EQ(staffText->xmlText(), u"<b>normal bold <u>underline</u> <i>italic</i></b>");
    score->startCmd(TranslatableString::untranslatable("Engraving text base tests"));
    staffText->undoChangeProperty(Pid::FONT_STYLE, PropertyValue::fromValue(
                                      static_cast<int>(FontStyle::Italic + FontStyle::Bold)), PropertyFlags::UNSTYLED);
    score->endCmd();
    EXPECT_EQ(staffText->xmlText(), u"<b><i>normal bold <u>underline</u> italic</i></b>");
    score->startCmd(TranslatableString::untranslatable("Engraving text base tests"));
    staffText->undoChangeProperty(Pid::FONT_STYLE,
                                  PropertyValue::fromValue(
                                      static_cast<int>(FontStyle::Italic + FontStyle::Bold + FontStyle::Underline)),
                                  PropertyFlags::UNSTYLED);
    score->endCmd();
    EXPECT_EQ(staffText->xmlText(), u"<b><i><u>normal bold underline italic</u></i></b>");
    score->startCmd(TranslatableString::untranslatable("Engraving text base tests"));
    staffText->undoChangeProperty(Pid::FONT_STYLE, PropertyValue::fromValue(0), PropertyFlags::UNSTYLED);
    score->endCmd();
    EXPECT_EQ(staffText->xmlText(), u"normal bold underline italic");
}

TEST_F(Engraving_TextBaseTests, undoChangeFontSizeEmptyLines)   // Testcase for Issue #19571
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    StaffText* staffText = addStaffText(score);

    String originalText = u"<font size=\"25\"/>Line 1\nLine 2\n\n\nLine 5"; // Two lines of text, two empty lines, one line of text.
    String expectedText = u"<font size=\"30\"/>Line 1\nLine 2\n\n\nLine 5"; // The font size should change for all lines, including the empty ones.

    staffText->setXmlText(originalText);
    LOGD("Text is initially: %s", muPrintable(staffText->xmlText().replace(u"\n", u"\\n")));
    score->renderer()->layoutItem(staffText);

    score->startCmd(TranslatableString::untranslatable("Engraving text base tests"));
    staffText->undoChangeProperty(Pid::FONT_SIZE, PropertyValue::fromValue(30.0), PropertyFlags::UNSTYLED); // Change font size from 25 to 30
    score->endCmd();

    LOGD(" 1.: Text is now : %s", muPrintable(staffText->xmlText().replace(u"\n", u"\\n")));
    EXPECT_EQ(staffText->xmlText(), expectedText); // The font size should change for all lines, including the empty ones.

    EditData ed;
    score->undoStack()->undo(&ed);
    LOGD(" 2.: Text is now : %s", muPrintable(staffText->xmlText().replace(u"\n", u"\\n")));
    EXPECT_EQ(staffText->xmlText(), originalText);

    score->undoStack()->redo();
    LOGD(" 3.: Text is now : %s", muPrintable(staffText->xmlText().replace(u"\n", u"\\n")));
    EXPECT_EQ(staffText->xmlText(), expectedText);
}

TEST_F(Engraving_TextBaseTests, musicalSymbolsNotBold)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    StaffText* staffText = addStaffText(score);
    staffText->setXmlText(u"<b>Allegro <sym>metNoteQuarterUp</sym> = 120</b>");
    score->renderer()->layoutItem(staffText);
    auto fragmentList = staffText->fragmentList();
    EXPECT_TRUE(fragmentList.front().font(staffText).bold());
    EXPECT_TRUE(!std::next(fragmentList.begin())->font(staffText).bold());
}

TEST_F(Engraving_TextBaseTests, musicalSymbolsNotItalic)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    Dynamic* dynamic = addDynamic(score);
    dynamic->setXmlText(u"molto <sym>dynamicForte</sym>");
    score->renderer()->layoutItem(dynamic);
    auto fragmentList = dynamic->fragmentList();
    EXPECT_TRUE(fragmentList.front().font(dynamic).italic());
    EXPECT_TRUE(!std::next(fragmentList.begin())->font(dynamic).italic());
}

TEST_F(Engraving_TextBaseTests, lineBreakTest)
{
    static const String TEXT = u"<b><i><s><font size=\"17\"/>aaa\n\nbbb</s></i></b>";

    // Write
    {
        MasterScore* score = ScoreRW::readScore(TEXTBASE_DATA_DIR + "lineBreak.mscx");
        StaffText* staffText = addStaffText(score);
        // Set xmltext with \n between <tags>
        staffText->setXmlText(TEXT);
        score->renderer()->layoutItem(staffText);
        staffText->genText();
        // Save to file
        // \n should be converted to <br/>
        EXPECT_TRUE(ScoreComp::saveCompareScore(score, "lineBreak.mscx", TEXTBASE_DATA_DIR + "lineBreak-ref.mscx"));
    }

    // Read
    {
        MasterScore* score = ScoreRW::readScore("lineBreak.mscx", true);
        ASSERT_TRUE(score);
        Segment* seg = score->firstSegment(SegmentType::ChordRest);
        ASSERT_TRUE(seg);

        StaffText* staffText = toStaffText(seg->findAnnotation(ElementType::STAFF_TEXT, 0, 0));
        ASSERT_TRUE(staffText);

        EXPECT_EQ(staffText->xmlText(), TEXT);
    }
}

TEST_F(Engraving_TextBaseTests, urlHtmlTextFollowsTextChanges)
{
    TextFragment fragment(u"no link here");
    EXPECT_FALSE(fragment.htmlText().has_value());

    fragment.setText(u"a < b & https://example.com/?x=1&y=2");
    ASSERT_TRUE(fragment.htmlText().has_value());
    EXPECT_TRUE(fragment.htmlText()->contains(u"a &lt; b &amp; <a href=\"https://example.com/?x=1&amp;y=2\""));
    EXPECT_TRUE(fragment.htmlText()->contains(u">https://example.com/?x=1&amp;y=2</a>"));

    fragment.setText(u"plain again");
    EXPECT_FALSE(fragment.htmlText().has_value());

    fragment.appendText(u" http://example.org");
    ASSERT_TRUE(fragment.htmlText().has_value());
    EXPECT_TRUE(fragment.htmlText()->contains(u"href=\"http://example.org\""));
}

TEST_F(Engraving_TextBaseTests, urlHtmlTextFollowsBlockEdits)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    StaffText* staffText = addStaffText(score);
    TextCursor* cursor = staffText->cursor();

    TextBlock block;
    TextFragment fragment(u"https://example.com/ab");
    fragment.format = *cursor->format();
    block.fragments().push_back(fragment);

    // insert at the start of the fragment
    block.insert(cursor, u"see ");
    ASSERT_TRUE(block.fragments().front().htmlText().has_value());
    EXPECT_TRUE(block.fragments().front().htmlText()->contains(u">see <a href=\"https://example.com/ab\""));

    // remove the last character of the URL
    block.remove(static_cast<int>(block.columns()) - 1, 1, cursor);
    ASSERT_TRUE(block.fragments().front().htmlText().has_value());
    EXPECT_TRUE(block.fragments().front().htmlText()->contains(u"href=\"https://example.com/a\""));

    // split right after "see ", the link moves to the second block
    TextBlock tail = block.split(4, cursor);
    EXPECT_FALSE(block.fragments().front().htmlText().has_value());
    ASSERT_TRUE(tail.fragments().front().htmlText().has_value());
    EXPECT_TRUE(tail.fragments().front().htmlText()->contains(u"><a href=\"https://example.com/a\""));

    delete score;
}

TEST_F(Engraving_TextBaseTests, justifiedTextKeepsUrlHtmlText)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    StaffText* staffText = addStaffText(score);
    staffText->setXmlText(u"see https://example.com/a now\na considerably longer second line of this text block\nend");
    staffText->setAlign({ AlignH::JUSTIFY, AlignV::TOP });
    score->renderer()->layoutItem(staffText);

    ASSERT_EQ(staffText->ldata()->blocks.size(), 3u);
    const std::list<TextFragment>& fragments = staffText->ldata()->blocks.front().fragments();
    ASSERT_GT(fragments.size(), 1u) << "the first line was not justified";

    auto link = std::find_if(fragments.begin(), fragments.end(), [](const TextFragment& f) {
        return f.text.contains(u"https://");
    });
    ASSERT_NE(link, fragments.end());
    ASSERT_TRUE(link->htmlText().has_value());
    EXPECT_TRUE(link->htmlText()->contains(u"href=\"https://example.com/a\""));

    delete score;
}

TEST_F(Engraving_TextBaseTests, footerMacroUrlGetsHtmlText)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    score->setMetaTag(u"copyright", u"https://example.com/license");
    score->style().set(Sid::showFooter, true);
    score->style().set(Sid::footerFirstPage, true);
    score->style().set(Sid::oddFooterC, String(u"$C"));
    score->setLayoutAll();
    score->doLayout();

    ASSERT_FALSE(score->pages().empty());
    const Text* footer = score->pages().front()->footerText(1);
    ASSERT_TRUE(footer);

    const std::list<TextFragment> fragments = footer->fragmentList();
    auto link = std::find_if(fragments.begin(), fragments.end(), [](const TextFragment& f) {
        return f.htmlText().has_value();
    });
    ASSERT_NE(link, fragments.end());
    EXPECT_TRUE(link->htmlText()->contains(u"href=\"https://example.com/license\""));

    delete score;
}

TEST_F(Engraving_TextBaseTests, urlHrefCoversWholeUrl)
{
    const std::vector<std::pair<String, String> > urls {
        { u"https://x.org/a%20b.pdf", u"https://x.org/a%20b.pdf" },
        { u"http://localhost:8080/x", u"http://localhost:8080/x" },
        { u"https://x.org?q=1&r=2", u"https://x.org?q=1&amp;r=2" },
        { u"https://x.org#s", u"https://x.org#s" },
        { u"https://ru.wikipedia.org/wiki/Бах", u"https://ru.wikipedia.org/wiki/Бах" },
        { u"https://ноты.рф/бах", u"https://ноты.рф/бах" },
    };

    for (const auto& [url, href] : urls) {
        for (const String& suffix : { String(u""), String(u" next"), String(u"\u00A0next"), String(u"<next>") }) {
            const TextFragment fragment(u"see " + url + suffix);
            ASSERT_TRUE(fragment.htmlText().has_value()) << fragment.text.toStdString();
            EXPECT_TRUE(fragment.htmlText()->contains(u"<a href=\"" + href + u"\""))
                << fragment.htmlText()->toStdString();
            EXPECT_TRUE(fragment.htmlText()->contains(href + u"</a>")) << fragment.htmlText()->toStdString();
        }
    }
}

TEST_F(Engraving_TextBaseTests, urlLinkExcludesTrailingPunctuation)
{
    const std::vector<std::pair<String, String> > texts {
        { u"(see https://x.org/page).", u"https://x.org/page" },
        { u"https://x.org.", u"https://x.org" },
        { u"https://x.org/a, b", u"https://x.org/a" },
        { u"'https://x.org/a'!?", u"https://x.org/a" },
        { u"«https://x.org/a»…", u"https://x.org/a" },
        { u"[https://x.org/a]:", u"https://x.org/a" },
        { u"https://x.org/Foo_(bar)", u"https://x.org/Foo_(bar)" },
        { u"(https://x.org/Foo_(bar)).", u"https://x.org/Foo_(bar)" },
    };

    for (const auto& [text, url] : texts) {
        const TextFragment fragment(text);
        ASSERT_TRUE(fragment.htmlText().has_value()) << text.toStdString();
        EXPECT_TRUE(fragment.htmlText()->contains(u"href=\"" + url + u"\"")) << fragment.htmlText()->toStdString();
        EXPECT_TRUE(fragment.htmlText()->contains(url + u"</a>")) << fragment.htmlText()->toStdString();
    }

    EXPECT_FALSE(TextFragment(u"https://.").htmlText().has_value());
}

TEST_F(Engraving_TextBaseTests, urlHtmlTextKeepsSpaces)
{
    for (const String& text : { String(u"  Visit   https://x.org "), String(u" https://x.org"), String(u"https://x.org  a  ") }) {
        const TextFragment fragment(text);
        ASSERT_TRUE(fragment.htmlText().has_value());

        QTextDocument doc;
        doc.setHtml(fragment.htmlText()->toQString());
        EXPECT_EQ(String::fromQString(doc.toPlainText()), text);
    }
}

TEST_F(Engraving_TextBaseTests, urlEndingInSlashesIsLinked)
{
    for (const String& url : { String(u"https://x.org/dir//"), String(u"https://x.org/?next=http://") }) {
        const TextFragment fragment(u"see " + url);
        ASSERT_TRUE(fragment.htmlText().has_value()) << url.toStdString();
        EXPECT_TRUE(fragment.htmlText()->contains(u"href=\"" + url + u"\"")) << fragment.htmlText()->toStdString();
    }

    EXPECT_FALSE(TextFragment(u"https://").htmlText().has_value());
    EXPECT_FALSE(TextFragment(u"(see http://).").htmlText().has_value());
}

TEST_F(Engraving_TextBaseTests, urlEndsBeforeCjkAndFullWidthText)
{
    const std::vector<std::pair<String, String> > texts {
        { u"https://x.org/a\uFF01", u"https://x.org/a" },
        { u"https://x.org/a\uFF1F", u"https://x.org/a" },
        { u"\uFF08https://x.org/a\uFF09", u"https://x.org/a" },
        { u"\u300Chttps://x.org/a\u300D", u"https://x.org/a" },
        { u"\u3010https://x.org/a\u3011", u"https://x.org/a" },
        { u"https://x.org/a\uFF1A\uFF1B", u"https://x.org/a" },
        { u"https://x.org/\u3092\u3054\u89A7", u"https://x.org/" },
        { u"https://x.org/a\u8A73\u7D30", u"https://x.org/a" },
        { u"https://x.org/a\uC774\uB2E4", u"https://x.org/a" },
        { u"https://x.org/a\u3002", u"https://x.org/a" },
        { u"https://x.org/a\uFF0C\u3001", u"https://x.org/a" },
        { u"https://x.org/a\U00020000", u"https://x.org/a" }, // outside the BMP
        { u"https://x.org/a\uE520", u"https://x.org/a" }, // a musical symbol
    };

    for (const auto& [text, url] : texts) {
        const TextFragment fragment(text);
        ASSERT_TRUE(fragment.htmlText().has_value()) << text.toStdString();
        EXPECT_TRUE(fragment.htmlText()->contains(u"href=\"" + url + u"\"")) << fragment.htmlText()->toStdString();
    }
}

TEST_F(Engraving_TextBaseTests, footerMultiLineUrlIsSplitIntoLines)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    score->setMetaTag(u"copyright", u"Me\nhttps://example.com/license");
    score->style().set(Sid::showFooter, true);
    score->style().set(Sid::footerFirstPage, true);
    score->style().set(Sid::oddFooterC, String(u"$C"));
    score->setLayoutAll();
    score->doLayout();

    ASSERT_FALSE(score->pages().empty());
    const Text* footer = score->pages().front()->footerText(1);
    ASSERT_TRUE(footer);

    //! NOTE Each drawn fragment is a single line: the HTML keeps white space, so a newline would move the link down
    const std::vector<TextBlock>& blocks = footer->ldata()->blocks;
    ASSERT_EQ(blocks.size(), 2u);
    for (const TextBlock& block : blocks) {
        for (const TextFragment& f : block.fragments()) {
            EXPECT_FALSE(f.text.contains(u"\n")) << f.text.toStdString();
        }
    }
    EXPECT_FALSE(blocks.at(0).fragments().front().htmlText().has_value());
    ASSERT_TRUE(blocks.at(1).fragments().front().htmlText().has_value());
    EXPECT_TRUE(blocks.at(1).fragments().front().htmlText()->contains(u"><a href=\"https://example.com/license\""));

    delete score;
}

TEST_F(Engraving_TextBaseTests, urlLinkExcludesLongRunOfClosingBrackets)
{
    //! GIVEN Many closing brackets after a URL, which quadratic trimming would take minutes over
    //! NOTE Not built with String +=, which is itself quadratic in debug builds
    std::u16string text = u"https://x.org/Foo_(bar)";
    for (int i = 0; i < 200000; ++i) {
        text += u")]";
    }

    //! DO
    const TextFragment fragment(String(reinterpret_cast<const Char*>(text.data()), text.size()));

    //! CHECK Only the balanced bracket belongs to the URL
    ASSERT_TRUE(fragment.htmlText().has_value());
    EXPECT_TRUE(fragment.htmlText()->contains(u"<a href=\"https://x.org/Foo_(bar)\">https://x.org/Foo_(bar)</a>)]"));
}

//! The HTML of each fragment of the first block; empty for a fragment without a link
static std::vector<std::string> linkHtmlOfFragments(const TextBase* text)
{
    std::vector<std::string> result;
    for (const TextFragment& f : text->ldata()->blocks.front().fragments()) {
        result.push_back(f.htmlText().value_or(String()).toStdString());
    }
    return result;
}

static std::string linkHtml(const std::string& content)
{
    return "<span style=\"white-space: pre;\">" + content + "</span>";
}

TEST_F(Engraving_TextBaseTests, urlSplitByFormattingLinksWholeUrlOnEveryPart)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    StaffText* staffText = addStaffText(score);

    const std::string link = "<a href=\"https://example.com/path\">";

    //! DO Make "path" bold
    staffText->setXmlText(u"see https://example.com/<b>path</b> now");
    score->renderer()->layoutItem(staffText);

    //! CHECK Both parts of the URL target all of it, the text after it is not linked
    EXPECT_EQ(linkHtmlOfFragments(staffText), std::vector<std::string>({
        linkHtml("see " + link + "https://example.com/</a>"),
        linkHtml(link + "path</a>"),
        "",
    }));

    //! DO Lay out again without recreating the blocks
    score->renderer()->layoutItem(staffText);

    //! CHECK
    ASSERT_EQ(linkHtmlOfFragments(staffText).size(), 3u);
    EXPECT_EQ(linkHtmlOfFragments(staffText).at(1), linkHtml(link + "path</a>"));

    //! DO Split inside the scheme, so no part is a URL on its own
    staffText->setXmlText(u"htt<i>ps://example.com/path</i>");
    score->renderer()->layoutItem(staffText);

    //! CHECK
    EXPECT_EQ(linkHtmlOfFragments(staffText), std::vector<std::string>({
        linkHtml(link + "htt</a>"),
        linkHtml(link + "ps://example.com/path</a>"),
    }));

    delete score;
}

TEST_F(Engraving_TextBaseTests, justifiedTextKeepsLinkOfSplitUrl)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    StaffText* staffText = addStaffText(score);
    staffText->setXmlText(u"see https://example.com/<b>path</b> now\na considerably longer second line of this text block\nend");
    staffText->setAlign({ AlignH::JUSTIFY, AlignV::TOP });
    score->renderer()->layoutItem(staffText);

    ASSERT_EQ(staffText->ldata()->blocks.size(), 3u);
    const std::list<TextFragment>& fragments = staffText->ldata()->blocks.front().fragments();
    ASSERT_GT(fragments.size(), 3u) << "the first line was not justified";

    int links = 0;
    for (const TextFragment& f : fragments) {
        if (f.htmlText()) {
            ++links;
            EXPECT_TRUE(f.htmlText()->contains(u"<a href=\"https://example.com/path\">")) << f.htmlText()->toStdString();
        }
    }
    EXPECT_EQ(links, 2);

    delete score;
}

TEST_F(Engraving_TextBaseTests, urlEndsWhereFontOrVerticalAlignmentChanges)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    StaffText* staffText = addStaffText(score);

    const std::string link = "<a href=\"https://example.com/page\">";
    const std::vector<std::pair<const char*, String> > suffixes {
        { "superscript", u"<sup>1</sup>" },
        { "subscript", u"<sub>1</sub>" },
        { "font size", u"<font size=\"20\"/>1" },
        { "font family", u"<font face=\"Leland Text\"/>1" },
    };

    for (const auto& [name, suffix] : suffixes) {
        SCOPED_TRACE(name);

        //! DO Type something in another format right after a URL
        staffText->setXmlText(u"https://example.com/page" + suffix);
        score->renderer()->layoutItem(staffText);

        //! CHECK It is not a part of the URL
        EXPECT_EQ(linkHtmlOfFragments(staffText), std::vector<std::string>({
            linkHtml(link + "https://example.com/page</a>"),
            "",
        }));
    }

    delete score;
}

TEST_F(Engraving_TextBaseTests, footerMacroExpansionEndsUrl)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    score->setMetaTag(u"copyright", u"https://example.com/license");
    score->setMetaTag(u"source", u"https://example.com/source");
    score->style().set(Sid::showFooter, true);
    score->style().set(Sid::footerFirstPage, true);

    struct Case {
        const char* footer;
        std::string text;
        std::string url;
    };

    const std::string license = "https://example.com/license";
    const std::vector<Case> cases {
        { "$:copyright:draft", license + "draft", license },
        { "$:copyright:$P", license + "1", license },
        { "$:source:draft", "https://example.com/sourcedraft", "https://example.com/source" },
        { "https://example.com/$P", "https://example.com/1", "https://example.com/" },
    };

    //! NOTE By default the copyright text is formatted as the rest of the footer, with a bold one only the style differs
    for (FontStyle copyrightStyle : { FontStyle::Normal, FontStyle::Bold }) {
        score->style().set(Sid::copyrightFontStyle, int(copyrightStyle));

        for (const Case& c : cases) {
            SCOPED_TRACE(std::string(c.footer) + (copyrightStyle == FontStyle::Bold ? ", bold copyright" : ", default styles"));

            //! DO Put text right after or before a macro in the footer
            score->style().set(Sid::oddFooterC, String::fromUtf8(c.footer));
            score->setLayoutAll();
            score->doLayout();

            ASSERT_FALSE(score->pages().empty());
            const Text* footer = score->pages().front()->footerText(1);
            ASSERT_TRUE(footer);

            std::string text;
            std::vector<std::string> links;
            for (const TextFragment& f : footer->fragmentList()) {
                text += f.text.toStdString();
                if (f.htmlText()) {
                    links.push_back(f.htmlText()->toStdString());
                }
            }

            //! CHECK The URL ends where the expansion of the macro begins or ends
            ASSERT_EQ(text, c.text);
            EXPECT_EQ(links, std::vector<std::string>({ linkHtml("<a href=\"" + c.url + "\">" + c.url + "</a>") }));
        }
    }

    delete score;
}

TEST_F(Engraving_TextBaseTests, urlHtmlTextKeepsTextAfterNullCharacter)
{
    using namespace std::string_literals;

    //! GIVEN A text with U+0000 in it
    const std::u16string text = u"https://x.org a\0b"s;
    const TextFragment fragment(String(reinterpret_cast<const Char*>(text.data()), text.size()));

    //! CHECK The HTML is not cut off there
    ASSERT_TRUE(fragment.htmlText().has_value());
    const std::u16string expected = u"<span style=\"white-space: pre;\"><a href=\"https://x.org\">https://x.org</a> a\0b</span>"s;
    EXPECT_EQ(fragment.htmlText()->toStdU16String(), expected);
}

//! Draws the item on white, one pixel per score unit
static QImage renderItem(const EngravingItem* item)
{
    const muse::RectF bbox = item->ldata()->bbox();
    static constexpr int MARGIN = 50;

    QImage image(qCeil(bbox.width()) + 2 * MARGIN, qCeil(bbox.height()) + 2 * MARGIN, QImage::Format_ARGB32_Premultiplied);
    image.setDotsPerMeterX(qRound(DPI / 0.0254));
    image.setDotsPerMeterY(qRound(DPI / 0.0254));
    image.fill(Qt::white);

    QPainter qp(&image);
    muse::draw::Painter painter(&qp, "test");
    painter.translate(MARGIN - bbox.x(), MARGIN - bbox.y());
    item->score()->renderer()->drawItem(item, &painter, rendering::PaintOptions());

    return image;
}

TEST_F(Engraving_TextBaseTests, urlLinkColorFollowsElementColor)
{
    MasterScore* score = ScoreRW::readScore("test.mscx");
    StaffText* staffText = addStaffText(score);
    staffText->setXmlText(u"https://example.com");
    score->renderer()->layoutItem(staffText);

    //! CHECK The link is drawn in the expected colour and underlined
    auto checkLink = [staffText](const QColor& expected, const char* state) {
        SCOPED_TRACE(state);
        const QImage image = renderItem(staffText);

        int left = image.width();
        int right = -1;
        int longestRun = 0;
        int bluePixels = 0;
        for (int y = 0; y < image.height(); ++y) {
            int run = 0;
            for (int x = 0; x < image.width(); ++x) {
                const QColor c = image.pixelColor(x, y);
                if (c != Qt::white) {
                    left = std::min(left, x);
                    right = std::max(right, x);
                }
                run = c == expected ? run + 1 : 0;
                longestRun = std::max(longestRun, run);
                bluePixels += c == QColor(Qt::blue);
            }
        }

        ASSERT_GE(right, left) << "nothing was drawn";
        EXPECT_GT(longestRun, (right - left) * 0.8) << "no underline in the expected colour";
        if (expected != QColor(Qt::blue)) {
            EXPECT_EQ(bluePixels, 0);
        }
    };

    checkLink(Qt::blue, "default black");

    staffText->setSelected(true);
    checkLink(QColor(0, 128, 0), "selected");
    staffText->setSelected(false);

    staffText->setVisible(false);
    checkLink(QColor(128, 128, 128), "invisible");
    staffText->setVisible(true);

    staffText->setColor(muse::draw::Color(255, 0, 0));
    checkLink(QColor(255, 0, 0), "recoloured");

    delete score;
}
