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

#include <algorithm>

#include "async/asyncable.h"
#include "async/processevents.h"
#include "modularity/ioc.h"

#include "notation/tests/mocks/clipboardmock.h"

#include "engraving/tests/utils/scorerw.h"

#include "engraving/dom/chord.h"
#include "engraving/dom/dummyparent.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/box.h"
#include "engraving/dom/text.h"
#include "engraving/editing/transaction/transaction.h"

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

TEST_F(Notation_NotationInteractionTests, CopySelection_ListMadeFromARange_CopiesAsAHandMadeList)
{
    //! [GIVEN] A pitch change turned the selected measure into a list of notes
    selectFirstMeasure();
    m_notation->interaction()->movePitch(MoveDirection::Up, PitchMode::CHROMATIC);
    const INotationSelectionPtr selection = m_notation->interaction()->selection();
    ASSERT_FALSE(selection->isRange());
    ASSERT_GT(selection->elements().size(), 1u);
    const std::vector<EngravingItem*> elements = selection->elements();

    std::vector<MimeData> copied;
    EXPECT_CALL(*m_clipboard, setMimeData(_)).Times(2).WillRepeatedly(Invoke([&copied](const mu::engraving::IMimeData& data) {
        MimeData mimeData;
        for (const std::string& format : data.formats()) {
            mimeData.setData(format, data.data(format));
        }
        copied.push_back(mimeData);
    }));

    //! [WHEN] Copying it, then copying the same elements selected by hand
    m_notation->interaction()->copySelection();

    m_notation->interaction()->clearSelection();
    m_notation->interaction()->select(elements, SelectType::ADD);
    ASSERT_FALSE(score()->selection().canRevertToRange());
    ASSERT_EQ(selection->elements(), elements);
    m_notation->interaction()->copySelection();

    //! [THEN] The clipboard gets the same data
    ASSERT_EQ(copied.size(), 2u);
    ASSERT_TRUE(copied.at(0).hasFormat(mimeSymbolListFormat));
    ASSERT_TRUE(copied.at(1).hasFormat(mimeSymbolListFormat));
    EXPECT_EQ(copied.at(0).data(mimeSymbolListFormat), copied.at(1).data(mimeSymbolListFormat));
}

TEST_F(Notation_NotationInteractionTests, RevertToRange_AfterEditingTextInTheRange_SelectsTheRange)
{
    //! [GIVEN] A staff text on the second beat of the first measure
    Segment* second = score()->firstMeasure()->first(SegmentType::ChordRest)->next(SegmentType::ChordRest);
    ASSERT_TRUE(second);
    StaffText* text = Factory::createStaffText(second);
    text->setTrack(0);
    text->setPlainText(u"text");
    score()->startCmd(TranslatableString::untranslatable("Notation interaction test - add text"));
    score()->undoAddElement(text);
    score()->endCmd();

    //! [GIVEN] A pitch change turned the selected measure into a list of notes
    selectFirstMeasure();
    m_notation->interaction()->movePitch(MoveDirection::Up, PitchMode::CHROMATIC);
    ASSERT_TRUE(m_notation->interaction()->canRevertToRange());

    //! [WHEN] Editing the text, which selects only it, and then reverting
    m_notation->interaction()->startEditText(text, PointF());
    ASSERT_TRUE(m_notation->interaction()->isTextEditingStarted());
    ASSERT_TRUE(m_notation->interaction()->revertToRange());

    //! [THEN] The range is the whole measure again
    EXPECT_EQ(score()->selection().tickStart(), Fraction(0, 1));
    EXPECT_EQ(score()->selection().tickEnd(), score()->firstMeasure()->endTick());
}

