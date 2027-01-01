/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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

#include "notation/types/mimedata.h"
#include "interactive/tests/mocks/interactivemock.h"
#include "rcommand/tests/mocks/commanddispatchermock.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/tests/mocks/notationinteractionmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationnoteinputmock.h"
#include "notation/tests/mocks/notationselectionmock.h"
#include "notation/tests/mocks/notationselectionrangemock.h"
#include "notation/tests/mocks/notationviewconfigurationmock.h"
#include "notation/tests/mocks/notationscenemock.h"
#include "notation/tests/mocks/notationviewmock.h"
#include "notation/tests/mocks/notationviewplaybackmock.h"
#include "notation/tests/mocks/selectinstrumentsscenariomock.h"

#include "engraving/tests/utils/scorerw.h"
#include "engraving/dom/box.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"

#include "notation/view/internal/notationsceneinputcontroller.h"
#include "notation/view/internal/notationscenecontroller.h"
#include "notation/view/internal/notationviewcontroller.h"
#include "notation/view/internal/notationviewinputcontroller.h"

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;
using ::testing::InSequence;

using namespace mu;
using namespace mu::notation;
using namespace muse;

static const String TEST_SCORE_PATH(u"data/test.mscx");

class NotationSceneInputControllerTests : public ::testing::Test
{
public:

    void SetUp() override
    {
        m_interaction = std::make_shared<NiceMock<NotationInteractionMock> >();

        m_selection = std::make_shared<NiceMock<NotationSelectionMock> >();
        ON_CALL(*m_interaction, selection())
        .WillByDefault(Return(m_selection));

        m_selectionRange = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
        ON_CALL(*m_selection, range())
        .WillByDefault(Return(m_selectionRange));

        m_noteInput = std::make_shared<NiceMock<NotationNoteInputMock> >();
        ON_CALL(*m_noteInput, state())
        .WillByDefault(ReturnRef(m_noteInputState));
        ON_CALL(*m_interaction, noteInput())
        .WillByDefault(Return(m_noteInput));

        m_notation = std::make_shared<NiceMock<NotationMock> >();
        ON_CALL(*m_notation, interaction())
        .WillByDefault(Return(m_interaction));

        ON_CALL(m_view, notation())
        .WillByDefault(Return(m_notation));

        ON_CALL(m_view, currentScaling())
        .WillByDefault(Return(1));

        m_viewController = std::make_shared<NotationViewController>(&m_view, muse::modularity::globalCtx());
        m_viewInputController = std::make_shared<NotationViewInputController>(&m_view, muse::modularity::globalCtx());
        m_sceneController = std::make_shared<NotationSceneController>(&m_scene, muse::modularity::globalCtx());

        //! NOTE The scene has the view, and the view has its controller. The input controller reads them from the scene
        ON_CALL(m_scene, view()).WillByDefault(Return(&m_view));
        ON_CALL(m_view, controller()).WillByDefault(Return(m_viewController));
        ON_CALL(m_scene, sceneController()).WillByDefault(Return(m_sceneController.get()));

        m_controller = new NotationSceneInputController(&m_scene, m_viewInputController,
                                                        muse::modularity::globalCtx());

        m_configuration = std::make_shared<NiceMock<NotationConfigurationMock> >();
        m_controller->configuration.set(m_configuration);
        m_viewInputController->configuration.set(m_configuration);

        m_notationViewConfiguration = std::make_shared<NiceMock<NotationViewConfigurationMock> >();
        m_controller->notationViewConfiguration.set(m_notationViewConfiguration);

        m_playback = std::make_shared<NiceMock<NotationViewPlaybackMock> >();
        m_controller->viewPlayback.set(m_playback);

        m_interactive = std::make_shared<NiceMock<InteractiveMock> >();
        ON_CALL(*m_interactive, buttonData(_)).WillByDefault([](IInteractive::Button button) {
            return IInteractive::ButtonData(button, "");
        });
        m_controller->interactive.set(m_interactive);

        m_selectInstrumentScenario = std::make_shared<NiceMock<SelectInstrumentsScenarioMock> >();
        m_controller->selectInstrumentScenario.set(m_selectInstrumentScenario);
    }

    void TearDown() override
    {
        delete m_controller;
    }

    std::shared_ptr<NotationViewController> m_viewController;
    std::shared_ptr<NotationViewInputController> m_viewInputController;
    std::shared_ptr<NotationSceneController> m_sceneController;
    NotationSceneInputController* m_controller = nullptr;
    NiceMock<NotationViewMock> m_view;
    NiceMock<NotationSceneMock> m_scene;
    std::shared_ptr<NotationMock> m_notation;
    std::shared_ptr<NotationNoteInputMock> m_noteInput;
    NoteInputState m_noteInputState;
    std::shared_ptr<NotationConfigurationMock> m_configuration;
    std::shared_ptr<NotationViewConfigurationMock> m_notationViewConfiguration;
    std::shared_ptr<NotationInteractionMock> m_interaction;
    std::shared_ptr<NotationSelectionMock> m_selection;
    std::shared_ptr<NotationSelectionRangeMock> m_selectionRange;
    std::shared_ptr<NotationViewPlaybackMock> m_playback;
    std::shared_ptr<InteractiveMock> m_interactive;
    std::shared_ptr<SelectInstrumentsScenarioMock> m_selectInstrumentScenario;

    //! An element is dragged over the view and leaves it, where there is no system drag and drop (e.g. the web):
    //! leaving drops it at the last position
    void dragOverAndLeave()
    {
        ON_CALL(*m_notationViewConfiguration, isSystemDragSupported()).WillByDefault(Return(false));

        DragDropEvent moveEvent = make_dragEvent(m_dragMimeData);
        m_controller->dragMoveEvent(moveEvent);

        m_controller->dragLeaveEvent();
    }

    //! The user's answer to the question, which waits until `answer` is called
    std::function<void(IInteractive::Button)> givenTheUserIsAsked()
    {
        auto resolveAnswer = std::make_shared<async::Promise<IInteractive::Result>::Resolve>();
        ON_CALL(*m_interactive, warning(_, _, _, _, _, _)).WillByDefault([resolveAnswer]() {
            return async::make_promise<IInteractive::Result>([resolveAnswer](auto resolve) {
                *resolveAnswer = resolve;
                return async::Promise<IInteractive::Result>::dummy_result();
            }, async::PromiseType::AsyncByBody);
        });

        return [resolveAnswer](IInteractive::Button button) {
            (void)(*resolveAnswer)(IInteractive::Result(int(button)));
            for (int i = 0; i < 10; ++i) {
                async::processMessages();
            }
        };
    }

    //! The user is asked for the instrument of a dropped instrument change and answers later
    std::shared_ptr<async::Promise<InstrumentTemplate>::Resolve> givenTheUserIsAskedForAnInstrument(
        std::shared_ptr<async::Promise<InstrumentTemplate>::Reject>& reject)
    {
        auto resolveAnswer = std::make_shared<async::Promise<InstrumentTemplate>::Resolve>();
        reject = std::make_shared<async::Promise<InstrumentTemplate>::Reject>();
        ON_CALL(*m_selectInstrumentScenario, selectInstrument(_)).WillByDefault([this, resolveAnswer, reject](const InstrumentKey&) {
            ++m_instrumentQuestions;
            return async::make_promise<InstrumentTemplate>([resolveAnswer, reject](auto resolve, auto rej) {
                *resolveAnswer = resolve;
                *reject = rej;
                return async::Promise<InstrumentTemplate>::dummy_result();
            }, async::PromiseType::AsyncByBody);
        });

        return resolveAnswer;
    }

    static void processMessages()
    {
        for (int i = 0; i < 10; ++i) {
            async::processMessages();
        }
    }

    int m_instrumentQuestions = 0;

    std::shared_ptr<MimeData> m_dragMimeData = std::make_shared<MimeData>();

    static DragDropEvent make_dragEvent(const std::shared_ptr<MimeData>& mimeData)
    {
        DragDropEvent ev;
        ev.position = muse::PointF(100, 100);
        ev.mimeData = mimeData;
        return ev;
    }

    struct HitContextConfig
    {
        ElementType elementType = ElementType::INVALID;
        bool start = true;
    };

    static WheelEvent make_wheelEvent(muse::Point pixelDelta,
                                      muse::Point angleDelta,
                                      notation::KeyboardModifiers modifiers = notation::NoModifier,
                                      muse::PointF pos = muse::PointF(100, 100))
    {
        WheelEvent ev;
        ev.position = pos;
        ev.pixelDelta = pixelDelta;
        ev.angleDelta = angleDelta;
        ev.modifiers = modifiers;
        return ev;
    }

    static PointerEvent make_mousePressEvent(
        notation::MouseButton button,
        notation::KeyboardModifiers modifiers = notation::NoModifier,
        muse::PointF pos = muse::PointF(100, 100))
    {
        PointerEvent ev;
        ev.type = PointerEvent::Type::Press;
        ev.position = pos;
        ev.button = button;
        ev.buttons = button;
        ev.modifiers = modifiers;
        return ev;
    }

