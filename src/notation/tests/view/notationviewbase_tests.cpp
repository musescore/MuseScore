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
#include "engraving/dom/measure.h"
#include "engraving/dom/page.h"
#include "engraving/tests/utils/scorerw.h"

#include "notation/view/notationviewbase.h"

#include "notation/tests/mocks/notationcommandscontrollermock.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/tests/mocks/notationelementsmock.h"
#include "notation/tests/mocks/notationinteractionmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationpaintingmock.h"
#include "notation/tests/mocks/notationstylemock.h"
#include "notation/tests/mocks/notationviewconfigurationmock.h"
#include "notation/tests/mocks/notationviewstatemock.h"

using namespace ::testing;
using namespace muse;
using namespace muse::draw;
using namespace mu::engraving;
using namespace mu::notation;

namespace {
const String TEST_SCORE_PATH(u"data/test.mscx");
const std::string TEST_MODULE("notation_utests");
const modularity::IoCID TEST_CONTEXT_ID = 1;

//! NOTE The view of a host that remembers what the view asked from it
class TestView : public NotationViewBase
{
public:
    using NotationViewBase::NotationViewBase;

    void scheduleRedraw(const RectF& viewRect = RectF()) override { redraws.push_back(viewRect); }
    double physicalSizeScaling() const override { return screenScaling; }

    double screenScaling = 1.0;
    std::vector<RectF> redraws;
    std::vector<std::string> calls;

protected:
    void onNotationSet() override
    {
        calls.push_back("onNotationSet");
        NotationViewBase::onNotationSet();
    }

    void subscribeToNotation() override
    {
        calls.push_back("subscribeToNotation");
        NotationViewBase::subscribeToNotation();
    }

    void unsubscribeFromNotation() override
    {
        calls.push_back("unsubscribeFromNotation");
        NotationViewBase::unsubscribeFromNotation();
    }
};
}

