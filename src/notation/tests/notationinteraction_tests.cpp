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

#include "engraving/dom/box.h"
#include "engraving/dom/dummyparent.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/spanner.h"
#include "engraving/editing/editdata.h"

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

TEST_F(Notation_NotationInteractionTests, EditElement_VerticalFrameSelected_TabDoesNotConsumeNavigation)
{
    //! [GIVEN] A vertical frame (1 grip) is added and selected, entering grip edit mode
    m_notation->interaction()->addBoxes(BoxType::Vertical, 1, AddBoxesTarget::AtStartOfScore);
    MeasureBase* firstMb = score()->first();
    ASSERT_TRUE(firstMb && firstMb->isVBox());
    ASSERT_EQ(firstMb->gripsCount(), 1);

    m_notation->interaction()->selectAndStartEditIfNeeded(firstMb);
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());
    ASSERT_TRUE(m_notation->interaction()->isGripEditStarted());

    //! [WHEN/THEN] Tab and Shift+Tab are not consumed by single-grip edit mode
    EditKeyInput tabInput;
    tabInput.key = Key_Tab;
    tabInput.modifiers = mu::notation::NoModifier;
    EXPECT_FALSE(m_notation->interaction()->isEditAllowed(tabInput));
    EXPECT_FALSE(m_notation->interaction()->editElement(tabInput));

    EditKeyInput backtabInput;
    backtabInput.key = Key_Backtab;
    backtabInput.modifiers = mu::notation::ShiftModifier;
    EXPECT_FALSE(m_notation->interaction()->isEditAllowed(backtabInput));
    EXPECT_FALSE(m_notation->interaction()->editElement(backtabInput));

    EditKeyInput ctrlTabInput;
    ctrlTabInput.key = Key_Tab;
    ctrlTabInput.modifiers = mu::notation::ControlModifier;
    EXPECT_FALSE(m_notation->interaction()->isEditAllowed(ctrlTabInput));
    EXPECT_FALSE(m_notation->interaction()->editElement(ctrlTabInput));
}

TEST_F(Notation_NotationInteractionTests, EditElement_HorizontalFrameSelected_TabDoesNotConsumeNavigation)
{
    //! [GIVEN] A horizontal frame (1 grip) is added and selected, entering grip edit mode
    m_notation->interaction()->addBoxes(BoxType::Horizontal, 1, AddBoxesTarget::AtStartOfScore);
    MeasureBase* firstMb = score()->first();
    ASSERT_TRUE(firstMb && firstMb->isHBox());
    ASSERT_EQ(firstMb->gripsCount(), 1);

    m_notation->interaction()->selectAndStartEditIfNeeded(firstMb);
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());
    ASSERT_TRUE(m_notation->interaction()->isGripEditStarted());

    //! [WHEN/THEN] Tab and Shift+Tab are not consumed by single-grip edit mode
    EditKeyInput tabInput;
    tabInput.key = Key_Tab;
    tabInput.modifiers = mu::notation::NoModifier;
    EXPECT_FALSE(m_notation->interaction()->isEditAllowed(tabInput));
    EXPECT_FALSE(m_notation->interaction()->editElement(tabInput));

    EditKeyInput backtabInput;
    backtabInput.key = Key_Backtab;
    backtabInput.modifiers = mu::notation::ShiftModifier;
    EXPECT_FALSE(m_notation->interaction()->isEditAllowed(backtabInput));
    EXPECT_FALSE(m_notation->interaction()->editElement(backtabInput));
}