    notation::EngravingItem* findElement(ElementType type, ChordRest* chord) const
    {
        switch (type) {
        case ElementType::NOTE:
            return engraving::toChord(chord)->notes().front();
        case ElementType::DYNAMIC: {
            for (notation::EngravingItem* element : chord->segment()->annotations()) {
                if (element->isDynamic()) {
                    return element;
                }
            }
            break;
        }
        case ElementType::HAIRPIN: {
            const mu::engraving::SpannerMap& spannerMap = chord->score()->spannerMap();
            auto intervals = spannerMap.findOverlapping(0, chord->score()->endTick().ticks());
            for (const auto& interval : intervals) {
                mu::engraving::Spanner* spanner = interval.value;
                if (spanner->isHairpin()) {
                    return spanner;
                }
            }
            break;
        }
        case ElementType::MEASURE:
            return chord->segment()->measure();
        default:
            break;
        }

        return nullptr;
    }

    INotationInteraction::HitElementContext hitContext(engraving::MasterScore* score, HitContextConfig config) const
    {
        INotationInteraction::HitElementContext context;

        Measure* firstMeasure = score->firstMeasure();
        Segment* segment = config.start ? firstMeasure->segments().firstCRSegment() : firstMeasure->segments().last();
        ChordRest* chord = segment->nextChordRest(0, !config.start);

        context.element = findElement(config.elementType, chord);
        context.staff = context.element->staff();

        return context;
    }

    INotationInteraction::HitElementContext hitMeasureContext(engraving::MasterScore* score, int index) const
    {
        INotationInteraction::HitElementContext context;

        engraving::MeasureBase* measure = score->measureBaseAtIdx(index);
        context.element = measure;
        context.staff = score->staff(0);

        return context;
    }
};

/**
 * @brief WheelEvent_ScrollVertical
 * @details Received wheel event, without modifiers
 */
TEST_F(NotationSceneInputControllerTests, WheelEvent_ScrollVertical)
{
    //! [THEN] Should be called vertical scroll with value 180
    EXPECT_CALL(m_view, moveCanvas(0, 180))
    .Times(1);

    //! [WHEN] User scrolled mouse wheel
    m_controller->wheelEvent(make_wheelEvent(muse::Point(0, 180), muse::Point(0, 120)));

    //! [THEN] Should be called vertical scroll with value 80
    EXPECT_CALL(m_view, moveCanvas(0, 80))
    .Times(1);

    //! [WHEN] User scrolled mouse wheel
    m_controller->wheelEvent(make_wheelEvent(muse::Point(0, 80), muse::Point(0, 120)));

    //! [GIVEN] pixelDelta is Null
    //!  dy = (angleDelta.y() * qMax(2.0, m_view->viewHeight() / 10.0)) / QWheelEvent::DefaultDeltasPerStep;

    //! [THEN] Should be called vertical scroll with value 50  (dy = (120 * 500 / 10) / 120 = 50)
    EXPECT_CALL(m_view, moveCanvas(0, 50))
    .Times(1);

    EXPECT_CALL(m_view, viewSize())
    .WillOnce(Return(SizeF(500, 500)));

    //! [WHEN] User scrolled mouse wheel
    m_controller->wheelEvent(make_wheelEvent(muse::Point(), muse::Point(0, 120)));
}

/**
 * @brief WheelEvent_ScrollHorizontal
 * @details Received wheel event, with key modifier ShiftModifier
 */
TEST_F(NotationSceneInputControllerTests, WheelEvent_ScrollHorizontal)
{
    //! [THEN] Should be called horizontal scroll with value 120
    EXPECT_CALL(m_view, moveCanvasHorizontal(120))
    .Times(1);

    //! [WHEN] User scrolled mouse wheel
    m_controller->wheelEvent(make_wheelEvent(muse::Point(0, 120), muse::Point(), notation::ShiftModifier));
}

/**
 * @brief WheelEvent_ScrollHorizontal
 * @details Received wheel event, with key modifier ControlModifier
 */
TEST_F(NotationSceneInputControllerTests, DISABLED_WheelEvent_Zoom)
{
    //! CASE Received wheel event, with key modifier ControlModifier
    ValCh<int> currentZoom;
    currentZoom.val = 100;

//    ON_CALL(*m_configuration, currentZoom())
//    .WillByDefault(Return(currentZoom));

    //! CHECK Should be called zoomStep with value 110
//    EXPECT_CALL(env.view, setZoom(110, QPoint(100, 100)))
//    .Times(1);

    EXPECT_CALL(m_view, viewSize())
    .WillOnce(Return(SizeF(500, 500)));

    EXPECT_CALL(m_view, toLogical(muse::PointF(100, 100)))
    .WillOnce(Return(PointF(100, 100)));

    m_controller->wheelEvent(make_wheelEvent(muse::Point(), muse::Point(0, 120), notation::ControlModifier,
                                             muse::PointF(100, 100)));
}

/**
 * @brief Mouse_Press_Range_Start_Drag_From_Selected_Element
 * @details User pressed left mouse button on already selected note
 *          The new note should be seeked and played, but no selected again
 */
TEST_F(NotationSceneInputControllerTests, Mouse_Press_Range_Start_Drag_From_Selected_Element)
{
    //! [GIVEN] There is a test score
    engraving::MasterScore* score = engraving::ScoreRW::readScore(TEST_SCORE_PATH);

    //! [GIVEN] User selected new note that was already selected
    INotationInteraction::HitElementContext newContext = hitContext(score, { ElementType::NOTE, false /*last note*/ });
    newContext.element->setSelected(true);

    std::vector<EngravingItem*> selectedElements {
        newContext.element
    };

    EXPECT_CALL(*m_interaction, hitElement(_, _))
    .WillOnce(Return(newContext.element));

    EXPECT_CALL(*m_interaction, hitStaff(_))
    .WillOnce(Return(newContext.element->staff()));

    //! [THEN] The new hit element context with new note will be set
    EXPECT_CALL(*m_interaction, setHitElementContext(newContext))
    .Times(1);

    ON_CALL(*m_interaction, hitElementContext())
    .WillByDefault(ReturnRef(newContext));

    //! [GIVEN] There is a range selection
    ON_CALL(*m_selection, isRange())
    .WillByDefault(Return(true));

    ON_CALL(*m_selection, elements())
    .WillByDefault(ReturnRef(selectedElements));

    //! [GIVEN] No note enter mode, no playing
    EXPECT_CALL(*m_noteInput, isNoteInputMode())
    .WillOnce(Return(false));

    ON_CALL(*m_playback, isPlaying())
    .WillByDefault(Return(false));

    //! [THEN] seek to the element before playing it
    {
        InSequence seq;

        //! [THEN] We will seek and play selected note, but no select again
        EXPECT_CALL(*m_playback, seekElement(newContext.element))
        .Times(1);

        std::vector<const EngravingItem*> elements = { newContext.element };
        EXPECT_CALL(*m_playback, playElements(elements))
        .Times(1);
    }

    std::vector<EngravingItem*> selectElements = { newContext.element };
    EXPECT_CALL(*m_interaction, select(selectElements, _, _, _))
    .Times(0);

    //! [WHEN] User pressed left mouse button
    m_controller->mousePressEvent(make_mousePressEvent(notation::LeftButton, notation::NoModifier,
                                                       muse::PointF(100, 100)));
}

/**
 * @brief Mouse_Press_On_Selected_Text_Element
 * @details User pressed left mouse button on already selected text element
 *          We should change text cursor position
 */
