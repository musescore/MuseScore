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

#include "engraving/dom/chord.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/note.h"
#include "engraving/dom/page.h"
#include "engraving/dom/dummyparent.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/segment.h"

#include "notation/inotationinteraction.h"
#include "notation/inotationpainting.h"
#include "notation/inotationselection.h"
#include "notation/inotationstyle.h"
#include "notation/inotationundostack.h"
#include "notation/internal/masternotation.h"
#include "notation/internal/notation.h"
#include "notation/inotationparts.h"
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

//! NOTE Image capture (#25410) review candidates. Each test asserts the expected behaviour.

//! NOTE Lets a test swap the score under a live interaction, as resetting a part does
class ReinitableNotation : public Notation
{
public:
    using Notation::Notation;
    using Notation::setScore;
};

class Notation_NotationInteractionCaptureTests : public Notation_NotationInteractionTests, public async::Asyncable
{
protected:
    INotationInteractionPtr interaction() const
    {
        return m_notation->interaction();
    }

    static RectF canvasRect(const EngravingItem* item)
    {
        return item->canvasBoundingRect();
    }

    std::vector<Note*> allNotes() const
    {
        std::vector<Note*> notes;
        for (Segment* s = score()->firstSegment(SegmentType::ChordRest); s; s = s->next1(SegmentType::ChordRest)) {
            for (track_idx_t track = 0; track < score()->ntracks(); ++track) {
                EngravingItem* e = s->element(track);
                if (e && e->isChord()) {
                    notes.push_back(toChord(e)->upNote());
                }
            }
        }
        return notes;
    }

    Dynamic* firstDynamic() const
    {
        for (Segment* s = score()->firstSegment(SegmentType::ChordRest); s; s = s->next1(SegmentType::ChordRest)) {
            for (EngravingItem* a : s->annotations()) {
                if (a->isDynamic()) {
                    return toDynamic(a);
                }
            }
        }
        return nullptr;
    }

    //! The same calls as NotationSceneInputController makes for a Shift+drag over empty space and its release
    void shiftDrag(const PointF& from, const PointF& to)
    {
        if (!interaction()->isDragStarted()) {
            interaction()->startDrag({}, PointF(), [](const EngravingItem*) { return false; }, ShiftModifier);
        }
        interaction()->drag(from, to, DragMode::BothXY, ShiftModifier);
        if (interaction()->isDragStarted()) {
            interaction()->endDrag();
        }
    }

    //! The same calls as NotationSceneInputController makes for dragging a movable element
    void dragElement(EngravingItem* element, const PointF& delta)
    {
        const PointF from = canvasRect(element).center();
        interaction()->select({ element }, SelectType::SINGLE);
        if (!interaction()->isDragStarted()) {
            interaction()->startDrag({ element }, element->offset(),
                                     [](const EngravingItem* e) { return e && e->isMovable(); }, NoModifier);
        }
        interaction()->drag(from, from + delta, DragMode::BothXY, NoModifier);
        if (interaction()->isDragStarted()) {
            interaction()->endDrag();
        }
    }

    void captureAround(const EngravingItem* item)
    {
        const RectF r = canvasRect(item).adjusted(-10, -10, 10, 10);
        shiftDrag(r.topLeft(), r.bottomRight());
    }

    //! Captures around the last note, then moves it away with a system break before it
    void captureAndMoveTheMusic()
    {
        //! NOTE A change and its undo first, so that the capture is taken on a layout that a later undo restores exactly
        addSystemBreak();
        m_notation->undoStack()->undo(nullptr);
        async::processMessages();

        interaction()->setImageCaptureMode(true);
        captureAround(allNotes().back());
        ASSERT_FALSE(interaction()->captureBounds().isEmpty());
        m_noteBeforeMove = canvasRect(allNotes().back());

        addSystemBreak();
        ASSERT_NE(canvasRect(allNotes().back()), m_noteBeforeMove);
        ASSERT_TRUE(interaction()->captureBounds().isEmpty());
    }

