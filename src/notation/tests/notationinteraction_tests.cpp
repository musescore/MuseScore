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
#include <gmock/gmock.h>

#include "async/processevents.h"
#include "modularity/ioc.h"

#include "notation/tests/mocks/clipboardmock.h"

#include "engraving/tests/utils/scorerw.h"

#include "engraving/dom/dummyparent.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/lyrics.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/segment.h"

#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"
#include "notation/inotationundostack.h"
#include "notation/internal/notation.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/tests/mocks/selectinstrumentsscenariomock.h"

using namespace ::testing;
using namespace muse;
using namespace mu::engraving;
using namespace mu::notation;

namespace {
const muse::io::path_t TEST_SCORE_PATH("data/test.mscx");
const std::string TEST_MODULE("notation_utests");
const modularity::IoCID TEST_CONTEXT_ID = 1;
}

class Notation_NotationInteractionTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        m_selectInstrumentScenario = std::make_shared<NiceMock<SelectInstrumentsScenarioMock> >();
        modularity::ioc(m_iocCtx)->registerExport<ISelectInstrumentsScenario>(TEST_MODULE, m_selectInstrumentScenario);

        m_configuration = std::make_shared<NiceMock<NotationConfigurationMock> >();
        modularity::globalIoc()->registerExport<INotationConfiguration>(TEST_MODULE, m_configuration);

        m_clipboard = std::make_shared<NiceMock<ClipboardMock> >();
        modularity::globalIoc()->registerExport<IClipboard>(TEST_MODULE, m_clipboard);

        m_score.reset(ScoreRW::readScore(TEST_SCORE_PATH));
        m_notation = std::make_shared<Notation>(nullptr, m_iocCtx, m_score.get());
    }

    void TearDown() override
    {
        //! NOTE The notation doesn't own the score
        m_notation.reset();
        m_score.reset();

        modularity::globalIoc()->unregister<INotationConfiguration>(TEST_MODULE);
        modularity::globalIoc()->unregister<IClipboard>(TEST_MODULE);
        modularity::removeIoC(m_iocCtx);
    }

    //! NOTE The answer is given later, as by the user
    async::Promise<InstrumentTemplate> pendingAnswer()
    {
        return async::make_promise<InstrumentTemplate>([this](auto resolve, auto reject) {
            m_resolve = resolve;
            m_reject = reject;
            return async::Promise<InstrumentTemplate>::dummy_result();
        }, async::PromiseType::AsyncByBody);
    }

    void selectFirstChordRest()
    {
        Segment* segment = score()->firstMeasure()->first(SegmentType::ChordRest);
        m_notation->interaction()->select({ segment->element(0) }, SelectType::SINGLE);
    }

    void selectFirstMeasure()
    {
        m_notation->interaction()->select({ score()->firstMeasure() }, SelectType::SINGLE);
    }

    InstrumentChange* findInstrumentChange() const
    {
        for (Segment* segment = score()->firstSegment(SegmentType::ChordRest); segment;
             segment = segment->next1(SegmentType::ChordRest)) {
            for (EngravingItem* annotation : segment->annotations()) {
                if (annotation->isInstrumentChange()) {
                    return toInstrumentChange(annotation);
                }
            }
        }

        return nullptr;
    }

    void repeatFirstMeasure()
    {
        score()->startCmd(TranslatableString::untranslatable("setup repeat"));
        score()->firstMeasure()->undoChangeProperty(Pid::REPEAT_END, true);
        score()->endCmd();
    }

    Lyrics* addLyrics(ChordRest* cr, const String& text = String())
    {
        score()->startCmd(TranslatableString::untranslatable("setup lyrics"));
        Lyrics* lyrics = Factory::createLyrics(cr);
        lyrics->setTrack(0);
        lyrics->setVerse(0);
        lyrics->setXmlText(text);
        score()->undoAddElement(lyrics);
        score()->endCmd();
        return lyrics;
    }

    size_t partialDashCount() const
    {
        const auto& spanners = score()->spannerMap().map();
        return std::count_if(spanners.cbegin(), spanners.cend(), [](const auto& pair) {
            return pair.second->isPartialLyricsLine();
        });
    }

    MasterScore* score() const
    {
        return m_score.get();
    }

    modularity::ContextPtr m_iocCtx;
    std::shared_ptr<SelectInstrumentsScenarioMock> m_selectInstrumentScenario;
    std::shared_ptr<NotationConfigurationMock> m_configuration;
    std::shared_ptr<ClipboardMock> m_clipboard;
    std::unique_ptr<MasterScore> m_score;
    std::shared_ptr<Notation> m_notation;
    async::Promise<InstrumentTemplate>::Resolve m_resolve;
    async::Promise<InstrumentTemplate>::Reject m_reject;
};

