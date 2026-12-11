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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */
#include <gmock/gmock.h>

#include "modularity/ioc.h"

#include "engraving/dom/masterscore.h"
#include "engraving/dom/measurebase.h"
#include "engraving/dom/mscore.h"
#include "engraving/tests/utils/scorerw.h"

#include "notation/view/internal/notationviewcontroller.h"
#include "notation/view/internal/notationscenecontroller.h"

#include "notation/tests/mocks/notationcommandscontrollermock.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/tests/mocks/notationelementsmock.h"
#include "notation/tests/mocks/notationinteractionmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationpaintingmock.h"
#include "notation/tests/mocks/notationscenemock.h"
#include "notation/tests/mocks/notationselectionmock.h"
#include "notation/tests/mocks/notationstylemock.h"
#include "notation/tests/mocks/notationviewmock.h"
#include "notation/tests/mocks/notationviewstatemock.h"

using namespace ::testing;
using namespace muse;
using namespace mu::engraving;
using namespace mu::notation;

namespace {
const String TEST_SCORE_PATH(u"data/test.mscx");
const std::string TEST_MODULE("notation_utests");
const modularity::IoCID TEST_CONTEXT_ID = 1;

constexpr double VIEW_WIDTH = 800.0;
constexpr double VIEW_HEIGHT = 600.0;

//! NOTE The scaling is the zoom percentage / 100
class NotationContextConfigurationMock : public INotationContextConfiguration
{
public:
    MOCK_METHOD(double, guiScaling, (), (const, override));
    MOCK_METHOD(double, notationScaling, (), (const, override));
    MOCK_METHOD(double, scalingFromZoomPercentage, (int), (const, override));
    MOCK_METHOD(int, zoomPercentageFromScaling, (double), (const, override));
};
}

