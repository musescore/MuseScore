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
#include "engraving/dom/shadownote.h"
#include "engraving/tests/utils/scorerw.h"

#include "notation/view/notationviewbase.h"
#include "notation/view/notationscenebase.h"

#include "notation/tests/mocks/masternotationmock.h"
#include "notation/tests/mocks/notationcommandscontrollermock.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/tests/mocks/notationelementsmock.h"
#include "notation/tests/mocks/notationinteractionmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationplaybackmock.h"
#include "notation/tests/mocks/notationstylemock.h"
#include "notation/tests/mocks/notationnoteinputmock.h"
#include "notation/tests/mocks/notationviewconfigurationmock.h"
#include "notation/tests/mocks/notationviewplaybackmock.h"
#include "notation/tests/mocks/notationviewstatemock.h"

#include "notation/view/controls/playbackcursor.h"

using namespace ::testing;
using namespace muse;
using namespace muse::draw;
using namespace mu::engraving;
using namespace mu::notation;

namespace {
const String TEST_SCORE_PATH(u"data/test.mscx");
const std::string TEST_MODULE("notation_utests");
const modularity::IoCID TEST_CONTEXT_ID = 1;

//! NOTE A control of the host that writes its name to the log when it is painted
template<typename TInterface>
class FakeControl : public TInterface
{
public:
    FakeControl(const std::string& name, std::vector<std::string>& paintLog)
        : m_name(name), m_paintLog(paintLog) {}

    void setNotation(INotationPtr iNotation) override { this->notation = iNotation; }
    bool visible() const override { return isVisible; }
    void setVisible(bool visible) override { isVisible = visible; }
    RectF geometry() const override { return rect; }
    void paint(muse::draw::Painter*, const SceneControlContext&) override { m_paintLog.push_back(m_name); }
    async::Notification changed() const override { return m_changed; }

    void notifyChanged() { m_changed.notify(); }

    INotationPtr notation;
    bool isVisible = false;
    RectF rect;

private:
    std::string m_name;
    std::vector<std::string>& m_paintLog;
    async::Notification m_changed;
};

class FakeLoopMarker : public FakeControl<ILoopMarkerControl>
{
public:
    using FakeControl::FakeControl;
    void updatePosition(Fraction tick) override { position = tick; }
    Fraction position;
};

class FakePlaybackCursor : public FakeControl<IPlaybackCursorControl>
{
public:
    using FakeControl::FakeControl;
    void move(muse::midi::tick_t tick) override { lastTick = tick; }
    std::optional<muse::midi::tick_t> lastTick;
};

class FakeContinuousPanel : public FakeControl<IContinuousPanelControl>
{
public:
    using FakeControl::FakeControl;
    double width() const override { return 0.0; }
};

//! NOTE The view of the test: it remembers the areas the scene asked to redraw
class TestView : public NotationViewBase
{
public:
    using NotationViewBase::NotationViewBase;

    void scheduleRedraw(const RectF& viewRect = RectF()) override { redraws.push_back(viewRect); }

    std::vector<RectF> redraws;
};

//! NOTE The scene of a host that remembers what the scene asked from it
class TestScene : public NotationSceneBase
{
public:
    using NotationSceneBase::NotationSceneBase;

    void hideElementPopup(ElementPopupType popupType = ElementPopupType::Undefined) override
    {
        ++popupHides;
        NotationSceneBase::hideElementPopup(popupType);
    }

    int popupHides = 0;
    int canvasMoves = 0;

    TimePoint now;
    int advanceSchedules = 0;
    std::vector<bool> playingChanges;

    std::vector<ElementPopupType> openedPopups;
    int closedPopups = 0;
    std::vector<std::pair<ElementType, PointF> > openedMenus;
    int closedMenus = 0;
    int focusRequests = 0;
    std::vector<bool> textInputChanges;

protected:
    void onCanvasMoved() override
    {
        ++canvasMoves;
        NotationSceneBase::onCanvasMoved();
    }

    TimePoint currentTime() const override { return now; }
    void scheduleAdvance() override { ++advanceSchedules; }
    void onPlayingChanged(bool isPlaying) override { playingChanges.push_back(isPlaying); }

    void openElementPopup(ElementPopupType popupType) override { openedPopups.push_back(popupType); }
    void closeElementPopup() override { ++closedPopups; }
    void openContextMenu(ElementType type, const PointF& viewPos) override { openedMenus.push_back({ type, viewPos }); }
    void closeContextMenu() override { ++closedMenus; }
    void requestFocus() override { ++focusRequests; }
    void setTextInputActive(bool active) override { textInputChanges.push_back(active); }
};
}

