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

#include "async/asyncable.h"

#include "engraving/dom/box.h"
#include "engraving/dom/bracket.h"
#include "engraving/dom/bracketitem.h"
#include "engraving/dom/dummyparent.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/measurenumber.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/stem.h"
#include "engraving/dom/system.h"
#include "engraving/editing/transaction/undostack.h"

#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"
#include "notation/inotationundostack.h"
#include "notation/internal/notation.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/tests/mocks/selectinstrumentsscenariomock.h"
#include "notation/types/editinputtypes.h"

using namespace ::testing;
using namespace muse;
using namespace mu::engraving;
using namespace mu::notation;

namespace {
const muse::io::path_t TEST_SCORE_PATH("data/test.mscx");
const std::string TEST_MODULE("notation_utests");
const modularity::IoCID TEST_CONTEXT_ID = 1;

int signOf(double value)
{
    return (value > 0.0 ? 1 : 0) - (value < 0.0 ? 1 : 0);
}

struct ArrowMoveParam {
    KeyboardKey key;
    int xSign;
    int ySign;
};

struct QuoteParam {
    String text;
    int key;
    String expected;
};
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

    StaffText* makeStaffText()
    {
        Segment* segment = score()->firstMeasure()->first(SegmentType::ChordRest);
        if (!segment) {
            return nullptr;
        }
        StaffText* text = Factory::createStaffText(segment);
        text->setTrack(0);
        text->setXmlText(u"Hello");
        score()->startCmd(TranslatableString::untranslatable("NotationInteraction tests"));
        score()->undoAddElement(text);
        score()->endCmd();
        score()->doLayout();
        return text;
    }

    Harmony* makeHarmony()
    {
        Segment* segment = score()->firstMeasure()->first(SegmentType::ChordRest);
        if (!segment) {
            return nullptr;
        }
        Harmony* harmony = Factory::createHarmony(segment);
        harmony->setTrack(0);
        harmony->setXmlText(u"C");
        score()->startCmd(TranslatableString::untranslatable("NotationInteraction tests"));
        score()->undoAddElement(harmony);
        score()->endCmd();
        score()->doLayout();
        return harmony;
    }

    EngravingItem* firstSpannerSegment(bool hairpin)
    {
        for (Spanner* spanner : score()->spannerList()) {
            if ((hairpin && spanner->isHairpin()) || (!hairpin && spanner->isSlur())) {
                return spanner->spannerSegments().empty() ? nullptr : spanner->spannerSegments().front();
            }
        }
        return nullptr;
    }

    Bracket* firstBracket()
    {
        for (System* system : score()->systems()) {
            if (!system->brackets().empty()) {
                return system->brackets().front();
            }
        }
        return nullptr;
    }

    Bracket* makeBracket()
    {
        if (Bracket* bracket = firstBracket()) {
            return bracket;
        }
        BracketItem* bracketItem = Factory::createBracketItem(score()->staff(0), BracketType::BRACE, 1);
        bracketItem->setStartStaffIdx(0);
        bracketItem->setColumn(0);
        score()->brackets(0).push_back(bracketItem);
        score()->doLayout();
        return firstBracket();
    }

    Note* firstNote()
    {
        Segment* segment = score()->firstMeasure()->first(SegmentType::ChordRest);
        if (!segment || !segment->element(0)->isChord()) {
            return nullptr;
        }
        return toChord(segment->element(0))->upNote();
    }

    Stem* firstStem()
    {
        Segment* segment = score()->firstMeasure()->first(SegmentType::ChordRest);
        if (!segment || !segment->element(0)->isChord()) {
            return nullptr;
        }
        return toChord(segment->element(0))->stem();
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

TEST_F(Notation_NotationInteractionTests, ChangeLeadingSpace_NoteSelected)
{
    //! [GIVEN] A note is selected, its segment has no leading space
    Segment* segment = score()->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment->element(0)->isChord());
    m_notation->interaction()->select({ toChord(segment->element(0))->upNote() }, SelectType::SINGLE);
    ASSERT_EQ(segment->extraLeadingSpace(), 0.0_sp);

    //! [WHEN] Increasing the leading space twice
    EXPECT_TRUE(m_notation->interaction()->changeLeadingSpace(MoveDirection::Right, false));
    EXPECT_TRUE(m_notation->interaction()->changeLeadingSpace(MoveDirection::Right, false));

    //! [THEN] The leading space of its segment grows by a nudge step each time
    EXPECT_EQ(segment->extraLeadingSpace(), Spatium(2 * MScore::nudgeStep));

    //! [WHEN] Decreasing it quickly
    EXPECT_TRUE(m_notation->interaction()->changeLeadingSpace(MoveDirection::Left, true));

    //! [THEN] It can go below zero, to tighten the spacing
    EXPECT_EQ(segment->extraLeadingSpace(), Spatium(2 * MScore::nudgeStep - MScore::nudgeStep10));

    //! [THEN] Each change is undone on its own
    m_notation->undoStack()->undo(nullptr);
    EXPECT_EQ(segment->extraLeadingSpace(), Spatium(2 * MScore::nudgeStep));
}

TEST_F(Notation_NotationInteractionTests, ChangeLeadingSpace_NothingSelected)
{
    m_notation->interaction()->clearSelection();

    EXPECT_FALSE(m_notation->interaction()->changeLeadingSpace(MoveDirection::Right, false));
    EXPECT_FALSE(m_notation->undoStack()->canUndo());
}

TEST_F(Notation_NotationInteractionTests, IsTextSelected_NothingSelected_IsFalse)
{
    m_notation->interaction()->clearSelection();
    ASSERT_EQ(m_notation->interaction()->selection()->element(), nullptr);

    EXPECT_FALSE(m_notation->interaction()->isTextSelected());
}

TEST_F(Notation_NotationInteractionTests, IsTextSelected_NoteSelected_IsFalse)
{
    m_notation->interaction()->select({ firstNote() }, SelectType::SINGLE);
    ASSERT_TRUE(m_notation->interaction()->selection()->element()->isNote());

    EXPECT_FALSE(m_notation->interaction()->isTextSelected());
}

TEST_F(Notation_NotationInteractionTests, IsTextSelected_TextSelected_IsTrue)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->select({ text }, SelectType::SINGLE);
    ASSERT_EQ(m_notation->interaction()->selection()->element(), text);

    EXPECT_TRUE(m_notation->interaction()->isTextSelected());
}

TEST_F(Notation_NotationInteractionTests, IsTextEditingStarted_NoteBeingEdited_IsFalse)
{
    m_notation->interaction()->startEditElement(firstNote());
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());

    EXPECT_FALSE(m_notation->interaction()->isTextEditingStarted());
}

TEST_F(Notation_NotationInteractionTests, IsTextEditingStarted_EditElementWithCursorNotEditing_IsFalse)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());
    ASSERT_TRUE(text->cursor());
    ASSERT_TRUE(text->cursor()->editing());

    text->cursor()->endEdit();
    ASSERT_FALSE(text->cursor()->editing());

    EXPECT_TRUE(m_notation->interaction()->isEditingElement());
    EXPECT_FALSE(m_notation->interaction()->isTextEditingStarted());
}