TEST_F(Notation_NotationInteractionTests, RevertToRange_RangeIsGone_NotifiesAboutTheSelection)
{
    //! [GIVEN] A list without chords or rests, with a range that does not exist
    Segment* barLine = score()->firstMeasure()->findSegment(SegmentType::EndBarLine, score()->firstMeasure()->endTick());
    ASSERT_TRUE(barLine);
    ASSERT_TRUE(barLine->element(0));
    m_notation->interaction()->select({ barLine->element(0) }, SelectType::SINGLE);
    score()->selection().setRevertRange(RangeSnapshot { Fraction(0, 1), Fraction(0, 1), 0, 1, std::nullopt });
    ASSERT_TRUE(m_notation->interaction()->canRevertToRange());

    async::Asyncable receiver;
    int notifications = 0;
    m_notation->interaction()->selectionChanged().onNotify(&receiver, [&notifications]() {
        ++notifications;
    });

    //! [WHEN] Restoring the range
    EXPECT_FALSE(m_notation->interaction()->revertToRange());

    //! [THEN] The range is forgotten, and that is notified
    EXPECT_FALSE(m_notation->interaction()->canRevertToRange());
    EXPECT_EQ(notifications, 1);
}

TEST_F(Notation_NotationInteractionTests, RevertToRange_WhileDragging_DoesNothing)
{
    //! [GIVEN] A list made from a range, and one of its notes is being dragged
    selectFirstMeasure();
    m_notation->interaction()->movePitch(MoveDirection::Up, PitchMode::CHROMATIC);
    ASSERT_TRUE(m_notation->interaction()->canRevertToRange());
    const std::vector<EngravingItem*> elements = m_notation->interaction()->selection()->elements();
    const auto note = std::find_if(elements.begin(), elements.end(), [](const EngravingItem* e) { return e->isNote(); });
    ASSERT_NE(note, elements.end());
    m_notation->interaction()->startDrag({ *note }, PointF(), [](const EngravingItem*) { return true; });
    ASSERT_TRUE(m_notation->interaction()->isDragStarted());

    //! [THEN] The range is not restored
    EXPECT_FALSE(m_notation->interaction()->revertToRange());
    EXPECT_TRUE(m_notation->interaction()->canRevertToRange());
}

//! An empty text is removed when its edit ends. The range a list selection came from has to survive that,
//! in the score and in a part
TEST_F(Notation_NotationInteractionTests, Select_OnlyListedElementAgain_NotifiesThatTheRangeCannotBeRestored)
{
    //! [GIVEN] One selected note, and a range which the list was made from
    Segment* segment = score()->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment && segment->element(0) && segment->element(0)->isChord());
    Note* note = toChord(segment->element(0))->upNote();
    ASSERT_TRUE(note);
    m_notation->interaction()->select({ note }, SelectType::SINGLE);
    ASSERT_TRUE(score()->selection().isList());
    score()->selection().setRevertRange(RangeSnapshot { Fraction(0, 1), score()->firstMeasure()->endTick(), 0, 1, std::nullopt });
    ASSERT_TRUE(m_notation->interaction()->canRevertToRange());

    async::Asyncable receiver;
    int notifications = 0;
    m_notation->interaction()->selectionChanged().onNotify(&receiver, [&notifications]() {
        ++notifications;
    });

    //! [WHEN] The same note is selected as the only one, which forgets the range
    m_notation->interaction()->select({ note }, SelectType::SINGLE);

    //! [THEN] The button which goes back to the range is told to hide
    EXPECT_FALSE(m_notation->interaction()->canRevertToRange());
    EXPECT_EQ(notifications, 1);
}

class Notation_NotationInteractionEmptyTextTests : public Notation_NotationInteractionTests, public ::testing::WithParamInterface<bool>
{
protected:
    void SetUp() override
    {
        Notation_NotationInteractionTests::SetUp();

        m_currentNotation = m_notation;
        m_currentScore = score();
        if (!GetParam()) {
            return;
        }

        Excerpt* excerpt = Excerpt::createExcerptsFromParts({ score()->parts().front() }, score()).front();
        score()->transactionManager()->transaction(TranslatableString::untranslatable("Notation interaction test - add part"),
                                                   [&](Transaction&) {
            score()->initAndAddExcerpt(excerpt, false);
        });
        ASSERT_EQ(score()->excerpts().size(), 1u);

        score()->doLayout();
        m_currentScore = excerpt->excerptScore();
        ASSERT_TRUE(m_currentScore);
        m_currentScore->doLayout();
        m_partNotation = std::make_shared<Notation>(nullptr, m_iocCtx, m_currentScore);
        m_currentNotation = m_partNotation;
    }