TEST_F(NotationSceneInputControllerTests, Mouse_Press_On_Selected_Text_Element)
{
    //! [GIVEN] There is a test score
    engraving::MasterScore* score = engraving::ScoreRW::readScore(TEST_SCORE_PATH);

    //! [GIVEN] Previous selected dynamic
    INotationInteraction::HitElementContext oldContext = hitContext(score, { ElementType::DYNAMIC });

    //! [GIVEN] User selected new dynamic that was already selected
    INotationInteraction::HitElementContext newContext = oldContext;
    newContext.element->setSelected(true);

    std::vector<EngravingItem*> selectedElements {
        newContext.element
    };

    EXPECT_CALL(*m_interaction, hitElement(_, _))
    .WillOnce(Return(newContext.element));

    EXPECT_CALL(*m_interaction, hitStaff(_))
    .WillOnce(Return(newContext.element->staff()));

    //! [GIVEN] The new hit element context with new dynamic will be set
    EXPECT_CALL(*m_interaction, setHitElementContext(newContext))
    .Times(1);

    //! [GIVEN] There isn't a range selection
    ON_CALL(*m_selection, isRange())
    .WillByDefault(Return(false));

    ON_CALL(*m_selection, elements())
    .WillByDefault(ReturnRef(selectedElements));

    //! [GIVEN] No note enter mode, no playing
    EXPECT_CALL(*m_noteInput, isNoteInputMode())
    .WillOnce(Return(false));

    ON_CALL(*m_playback, isPlaying())
    .WillByDefault(Return(false));

    //! [THEN] We will seek and play selected dynamic, but no select again
    EXPECT_CALL(*m_playback, seekElement(newContext.element))
    .Times(1);

    std::vector<const EngravingItem*> elements = { newContext.element };
    EXPECT_CALL(*m_playback, playElements(elements))
    .Times(0);

    std::vector<EngravingItem*> selectElements = { newContext.element };
    EXPECT_CALL(*m_interaction, select(selectElements, _, _, _))
    .Times(0);

    //! [GIVEN] Hit element is text element
    EXPECT_CALL(*m_interaction, isTextSelected())
    .WillOnce(Return(true));
    EXPECT_CALL(*m_interaction, isTextEditingStarted())
    .WillOnce(Return(true));

    //! [THEN] We will change text cursor position
    EXPECT_CALL(*m_interaction, changeTextCursorPosition(_))
    .Times(1);

    //! [WHEN] User pressed left mouse button
    m_controller->mousePressEvent(make_mousePressEvent(notation::LeftButton, notation::NoModifier,
                                                       muse::PointF(100, 100)));
}

/**
 * @brief Mouse_Press_On_Selected_Non_Text_Element
 * @details User pressed left mouse button on already selected non text element
 *          We shouldn't change text cursor position
 */
TEST_F(NotationSceneInputControllerTests, Mouse_Press_On_Selected_Non_Text_Element)
{
    //! [GIVEN] There is a test score
    engraving::MasterScore* score = engraving::ScoreRW::readScore(TEST_SCORE_PATH);

    //! [GIVEN] Previous selected hairpin
    INotationInteraction::HitElementContext oldContext = hitContext(score, { ElementType::HAIRPIN });

    //! [GIVEN] User selected new hairpin that was already selected
    INotationInteraction::HitElementContext newContext = oldContext;
    newContext.element->setSelected(true);

    std::vector<EngravingItem*> selectedElements {
        newContext.element
    };

    EXPECT_CALL(*m_interaction, hitElement(_, _))
    .WillOnce(Return(newContext.element));

    EXPECT_CALL(*m_interaction, hitStaff(_))
    .WillOnce(Return(newContext.element->staff()));

    //! [GIVEN] The new hit element context with new hairpin will be set
    EXPECT_CALL(*m_interaction, setHitElementContext(newContext))
    .Times(1);

    //! [GIVEN] There isn't a range selection
    ON_CALL(*m_selection, isRange())
    .WillByDefault(Return(false));

    ON_CALL(*m_selection, elements())
    .WillByDefault(ReturnRef(selectedElements));

    //! [GIVEN] No note enter mode, no playing
    EXPECT_CALL(*m_noteInput, isNoteInputMode())
    .WillOnce(Return(false));

    ON_CALL(*m_playback, isPlaying())
    .WillByDefault(Return(false));

    //! [THEN] We will seek and play selected hairpin, but no select again
    EXPECT_CALL(*m_playback, seekElement(newContext.element))
    .Times(1);

    std::vector<const EngravingItem*> elements = { newContext.element };
    EXPECT_CALL(*m_playback, playElements(elements))
    .Times(0);

    std::vector<EngravingItem*> selectElements = { newContext.element };
    EXPECT_CALL(*m_interaction, select(selectElements, _, _, _))
    .Times(0);

    //! [GIVEN] Hit element isn't text element
    EXPECT_CALL(*m_interaction, isTextSelected())
    .WillOnce(Return(false));

    //! [THEN] No cursor changing, no editing grips and no starting edit element because needStartEditingAfterSelecting is false
    EXPECT_CALL(*m_interaction, changeTextCursorPosition(_))
    .Times(0);
    EXPECT_CALL(*m_interaction, startEditGrip(newContext.element, _))
    .Times(0);
    EXPECT_CALL(*m_interaction, startEditElement(newContext.element))
    .Times(0);

    //! [WHEN] User pressed left mouse button
    m_controller->mousePressEvent(make_mousePressEvent(notation::LeftButton, notation::NoModifier,
                                                       muse::PointF(100, 100)));
}

/**
 * @brief Mouse_Press_Range_Start_Play_From_First_Playable_Element
 * @details User selected a range in a note that is located after the previous selected note
 *          The new note should be selected and played, but no seeked
 *          The first note from a range should be seeked
 */
TEST_F(NotationSceneInputControllerTests, Mouse_Press_Range_Start_Play_From_First_Playable_Element)
{
    //! [GIVEN] There is a test score
    engraving::MasterScore* score = engraving::ScoreRW::readScore(TEST_SCORE_PATH);

    //! [GIVEN] Previous selected note
    INotationInteraction::HitElementContext oldContext = hitContext(score, { ElementType::NOTE, true /*first note*/ });

    //! [GIVEN] User selected new note that is located after the previous selected note
    INotationInteraction::HitElementContext newContext = hitContext(score, { ElementType::NOTE, false /*last note*/ });

    EXPECT_CALL(*m_interaction, hitElement(_, _))
    .WillOnce(Return(newContext.element));

    EXPECT_CALL(*m_interaction, hitStaff(_))
    .WillOnce(Return(newContext.element->staff()));

    //! [THEN] The new hit element context with new note will be set
    EXPECT_CALL(*m_interaction, setHitElementContext(newContext))
    .Times(1);

    ON_CALL(*m_interaction, hitElementContext())
    .WillByDefault(ReturnRef(newContext));

    //! [GIVEN] No note enter mode, no playing
    EXPECT_CALL(*m_noteInput, isNoteInputMode())
    .WillOnce(Return(false));

    ON_CALL(*m_playback, isPlaying())
    .WillByDefault(Return(false));

    //! [THEN] We will select and play selected note, but no seek
    std::vector<EngravingItem*> selectElements = { newContext.element };
    EXPECT_CALL(*m_interaction, select(selectElements, _, _, _))
    .Times(1)
    .WillOnce([newContext] {
        newContext.element->setSelected(true);
        return muse::make_ok();
    });

    //! [THEN] seek to the element before playing it
    {
        InSequence seq;

        //! [THEN] We will seek first note in the range
        EXPECT_CALL(*m_playback, seekElement(oldContext.element))
        .Times(1);

        std::vector<const EngravingItem*> playElements = { newContext.element };
        EXPECT_CALL(*m_playback, playElements(playElements))
        .Times(1);
    }

    EXPECT_CALL(*m_playback, seekElement(newContext.element))
    .Times(0);

    //! [GIVEN] There is a range selection with two notes
    ON_CALL(*m_selection, isRange())
    .WillByDefault(Return(true));

    selectElements.push_back(oldContext.element);
    EXPECT_CALL(*m_selection, elements())
    .WillOnce(ReturnRef(selectElements));

    //! [WHEN] User pressed left mouse button with ShiftModifier on the new note
    m_controller->mousePressEvent(make_mousePressEvent(notation::LeftButton, notation::ShiftModifier,
                                                       muse::PointF(100, 100)));
}

/**
 * @brief Mouse_Press_On_Selected_Selected_Range
 * @details User pressed left mouse button on already selected range
 *           The selection shouldn't be changed, but the first measure in the range should be seeked
 */
TEST_F(NotationSceneInputControllerTests, Mouse_Press_On_Already_Selected_Range)
{
    //! [GIVEN] There is a test score
    engraving::MasterScore* score = engraving::ScoreRW::readScore(TEST_SCORE_PATH);

    //! [GIVEN] User selects a measure
    INotationInteraction::HitElementContext context = hitMeasureContext(score, 0 /*first measure*/);

    EXPECT_CALL(*m_interaction, hitElement(_, _))
    .WillOnce(Return(context.element));

    EXPECT_CALL(*m_interaction, hitStaff(_))
    .WillOnce(Return(context.staff));

    //! [THEN] The new hit element context with new measure will be set
    EXPECT_CALL(*m_interaction, setHitElementContext(context))
    .Times(1);

    ON_CALL(*m_interaction, hitElementContext())
    .WillByDefault(ReturnRef(context));

    //! [GIVEN] There is a range selection
    ON_CALL(*m_selection, isRange())
    .WillByDefault(Return(true));
    ON_CALL(*m_selectionRange, containsItem(context.element, _))
    .WillByDefault(Return(true));

    std::vector<EngravingItem*> selectElements = { context.element };
    EXPECT_CALL(*m_selection, elements())
    .WillOnce(ReturnRef(selectElements));

    //! [THEN] We should seek measure from the range
    EXPECT_CALL(*m_playback, seekElement(context.element))
    .Times(1);

    //! [THEN] No selection change
    EXPECT_CALL(*m_interaction, select(_, _, _, _))
    .Times(0);

    //! [WHEN] User pressed left mouse button
    m_controller->mousePressEvent(make_mousePressEvent(notation::LeftButton, notation::NoModifier,
                                                       muse::PointF(100, 100)));
}