TEST_F(Notation_NotationInteractionTests, TextEditingAllowed_NullElement_IsFalse)
{
    EXPECT_FALSE(m_notation->interaction()->textEditingAllowed(nullptr));
}

TEST_F(Notation_NotationInteractionTests, TextEditingAllowed_NonEditableText_IsFalse)
{
    std::unique_ptr<MeasureNumber> measureNumber(new MeasureNumber(score()->firstMeasure()));
    ASSERT_TRUE(measureNumber->isTextBase());
    ASSERT_FALSE(measureNumber->isEditable());

    EXPECT_FALSE(m_notation->interaction()->textEditingAllowed(measureNumber.get()));
}

TEST_F(Notation_NotationInteractionTests, TextEditingAllowed_TBox_IsTrue)
{
    std::unique_ptr<TBox> tbox(Factory::createTBox(score()));
    ASSERT_TRUE(tbox->isTBox());
    ASSERT_TRUE(tbox->isEditable());

    EXPECT_TRUE(m_notation->interaction()->textEditingAllowed(tbox.get()));
}

TEST_F(Notation_NotationInteractionTests, TextEditingAllowed_Note_IsFalse)
{
    Note* note = firstNote();
    ASSERT_TRUE(note->isEditable());
    ASSERT_FALSE(note->isTextBase());
    ASSERT_FALSE(note->isTBox());

    EXPECT_FALSE(m_notation->interaction()->textEditingAllowed(note));
}

TEST_F(Notation_NotationInteractionTests, TextEditingAllowed_EditableText_IsTrue)
{
    StaffText* text = makeStaffText();
    ASSERT_TRUE(text->isTextBase());
    ASSERT_TRUE(text->isEditable());

    EXPECT_TRUE(m_notation->interaction()->textEditingAllowed(text));
}

TEST_F(Notation_NotationInteractionTests, StartEditText_NullElement_DoesNothing)
{
    m_notation->interaction()->select({ firstNote() }, SelectType::SINGLE);

    int editingElementChanged = 0;
    int textEditingStarted = 0;
    int textEditingChanged = 0;
    async::Asyncable receiver;
    m_notation->interaction()->isEditingElementChanged().onNotify(&receiver, [&editingElementChanged]() { ++editingElementChanged; });
    m_notation->interaction()->textEditingStarted().onNotify(&receiver, [&textEditingStarted]() { ++textEditingStarted; });
    m_notation->interaction()->textEditingChanged().onNotify(&receiver, [&textEditingChanged]() { ++textEditingChanged; });

    m_notation->interaction()->startEditText(nullptr);

    EXPECT_EQ(editingElementChanged, 0);
    EXPECT_EQ(textEditingStarted, 0);
    EXPECT_EQ(textEditingChanged, 0);
    EXPECT_FALSE(m_notation->interaction()->isTextEditingStarted());
    EXPECT_EQ(m_notation->interaction()->editedText(), nullptr);
}

TEST_F(Notation_NotationInteractionTests, StartEditText_TBox_EditsItsInnerText)
{
    std::unique_ptr<TBox> tbox(Factory::createTBox(score()));
    tbox->text()->setPlainText(u"Frame");

    m_notation->interaction()->startEditText(tbox.get());

    EXPECT_EQ(m_notation->interaction()->editedText(), tbox->text());
    EXPECT_TRUE(m_notation->interaction()->isTextEditingStarted());
}

TEST_F(Notation_NotationInteractionTests, StartEditText_UnselectedText_SelectsItFirst)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->clearSelection();
    ASSERT_NE(m_notation->interaction()->selection()->element(), text);

    m_notation->interaction()->startEditText(text);

    EXPECT_EQ(m_notation->interaction()->selection()->element(), text);
    EXPECT_TRUE(m_notation->interaction()->selection()->isSingle());
    EXPECT_TRUE(m_notation->interaction()->isTextEditingStarted());
}

TEST_F(Notation_NotationInteractionTests, StartEditText_TextAmongMultipleSelected_SelectsItSingleFirst)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->select({ text }, SelectType::SINGLE);
    m_notation->interaction()->select({ firstNote() }, SelectType::ADD);
    ASSERT_EQ(m_notation->interaction()->selection()->elements().size(), 2u);
    ASSERT_NE(m_notation->interaction()->selection()->element(), text);

    int selectionChanged = 0;
    async::Asyncable receiver;
    m_notation->interaction()->selectionChanged().onNotify(&receiver, [&selectionChanged]() { ++selectionChanged; });

    m_notation->interaction()->startEditText(text);

    EXPECT_EQ(m_notation->interaction()->selection()->element(), text);
    EXPECT_EQ(m_notation->interaction()->selection()->elements().size(), 1u);
    EXPECT_TRUE(m_notation->interaction()->selection()->isSingle());
    EXPECT_EQ(selectionChanged, 1);
    EXPECT_TRUE(m_notation->interaction()->isTextEditingStarted());
}

TEST_F(Notation_NotationInteractionTests, StartEditText_Text_BindsCursorToClickAndNotifiesOnce)
{
    StaffText* text = makeStaffText();
    const RectF bbox = text->canvasBoundingRect();
    ASSERT_TRUE(bbox.isValid());
    const PointF click(bbox.right() - 1.0, bbox.top() + 1.0);

    int editingElementChanged = 0;
    int textEditingStarted = 0;
    int textEditingChanged = 0;
    async::Asyncable receiver;
    m_notation->interaction()->isEditingElementChanged().onNotify(&receiver, [&editingElementChanged]() { ++editingElementChanged; });
    m_notation->interaction()->textEditingStarted().onNotify(&receiver, [&textEditingStarted]() { ++textEditingStarted; });
    m_notation->interaction()->textEditingChanged().onNotify(&receiver, [&textEditingChanged]() { ++textEditingChanged; });

    m_notation->interaction()->startEditText(text, click);

    EXPECT_TRUE(m_notation->interaction()->isTextEditingStarted());
    EXPECT_EQ(m_notation->interaction()->editedText(), text);
    ASSERT_TRUE(text->cursor());
    EXPECT_EQ(text->cursor()->row(), 0u);
    EXPECT_GT(text->cursor()->column(), 0u);
    EXPECT_EQ(editingElementChanged, 1);
    EXPECT_EQ(textEditingStarted, 1);
    EXPECT_EQ(textEditingChanged, 1);
}

TEST_F(Notation_NotationInteractionTests, StartEditText_RestartAfterPreedit_LeavesPreeditInText)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditTextInput preedit;
    preedit.preeditString = u"ab";
    ASSERT_TRUE(m_notation->interaction()->editText(preedit));

    const RectF bbox = text->canvasBoundingRect();
    ASSERT_TRUE(bbox.isValid());
    m_notation->interaction()->startEditText(text, PointF(bbox.right() - 1.0, bbox.top() + 1.0));
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());
    ASSERT_TRUE(text->cursor());
    ASSERT_GT(text->cursor()->column(), 0u);

    EditTextInput commit;
    commit.commitString = u"X";
    ASSERT_TRUE(m_notation->interaction()->editText(commit));
    EXPECT_EQ(text->plainText(), u"abHelloX");
}

