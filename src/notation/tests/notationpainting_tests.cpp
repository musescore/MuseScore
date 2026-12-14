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
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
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
#include "engraving/dom/spanner.h"

#include "notation/inotationcontextconfiguration.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationpainting.h"
#include "notation/internal/notation.h"
#include "notation/tests/mocks/clipboardmock.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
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

class Notation_NotationPaintingTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        m_uiConfiguration = std::make_shared<NiceMock<UiContextConfigurationMock> >();
        ON_CALL(*m_uiConfiguration, logicalDpi()).WillByDefault(Return(96.0));
        modularity::ioc(m_iocCtx)->registerExport<muse::ui::IUiContextConfiguration>(TEST_MODULE, m_uiConfiguration);

        //! NOTE The page debug painting of engraving needs it
        m_engravingConfiguration = std::make_shared<NiceMock<EngravingContextConfigurationMock> >();
        ON_CALL(*m_engravingConfiguration, guiScaling()).WillByDefault(Return(1.0));
        modularity::ioc(m_iocCtx)->registerExport<IEngravingContextConfiguration>(TEST_MODULE, m_engravingConfiguration);

        //! NOTE The interaction scales the grips and the lasso by it
        m_notationContextConfiguration = std::make_shared<NiceMock<NotationContextConfigurationMock> >();
        ON_CALL(*m_notationContextConfiguration, guiScaling()).WillByDefault(Return(1.0));
        modularity::ioc(m_iocCtx)->registerExport<INotationContextConfiguration>(TEST_MODULE, m_notationContextConfiguration);

        m_selectInstrumentScenario = std::make_shared<NiceMock<SelectInstrumentsScenarioMock> >();
        modularity::ioc(m_iocCtx)->registerExport<ISelectInstrumentsScenario>(TEST_MODULE, m_selectInstrumentScenario);

        m_configuration = std::make_shared<NiceMock<NotationConfigurationMock> >();
        modularity::globalIoc()->registerExport<INotationConfiguration>(TEST_MODULE, m_configuration);

        m_viewConfiguration = std::make_shared<NiceMock<NotationViewConfigurationMock> >();
        modularity::globalIoc()->registerExport<INotationViewConfiguration>(TEST_MODULE, m_viewConfiguration);

        m_clipboard = std::make_shared<NiceMock<ClipboardMock> >();
        modularity::globalIoc()->registerExport<IClipboard>(TEST_MODULE, m_clipboard);

        m_score.reset(ScoreRW::readScore(TEST_SCORE_PATH, false, nullptr, m_iocCtx));
        m_notation = std::make_shared<Notation>(nullptr, m_iocCtx, m_score.get());
    }

    void TearDown() override
    {
        //! NOTE The notation doesn't own the score
        m_notation.reset();
        m_score.reset();

        modularity::globalIoc()->unregister<INotationConfiguration>(TEST_MODULE);
        modularity::globalIoc()->unregister<INotationViewConfiguration>(TEST_MODULE);
        modularity::globalIoc()->unregister<IClipboard>(TEST_MODULE);
        modularity::removeIoC(m_iocCtx);
    }

    //! NOTE Records the calls of the painter and returns them as a text, so they can be compared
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

    static INotationPainting::ViewOptions viewOptions(bool isPaintInteraction)
    {
        INotationPainting::ViewOptions opt;
        opt.frameRect = RectF(0.0, 0.0, 100000.0, 100000.0);
        opt.isPaintInteraction = isPaintInteraction;
        return opt;
    }

    std::string recordViewAtOnce() const
    {
        return record([this](Painter* painter) {
            m_notation->painting()->paintView(painter, viewOptions(/*isPaintInteraction*/ true));
        });
    }

    std::string recordViewSeparately() const
    {
        return record([this](Painter* painter) {
            m_notation->painting()->paintView(painter, viewOptions(/*isPaintInteraction*/ false));
            m_notation->painting()->paintInteraction(painter);
        });
    }

    std::string recordScoreOnly() const
    {
        return record([this](Painter* painter) {
            m_notation->painting()->paintView(painter, viewOptions(/*isPaintInteraction*/ false));
        });
    }

    void selectFirstMeasure()
    {
        m_notation->interaction()->select({ m_score->firstMeasure() }, SelectType::SINGLE);
    }

    //! NOTE The grips of the edited element are painted with the color that depends on the inversion
    void startEditingHairpin()
    {
        for (const auto& pair : m_score->spanner()) {
            Spanner* spanner = pair.second;
            if (!spanner->isHairpin() || spanner->spannerSegments().empty()) {
                continue;
            }

            EngravingItem* segment = spanner->frontSegment();
            m_notation->interaction()->select({ segment }, SelectType::SINGLE);
            m_notation->interaction()->startEditElement(segment);
            return;
        }
    }

    modularity::ContextPtr m_iocCtx;
    std::shared_ptr<UiContextConfigurationMock> m_uiConfiguration;
    std::shared_ptr<EngravingContextConfigurationMock> m_engravingConfiguration;
    std::shared_ptr<NotationContextConfigurationMock> m_notationContextConfiguration;
    std::shared_ptr<SelectInstrumentsScenarioMock> m_selectInstrumentScenario;
    std::shared_ptr<NotationConfigurationMock> m_configuration;
    std::shared_ptr<NotationViewConfigurationMock> m_viewConfiguration;
    std::shared_ptr<ClipboardMock> m_clipboard;
    std::unique_ptr<MasterScore> m_score;
    std::shared_ptr<Notation> m_notation;
};

TEST_F(Notation_NotationPaintingTests, PaintViewWithoutInteraction_DoesNotPaintTheInteraction)
{
    //! [GIVEN] A selected measure, the selection is painted by the interaction
    selectFirstMeasure();

    //! [WHEN] Painting the view at once and only the score
    const std::string atOnce = recordViewAtOnce();
    const std::string scoreOnly = recordScoreOnly();

    //! [THEN] The score only has no selection
    EXPECT_NE(scoreOnly, atOnce);
}

TEST_F(Notation_NotationPaintingTests, PaintViewSeparately_PaintsTheSameAsAtOnce)
{
    //! [GIVEN] A selected measure, the selection is painted by the interaction
    selectFirstMeasure();

    //! [WHEN] Painting the view at once and the score and the interaction separately
    const std::string atOnce = recordViewAtOnce();
    const std::string separately = recordViewSeparately();

    //! [THEN] The calls of the painter are the same
    EXPECT_EQ(separately, atOnce);
}

TEST_F(Notation_NotationPaintingTests, PaintViewSeparately_InvertedScore_PaintsTheSameAsAtOnce)
{
    //! [GIVEN] The inverted score and an edited hairpin with grips
    ON_CALL(*m_viewConfiguration, shouldInvertScore()).WillByDefault(Return(true));
    startEditingHairpin();
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());

    //! [WHEN] Painting the view at once and the score and the interaction separately
    const std::string atOnce = recordViewAtOnce();
    const std::string separately = recordViewSeparately();

    //! [THEN] The interaction is painted with the same inversion as at once
    EXPECT_EQ(separately, atOnce);
}