TEST_F(Notation_NotationInteractionTests, AddInstrumentChange_UserChoosesAnInstrument_AddsItInOneUndoStep)
{
    //! [GIVEN] A chord is selected, and the user is asked for the instrument
    selectFirstChordRest();
    EXPECT_CALL(*m_selectInstrumentScenario, selectInstrument(_)).WillOnce(Return(pendingAnswer()));

    //! [WHEN] Adding an instrument change
    m_notation->interaction()->addText(TextStyleType::INSTRUMENT_CHANGE);
    async::processMessages();

    //! [THEN] Nothing is changed until the user answers
    EXPECT_EQ(findInstrumentChange(), nullptr);
    EXPECT_FALSE(m_notation->undoStack()->canUndo());

    //! [WHEN] The user chooses an instrument
    const InstrumentTemplate* flute = searchTemplate(u"flute");
    ASSERT_TRUE(flute);
    (void)m_resolve(*flute);
    async::processMessages();

    //! [THEN] The instrument change to that instrument is added
    InstrumentChange* instrumentChange = findInstrumentChange();
    ASSERT_TRUE(instrumentChange);
    EXPECT_TRUE(instrumentChange->init());
    EXPECT_EQ(instrumentChange->instrument()->id(), flute->id);

    //! [THEN] It is undone in one step
    m_notation->undoStack()->undo(nullptr);
    EXPECT_EQ(findInstrumentChange(), nullptr);
    EXPECT_FALSE(m_notation->undoStack()->canUndo());
}

TEST_F(Notation_NotationInteractionTests, AddInstrumentChange_UserCancels_AddsNothing)
{
    //! [GIVEN] A chord is selected, and the user is asked for the instrument
    selectFirstChordRest();
    EXPECT_CALL(*m_selectInstrumentScenario, selectInstrument(_)).WillOnce(Return(pendingAnswer()));

    m_notation->interaction()->addText(TextStyleType::INSTRUMENT_CHANGE);
    async::processMessages();

    //! [WHEN] The user cancels
    (void)m_reject(int(Ret::Code::Cancel), "");
    async::processMessages();

    //! [THEN] Nothing is added, and there is nothing to undo
    EXPECT_EQ(findInstrumentChange(), nullptr);
    EXPECT_FALSE(m_notation->undoStack()->canUndo());
}

TEST_F(Notation_NotationInteractionTests, AddInstrumentChange_NotationClosedBeforeTheAnswer_DoesNotCrash)
{
    //! [GIVEN] The user is asked for the instrument
    selectFirstChordRest();
    EXPECT_CALL(*m_selectInstrumentScenario, selectInstrument(_)).WillOnce(Return(pendingAnswer()));

    m_notation->interaction()->addText(TextStyleType::INSTRUMENT_CHANGE);
    async::processMessages();

    //! [WHEN] The notation is closed, and then the user chooses an instrument
    m_notation.reset();

    const InstrumentTemplate* flute = searchTemplate(u"flute");
    ASSERT_TRUE(flute);
    (void)m_resolve(*flute);
    async::processMessages();

    //! [THEN] The answer is ignored (checked by ASan)
}