//! NOTE The view of the notation without the scene: the score, the matrix, the zoom and the scrolling
class Notation_NotationViewBaseTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_score.reset(ScoreRW::readScore(TEST_SCORE_PATH));
        ASSERT_TRUE(m_score);

        m_viewConfiguration = std::make_shared<NiceMock<NotationViewConfigurationMock> >();
        modularity::globalIoc()->registerExport<INotationViewConfiguration>(TEST_MODULE, m_viewConfiguration);

        m_configuration = std::make_shared<NiceMock<NotationConfigurationMock> >();
        ON_CALL(*m_configuration, possibleZoomPercentageList()).WillByDefault(Return(std::vector<int> { 100 }));
        modularity::globalIoc()->registerExport<INotationConfiguration>(TEST_MODULE, m_configuration);

        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        m_elements = std::make_shared<NiceMock<NotationElementsMock> >();
        ON_CALL(*m_elements, msScore()).WillByDefault(Return(m_score.get()));
        ON_CALL(*m_elements, pages()).WillByDefault(ReturnRef(m_score->pages()));
        ON_CALL(*m_elements, pageByPoint(_)).WillByDefault([this](const PointF& point) -> const Page* {
            for (const Page* page : m_score->pages()) {
                if (page->ldata()->bbox().translated(page->pos()).contains(point)) {
                    return page;
                }
            }
            return nullptr;
        });

        m_interaction = std::make_shared<NiceMock<NotationInteractionMock> >();
        ON_CALL(*m_interaction, selectionChanged()).WillByDefault(Return(m_selectionChanged));
        ON_CALL(*m_interaction, showItemRequested()).WillByDefault(Return(m_showItemRequested));

        m_viewState = std::make_shared<NiceMock<NotationViewStateMock> >();
        ON_CALL(*m_viewState, matrix()).WillByDefault(ReturnRef(m_savedMatrix));
        ON_CALL(*m_viewState, matrixChanged()).WillByDefault(Return(m_viewStateMatrixChanged));

        m_style = std::make_shared<NiceMock<NotationStyleMock> >();
        ON_CALL(*m_style, styleValue(_)).WillByDefault(ReturnRef(m_spatium));

        m_painting = std::make_shared<NiceMock<NotationPaintingMock> >();

        m_notation = std::make_shared<NiceMock<NotationMock> >();
        ON_CALL(*m_notation, style()).WillByDefault(Return(m_style));
        ON_CALL(*m_notation, viewMode()).WillByDefault(Return(ViewMode::PAGE));
        ON_CALL(*m_notation, elements()).WillByDefault(Return(m_elements));
        ON_CALL(*m_notation, interaction()).WillByDefault(Return(m_interaction));
        ON_CALL(*m_notation, viewState()).WillByDefault(Return(m_viewState));
        ON_CALL(*m_notation, painting()).WillByDefault(Return(m_painting));
        ON_CALL(*m_notation, notationChanged()).WillByDefault(Return(m_notationChanged));
        ON_CALL(*m_notation, viewModeChanged()).WillByDefault(Return(m_viewModeChanged));

        m_view = std::make_unique<TestView>(m_iocCtx);
        m_view->setViewSize(SizeF(800, 600));
    }

    void TearDown() override
    {
        m_view.reset();
        modularity::globalIoc()->unregister<INotationViewConfiguration>(TEST_MODULE);
        modularity::globalIoc()->unregister<INotationConfiguration>(TEST_MODULE);
        modularity::removeIoC(m_iocCtx);
        m_notation.reset();
        m_score.reset();
    }

    std::unique_ptr<MasterScore> m_score;
    std::shared_ptr<NotationViewConfigurationMock> m_viewConfiguration;
    std::shared_ptr<NotationConfigurationMock> m_configuration;
    modularity::ContextPtr m_iocCtx;

    std::shared_ptr<NotationElementsMock> m_elements;
    std::shared_ptr<NotationInteractionMock> m_interaction;
    std::shared_ptr<NotationViewStateMock> m_viewState;
    std::shared_ptr<NotationStyleMock> m_style;
    std::shared_ptr<NotationPaintingMock> m_painting;
    std::shared_ptr<NotationMock> m_notation;
    PropertyValue m_spatium = 25.0;

    Transform m_savedMatrix;
    async::Channel<Transform, const void*> m_viewStateMatrixChanged;
    async::Channel<RectF> m_notationChanged;
    async::Notification m_selectionChanged;
    async::Channel<INotationInteraction::ShowItemRequest> m_showItemRequested;
    async::Notification m_viewModeChanged;

    std::unique_ptr<TestView> m_view;
};

TEST_F(Notation_NotationViewBaseTests, SetNotation_TheContentIsThePagesOfTheNotation)
{
    //! [WHEN] The notation is set to the view without the scene
    m_view->setNotation(m_notation);

    //! [THEN] The content is the pages, so the canvas can be moved within it
    EXPECT_FALSE(m_view->notationContentRect().isEmpty());
    EXPECT_EQ(m_view->viewTransform().contentRect(), m_view->notationContentRect());
}

TEST_F(Notation_NotationViewBaseTests, SetNotation_TheNotationIsSetBeforeTheViewFollowsIt)
{
    //! [WHEN] The notation is set
    m_view->setNotation(m_notation);

    //! [THEN] The extension knows the notation, then the view follows it
    EXPECT_EQ(m_view->calls, std::vector<std::string>({ "onNotationSet", "subscribeToNotation" }));

    //! [WHEN] The notation is reset
    m_view->calls.clear();
    m_view->setNotation(nullptr);

    //! [THEN] The view stops following the old notation, the extension knows the notation is reset, the view follows nothing
    EXPECT_EQ(m_view->calls, std::vector<std::string>({ "unsubscribeFromNotation", "onNotationSet" }));
}

TEST_F(Notation_NotationViewBaseTests, MoveCanvas_SyncWithViewState_SavesTheMatrixWithTheViewAsTheSender)
{
    //! [GIVEN] The view keeps its matrix in the view state
    m_view->setSyncMatrixWithViewState(true);
    m_view->setNotation(m_notation);

    //! [THEN] The moved matrix is saved, the view is the sender
    EXPECT_CALL(*m_viewState, setMatrix(_, m_view.get())).Times(1);

    //! [WHEN] The canvas is moved
    EXPECT_TRUE(m_view->moveCanvas(-10, -10));
}