class Notation_NotationSceneBaseTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_score.reset(ScoreRW::readScore(TEST_SCORE_PATH));
        ASSERT_TRUE(m_score);

        m_notation = makeNotation();

        m_viewConfiguration = std::make_shared<NiceMock<NotationViewConfigurationMock> >();
        modularity::globalIoc()->registerExport<INotationViewConfiguration>(TEST_MODULE, m_viewConfiguration);

        m_configuration = std::make_shared<NiceMock<NotationConfigurationMock> >();
        ON_CALL(*m_configuration, isAutomaticallyPanEnabled()).WillByDefault(Return(true));
        modularity::globalIoc()->registerExport<INotationConfiguration>(TEST_MODULE, m_configuration);

        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);
        m_viewPlayback = std::make_shared<NiceMock<NotationViewPlaybackMock> >();
        ON_CALL(*m_viewPlayback, isPlayingChanged()).WillByDefault(Return(m_isPlayingChanged));
        ON_CALL(*m_viewPlayback, playbackPositionChanged()).WillByDefault(Return(m_playbackPositionChanged));
        modularity::ioc(m_iocCtx)->registerExport<INotationViewPlayback>(TEST_MODULE, m_viewPlayback);

        m_scene = std::make_unique<TestScene>(m_iocCtx);
        m_view = new TestView(m_iocCtx);
        m_scene->setView(m_view);
        m_view->setViewSize(SizeF(800, 600));
    }

    void TearDown() override
    {
        m_scene.reset();
        modularity::globalIoc()->unregister<INotationViewConfiguration>(TEST_MODULE);
        modularity::globalIoc()->unregister<INotationConfiguration>(TEST_MODULE);
        modularity::removeIoC(m_iocCtx);
        m_notation.reset();
        m_score.reset();
    }

    std::shared_ptr<NotationMock> makeNotation()
    {
        auto elements = std::make_shared<NiceMock<NotationElementsMock> >();
        ON_CALL(*elements, msScore()).WillByDefault(Return(m_score.get()));
        ON_CALL(*elements, pages()).WillByDefault(ReturnRef(m_score->pages()));
        ON_CALL(*elements, pageByPoint(_)).WillByDefault([this](const PointF& point) -> const Page* {
            for (const Page* page : m_score->pages()) {
                if (page->ldata()->bbox().translated(page->pos()).contains(point)) {
                    return page;
                }
            }
            return nullptr;
        });
        m_elements.push_back(elements);

        auto interaction = std::make_shared<NiceMock<NotationInteractionMock> >();
        ON_CALL(*interaction, selectionChanged()).WillByDefault(Return(m_selectionChanged));
        ON_CALL(*interaction, showItemRequested()).WillByDefault(Return(m_showItemRequested));
        ON_CALL(*interaction, noteInput()).WillByDefault(Return(m_noteInput));
        ON_CALL(*interaction, shadowNoteChanged()).WillByDefault(Return(m_shadowNoteChanged));
        ON_CALL(*interaction, textCursorBlinkingChanged()).WillByDefault(Return(m_textCursorBlinkingChanged));
        ON_CALL(*interaction, textEditingStarted()).WillByDefault(Return(m_textEditingStarted));
        ON_CALL(*interaction, textEditingEnded()).WillByDefault(Return(m_textEditingEnded));
        m_interactions.push_back(interaction);

        auto viewState = std::make_shared<NiceMock<NotationViewStateMock> >();
        ON_CALL(*viewState, matrix()).WillByDefault(ReturnRef(m_savedMatrix));
        ON_CALL(*viewState, matrixChanged()).WillByDefault(Return(m_viewStateMatrixChanged));
        m_viewStates.push_back(viewState);

        auto style = std::make_shared<NiceMock<NotationStyleMock> >();
        ON_CALL(*style, styleValue(_)).WillByDefault(ReturnRef(m_spatium));
        m_styles.push_back(style);

        auto playback = std::make_shared<NiceMock<NotationPlaybackMock> >();
        ON_CALL(*playback, loopBoundaries()).WillByDefault(ReturnRef(m_loop));
        ON_CALL(*playback, loopBoundariesChanged()).WillByDefault(Return(m_loopChanged));
        ON_CALL(*playback, secToTick(_)).WillByDefault([](secs_t secs) {
            return static_cast<muse::midi::tick_t>(std::lround(secs.raw() * 1000));
        });
        m_playbacks.push_back(playback);

        auto masterNotation = std::make_shared<NiceMock<MasterNotationMock> >();
        ON_CALL(*masterNotation, playback()).WillByDefault(Return(playback));
        m_masterNotations.push_back(masterNotation);

        auto notation = std::make_shared<NiceMock<NotationMock> >();
        ON_CALL(*notation, masterNotation()).WillByDefault(Return(masterNotation));
        ON_CALL(*notation, style()).WillByDefault(Return(style));
        ON_CALL(*notation, viewMode()).WillByDefault(Return(ViewMode::PAGE));
        ON_CALL(*notation, elements()).WillByDefault(Return(elements));
        ON_CALL(*notation, interaction()).WillByDefault(Return(interaction));
        ON_CALL(*notation, viewState()).WillByDefault(Return(viewState));
        m_notationChangedChannels.push_back(async::Channel<RectF>());
        ON_CALL(*notation, notationChanged()).WillByDefault(Return(m_notationChangedChannels.back()));
        ON_CALL(*notation, viewModeChanged()).WillByDefault(Return(m_viewModeChanged));
        return notation;
    }

    NotationViewStateMock& viewState() const
    {
        return *m_viewStates.front();
    }

    //! NOTE The change of the first notation
    void notationChanged(const RectF& logicRect)
    {
        m_notationChangedChannels.front().send(logicRect);
    }

    std::unique_ptr<MasterScore> m_score;
    std::vector<std::shared_ptr<NotationElementsMock> > m_elements;
    std::vector<std::shared_ptr<NotationInteractionMock> > m_interactions;
    std::vector<std::shared_ptr<NotationViewStateMock> > m_viewStates;
    std::vector<std::shared_ptr<NotationStyleMock> > m_styles;
    std::vector<std::shared_ptr<NotationPlaybackMock> > m_playbacks;
    std::vector<std::shared_ptr<MasterNotationMock> > m_masterNotations;
    LoopBoundaries m_loop;
    async::Notification m_loopChanged;
    PropertyValue m_spatium = 25.0;
    std::shared_ptr<NotationMock> m_notation;

    Transform m_savedMatrix;
    async::Channel<Transform, const void*> m_viewStateMatrixChanged;
    std::vector<async::Channel<RectF> > m_notationChangedChannels;
    async::Notification m_selectionChanged;
    async::Channel<bool> m_shadowNoteChanged;
    async::Channel<INotationInteraction::ShowItemRequest> m_showItemRequested;
    async::Notification m_viewModeChanged;

    std::shared_ptr<NotationNoteInputMock> m_noteInput = std::make_shared<NiceMock<NotationNoteInputMock> >();

    void givenTheNoteInputStarts()
    {
        ON_CALL(*m_noteInput, noteInputStarted()).WillByDefault(Return(m_noteInputStarted));
    }

    std::shared_ptr<NotationViewConfigurationMock> m_viewConfiguration;
    std::shared_ptr<NotationConfigurationMock> m_configuration;
    async::Notification m_textCursorBlinkingChanged;
    async::Notification m_textEditingStarted;
    async::Channel<TextBase*> m_textEditingEnded;
    async::Channel<bool> m_noteInputStarted;
    modularity::ContextPtr m_iocCtx;
    std::shared_ptr<NotationViewPlaybackMock> m_viewPlayback;
    async::Channel<bool> m_isPlayingChanged;
    async::Channel<secs_t> m_playbackPositionChanged;
    std::unique_ptr<TestScene> m_scene;
    TestView* m_view = nullptr;

    //! NOTE The controls of the host in all the slots
    std::vector<std::string> m_paintLog;
    std::shared_ptr<FakeControl<INotationSceneControl> > m_noteInputCursor;
    std::shared_ptr<FakeControl<INotationSceneControl> > m_ruler;
    std::shared_ptr<FakeControl<INotationSceneControl> > m_tupletMarker;
    std::shared_ptr<FakeLoopMarker> m_loopIn;
    std::shared_ptr<FakeLoopMarker> m_loopOut;
    std::shared_ptr<FakePlaybackCursor> m_playbackCursor;
    std::shared_ptr<FakeContinuousPanel> m_panel;

    void givenTheControlsOfTheHost()
    {
        m_noteInputCursor = std::make_shared<FakeControl<INotationSceneControl> >("noteInputCursor", m_paintLog);
        m_ruler = std::make_shared<FakeControl<INotationSceneControl> >("ruler", m_paintLog);
        m_tupletMarker = std::make_shared<FakeControl<INotationSceneControl> >("tupletMarker", m_paintLog);
        m_loopIn = std::make_shared<FakeLoopMarker>("loopIn", m_paintLog);
        m_loopOut = std::make_shared<FakeLoopMarker>("loopOut", m_paintLog);
        m_playbackCursor = std::make_shared<FakePlaybackCursor>("playbackCursor", m_paintLog);
        m_panel = std::make_shared<FakeContinuousPanel>("panel", m_paintLog);

        m_scene->setNoteInputCursorControl(m_noteInputCursor);
        m_scene->setNoteInputRulerControl(m_ruler);
        m_scene->setPendingTupletMarkerControl(m_tupletMarker);
        m_scene->setLoopMarkerControl(LoopBoundaryType::LoopIn, m_loopIn);
        m_scene->setLoopMarkerControl(LoopBoundaryType::LoopOut, m_loopOut);
        m_scene->setPlaybackCursorControl(m_playbackCursor);
        m_scene->setContinuousPanelControl(m_panel);
    }
};