TEST_F(Notation_NotationInteractionTests, StartEditText_AlreadySelectedText_PreservesPendingSelectionChanged)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->select({ text }, SelectType::SINGLE);
    ASSERT_EQ(m_notation->interaction()->selection()->element(), text);
    score()->setSelectionChanged(true);

    int selectionChanged = 0;
    async::Asyncable receiver;
    m_notation->interaction()->selectionChanged().onNotify(&receiver, [&selectionChanged]() { ++selectionChanged; });

    m_notation->interaction()->startEditText(text);

    EXPECT_EQ(selectionChanged, 0);
    EXPECT_TRUE(score()->selectionChanged());
    EXPECT_EQ(m_notation->interaction()->selection()->element(), text);
    EXPECT_TRUE(m_notation->interaction()->isTextEditingStarted());
}

TEST_F(Notation_NotationInteractionTests, EditText_NotEditing_ReturnsFalse)
{
    EditTextInput input;
    input.commitString = u"X";

    EXPECT_FALSE(m_notation->interaction()->editText(input));
}

TEST_F(Notation_NotationInteractionTests, EditText_CommitAndPreeditInSameInput_CommitWins)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditTextInput input;
    input.commitString = u"X";
    input.preeditString = u"ab";

    EXPECT_TRUE(m_notation->interaction()->editText(input));
    EXPECT_EQ(text->plainText(), u"XHello");
}

TEST_F(Notation_NotationInteractionTests, EditText_SecondPreedit_ReplacesFirstPreedit)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditTextInput firstPreedit;
    firstPreedit.preeditString = u"ab";
    EXPECT_TRUE(m_notation->interaction()->editText(firstPreedit));

    EditTextInput secondPreedit;
    secondPreedit.preeditString = u"c";
    EXPECT_TRUE(m_notation->interaction()->editText(secondPreedit));

    EXPECT_EQ(text->plainText(), u"cHello");
}

TEST_F(Notation_NotationInteractionTests, EditText_PreeditThenCursorMovedToStart_CommitKeepsPreedit)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditTextInput preedit;
    preedit.preeditString = u"ab";
    ASSERT_TRUE(m_notation->interaction()->editText(preedit));
    ASSERT_TRUE(text->cursor());
    ASSERT_GT(text->cursor()->column(), 0u);

    EditKeyInput home;
    home.key = Key_Home;
    ASSERT_TRUE(m_notation->interaction()->editElement(home));
    ASSERT_EQ(text->cursor()->column(), 0u);

    EditTextInput commit;
    commit.commitString = u"X";

    EXPECT_TRUE(m_notation->interaction()->editText(commit));
    EXPECT_EQ(text->plainText(), u"XabHello");
}

TEST_F(Notation_NotationInteractionTests, EditText_Commit_IsOneUndoStep)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());
    const size_t actionsBefore = m_notation->undoStack()->undoRedoActionCount();

    EditTextInput input;
    input.commitString = u"X";
    ASSERT_TRUE(m_notation->interaction()->editText(input));
    EXPECT_EQ(text->plainText(), u"XHello");
    EXPECT_EQ(m_notation->undoStack()->undoRedoActionCount(), actionsBefore + 1);
    EXPECT_FALSE(score()->undoStack()->hasActiveTransaction());

    m_notation->undoStack()->undo(nullptr);
    EXPECT_EQ(text->plainText(), u"Hello");
}

TEST_F(Notation_NotationInteractionTests, EditText_SecondCommitAfterPreedit_DoesNotRemovePreeditAgain)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditTextInput preedit;
    preedit.preeditString = u"ab";
    ASSERT_TRUE(m_notation->interaction()->editText(preedit));

    EditTextInput firstCommit;
    firstCommit.commitString = u"X";
    ASSERT_TRUE(m_notation->interaction()->editText(firstCommit));
    EXPECT_EQ(text->plainText(), u"XHello");

    EditTextInput secondCommit;
    secondCommit.commitString = u"Y";
    ASSERT_TRUE(m_notation->interaction()->editText(secondCommit));
    EXPECT_EQ(text->plainText(), u"XYHello");
}

TEST_F(Notation_NotationInteractionTests, EditText_Preedit_NotifiesTextEditingChangedOnce)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    int textEditingChanged = 0;
    async::Asyncable receiver;
    m_notation->interaction()->textEditingChanged().onNotify(&receiver, [&textEditingChanged]() { ++textEditingChanged; });

    EditTextInput preedit;
    preedit.preeditString = u"ab";
    ASSERT_TRUE(m_notation->interaction()->editText(preedit));

    EXPECT_EQ(textEditingChanged, 1);
}

TEST_F(Notation_NotationInteractionTests, EditText_WhileNoteIsBeingEdited_ReturnsFalseAndAddsNoUndoStep)
{
    m_notation->interaction()->startEditElement(firstNote());
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());
    ASSERT_FALSE(m_notation->interaction()->isTextEditingStarted());
    const size_t actionsBefore = m_notation->undoStack()->undoRedoActionCount();

    EditTextInput input;
    input.commitString = u"X";
    input.preeditString = u"ab";

    EXPECT_FALSE(m_notation->interaction()->editText(input));
    EXPECT_EQ(m_notation->undoStack()->undoRedoActionCount(), actionsBefore);
    EXPECT_FALSE(m_notation->interaction()->isTextEditingStarted());
}

TEST_F(Notation_NotationInteractionTests, EditText_Preedit_DoesNotCreateUndoStep)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());
    const size_t actionsBefore = m_notation->undoStack()->undoRedoActionCount();

    EditTextInput preedit;
    preedit.preeditString = u"ab";

    EXPECT_TRUE(m_notation->interaction()->editText(preedit));
    EXPECT_EQ(text->plainText(), u"abHello");
    EXPECT_EQ(m_notation->undoStack()->undoRedoActionCount(), actionsBefore);
}

TEST_F(Notation_NotationInteractionTests, EditText_PreeditOnSecondLine_SecondPreeditReplacesFirstPreedit)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditKeyInput enter;
    enter.key = Key_Enter;
    ASSERT_TRUE(m_notation->interaction()->editElement(enter));
    ASSERT_TRUE(text->cursor());
    ASSERT_EQ(text->cursor()->row(), 1u);

    EditKeyInput c;
    c.key = 'c';
    c.text = u"c";
    ASSERT_TRUE(m_notation->interaction()->editElement(c));
    ASSERT_EQ(text->cursor()->column(), 1u);

    EditTextInput firstPreedit;
    firstPreedit.preeditString = u"ab";
    ASSERT_TRUE(m_notation->interaction()->editText(firstPreedit));
    ASSERT_EQ(text->plainText(), u"\ncabHello");

    EditTextInput secondPreedit;
    secondPreedit.preeditString = u"x";

    EXPECT_TRUE(m_notation->interaction()->editText(secondPreedit));
    EXPECT_EQ(text->plainText(), u"\ncxHello");
}