TEST_F(Notation_NotationViewBaseTests, SetScaling_ZoomsAroundThePoint)
{
    //! [GIVEN] The notation is set
    m_view->setNotation(m_notation);
    const PointF pos(400, 300);
    const PointF logicPos = m_view->toLogical(pos);

    //! [WHEN] The view is zoomed to 200% at the point
    m_view->setScaling(2.0, pos);

    //! [THEN] The logical point stays under the point of the view
    EXPECT_DOUBLE_EQ(m_view->currentScaling(), 2.0);
    EXPECT_NEAR(m_view->toLogical(pos).x(), logicPos.x(), 1e-9);
    EXPECT_NEAR(m_view->toLogical(pos).y(), logicPos.y(), 1e-9);
}

TEST_F(Notation_NotationViewBaseTests, UpdateZoomPercentage_AnotherScreen_KeepsTheScalingAndUpdatesThePercentage)
{
    //! [GIVEN] The view keeps its matrix in the view state
    m_view->setSyncMatrixWithViewState(true);
    m_view->setNotation(m_notation);

    //! [THEN] The scaling 2 is 200% on the first screen, and 100% on the screen with the doubled density
    InSequence sequence;
    EXPECT_CALL(*m_viewState, setZoomPercentage(200)).Times(1);
    EXPECT_CALL(*m_viewState, setZoomPercentage(100)).Times(1);

    //! [WHEN] The view is zoomed, then moved to the other screen
    m_view->setScaling(2.0, PointF());
    m_view->screenScaling = 2.0;
    m_view->updateZoomPercentage();

    EXPECT_DOUBLE_EQ(m_view->currentScaling(), 2.0);
}

TEST_F(Notation_NotationViewBaseTests, UpdateZoomPercentage_NotSyncedWithViewState_DoesNotTouchIt)
{
    //! [GIVEN] The view with its own matrix (e.g. the navigator)
    m_view->setNotation(m_notation);

    //! [THEN] The percentage of the notation is not changed
    EXPECT_CALL(*m_viewState, setZoomPercentage(_)).Times(0);

    //! [WHEN] The view is zoomed, then moved to another screen
    m_view->setScaling(2.0, PointF());
    m_view->updateZoomPercentage();
}

TEST_F(Notation_NotationViewBaseTests, ShowItemRequested_ItemOutsideTheView_MovesTheCanvasToShowIt)
{
    //! [GIVEN] The zoom 400% shows only the top left of the score. The matrix is already inited, so the controller is not asked to zoom
    ON_CALL(*m_viewState, isMatrixInited()).WillByDefault(Return(true));
    m_view->init();
    m_view->setScrollAreaLimited(false);
    m_view->setNotation(m_notation);
    m_view->setMatrix(Transform().scale(4.0, 4.0));

    const Measure* lastMeasure = m_score->lastMeasure();
    const RectF measureRect = lastMeasure->canvasBoundingRect();
    const RectF showRect(measureRect.right() - 10, measureRect.top(), 10, 10);
    ASSERT_FALSE(m_view->viewport().contains(showRect));

    //! [WHEN] The end of the last measure is requested to be shown
    m_showItemRequested.send(INotationInteraction::ShowItemRequest { lastMeasure, showRect });

    //! [THEN] It is visible
    EXPECT_TRUE(m_view->viewport().contains(showRect));
}

TEST_F(Notation_NotationViewBaseTests, NotationChanged_RedrawsTheChangedAreaOfTheView)
{
    //! [GIVEN] The notation is set
    m_view->setNotation(m_notation);
    m_view->redraws.clear();

    //! [WHEN] A logical area of the notation is changed
    const RectF logicRect(10, 20, 30, 40);
    m_notationChanged.send(logicRect);

    //! [THEN] The area of the view is redrawn
    ASSERT_EQ(m_view->redraws.size(), 1u);
    EXPECT_EQ(m_view->redraws.front(), m_view->fromLogical(logicRect));
}
