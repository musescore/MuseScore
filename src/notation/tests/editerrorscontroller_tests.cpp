/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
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

#include "interactive/tests/mocks/interactivemock.h"

#include "engraving/editing/editerror.h"

#include "notation/internal/editerrorscontroller.h"
#include "notation/tests/mocks/notationconfigurationmock.h"

using namespace ::testing;
using namespace muse;
using namespace mu::engraving;
using namespace mu::notation;

namespace {
const std::string TEST_MODULE("notation_utests");
const modularity::IoCID TEST_CONTEXT_ID = 1;
}

class Notation_EditErrorsControllerTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        m_interactive = std::make_shared<NiceMock<InteractiveMock> >();
        modularity::ioc(m_iocCtx)->registerExport<IInteractive>(TEST_MODULE, m_interactive);

        m_configuration = std::make_shared<NiceMock<NotationConfigurationMock> >();
        modularity::globalIoc()->registerExport<INotationConfiguration>(TEST_MODULE, m_configuration);
        ON_CALL(*m_configuration, needToShowMScoreError(_)).WillByDefault(Return(true));

        m_controller = std::make_unique<EditErrorsController>(m_iocCtx);
    }

    void TearDown() override
    {
        m_controller.reset();

        modularity::globalIoc()->unregister<INotationConfiguration>(TEST_MODULE);
        modularity::removeIoC(m_iocCtx);
    }

    static async::Promise<IInteractive::Result> openDialog()
    {
        return async::make_promise<IInteractive::Result>([](auto, auto) {
            return async::Promise<IInteractive::Result>::dummy_result();
        }, async::PromiseType::AsyncByBody);
    }

    modularity::ContextPtr m_iocCtx;
    std::shared_ptr<InteractiveMock> m_interactive;
    std::shared_ptr<NotationConfigurationMock> m_configuration;
    std::unique_ptr<EditErrorsController> m_controller;
};

TEST_F(Notation_EditErrorsControllerTests, ShowError_ShowsTheTextOfThatError)
{
    EXPECT_CALL(*m_interactive, info("Tuplet cannot cross barlines", _, _, _, _, _)).WillOnce(Return(openDialog()));

    m_controller->showError(TupletCrossesBarCode);
}

TEST_F(Notation_EditErrorsControllerTests, ShowError_SuccessWithWarning_ShowsTheWarning)
{
    EXPECT_CALL(*m_interactive, info("Some fretboard diagrams could not be transposed", _, _, _, _, _)).WillOnce(Return(openDialog()));

    m_controller->showError(make_ok_with_warning(TransposeNoFretDiagramCode));
}

TEST_F(Notation_EditErrorsControllerTests, ShowError_NothingToTellTheUser_ShowsNothing)
{
    EXPECT_CALL(*m_interactive, info(_, _, _, _, _, _)).Times(0);

    m_controller->showError(make_ok());
    m_controller->showError(Ret(UnknownErrorCode));
}

TEST_F(Notation_EditErrorsControllerTests, ShowError_UserChoseNotToShowItAgain_ShowsNothing)
{
    // existing settings contain keys in this form
    EXPECT_CALL(*m_configuration, needToShowMScoreError("TUPLET_CROSSES_BAR")).WillOnce(Return(false));
    EXPECT_CALL(*m_interactive, info(_, _, _, _, _, _)).Times(0);

    m_controller->showError(TupletCrossesBarCode);
}