    void addSystemBreak()
    {
        selectFirstMeasure();
        interaction()->toggleLayoutBreak(LayoutBreakType::LINE);
        async::processMessages();
    }

    void undo()
    {
        m_notation->undoStack()->undo(nullptr);
        async::processMessages();
        ASSERT_EQ(canvasRect(allNotes().back()), m_noteBeforeMove);
    }

    RectF m_noteBeforeMove;
};

TEST_F(Notation_NotationInteractionCaptureTests, Control_DragDynamicWithoutCapture_MovesIt)
{
    Dynamic* dynamic = firstDynamic();
    ASSERT_TRUE(dynamic);
    const PointF before = dynamic->offset();

    dragElement(dynamic, PointF(40, 40));

    EXPECT_NE(dynamic->offset(), before);
}

TEST_F(Notation_NotationInteractionCaptureTests, KeptLasso_IsNotReportedAsDragInProgress)
{
    interaction()->setImageCaptureMode(true);
    captureAround(allNotes().front());
    ASSERT_FALSE(interaction()->captureBounds().isEmpty());

    EXPECT_FALSE(interaction()->isDragStarted());
}

TEST_F(Notation_NotationInteractionCaptureTests, KeptLasso_DynamicCanStillBeDragged)
{
    Dynamic* dynamic = firstDynamic();
    ASSERT_TRUE(dynamic);
    interaction()->setImageCaptureMode(true);
    captureAround(allNotes().front());
    const RectF captured = interaction()->captureBounds();
    const PointF before = dynamic->offset();

    dragElement(dynamic, PointF(40, 40));

    EXPECT_NE(dynamic->offset(), before);
    EXPECT_EQ(interaction()->captureBounds(), captured);
}

TEST_F(Notation_NotationInteractionCaptureTests, KeptLasso_EscRemovesTheRectangle)
{
    interaction()->setImageCaptureMode(true);
    captureAround(allNotes().front());

    interaction()->clearSelection();

    EXPECT_TRUE(interaction()->captureBounds().isEmpty());
    EXPECT_FALSE(interaction()->isDragStarted());
}

TEST_F(Notation_NotationInteractionCaptureTests, KeptLasso_ReleaseAfterCtrlClick_KeepsListSelection)
{
    std::vector<Note*> notes = allNotes();
    ASSERT_GE(notes.size(), 3u);
    interaction()->setImageCaptureMode(true);
    captureAround(notes.front());

    interaction()->select({ notes.front() }, SelectType::SINGLE);
    interaction()->select({ notes.back() }, SelectType::ADD);
    ASSERT_EQ(interaction()->selection()->elements().size(), 2u);

    //! [WHEN] The mouse is released (NotationSceneInputController::mouseReleaseEvent)
    if (interaction()->isDragStarted()) {
        interaction()->endDrag();
    }

    EXPECT_FALSE(interaction()->selection()->isRange());
    EXPECT_EQ(interaction()->selection()->elements().size(), 2u);

    //! [WHEN] Delete
    const size_t before = allNotes().size();
    interaction()->deleteSelection();
    EXPECT_EQ(allNotes().size(), before - 2);
}

TEST_F(Notation_NotationInteractionCaptureTests, DisableCapture_DoesNotTouchTheSelection)
{
    std::vector<Note*> notes = allNotes();
    //! [GIVEN] An old Shift+drag has left an empty lasso object
    captureAround(notes.front());
    interaction()->setImageCaptureMode(true);
    interaction()->select({ notes.front() }, SelectType::SINGLE);
    interaction()->select({ notes.back() }, SelectType::ADD);

    interaction()->setImageCaptureMode(false);

    EXPECT_FALSE(interaction()->selection()->isRange());
    EXPECT_EQ(interaction()->selection()->elements().size(), 2u);
}