    void TearDown() override
    {
        m_currentNotation.reset();
        m_partNotation.reset();
        Notation_NotationInteractionTests::TearDown();
    }

    INotationInteractionPtr interaction() const
    {
        return m_currentNotation->interaction();
    }

    //! A pitch change turns the selected first measure into a list of notes, which remembers the measure
    void makeListFromFirstMeasure()
    {
        interaction()->select({ m_currentScore->firstMeasure() }, SelectType::SINGLE);
        ASSERT_TRUE(interaction()->selection()->isRange());

        interaction()->movePitch(MoveDirection::Up, PitchMode::CHROMATIC);
        ASSERT_FALSE(interaction()->selection()->isRange());
        ASSERT_GT(interaction()->selection()->elements().size(), 1u);
        ASSERT_TRUE(interaction()->canRevertToRange());
    }

    //! Adds a text with the given content to the second beat of the first measure
    StaffText* addText(const String& content)
    {
        Segment* second = m_currentScore->firstMeasure()->first(SegmentType::ChordRest)->next(SegmentType::ChordRest);
        EXPECT_TRUE(second);
        StaffText* text = Factory::createStaffText(second);
        text->setTrack(0);
        text->setPlainText(content);
        m_currentScore->startCmd(TranslatableString::untranslatable("Notation interaction test - add text"));
        m_currentScore->undoAddElement(text);
        m_currentScore->endCmd();
        return text;
    }

    ChordRest* firstChordRest() const
    {
        return toChordRest(m_currentScore->firstMeasure()->first(SegmentType::ChordRest)->element(0));
    }

    ChordRest* firstChordRestOfSecondMeasure() const
    {
        return toChordRest(m_currentScore->firstMeasure()->nextMeasure()->first(SegmentType::ChordRest)->element(0));
    }

    //! Leaves a new text empty, the way a click on an empty text style does
    void startEditingNewEmptyText()
    {
        //! NOTE A list of several elements has no context item, the text goes to the one which was hit last
        interaction()->setHitElementContext({ firstChordRest(), firstChordRest()->staff() });
        interaction()->addText(TextStyleType::STAFF);
        ASSERT_TRUE(interaction()->isTextEditingStarted());
        ASSERT_TRUE(interaction()->editedText());
        ASSERT_TRUE(interaction()->editedText()->empty());
        ASSERT_FALSE(interaction()->selection()->isRange());
        ASSERT_TRUE(interaction()->canRevertToRange());
    }

    //! Edits a text which exists, and deletes everything in it
    void startEditingTextEmptiedByUser()
    {
        StaffText* text = addText(u"text");
        ASSERT_TRUE(text);

        ASSERT_NO_FATAL_FAILURE(makeListFromFirstMeasure());
        interaction()->startEditText(text, PointF());
        ASSERT_TRUE(interaction()->isTextEditingStarted());
        ASSERT_EQ(interaction()->editedText(), text);
        ASSERT_TRUE(interaction()->canRevertToRange());

        text->selectAll();
        ASSERT_TRUE(text->deleteSelectedText());
        ASSERT_TRUE(text->empty());
        ASSERT_TRUE(interaction()->isTextEditingStarted());
        ASSERT_TRUE(interaction()->canRevertToRange());
    }

    void expectFirstMeasureIsSelected()
    {
        const INotationSelectionPtr selection = interaction()->selection();
        EXPECT_TRUE(selection->isRange());
        EXPECT_EQ(m_currentScore->selection().tickStart(), Fraction(0, 1));
        EXPECT_EQ(m_currentScore->selection().tickEnd(), m_currentScore->firstMeasure()->endTick());
        EXPECT_FALSE(interaction()->canRevertToRange());
    }