/**
 * @brief Mouse_Press_Shift_On_Selected_Selected_Range
 * @details User pressed left mouse button with Shift on already selected range
 *          This should result in a call to `select`, to extend/diminish the selection
 */
TEST_F(NotationSceneInputControllerTests, Mouse_Press_Shift_On_Already_Selected_Range)
{
    //! [GIVEN] There is a test score
    engraving::MasterScore* score = engraving::ScoreRW::readScore(TEST_SCORE_PATH);

    //! [GIVEN] User selects a measure
    INotationInteraction::HitElementContext context = hitMeasureContext(score, 0 /*first measure*/);

    EXPECT_CALL(*m_interaction, hitElement(_, _))
    .WillOnce(Return(context.element));

    EXPECT_CALL(*m_interaction, hitStaff(_))
    .WillOnce(Return(context.staff));

    //! [THEN] The new hit element context with new measure will be set
    EXPECT_CALL(*m_interaction, setHitElementContext(context))
    .Times(1);

    ON_CALL(*m_interaction, hitElementContext())
    .WillByDefault(ReturnRef(context));

    //! [GIVEN] There is a range selection
    ON_CALL(*m_selection, isRange())
    .WillByDefault(Return(true));
    ON_CALL(*m_selectionRange, containsItem(context.element, _))
    .WillByDefault(Return(true));

    //! [THEN] We should seek measure from the range
    EXPECT_CALL(*m_playback, seekElement(context.element))
    .Times(1);

    //! [THEN] Selection is extended/diminished
    std::vector<EngravingItem*> selectElements = { context.element };
    EXPECT_CALL(*m_interaction, select(selectElements, _, _, _))
    .Times(1);

    EXPECT_CALL(*m_selection, elements())
    .WillOnce(ReturnRef(selectElements));

    //! [WHEN] User pressed left mouse button
    m_controller->mousePressEvent(make_mousePressEvent(notation::LeftButton, notation::ShiftModifier,
                                                       muse::PointF(100, 100)));
}

/**
 * @brief Mouse_Press_On_Already_Selected_Element
 * @details User pressed on already selected note
 *          The selected note should not be selected again, but should be played and seeked
 */
TEST_F(NotationSceneInputControllerTests, Mouse_Press_On_Already_Selected_Element)
{
    //! [GIVEN] There is a test score
    engraving::MasterScore* score = engraving::ScoreRW::readScore(TEST_SCORE_PATH);

    //! [GIVEN] Previous selected note
    INotationInteraction::HitElementContext oldContext = hitContext(score, { ElementType::NOTE });
    oldContext.element->setSelected(true);

    //! [GIVEN] User pressed on the previous selected note
    INotationInteraction::HitElementContext newContext = oldContext;

    EXPECT_CALL(*m_interaction, hitElement(_, _))
    .WillOnce(Return(newContext.element));

    EXPECT_CALL(*m_interaction, hitStaff(_))
    .WillOnce(Return(newContext.element->staff()));

    EXPECT_CALL(*m_interaction, setHitElementContext(newContext))
    .Times(1);

    std::vector<EngravingItem*> selectedElements = { oldContext.element };
    ON_CALL(*m_selection, elements())
    .WillByDefault(ReturnRef(selectedElements));

    //! [GIVEN] No note enter mode, no playing
    EXPECT_CALL(*m_noteInput, isNoteInputMode())
    .WillOnce(Return(false));

    ON_CALL(*m_playback, isPlaying())
    .WillByDefault(Return(false));

    //! [THEN] We will no select already selected note, but play and seek
    EXPECT_CALL(*m_interaction, select(_, _, _, _))
    .Times(0);

    //! [THEN] seek to the element before playing it
    {
        InSequence seq;

        EXPECT_CALL(*m_playback, seekElement(newContext.element))
        .Times(1);

        std::vector<const EngravingItem*> playElements = { newContext.element };
        EXPECT_CALL(*m_playback, playElements(playElements))
        .Times(1);
    }

    //! [GIVEN] There is no a range selection
    ON_CALL(*m_selection, isRange())
    .WillByDefault(Return(false));

    //! [WHEN] User pressed left mouse button with NoModifier on the new note
    m_controller->mousePressEvent(make_mousePressEvent(notation::LeftButton, notation::NoModifier,
                                                       muse::PointF(100, 100)));
}

/**
 * @brief Mouse_Press_On_Range
 * @details User pressed selected new measure with ShiftModifier
 *          The new measure should be selected, shouldn't be played, previous measure should be seeked
 */
TEST_F(NotationSceneInputControllerTests, Mouse_Press_On_Range)
{
    //! [GIVEN] There is a test score
    engraving::MasterScore* score = engraving::ScoreRW::readScore(TEST_SCORE_PATH);

    //! [GIVEN] Previous selected measure
    INotationInteraction::HitElementContext oldContext = hitMeasureContext(score, 0 /*first measure*/);

    //! [GIVEN] User selected new measure that is located after the previous selected measure
    INotationInteraction::HitElementContext newContext = hitMeasureContext(score, 1 /*second measure*/);
    EXPECT_CALL(*m_interaction, hitElement(_, _))
    .WillOnce(Return(newContext.element));

    EXPECT_CALL(*m_interaction, hitStaff(_))
    .WillOnce(Return(newContext.staff));

    //! [THEN] The new hit element context with new measure will be set
    EXPECT_CALL(*m_interaction, setHitElementContext(newContext))
    .Times(1);

    ON_CALL(*m_interaction, hitElementContext())
    .WillByDefault(ReturnRef(newContext));

    //! [GIVEN] No note enter mode, no playing
    EXPECT_CALL(*m_noteInput, isNoteInputMode())
    .WillOnce(Return(false));

    ON_CALL(*m_playback, isPlaying())
    .WillByDefault(Return(false));

    //! [THEN] We will select new measure
    std::vector<EngravingItem*> selectElements = { newContext.element };
    EXPECT_CALL(*m_interaction, select(selectElements, _, _, _))
    .Times(1)
    .WillOnce([newContext] {
        newContext.element->setSelected(true);
        return muse::make_ok();
    });

    //! [GIVEN] There is a range selection with two measures
    ON_CALL(*m_selection, isRange())
    .WillByDefault(Return(true));

    //! [THEN] No play measure
    std::vector<const EngravingItem*> playElements = { newContext.element };
    EXPECT_CALL(*m_playback, playElements(playElements))
    .Times(0);

    //! [THEN] Because it's a range selection, we should start playing from first measure in the range
    EXPECT_CALL(*m_playback, seekElement(oldContext.element))
    .Times(1);

    selectElements.push_back(oldContext.element);
    EXPECT_CALL(*m_selection, elements())
    .WillOnce(ReturnRef(selectElements));

    //! [WHEN] User pressed left mouse button with ShiftModifier on the new note
    m_controller->mousePressEvent(make_mousePressEvent(notation::LeftButton, notation::ShiftModifier,
                                                       muse::PointF(100, 100)));
}

/**
 * @brief Mouse_Press_On_Range_Context_Menu
 * @details The user pressed the right button on the selected measure
 *          The selection shouldn't be changed, context menu should be opened for selected measure
 */
TEST_F(NotationSceneInputControllerTests, Mouse_Press_On_Range_Context_Menu)
{
    //! [GIVEN] There is a test score
    engraving::MasterScore* score = engraving::ScoreRW::readScore(TEST_SCORE_PATH);

    //! [GIVEN] User selected a measure
    INotationInteraction::HitElementContext selectMeasureContext = hitMeasureContext(score, 0 /*first measure*/);

    //! [GIVEN] User pressed the right button on the selected measure, same context
    INotationInteraction::HitElementContext contextMenuOnMeasureContext = selectMeasureContext;

    EXPECT_CALL(*m_interaction, hitElement(_, _))
    .WillOnce(Return(selectMeasureContext.element))
    //! right button click
    .WillOnce(Return(contextMenuOnMeasureContext.element));

    EXPECT_CALL(*m_interaction, hitStaff(_))
    .WillOnce(Return(selectMeasureContext.staff))
    //! right button click
    .WillOnce(Return(contextMenuOnMeasureContext.staff));

    //! [THEN] The new hit element context with new measure will be set
    EXPECT_CALL(*m_interaction, setHitElementContext(selectMeasureContext))
    .WillOnce(Return())
    //! right button click
    .WillOnce(Return());

    //! [GIVEN] No note enter mode, no playing
    EXPECT_CALL(*m_noteInput, isNoteInputMode())
    .WillRepeatedly(Return(false));

    EXPECT_CALL(*m_playback, isPlaying())
    .WillRepeatedly(Return(false));

    //! [THEN] We will select new measure only one time
    std::vector<EngravingItem*> selectElements = { selectMeasureContext.element };
    EXPECT_CALL(*m_interaction, select(selectElements, _, _, _))
    .Times(1);

    EXPECT_CALL(*m_selection, isRange())
    .WillRepeatedly(Return(true));

    //! [GIVEN] Element is in selected range at the moment that it is selected for the second time
    EXPECT_CALL(*m_selectionRange, containsItem(contextMenuOnMeasureContext.element, _))
    .WillOnce(Return(true));

    std::vector<const EngravingItem*> playElements = { selectMeasureContext.element };
    EXPECT_CALL(*m_playback, playElements(playElements))
    .Times(0);

    EXPECT_CALL(*m_playback, seekElement(selectMeasureContext.element))
    .WillOnce(Return())
    //! right button click
    .WillOnce(Return());

    //! [THEN] The selection shouldn't be changed
    EXPECT_CALL(*m_selection, elements())
    .WillRepeatedly(ReturnRef(selectElements));

    //! Note: the context menu itself is shown by NotationScene::event

    //! [WHEN] User pressed left mouse button with ShiftModifier on the new measure
    m_controller->mousePressEvent(make_mousePressEvent(notation::LeftButton, notation::ShiftModifier,
                                                       muse::PointF(100, 100)));

    //! [WHEN] User pressed right mouse button with NoModifier on the selected measure
    m_controller->mousePressEvent(make_mousePressEvent(notation::RightButton, notation::NoModifier,
                                                       muse::PointF(100, 100)));
}

