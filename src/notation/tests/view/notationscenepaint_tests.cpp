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

#include <functional>

#include "modularity/ioc.h"

#include "draw/bufferedpaintprovider.h"
#include "draw/painter.h"
#include "draw/utils/drawdatajson.h"
#include "ui/iuicontextconfiguration.h"

#include "engraving/iengravingcontextconfiguration.h"
#include "engraving/tests/utils/scorerw.h"

#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"

#include "notation/inotationcontextconfiguration.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationpainting.h"
#include "notation/internal/notation.h"
#include "notation/view/notationscenebase.h"
#include "notation/view/notationviewbase.h"

#include "notation/tests/mocks/clipboardmock.h"
#include "notation/tests/mocks/masternotationmock.h"
#include "notation/tests/mocks/notationautomationmock.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationplaybackmock.h"
#include "notation/tests/mocks/notationviewconfigurationmock.h"
#include "notation/tests/mocks/selectinstrumentsscenariomock.h"

using namespace ::testing;
using namespace muse;
using namespace muse::draw;
using namespace mu::engraving;
using namespace mu::notation;

namespace {
const String TEST_SCORE_PATH(u"data/test.mscx");
const std::string TEST_MODULE("notation_utests");
const modularity::IoCID TEST_CONTEXT_ID = 1;

class UiContextConfigurationMock : public muse::ui::IUiContextConfiguration
{
public:
    MOCK_METHOD(double, guiScaling, (), (const, override));
    MOCK_METHOD(double, physicalDpi, (), (const, override));
    MOCK_METHOD(double, logicalDpi, (), (const, override));
};

class EngravingContextConfigurationMock : public IEngravingContextConfiguration
{
public:
    MOCK_METHOD(double, guiScaling, (), (const, override));
    MOCK_METHOD(bool, isAccessibleEnabled, (), (const, override));
};

class NotationContextConfigurationMock : public INotationContextConfiguration
{
public:
    MOCK_METHOD(double, guiScaling, (), (const, override));
    MOCK_METHOD(double, notationScaling, (), (const, override));
    MOCK_METHOD(double, scalingFromZoomPercentage, (int), (const, override));
    MOCK_METHOD(int, zoomPercentageFromScaling, (double), (const, override));
};
}

//! NOTE The frame of the base scene, recorded by the painter, on the real notation
class Notation_NotationScenePaintTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        auto uiConfiguration = std::make_shared<NiceMock<UiContextConfigurationMock> >();
        ON_CALL(*uiConfiguration, logicalDpi()).WillByDefault(Return(96.0));
        modularity::ioc(m_iocCtx)->registerExport<muse::ui::IUiContextConfiguration>(TEST_MODULE, uiConfiguration);

        auto engravingConfiguration = std::make_shared<NiceMock<EngravingContextConfigurationMock> >();
        ON_CALL(*engravingConfiguration, guiScaling()).WillByDefault(Return(1.0));
        modularity::ioc(m_iocCtx)->registerExport<IEngravingContextConfiguration>(TEST_MODULE, engravingConfiguration);

        auto notationContextConfiguration = std::make_shared<NiceMock<NotationContextConfigurationMock> >();
        ON_CALL(*notationContextConfiguration, guiScaling()).WillByDefault(Return(1.0));
        modularity::ioc(m_iocCtx)->registerExport<INotationContextConfiguration>(TEST_MODULE, notationContextConfiguration);

        modularity::ioc(m_iocCtx)->registerExport<ISelectInstrumentsScenario>(TEST_MODULE,
                                                                              std::make_shared<NiceMock<SelectInstrumentsScenarioMock> >());

        modularity::globalIoc()->registerExport<INotationConfiguration>(TEST_MODULE,
                                                                        std::make_shared<NiceMock<NotationConfigurationMock> >());
        modularity::globalIoc()->registerExport<INotationViewConfiguration>(TEST_MODULE,
                                                                            std::make_shared<NiceMock<NotationViewConfigurationMock> >());
        modularity::globalIoc()->registerExport<IClipboard>(TEST_MODULE, std::make_shared<NiceMock<ClipboardMock> >());

        m_score.reset(ScoreRW::readScore(TEST_SCORE_PATH, false, nullptr, m_iocCtx));
        m_realNotation = std::make_shared<Notation>(nullptr, m_iocCtx, m_score.get());

        //! NOTE The real notation without the master notation, so the playback and the automation are mocked
        m_playback = std::make_shared<NiceMock<NotationPlaybackMock> >();
        ON_CALL(*m_playback, loopBoundaries()).WillByDefault(ReturnRef(m_loop));

        m_automation = std::make_shared<NiceMock<NotationAutomationMock> >();

        m_masterNotation = std::make_shared<NiceMock<MasterNotationMock> >();
        ON_CALL(*m_masterNotation, playback()).WillByDefault(Return(m_playback));
        ON_CALL(*m_masterNotation, automation()).WillByDefault(Return(m_automation));

        m_notation = std::make_shared<NiceMock<NotationMock> >();
        ON_CALL(*m_notation, masterNotation()).WillByDefault(Return(m_masterNotation));
        ON_CALL(*m_notation, painting()).WillByDefault(Return(m_realNotation->painting()));
        ON_CALL(*m_notation, interaction()).WillByDefault(Return(m_realNotation->interaction()));
        ON_CALL(*m_notation, elements()).WillByDefault(Return(m_realNotation->elements()));
        ON_CALL(*m_notation, style()).WillByDefault(Return(m_realNotation->style()));
        ON_CALL(*m_notation, viewState()).WillByDefault(Return(m_realNotation->viewState()));
        ON_CALL(*m_notation, viewMode()).WillByDefault(Return(ViewMode::PAGE));

        m_scene = std::make_unique<NotationSceneBase>(m_iocCtx);
        m_view = new NotationViewBase(m_iocCtx);
        m_scene->setView(m_view);
        m_view->setViewSize(SizeF(800, 600));
        m_view->setNotation(m_notation);
    }

    void TearDown() override
    {
        m_scene.reset();
        m_notation.reset();
        m_realNotation.reset();
        m_score.reset();

        modularity::globalIoc()->unregister<INotationConfiguration>(TEST_MODULE);
        modularity::globalIoc()->unregister<INotationViewConfiguration>(TEST_MODULE);
        modularity::globalIoc()->unregister<IClipboard>(TEST_MODULE);
        modularity::removeIoC(m_iocCtx);
    }

    static std::string record(const std::function<void(Painter*)>& paint)
    {
        std::shared_ptr<BufferedPaintProvider> provider = std::make_shared<BufferedPaintProvider>();
        {
            Painter painter(provider, "test");
            paint(&painter);
        }

        const ByteArray json = DrawDataJson::toJson(provider->drawData());
        return std::string(json.constChar(), json.size());
    }

    //! NOTE The frame as the view painted it before the base scene: the notation with its interaction at once
    std::string recordTheFrameAtOnce(const RectF& viewRect) const
    {
        return record([this, viewRect](Painter* painter) {
            painter->setWorldTransform(m_view->viewTransform().matrix());

            INotationPainting::ViewOptions opt;
            opt.frameRect = m_view->toLogical(viewRect);
            m_realNotation->painting()->paintView(painter, opt);
        });
    }

    modularity::ContextPtr m_iocCtx;
    std::unique_ptr<MasterScore> m_score;
    std::shared_ptr<Notation> m_realNotation;
    std::shared_ptr<NotationPlaybackMock> m_playback;
    std::shared_ptr<NotationAutomationMock> m_automation;
    std::shared_ptr<MasterNotationMock> m_masterNotation;
    std::shared_ptr<NotationMock> m_notation;
    LoopBoundaries m_loop;
    std::unique_ptr<NotationSceneBase> m_scene;
    NotationViewBase* m_view = nullptr;
};