class Notation_NotationViewControllerTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        m_contextConfiguration = std::make_shared<NiceMock<NotationContextConfigurationMock> >();
        ON_CALL(*m_contextConfiguration, scalingFromZoomPercentage(_)).WillByDefault([](int percentage) {
            return percentage / 100.0;
        });
        ON_CALL(*m_contextConfiguration, zoomPercentageFromScaling(_)).WillByDefault([](double scaling) {
            return static_cast<int>(std::lround(scaling * 100.0));
        });
        modularity::ioc(m_iocCtx)->registerExport<INotationContextConfiguration>(TEST_MODULE, m_contextConfiguration);

        m_commandsController = std::make_shared<NiceMock<NotationCommandsControllerMock> >();
        modularity::ioc(m_iocCtx)->registerExport<INotationCommandsController>(TEST_MODULE, m_commandsController);

        m_configuration = std::make_shared<NiceMock<NotationConfigurationMock> >();
        ON_CALL(*m_configuration, possibleZoomPercentageList()).WillByDefault(Return(std::vector<int> { 50, 100, 200 }));
        ON_CALL(*m_configuration, canvasOrientation()).WillByDefault(Return(ValCh<muse::Orientation> { muse::Orientation::Horizontal }));
        modularity::globalIoc()->registerExport<INotationConfiguration>(TEST_MODULE, m_configuration);

        m_selection = std::make_shared<NiceMock<NotationSelectionMock> >();
        ON_CALL(*m_selection, isNone()).WillByDefault(Return(true));

        m_interaction = std::make_shared<NiceMock<NotationInteractionMock> >();
        ON_CALL(*m_interaction, selection()).WillByDefault(Return(m_selection));

        m_style = std::make_shared<NiceMock<NotationStyleMock> >();
        ON_CALL(*m_style, styleValue(_)).WillByDefault([this](const StyleId& id) -> const PropertyValue& {
            return id == StyleId::pageHeight ? m_pageHeight : m_pageWidth;
        });

        m_viewState = std::make_shared<NiceMock<NotationViewStateMock> >();
        m_painting = std::make_shared<NiceMock<NotationPaintingMock> >();
        m_elements = std::make_shared<NiceMock<NotationElementsMock> >();

        m_notation = std::make_shared<NiceMock<NotationMock> >();
        ON_CALL(*m_notation, interaction()).WillByDefault(Return(m_interaction));
        ON_CALL(*m_notation, style()).WillByDefault(Return(m_style));
        ON_CALL(*m_notation, viewState()).WillByDefault(Return(m_viewState));
        ON_CALL(*m_notation, painting()).WillByDefault(Return(m_painting));
        ON_CALL(*m_notation, elements()).WillByDefault(Return(m_elements));
        ON_CALL(*m_notation, viewMode()).WillByDefault(Return(ViewMode::PAGE));

        ON_CALL(m_view, notation()).WillByDefault(Return(m_notation));
        ON_CALL(m_view, viewSize()).WillByDefault(Return(SizeF(VIEW_WIDTH, VIEW_HEIGHT)));
        ON_CALL(m_view, setViewSize(SizeF(VIEW_WIDTH, VIEW_HEIGHT))).WillByDefault(Return());
        ON_CALL(m_view, currentScaling()).WillByDefault(Return(1.0));

        m_controller = std::make_unique<NotationViewController>(&m_view, m_iocCtx);
        m_sceneController = std::make_unique<NotationSceneController>(&m_scene, m_controller.get(), m_iocCtx);
    }

    void TearDown() override
    {
        m_sceneController.reset();
        m_controller.reset();

        modularity::globalIoc()->unregister<INotationConfiguration>(TEST_MODULE);
        modularity::removeIoC(m_iocCtx);
    }

    //! NOTE The page is much bigger than the view, so the fitting zoom is below 50%
    void givenTheZoomFrom1Percent()
    {
        ON_CALL(*m_configuration, possibleZoomPercentageList()).WillByDefault(Return(std::vector<int> { 1, 100, 200 }));
    }

    //! NOTE The page with the gaps around it, in the logical units, as the controller fits it into the view
    static double pageWithGaps(double inches)
    {
        return inches * DPI + 2 * MScore::horizontalPageGapOdd;
    }

    modularity::ContextPtr m_iocCtx;
    std::shared_ptr<NotationContextConfigurationMock> m_contextConfiguration;
    std::shared_ptr<NotationCommandsControllerMock> m_commandsController;
    std::shared_ptr<NotationConfigurationMock> m_configuration;
    std::shared_ptr<NotationSelectionMock> m_selection;
    std::shared_ptr<NotationInteractionMock> m_interaction;
    std::shared_ptr<NotationStyleMock> m_style;
    std::shared_ptr<NotationViewStateMock> m_viewState;
    std::shared_ptr<NotationPaintingMock> m_painting;
    std::shared_ptr<NotationElementsMock> m_elements;
    std::shared_ptr<NotationMock> m_notation;
    NiceMock<NotationViewMock> m_view;
    NiceMock<NotationSceneMock> m_scene;

    PropertyValue m_pageWidth = 8.5;
    PropertyValue m_pageHeight = 11.0;

    std::unique_ptr<NotationViewController> m_controller;
    std::unique_ptr<NotationSceneController> m_sceneController;
};

TEST_F(Notation_NotationViewControllerTests, Init_NotReadonly_ReceivesTheCommandsOfTheView)
{
    //! [THEN] The scene controller receives the commands of the view
    EXPECT_CALL(*m_commandsController, setSceneController(m_sceneController.get())).Times(1);

    //! [WHEN] The scene of the not readonly view is inited
    m_sceneController->init();
}

TEST_F(Notation_NotationViewControllerTests, Init_Readonly_DoesNotReceiveTheCommandsOfTheView)
{
    //! [THEN] The readonly view doesn't receive the commands
    EXPECT_CALL(*m_commandsController, setSceneController(_)).Times(0);

    //! [WHEN] The scene of the readonly view is inited
    m_controller->setReadonly(true);
    m_sceneController->init();
}

TEST_F(Notation_NotationViewControllerTests, Deinit_AnotherControllerReceivesTheCommands_KeepsIt)
{
    //! [GIVEN] Another scene controller receives the commands
    NotationViewController anotherView(&m_view, m_iocCtx);
    NotationSceneController another(&m_scene, &anotherView, m_iocCtx);
    ON_CALL(*m_commandsController, sceneController()).WillByDefault(Return(&another));

    //! [THEN] It still receives them
    EXPECT_CALL(*m_commandsController, setSceneController(_)).Times(0);

    //! [WHEN] This scene controller is deinited
    m_sceneController->deinit();
}