/**
 * @brief Mouse_Press_On_Range_Context_Menu_New_Selection
 * @details The user pressed the right button on the new measure
 *          The selection should be changed, context menu should be opened for new measure
 */
TEST_F(NotationSceneInputControllerTests, Mouse_Press_On_Range_Context_Menu_New_Selection)
{
    //! [GIVEN] There is a test score
    engraving::MasterScore* score = engraving::ScoreRW::readScore(TEST_SCORE_PATH);

    //! [GIVEN] User selected a measure
    INotationInteraction::HitElementContext selectMeasureContext = hitMeasureContext(score, 0 /*first measure*/);

    //! [GIVEN] User pressed the right button on the selected measure, same context
    INotationInteraction::HitElementContext contextMenuOnMeasureContext = hitMeasureContext(score, 1 /*second measure*/);

    EXPECT_CALL(*m_interaction, hitElement(_, _))
    .WillOnce(Return(selectMeasureContext.element))
    //! right button click
    .WillOnce(Return(contextMenuOnMeasureContext.element));

    EXPECT_CALL(*m_interaction, hitStaff(_))
    .WillOnce(Return(selectMeasureContext.staff))
    //! right button click
    .WillOnce(Return(contextMenuOnMeasureContext.staff));

    EXPECT_CALL(*m_interaction, setHitElementContext(selectMeasureContext))
    .WillOnce(Return());
    EXPECT_CALL(*m_interaction, setHitElementContext(contextMenuOnMeasureContext))
    .WillOnce(Return());

    //! [GIVEN] No note enter mode, no playing
    EXPECT_CALL(*m_noteInput, isNoteInputMode())
    .WillRepeatedly(Return(false));

    EXPECT_CALL(*m_playback, isPlaying())
    .WillRepeatedly(Return(false));

    EXPECT_CALL(*m_selection, isRange())
    .WillRepeatedly(Return(true));

    //! [THEN] The selection should be changed
    std::vector<EngravingItem*> selectElements = { selectMeasureContext.element };
    EXPECT_CALL(*m_interaction, select(selectElements, _, _, _))
    .Times(1);

    std::vector<EngravingItem*> contextMenuSelectElements = { contextMenuOnMeasureContext.element };
    EXPECT_CALL(*m_interaction, select(contextMenuSelectElements, _, _, _))
    .WillOnce(Return(muse::make_ok()));

    EXPECT_CALL(*m_selection, elements())
    .WillOnce(ReturnRef(selectElements))
    .WillOnce(ReturnRef(contextMenuSelectElements));

    //! [GIVEN] New element is not in selected range at the moment that it is selected
    EXPECT_CALL(*m_selectionRange, containsItem(contextMenuOnMeasureContext.element, _))
    .WillOnce(Return(false));

    EXPECT_CALL(*m_playback, playElements(_))
    .Times(0);

    //! [THEN] We will seek each measures
    EXPECT_CALL(*m_playback, seekElement(selectMeasureContext.element))
    .WillOnce(Return());

    EXPECT_CALL(*m_playback, seekElement(contextMenuOnMeasureContext.element))
    .WillOnce(Return());

    //! Note: the context menu itself is shown by NotationScene::event

    //! [WHEN] User pressed left mouse button with ShiftModifier on the new measure
    m_controller->mousePressEvent(make_mousePressEvent(notation::LeftButton, notation::ShiftModifier,
                                                       muse::PointF(100, 100)));

    //! [WHEN] User pressed right mouse button with NoModifier on the selected measure
    m_controller->mousePressEvent(make_mousePressEvent(notation::RightButton, notation::NoModifier,
                                                       muse::PointF(100, 100)));
}

TEST_F(NotationSceneInputControllerTests, Drop_NeedsConfirmation_UserAgrees_DropsAfterTheAnswer)
{
    //! [GIVEN] Dropping the element needs a confirmation, and the user is asked
    ON_CALL(*m_interaction, canDropSingle(_)).WillByDefault(Return(Ret(int(Ret::Code::UnknownError), "Drop A?")));
    std::function<void(IInteractive::Button)> answer = givenTheUserIsAsked();

    int drops = 0;
    int endedDrops = 0;
    ON_CALL(*m_interaction, dropSingle(_, _, _))
    .WillByDefault([&drops, &endedDrops](const muse::PointF&, notation::KeyboardModifiers, const std::optional<InstrumentTemplate>&) {
        EXPECT_EQ(endedDrops, 0) << "the drop is not ended before the element is dropped";
        ++drops;
        return true;
    });
    ON_CALL(*m_interaction, endDrop()).WillByDefault([&endedDrops]() {
        ++endedDrops;
    });

    //! [WHEN] The element is dropped...
    dragOverAndLeave();

    //! [THEN] ...the drop is kept while the user is asked
    EXPECT_EQ(drops, 0);
    EXPECT_EQ(endedDrops, 0);

    //! [WHEN] The user agrees...
    answer(IInteractive::Button::Ok);

    //! [THEN] ...the element is dropped, and the drop is ended
    EXPECT_EQ(drops, 1);
    EXPECT_EQ(endedDrops, 1);
}

TEST_F(NotationSceneInputControllerTests, Drop_NeedsConfirmation_UserCancels_EndsTheDropAfterTheAnswer)
{
    //! [GIVEN] Dropping the element needs a confirmation, and the user is asked
    ON_CALL(*m_interaction, canDropSingle(_)).WillByDefault(Return(Ret(int(Ret::Code::UnknownError), "Drop A?")));
    std::function<void(IInteractive::Button)> answer = givenTheUserIsAsked();

    //! [THEN] Nothing is dropped
    EXPECT_CALL(*m_interaction, dropSingle(_, _, _)).Times(0);

    //! [WHEN] The element is dropped...
    int endedDrops = 0;
    ON_CALL(*m_interaction, endDrop()).WillByDefault([&endedDrops]() {
        ++endedDrops;
    });
    dragOverAndLeave();

    //! [THEN] ...the drop is kept while the user is asked
    EXPECT_EQ(endedDrops, 0);

    //! [WHEN] The user cancels...
    answer(IInteractive::Button::Cancel);

    //! [THEN] ...the drop is ended
    EXPECT_EQ(endedDrops, 1);
}

TEST_F(NotationSceneInputControllerTests, Drop_NoConfirmation_DropsAndEndsAtOnce)
{
    //! [GIVEN] Dropping the element needs no confirmation
    ON_CALL(*m_interaction, canDropSingle(_)).WillByDefault(Return(muse::make_ok()));

    //! [THEN] Nobody is asked, the element is dropped and the drop is ended at once
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(0);
    {
        InSequence seq;
        EXPECT_CALL(*m_interaction, dropSingle(_, _, _)).WillOnce(Return(true));
        EXPECT_CALL(*m_interaction, endDrop()).Times(1);
    }

    //! [WHEN] The element is dropped
    dragOverAndLeave();
}

TEST_F(NotationSceneInputControllerTests, Drop_NeedsConfirmation_AnotherDragIsNotStartedUntilTheAnswer)
{
    //! [GIVEN] A drop waits for the user's answer
    ON_CALL(*m_interaction, canDropSingle(_)).WillByDefault(Return(Ret(int(Ret::Code::UnknownError), "Drop A?")));
    std::function<void(IInteractive::Button)> answer = givenTheUserIsAsked();
    dragOverAndLeave();

    //! [THEN] Another element is not taken, it would replace the waiting drop
    EXPECT_CALL(*m_interaction, startDropSingle(_)).Times(0);

    //! [WHEN] Another element is dragged into the view...
    m_dragMimeData->setData(engraving::mimeSymbolFormat, muse::ByteArray("B"));
    DragDropEvent enterEvent = make_dragEvent(m_dragMimeData);
    m_controller->dragEnterEvent(enterEvent);

    //! [THEN] ...it is ignored
    EXPECT_FALSE(enterEvent.isAccepted());

    answer(IInteractive::Button::Cancel);
}