TEST_F(Notation_NotationInteractionTests, ApplyInstrumentChangeFromPalette_UserChoosesAnInstrument_AppliesItInOneUndoStep)
{
    //! [GIVEN] A chord is selected, and the user is asked for the instrument
    selectFirstChordRest();
    EXPECT_CALL(*m_selectInstrumentScenario, selectInstrument(_)).WillOnce(Return(pendingAnswer()));

    //! [WHEN] Applying an instrument change from the palette, which is gone before the answer
    {
        std::unique_ptr<InstrumentChange> paletteElement(Factory::createInstrumentChange(score()->dummy()));
        EXPECT_TRUE(m_notation->interaction()->applyPaletteElement(paletteElement.get()));
    }
    async::processMessages();

    //! [THEN] Nothing is changed until the user answers
    EXPECT_EQ(findInstrumentChange(), nullptr);
    EXPECT_FALSE(m_notation->undoStack()->canUndo());

    //! [WHEN] The user chooses an instrument
    const InstrumentTemplate* flute = searchTemplate(u"flute");
    ASSERT_TRUE(flute);
    (void)m_resolve(*flute);
    async::processMessages();

    //! [THEN] The instrument change to that instrument is added
    InstrumentChange* instrumentChange = findInstrumentChange();
    ASSERT_TRUE(instrumentChange);
    EXPECT_TRUE(instrumentChange->init());
    EXPECT_EQ(instrumentChange->instrument()->id(), flute->id);

    //! [THEN] It is undone in one step
    m_notation->undoStack()->undo(nullptr);
    EXPECT_EQ(findInstrumentChange(), nullptr);
    EXPECT_FALSE(m_notation->undoStack()->canUndo());
}

TEST_F(Notation_NotationInteractionTests, ApplyInstrumentChangeFromPalette_UserCancels_AppliesNothing)
{
    //! [GIVEN] A chord is selected, and the user is asked for the instrument
    selectFirstChordRest();
    EXPECT_CALL(*m_selectInstrumentScenario, selectInstrument(_)).WillOnce(Return(pendingAnswer()));

    std::unique_ptr<InstrumentChange> paletteElement(Factory::createInstrumentChange(score()->dummy()));
    m_notation->interaction()->applyPaletteElement(paletteElement.get());
    async::processMessages();

    //! [WHEN] The user cancels
    (void)m_reject(int(Ret::Code::Cancel), "");
    async::processMessages();

    //! [THEN] Nothing is applied, and there is nothing to undo
    EXPECT_EQ(findInstrumentChange(), nullptr);
    EXPECT_FALSE(m_notation->undoStack()->canUndo());
}

TEST_F(Notation_NotationInteractionTests, DropInstrumentChange_WithTheChosenInstrument_AddsItInOneUndoStep)
{
    //! [GIVEN] An instrument change is dragged onto the first chord
    std::unique_ptr<InstrumentChange> paletteElement(Factory::createInstrumentChange(score()->dummy()));
    ASSERT_TRUE(m_notation->interaction()->startDropSingle(paletteElement->mimeData()));
    EXPECT_TRUE(m_notation->interaction()->isDroppingInstrumentChange());

    Segment* segment = score()->firstMeasure()->first(SegmentType::ChordRest);
    m_notation->interaction()->setDropTarget(segment->element(0));

    //! [THEN] The instrument is not asked during the drop, it is chosen before
    EXPECT_CALL(*m_selectInstrumentScenario, selectInstrument(_)).Times(0);

    //! [WHEN] It is dropped with the chosen instrument
    const InstrumentTemplate* flute = searchTemplate(u"flute");
    ASSERT_TRUE(flute);
    EXPECT_TRUE(m_notation->interaction()->dropSingle(PointF(), mu::notation::NoModifier, *flute));
    m_notation->interaction()->endDrop();

    //! [THEN] The instrument change to that instrument is added
    InstrumentChange* instrumentChange = findInstrumentChange();
    ASSERT_TRUE(instrumentChange);
    EXPECT_TRUE(instrumentChange->init());
    EXPECT_EQ(instrumentChange->instrument()->id(), flute->id);

    //! [THEN] It is undone in one step
    m_notation->undoStack()->undo(nullptr);
    EXPECT_EQ(findInstrumentChange(), nullptr);
    EXPECT_FALSE(m_notation->undoStack()->canUndo());
}

TEST_F(Notation_NotationInteractionTests, OutgoingDragElement_ProvidesTheSymbolDataAndThePreview)
{
    //! [GIVEN] A chord is selected
    selectFirstChordRest();
    const EngravingItem* element = m_notation->interaction()->selection()->element();
    ASSERT_NE(element, nullptr);

    //! [WHEN] The element is dragged out of the score
    const std::optional<OutgoingDrag> drag = m_notation->interaction()->outgoingDragElement(element);

    //! [THEN] The data is the element in the symbol format, that can only be copied
    ASSERT_TRUE(drag.has_value());
    EXPECT_TRUE(drag->mimeData->hasFormat(mimeSymbolFormat));
    EXPECT_FALSE(drag->mimeData->data(mimeSymbolFormat).empty());
    EXPECT_FALSE(drag->isMoveAllowed);

    //! [THEN] There is a preview of the element
    EXPECT_TRUE(drag->previewRect.isValid());
    EXPECT_TRUE(drag->paintPreview);
}