TEST_F(Notation_NotationInteractionTests, EditText_CommitLongerThanPreedit_ReplacesPreedit)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditKeyInput c;
    c.key = 'c';
    c.text = u"c";
    ASSERT_TRUE(m_notation->interaction()->editElement(c));
    ASSERT_EQ(text->plainText(), u"cHello");

    EditTextInput preedit;
    preedit.preeditString = u"a";
    ASSERT_TRUE(m_notation->interaction()->editText(preedit));
    ASSERT_EQ(text->plainText(), u"caHello");

    EditTextInput commit;
    commit.commitString = u"XYZ";

    EXPECT_TRUE(m_notation->interaction()->editText(commit));
    EXPECT_EQ(text->plainText(), u"cXYZHello");
}

TEST_F(Notation_NotationInteractionTests, EditText_CancelledAfterPreedit_XmlTextIsRebuiltWithoutPreedit)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditTextInput preedit;
    preedit.preeditString = u"ab";
    ASSERT_TRUE(m_notation->interaction()->editText(preedit));
    ASSERT_EQ(text->plainText(), u"abHello");

    text->genText();
    ASSERT_EQ(text->xmlText(), u"abHello");

    EditTextInput cancelled;

    EXPECT_TRUE(m_notation->interaction()->editText(cancelled));
    EXPECT_EQ(text->plainText(), u"Hello");
    EXPECT_EQ(text->xmlText(), u"Hello");
    EXPECT_TRUE(m_notation->interaction()->isTextEditingStarted());
}

TEST_F(Notation_NotationInteractionTests, EditText_Preedit_ResetsCursorFormatToBlockFormat)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());
    ASSERT_TRUE(text->cursor());

    text->cursor()->format()->setFontSize(99.0);
    ASSERT_EQ(text->cursor()->format()->fontSize(), 99.0);

    EditTextInput preedit;
    preedit.preeditString = u"ab";

    EXPECT_TRUE(m_notation->interaction()->editText(preedit));
    EXPECT_EQ(text->plainText(), u"abHello");
    EXPECT_NE(text->cursor()->format()->fontSize(), 99.0);
}

TEST_F(Notation_NotationInteractionTests, EditText_EmptyPreedit_DoesNotResetCursorFormat)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());
    ASSERT_TRUE(text->cursor());

    text->cursor()->format()->setFontSize(99.0);
    ASSERT_EQ(text->cursor()->format()->fontSize(), 99.0);

    EditTextInput empty;

    EXPECT_TRUE(m_notation->interaction()->editText(empty));
    EXPECT_EQ(text->plainText(), u"Hello");
    EXPECT_EQ(text->cursor()->format()->fontSize(), 99.0);
    EXPECT_TRUE(m_notation->interaction()->isTextEditingStarted());
}

TEST_F(Notation_NotationInteractionTests, EditText_PreeditWithUpdatesLocked_LaysOutInsertedText)
{
    StaffText* text = makeStaffText();
    const RectF bboxBefore = text->canvasBoundingRect();
    ASSERT_TRUE(bboxBefore.isValid());

    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    score()->lockUpdates(true);
    EditTextInput preedit;
    preedit.preeditString = u"ab";
    const bool handled = m_notation->interaction()->editText(preedit);
    score()->lockUpdates(false);

    EXPECT_TRUE(handled);
    EXPECT_EQ(text->plainText(), u"abHello");
    EXPECT_GT(text->canvasBoundingRect().width(), bboxBefore.width());
}

TEST_F(Notation_NotationInteractionTests, StartEditElement_Text_StartsTextEditing)
{
    StaffText* text = makeStaffText();
    ASSERT_TRUE(text);

    m_notation->interaction()->startEditElement(text);

    EXPECT_TRUE(m_notation->interaction()->isTextEditingStarted());
    EXPECT_EQ(m_notation->interaction()->editedText(), text);
}

TEST_F(Notation_NotationInteractionTests, StartEditElement_AlreadyEditing_KeepsCurrentEdit)
{
    m_notation->interaction()->startEditElement(firstNote());
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());
    ASSERT_FALSE(m_notation->interaction()->isTextEditingStarted());

    StaffText* text = makeStaffText();
    ASSERT_TRUE(text);
    m_notation->interaction()->startEditElement(text);

    EXPECT_FALSE(m_notation->interaction()->isTextEditingStarted());
    EXPECT_NE(m_notation->interaction()->editedText(), text);
    EXPECT_NE(m_notation->interaction()->selection()->element(), text);
}

TEST_F(Notation_NotationInteractionTests, EditElement_NoEditInProgress_ReturnsFalse)
{
    EditKeyInput input;
    input.key = 'x';
    input.text = u"x";

    EXPECT_FALSE(m_notation->interaction()->editElement(input));
}

TEST_F(Notation_NotationInteractionTests, EditElement_KeyDuringDrag_ReturnsFalseAndLeavesTextUnchanged)
{
    StaffText* text = makeStaffText();
    ASSERT_TRUE(text);
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());
    ASSERT_EQ(text->plainText(), u"Hello");

    m_notation->interaction()->startDrag({ text }, PointF(), [](const EngravingItem*) { return true; });
    ASSERT_TRUE(m_notation->interaction()->isDragStarted());

    EditKeyInput input;
    input.key = 'x';
    input.text = u"x";

    EXPECT_FALSE(m_notation->interaction()->editElement(input));
    EXPECT_EQ(text->plainText(), u"Hello");
}

TEST_F(Notation_NotationInteractionTests, EditElement_EnterOnStaffText_InsertsNewLineAndKeepsEditing)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditKeyInput input;
    input.key = Key_Enter;

    EXPECT_TRUE(m_notation->interaction()->editElement(input));
    EXPECT_TRUE(m_notation->interaction()->isTextEditingStarted());
    EXPECT_EQ(text->plainText(), u"\nHello");
}

TEST_F(Notation_NotationInteractionTests, EditElement_Character_IsOneUndoStep)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());
    const size_t actionsBefore = m_notation->undoStack()->undoRedoActionCount();

    EditKeyInput input;
    input.key = 'x';
    input.text = u"x";
    ASSERT_TRUE(m_notation->interaction()->editElement(input));
    EXPECT_EQ(text->plainText(), u"xHello");
    EXPECT_EQ(m_notation->undoStack()->undoRedoActionCount(), actionsBefore + 1);
    EXPECT_FALSE(score()->undoStack()->hasActiveTransaction());

    m_notation->undoStack()->undo(nullptr);
    EXPECT_EQ(text->plainText(), u"Hello");
}

TEST_F(Notation_NotationInteractionTests, EditElement_TabOnText_LeavesNoActiveTransaction)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditKeyInput input;
    input.key = Key_Tab;
    EXPECT_FALSE(m_notation->interaction()->editElement(input));
    EXPECT_FALSE(score()->undoStack()->hasActiveTransaction());
    EXPECT_EQ(text->plainText(), u"Hello");
}