TEST_F(NotationSceneInputControllerTests, Drop_NeedsConfirmation_NotationClosedBeforeTheAnswer_DoesNothing)
{
    //! [GIVEN] A drop waits for the user's answer, in a notation that is closed before the answer
    auto closedInteraction = std::make_shared<NiceMock<NotationInteractionMock> >();
    ON_CALL(*closedInteraction, canDropSingle(_)).WillByDefault(Return(Ret(int(Ret::Code::UnknownError), "Drop A?")));
    ON_CALL(*m_notation, interaction()).WillByDefault([&closedInteraction]() {
        return closedInteraction;
    });

    std::function<void(IInteractive::Button)> answer = givenTheUserIsAsked();
    dragOverAndLeave();

    std::weak_ptr<NotationInteractionMock> released = closedInteraction;
    closedInteraction.reset();

    //! [THEN] The waiting drop doesn't keep the interaction of the closed notation alive
    EXPECT_TRUE(released.expired());

    //! [WHEN] The user agrees...
    //! [THEN] ...nothing is dropped into the closed notation (and nothing is accessed)
    answer(IInteractive::Button::Ok);
}

TEST_F(NotationSceneInputControllerTests, Drop_InstrumentChange_UserChoosesAnInstrument_DropsItWithTheInstrument)
{
    //! [GIVEN] An instrument change is dropped, and the user is asked for the instrument
    ON_CALL(*m_interaction, canDropSingle(_)).WillByDefault(Return(muse::make_ok()));
    ON_CALL(*m_interaction, isDroppingInstrumentChange()).WillByDefault(Return(true));
    std::shared_ptr<async::Promise<InstrumentTemplate>::Reject> reject;
    auto resolve = givenTheUserIsAskedForAnInstrument(reject);

    InstrumentTemplate flute;
    flute.id = u"flute";

    int drops = 0;
    int endedDrops = 0;
    ON_CALL(*m_interaction, dropSingle(_, _, _))
    .WillByDefault([&drops, &endedDrops](const muse::PointF&, notation::KeyboardModifiers,
                                         const std::optional<InstrumentTemplate>& instrument) {
        EXPECT_EQ(endedDrops,
                  0) << "the drop is not ended before the element is dropped";
        EXPECT_TRUE(instrument.has_value()) << "an instrument change is dropped with the chosen instrument";
        EXPECT_EQ(instrument.value_or(InstrumentTemplate()).id, u"flute");
        ++drops;
        return true;
    });
    ON_CALL(*m_interaction, endDrop()).WillByDefault([&endedDrops]() {
        ++endedDrops;
    });

    //! [WHEN] The element is dropped...
    dragOverAndLeave();

    //! [THEN] ...the drop is kept while the user is asked
    EXPECT_EQ(drops, 0);
    EXPECT_EQ(endedDrops, 0);

    //! [WHEN] The user chooses an instrument...
    (void)(*resolve)(flute);
    processMessages();

    //! [THEN] ...the element is dropped with that instrument, and the drop is ended
    EXPECT_EQ(drops, 1);
    EXPECT_EQ(endedDrops, 1);
}

TEST_F(NotationSceneInputControllerTests, Drop_InstrumentChange_UserCancels_EndsTheDropAfterTheAnswer)
{
    //! [GIVEN] An instrument change is dropped, and the user is asked for the instrument
    ON_CALL(*m_interaction, canDropSingle(_)).WillByDefault(Return(muse::make_ok()));
    ON_CALL(*m_interaction, isDroppingInstrumentChange()).WillByDefault(Return(true));
    std::shared_ptr<async::Promise<InstrumentTemplate>::Reject> reject;
    givenTheUserIsAskedForAnInstrument(reject);

    //! [THEN] Nothing is dropped
    EXPECT_CALL(*m_interaction, dropSingle(_, _, _)).Times(0);

    int endedDrops = 0;
    ON_CALL(*m_interaction, endDrop()).WillByDefault([&endedDrops]() {
        ++endedDrops;
    });

    //! [WHEN] The element is dropped...
    dragOverAndLeave();

    //! [THEN] ...the drop is kept while the user is asked
    EXPECT_EQ(endedDrops, 0);

    //! [WHEN] The user cancels...
    (void)(*reject)(int(Ret::Code::Cancel), "");
    processMessages();

    //! [THEN] ...the drop is ended
    EXPECT_EQ(endedDrops, 1);
}

TEST_F(NotationSceneInputControllerTests, Drop_InstrumentChange_NotationClosedBeforeTheAnswer_DoesNothing)
{
    //! [GIVEN] An instrument change is dropped into a notation that is closed before the answer
    auto closedInteraction = std::make_shared<NiceMock<NotationInteractionMock> >();
    ON_CALL(*closedInteraction, canDropSingle(_)).WillByDefault(Return(muse::make_ok()));
    ON_CALL(*closedInteraction, isDroppingInstrumentChange()).WillByDefault(Return(true));
    ON_CALL(*m_notation, interaction()).WillByDefault([&closedInteraction]() {
        return closedInteraction;
    });

    std::shared_ptr<async::Promise<InstrumentTemplate>::Reject> reject;
    auto resolve = givenTheUserIsAskedForAnInstrument(reject);
    dragOverAndLeave();

    std::weak_ptr<NotationInteractionMock> released = closedInteraction;
    closedInteraction.reset();

    //! [THEN] The waiting drop doesn't keep the interaction of the closed notation alive
    EXPECT_TRUE(released.expired());

    //! [WHEN] The user chooses an instrument
    //! [THEN] Nothing is dropped into the closed notation (and nothing is accessed)
    (void)(*resolve)(InstrumentTemplate());
    processMessages();
}

TEST_F(NotationSceneInputControllerTests, Drop_InstrumentChangeNeedsConfirmation_UserAgrees_ThenChoosesTheInstrument)
{
    //! [GIVEN] Dropping an instrument change needs a confirmation, and then its instrument
    ON_CALL(*m_interaction, isDroppingInstrumentChange()).WillByDefault(Return(true));
    ON_CALL(*m_interaction, canDropSingle(_)).WillByDefault(Return(Ret(int(Ret::Code::UnknownError), "Drop A?")));
    std::function<void(IInteractive::Button)> answer = givenTheUserIsAsked();
    std::shared_ptr<async::Promise<InstrumentTemplate>::Reject> reject;
    auto resolve = givenTheUserIsAskedForAnInstrument(reject);

    InstrumentTemplate flute;
    flute.id = u"flute";

    int drops = 0;
    ON_CALL(*m_interaction, dropSingle(_, _, _))
    .WillByDefault([&drops](const muse::PointF&, notation::KeyboardModifiers, const std::optional<InstrumentTemplate>& instrument) {
        EXPECT_EQ(instrument.value_or(InstrumentTemplate()).id, u"flute");
        ++drops;
        return true;
    });

    //! [WHEN] The element is dropped
    dragOverAndLeave();

    //! [THEN] The instrument is not asked before the confirmation
    EXPECT_EQ(m_instrumentQuestions, 0);

    //! [WHEN] The user agrees
    answer(IInteractive::Button::Ok);

    //! [THEN] The instrument is asked, and nothing is dropped until it is chosen
    EXPECT_EQ(m_instrumentQuestions, 1);
    EXPECT_EQ(drops, 0);

    //! [WHEN] The user chooses an instrument
    (void)(*resolve)(flute);
    processMessages();

    //! [THEN] The element is dropped once, with that instrument
    EXPECT_EQ(drops, 1);
}

TEST_F(NotationSceneInputControllerTests, Drop_InstrumentChangeNeedsConfirmation_UserCancels_DoesNotAskTheInstrument)
{
    //! [GIVEN] Dropping an instrument change needs a confirmation
    ON_CALL(*m_interaction, isDroppingInstrumentChange()).WillByDefault(Return(true));
    ON_CALL(*m_interaction, canDropSingle(_)).WillByDefault(Return(Ret(int(Ret::Code::UnknownError), "Drop A?")));
    std::function<void(IInteractive::Button)> answer = givenTheUserIsAsked();

    //! [THEN] Neither the instrument is asked, nor anything dropped, and the drop is ended
    EXPECT_CALL(*m_selectInstrumentScenario, selectInstrument(_)).Times(0);
    EXPECT_CALL(*m_interaction, dropSingle(_, _, _)).Times(0);

    int endedDrops = 0;
    ON_CALL(*m_interaction, endDrop()).WillByDefault([&endedDrops]() {
        ++endedDrops;
    });

    //! [WHEN] The element is dropped, and the user cancels
    dragOverAndLeave();
    answer(IInteractive::Button::Cancel);

    EXPECT_EQ(endedDrops, 1);
}

