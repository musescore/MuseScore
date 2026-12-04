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
#include <gtest/gtest.h>

#include "notation/view/controls/notationscenecontrolslot.h"

#include "notation/tests/mocks/notationmock.h"

using namespace muse;
using namespace mu::notation;

namespace {
//! NOTE Remembers what the slot passed to it
class FakeControl : public INotationSceneControl
{
public:
    void setNotation(INotationPtr notation) override { this->notation = notation; }

    bool visible() const override { return isVisible; }
    void setVisible(bool visible) override { isVisible = visible; }

    RectF geometry() const override { return rect; }

    void paint(muse::draw::Painter*, const SceneControlContext&) override {}

    async::Notification changed() const override { return changedNotification; }

    INotationPtr notation;
    bool isVisible = false;
    RectF rect;
    async::Notification changedNotification;
};

using Slot = NotationSceneControlSlot<FakeControl>;
}

class Notation_NotationSceneControlSlotTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_slot = std::make_unique<Slot>([this]() {
            ++m_baseCreated;
            return std::make_shared<FakeControl>();
        });
        m_slot->setOnChanged([this]() { ++m_changes; });
    }

    std::unique_ptr<Slot> m_slot;
    int m_baseCreated = 0;
    int m_changes = 0;
};

TEST_F(Notation_NotationSceneControlSlotTests, NothingIsSet_TheBaseControlIsCreatedOnlyWhenItIsNeeded)
{
    //! [GIVEN] The notation and the visibility are set to the empty slot
    m_slot->setNotation(std::make_shared<NotationMock>());
    m_slot->setVisible(true);

    //! [THEN] The base control is not created yet
    EXPECT_EQ(m_baseCreated, 0);
    EXPECT_FALSE(m_slot->hasControl());

    //! [WHEN] The control is needed (twice)
    m_slot->control();
    m_slot->control();

    //! [THEN] The base control is created once
    EXPECT_EQ(m_baseCreated, 1);
    EXPECT_TRUE(m_slot->isBaseControl());
}

TEST_F(Notation_NotationSceneControlSlotTests, SetControl_PassesTheNotationAndTheVisibility)
{
    //! [GIVEN] The slot has the notation and is visible
    const INotationPtr notation = std::make_shared<NotationMock>();
    m_slot->setNotation(notation);
    m_slot->setVisible(true);

    //! [WHEN] The host puts its control into the slot
    auto hostControl = std::make_shared<FakeControl>();
    m_slot->setControl(hostControl);

    //! [THEN] The control gets the state of the slot, the base control is not created
    EXPECT_EQ(hostControl->notation, notation);
    EXPECT_TRUE(hostControl->isVisible);
    EXPECT_EQ(m_slot->control(), hostControl.get());
    EXPECT_FALSE(m_slot->isBaseControl());
    EXPECT_EQ(m_baseCreated, 0);
}

TEST_F(Notation_NotationSceneControlSlotTests, SetControl_CallsOnInstalledWithTheControl)
{
    //! [GIVEN] The scene passes its state when a control is installed
    FakeControl* installed = nullptr;
    m_slot->setOnInstalled([&installed](FakeControl* control) { installed = control; });

    //! [WHEN] The host puts its control into the slot
    auto hostControl = std::make_shared<FakeControl>();
    m_slot->setControl(hostControl);

    //! [THEN] The scene gets the control
    EXPECT_EQ(installed, hostControl.get());
}

TEST_F(Notation_NotationSceneControlSlotTests, SetControl_Nullptr_PutsTheBaseControlBack)
{
    //! [GIVEN] The host control is in the slot
    m_slot->setControl(std::make_shared<FakeControl>());

    //! [WHEN] The host removes it
    m_slot->setControl(nullptr);

    //! [THEN] The base control is in the slot
    EXPECT_TRUE(m_slot->isBaseControl());
    EXPECT_EQ(m_baseCreated, 1);
}

TEST_F(Notation_NotationSceneControlSlotTests, ChangedOfTheControl_IsPassedToTheScene)
{
    //! [GIVEN] The host control is in the slot
    auto hostControl = std::make_shared<FakeControl>();
    m_slot->setControl(hostControl);
    const int changesAfterInstall = m_changes;

    //! [WHEN] The control is changed
    hostControl->changedNotification.notify();

    //! [THEN] The scene knows
    EXPECT_EQ(m_changes, changesAfterInstall + 1);
}

TEST_F(Notation_NotationSceneControlSlotTests, ReplacedControl_IsNotListenedAnymore)
{
    //! [GIVEN] The control was replaced by another one
    auto oldControl = std::make_shared<FakeControl>();
    m_slot->setControl(oldControl);
    m_slot->setControl(std::make_shared<FakeControl>());
    const int changesAfterReplace = m_changes;

    //! [WHEN] The old control is changed
    oldControl->changedNotification.notify();

    //! [THEN] The scene doesn't know about it
    EXPECT_EQ(m_changes, changesAfterReplace);
}

TEST_F(Notation_NotationSceneControlSlotTests, Slot_SharesTheOwnershipOnlyWhileTheControlIsInIt)
{
    //! [GIVEN] The host puts its control into the slot and doesn't keep it
    auto hostControl = std::make_shared<FakeControl>();
    std::weak_ptr<FakeControl> weakControl = hostControl;
    m_slot->setControl(hostControl);
    hostControl.reset();

    //! [THEN] The slot keeps it alive
    EXPECT_FALSE(weakControl.expired());

    //! [WHEN] The control is replaced
    m_slot->setControl(nullptr);

    //! [THEN] Nobody keeps it, there are no cycles of the ownership
    EXPECT_TRUE(weakControl.expired());
}

TEST_F(Notation_NotationSceneControlSlotTests, DestroyedSlot_DoesNotListenToTheControlOfTheHost)
{
    //! [GIVEN] The host keeps its control, which was in the destroyed slot
    auto hostControl = std::make_shared<FakeControl>();
    m_slot->setControl(hostControl);
    m_slot.reset();

    //! [WHEN] The control is changed
    //! [THEN] Nothing is called (it would crash on the destroyed slot)
    hostControl->changedNotification.notify();
    EXPECT_FALSE(hostControl->changedNotification.isConnected());
}

TEST_F(Notation_NotationSceneControlSlotTests, Contains_InvisibleControl_ContainsNothing)
{
    //! [GIVEN] The control with the geometry
    auto hostControl = std::make_shared<FakeControl>();
    hostControl->rect = RectF(0, 0, 10, 10);
    m_slot->setControl(hostControl);

    //! [THEN] It contains the point only when it is visible
    m_slot->setVisible(false);
    EXPECT_FALSE(m_slot->control()->contains(PointF(5, 5)));

    m_slot->setVisible(true);
    EXPECT_TRUE(m_slot->control()->contains(PointF(5, 5)));
    EXPECT_FALSE(m_slot->control()->contains(PointF(15, 5)));
}