class Notation_NotationInteractionHarmonyKeyTests : public Notation_NotationInteractionTests,
    public ::testing::WithParamInterface<KeyboardKey>
{
};

TEST_P(Notation_NotationInteractionHarmonyKeyTests, EditElement_ReturnOrEnterOnHarmony_EndsTextEditing)
{
    Harmony* harmony = makeHarmony();
    ASSERT_TRUE(harmony);
    ASSERT_EQ(harmony->plainText(), u"C");
    m_notation->interaction()->startEditText(harmony);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditKeyInput input;
    input.key = GetParam();

    EXPECT_FALSE(m_notation->interaction()->editElement(input));
    EXPECT_FALSE(m_notation->interaction()->isTextEditingStarted());
    EXPECT_FALSE(m_notation->interaction()->isEditingElement());
    EXPECT_EQ(harmony->plainText(), u"C");
}

INSTANTIATE_TEST_SUITE_P(NotationInteraction, Notation_NotationInteractionHarmonyKeyTests,
                         ::testing::Values(Key_Return, Key_Enter));

TEST_F(Notation_NotationInteractionTests, EditElement_DoubleQuoteAtStart_ReplacesItWithOpenCurlyQuote)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditKeyInput input;
    input.key = '"';
    input.text = u"\"";

    EXPECT_TRUE(m_notation->interaction()->editElement(input));
    EXPECT_EQ(text->plainText(), u"“Hello");
}

TEST_F(Notation_NotationInteractionTests, EditElement_SingleQuote_ReplacementIsSeparateUndoStep)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());
    const size_t actionsBefore = m_notation->undoStack()->undoRedoActionCount();

    EditKeyInput input;
    input.key = '\'';
    input.text = u"'";
    ASSERT_TRUE(m_notation->interaction()->editElement(input));
    EXPECT_EQ(text->plainText(), u"‘Hello");
    EXPECT_EQ(m_notation->undoStack()->undoRedoActionCount(), actionsBefore + 2);
    EXPECT_FALSE(score()->undoStack()->hasActiveTransaction());

    m_notation->undoStack()->undo(nullptr);
    EXPECT_EQ(text->plainText(), u"'Hello");

    m_notation->undoStack()->undo(nullptr);
    EXPECT_EQ(text->plainText(), u"Hello");
}

TEST_F(Notation_NotationInteractionTests, EditElement_SingleQuoteOnSecondLineAfterText_UsesCloseCurlyQuote)
{
    StaffText* text = makeStaffText();
    ASSERT_EQ(text->plainText(), u"Hello");
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(text->cursor());

    EditKeyInput enter;
    enter.key = Key_Enter;
    ASSERT_TRUE(m_notation->interaction()->editElement(enter));
    ASSERT_EQ(text->cursor()->row(), 1u);

    EditKeyInput c;
    c.key = 'c';
    c.text = u"c";
    ASSERT_TRUE(m_notation->interaction()->editElement(c));
    EditKeyInput d;
    d.key = 'd';
    d.text = u"d";
    ASSERT_TRUE(m_notation->interaction()->editElement(d));
    ASSERT_EQ(text->cursor()->row(), 1u);
    ASSERT_EQ(text->cursor()->column(), 2u);

    EditKeyInput input;
    input.key = '\'';
    input.text = u"'";

    EXPECT_TRUE(m_notation->interaction()->editElement(input));
    EXPECT_EQ(text->plainText(), u"\ncd’Hello");
}

class Notation_NotationInteractionQuoteTests : public Notation_NotationInteractionTests, public ::testing::WithParamInterface<QuoteParam>
{
};

TEST_P(Notation_NotationInteractionQuoteTests, EditElement_QuoteAfterTypedLetter_UsesCloseCurlyQuote)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditKeyInput letter;
    letter.key = 'a';
    letter.text = u"a";
    ASSERT_TRUE(m_notation->interaction()->editElement(letter));

    EditKeyInput quote;
    quote.key = GetParam().key;
    quote.text = GetParam().text;

    EXPECT_TRUE(m_notation->interaction()->editElement(quote));
    EXPECT_EQ(text->plainText(), GetParam().expected);
}

INSTANTIATE_TEST_SUITE_P(NotationInteraction, Notation_NotationInteractionQuoteTests,
                         ::testing::Values(QuoteParam { String(u"'"), '\'', String(u"a’Hello") },
                                           QuoteParam { String(u"\""), '"', String(u"a”Hello") }));

class Notation_NotationInteractionQuoteAfterSpaceTests : public Notation_NotationInteractionTests,
    public ::testing::WithParamInterface<QuoteParam>
{
};

TEST_P(Notation_NotationInteractionQuoteAfterSpaceTests, EditElement_QuoteAfterSpace_UsesOpenCurlyQuote)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditKeyInput letter;
    letter.key = 'a';
    letter.text = u"a";
    ASSERT_TRUE(m_notation->interaction()->editElement(letter));

    EditKeyInput space;
    space.key = ' ';
    space.text = u" ";
    ASSERT_TRUE(m_notation->interaction()->editElement(space));

    EditKeyInput quote;
    quote.key = GetParam().key;
    quote.text = GetParam().text;

    EXPECT_TRUE(m_notation->interaction()->editElement(quote));
    EXPECT_EQ(text->plainText(), GetParam().expected);
}

INSTANTIATE_TEST_SUITE_P(NotationInteractionQuoteAfterSpace, Notation_NotationInteractionQuoteAfterSpaceTests,
                         ::testing::Values(QuoteParam { String(u"'"), '\'', String(u"a ‘Hello") },
                                           QuoteParam { String(u"\""), '"', String(u"a “Hello") }));

TEST_F(Notation_NotationInteractionTests, EditElement_BacktabOnNoteWithoutGrips_ReturnsFalse)
{
    Note* note = firstNote();
    ASSERT_TRUE(note);
    ASSERT_FALSE(note->hasGrips());
    m_notation->interaction()->startEditElement(note);
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());

    EditKeyInput input;
    input.key = Key_Backtab;

    EXPECT_FALSE(m_notation->interaction()->editElement(input));
}

class Notation_NotationInteractionArrowTests : public Notation_NotationInteractionTests,
    public ::testing::WithParamInterface<ArrowMoveParam>
{
};

TEST_P(Notation_NotationInteractionArrowTests, EditElement_ArrowOnNote_MovesChordInKeyDirection)
{
    Note* note = firstNote();
    ASSERT_TRUE(note);
    Chord* chord = note->chord();
    ASSERT_TRUE(chord);
    ASSERT_EQ(chord->offset(), PointF());
    m_notation->interaction()->startEditElement(note);
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());

    EditKeyInput input;
    input.key = GetParam().key;

    EXPECT_TRUE(m_notation->interaction()->editElement(input));
    EXPECT_EQ(signOf(chord->offset().x()), GetParam().xSign);
    EXPECT_EQ(signOf(chord->offset().y()), GetParam().ySign);
}