TEST_F(NotationSceneInputControllerTests, TripleClick_PressSoonAfterDoubleClickInTheText_SelectsAllText)
{
    //! [GIVEN] The text is being edited, the double click interval is long
    ON_CALL(*m_interaction, isTextEditingStarted()).WillByDefault(Return(true));
    ON_CALL(*m_notationViewConfiguration, doubleClickIntervalMs()).WillByDefault(Return(60000));

    {
        InSequence seq;

        //! [THEN] The double click selects the word, the next press selects all the text
        EXPECT_CALL(*m_interaction, selectText(mu::engraving::SelectTextType::Word)).Times(1);
        EXPECT_CALL(*m_interaction, selectText(mu::engraving::SelectTextType::All)).Times(1);
    }

    //! [WHEN] Double click and then press
    m_controller->mouseDoubleClickEvent(PointerEvent());
    m_controller->mousePressEvent(make_mousePressEvent(notation::LeftButton));
}

TEST_F(NotationSceneInputControllerTests, TripleClick_PressAfterTheDoubleClickInterval_DoesNotSelectAllText)
{
    //! [GIVEN] The text is being edited, the double click interval is over at once
    ON_CALL(*m_interaction, isTextEditingStarted()).WillByDefault(Return(true));
    ON_CALL(*m_notationViewConfiguration, doubleClickIntervalMs()).WillByDefault(Return(0));

    //! [GIVEN] Nothing is selected, the press goes the usual way
    const std::vector<EngravingItem*> noElements;
    ON_CALL(*m_selection, elements()).WillByDefault(ReturnRef(noElements));

    //! [THEN] Only the double click selects the word
    EXPECT_CALL(*m_interaction, selectText(mu::engraving::SelectTextType::Word)).Times(1);
    EXPECT_CALL(*m_interaction, selectText(mu::engraving::SelectTextType::All)).Times(0);

    //! [WHEN] Double click and then press
    m_controller->mouseDoubleClickEvent(PointerEvent());
    m_controller->mousePressEvent(make_mousePressEvent(notation::LeftButton));
}

TEST_F(NotationSceneInputControllerTests, TextCursorRect_TextIsNotEdited_ProvidesNothing)
{
    //! [GIVEN] The text is not being edited
    ON_CALL(*m_interaction, isTextEditingStarted()).WillByDefault(Return(false));

    //! [THEN] There is no cursor of the text
    EXPECT_FALSE(m_controller->textCursorRect().has_value());
}

// The inputs by the types of the events

namespace {
class NotationContextConfigurationMock : public INotationContextConfiguration
{
public:
    MOCK_METHOD(double, guiScaling, (), (const, override));
    MOCK_METHOD(double, notationScaling, (), (const, override));
    MOCK_METHOD(double, scalingFromZoomPercentage, (int), (const, override));
    MOCK_METHOD(int, zoomPercentageFromScaling, (double), (const, override));
};
}

//! NOTE The pinch asks the view to scale by the factor at the center of the gesture
class NotationSceneInputControllerPinchTests : public NotationSceneInputControllerTests
{
public:
    void SetUp() override
    {
        NotationSceneInputControllerTests::SetUp();

        m_iocCtx = std::make_shared<modularity::Context>(1);

        auto contextConfiguration = std::make_shared<NiceMock<NotationContextConfigurationMock> >();
        ON_CALL(*contextConfiguration, scalingFromZoomPercentage(_)).WillByDefault([](int percentage) {
            return percentage / 100.0;
        });
        modularity::ioc(m_iocCtx)->registerExport<INotationContextConfiguration>("tests", contextConfiguration);

        ON_CALL(*m_configuration, possibleZoomPercentageList()).WillByDefault(Return(std::vector<int> { 25, 100, 400 }));
        modularity::globalIoc()->registerExport<INotationConfiguration>("tests", m_configuration);

        m_pinchViewController = std::make_shared<NotationViewController>(&m_view, m_iocCtx);
        m_pinchViewController->init();

        m_pinchViewInputController = std::make_shared<NotationViewInputController>(&m_view, m_iocCtx);
        m_pinchSceneController = std::make_shared<NotationSceneController>(&m_scene, m_iocCtx);
        m_pinchController = std::make_shared<NotationSceneInputController>(&m_scene,
                                                                           m_pinchViewInputController, m_iocCtx);
    }

    void TearDown() override
    {
        m_pinchController.reset();
        m_pinchSceneController.reset();
        m_pinchViewInputController.reset();
        m_pinchViewController.reset();
        modularity::globalIoc()->unregister<INotationConfiguration>("tests");
        modularity::removeIoC(m_iocCtx);

        NotationSceneInputControllerTests::TearDown();
    }

    static PinchEvent make_pinchEvent(PinchEvent::Type type, double scaleFactor, const PointF& pos)
    {
        PinchEvent ev;
        ev.type = type;
        ev.scaleFactor = scaleFactor;
        ev.position = pos;
        return ev;
    }

    modularity::ContextPtr m_iocCtx;
    std::shared_ptr<NotationViewController> m_pinchViewController;
    std::shared_ptr<NotationViewInputController> m_pinchViewInputController;
    std::shared_ptr<NotationSceneController> m_pinchSceneController;
    std::shared_ptr<NotationSceneInputController> m_pinchController;
};

TEST_F(NotationSceneInputControllerPinchTests, Pinch_Update_ScalesTheViewAtTheCenterOfTheGesture)
{
    //! [THEN] The view is scaled by the factor at the center of the gesture
    EXPECT_CALL(m_view, scaleBy(1.5, PointF(10, 20))).Times(1);

    //! [WHEN] The pinch is updated by 1.5
    PinchEvent event = make_pinchEvent(PinchEvent::Type::Update, 1.5, PointF(10, 20));
    m_pinchController->pinchEvent(event);

    EXPECT_TRUE(event.isAccepted());
}

TEST_F(NotationSceneInputControllerPinchTests, Pinch_BeginAndEnd_DoNotScaleTheView)
{
    //! [THEN] The view is not scaled
    EXPECT_CALL(m_view, scaleBy(_, _)).Times(0);

    //! [WHEN] The pinch begins and ends
    PinchEvent begin = make_pinchEvent(PinchEvent::Type::Begin, 1.5, PointF(10, 20));
    PinchEvent end = make_pinchEvent(PinchEvent::Type::End, 1.5, PointF(10, 20));
    m_pinchController->pinchEvent(begin);
    m_pinchController->pinchEvent(end);
}

TEST_F(NotationSceneInputControllerPinchTests, Pinch_Update_PassesTheFactorToTheView)
{
    //! [THEN] The factor is passed to the view, the view applies the possible zoom
    EXPECT_CALL(m_view, scaleBy(10.0, PointF(10, 20))).Times(1);

    //! [WHEN] The pinch is updated by 10
    PinchEvent event = make_pinchEvent(PinchEvent::Type::Update, 10.0, PointF(10, 20));
    m_pinchController->pinchEvent(event);
}

TEST_F(NotationSceneInputControllerTests, ContextMenu_Mouse_ShowsTheMenuAtThePointer)
{
    //! [GIVEN] Nothing is hit or selected
    INotationInteraction::HitElementContext noContext;
    ON_CALL(*m_interaction, hitElementContext()).WillByDefault(ReturnRef(noContext));

    //! [THEN] The menu is shown at the pointer
    EXPECT_CALL(m_scene, showElementContextMenu(ElementType::PAGE, std::optional<PointF>(PointF(10, 20)))).Times(1);

    //! [WHEN] The menu is requested by the mouse
    ContextMenuEvent event;
    event.reason = ContextMenuEvent::Reason::Mouse;
    event.position = PointF(10, 20);
    m_controller->contextMenuEvent(event);

    EXPECT_TRUE(event.isAccepted());
}

TEST_F(NotationSceneInputControllerTests, ContextMenu_Keyboard_ShowsTheMenuOfTheRangeAtTheRange)
{
    //! [GIVEN] The range is selected, its first area is at (0, 0, 10, 10), shown at (50, 60) in the view
    INotationInteraction::HitElementContext noContext;
    ON_CALL(*m_interaction, hitElementContext()).WillByDefault(ReturnRef(noContext));
    ON_CALL(*m_selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*m_selectionRange, boundingArea()).WillByDefault(Return(std::vector<RectF> { RectF(0, 0, 10, 10) }));
    ON_CALL(m_view, fromLogical(PointF(5, 5))).WillByDefault(Return(PointF(50, 60)));

    //! [THEN] The menu of the measures is shown at the range
    EXPECT_CALL(m_scene, showElementContextMenu(ElementType::MEASURE, std::optional<PointF>(PointF(50, 60)))).Times(1);

    //! [WHEN] The menu is requested by the keyboard (no position)
    ContextMenuEvent event;
    event.reason = ContextMenuEvent::Reason::Keyboard;
    m_controller->contextMenuEvent(event);
}