TEST_F(Notation_NotationViewControllerTests, Deinit_ThisControllerReceivesTheCommands_StopsReceivingThem)
{
    //! [GIVEN] This scene controller receives the commands
    ON_CALL(*m_commandsController, sceneController()).WillByDefault(Return(m_sceneController.get()));

    //! [THEN] Nobody receives them
    EXPECT_CALL(*m_commandsController, setSceneController(nullptr)).Times(1);

    //! [WHEN] This scene controller is deinited
    m_sceneController->deinit();
}

TEST_F(Notation_NotationViewControllerTests, ZoomIn_NoSelection_ZoomsToTheNextZoomAtTheCenterOfTheView)
{
    //! [GIVEN] The zoom 100%, nothing is selected
    m_controller->init();

    //! [THEN] The view is zoomed to 200% at its center
    EXPECT_CALL(m_view, setScaling(2.0, PointF(VIEW_WIDTH / 2, VIEW_HEIGHT / 2), true)).Times(1);

    //! [WHEN] Zoom in
    m_controller->zoomIn();
}

TEST_F(Notation_NotationViewControllerTests, ZoomOut_WithSelection_ZoomsToThePreviousZoomAtTheSelection)
{
    //! [GIVEN] The zoom 100%, the selection is at (100, 50) in the view
    m_controller->init();
    ON_CALL(*m_selection, isNone()).WillByDefault(Return(false));
    ON_CALL(*m_selection, canvasBoundingRect()).WillByDefault(Return(RectF(0, 0, 20, 10)));
    ON_CALL(m_view, fromLogical(PointF(10, 5))).WillByDefault(Return(PointF(100, 50)));

    //! [THEN] The view is zoomed to 50% at the selection
    EXPECT_CALL(m_view, setScaling(0.5, PointF(100, 50), true)).Times(1);

    //! [WHEN] Zoom out
    m_controller->zoomOut();
}

TEST_F(Notation_NotationViewControllerTests, ZoomIn_SelectionOutsideTheView_ZoomsAtTheNearestPointOfTheView)
{
    //! [GIVEN] The selection is to the left of and below the view
    m_controller->init();
    ON_CALL(*m_selection, isNone()).WillByDefault(Return(false));
    ON_CALL(m_view, fromLogical(An<const PointF&>())).WillByDefault(Return(PointF(-100, 1000)));

    //! [THEN] The view is zoomed at its nearest point
    EXPECT_CALL(m_view, setScaling(2.0, PointF(0, VIEW_HEIGHT), true)).Times(1);

    //! [WHEN] Zoom in
    m_controller->zoomIn();
}

TEST_F(Notation_NotationViewControllerTests, ZoomIn_MaxZoom_StaysAtTheMaxZoom)
{
    //! [GIVEN] The zoom is at max
    m_controller->init();
    ON_CALL(m_view, currentScaling()).WillByDefault(Return(2.0));

    //! [THEN] The zoom stays at max
    EXPECT_CALL(m_view, setScaling(2.0, _, true)).Times(1);

    //! [WHEN] Zoom in
    m_controller->zoomIn();
}

TEST_F(Notation_NotationViewControllerTests, ZoomOut_MinZoom_StaysAtTheMinZoom)
{
    //! [GIVEN] The zoom is at min
    m_controller->init();
    ON_CALL(m_view, currentScaling()).WillByDefault(Return(0.5));

    //! [THEN] The zoom stays at min
    EXPECT_CALL(m_view, setScaling(0.5, _, true)).Times(1);

    //! [WHEN] Zoom out
    m_controller->zoomOut();
}

TEST_F(Notation_NotationViewControllerTests, SetZoom_AboveTheMax_SetsTheMax)
{
    m_controller->init();

    //! [THEN] The max zoom is set
    EXPECT_CALL(m_view, setScaling(2.0, _, true)).Times(1);

    //! [WHEN] The zoom is set above the max
    m_controller->setZoom(1000);
}

TEST_F(Notation_NotationViewControllerTests, ScaleBy_ScalesTheCurrentScalingAtThePosition)
{
    //! [GIVEN] The zoom 100%
    m_controller->init();

    //! [THEN] The view is scaled at the position
    EXPECT_CALL(m_view, setScaling(1.5, PointF(10, 20), true)).Times(1);

    //! [WHEN] Scale by 1.5 (e.g. pinch)
    m_controller->scaleBy(1.5, PointF(10, 20));
}