    struct SelectionState {
        bool isRange = false;
        bool canRevertToRange = false;
        Fraction tickStart;
        Fraction tickEnd;
        staff_idx_t staffStart = 0;
        staff_idx_t staffEnd = 0;
        std::vector<EngravingItem*> elements;

        bool operator==(const SelectionState& other) const
        {
            return isRange == other.isRange && canRevertToRange == other.canRevertToRange && tickStart == other.tickStart
                   && tickEnd == other.tickEnd && staffStart == other.staffStart && staffEnd == other.staffEnd
                   && elements == other.elements;
        }
    };

    SelectionState selectionState() const
    {
        const mu::engraving::Selection& selection = m_currentScore->selection();
        SelectionState state;
        state.isRange = selection.isRange();
        state.canRevertToRange = interaction()->canRevertToRange();
        if (state.isRange) {
            state.tickStart = selection.tickStart();
            state.tickEnd = selection.tickEnd();
            state.staffStart = selection.staffStart();
            state.staffEnd = selection.staffEnd();
        }
        state.elements = selection.elements();
        return state;
    }

    //! What the same click gives when there is no old range, and nothing is edited
    SelectionState selectionOfFreshClick(EngravingItem* item, SelectType type)
    {
        interaction()->clearSelection();
        interaction()->select({ item }, type);
        return selectionState();
    }

    INotationPtr m_currentNotation;
    std::shared_ptr<Notation> m_partNotation;
    Score* m_currentScore = nullptr;
};

TEST_P(Notation_NotationInteractionEmptyTextTests, BackToRange_NewTextLeftEmpty_SelectsTheRange)
{
    //! [GIVEN] A list made from a range, and a new text which is empty and being edited
    ASSERT_NO_FATAL_FAILURE(makeListFromFirstMeasure());
    ASSERT_NO_FATAL_FAILURE(startEditingNewEmptyText());

    //! [WHEN] Going back to the range
    EXPECT_TRUE(interaction()->revertToRange());

    //! [THEN] The empty text is gone, and the range is selected
    EXPECT_FALSE(interaction()->isTextEditingStarted());
    expectFirstMeasureIsSelected();
}

TEST_P(Notation_NotationInteractionEmptyTextTests, BackToRange_TextEmptiedByUser_SelectsTheRange)
{
    //! [GIVEN] A list made from a range, and a text in it which the user emptied while editing
    ASSERT_NO_FATAL_FAILURE(startEditingTextEmptiedByUser());

    //! [WHEN] Going back to the range
    EXPECT_TRUE(interaction()->revertToRange());

    //! [THEN] The text is gone, and the range is selected
    EXPECT_FALSE(interaction()->isTextEditingStarted());
    expectFirstMeasureIsSelected();
}

TEST_P(Notation_NotationInteractionEmptyTextTests, Escape_NewTextLeftEmpty_SelectsTheRange)
{
    //! [GIVEN] A list made from a range, and a new text which is empty and being edited
    ASSERT_NO_FATAL_FAILURE(makeListFromFirstMeasure());
    ASSERT_NO_FATAL_FAILURE(startEditingNewEmptyText());

    //! [WHEN] Escape ends the text edit, which is all it does while a text is edited
    interaction()->endEditElementRestoringRange();

    //! [THEN] The empty text is gone, and the range is selected
    EXPECT_FALSE(interaction()->isTextEditingStarted());
    expectFirstMeasureIsSelected();
}

TEST_P(Notation_NotationInteractionEmptyTextTests, Escape_TextEmptiedByUser_SelectsTheRange)
{
    //! [GIVEN] A list made from a range, and a text in it which the user emptied while editing
    ASSERT_NO_FATAL_FAILURE(startEditingTextEmptiedByUser());

    //! [WHEN] Escape ends the text edit, which is all it does while a text is edited
    interaction()->endEditElementRestoringRange();

    //! [THEN] The text is gone, and the range is selected
    EXPECT_FALSE(interaction()->isTextEditingStarted());
    expectFirstMeasureIsSelected();
}