TEST_F(Notation_NotationInteractionCaptureTests, DisableCapture_AsksTheViewToRepaint)
{
    interaction()->setImageCaptureMode(true);
    captureAround(allNotes().front());

    int notationChanges = 0;
    int selectionChanges = 0;
    m_notation->notationChanged().onReceive(this, [&notationChanges](const RectF&) { ++notationChanges; });
    interaction()->selectionChanged().onNotify(this, [&selectionChanges]() { ++selectionChanges; });

    interaction()->setImageCaptureMode(false);
    async::processMessages();

    EXPECT_TRUE(interaction()->captureBounds().isEmpty());
    EXPECT_GT(notationChanges + selectionChanges, 0);
}

TEST_F(Notation_NotationInteractionCaptureTests, ClearImageCapture_InCaptureMode_ClearsTheRectangle)
{
    interaction()->setImageCaptureMode(true);
    captureAround(allNotes().front());

    interaction()->clearImageCapture();

    EXPECT_TRUE(interaction()->captureBounds().isEmpty());
}

TEST_F(Notation_NotationInteractionCaptureTests, LayoutChange_CaptureStillCoversTheSameMusic)
{
    Note* note = allNotes().front();
    interaction()->setImageCaptureMode(true);
    captureAround(note);
    ASSERT_TRUE(interaction()->captureBounds().intersects(canvasRect(note)));

    //! [WHEN] Measures are inserted before the captured one
    const RectF noteBefore = canvasRect(note);
    interaction()->addBoxes(BoxType::Measure, 8, AddBoxesTarget::AtStartOfScore);
    async::processMessages();
    ASSERT_FALSE(canvasRect(note).intersects(noteBefore.adjusted(-10, -10, 10, 10)))
        << "the note did not move: measures=" << score()->nmeasures() << " x " << noteBefore.x() << " -> " << canvasRect(note).x();

    //! [THEN] The rectangle follows the captured note, or is dropped
    const RectF bounds = interaction()->captureBounds();
    EXPECT_TRUE(bounds.isEmpty() || bounds.intersects(canvasRect(note)))
        << "rect x=" << bounds.x() << " y=" << bounds.y() << " w=" << bounds.width() << " h=" << bounds.height()
        << "; note x=" << canvasRect(note).x() << " y=" << canvasRect(note).y();
}

TEST_F(Notation_NotationInteractionCaptureTests, ContinuousView_CaptureStillCoversTheSameMusic)
{
    Note* note = allNotes().back();
    interaction()->setImageCaptureMode(true);
    captureAround(note);
    const RectF captured = interaction()->captureBounds();
    const RectF noteBefore = canvasRect(note);
    ASSERT_TRUE(captured.intersects(noteBefore));

    //! [WHEN] Switching to continuous view
    m_notation->painting()->setViewMode(ViewMode::LINE);
    async::processMessages();

    //! [THEN] The rectangle follows the captured note, or is dropped
    const RectF bounds = interaction()->captureBounds();
    EXPECT_TRUE(bounds.isEmpty() || bounds.intersects(canvasRect(note)));
}

TEST_F(Notation_NotationInteractionCaptureTests, StaffSizeChange_CaptureStillCoversTheSameMusic)
{
    Note* note = allNotes().back();
    interaction()->setImageCaptureMode(true);
    captureAround(note);
    const RectF noteBefore = canvasRect(note);
    ASSERT_TRUE(interaction()->captureBounds().intersects(noteBefore));

    //! [WHEN] The staff size (Format > Style > Page) is changed
    m_notation->style()->setStyleValue(StyleId::spatium, score()->style().styleD(Sid::spatium) * 2);
    async::processMessages();

    //! [THEN] The rectangle follows the captured note, or is dropped
    const RectF bounds = interaction()->captureBounds();
    EXPECT_TRUE(bounds.isEmpty() || bounds.intersects(canvasRect(note)));
}