TEST_F(Notation_NotationInteractionTests, OutgoingDragRange_NoRangeIsSelected_ProvidesNothing)
{
    //! [GIVEN] Only a chord is selected
    selectFirstChordRest();
    ASSERT_FALSE(m_notation->interaction()->selection()->isRange());

    //! [WHEN] Dragging the range out of the score
    const std::optional<OutgoingDrag> drag = m_notation->interaction()->outgoingDragRange();

    //! [THEN] There is nothing to drag
    EXPECT_FALSE(drag.has_value());
}

TEST_F(Notation_NotationInteractionTests, OutgoingDragRange_RangeIsSelected_ProvidesTheStaffListDataThatCanBeMoved)
{
    //! [GIVEN] A measure is selected, it is a range
    selectFirstMeasure();
    ASSERT_TRUE(m_notation->interaction()->selection()->isRange());

    //! [WHEN] Dragging the range out of the score
    const std::optional<OutgoingDrag> drag = m_notation->interaction()->outgoingDragRange();

    //! [THEN] The data is the range in the staff list format, that can be moved or copied
    ASSERT_TRUE(drag.has_value());
    EXPECT_TRUE(drag->mimeData->hasFormat(mimeStaffListFormat));
    EXPECT_FALSE(drag->mimeData->data(mimeStaffListFormat).empty());
    EXPECT_TRUE(drag->isMoveAllowed);

    //! [THEN] There is no preview
    EXPECT_FALSE(drag->previewRect.isValid());
    EXPECT_FALSE(drag->paintPreview);
}

TEST_F(Notation_NotationInteractionTests, SwapSelection_PasteChangesTheSelection_ClipboardGetsTheOriginalDataWithItsType)
{
    //! [GIVEN] The clipboard has a range
    selectFirstMeasure();
    ASSERT_TRUE(m_notation->interaction()->selection()->isRange());

    auto rangeData = std::make_shared<MimeData>();
    rangeData->setData(m_notation->interaction()->selection()->mimeType().toStdString(),
                       m_notation->interaction()->selection()->mimeData());
    ON_CALL(*m_clipboard, mimeData()).WillByDefault(Return(rangeData));

    //! [GIVEN] A chord is selected, its type of the data is not the type of a range
    selectFirstChordRest();
    const INotationSelectionPtr selection = m_notation->interaction()->selection();
    const std::string originalType = selection->mimeType().toStdString();
    const ByteArray originalData = selection->mimeData();
    ASSERT_NE(originalType, rangeData->formats().front());

    //! [THEN] The original data is put to the clipboard with the type, it was taken with, even if the pasted range is selected
    MimeData swapped;
    EXPECT_CALL(*m_clipboard, setMimeData(_)).WillOnce(Invoke([&swapped](const mu::engraving::IMimeData& data) {
        for (const std::string& format : data.formats()) {
            swapped.setData(format, data.data(format));
        }
    }));

    //! [WHEN] Swapping the selection with the clipboard
    m_notation->interaction()->swapSelection();

    ASSERT_TRUE(swapped.hasFormat(originalType));
    EXPECT_EQ(swapped.data(originalType), originalData);
    EXPECT_EQ(swapped.formats().size(), 1u);
}