INSTANTIATE_TEST_SUITE_P(NotationInteraction, Notation_NotationInteractionArrowTests,
                         ::testing::Values(ArrowMoveParam { Key_Left, -1, 0 },
                                           ArrowMoveParam { Key_Up, 0, -1 },
                                           ArrowMoveParam { Key_Down, 0, 1 }));

TEST_F(Notation_NotationInteractionTests, EditElement_UnknownKeyOnNote_ReturnsFalse)
{
    Note* note = firstNote();
    ASSERT_TRUE(note);
    m_notation->interaction()->startEditElement(note);
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());

    EditKeyInput input;
    input.key = 0;

    EXPECT_FALSE(m_notation->interaction()->editElement(input));
}

TEST_F(Notation_NotationInteractionTests, EditElement_RightWhileTransactionIsActive_ReturnsFalse)
{
    m_notation->interaction()->startEditElement(firstNote());
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());

    score()->startCmd(TranslatableString::untranslatable("NotationInteraction tests"));
    EditKeyInput input;
    input.key = Key_Right;

    const bool handled = m_notation->interaction()->editElement(input);
    score()->endCmd();

    EXPECT_FALSE(handled);
}

TEST_F(Notation_NotationInteractionTests, EditElement_HomeOnNote_ResetsNoteOffsetAndNotifies)
{
    Note* note = firstNote();
    ASSERT_TRUE(note);
    note->setOffset(PointF(1.0, 0.0));
    ASSERT_NE(note->offset(), PointF());
    m_notation->interaction()->startEditElement(note);
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());

    int notationChanged = 0;
    async::Asyncable receiver;
    m_notation->notationChanged().onReceive(&receiver, [&notationChanged](const muse::RectF&) { ++notationChanged; });

    EditKeyInput home;
    home.key = Key_Home;

    EXPECT_TRUE(m_notation->interaction()->editElement(home));
    EXPECT_TRUE(m_notation->interaction()->isEditingElement());
    EXPECT_EQ(note->offset(), PointF());
    EXPECT_EQ(notationChanged, 1);
}

TEST_F(Notation_NotationInteractionTests, EditElement_AltRightOnNote_ReturnsFalse)
{
    m_notation->interaction()->startEditElement(firstNote());
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());

    EditKeyInput input;
    input.key = Key_Right;
    input.modifiers = AltModifier;

    EXPECT_FALSE(m_notation->interaction()->editElement(input));
}

TEST_F(Notation_NotationInteractionTests, EditElement_TabOnNote_LeavesNoActiveTransaction)
{
    m_notation->interaction()->startEditElement(firstNote());
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());

    EditKeyInput input;
    input.key = Key_Tab;
    EXPECT_FALSE(m_notation->interaction()->editElement(input));
    EXPECT_FALSE(score()->undoStack()->hasActiveTransaction());
}

TEST_F(Notation_NotationInteractionTests, EditElement_ArrowRightOnNote_MovesChordAndIsOneUndoStep)
{
    Note* note = firstNote();
    ASSERT_TRUE(note);
    Chord* chord = note->chord();
    ASSERT_TRUE(chord);
    ASSERT_EQ(chord->offset(), PointF());
    m_notation->interaction()->startEditElement(note);
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());
    const size_t actionsBefore = m_notation->undoStack()->undoRedoActionCount();

    EditKeyInput input;
    input.key = Key_Right;
    ASSERT_TRUE(m_notation->interaction()->editElement(input));

    EXPECT_GT(chord->offset().x(), 0.0);
    EXPECT_EQ(chord->offset().y(), 0.0);
    EXPECT_EQ(m_notation->undoStack()->undoRedoActionCount(), actionsBefore + 1);
    EXPECT_FALSE(score()->undoStack()->hasActiveTransaction());

    m_notation->undoStack()->undo(nullptr);
    EXPECT_EQ(chord->offset(), PointF());
}

TEST_F(Notation_NotationInteractionTests, EditElement_TabOnHairpin_MovesGripToStartEndGrip)
{
    EngravingItem* element = firstSpannerSegment(true);
    ASSERT_TRUE(element);
    ASSERT_TRUE(element->hasGrips());
    m_notation->interaction()->startEditElement(element);
    ASSERT_TRUE(m_notation->interaction()->isGripEditStarted());
    ASSERT_FALSE(m_notation->interaction()->isStartEndGripSelected());

    EditKeyInput input;
    input.key = Key_Tab;

    EXPECT_TRUE(m_notation->interaction()->editElement(input));
    EXPECT_TRUE(m_notation->interaction()->isGripEditStarted());
    EXPECT_TRUE(m_notation->interaction()->isStartEndGripSelected());
}

TEST_F(Notation_NotationInteractionTests, EditElement_BacktabOnSlur_StepsBackThroughGripsToEndGrip)
{
    EngravingItem* element = firstSpannerSegment(false);
    ASSERT_TRUE(element);
    ASSERT_TRUE(element->hasGrips());
    m_notation->interaction()->startEditElement(element);
    ASSERT_TRUE(m_notation->interaction()->isGripEditStarted());
    ASSERT_FALSE(m_notation->interaction()->isStartEndGripSelected());

    EditKeyInput input;
    input.key = Key_Backtab;

    ASSERT_TRUE(m_notation->interaction()->editElement(input));
    EXPECT_FALSE(m_notation->interaction()->isStartEndGripSelected());
    ASSERT_TRUE(m_notation->interaction()->editElement(input));
    EXPECT_FALSE(m_notation->interaction()->isStartEndGripSelected());
    ASSERT_TRUE(m_notation->interaction()->editElement(input));
    EXPECT_FALSE(m_notation->interaction()->isStartEndGripSelected());
    EXPECT_TRUE(m_notation->interaction()->editElement(input));
    EXPECT_TRUE(m_notation->interaction()->isStartEndGripSelected());
    EXPECT_TRUE(m_notation->interaction()->isGripEditStarted());
}

TEST_F(Notation_NotationInteractionTests, EditElement_TabOnGripElement_NotifiesNotationChangedOnce)
{
    EngravingItem* element = firstStem();
    ASSERT_TRUE(element);
    m_notation->interaction()->startEditElement(element);
    ASSERT_TRUE(m_notation->interaction()->isGripEditStarted());

    int notationChanged = 0;
    async::Asyncable receiver;
    m_notation->notationChanged().onReceive(&receiver, [&notationChanged](const muse::RectF&) { ++notationChanged; });

    EditKeyInput input;
    input.key = Key_Tab;
    ASSERT_TRUE(m_notation->interaction()->editElement(input));

    EXPECT_EQ(notationChanged, 1);
    EXPECT_TRUE(m_notation->interaction()->isGripEditStarted());
}