TEST_F(Notation_NotationInteractionCaptureTests, SystemBreak_CaptureStillCoversTheSameMusic)
{
    Note* note = allNotes().back();
    interaction()->setImageCaptureMode(true);
    captureAround(note);
    const RectF noteBefore = canvasRect(note);
    ASSERT_TRUE(interaction()->captureBounds().intersects(noteBefore));

    //! [WHEN] A system break is added before the captured note (a partial relayout)
    selectFirstMeasure();
    interaction()->toggleLayoutBreak(LayoutBreakType::LINE);
    async::processMessages();
    ASSERT_FALSE(canvasRect(note).intersects(noteBefore.adjusted(-10, -10, 10, 10)));

    //! [THEN] The rectangle follows the captured note, or is dropped
    const RectF bounds = interaction()->captureBounds();
    EXPECT_TRUE(bounds.isEmpty() || bounds.intersects(canvasRect(note)));
}

TEST_F(Notation_NotationInteractionCaptureTests, StaleCapture_UndoDoesNotBringItBack)
{
    captureAndMoveTheMusic();

    undo();

    EXPECT_TRUE(interaction()->captureBounds().isEmpty());
}

TEST_F(Notation_NotationInteractionCaptureTests, StaleCapture_EscRemovesItForGood)
{
    captureAndMoveTheMusic();

    interaction()->clearSelection();
    undo();

    EXPECT_TRUE(interaction()->captureBounds().isEmpty());
}

TEST_F(Notation_NotationInteractionCaptureTests, StaleCapture_TurningCaptureOffRemovesItForGood)
{
    captureAndMoveTheMusic();

    interaction()->setImageCaptureMode(false);
    undo();

    EXPECT_TRUE(interaction()->captureBounds().isEmpty());
}

TEST_F(Notation_NotationInteractionCaptureTests, CaptureWithNoMeasure_GoesStaleWithItsPage)
{
    //! [GIVEN] A second page, and a capture in its bottom margin, where there is no measure
    selectFirstMeasure();
    interaction()->toggleLayoutBreak(LayoutBreakType::PAGE);
    async::processMessages();
    ASSERT_EQ(score()->pages().size(), 2u);

    const RectF page = score()->pages().back()->canvasBoundingRect();
    const RectF corner(page.x() + 2, page.bottom() - 22, 20, 20);
    for (const MeasureBase* m = score()->first(); m; m = m->next()) {
        ASSERT_FALSE(m->canvasBoundingRect().intersects(corner));
    }
    interaction()->setImageCaptureMode(true);
    shiftDrag(corner.topLeft(), corner.bottomRight());
    ASSERT_FALSE(interaction()->captureBounds().isEmpty());

    //! [WHEN] The page disappears
    m_notation->undoStack()->undo(nullptr);
    async::processMessages();
    ASSERT_EQ(score()->pages().size(), 1u);

    //! [THEN] The capture is dropped
    EXPECT_TRUE(interaction()->captureBounds().isEmpty());
}

TEST_F(Notation_NotationInteractionCaptureTests, CaptureOutsideEveryPage_IsNotKept)
{
    const RectF page = score()->pages().back()->canvasBoundingRect();
    interaction()->setImageCaptureMode(true);

    shiftDrag(page.bottomRight() + PointF(1000, 1000), page.bottomRight() + PointF(1100, 1100));

    EXPECT_TRUE(interaction()->captureBounds().isEmpty());
}

//! NOTE Checking the capture walks all measures, so it is done when the score reports a change, not on each paint
TEST_F(Notation_NotationInteractionCaptureTests, CaptureBounds_IsCheckedWhenTheScoreReportsAChange)
{
    interaction()->setImageCaptureMode(true);
    captureAround(allNotes().back());
    const RectF captured = interaction()->captureBounds();
    ASSERT_FALSE(captured.isEmpty());

    //! [WHEN] The measures move, and nothing is notified
    for (MeasureBase* m = score()->first(); m; m = m->next()) {
        m->mutldata()->moveY(100);
    }

    //! [THEN] Reading the bounds does not look at the layout
    EXPECT_EQ(interaction()->captureBounds(), captured);
}