TEST_P(Notation_NotationInteractionEmptyTextTests, Escape_TextWithOnlyFormattingLeft_SelectsTheRange)
{
    //! [GIVEN] A list made from a range, and a text in it which holds no characters, but still has formatting
    ASSERT_NO_FATAL_FAILURE(startEditingTextEmptiedByUser());
    TextBase* text = const_cast<TextBase*>(interaction()->editedText());
    text->setXmlText(u"<b></b>");
    ASSERT_FALSE(text->empty());
    ASSERT_TRUE(text->plainText().isEmpty());

    //! [WHEN] Escape ends the text edit
    interaction()->endEditElementRestoringRange();

    //! [THEN] The text is removed with the edit, and the range is selected
    EXPECT_FALSE(interaction()->isTextEditingStarted());
    expectFirstMeasureIsSelected();
}

TEST_P(Notation_NotationInteractionEmptyTextTests, EscapeThenSelectingAnother_LeavesNoRangeToGoBackTo)
{
    //! [GIVEN] A list made from a range, and an empty new text whose edit was ended by Escape
    ASSERT_NO_FATAL_FAILURE(makeListFromFirstMeasure());
    ASSERT_NO_FATAL_FAILURE(startEditingNewEmptyText());
    interaction()->endEditElementRestoringRange();
    ASSERT_NO_FATAL_FAILURE(expectFirstMeasureIsSelected());

    //! [WHEN] The user selects another element
    interaction()->select({ firstChordRest() }, SelectType::SINGLE);

    //! [THEN] The range is gone, and there is no range to go back to
    EXPECT_FALSE(interaction()->selection()->isRange());
    EXPECT_FALSE(interaction()->canRevertToRange());
    EXPECT_FALSE(interaction()->revertToRange());
}

TEST_P(Notation_NotationInteractionEmptyTextTests, EndEditElement_NewTextLeftEmpty_DoesNotRestoreTheRange)
{
    //! [GIVEN] A list made from a range, and a new text which is empty and being edited
    ASSERT_NO_FATAL_FAILURE(makeListFromFirstMeasure());
    ASSERT_NO_FATAL_FAILURE(startEditingNewEmptyText());

    //! [WHEN] The edit ends in any other way than by Escape or Back to range, like by a click on the empty space
    interaction()->endEditElement();

    //! [THEN] The text is gone, and nothing is selected, as before the range came back
    EXPECT_FALSE(interaction()->isTextEditingStarted());
    EXPECT_TRUE(interaction()->selection()->isNone());
    EXPECT_FALSE(interaction()->canRevertToRange());
}

TEST_P(Notation_NotationInteractionEmptyTextTests, SelectingAnotherElement_WhileTheTextIsEdited_NeverSelectsTheRange)
{
    //! [GIVEN] A list made from a range, and an empty new text which is edited
    ASSERT_NO_FATAL_FAILURE(makeListFromFirstMeasure());
    ASSERT_NO_FATAL_FAILURE(startEditingNewEmptyText());

    //! [WHEN] The user selects a note instead, and the selection is watched for the range
    bool rangeWasSelected = false;
    async::Asyncable observer;
    interaction()->selectionChanged().onNotify(&observer, [&]() {
        rangeWasSelected = rangeWasSelected || interaction()->selection()->isRange();
    });
    interaction()->select({ firstChordRest() }, SelectType::SINGLE);
    interaction()->selectionChanged().disconnect(&observer);

    //! [THEN] The text is gone, and the range was not brought back even for a moment
    EXPECT_FALSE(rangeWasSelected);
    EXPECT_FALSE(interaction()->isTextEditingStarted());
    EXPECT_FALSE(interaction()->selection()->isRange());
    EXPECT_FALSE(interaction()->canRevertToRange());
}