TEST_F(Notation_NotationSceneBaseTests, SetNotation_TheContentIsThePagesOfTheNotation)
{
    //! [WHEN] The notation is set
    m_view->setNotation(m_notation);

    //! [THEN] The content is the pages, so the canvas can be moved within it
    EXPECT_FALSE(m_view->notationContentRect().isEmpty());
    EXPECT_EQ(m_view->viewTransform().contentRect(), m_view->notationContentRect());
}

TEST_F(Notation_NotationSceneBaseTests, SetNotation_SyncWithViewState_RestoresTheSavedMatrix)
{
    //! [GIVEN] The view state keeps the zoom 200%
    m_savedMatrix = Transform().scale(2.0, 2.0);
    m_view->setSyncMatrixWithViewState(true);

    //! [THEN] The restored matrix is not saved back
    EXPECT_CALL(viewState(), setMatrix(_, _)).Times(0);

    //! [WHEN] The notation is set
    m_view->setNotation(m_notation);

    //! [THEN] The view has the saved zoom
    EXPECT_DOUBLE_EQ(m_view->currentScaling(), 2.0);
}

TEST_F(Notation_NotationSceneBaseTests, MoveCanvas_SyncWithViewState_SavesTheMatrixWithTheSceneAsTheSender)
{
    //! [GIVEN] The scene keeps its matrix in the view state
    m_view->setSyncMatrixWithViewState(true);
    m_view->setNotation(m_notation);

    //! [THEN] The moved matrix is saved, the scene is the sender
    EXPECT_CALL(viewState(), setMatrix(_, m_scene.get())).Times(1);

    //! [WHEN] The canvas is moved
    EXPECT_TRUE(m_view->moveCanvas(-10, -10));
}

TEST_F(Notation_NotationSceneBaseTests, SetScaling_SyncWithViewState_OverridesTheZoomType)
{
    //! [GIVEN] The scene keeps its matrix in the view state
    m_view->setSyncMatrixWithViewState(true);
    m_view->setNotation(m_notation);

    //! [THEN] The zoom type becomes the percentage (e.g. it is not the page width anymore)
    EXPECT_CALL(viewState(), setZoomType(ZoomType::Percentage)).Times(1);

    //! [WHEN] The user zooms
    m_view->setScaling(1.5, PointF(), /*overrideZoomType*/ true);
}

TEST_F(Notation_NotationSceneBaseTests, ViewStateMatrixChanged_ByAnotherView_FollowsIt)
{
    //! [GIVEN] The scene keeps its matrix in the view state
    m_view->setSyncMatrixWithViewState(true);
    m_view->setNotation(m_notation);

    //! [THEN] The matrix of another view is not saved back
    EXPECT_CALL(viewState(), setMatrix(_, _)).Times(0);

    //! [WHEN] Another view changes the matrix
    int otherView = 0;
    m_viewStateMatrixChanged.send(Transform().scale(3.0, 3.0), &otherView);

    //! [THEN] The scene follows it
    EXPECT_DOUBLE_EQ(m_view->currentScaling(), 3.0);
}

TEST_F(Notation_NotationSceneBaseTests, ViewStateMatrixChanged_ByTheSceneItself_IsIgnored)
{
    //! [GIVEN] The scene keeps its matrix in the view state
    m_view->setSyncMatrixWithViewState(true);
    m_view->setNotation(m_notation);

    //! [WHEN] The view state notifies about the matrix of the scene itself
    m_viewStateMatrixChanged.send(Transform().scale(3.0, 3.0), m_scene.get());

    //! [THEN] The scene doesn't change
    EXPECT_DOUBLE_EQ(m_view->currentScaling(), 1.0);
}