TEST_F(Notation_NotationViewControllerTests, ScaleBy_OutOfThePossibleZoom_IsClamped)
{
    m_controller->init();

    //! [THEN] The scaling is clamped to the possible zoom
    InSequence seq;
    EXPECT_CALL(m_view, setScaling(2.0, _, true)).Times(1);
    EXPECT_CALL(m_view, setScaling(0.5, _, true)).Times(1);

    //! [WHEN] Scale too much and too little
    m_controller->scaleBy(10.0, PointF());
    m_controller->scaleBy(0.01, PointF());
}

TEST_F(Notation_NotationViewControllerTests, ZoomToPageWidth_FitsThePageWidthIntoTheView)
{
    givenTheZoomFrom1Percent();
    m_controller->init();

    //! [THEN] The zoom type is remembered and the page width fits into the view, the zoom type is not overridden
    EXPECT_CALL(*m_viewState, setZoomType(ZoomType::PageWidth)).Times(1);
    EXPECT_CALL(m_view, setScaling(DoubleEq(VIEW_WIDTH / pageWithGaps(8.5)), PointF(), false)).Times(1);

    //! [WHEN] Zoom to the page width
    m_controller->zoomToPageWidth();
}

TEST_F(Notation_NotationViewControllerTests, ZoomToWholePage_FitsTheWholePageIntoTheView)
{
    givenTheZoomFrom1Percent();
    m_controller->init();

    //! [THEN] The page height limits the zoom, as the page is higher than the view
    const double expected = std::min(VIEW_WIDTH / pageWithGaps(8.5), VIEW_HEIGHT / pageWithGaps(11.0));
    EXPECT_CALL(*m_viewState, setZoomType(ZoomType::WholePage)).Times(1);
    EXPECT_CALL(m_view, setScaling(DoubleEq(expected), PointF(), false)).Times(1);

    //! [WHEN] Zoom to the whole page
    m_controller->zoomToWholePage();
}

TEST_F(Notation_NotationViewControllerTests, UpdateZoomAfterSizeChange_PageWidth_FitsThePageWidthAgain)
{
    //! [GIVEN] The zoom type is the page width, the view became wider
    givenTheZoomFrom1Percent();
    m_controller->init();
    ON_CALL(*m_viewState, zoomType()).WillByDefault(Return(ValCh<ZoomType> { ZoomType::PageWidth }));
    ON_CALL(m_view, viewSize()).WillByDefault(Return(SizeF(2 * VIEW_WIDTH, VIEW_HEIGHT)));

    //! [THEN] The page width fits into the new width
    EXPECT_CALL(m_view, setScaling(DoubleEq(2 * VIEW_WIDTH / pageWithGaps(8.5)), PointF(), false)).Times(1);

    //! [WHEN] The size of the view is changed
    m_controller->updateZoomAfterSizeChange();
}

TEST_F(Notation_NotationViewControllerTests, UpdateZoomAfterSizeChange_Percentage_KeepsTheZoom)
{
    //! [GIVEN] The zoom type is the percentage
    m_controller->init();
    ON_CALL(*m_viewState, zoomType()).WillByDefault(Return(ValCh<ZoomType> { ZoomType::Percentage }));

    //! [THEN] The zoom is kept
    EXPECT_CALL(m_view, setScaling(_, _, _)).Times(0);

    //! [WHEN] The size of the view is changed
    m_controller->updateZoomAfterSizeChange();
}

TEST_F(Notation_NotationViewControllerTests, NextScreen_ContinuousView_MovesHorizontallyByMostOfTheScreen)
{
    //! [GIVEN] The continuous view at the zoom 200%
    ON_CALL(*m_notation, viewMode()).WillByDefault(Return(ViewMode::LINE));
    ON_CALL(m_view, currentScaling()).WillByDefault(Return(2.0));

    //! [THEN] The canvas is moved left by 80% of the screen in the logical units
    EXPECT_CALL(m_view, moveCanvasHorizontal(DoubleEq(-VIEW_WIDTH * 0.8 / 2.0))).Times(1);

    //! [WHEN] Go to the next screen
    m_controller->nextScreen();
}