TEST_P(Notation_NotationInteractionEmptyTextTests, ShiftClickingAnotherElement_WhileTheTextIsEdited_IgnoresTheOldRange)
{
    //! [GIVEN] A list made from a range, and an empty new text which is edited
    ASSERT_NO_FATAL_FAILURE(makeListFromFirstMeasure());
    ASSERT_NO_FATAL_FAILURE(startEditingNewEmptyText());

    //! [WHEN] The user shift-clicks a note of the next measure
    EngravingItem* clicked = firstChordRestOfSecondMeasure();
    interaction()->select({ clicked }, SelectType::RANGE);
    const SelectionState actual = selectionState();

    //! [THEN] It is what the same click gives without any old range, not an extension of the old one
    EXPECT_FALSE(interaction()->isTextEditingStarted());
    EXPECT_EQ(actual, selectionOfFreshClick(clicked, SelectType::RANGE));
    EXPECT_NE(actual.tickStart, Fraction(0, 1));
}

TEST_P(Notation_NotationInteractionEmptyTextTests, CtrlClickingAnotherElement_WhileTheTextIsEdited_IgnoresTheOldRange)
{
    //! [GIVEN] A list made from a range, and an empty new text which is edited
    ASSERT_NO_FATAL_FAILURE(makeListFromFirstMeasure());
    ASSERT_NO_FATAL_FAILURE(startEditingNewEmptyText());

    //! [WHEN] The user ctrl-clicks a note of the next measure
    EngravingItem* clicked = firstChordRestOfSecondMeasure();
    interaction()->select({ clicked }, SelectType::ADD);
    const SelectionState actual = selectionState();

    //! [THEN] It is what the same click gives without any old range, not an addition to it
    EXPECT_FALSE(interaction()->isTextEditingStarted());
    EXPECT_EQ(actual, selectionOfFreshClick(clicked, SelectType::ADD));
    EXPECT_FALSE(actual.isRange);
    EXPECT_EQ(actual.elements.size(), 1u);
}

TEST_P(Notation_NotationInteractionEmptyTextTests, Escape_TextEmptiedWithNoRange_NotifiesThatNothingIsSelected)
{
    //! [GIVEN] A text which is selected and edited, and no range to go back to
    StaffText* text = addText(u"text");
    ASSERT_TRUE(text);
    interaction()->select({ text }, SelectType::SINGLE);
    interaction()->startEditText(text, PointF());
    ASSERT_TRUE(interaction()->isTextEditingStarted());
    ASSERT_FALSE(interaction()->canRevertToRange());
    text->selectAll();
    ASSERT_TRUE(text->deleteSelectedText());
    ASSERT_TRUE(text->empty());

    async::Asyncable receiver;
    int notifications = 0;
    bool lastSawNothingSelected = false;
    interaction()->selectionChanged().onNotify(&receiver, [this, &notifications, &lastSawNothingSelected]() {
        ++notifications;
        lastSawNothingSelected = interaction()->selection()->isNone();
    });

    //! [WHEN] Escape ends the edit, which removes the text
    interaction()->endEditElementRestoringRange();

    //! [THEN] Nothing is selected, and the last notification came after that
    EXPECT_TRUE(interaction()->selection()->isNone());
    EXPECT_GE(notifications, 1);
    EXPECT_TRUE(lastSawNothingSelected);
}

INSTANTIATE_TEST_SUITE_P(Notation_NotationInteractionTests, Notation_NotationInteractionEmptyTextTests, ::testing::Bool(),
                         [](const ::testing::TestParamInfo<bool>& info) { return info.param ? "InPart" : "InScore"; });