TEST_F(Notation_NotationSceneBaseTests, SetSyncMatrixWithViewState_AfterTheNotation_FollowsTheViewStateUntilItIsOff)
{
    //! [GIVEN] The notation is set before the synchronization is on
    m_view->setNotation(m_notation);

    //! [WHEN] The synchronization is on and another view changes the matrix
    m_view->setSyncMatrixWithViewState(true);
    int otherView = 0;
    m_viewStateMatrixChanged.send(Transform().scale(3.0, 3.0), &otherView);

    //! [THEN] The scene follows it
    EXPECT_DOUBLE_EQ(m_view->currentScaling(), 3.0);

    //! [WHEN] The synchronization is off and another view changes the matrix
    m_view->setSyncMatrixWithViewState(false);
    m_viewStateMatrixChanged.send(Transform().scale(4.0, 4.0), &otherView);

    //! [THEN] The scene doesn't follow it anymore
    EXPECT_DOUBLE_EQ(m_view->currentScaling(), 3.0);
}

TEST_F(Notation_NotationSceneBaseTests, MoveCanvas_NoSync_DoesNotTouchTheViewState)
{
    //! [GIVEN] The scene doesn't keep its matrix in the view state (e.g. the navigator)
    m_view->setNotation(m_notation);

    //! [THEN] The view state is not changed
    EXPECT_CALL(viewState(), setMatrix(_, _)).Times(0);

    //! [WHEN] The canvas is moved
    m_view->moveCanvas(-10, -10);
}

TEST_F(Notation_NotationSceneBaseTests, MoveCanvas_TheUserMoved_HidesThePopupAndNotifies)
{
    m_view->setNotation(m_notation);

    int matrixChanges = 0;
    async::Asyncable receiver;
    m_view->viewMatrixChanged().onNotify(&receiver, [&matrixChanges]() { ++matrixChanges; });

    //! [WHEN] The canvas is moved
    EXPECT_TRUE(m_view->moveCanvas(-10, -10));

    //! [THEN] The popup is hidden, the host knows the user moved the canvas, the matrix is changed
    EXPECT_EQ(m_scene->popupHides, 1);
    EXPECT_EQ(m_scene->canvasMoves, 1);
    EXPECT_EQ(matrixChanges, 1);
}

TEST_F(Notation_NotationSceneBaseTests, MoveCanvas_NoNotation_DoesNothing)
{
    //! [WHEN] The canvas is moved without a notation
    //! [THEN] Nothing is moved
    EXPECT_FALSE(m_view->moveCanvas(-10, -10));
    EXPECT_EQ(m_scene->canvasMoves, 0);
}

TEST_F(Notation_NotationSceneBaseTests, NotationChanged_RedrawsTheChangedAreaOfTheView)
{
    //! [GIVEN] The zoom 200%
    m_view->setNotation(m_notation);
    m_view->setMatrix(Transform().scale(2.0, 2.0));
    m_view->redraws.clear();

    //! [WHEN] The area of the notation is changed
    notationChanged(RectF(10, 10, 5, 5));

    //! [THEN] The area is redrawn in the coordinates of the view
    ASSERT_EQ(m_view->redraws.size(), 1u);
    EXPECT_EQ(m_view->viewTransform().matrix(), Transform().scale(2.0, 2.0));
    EXPECT_EQ(m_view->redraws.front(), RectF(20, 20, 10, 10));
}

TEST_F(Notation_NotationSceneBaseTests, SelectionChanged_RedrawsTheView)
{
    m_view->setNotation(m_notation);
    m_view->redraws.clear();

    //! [WHEN] The selection is changed
    m_selectionChanged.notify();

    //! [THEN] The whole view is redrawn
    ASSERT_EQ(m_view->redraws.size(), 1u);
    EXPECT_FALSE(m_view->redraws.front().isValid());
}

TEST_F(Notation_NotationSceneBaseTests, SetNotation_AnotherNotation_DoesNotFollowThePreviousOne)
{
    //! [GIVEN] The scene had the notation, then another one is set
    m_view->setNotation(m_notation);
    m_view->setNotation(makeNotation());
    m_view->redraws.clear();

    //! [WHEN] The previous notation is changed
    notationChanged(RectF());

    //! [THEN] Only the current one is followed
    EXPECT_TRUE(m_view->redraws.empty());
}