TEST_F(Notation_NotationInteractionTests, NavigateToNextSyllable_DashTwiceFromMelisma_KeepsHyphen)
{
    //! [GIVEN] "me" with a melisma over the 2nd note, "o" on the 3rd note
    Segment* seg1 = score()->firstMeasure()->first(SegmentType::ChordRest);
    Segment* seg3 = seg1->next1(SegmentType::ChordRest)->next1(SegmentType::ChordRest);
    ChordRest* cr1 = toChordRest(seg1->element(0));
    ChordRest* cr2 = toChordRest(seg1->next1(SegmentType::ChordRest)->element(0));
    ChordRest* cr3 = toChordRest(seg3->element(0));

    score()->startCmd(TranslatableString::untranslatable("setup lyrics"));
    Lyrics* me = Factory::createLyrics(cr1);
    me->setTrack(0);
    me->setVerse(0);
    me->setXmlText(u"me");
    me->setSyllabic(LyricsSyllabic::SINGLE);
    me->setTicks(cr2->ticks());
    score()->undoAddElement(me);
    Lyrics* o = Factory::createLyrics(cr3);
    o->setTrack(0);
    o->setVerse(0);
    o->setXmlText(u"o");
    o->setSyllabic(LyricsSyllabic::SINGLE);
    score()->undoAddElement(o);
    score()->endCmd();
    ASSERT_EQ(me->ticks(), cr2->ticks());

    //! [WHEN] Editing "me" and pressing `-` twice (the 2nd time in the empty lyric created by the 1st)
    m_notation->interaction()->startEditText(me);
    m_notation->interaction()->navigateToNextSyllable();
    ASSERT_TRUE(cr2->lyrics(0, PlacementV::BELOW));
    m_notation->interaction()->navigateToNextSyllable();

    //! [THEN] "me" is the beginning of a hyphenated word, without melisma, "o" ends it
    Lyrics* meAfter = cr1->lyrics(0, PlacementV::BELOW);
    ASSERT_TRUE(meAfter);
    EXPECT_EQ(meAfter->xmlText(), u"me");
    EXPECT_EQ(meAfter->syllabic(), LyricsSyllabic::BEGIN);
    EXPECT_TRUE(meAfter->ticks().isZero());
    EXPECT_EQ(cr2->lyrics(0, PlacementV::BELOW), nullptr);
    Lyrics* oAfter = cr3->lyrics(0, PlacementV::BELOW);
    ASSERT_TRUE(oAfter);
    EXPECT_EQ(oAfter->syllabic(), LyricsSyllabic::END);
}

TEST_F(Notation_NotationInteractionTests, NavigateToNextSyllable_DashTwiceAfterRepeat_RegistersPartialDashOnce)
{
    //! [GIVEN] A repeated measure with an empty lyric on its 1st note
    ChordRest* cr1 = toChordRest(score()->firstMeasure()->first(SegmentType::ChordRest)->element(0));
    repeatFirstMeasure();
    Lyrics* lyrics = addLyrics(cr1);

    //! [WHEN] Pressing `-` twice (both times in an empty lyric)
    m_notation->interaction()->startEditText(lyrics);
    m_notation->interaction()->navigateToNextSyllable();
    ASSERT_EQ(partialDashCount(), 1u);
    m_notation->interaction()->navigateToNextSyllable();

    //! [THEN] The incoming partial dash is registered once
    EXPECT_EQ(partialDashCount(), 1u);

    //! [THEN] Leaving the empty lyric leaves no dash and no lyric behind
    m_notation->interaction()->endEditText();
    EXPECT_EQ(partialDashCount(), 0u);
    EXPECT_TRUE(cr1->lyrics().empty());
}

TEST_F(Notation_NotationInteractionTests, NavigateToNextSyllable_DashAfterRepeatAndExit_LeavesNoPartialDash)
{
    //! [GIVEN] A repeated measure with an empty lyric on its 1st note, followed by more notes
    ChordRest* cr1 = toChordRest(score()->firstMeasure()->first(SegmentType::ChordRest)->element(0));
    repeatFirstMeasure();
    Lyrics* lyrics = addLyrics(cr1);

    //! [WHEN] Pressing `-` and leaving the new lyric empty
    m_notation->interaction()->startEditText(lyrics);
    m_notation->interaction()->navigateToNextSyllable();
    ASSERT_EQ(partialDashCount(), 1u);
    m_notation->interaction()->endEditText();

    //! [THEN] No dash is left without its ending syllable
    EXPECT_EQ(partialDashCount(), 0u);
    EXPECT_TRUE(cr1->lyrics().empty());
}