TEST_F(Notation_NotationInteractionTests, EditElement_BacktabOnGripElement_NotifiesNotationChangedOnce)
{
    EngravingItem* element = firstStem();
    ASSERT_TRUE(element);
    m_notation->interaction()->startEditElement(element);
    ASSERT_TRUE(m_notation->interaction()->isGripEditStarted());

    int notationChanged = 0;
    async::Asyncable receiver;
    m_notation->notationChanged().onReceive(&receiver, [&notationChanged](const muse::RectF&) { ++notationChanged; });

    EditKeyInput input;
    input.key = Key_Backtab;
    ASSERT_TRUE(m_notation->interaction()->editElement(input));

    EXPECT_EQ(notationChanged, 1);
}

TEST_F(Notation_NotationInteractionTests, EditElement_ShiftRightOnSlurSegment_MovesEndAnchorInOneUndoStep)
{
    EngravingItem* element = firstSpannerSegment(false);
    ASSERT_TRUE(element);
    ASSERT_TRUE(element->isSlurSegment());
    Slur* slur = toSlurSegment(element)->slur();
    ASSERT_TRUE(slur);
    ASSERT_TRUE(slur->endCR());
    const Fraction endTickBefore = slur->endCR()->tick();
    m_notation->interaction()->startEditElement(element);
    ASSERT_TRUE(m_notation->interaction()->isGripEditStarted());
    const size_t actionsBefore = m_notation->undoStack()->undoRedoActionCount();

    EditKeyInput input;
    input.key = Key_Right;
    input.modifiers = ShiftModifier;

    ASSERT_TRUE(m_notation->interaction()->editElement(input));
    ASSERT_TRUE(slur->endCR());
    ASSERT_NE(slur->endCR()->tick(), endTickBefore);
    ASSERT_EQ(m_notation->undoStack()->undoRedoActionCount(), actionsBefore + 1);
    ASSERT_FALSE(score()->undoStack()->hasActiveTransaction());

    m_notation->undoStack()->undo(nullptr);
    EXPECT_EQ(slur->endCR()->tick(), endTickBefore);
}

TEST_F(Notation_NotationInteractionTests, EditElement_ArrowWhileGripEditActive_KeepsCurrentGrip)
{
    EngravingItem* element = firstSpannerSegment(true);
    ASSERT_TRUE(element);
    ASSERT_TRUE(element->hasGrips());
    m_notation->interaction()->startEditElement(element);
    ASSERT_TRUE(m_notation->interaction()->isGripEditStarted());
    ASSERT_FALSE(m_notation->interaction()->isStartEndGripSelected());

    EditKeyInput tab;
    tab.key = Key_Tab;
    ASSERT_TRUE(m_notation->interaction()->editElement(tab));
    ASSERT_TRUE(m_notation->interaction()->isStartEndGripSelected());

    EditKeyInput arrow;
    arrow.key = Key_Left;

    EXPECT_TRUE(m_notation->interaction()->editElement(arrow));
    EXPECT_TRUE(m_notation->interaction()->isGripEditStarted());
    EXPECT_TRUE(m_notation->interaction()->isStartEndGripSelected());
}

TEST_F(Notation_NotationInteractionTests, EditElement_ArrowAfterEndingGripEdit_SelectsDefaultGrip)
{
    EngravingItem* element = firstSpannerSegment(true);
    ASSERT_TRUE(element);
    ASSERT_TRUE(element->hasGrips());
    m_notation->interaction()->startEditElement(element);
    ASSERT_TRUE(m_notation->interaction()->isGripEditStarted());
    ASSERT_FALSE(m_notation->interaction()->isStartEndGripSelected());

    m_notation->interaction()->endEditGrip();
    ASSERT_FALSE(m_notation->interaction()->isGripEditStarted());

    EditKeyInput input;
    input.key = Key_Left;

    EXPECT_TRUE(m_notation->interaction()->editElement(input));
    EXPECT_TRUE(m_notation->interaction()->isGripEditStarted());
    EXPECT_FALSE(m_notation->interaction()->isStartEndGripSelected());
}

TEST_F(Notation_NotationInteractionTests, EditElement_NonArrowAfterEndingGripEdit_DoesNotStartGripEdit)
{
    EngravingItem* element = firstSpannerSegment(true);
    ASSERT_TRUE(element);
    ASSERT_TRUE(element->hasGrips());
    m_notation->interaction()->startEditElement(element);
    ASSERT_TRUE(m_notation->interaction()->isGripEditStarted());

    m_notation->interaction()->endEditGrip();
    ASSERT_FALSE(m_notation->interaction()->isGripEditStarted());

    EditKeyInput input;
    input.key = 'x';
    input.text = u"x";

    EXPECT_FALSE(m_notation->interaction()->editElement(input));
    EXPECT_FALSE(m_notation->interaction()->isGripEditStarted());

    EditKeyInput arrow;
    arrow.key = Key_Left;
    EXPECT_TRUE(m_notation->interaction()->editElement(arrow));
    EXPECT_TRUE(m_notation->interaction()->isGripEditStarted());
}

TEST_F(Notation_NotationInteractionTests, EditElement_ShiftLeftOnBracket_RestoresBracketAsSelection)
{
    Bracket* bracket = makeBracket();
    ASSERT_TRUE(bracket);
    ASSERT_EQ(bracket->column(), 0u);
    BracketItem* bracketItem = bracket->bracketItem();
    ASSERT_TRUE(bracketItem);
    m_notation->interaction()->startEditElement(bracket);
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());
    ASSERT_TRUE(m_notation->interaction()->isGripEditStarted());

    EditKeyInput input;
    input.key = Key_Left;
    input.modifiers = ShiftModifier;

    EXPECT_TRUE(m_notation->interaction()->editElement(input));
    EngravingItem* selected = m_notation->interaction()->selection()->element();
    ASSERT_TRUE(selected);
    EXPECT_TRUE(selected->isBracket());
    EXPECT_EQ(toBracket(selected)->bracketItem(), bracketItem);
}

TEST_F(Notation_NotationInteractionTests, EditElement_ShiftLeftOnBracket_ChangesColumnInOneUndoStep)
{
    Bracket* bracket = makeBracket();
    ASSERT_TRUE(bracket);
    BracketItem* bracketItem = bracket->bracketItem();
    ASSERT_TRUE(bracketItem);
    ASSERT_EQ(bracketItem->column(), 0u);
    m_notation->interaction()->startEditElement(bracket);
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());
    const size_t actionsBefore = m_notation->undoStack()->undoRedoActionCount();

    EditKeyInput input;
    input.key = Key_Left;
    input.modifiers = ShiftModifier;

    EXPECT_TRUE(m_notation->interaction()->editElement(input));
    ASSERT_GE(score()->brackets(0).size(), 2u);
    EXPECT_EQ(score()->brackets(0).at(1)->column(), 1u);
    EXPECT_EQ(m_notation->undoStack()->undoRedoActionCount(), actionsBefore + 1);
    EXPECT_FALSE(score()->undoStack()->hasActiveTransaction());

    m_notation->undoStack()->undo(nullptr);
    ASSERT_GE(score()->brackets(0).size(), 1u);
    EXPECT_EQ(score()->brackets(0).at(0)->column(), 0u);
}