TEST_F(NotationSceneInputControllerTests, ContextMenu_MouseAfterTheRightClickInTheNoteInput_IsNotShown)
{
    //! [GIVEN] The note input, the right click removes the note
    auto commandDispatcher = std::make_shared<NiceMock<muse::rcommand::CommandDispatcherMock> >();
    ON_CALL(*commandDispatcher, dispatch(_, _)).WillByDefault([](const muse::rcommand::Request& request, bool) {
        return async::make_promise<muse::rcommand::Response>([request](auto resolve) {
            return resolve(muse::rcommand::make_response(request, muse::make_ok()));
        });
    });
    m_controller->commandDispatcher.set(commandDispatcher);
    ON_CALL(*m_noteInput, isNoteInputMode()).WillByDefault(Return(true));
    m_controller->mousePressEvent(make_mousePressEvent(notation::RightButton));

    //! [THEN] The menu of the mouse that follows the click is not shown
    EXPECT_CALL(m_scene, showElementContextMenu(_, _)).Times(0);

    //! [WHEN] The platform sends the menu of the mouse
    ContextMenuEvent event;
    event.reason = ContextMenuEvent::Reason::Mouse;
    event.position = PointF(100, 100);
    m_controller->contextMenuEvent(event);

    //! [THEN] The event is still handled
    EXPECT_TRUE(event.isAccepted());
}

TEST_F(NotationSceneInputControllerTests, NotationChanged_DuringTheDrag_FinishesItOnTheNotationWhereItStarted)
{
    //! [GIVEN] The controller follows the notation of the view
    async::Notification viewNotationChanged;
    ON_CALL(m_view, notationChanged()).WillByDefault(Return(viewNotationChanged));
    m_controller->init();

    //! [GIVEN] An element of the notation is dragged
    ON_CALL(*m_interaction, isDragStarted()).WillByDefault(Return(true));

    //! [THEN] The drag is finished on the notation where it started
    EXPECT_CALL(*m_interaction, endDrag()).Times(1);

    //! [WHEN] The view gets another notation
    auto otherInteraction = std::make_shared<NiceMock<NotationInteractionMock> >();
    auto otherNotation = std::make_shared<NiceMock<NotationMock> >();
    ON_CALL(*otherNotation, interaction()).WillByDefault(Return(otherInteraction));
    ON_CALL(m_view, notation()).WillByDefault(Return(otherNotation));
    viewNotationChanged.notify();

    //! [THEN] The cancel doesn't finish anything on the other notation
    EXPECT_CALL(*otherInteraction, endDrag()).Times(0);

    PointerEvent cancel = make_mousePressEvent(notation::LeftButton);
    cancel.type = PointerEvent::Type::Cancel;
    m_controller->pointerEvent(cancel);
}

TEST_F(NotationSceneInputControllerTests, PointerCancel_DuringTheDrag_StopsItWithoutTheClick)
{
    //! [GIVEN] The touch on the empty place is moved: the canvas is dragged
    const std::vector<EngravingItem*> noElements;
    ON_CALL(*m_selection, elements()).WillByDefault(ReturnRef(noElements));
    INotationInteraction::HitElementContext noContext;
    ON_CALL(*m_interaction, hitElementContext()).WillByDefault(ReturnRef(noContext));

    PointerEvent press = make_mousePressEvent(notation::LeftButton);
    press.device = PointerEvent::Device::Touch;
    m_controller->pointerEvent(press);

    PointerEvent move = press;
    move.type = PointerEvent::Type::Move;
    move.position = PointF(150, 150);
    EXPECT_CALL(m_view, moveCanvas(_, _)).Times(1);
    m_controller->pointerEvent(move);

    //! [GIVEN] An element is dragged by the interaction (e.g. the touch started on it)
    ON_CALL(*m_interaction, isDragStarted()).WillByDefault(Return(true));

    //! [THEN] The drag is finished as it is
    EXPECT_CALL(*m_interaction, endDrag()).Times(1);

    //! [WHEN] The platform cancels the touch (e.g. it became a system gesture)
    PointerEvent cancel = press;
    cancel.type = PointerEvent::Type::Cancel;
    m_controller->pointerEvent(cancel);

    //! [THEN] The next moves and the release do nothing: no canvas drag, no click
    ON_CALL(*m_interaction, isDragStarted()).WillByDefault(Return(false));
    EXPECT_CALL(m_view, moveCanvas(_, _)).Times(0);
    EXPECT_CALL(*m_interaction, clearSelection()).Times(0);
    EXPECT_CALL(*m_interaction, select(_, _, _, _)).Times(0);

    move.position = PointF(200, 200);
    m_controller->pointerEvent(move);

    PointerEvent release = move;
    release.type = PointerEvent::Type::Release;
    m_controller->pointerEvent(release);
}

TEST_F(NotationSceneInputControllerTests, Mouse_Drag_InsideTheFrame_MovesTheCanvas)
{
    //! [GIVEN] There is a test score with a vertical frame
    engraving::MasterScore* score = engraving::ScoreRW::readScore(TEST_SCORE_PATH);
    engraving::VBox* frame = engraving::Factory::createVBox(score);

    INotationInteraction::HitElementContext context;
    context.element = frame;
    std::vector<EngravingItem*> selectedElements { frame };

    ON_CALL(*m_interaction, hitElement(_, _)).WillByDefault(Return(frame));
    ON_CALL(*m_interaction, hitElementContext()).WillByDefault(ReturnRef(context));
    ON_CALL(*m_selection, element()).WillByDefault(Return(frame));
    ON_CALL(*m_selection, elements()).WillByDefault(ReturnRef(selectedElements));
    ON_CALL(*m_selection, isRange()).WillByDefault(Return(false));

    //! [GIVEN] The press is not on the resize handle of the frame
    ON_CALL(*m_interaction, isHitGrip(_)).WillByDefault(Return(false));

    //! [GIVEN] Selecting the frame started editing with its default grip
    ON_CALL(*m_interaction, isEditingElement()).WillByDefault(Return(true));
    ON_CALL(*m_interaction, isGripEditStarted()).WillByDefault(Return(true));

    //! [THEN] The frame is not dragged (it would be resized): the canvas moves instead
    EXPECT_CALL(*m_interaction, startDrag(_, _, _, _)).Times(0);
    EXPECT_CALL(*m_interaction, drag(_, _, _, _)).Times(0);
    EXPECT_CALL(m_view, moveCanvas(_, _)).Times(1);

    //! [WHEN] The user presses the left mouse button inside the frame and drags
    PointerEvent press = make_mousePressEvent(notation::LeftButton);
    m_controller->pointerEvent(press);

    PointerEvent move = press;
    move.type = PointerEvent::Type::Move;
    move.position = PointF(100, 120);
    m_controller->pointerEvent(move);
}

TEST_F(NotationSceneInputControllerTests, Mouse_Drag_TheFrameGrip_ResizesTheFrame)
{
    //! [GIVEN] There is a test score with a selected vertical frame
    engraving::MasterScore* score = engraving::ScoreRW::readScore(TEST_SCORE_PATH);
    engraving::VBox* frame = engraving::Factory::createVBox(score);
    frame->setSelected(true);

    INotationInteraction::HitElementContext context;
    context.element = frame;
    std::vector<EngravingItem*> selectedElements { frame };

    ON_CALL(*m_interaction, hitElement(_, _)).WillByDefault(Return(frame));
    ON_CALL(*m_interaction, hitElementContext()).WillByDefault(ReturnRef(context));
    ON_CALL(*m_selection, element()).WillByDefault(Return(frame));
    ON_CALL(*m_selection, elements()).WillByDefault(ReturnRef(selectedElements));
    ON_CALL(*m_selection, isRange()).WillByDefault(Return(false));

    //! [GIVEN] The press is on the resize handle of the frame
    ON_CALL(*m_interaction, isHitGrip(_)).WillByDefault(Return(true));
    ON_CALL(*m_interaction, isEditingElement()).WillByDefault(Return(true));
    ON_CALL(*m_interaction, isGripEditStarted()).WillByDefault(Return(true));

    //! [THEN] The grip is dragged and the canvas does not move
    EXPECT_CALL(*m_interaction, startEditGrip(_)).Times(1);
    EXPECT_CALL(*m_interaction, drag(_, _, _, _)).Times(1);
    EXPECT_CALL(m_view, moveCanvas(_, _)).Times(0);

    //! [WHEN] The user presses the left mouse button on the handle and drags
    PointerEvent press = make_mousePressEvent(notation::LeftButton);
    m_controller->pointerEvent(press);

    PointerEvent move = press;
    move.type = PointerEvent::Type::Move;
    move.position = PointF(100, 120);
    m_controller->pointerEvent(move);
}