TEST_F(Notation_NotationViewControllerTests, NextScreen_PageViewInTheMiddle_MovesVerticallyByMostOfTheScreen)
{
    //! [GIVEN] The page view, the view is in the middle of the score
    ON_CALL(m_view, toLogical(PointF())).WillByDefault(Return(PointF(0, 1000)));
    ON_CALL(m_view, notationContentRect()).WillByDefault(Return(RectF(0, 0, 3000, 5000)));

    //! [THEN] The canvas is moved up by 80% of the screen
    EXPECT_CALL(m_view, moveCanvasVertical(DoubleEq(-VIEW_HEIGHT * 0.8))).Times(1);

    //! [WHEN] Go to the next screen
    m_controller->nextScreen();
}

TEST_F(Notation_NotationViewControllerTests, PreviousScreen_PageViewAtTheTop_MovesToTheEndOfThePreviousColumn)
{
    //! [GIVEN] The page view, the view is at the top of the second column of the pages
    ON_CALL(m_view, toLogical(PointF())).WillByDefault(Return(PointF(1000, -10)));
    ON_CALL(m_view, notationContentRect()).WillByDefault(Return(RectF(0, 0, 3000, 5000)));

    //! [THEN] The canvas is moved right by 80% of the screen and up to the bottom of the score
    EXPECT_CALL(m_view, moveCanvas(DoubleEq(VIEW_WIDTH * 0.8), DoubleEq(-10 - 25.0 - (5000 - VIEW_HEIGHT)))).Times(1);

    //! [WHEN] Go to the previous screen
    m_controller->previousScreen();
}

TEST_F(Notation_NotationViewControllerTests, StartOfScore_MovesToTheTopLeftWithThePadding)
{
    //! [GIVEN] The view shows the logical point (300, 400) at its top left corner
    ON_CALL(m_view, toLogical(PointF())).WillByDefault(Return(PointF(300, 400)));

    //! [THEN] The canvas is moved so that the top left of the score is visible with the padding
    EXPECT_CALL(m_view, moveCanvas(325.0, 425.0)).Times(1);

    //! [WHEN] Go to the start of the score
    m_controller->startOfScore();
}

TEST_F(Notation_NotationViewControllerTests, SetViewMode_SetsTheViewModeOfTheNotation)
{
    //! [THEN] The view mode is remembered and the score is laid out in it
    EXPECT_CALL(*m_viewState, setViewMode(ViewMode::LINE)).Times(1);
    EXPECT_CALL(*m_painting, setViewMode(ViewMode::LINE)).Times(1);

    //! [WHEN] Set the continuous view
    m_controller->setViewMode(ViewMode::LINE);
}

TEST_F(Notation_NotationViewControllerTests, EndOfScore_ShowsTheLastMeasureAtTheBottomRightOfTheView)
{
    //! [GIVEN] A score, the view shows the logical point (0, 0) at its top left corner
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(TEST_SCORE_PATH));
    ASSERT_TRUE(score);
    ON_CALL(*m_elements, msScore()).WillByDefault(Return(score.get()));
    ON_CALL(m_view, toLogical(PointF())).WillByDefault(Return(PointF(0, 0)));

    //! [THEN] The canvas is moved so that the last measure with the padding ends at the right of the view,
    //! and the measure with 5 spatiums below it ends at the bottom of the view
    const MeasureBase* lastMeasure = score->lastMeasureMM();
    const RectF lastMeasureRect = lastMeasure->canvasBoundingRect();
    const double expectedX = std::max(-25.0, lastMeasureRect.right() + 25.0 - VIEW_WIDTH);
    const double expectedY = std::max(-25.0, lastMeasureRect.bottom() + score->style().styleD(Sid::spatium) * 5 - VIEW_HEIGHT);
    EXPECT_CALL(m_view, moveCanvas(DoubleEq(-expectedX), DoubleEq(-expectedY))).Times(1);

    //! [WHEN] Go to the end of the score
    m_controller->endOfScore();
}

TEST_F(Notation_NotationViewControllerTests, ShowSearch_TheViewHasTheScene_TheSceneShowsIt)
{
    //! [GIVEN] The scene controller has the scene

    //! [THEN] The scene shows the search
    EXPECT_CALL(m_scene, showSearch()).Times(1);

    //! [WHEN] The search is requested
    m_sceneController->showSearch();
}