TEST_F(Notation_NotationInteractionTests, EditElement_MultiGripElementSelected_TabCyclesGripsUnlessModified)
{
    //! [GIVEN] A multi-grip LineSegment (hairpin segment) is selected and in grip edit mode at Grip::END
    EngravingItem* segment = nullptr;
    for (const auto& pair : score()->spanner()) {
        Spanner* spanner = pair.second;
        if (spanner && !spanner->spannerSegments().empty()
            && spanner->frontSegment()->isLineSegment() && spanner->frontSegment()->gripsCount() > 1) {
            segment = spanner->frontSegment();
            break;
        }
    }
    ASSERT_NE(segment, nullptr);
    ASSERT_GT(segment->gripsCount(), 1);

    m_notation->interaction()->selectAndStartEditIfNeeded(segment);
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());
    ASSERT_TRUE(m_notation->interaction()->isGripEditStarted());
    m_notation->interaction()->startEditGrip(segment, Grip::END);
    ASSERT_TRUE(m_notation->interaction()->isStartEndGripSelected());

    //! [WHEN/THEN] Shift+Right remains allowed for line anchor editing
    EditKeyInput shiftRightInput;
    shiftRightInput.key = Key_Right;
    shiftRightInput.modifiers = mu::notation::ShiftModifier;
    EXPECT_TRUE(m_notation->interaction()->isEditAllowed(shiftRightInput));

    //! [WHEN/THEN] Plain Tab cycles forward from Grip::END to Grip::MIDDLE
    EditKeyInput tabInput;
    tabInput.key = Key_Tab;
    tabInput.modifiers = mu::notation::NoModifier;
    EXPECT_TRUE(m_notation->interaction()->isEditAllowed(tabInput));
    EXPECT_TRUE(m_notation->interaction()->editElement(tabInput));
    EXPECT_FALSE(m_notation->interaction()->isStartEndGripSelected());

    //! [WHEN/THEN] Ctrl+Tab, Ctrl+Shift+Tab, and Meta+Shift+Tab are not consumed and leave the active grip unchanged
    EditKeyInput ctrlTabInput;
    ctrlTabInput.key = Key_Tab;
    ctrlTabInput.modifiers = mu::notation::ControlModifier;
    EXPECT_FALSE(m_notation->interaction()->isEditAllowed(ctrlTabInput));
    EXPECT_FALSE(m_notation->interaction()->editElement(ctrlTabInput));
    EXPECT_FALSE(m_notation->interaction()->isStartEndGripSelected());

    EditKeyInput ctrlShiftBacktabInput;
    ctrlShiftBacktabInput.key = Key_Backtab;
    ctrlShiftBacktabInput.modifiers = mu::notation::ControlModifier | mu::notation::ShiftModifier;
    EXPECT_FALSE(m_notation->interaction()->isEditAllowed(ctrlShiftBacktabInput));
    EXPECT_FALSE(m_notation->interaction()->editElement(ctrlShiftBacktabInput));
    EXPECT_FALSE(m_notation->interaction()->isStartEndGripSelected());

    EditKeyInput ctrlShiftTabInput;
    ctrlShiftTabInput.key = Key_Tab;
    ctrlShiftTabInput.modifiers = mu::notation::ControlModifier | mu::notation::ShiftModifier;
    EXPECT_FALSE(m_notation->interaction()->isEditAllowed(ctrlShiftTabInput));
    EXPECT_FALSE(m_notation->interaction()->editElement(ctrlShiftTabInput));
    EXPECT_FALSE(m_notation->interaction()->isStartEndGripSelected());

    EditKeyInput metaShiftBacktabInput;
    metaShiftBacktabInput.key = Key_Backtab;
    metaShiftBacktabInput.modifiers = mu::notation::MetaModifier | mu::notation::ShiftModifier;
    EXPECT_FALSE(m_notation->interaction()->isEditAllowed(metaShiftBacktabInput));
    EXPECT_FALSE(m_notation->interaction()->editElement(metaShiftBacktabInput));
    EXPECT_FALSE(m_notation->interaction()->isStartEndGripSelected());

    //! [WHEN/THEN] Plain Shift+Tab cycles backward from Grip::MIDDLE back to Grip::END
    EditKeyInput backtabInput;
    backtabInput.key = Key_Backtab;
    backtabInput.modifiers = mu::notation::ShiftModifier;
    EXPECT_TRUE(m_notation->interaction()->isEditAllowed(backtabInput));
    EXPECT_TRUE(m_notation->interaction()->editElement(backtabInput));
    EXPECT_TRUE(m_notation->interaction()->isStartEndGripSelected());
}