TEST_F(Notation_NotationInteractionTests, HitElements_HiddenSelectedNote_IsHitUntilDeselected)
{
    //! [GIVEN] A hidden note, "Show invisible" is off
    Segment* segment = score()->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    ASSERT_TRUE(segment->element(0) && segment->element(0)->isChord());
    Note* note = toChord(segment->element(0))->upNote();
    ASSERT_TRUE(note);
    note->setVisible(false);
    score()->setShowInvisible(false);
    ASSERT_FALSE(score()->isShowInvisible());
    const PointF centre = note->pageBoundingRect().center() + note->findAncestor(ElementType::PAGE)->pos();

    //! [THEN] The hidden note is not hit
    EXPECT_FALSE(muse::contains(m_notation->interaction()->hitElements(centre, 1.0f), static_cast<EngravingItem*>(note)));

    //! [WHEN] Selecting it
    m_notation->interaction()->select({ note }, SelectType::SINGLE);
    ASSERT_TRUE(note->selected());

    //! [THEN] It is hit
    EXPECT_TRUE(muse::contains(m_notation->interaction()->hitElements(centre, 1.0f), static_cast<EngravingItem*>(note)));

    //! [WHEN] Deselecting it
    m_notation->interaction()->clearSelection();

    //! [THEN] It is not hit again
    EXPECT_FALSE(muse::contains(m_notation->interaction()->hitElements(centre, 1.0f), static_cast<EngravingItem*>(note)));
}

TEST_F(Notation_NotationInteractionTests, HitElements_HiddenSelectedTitleOutsideItsFrame_IsHitOnce)
{
    //! [GIVEN] A title that lies outside of its frame, and is hidden, "Show invisible" is off
    m_notation->interaction()->addBoxes(BoxType::Vertical, 1, AddBoxesTarget::AtStartOfScore);
    EngravingItem* frame = score()->first();
    ASSERT_TRUE(frame && frame->isVBox());
    score()->startCmd(TranslatableString::untranslatable("Notation interaction test - add title"));
    Text* text = Factory::createText(toVBox(frame), TextStyleType::TITLE);
    text->setPlainText(u"Title");
    score()->undoAddElement(text);
    score()->endCmd();
    ASSERT_FALSE(toVBox(frame)->el().empty());
    EngravingItem* title = toVBox(frame)->el().front();
    ASSERT_TRUE(title && title->isText());
    score()->startCmd(TranslatableString::untranslatable("Notation interaction test - move title"));
    title->undoChangeProperty(Pid::OFFSET, PointF(0.0, 3000.0));
    score()->endCmd();
    score()->setShowInvisible(false);
    title->setVisible(false);
    m_notation->interaction()->select({ title }, SelectType::SINGLE);
    ASSERT_TRUE(title->selected());
    const PointF centre = title->pageBoundingRect().center() + title->findAncestor(ElementType::PAGE)->pos();
    ASSERT_FALSE(frame->pageBoundingRect().contains(title->pageBoundingRect().center()))
        << "frame " << frame->pageBoundingRect().y() << "+" << frame->pageBoundingRect().height() << " title "
        << title->pageBoundingRect().y() << "+" << title->pageBoundingRect().height() << " offset " << title->offset().y();

    //! [THEN] It is in the hit list once, so that Ctrl+click can deselect it
    const std::vector<EngravingItem*> hit = m_notation->interaction()->hitElements(centre, 1.0f);
    EXPECT_EQ(std::count(hit.begin(), hit.end(), title), 1);
}

TEST_F(Notation_NotationInteractionTests, SetScoreConfig_ShowInvisibleOff_KeepsTheHiddenSelection)
{
    //! [GIVEN] "Show invisible" is on and a hidden note is selected
    score()->setShowInvisible(true);
    Segment* segment = score()->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    ASSERT_TRUE(segment->element(0) && segment->element(0)->isChord());
    Note* note = toChord(segment->element(0))->upNote();
    ASSERT_TRUE(note);
    note->setVisible(false);
    m_notation->interaction()->select({ note }, SelectType::SINGLE);
    ASSERT_TRUE(note->selected());

    //! [WHEN] Turning "Show invisible" off
    ScoreConfig config = m_notation->interaction()->scoreConfig();
    ASSERT_TRUE(config.isShown(ScoreConfigType::ShowInvisibleElements));
    config.setShown(ScoreConfigType::ShowInvisibleElements, false);
    m_notation->interaction()->setScoreConfig(config);
    ASSERT_FALSE(score()->isShowInvisible());

    //! [THEN] The note stays selected
    EXPECT_TRUE(note->selected());
    EXPECT_EQ(m_notation->interaction()->selection()->element(), note);
}