TEST_F(Notation_NotationInteractionTests, EndEditText_NotEditing_DoesNothing)
{
    int editingElementChanged = 0;
    int textEditingChanged = 0;
    int textEditingEnded = 0;
    async::Asyncable receiver;
    m_notation->interaction()->isEditingElementChanged().onNotify(&receiver, [&editingElementChanged]() { ++editingElementChanged; });
    m_notation->interaction()->textEditingChanged().onNotify(&receiver, [&textEditingChanged]() { ++textEditingChanged; });
    m_notation->interaction()->textEditingEnded().onReceive(&receiver, [&textEditingEnded](TextBase*) { ++textEditingEnded; });

    m_notation->interaction()->endEditText();

    EXPECT_EQ(editingElementChanged, 0);
    EXPECT_EQ(textEditingChanged, 0);
    EXPECT_EQ(textEditingEnded, 0);
    EXPECT_FALSE(m_notation->interaction()->isTextEditingStarted());
}

TEST_F(Notation_NotationInteractionTests, EndEditText_AfterStart_StopsEditingAndNotifies)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    int editingElementChanged = 0;
    int textEditingChanged = 0;
    TextBase* endedText = nullptr;
    async::Asyncable receiver;
    m_notation->interaction()->isEditingElementChanged().onNotify(&receiver, [&editingElementChanged]() { ++editingElementChanged; });
    m_notation->interaction()->textEditingChanged().onNotify(&receiver, [&textEditingChanged]() { ++textEditingChanged; });
    m_notation->interaction()->textEditingEnded().onReceive(&receiver, [&endedText](TextBase* ended) { endedText = ended; });

    m_notation->interaction()->endEditText();

    EXPECT_FALSE(m_notation->interaction()->isTextEditingStarted());
    ASSERT_TRUE(text->cursor());
    EXPECT_FALSE(text->cursor()->editing());
    EXPECT_EQ(endedText, text);
    EXPECT_EQ(editingElementChanged, 1);
    EXPECT_EQ(textEditingChanged, 1);
}

TEST_F(Notation_NotationInteractionTests, EndEditText_FlushesPendingSelectionChanged)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());
    score()->setSelectionChanged(true);

    int selectionChanged = 0;
    async::Asyncable receiver;
    m_notation->interaction()->selectionChanged().onNotify(&receiver, [&selectionChanged]() { ++selectionChanged; });

    m_notation->interaction()->endEditText();

    EXPECT_EQ(selectionChanged, 1);
    EXPECT_FALSE(score()->selectionChanged());
    EXPECT_FALSE(m_notation->interaction()->isTextEditingStarted());
}

TEST_F(Notation_NotationInteractionTests, EndEditText_EmptyStaffText_RemovesTextFromScore)
{
    Segment* segment = score()->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    StaffText* text = makeStaffText();
    ASSERT_TRUE(text);
    ASSERT_NE(std::find(segment->annotations().begin(), segment->annotations().end(), text), segment->annotations().end());
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    EditKeyInput end;
    end.key = Key_End;
    ASSERT_TRUE(m_notation->interaction()->editElement(end));

    EditKeyInput backspace;
    backspace.key = Key_Backspace;
    backspace.modifiers = ControlModifier;
    ASSERT_TRUE(m_notation->interaction()->editElement(backspace));
    ASSERT_EQ(text->plainText(), u"");

    m_notation->interaction()->endEditText();

    EXPECT_FALSE(m_notation->interaction()->isTextEditingStarted());
    EXPECT_FALSE(m_notation->interaction()->isEditingElement());
    EXPECT_EQ(std::find(segment->annotations().begin(), segment->annotations().end(), text), segment->annotations().end());
}

TEST_F(Notation_NotationInteractionTests, EndEditElement_WhileNoteIsBeingEdited_StopsEditingAndNotifiesOnce)
{
    m_notation->interaction()->startEditElement(firstNote());
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());

    int editingElementChanged = 0;
    async::Asyncable receiver;
    m_notation->interaction()->isEditingElementChanged().onNotify(&receiver, [&editingElementChanged]() { ++editingElementChanged; });

    m_notation->interaction()->endEditElement();

    EXPECT_FALSE(m_notation->interaction()->isEditingElement());
    EXPECT_EQ(editingElementChanged, 1);
}

TEST_F(Notation_NotationInteractionTests, EndEditElement_WhileTextIsBeingEdited_EndsTextEditingAndNotifiesOnce)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    int textEditingChanged = 0;
    TextBase* endedText = nullptr;
    async::Asyncable receiver;
    m_notation->interaction()->textEditingChanged().onNotify(&receiver, [&textEditingChanged]() { ++textEditingChanged; });
    m_notation->interaction()->textEditingEnded().onReceive(&receiver, [&endedText](TextBase* ended) { endedText = ended; });

    m_notation->interaction()->endEditElement();

    EXPECT_FALSE(m_notation->interaction()->isTextEditingStarted());
    EXPECT_EQ(endedText, text);
    EXPECT_EQ(textEditingChanged, 1);
}

TEST_F(Notation_NotationInteractionTests, Select_NoteWhileTextIsBeingEdited_EndsTextEditing)
{
    StaffText* text = makeStaffText();
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    TextBase* endedText = nullptr;
    async::Asyncable receiver;
    m_notation->interaction()->textEditingEnded().onReceive(&receiver, [&endedText](TextBase* ended) { endedText = ended; });

    Note* note = firstNote();
    ASSERT_TRUE(note);
    // Put the note in the selection directly, bypassing the interaction, so that
    // selecting it again below can only end the text editing through
    // needEndTextEditing, not through the element-editing fallback.
    score()->select(note);
    ASSERT_EQ(m_notation->interaction()->selection()->element(), note);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());

    m_notation->interaction()->select({ note }, SelectType::SINGLE);

    EXPECT_FALSE(m_notation->interaction()->isTextEditingStarted());
    EXPECT_EQ(endedText, text);
    EXPECT_EQ(m_notation->interaction()->selection()->element(), note);
}

TEST_F(Notation_NotationInteractionTests, DeleteSelection_EditedText_ClearsTextAndElementEditing)
{
    Segment* segment = score()->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    StaffText* text = makeStaffText();
    ASSERT_TRUE(text);
    ASSERT_NE(std::find(segment->annotations().begin(), segment->annotations().end(), text), segment->annotations().end());
    m_notation->interaction()->startEditText(text);
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());
    ASSERT_EQ(m_notation->interaction()->selection()->element(), text);

    text->cursor()->endEdit();
    ASSERT_FALSE(m_notation->interaction()->isTextEditingStarted());
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());

    m_notation->interaction()->deleteSelection();

    EXPECT_FALSE(m_notation->interaction()->isTextEditingStarted());
    EXPECT_FALSE(m_notation->interaction()->isEditingElement());
    EXPECT_EQ(std::find(segment->annotations().begin(), segment->annotations().end(), text), segment->annotations().end());
}
