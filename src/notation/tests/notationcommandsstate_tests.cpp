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

#include "interactive/tests/mocks/interactivemock.h"
#include "project/tests/mocks/notationprojectmock.h"
#include "project/tests/mocks/projectsessionmock.h"
#include "notation/tests/mocks/notationcommandscontrollermock.h"

#include "notation/internal/notationcommandsstate.h"
#include "notation/notationcommands.h"

using namespace ::testing;
using namespace muse;
using namespace mu::notation;

namespace {
const std::string TEST_MODULE("notation_utests");
const modularity::IoCID TEST_CONTEXT_ID = 2;
}

class Notation_NotationCommandsStateTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        m_controller = std::make_shared<NiceMock<NotationCommandsControllerMock> >();
        modularity::ioc(m_iocCtx)->registerExport<INotationCommandsController>(TEST_MODULE, m_controller);

        m_session = std::make_shared<NiceMock<mu::project::ProjectSessionMock> >();
        modularity::ioc(m_iocCtx)->registerExport<mu::project::IProjectSession>(TEST_MODULE, m_session);

        m_interactive = std::make_shared<NiceMock<InteractiveMock> >();
        modularity::ioc(m_iocCtx)->registerExport<IInteractive>(TEST_MODULE, m_interactive);

        // Without this every command is disabled
        ON_CALL(*m_session, project()).WillByDefault(Return(std::make_shared<NiceMock<mu::project::NotationProjectMock> >()));
        ON_CALL(*m_interactive, isOpened(An<const Uri&>())).WillByDefault(Return(RetVal<bool>::make_ok(true)));

        m_state = std::make_unique<NotationCommandsState>(m_iocCtx);
    }

    void TearDown() override
    {
        m_state.reset();
        modularity::removeIoC(m_iocCtx);
    }

    modularity::ContextPtr m_iocCtx;
    std::shared_ptr<NotationCommandsControllerMock> m_controller;
    std::shared_ptr<mu::project::ProjectSessionMock> m_session;
    std::shared_ptr<InteractiveMock> m_interactive;
    std::unique_ptr<NotationCommandsState> m_state;
};

// On macOS the native menu item would take Cmd+B away from bold text.
TEST_F(Notation_NotationCommandsStateTests, AppendMeasureWhileTextEditing)
{
    ON_CALL(*m_controller, isTextEditing()).WillByDefault(Return(true));

#ifdef __APPLE__
    EXPECT_FALSE(m_state->commandState(AppendMeasureCommand::id).enabled);
#else
    EXPECT_TRUE(m_state->commandState(AppendMeasureCommand::id).enabled);
#endif
}

TEST_F(Notation_NotationCommandsStateTests, AppendMeasureEnabledWhenNotTextEditing)
{
    ON_CALL(*m_controller, isTextEditing()).WillByDefault(Return(false));

    EXPECT_TRUE(m_state->commandState(AppendMeasureCommand::id).enabled);
}