TEST_F(Notation_NotationSceneBaseTests, ShowItemRequested_ItemOutsideTheView_MovesTheCanvasToShowIt)
{
    //! [GIVEN] The zoom 400% shows only the top left of the score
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

TEST_F(Notation_NotationSceneBaseTests, AdjustCanvasPosition_RectIsVisible_DoesNotMoveTheCanvas)
{
    //! [GIVEN] The whole page is visible
    m_view->setNotation(m_notation);
    const RectF viewportBefore = m_view->viewport();
    const RectF visibleRect(viewportBefore.center(), SizeF(1, 1));

    //! [WHEN] A visible rect is adjusted
    //! [THEN] The canvas is not moved
    EXPECT_FALSE(m_view->adjustCanvasPosition(visibleRect));
    EXPECT_EQ(m_view->viewport(), viewportBefore);
}

TEST_F(Notation_NotationSceneBaseTests, AdjustCanvasPositionSmoothPan_PutsTheRectInTheMiddleOfTheView)
{
    //! [GIVEN] The scrolling is not limited
    m_view->setScrollAreaLimited(false);
    m_view->setNotation(m_notation);

    //! [WHEN] The cursor at x = 1000 is followed smoothly
    const RectF cursorRect(1000, 0, 2, 100);
    m_scene->adjustCanvasPositionSmoothPan(cursorRect);

    //! [THEN] It is in the middle of the view horizontally
    EXPECT_DOUBLE_EQ(m_view->viewport().center().x(), 1000.0);
}

TEST_F(Notation_NotationSceneBaseTests, PaintControls_PaintsTheControlsInTheOrderOfTheSlots)
{
    //! [GIVEN] The controls of the host
    givenTheControlsOfTheHost();
    m_view->setNotation(m_notation);

    //! [WHEN] The controls are painted
    m_scene->paintControls(nullptr);

    //! [THEN] They are painted in the order of the slots
    const std::vector<std::string> expected {
        "ruler", "noteInputCursor", "tupletMarker", "loopIn", "loopOut", "playbackCursor", "panel"
    };
    EXPECT_EQ(m_paintLog, expected);
}

TEST_F(Notation_NotationSceneBaseTests, PaintControls_TheSceneDecidesTheVisibility)
{
    //! [GIVEN] The note input by the note name in the continuous view
    givenTheControlsOfTheHost();
    m_view->setNotation(m_notation);
    ON_CALL(*m_noteInput, isNoteInputMode()).WillByDefault(Return(true));
    ON_CALL(*m_notation, viewMode()).WillByDefault(Return(ViewMode::LINE));

    //! [WHEN] The controls are painted
    m_scene->paintControls(nullptr);

    //! [THEN] The cursor of the note input, the tuplet marker and the panel are visible, the ruler is not
    EXPECT_TRUE(m_noteInputCursor->isVisible);
    EXPECT_FALSE(m_ruler->isVisible);
    EXPECT_TRUE(m_tupletMarker->isVisible);
    EXPECT_TRUE(m_panel->isVisible);

    //! [THEN] The visible controls are in the order of the painting
    const std::vector<INotationSceneControlPtr> visible = m_scene->visibleControls();
    const std::vector<INotationSceneControlPtr> expected { m_noteInputCursor, m_tupletMarker, m_panel };
    EXPECT_EQ(visible, expected);
}

TEST_F(Notation_NotationSceneBaseTests, HostControlChanged_RedrawsTheView)
{
    //! [GIVEN] The controls of the host are in the slots
    givenTheControlsOfTheHost();
    m_view->setNotation(m_notation);

    //! [WHEN] The controls change their look by themselves
    m_view->redraws.clear();
    m_noteInputCursor->notifyChanged();
    m_ruler->notifyChanged();
    m_tupletMarker->notifyChanged();
    m_panel->notifyChanged();

    //! [THEN] The view is redrawn for each of them
    EXPECT_EQ(m_view->redraws.size(), 4u);
}

TEST_F(Notation_NotationSceneBaseTests, Paint_NoNotation_PaintsNothing)
{
    //! [GIVEN] The controls of the host are in the slots, there is no notation
    givenTheControlsOfTheHost();

    //! [WHEN] Each pass of the painting is called
    m_view->paintNotation(nullptr, RectF(0, 0, 800, 600));
    m_scene->paintInteraction(nullptr);
    m_scene->paintControls(nullptr);

    //! [THEN] Nothing is painted
    EXPECT_TRUE(m_paintLog.empty());
}

TEST_F(Notation_NotationSceneBaseTests, PaintControls_PublishMode_DoesNotShowTheNoteInput)
{
    //! [GIVEN] The published view in the note input
    givenTheControlsOfTheHost();
    m_view->setPublishMode(true);
    m_view->setNotation(m_notation);
    ON_CALL(*m_noteInput, isNoteInputMode()).WillByDefault(Return(true));

    //! [WHEN] The controls are painted
    m_scene->paintControls(nullptr);

    //! [THEN] The note input is not shown
    EXPECT_FALSE(m_noteInputCursor->isVisible);
    EXPECT_FALSE(m_tupletMarker->isVisible);
}

TEST_F(Notation_NotationSceneBaseTests, SetNotation_TheControlsOfTheHostGetTheNotation)
{
    //! [GIVEN] The controls of the host
    givenTheControlsOfTheHost();

    //! [WHEN] The notation is set
    m_view->setNotation(m_notation);

    //! [THEN] All the controls have it
    EXPECT_EQ(m_noteInputCursor->notation, m_notation);
    EXPECT_EQ(m_loopIn->notation, m_notation);
    EXPECT_EQ(m_playbackCursor->notation, m_notation);
    EXPECT_EQ(m_panel->notation, m_notation);
}

TEST_F(Notation_NotationSceneBaseTests, LoopBoundariesChanged_TheLoopMarkersFollowTheLoop)
{
    //! [GIVEN] The loop markers of the host
    givenTheControlsOfTheHost();
    m_view->setNotation(m_notation);
    ASSERT_FALSE(m_loopIn->isVisible);

    //! [WHEN] The loop is enabled
    m_loop.enabled = true;
    m_loop.loopInTick = Fraction(1, 4);
    m_loop.loopOutTick = Fraction(3, 4);
    m_loopChanged.notify();

    //! [THEN] The markers are visible at the boundaries of the loop
    EXPECT_TRUE(m_loopIn->isVisible);
    EXPECT_TRUE(m_loopOut->isVisible);
    EXPECT_EQ(m_loopIn->position, Fraction(1, 4));
    EXPECT_EQ(m_loopOut->position, Fraction(3, 4));
}

TEST_F(Notation_NotationSceneBaseTests, SetPlaybackCursorControl_Nullptr_PutsTheBaseCursorBack)
{
    //! [GIVEN] The cursor of the host in the slot
    givenTheControlsOfTheHost();

    //! [WHEN] It is removed
    m_scene->setPlaybackCursorControl(nullptr);

    //! [THEN] The base cursor is in the slot
    EXPECT_NE(dynamic_cast<PlaybackCursor*>(m_scene->playbackCursorControl().get()), nullptr);
}

TEST_F(Notation_NotationSceneBaseTests, NotationChanged_NoteInput_ShowsTheShadowNoteAtThePointer)
{
    //! [GIVEN] The note input with the visible shadow note, the pointer is over the view
    m_view->setNotation(m_notation);
    m_scene->setLastPointerPosition(PointF(100, 50));
    ON_CALL(*m_noteInput, isNoteInputMode()).WillByDefault(Return(true));

    ShadowNote shadowNote(m_score.get());
    shadowNote.setVisible(true);
    ON_CALL(*m_interactions.front(), shadowNote()).WillByDefault(Return(&shadowNote));

    //! [THEN] The shadow note is shown at the pointer (e.g. after the layout moved the notes)
    EXPECT_CALL(*m_interactions.front(), showShadowNoteForPosition(m_view->toLogical(PointF(100, 50)))).Times(1);

    //! [WHEN] The notation is changed
    notationChanged(RectF());
}

TEST_F(Notation_NotationSceneBaseTests, ShadowNoteChanged_RedrawsTheOldAndTheNewArea)
{
    //! [GIVEN] The shadow note was at one place
    m_view->setNotation(m_notation);
    ON_CALL(*m_interactions.front(), shadowNoteRect()).WillByDefault(Return(RectF(10, 10, 5, 5)));
    m_shadowNoteChanged.send(true);

    //! [WHEN] It is moved to another place
    m_view->redraws.clear();
    ON_CALL(*m_interactions.front(), shadowNoteRect()).WillByDefault(Return(RectF(50, 10, 5, 5)));
    m_shadowNoteChanged.send(true);

    //! [THEN] The old and the new places are redrawn
    ASSERT_EQ(m_view->redraws.size(), 2u);
    EXPECT_EQ(m_view->redraws.at(0), m_view->fromLogical(RectF(10, 10, 5, 5)));
    EXPECT_EQ(m_view->redraws.at(1), m_view->fromLogical(RectF(50, 10, 5, 5)));
}

// Time

using namespace std::chrono_literals;

TEST_F(Notation_NotationSceneBaseTests, Playing_Advance_MovesTheCursorToTheEstimatedPosition)
{
    //! [GIVEN] The playback at 1 second started at the time T
    givenTheControlsOfTheHost();
    m_scene->now = NotationSceneBase::TimePoint(10s);
    ON_CALL(*m_viewPlayback, isPlaying()).WillByDefault(Return(true));
    ON_CALL(*m_viewPlayback, playbackPosition()).WillByDefault(Return(secs_t(1.0)));
    m_view->setNotation(m_notation);

    //! [THEN] The cursor is visible at 1 second (1000 ticks in the test), the host knows the playback is started
    EXPECT_TRUE(m_playbackCursor->isVisible);
    EXPECT_EQ(m_playbackCursor->lastTick, 1000u);
    EXPECT_EQ(m_scene->playingChanges.back(), true);

    //! [WHEN] The time goes on by 0.5 second
    m_scene->advance(NotationSceneBase::TimePoint(10s + 500ms));

    //! [THEN] The cursor is at 1.5 second
    EXPECT_EQ(m_playbackCursor->lastTick, 1500u);
}

TEST_F(Notation_NotationSceneBaseTests, Playing_TheSceneNeedsTheNextAdvanceForTheCursor)
{
    //! [GIVEN] Nothing is played, no text is edited
    m_scene->now = NotationSceneBase::TimePoint(10s);
    m_view->setNotation(m_notation);

    //! [THEN] The scene doesn't need the time
    EXPECT_FALSE(m_scene->nextAdvanceTime().has_value());

    //! [WHEN] The playback is started
    const int schedulesBeforePlayback = m_scene->advanceSchedules;
    ON_CALL(*m_viewPlayback, isPlaying()).WillByDefault(Return(true));
    m_isPlayingChanged.send(true);

    //! [THEN] The scene needs the time to move the cursor soon, and asks the host
    ASSERT_TRUE(m_scene->nextAdvanceTime().has_value());
    EXPECT_GT(*m_scene->nextAdvanceTime(), m_scene->now);
    EXPECT_LE(*m_scene->nextAdvanceTime(), m_scene->now + 50ms);
    EXPECT_GT(m_scene->advanceSchedules, schedulesBeforePlayback);

    //! [WHEN] The playback is stopped
    ON_CALL(*m_viewPlayback, isPlaying()).WillByDefault(Return(false));
    m_isPlayingChanged.send(false);

    //! [THEN] The scene doesn't need the time anymore
    EXPECT_FALSE(m_scene->nextAdvanceTime().has_value());
}

TEST_F(Notation_NotationSceneBaseTests, Playing_TheUserMovedTheCanvas_TheCanvasFollowsTheCursorOnlyAfter2Seconds)
{
    //! [GIVEN] The playback, the cursor is far to the right of the view
    givenTheControlsOfTheHost();
    m_view->setScrollAreaLimited(false);
    m_scene->now = NotationSceneBase::TimePoint(10s);
    ON_CALL(*m_viewPlayback, isPlaying()).WillByDefault(Return(true));
    m_view->setNotation(m_notation);
    m_playbackCursor->rect = RectF(5000, 10, 2, 50);

    //! [WHEN] The user moved the canvas
    ASSERT_TRUE(m_view->moveCanvas(-1, 0));
    const RectF viewportAfterTheUser = m_view->viewport();

    //! [THEN] For 2 seconds the canvas doesn't follow the cursor
    m_scene->advance(NotationSceneBase::TimePoint(11s));
    EXPECT_EQ(m_view->viewport(), viewportAfterTheUser);

    //! [THEN] Then it does
    m_scene->advance(NotationSceneBase::TimePoint(12s + 100ms));
    EXPECT_TRUE(m_view->viewport().contains(m_playbackCursor->rect));
}

TEST_F(Notation_NotationSceneBaseTests, TextCursorBlinking_MainView_BlinksEveryHalfPeriod)
{
    //! [GIVEN] The main view, the text cursor blinks with the period of 1 second
    m_scene->setIsMainView(true);
    m_scene->now = NotationSceneBase::TimePoint(10s);
    ON_CALL(*m_viewConfiguration, cursorFlashTimeMs()).WillByDefault(Return(1000));
    ON_CALL(*m_interactions.front(), isTextCursorBlinking()).WillByDefault(Return(true));
    m_view->setNotation(m_notation);

    //! [THEN] The scene needs the time after the half of the period
    ASSERT_TRUE(m_scene->nextAdvanceTime().has_value());
    EXPECT_EQ(*m_scene->nextAdvanceTime(), NotationSceneBase::TimePoint(10s + 500ms));

    //! [THEN] The cursor blinks at the half of the period, not before
    EXPECT_CALL(*m_interactions.front(), blinkTextCursor()).Times(1);
    m_scene->advance(NotationSceneBase::TimePoint(10s + 400ms));
    m_scene->advance(NotationSceneBase::TimePoint(10s + 500ms));

    //! [THEN] The next blink is after the next half of the period
    EXPECT_EQ(*m_scene->nextAdvanceTime(), NotationSceneBase::TimePoint(11s));
}

TEST_F(Notation_NotationSceneBaseTests, TextCursorBlinking_NotTheMainView_DoesNotBlink)
{
    //! [GIVEN] Not the main view (e.g. the navigator), the text cursor blinks
    ON_CALL(*m_viewConfiguration, cursorFlashTimeMs()).WillByDefault(Return(1000));
    ON_CALL(*m_interactions.front(), isTextCursorBlinking()).WillByDefault(Return(true));

    //! [THEN] The view doesn't blink it
    EXPECT_CALL(*m_interactions.front(), blinkTextCursor()).Times(0);

    //! [WHEN] The time goes on
    m_view->setNotation(m_notation);
    m_scene->advance(NotationSceneBase::TimePoint(100s));
    EXPECT_FALSE(m_scene->nextAdvanceTime().has_value());
}

// The host: the menus, the popups, the focus

TEST_F(Notation_NotationSceneBaseTests, ShowElementPopup_TheSameTypeIsOpen_DoesNotOpenItAgain)
{
    //! [WHEN] The popup of a dynamic is shown twice
    m_scene->showElementPopup(ElementType::DYNAMIC);
    m_scene->showElementPopup(ElementType::DYNAMIC);

    //! [THEN] It is opened once
    const std::vector<ElementPopupType> expected { ElementPopupType::Dynamic };
    EXPECT_EQ(m_scene->openedPopups, expected);
    EXPECT_TRUE(m_scene->isElementPopupOpen(ElementPopupType::Dynamic));
}

TEST_F(Notation_NotationSceneBaseTests, HideElementPopup_AnotherType_DoesNotCloseTheOpenPopup)
{
    //! [GIVEN] The popup of a dynamic is open
    m_scene->showElementPopup(ElementType::DYNAMIC);

    //! [WHEN] The popup of a text is hidden
    m_scene->hideElementPopup(ElementPopupType::Text);

    //! [THEN] The popup of the dynamic stays
    EXPECT_EQ(m_scene->closedPopups, 0);
    EXPECT_TRUE(m_scene->isElementPopupOpen(ElementPopupType::Dynamic));

    //! [WHEN] Any popup is hidden
    m_scene->hideElementPopup();

    //! [THEN] It is closed
    EXPECT_EQ(m_scene->closedPopups, 1);
    EXPECT_FALSE(m_scene->isElementPopupOpen(ElementPopupType::Dynamic));
}

TEST_F(Notation_NotationSceneBaseTests, ToggleElementPopup_OpensAndCloses)
{
    //! [WHEN] The popup of a dynamic is toggled twice
    m_scene->toggleElementPopup(ElementType::DYNAMIC);
    m_scene->toggleElementPopup(ElementType::DYNAMIC);

    //! [THEN] It is opened and closed
    EXPECT_EQ(m_scene->openedPopups.size(), 1u);
    EXPECT_EQ(m_scene->closedPopups, 1);
}

TEST_F(Notation_NotationSceneBaseTests, SetElementPopupOpen_TheHostClosedThePopup_ItCanBeOpenedAgain)
{
    //! [GIVEN] The popup of a dynamic was open, the user closed it in the host
    m_scene->showElementPopup(ElementType::DYNAMIC);
    m_scene->setElementPopupOpen(ElementPopupType::Undefined);

    //! [WHEN] It is shown again
    m_scene->showElementPopup(ElementType::DYNAMIC);

    //! [THEN] It is opened again
    EXPECT_EQ(m_scene->openedPopups.size(), 2u);
}

TEST_F(Notation_NotationSceneBaseTests, ShowContextMenu_NoPosition_OpensItInTheCenterOfTheView)
{
    //! [WHEN] The context menu is shown without the position (e.g. by the keyboard)
    m_scene->showContextMenu(ElementType::NOTE, std::nullopt);

    //! [THEN] It is in the center of the view
    ASSERT_EQ(m_scene->openedMenus.size(), 1u);
    EXPECT_EQ(m_scene->openedMenus.front().first, ElementType::NOTE);
    EXPECT_EQ(m_scene->openedMenus.front().second, PointF(400, 300));
}

TEST_F(Notation_NotationSceneBaseTests, ShowContextMenu_AtTheTopLeftCorner_OpensItThere)
{
    //! [WHEN] The context menu is shown at (0, 0) of the view
    m_scene->showContextMenu(ElementType::NOTE, PointF(0, 0));

    //! [THEN] It is at (0, 0), not in the center
    ASSERT_EQ(m_scene->openedMenus.size(), 1u);
    EXPECT_EQ(m_scene->openedMenus.front().second, PointF(0, 0));
}

TEST_F(Notation_NotationSceneBaseTests, ShowContextMenu_Readonly_DoesNotOpenIt)
{
    //! [GIVEN] The readonly view
    m_scene->setReadonly(true);

    //! [WHEN] The context menu is shown
    m_scene->showContextMenu(ElementType::NOTE, PointF(10, 10));

    //! [THEN] Nothing is opened
    EXPECT_TRUE(m_scene->openedMenus.empty());
}

TEST_F(Notation_NotationSceneBaseTests, HideContextMenu_ClosesItOnlyIfItIsOpen)
{
    //! [WHEN] The closed menu is hidden
    m_scene->hideContextMenu();

    //! [THEN] Nothing is called
    EXPECT_EQ(m_scene->closedMenus, 0);

    //! [WHEN] The host says it is open, and it is hidden
    m_scene->setContextMenuOpen(true);
    m_scene->hideContextMenu();

    //! [THEN] It is closed
    EXPECT_EQ(m_scene->closedMenus, 1);
}

TEST_F(Notation_NotationSceneBaseTests, TextEditing_TheViewAcceptsTheTextInputOnlyWhileTheTextIsEdited)
{
    m_view->setNotation(m_notation);

    //! [WHEN] The text is edited and then the editing is ended
    m_textEditingStarted.notify();
    m_textEditingEnded.send(nullptr);

    //! [THEN] The view accepted the text input and then stopped
    const std::vector<bool> expected { true, false };
    EXPECT_EQ(m_scene->textInputChanges, expected);
}

TEST_F(Notation_NotationSceneBaseTests, SetNotation_WhileTheTextIsEdited_TheViewStopsTheTextInput)
{
    //! [GIVEN] The text of the notation is edited
    m_view->setNotation(m_notation);
    ON_CALL(*m_interactions.front(), isTextEditingStarted()).WillByDefault(Return(true));

    //! [WHEN] The view gets another notation
    m_view->setNotation(nullptr);

    //! [THEN] The view stops the text input (the end of the editing is not received anymore)
    const std::vector<bool> expected { false };
    EXPECT_EQ(m_scene->textInputChanges, expected);
}

TEST_F(Notation_NotationSceneBaseTests, NoteInputStarted_WithTheFocus_RequestsTheFocus)
{
    givenTheNoteInputStarts();
    m_view->setNotation(m_notation);

    //! [WHEN] The note input is started without and with the focus on the notation
    m_noteInputStarted.send(false);
    m_noteInputStarted.send(true);

    //! [THEN] The focus is requested once
    EXPECT_EQ(m_scene->focusRequests, 1);
}

TEST_F(Notation_NotationSceneBaseTests, SetNotation_NotifiesAfterTheNotationIsSet)
{
    //! [GIVEN] The controllers follow the notation of the view of the scene
    INotationPtr notationOnNotify;
    async::Asyncable receiver;
    m_view->notationChanged().onNotify(&receiver, [this, &notationOnNotify]() {
        notationOnNotify = m_view->notation();
    });

    //! [WHEN] The notation is set
    m_view->setNotation(m_notation);

    //! [THEN] They know it, and the view already has it
    EXPECT_EQ(notationOnNotify, m_notation);
}

// The controllers of the view

namespace {
//! NOTE The input controller of a product
class ProductInputController : public NotationSceneInputController
{
public:
    using NotationSceneInputController::NotationSceneInputController;
};

class NotationContextConfigurationMock : public INotationContextConfiguration
{
public:
    MOCK_METHOD(double, guiScaling, (), (const, override));
    MOCK_METHOD(double, notationScaling, (), (const, override));
    MOCK_METHOD(double, scalingFromZoomPercentage, (int), (const, override));
    MOCK_METHOD(int, zoomPercentageFromScaling, (double), (const, override));
};

class ProductScene : public NotationSceneBase
{
public:
    using NotationSceneBase::NotationSceneBase;

protected:
        std::unique_ptr<NotationSceneInputController> createInputController() override
    {
        return std::make_unique<ProductInputController>(view(), this, notationView()->viewController(), iocContext());
    }
};
}

TEST_F(Notation_NotationSceneBaseTests, Init_CreatesTheControllers_TheViewControllerReceivesTheCommandsOfTheView)
{
    //! [GIVEN] The services of the controllers (the configuration of the engraving is registered by its module)
    auto commandsController = std::make_shared<NiceMock<NotationCommandsControllerMock> >();
    modularity::ioc(m_iocCtx)->registerExport<INotationCommandsController>(TEST_MODULE, commandsController);
    ON_CALL(*m_configuration, possibleZoomPercentageList()).WillByDefault(Return(std::vector<int> { 100 }));

    //! [THEN] The view controller of the scene receives the commands of the view
    EXPECT_CALL(*commandsController, setViewController(NotNull())).Times(1);

    //! [WHEN] The scene of a product is inited
    ProductScene scene(m_iocCtx);
    auto* view = new NotationViewBase(m_iocCtx);
    scene.setView(view);
    scene.init();

    //! [THEN] The controllers are created, the input controller is the product's one, both use the scene
    ASSERT_NE(view->viewController(), nullptr);
    EXPECT_NE(dynamic_cast<ProductInputController*>(scene.inputController()), nullptr);

    //! [WHEN] The scene becomes readonly
    scene.setReadonly(true);

    //! [THEN] The controllers are readonly too
    EXPECT_TRUE(view->viewController()->readonly());
    EXPECT_TRUE(scene.inputController()->readonly());
}

TEST_F(Notation_NotationSceneBaseTests, AdjustToViewSize_TheFirstTime_InitsTheZoomAndThePosition)
{
    //! [GIVEN] The inited scene with the notation, its matrix is not inited yet
    auto commandsController = std::make_shared<NiceMock<NotationCommandsControllerMock> >();
    modularity::ioc(m_iocCtx)->registerExport<INotationCommandsController>(TEST_MODULE, commandsController);
    auto contextConfiguration = std::make_shared<NiceMock<NotationContextConfigurationMock> >();
    ON_CALL(*contextConfiguration, scalingFromZoomPercentage(_)).WillByDefault([](int percentage) { return percentage / 100.0; });
    modularity::ioc(m_iocCtx)->registerExport<INotationContextConfiguration>(TEST_MODULE, contextConfiguration);
    ON_CALL(*m_configuration, possibleZoomPercentageList()).WillByDefault(Return(std::vector<int> { 50, 100, 200 }));
    ON_CALL(*m_configuration, defaultZoomType()).WillByDefault(Return(ZoomType::Percentage));
    ON_CALL(*m_configuration, defaultZoom()).WillByDefault(Return(200));

    m_scene->init();
    m_view->setNotation(m_notation);

    //! [THEN] The default zoom is set and the matrix of the notation becomes inited
    EXPECT_CALL(viewState(), setMatrixInited(true)).Times(1);

    //! [WHEN] The view gets its size
    m_view->adjustToViewSize();

    EXPECT_DOUBLE_EQ(m_view->currentScaling(), 2.0);

    //! [WHEN] The matrix is inited and the view is resized again
    ON_CALL(viewState(), isMatrixInited()).WillByDefault(Return(true));
    ON_CALL(viewState(), zoomType()).WillByDefault(Return(ValCh<ZoomType> { ZoomType::Percentage }));
    m_view->adjustToViewSize();

    //! [THEN] The zoom is kept (setMatrixInited is called only once)
    EXPECT_DOUBLE_EQ(m_view->currentScaling(), 2.0);
}