TEST_F(Notation_NotationInteractionTests, NavigateToNextSyllable_DashAfterRepeatWithoutNextNote_AddsLyricOnce)
{
    //! [GIVEN] A repeated measure with a single note, that has the syllable "la"
    Segment* seg1 = score()->firstMeasure()->first(SegmentType::ChordRest);
    ChordRest* cr1 = toChordRest(seg1->element(0));

    score()->startCmd(TranslatableString::untranslatable("setup rests"));
    for (Segment* seg = seg1->next1(SegmentType::ChordRest); seg && seg->measure() == seg1->measure();
         seg = seg->next1(SegmentType::ChordRest)) {
        score()->deleteItem(seg->element(0));
    }
    score()->endCmd();

    repeatFirstMeasure();
    Lyrics* la = addLyrics(cr1, u"la");

    //! [WHEN] Pressing `-` on "la"
    m_notation->interaction()->startEditText(la);
    m_notation->interaction()->navigateToNextSyllable();
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    //! [THEN] The new lyric is added to the same note once
    ASSERT_EQ(cr1->lyrics().size(), 2u);
    EXPECT_NE(cr1->lyrics().front(), cr1->lyrics().back());

    //! [THEN] Leaving the empty lyric keeps only "la"
    m_notation->interaction()->endEditText();
    ASSERT_EQ(cr1->lyrics().size(), 1u);
    EXPECT_EQ(cr1->lyrics().front()->xmlText(), u"la");
    EXPECT_EQ(partialDashCount(), 0u);
}

TEST_F(Notation_NotationInteractionTests, NavigateToNextSyllable_DashBeforeExistingPartialDash_KeepsSingleDash)
{
    //! [GIVEN] A repeated measure with an incoming partial dash and an empty lyric on its 1st note
    ChordRest* cr1 = toChordRest(score()->firstMeasure()->first(SegmentType::ChordRest)->element(0));
    repeatFirstMeasure();

    score()->startCmd(TranslatableString::untranslatable("setup partial dash"));
    PartialLyricsLine* dash = Factory::createPartialLyricsLine(score()->dummy());
    dash->setVerse(0);
    dash->setTick(cr1->tick());
    dash->setTicks(Fraction(0, 1));
    dash->setTrack(0);
    dash->setTrack2(0);
    score()->undoAddElement(dash);
    score()->endCmd();

    Lyrics* lyrics = addLyrics(cr1);

    //! [WHEN] Pressing `-`
    m_notation->interaction()->startEditText(lyrics);
    m_notation->interaction()->navigateToNextSyllable();

    //! [THEN] The existing dash is reused, not registered again
    EXPECT_EQ(partialDashCount(), 1u);
}

TEST_F(Notation_NotationInteractionTests, NavigateToLyrics_SpaceIntoNewLyricAndExit_KeepsPreviousLyricChange)
{
    //! [GIVEN] "me" on the 1st note, nothing on the 2nd
    Segment* seg1 = score()->firstMeasure()->first(SegmentType::ChordRest);
    ChordRest* cr1 = toChordRest(seg1->element(0));
    ChordRest* cr2 = toChordRest(seg1->next1(SegmentType::ChordRest)->element(0));

    score()->startCmd(TranslatableString::untranslatable("setup lyrics"));
    Lyrics* me = Factory::createLyrics(cr1);
    me->setTrack(0);
    me->setVerse(0);
    me->setXmlText(u"me");
    me->setSyllabic(LyricsSyllabic::BEGIN);
    score()->undoAddElement(me);
    score()->endCmd();

    //! [WHEN] Pressing Space on "me" (creates an empty lyric on the 2nd note) and leaving that empty lyric
    m_notation->interaction()->startEditText(me);
    m_notation->interaction()->navigateToLyrics(MoveDirection::Right);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());
    m_notation->interaction()->endEditText();

    //! [THEN] The empty lyric is gone, "me" is a single-syllable word
    EXPECT_EQ(cr2->lyrics(0, PlacementV::BELOW), nullptr);
    Lyrics* meAfter = cr1->lyrics(0, PlacementV::BELOW);
    ASSERT_TRUE(meAfter);
    EXPECT_EQ(meAfter->xmlText(), u"me");
    EXPECT_EQ(meAfter->syllabic(), LyricsSyllabic::SINGLE);

    //! [THEN] Undoing the navigation restores the beginning of the word
    m_notation->undoStack()->undo(nullptr);
    Lyrics* meUndone = cr1->lyrics(0, PlacementV::BELOW);
    ASSERT_TRUE(meUndone);
    EXPECT_EQ(meUndone->syllabic(), LyricsSyllabic::BEGIN);
}