TEST_F(Notation_NotationInteractionCaptureTests, ScoreReinit_CaptureBelongsToTheNewScore)
{
    std::unique_ptr<MasterScore> newScore(ScoreRW::readScore(TEST_SCORE_PATH));
    auto notation = std::make_shared<ReinitableNotation>(nullptr, m_iocCtx, score());

    auto capture = [&notation](const Score* s) {
        const RectF r = s->firstMeasure()->canvasBoundingRect().adjusted(-10, -10, 10, 10);
        INotationInteractionPtr interaction = notation->interaction();
        interaction->startDrag({}, PointF(), [](const EngravingItem*) { return false; }, ShiftModifier);
        interaction->drag(r.topLeft(), r.bottomRight(), DragMode::BothXY, ShiftModifier);
        interaction->endDrag();
    };

    auto hasLasso = [](const Score* s) {
        for (const EngravingObject* child : s->children()) {
            if (child->type() == ElementType::LASSO) {
                return true;
            }
        }
        return false;
    };

    notation->interaction()->setImageCaptureMode(true);
    capture(score());
    ASSERT_TRUE(hasLasso(score()));

    //! [WHEN] The score of the live interaction is replaced, and a new region is captured
    //! NOTE NotationParts asserts on a second scoreInited, which has nothing to do with the capture
    dynamic_cast<async::Asyncable*>(notation->parts().get())->async_disconnectAll();
    notation->setScore(newScore.get());
    EXPECT_TRUE(notation->interaction()->captureBounds().isEmpty());
    capture(newScore.get());

    //! [THEN] Nothing of the old score is used for it
    EXPECT_TRUE(hasLasso(newScore.get()));

    notation.reset();
}

TEST_F(Notation_NotationInteractionCaptureTests, Reopen_CaptureOnAMovedLayoutIsDropped)
{
    //! [GIVEN] A capture in a notation that is then closed
    auto master = std::make_shared<MasterNotation>(nullptr, m_iocCtx);
    m_notation->setIsOpen(true);
    interaction()->setImageCaptureMode(true);
    captureAround(allNotes().back());
    //! NOTE Delivers the notifications of the capture, so that they don't check it after the reopening
    async::processMessages();
    ASSERT_FALSE(interaction()->captureBounds().isEmpty());
    const RectF noteBefore = canvasRect(allNotes().back());
    m_notation->setIsOpen(false);

    muse::async::Asyncable listener;
    bool notified = false;
    m_notation->notationChanged().onReceive(&listener, [&notified](const RectF&) {
        notified = true;
    });

    //! [WHEN] The page layout changes while it is closed, and it is reopened
    score()->style().set(Sid::pageOddTopMargin, score()->style().styleD(Sid::pageOddTopMargin) + 1.0);
    score()->style().set(Sid::pageEvenTopMargin, score()->style().styleD(Sid::pageEvenTopMargin) + 1.0);
    master->setExcerptIsOpen(m_notation, true);
    async::processMessages();
    ASSERT_NE(canvasRect(allNotes().back()), noteBefore);

    //! [THEN] The region no longer covers the same music, and the listeners (the export panel) are told
    EXPECT_TRUE(notified);
    EXPECT_TRUE(interaction()->captureBounds().isEmpty());
}

TEST_F(Notation_NotationInteractionCaptureTests, StaleCapture_IsReported)
{
    interaction()->setImageCaptureMode(true);
    captureAround(allNotes().back());
    async::processMessages();

    int notationChanges = 0;
    m_notation->notationChanged().onReceive(this, [&notationChanges](const RectF&) { ++notationChanges; });

    //! [WHEN] An edit moves the captured music
    addSystemBreak();

    //! [THEN] The listeners hear about it, to disable Export
    EXPECT_TRUE(interaction()->captureBounds().isEmpty());
    EXPECT_GT(notationChanges, 0);
}
