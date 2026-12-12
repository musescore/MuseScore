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

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "project/internal/engravingpluginapihelper.h"

#include "notation/tests/mocks/notationelementsmock.h"
#include "notation/tests/mocks/notationmock.h"

#include "mocks/closeprojectscenariomock.h"
#include "mocks/openprojectscenariomock.h"
#include "mocks/projectsessionmock.h"
#include "utils/promisetest.h"

using ::testing::_;
using ::testing::An;
using ::testing::NiceMock;
using ::testing::Return;

using namespace muse;
using namespace mu::project;

namespace mu::project {
//! Plugin code runs `readScore(A); closeScore(nullptr); readScore(B)` without waiting for anything,
//! so the helper has to run those one after another
class EngravingPluginAPIHelperTests : public PromiseTest
{
protected:
    //! An operation of the scenario that stays pending until the test settles it
    struct Pending {
        std::function<void(const Ret&)> settle;
    };

    void SetUp() override
    {
        m_open = std::make_shared<NiceMock<OpenProjectScenarioMock> >();
        m_close = std::make_shared<NiceMock<CloseProjectScenarioMock> >();

        ON_CALL(*m_open, openProject(An<const ProjectFile&>())).WillByDefault([this](const ProjectFile& file) {
            return start("open:" + file.path().toStdString());
        });
        ON_CALL(*m_close, closeOpenedProject(_)).WillByDefault([this](bool) {
            return start("close");
        });

        m_helper = std::make_unique<EngravingPluginAPIHelper>(modularity::globalCtx());
        m_helper->openProjectScenario.set(m_open);
        m_helper->closeProjectController.set(m_close);
    }

    void TearDown() override
    {
        drainDeferredCalls();

        //! NOTE A flow may hold on to a mock past the test, so let it leak
        release(m_open);
        release(m_close);
    }

    //! Records that the scenario was asked, and leaves the answer to the test
    async::Promise<Ret> start(const std::string& event)
    {
        m_events.push_back(event);
        auto pending = std::make_shared<Pending>();
        m_pending.push_back(pending);

        return async::make_promise<Ret>([pending](auto resolve) {
            pending->settle = [resolve](const Ret& ret) {
                (void)resolve(ret);
            };
            return async::Promise<Ret>::Result::unchecked();
        });
    }

    //! Settles the oldest operation that is not settled yet
    void settleNext(const Ret& ret = make_ok())
    {
        ASSERT_FALSE(m_pending.empty());
        drainDeferredCalls(); // the body of a promise runs deferred
        auto pending = m_pending.front();
        m_pending.erase(m_pending.begin());
        ASSERT_TRUE(pending->settle);
        pending->settle(ret);
        drainDeferredCalls();
    }

    std::shared_ptr<NiceMock<OpenProjectScenarioMock> > m_open;
    std::shared_ptr<NiceMock<CloseProjectScenarioMock> > m_close;
    std::unique_ptr<EngravingPluginAPIHelper> m_helper;

    std::vector<std::string> m_events;
    std::vector<std::shared_ptr<Pending> > m_pending;
};

using Events = std::vector<std::string>;

TEST_F(EngravingPluginAPIHelperTests, ReadCloseRead_RunInOrder)
{
    m_helper->readScore("A.mscz");
    m_helper->closeScore(nullptr);
    m_helper->readScore("B.mscz");
    drainDeferredCalls();

    // only A is started, the close has to wait for it to load
    EXPECT_EQ(m_events, Events({ "open:A.mscz" }));

    settleNext();
    EXPECT_EQ(m_events, Events({ "open:A.mscz", "close" }));

    // B is opened after the close has finished, so that it takes the window over
    settleNext();
    EXPECT_EQ(m_events, Events({ "open:A.mscz", "close", "open:B.mscz" }));
}

//! Busy (UI is opening something), Cancel (the user kept the score) and errors must not stall the rest
TEST_F(EngravingPluginAPIHelperTests, RejectedOpDoesNotStall)
{
    const std::vector<Ret> failures = {
        make_ret(Ret::Code::Busy),
        make_ret(Ret::Code::Cancel),
        make_ret(Ret::Code::UnknownError),
    };

    for (const Ret& failure : failures) {
        m_events.clear();
        m_pending.clear();

        m_helper->readScore("A.mscz");
        m_helper->closeScore(nullptr);
        drainDeferredCalls();
        EXPECT_EQ(m_events, Events({ "open:A.mscz" })) << failure.toString();

        settleNext(failure);
        EXPECT_EQ(m_events, Events({ "open:A.mscz", "close" })) << failure.toString();

        settleNext(failure);
        EXPECT_EQ(m_pending.size(), 0u) << failure.toString();
    }
}

//! The plugin may be destroyed (its window is closed) while the operations are pending
TEST_F(EngravingPluginAPIHelperTests, DestroyedHelper_NoMoreOps)
{
    m_helper->readScore("A.mscz");
    m_helper->closeScore(nullptr);
    drainDeferredCalls();

    auto first = m_pending.front();
    m_helper.reset();

    ASSERT_TRUE(first->settle);
    first->settle(make_ok());
    drainDeferredCalls();

    EXPECT_EQ(m_events, Events({ "open:A.mscz" }));
}

//! The queue must start again for a call that comes after it has run empty
TEST_F(EngravingPluginAPIHelperTests, CallAfterQueueIsEmpty_IsRun)
{
    m_helper->closeScore(nullptr);
    drainDeferredCalls();
    EXPECT_EQ(m_events, Events({ "close" }));

    settleNext();
    EXPECT_EQ(m_pending.size(), 0u);

    m_helper->readScore("A.mscz");
    drainDeferredCalls();
    EXPECT_EQ(m_events, Events({ "close", "open:A.mscz" }));
}

TEST_F(EngravingPluginAPIHelperTests, ExpectedScoreMismatch)
{
    auto session = std::make_shared<NiceMock<ProjectSessionMock> >();
    auto notation = std::make_shared<NiceMock<notation::NotationMock> >();
    auto elements = std::make_shared<NiceMock<notation::NotationElementsMock> >();

    //! Only compared, never dereferenced
    auto* current = reinterpret_cast<mu::engraving::Score*>(0x10);
    auto* other = reinterpret_cast<mu::engraving::Score*>(0x20);

    ON_CALL(*session, currentNotation()).WillByDefault(Return(notation));
    ON_CALL(*notation, elements()).WillByDefault(Return(elements));
    ON_CALL(*elements, msScore()).WillByDefault(Return(current));
    m_helper->projectSession.set(session);

    m_helper->closeScore(other);
    drainDeferredCalls();
    EXPECT_EQ(m_events, Events());

    m_helper->closeScore(current);
    drainDeferredCalls();
    EXPECT_EQ(m_events, Events({ "close" }));

    settleNext();
}
}