TEST_F(Notation_NotationScenePaintTests, Paint_PaintsTheSameAsTheNotationWithTheInteractionAtOnce)
{
    //! [GIVEN] A selected measure (the interaction paints the selection), the zoom 150%
    m_realNotation->interaction()->select({ m_score->firstMeasure() }, SelectType::SINGLE);
    m_view->setMatrix(Transform().scale(1.5, 1.5));

    //! [WHEN] The scene paints the frame
    const RectF viewRect(0, 0, 800, 600);
    const std::string frame = record([this, viewRect](Painter* painter) {
        m_scene->paint(painter, viewRect);
    });

    //! [THEN] It is the same as the notation with its interaction painted at once (no controls are visible)
    EXPECT_EQ(frame, recordTheFrameAtOnce(viewRect));
}

TEST_F(Notation_NotationScenePaintTests, Paint_Readonly_DoesNotPaintTheInteraction)
{
    //! [GIVEN] A selected measure in the readonly view
    m_realNotation->interaction()->select({ m_score->firstMeasure() }, SelectType::SINGLE);
    m_scene->setReadonly(true);

    //! [WHEN] The scene paints the frame
    const RectF viewRect(0, 0, 800, 600);
    const std::string frame = record([this, viewRect](Painter* painter) {
        m_scene->paint(painter, viewRect);
    });

    //! [THEN] The selection is not painted (as printed)
    EXPECT_NE(frame, recordTheFrameAtOnce(viewRect));
}

TEST_F(Notation_NotationScenePaintTests, View_PaintsOnlyTheScore)
{
    //! [GIVEN] The view of the notation without the scene, a selected measure (the interaction paints the selection)
    NotationViewBase view(m_iocCtx);
    view.setViewSize(SizeF(800, 600));
    view.setNotation(m_notation);

    m_realNotation->interaction()->select({ m_score->firstMeasure() }, SelectType::SINGLE);

    //! [WHEN] The view paints the frame
    const RectF viewRect(0, 0, 800, 600);
    const std::string frame = record([&view, viewRect](Painter* painter) {
        view.paintView(painter, viewRect);
    });

    //! [THEN] It is the score without the interaction
    const std::string score = record([this, &view, viewRect](Painter* painter) {
        painter->setWorldTransform(view.viewTransform().matrix());

        INotationPainting::ViewOptions opt;
        opt.frameRect = view.toLogical(viewRect);
        opt.isPaintInteraction = false;
        m_realNotation->painting()->paintView(painter, opt);
    });

    EXPECT_EQ(frame, score);

    //! [THEN] The scene in the same matrix paints the selection over it
    EXPECT_NE(frame, recordTheFrameAtOnce(viewRect));
}
