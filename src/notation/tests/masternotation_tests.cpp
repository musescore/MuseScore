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

#include "modularity/ioc.h"

#include "engraving/tests/utils/scorerw.h"

#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/tempotext.h"
#include "engraving/types/constants.h"

#include "notation/inotationundostack.h"
#include "notation/internal/masternotation.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/types/scorecreateoptions.h"

using namespace ::testing;
using namespace muse;
using namespace mu::engraving;
using namespace mu::notation;

namespace {
const muse::io::path_t TEMPLATE_PATH("data/template_with_tempo.mscx");
const std::string TEST_MODULE("notation_utests");
const modularity::IoCID TEST_CONTEXT_ID = 1;

constexpr double TEMPLATE_TEMPO = 90.0 / 60.0;
constexpr int CHOSEN_BPM = 200;
constexpr double CHOSEN_TEMPO = CHOSEN_BPM / 60.0;

//! NOTE The tempo timeline stores rounded values
constexpr double TEMPO_ERROR = 1e-5;
}

class Notation_MasterNotationTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        modularity::globalIoc()->registerExport<INotationConfiguration>(TEST_MODULE,
                                                                        std::make_shared<NiceMock<NotationConfigurationMock> >());

        m_masterNotation = std::make_shared<MasterNotation>(nullptr, m_iocCtx);
    }

    void TearDown() override
    {
        //! NOTE The notation doesn't own the score
        m_masterNotation.reset();
        m_score.reset();

        modularity::globalIoc()->unregister<INotationConfiguration>(TEST_MODULE);
        modularity::removeIoC(m_iocCtx);
    }

    //! NOTE The project builds the tempo timeline on load, before the options are applied
    void loadTemplate()
    {
        m_score.reset(ScoreRW::readScore(TEMPLATE_PATH));
        ASSERT_TRUE(m_score);

        m_score->initAutomation();
        m_masterNotation->setMasterScore(m_score.get(), true /*disablePlayback*/);

        ASSERT_EQ(tempoTexts().size(), 1u);
        ASSERT_DOUBLE_EQ(tempoAtStart(), TEMPLATE_TEMPO);
    }

    void applyTemplateOptions(const ScoreCreateOptions& options)
    {
        m_masterNotation->undoStack()->lock();
        m_masterNotation->applyOptions(m_score.get(), options, true /*createdFromTemplate*/);
        m_masterNotation->undoStack()->unlock();
    }

    static ScoreCreateOptions scoreOptions(bool withTempo, bool withPickup = false)
    {
        ScoreCreateOptions options;
        options.withTempo = withTempo;
        options.withPickupMeasure = withPickup;
        options.pickupTimesig = Fraction(1, 4);
        options.tempo.valueBpm = CHOSEN_BPM;
        options.globalTimesig = Fraction(4, 4);
        options.totalMeasures = 4;

        return options;
    }

    std::vector<TempoText*> tempoTexts() const
    {
        std::vector<TempoText*> result;
        for (Segment* segment = m_score->firstSegment(SegmentType::ChordRest); segment;
             segment = segment->next1(SegmentType::ChordRest)) {
            for (EngravingItem* annotation : segment->annotations()) {
                if (annotation->isTempoText()) {
                    result.push_back(toTempoText(annotation));
                }
            }
        }

        return result;
    }

    double tempoAtStart() const
    {
        return m_score->multipliedTempo(Fraction(0, 1)).val;
    }

    modularity::ContextPtr m_iocCtx;
    std::unique_ptr<MasterScore> m_score;
    std::shared_ptr<MasterNotation> m_masterNotation;
};

//! NOTE The tempo chosen in the New score dialog is added after the template is loaded
TEST_F(Notation_MasterNotationTests, ApplyOptions_FromTemplate_UsesChosenTempo)
{
    ASSERT_NO_FATAL_FAILURE(loadTemplate());

    applyTemplateOptions(scoreOptions(true /*withTempo*/));

    ASSERT_EQ(tempoTexts().size(), 1u);
    ASSERT_DOUBLE_EQ(tempoTexts().front()->tempo().val, CHOSEN_TEMPO);
    EXPECT_NEAR(tempoAtStart(), CHOSEN_TEMPO, TEMPO_ERROR);
}

//! NOTE The pickup is the first measure, so the tempo starts there and must carry on into the first full one
TEST_F(Notation_MasterNotationTests, ApplyOptions_FromTemplateWithPickup_UsesChosenTempo)
{
    ASSERT_NO_FATAL_FAILURE(loadTemplate());

    applyTemplateOptions(scoreOptions(true /*withTempo*/, true /*withPickup*/));

    const Measure* pickup = m_score->firstMeasure();
    ASSERT_TRUE(pickup);
    ASSERT_EQ(pickup->ticks(), Fraction(1, 4));
    ASSERT_TRUE(pickup->nextMeasure());
    ASSERT_EQ(tempoTexts().size(), 1u);
    EXPECT_NEAR(tempoAtStart(), CHOSEN_TEMPO, TEMPO_ERROR);
    EXPECT_NEAR(m_score->multipliedTempo(pickup->nextMeasure()->tick()).val, CHOSEN_TEMPO, TEMPO_ERROR);
}

//! NOTE The template's measures are removed, and its tempo with them
TEST_F(Notation_MasterNotationTests, ApplyOptions_FromTemplate_WithoutTempo_DropsTemplateTempo)
{
    ASSERT_NO_FATAL_FAILURE(loadTemplate());

    applyTemplateOptions(scoreOptions(false /*withTempo*/));

    ASSERT_TRUE(tempoTexts().empty());
    EXPECT_NEAR(tempoAtStart(), Constants::DEFAULT_TEMPO.val, TEMPO_ERROR);
}
