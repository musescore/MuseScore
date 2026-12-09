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

#include "async/notifylist.h"
#include "async/processevents.h"
#include "containers.h"

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/part.h"
#include "engraving/dom/sharedpart.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/text.h"

#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/parttreeitem.h"
#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/roottreeitem.h"
#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/sharedparttreeitem.h"
#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/staffcontroltreeitem.h"
#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/stafftreeitem.h"

#include "interactive/tests/mocks/interactivemock.h"
#include "notation/tests/mocks/excerptnotationmock.h"
#include "notation/tests/mocks/masternotationmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationpartsmock.h"
#include "notation/tests/mocks/selectinstrumentsscenariomock.h"

#include "layoutpaneltestutils.h"

using namespace ::testing;
using namespace mu::instrumentsscene;
using namespace mu::notation;
using namespace mu::engraving;
using namespace muse;

namespace mu::instrumentsscene {
class InstrumentsScene_PartTreeItemTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_score = compat::ScoreAccess::createMasterScore(nullptr);

        m_parts = std::make_shared<NiceMock<NotationPartsMock> >();
        m_masterParts = std::make_shared<NiceMock<NotationPartsMock> >();
        m_notation = std::make_shared<NiceMock<NotationMock> >();
        m_masterNotation = std::make_shared<NiceMock<MasterNotationMock> >();

        ON_CALL(*m_notation, parts()).WillByDefault(Return(m_parts));
        ON_CALL(*m_masterNotation, notation()).WillByDefault(Return(m_notation));
        ON_CALL(*m_masterNotation, parts()).WillByDefault(Return(m_masterParts));
        ON_CALL(*m_masterNotation, excerpts()).WillByDefault(ReturnRef(m_excerpts));

        ON_CALL(*m_parts, part(_)).WillByDefault(Invoke([this](const ID& partId) -> const Part* {
            return isInPartScore(partId) ? m_score->partById(partId) : nullptr;
        }));

        ON_CALL(*m_parts, partExists(_)).WillByDefault(Invoke([this](const ID& partId) {
            return isInPartScore(partId);
        }));

        ON_CALL(*m_parts, partList()).WillByDefault(Invoke([this]() {
            std::vector<const Part*> parts;
            for (const Part* part : m_score->parts()) {
                if (isInPartScore(part->id())) {
                    parts.push_back(part);
                }
            }

            return async::NotifyList<const Part*>(parts, nullptr);
        }));

        ON_CALL(*m_parts, staff(_)).WillByDefault(Invoke([this](const ID& staffId) {
            return m_score->staffById(staffId);
        }));

        ON_CALL(*m_masterParts, part(_)).WillByDefault(Invoke([this](const ID& partId) {
            return m_score->partById(partId);
        }));

        m_interactive = std::make_shared<NiceMock<InteractiveMock> >();
        m_selectInstrumentsScenario = std::make_shared<NiceMock<SelectInstrumentsScenarioMock> >();

        m_root = new RootTreeItem(m_masterNotation, m_notation);
    }

    void TearDown() override
    {
        for (EngravingItem* element : m_elements) {
            delete element;
        }

        delete m_root;
        delete m_score;
    }

    //! A score element on the staff; without a staff, it has no instrument
    EngravingItem* addElement(const Staff* staff)
    {
        Text* text = Factory::createText(m_score->dummy(), TextStyleType::DEFAULT, false);
        text->setTrack(staff ? staff->idx() * VOICES : muse::nidx);
        m_elements.push_back(text);

        return text;
    }

    Part* addPart(size_t staffCount = 1, const String& name = u"")
    {
        Part* part = new Part(m_score);
        part->setLongNameAll(name);
        m_score->appendPart(part);

        for (size_t i = 0; i < staffCount; ++i) {
            m_score->appendStaff(Factory::createStaff(part));
        }

        return part;
    }

    //! Not in the part score the panel shows
    void removeFromPartScore(const Part* part)
    {
        m_partsMissingFromPartScore.push_back(part->id());
    }

    PartTreeItem* appendPartItem(const Part* part, AbstractLayoutPanelTreeItem* parent = nullptr)
    {
        PartTreeItem* item = new PartTreeItem(m_masterNotation, m_notation, m_root);
        item->interactive.set(m_interactive);
        item->selectInstrumentsScenario.set(m_selectInstrumentsScenario);
        item->init(part);
        (parent ? parent : m_root)->appendChild(item);

        return item;
    }

    void appendStaffItem(const Staff* staff)
    {
        StaffTreeItem* item = new StaffTreeItem(m_masterNotation, m_notation, m_partItem);
        item->init(staff);
        m_partItem->appendChild(item);
    }

    void appendAddStaffItem()
    {
        StaffControlTreeItem* item = new StaffControlTreeItem(m_masterNotation, m_notation, m_partItem);
        item->init(m_partItem->id());
        m_partItem->appendChild(item);
    }

    SharedPart* addSharedPart(const std::vector<Part*>& members)
    {
        SharedPart* sharedPart = new SharedPart(m_score);
        m_score->appendPart(sharedPart);
        m_score->appendStaff(Factory::createStaff(sharedPart));

        for (Part* member : members) {
            sharedPart->addOriginPart(member);
        }

        return sharedPart;
    }

    SharedPartTreeItem* appendGroupItem(const SharedPart* sharedPart)
    {
        SharedPartTreeItem* item = new SharedPartTreeItem(m_masterNotation, m_notation, m_root);
        item->init(sharedPart);
        m_root->appendChild(item);

        return item;
    }

    //! The rows go before destinationRow, counted before the move
    void moveRow(int row, int destinationRow)
    {
        m_partItem->moveChildren(row, 1, destinationRow);
        m_partItem->applyChildrenOrderToScore();
    }

    StaffTreeItem* staffItem(int row) const
    {
        return static_cast<StaffTreeItem*>(m_partItem->childAtRow(row));
    }

    IDList childIds() const
    {
        IDList ids;
        ids.reserve(m_partItem->childCount());
        for (const AbstractLayoutPanelTreeItem* item : m_partItem->childItems()) {
            ids.push_back(item->id());
        }

        return ids;
    }

    MasterScore* m_score = nullptr;
    RootTreeItem* m_root = nullptr;
    PartTreeItem* m_partItem = nullptr;

    //! The parts of the score the panel shows, and of the main score
    std::shared_ptr<NotationPartsMock> m_parts;
    std::shared_ptr<NotationPartsMock> m_masterParts;

    std::shared_ptr<InteractiveMock> m_interactive;
    std::shared_ptr<SelectInstrumentsScenarioMock> m_selectInstrumentsScenario;

    std::shared_ptr<NotationMock> m_notation;
    std::shared_ptr<MasterNotationMock> m_masterNotation;
    ExcerptNotationList m_excerpts;

private:
    std::vector<EngravingItem*> m_elements;

    bool isInPartScore(const ID& partId) const
    {
        return !muse::contains(m_partsMissingFromPartScore, partId);
    }

    IDList m_partsMissingFromPartScore;
};
}

TEST_F(InstrumentsScene_PartTreeItemTests, Init_PartInScore)
{
    // [GIVEN] An instrument whose name has extra whitespace
    const Part* part = addPart(1, u"  Flute   1 ");

    // [WHEN] Its row is built
    m_partItem = appendPartItem(part);

    // [THEN] The row shows the instrument, with the whitespace collapsed
    EXPECT_EQ(m_partItem->id(), part->id());
    EXPECT_EQ(m_partItem->part(), part);
    EXPECT_EQ(m_partItem->title(), QString("Flute 1"));

    // [THEN] It's visible and has its settings
    EXPECT_TRUE(m_partItem->existsInScore());
    EXPECT_TRUE(m_partItem->isVisible());
    EXPECT_TRUE(m_partItem->settingsAvailable());
    EXPECT_TRUE(m_partItem->settingsEnabled());
    EXPECT_FALSE(m_partItem->isAlwaysExpanded());
    EXPECT_TRUE(m_partItem->isRemovable());
}

TEST_F(InstrumentsScene_PartTreeItemTests, Init_HiddenPart)
{
    // [GIVEN] A hidden instrument
    Part* part = addPart();
    part->setShow(false);

    // [THEN] Building the row doesn't change the score
    EXPECT_CALL(*m_parts, setPartVisible(_, _)).Times(0);

    // [WHEN] Its row is built
    m_partItem = appendPartItem(part);

    // [THEN] The row is hidden, but still has its settings
    EXPECT_FALSE(m_partItem->isVisible());
    EXPECT_TRUE(m_partItem->settingsAvailable());
}

TEST_F(InstrumentsScene_PartTreeItemTests, Init_PartMissingFromPartScore)
{
    // [GIVEN] An instrument of the main score that isn't in the part score
    const Part* part = addPart(1, u"Flute");
    removeFromPartScore(part);

    // [WHEN] Its row is built
    m_partItem = appendPartItem(part);

    // [THEN] The row shows the main score's instrument
    EXPECT_EQ(m_partItem->id(), part->id());
    EXPECT_EQ(m_partItem->part(), part);
    EXPECT_EQ(m_partItem->title(), QString("Flute"));

    // [THEN] It's hidden and can't be removed, but can be expanded; its settings show but are disabled
    EXPECT_FALSE(m_partItem->existsInScore());
    EXPECT_FALSE(m_partItem->isVisible());
    EXPECT_FALSE(m_partItem->isRemovable());
    EXPECT_TRUE(m_partItem->settingsAvailable());
    EXPECT_FALSE(m_partItem->settingsEnabled());
    EXPECT_FALSE(m_partItem->isAlwaysExpanded());
}

TEST_F(InstrumentsScene_PartTreeItemTests, MoveChildren_StaffUpAndDown)
{
    // [GIVEN] An instrument with three staves
    const Part* part = addPart(3);
    const ID s0 = part->staff(0)->id();
    const ID s1 = part->staff(1)->id();
    const ID s2 = part->staff(2)->id();

    m_partItem = appendPartItem(part);
    appendStaffItem(part->staff(0));
    appendStaffItem(part->staff(1));
    appendStaffItem(part->staff(2));
    appendAddStaffItem();

    // [THEN] Each move is sent to the score
    EXPECT_CALL(*m_parts, reorderStaves(IDList { s1, s0, s2 }));
    EXPECT_CALL(*m_parts, reorderStaves(IDList { s0, s1, s2 }));

    // [WHEN] The first staff is moved down by one row
    moveRow(0, 2);

    // [THEN] It's between the other two, and the "add staff" row stays last
    EXPECT_EQ(childIds(), (IDList { s1, s0, s2, ID() }));

    // [WHEN] It's moved back up
    moveRow(1, 0);

    // [THEN] It's first again
    EXPECT_EQ(childIds(), (IDList { s0, s1, s2, ID() }));
}

TEST_F(InstrumentsScene_PartTreeItemTests, MoveChildren_StaffToEnd)
{
    // [GIVEN] An instrument with three staves
    const Part* part = addPart(3);
    const ID s0 = part->staff(0)->id();
    const ID s1 = part->staff(1)->id();
    const ID s2 = part->staff(2)->id();

    m_partItem = appendPartItem(part);
    appendStaffItem(part->staff(0));
    appendStaffItem(part->staff(1));
    appendStaffItem(part->staff(2));
    appendAddStaffItem();

    // [THEN] The first staff goes last
    EXPECT_CALL(*m_parts, reorderStaves(IDList { s1, s2, s0 }));

    // [WHEN] The first staff is dragged below the last one
    moveRow(0, 3);

    // [THEN] The "add staff" row stays last
    EXPECT_EQ(childIds(), (IDList { s1, s2, s0, ID() }));
}

TEST_F(InstrumentsScene_PartTreeItemTests, CollectRemoval_Instrument)
{
    // [GIVEN] An instrument with two staves
    const Part* part = addPart(2);
    m_partItem = appendPartItem(part);

    // [WHEN] Its removal is collected
    INotationParts::ItemsRemoval removal;
    m_partItem->collectRemoval(removal);

    // [THEN] Only the instrument is in it, its staves go with it
    EXPECT_EQ(removal, (INotationParts::ItemsRemoval { IDList { part->id() }, {}, {} }));
}

TEST_F(InstrumentsScene_PartTreeItemTests, RemoveChildren_ScoreKeepsStaves)
{
    // [GIVEN] An instrument with two staves
    const Part* part = addPart(2);
    const ID s1 = part->staff(1)->id();
    m_partItem = appendPartItem(part);
    appendStaffItem(part->staff(0));
    appendStaffItem(part->staff(1));
    appendAddStaffItem();

    // [THEN] The score keeps the staff
    EXPECT_CALL(*m_masterParts, removeItems(_)).Times(0);

    // [WHEN] The first staff's row is removed
    m_partItem->removeChildren(0, 1);

    // [THEN] Its row is gone
    EXPECT_EQ(childIds(), (IDList { s1, ID() }));
}

TEST_F(InstrumentsScene_PartTreeItemTests, DropTarget_NoGroup_Null)
{
    // [GIVEN] Two instruments, not in a shared-staves group
    PartTreeItem* aItem = appendPartItem(addPart());
    PartTreeItem* bItem = appendPartItem(addPart());

    // [THEN] An instrument dropped on another just moves there
    EXPECT_TRUE(aItem->canAcceptDrop(bItem, LayoutPanelItemType::ON_ITEM_TOP_HALF));
    EXPECT_EQ(aItem->dropTarget(bItem, LayoutPanelItemType::ON_ITEM_TOP_HALF), nullptr);
    EXPECT_EQ(aItem->dropTarget(bItem, LayoutPanelItemType::BELOW_ITEM), nullptr);
}

TEST_F(InstrumentsScene_PartTreeItemTests, DropTarget_OnOtherGroup)
{
    // [GIVEN] A, then B in a shared-staves group; A can share staves
    Part* a = addPart();
    Part* b = addPart();

    const SharedPart* s = addSharedPart({ b });

    PartTreeItem* aItem = appendPartItem(a);

    PartTreeItem* header = appendGroupItem(s);
    appendPartItem(b, header);

    ON_CALL(*m_parts, canShareStaves(a)).WillByDefault(Return(true));

    // [THEN] A dragged onto either half of the group joins it on release
    EXPECT_EQ(header->dropTarget(aItem, LayoutPanelItemType::ON_ITEM_TOP_HALF), header);
    EXPECT_EQ(header->dropTarget(aItem, LayoutPanelItemType::ON_ITEM_BOTTOM_HALF), header);

    // [THEN] A dragged into the gap below the group moves past the group, without a drop target
    EXPECT_EQ(header->dropTarget(aItem, LayoutPanelItemType::BELOW_ITEM), nullptr);
    EXPECT_TRUE(header->canAcceptDrop(aItem, LayoutPanelItemType::BELOW_ITEM));
}

TEST_F(InstrumentsScene_PartTreeItemTests, DropTarget_OnOtherGroupCantShare_Null)
{
    // [GIVEN] A, then B in a shared-staves group; A can't share staves
    Part* a = addPart(2);
    Part* b = addPart();

    const SharedPart* s = addSharedPart({ b });

    PartTreeItem* aItem = appendPartItem(a);

    PartTreeItem* header = appendGroupItem(s);
    appendPartItem(b, header);

    ON_CALL(*m_parts, canShareStaves(a)).WillByDefault(Return(false));

    // [THEN] A dragged onto the group doesn't join it
    EXPECT_EQ(header->dropTarget(aItem, LayoutPanelItemType::ON_ITEM_TOP_HALF), nullptr);

    // [THEN] It moves onto the group's row instead
    EXPECT_TRUE(header->canAcceptDrop(aItem, LayoutPanelItemType::ON_ITEM_TOP_HALF));
}

TEST_F(InstrumentsScene_PartTreeItemTests, CanAcceptDrop_BelowOtherGroupFromBelow_False)
{
    // [GIVEN] B in a shared-staves group, then C; C can share staves
    Part* b = addPart();
    Part* c = addPart();

    const SharedPart* s = addSharedPart({ b });

    PartTreeItem* header = appendGroupItem(s);
    appendPartItem(b, header);

    PartTreeItem* cItem = appendPartItem(c);

    ON_CALL(*m_parts, canShareStaves(c)).WillByDefault(Return(true));

    // [THEN] C dragged into the gap below the group is already after it: nothing moves, and there is no drop target
    EXPECT_EQ(header->dropTarget(cItem, LayoutPanelItemType::BELOW_ITEM), nullptr);
    EXPECT_FALSE(header->canAcceptDrop(cItem, LayoutPanelItemType::BELOW_ITEM));
}

TEST_F(InstrumentsScene_PartTreeItemTests, CanAcceptDrop_FromOtherGroup_OnlyFromAbove)
{
    // [GIVEN] X, then A, B, C in a shared-staves group, then D in another one; C and D can share staves
    Part* x = addPart();
    Part* a = addPart();
    Part* b = addPart();
    Part* c = addPart();
    Part* d = addPart();

    const SharedPart* first = addSharedPart({ a, b, c });
    const SharedPart* second = addSharedPart({ d });

    appendPartItem(x);

    PartTreeItem* firstHeader = appendGroupItem(first);
    appendPartItem(a, firstHeader);
    appendPartItem(b, firstHeader);
    PartTreeItem* cItem = appendPartItem(c, firstHeader);

    PartTreeItem* secondHeader = appendGroupItem(second);
    PartTreeItem* dItem = appendPartItem(d, secondHeader);

    ON_CALL(*m_parts, canShareStaves(c)).WillByDefault(Return(true));
    ON_CALL(*m_parts, canShareStaves(d)).WillByDefault(Return(true));

    // [THEN] C dragged into the gap below the second group moves past it: its group is above
    EXPECT_TRUE(secondHeader->canAcceptDrop(cItem, LayoutPanelItemType::BELOW_ITEM));

    // [THEN] D dragged into the gap below the first group is already after it: its group is below
    EXPECT_FALSE(firstHeader->canAcceptDrop(dItem, LayoutPanelItemType::BELOW_ITEM));
}

TEST_F(InstrumentsScene_PartTreeItemTests, CanAcceptDrop_OwnGroup_True)
{
    // [GIVEN] B and C in the same shared-staves group
    Part* b = addPart();
    Part* c = addPart();
    const SharedPart* s = addSharedPart({ b, c });
    PartTreeItem* header = appendGroupItem(s);
    PartTreeItem* bItem = appendPartItem(b, header);
    PartTreeItem* cItem = appendPartItem(c, header);

    // [THEN] B dragged onto C moves onto C's row, without a drop target
    EXPECT_EQ(cItem->dropTarget(bItem, LayoutPanelItemType::ON_ITEM_TOP_HALF), nullptr);
    EXPECT_TRUE(cItem->canAcceptDrop(bItem, LayoutPanelItemType::ON_ITEM_TOP_HALF));
}

TEST_F(InstrumentsScene_PartTreeItemTests, CanAcceptDrop_GroupHeaderOnOtherGroup_True)
{
    // [GIVEN] Two shared-staves groups, B in the second
    Part* b = addPart();
    const SharedPart* first = addSharedPart({});
    const SharedPart* second = addSharedPart({ b });
    PartTreeItem* firstHeader = appendGroupItem(first);
    PartTreeItem* secondHeader = appendGroupItem(second);
    appendPartItem(b, secondHeader);

    // [THEN] Only instruments join groups: the first group moves onto the second one's row, without a drop target
    EXPECT_EQ(secondHeader->dropTarget(firstHeader, LayoutPanelItemType::ON_ITEM_TOP_HALF), nullptr);
    EXPECT_TRUE(secondHeader->canAcceptDrop(firstHeader, LayoutPanelItemType::ON_ITEM_TOP_HALF));
}

TEST_F(InstrumentsScene_PartTreeItemTests, SharedGroupHeader)
{
    // [GIVEN] A, then B in a shared-staves group
    Part* a = addPart();
    Part* b = addPart();
    const SharedPart* s = addSharedPart({ b });
    PartTreeItem* aItem = appendPartItem(a);
    PartTreeItem* header = appendGroupItem(s);
    PartTreeItem* bItem = appendPartItem(b, header);

    // [THEN] B and the group's own row belong to the group, A to none
    EXPECT_EQ(bItem->sharedGroupHeader(), header);
    EXPECT_EQ(header->sharedGroupHeader(), header);
    EXPECT_EQ(aItem->sharedGroupHeader(), nullptr);
}

TEST_F(InstrumentsScene_PartTreeItemTests, CanRemoveChildren_NotAllStaves)
{
    // [GIVEN] An instrument with two staves, then the "add staff" row
    Part* part = addPart(2);
    m_partItem = appendPartItem(part);
    appendStaffItem(part->staff(0));
    appendStaffItem(part->staff(1));
    appendAddStaffItem();

    // [THEN] One staff can be removed, not both
    EXPECT_TRUE(m_partItem->canRemoveChildren({ staffItem(0) }));
    EXPECT_FALSE(m_partItem->canRemoveChildren({ staffItem(0), staffItem(1) }));
}

TEST_F(InstrumentsScene_PartTreeItemTests, ResolveMove_StavesAboveAddStaffRow)
{
    // [GIVEN] An instrument with two staves, then the "add staff" row
    Part* part = addPart(2);
    m_partItem = appendPartItem(part);
    appendStaffItem(part->staff(0));
    appendStaffItem(part->staff(1));
    appendAddStaffItem();

    // [THEN] The staves swap places
    EXPECT_EQ(m_partItem->resolveMove(0, 0, 1), (RowMove { 0, 1, 2 }));

    // [THEN] Nothing moves onto the "add staff" row, above the first staff, or onto itself
    EXPECT_FALSE(m_partItem->resolveMove(1, 1, 2));
    EXPECT_FALSE(m_partItem->resolveMove(0, 0, -1));
    EXPECT_FALSE(m_partItem->resolveMove(0, 0, 0));
}

TEST_F(InstrumentsScene_PartTreeItemTests, NeedsRemovalConfirmation_OnlyWithPartScores)
{
    // [GIVEN] An instrument, and no part scores
    Part* part = addPart();
    m_partItem = appendPartItem(part);

    // [THEN] It's removed without asking
    EXPECT_FALSE(m_partItem->needsRemovalConfirmation());

    // [WHEN] There is a part score
    m_excerpts.push_back(std::make_shared<NiceMock<ExcerptNotationMock> >());

    // [THEN] Removing it asks first, as it's also removed from the part score
    EXPECT_TRUE(m_partItem->needsRemovalConfirmation());
}

TEST_F(InstrumentsScene_PartTreeItemTests, IsSelectedInScore)
{
    // [GIVEN] Two instruments
    const Part* a = addPart();
    const Part* b = addPart();
    PartTreeItem* aItem = appendPartItem(a);

    // [THEN] A's row follows a selection with an element of A
    EXPECT_TRUE(aItem->isSelectedInScore({ addElement(b->staff(0)), addElement(a->staff(0)) }));

    // [THEN] But not one with only other elements, or an empty one
    EXPECT_FALSE(aItem->isSelectedInScore({ addElement(b->staff(0)), addElement(nullptr) }));
    EXPECT_FALSE(aItem->isSelectedInScore({}));
}

TEST_F(InstrumentsScene_PartTreeItemTests, UpdateStaffLinks_NumbersSameNames)
{
    // [GIVEN] An instrument with two standard staves around a tablature staff
    const Part* part = addPart(3);
    part->staff(1)->setStaffType(Fraction(0, 1), *StaffType::getDefaultPreset(StaffGroup::TAB));

    // [WHEN] Its rows are built
    m_partItem = appendPartItem(part);
    appendStaffItem(part->staff(0));
    appendStaffItem(part->staff(1));
    appendStaffItem(part->staff(2));

    // [THEN] The standard staves are numbered, the tablature staff isn't
    const StaffTreeItem* first = staffItem(0);
    const StaffTreeItem* second = staffItem(1);
    const StaffTreeItem* third = staffItem(2);

    const QString standard = first->staffName();
    const QString tablature = second->staffName();
    EXPECT_NE(standard, tablature);
    EXPECT_EQ(first->title(), standard + " (1)");
    EXPECT_EQ(second->title(), tablature);
    EXPECT_EQ(third->title(), standard + " (2)");
}

TEST_F(InstrumentsScene_PartTreeItemTests, UpdateStaffLinks_NumbersFollowMoves)
{
    // [GIVEN] An instrument with two staves of the same name
    const Part* part = addPart(2);
    const ID s1 = part->staff(1)->id();
    m_partItem = appendPartItem(part);
    appendStaffItem(part->staff(0));
    appendStaffItem(part->staff(1));
    const QString name = staffItem(0)->staffName();

    // [WHEN] The second staff is moved up
    moveRow(1, 0);

    // [THEN] It's numbered first
    const StaffTreeItem* first = staffItem(0);
    const StaffTreeItem* second = staffItem(1);

    EXPECT_EQ(first->id(), s1);
    EXPECT_EQ(first->title(), name + " (1)");
    EXPECT_EQ(second->title(), name + " (2)");
}

TEST_F(InstrumentsScene_PartTreeItemTests, UpdateStaffLinks_LinkedStaves)
{
    // [GIVEN] An instrument with three staves, the first and last linked
    const Part* part = addPart(3);
    part->staff(2)->linkTo(part->staff(0));

    // [WHEN] Its rows are built
    m_partItem = appendPartItem(part);
    appendStaffItem(part->staff(0));
    appendStaffItem(part->staff(1));
    appendStaffItem(part->staff(2));

    const StaffTreeItem* first = staffItem(0);
    const StaffTreeItem* second = staffItem(1);
    const StaffTreeItem* third = staffItem(2);

    // [THEN] The linked staves name each other in the tooltip and for screen readers
    const QString name = first->staffName();

    EXPECT_TRUE(first->isLinked());
    EXPECT_EQ(first->linkDescription(), QString("Linked to %1 (3)").arg(name));
    EXPECT_EQ(first->accessibleTitle(), QString("%1 (1). Linked to %1 (3)").arg(name));

    EXPECT_TRUE(third->isLinked());
    EXPECT_EQ(third->linkDescription(), QString("Linked to %1 (1)").arg(name));
    EXPECT_EQ(third->accessibleTitle(), QString("%1 (3). Linked to %1 (1)").arg(name));

    // [THEN] The staff between them isn't linked, and is read out by its title
    EXPECT_FALSE(second->isLinked());
    EXPECT_TRUE(second->linkDescription().isEmpty());
    EXPECT_EQ(second->accessibleTitle(), second->title());
}

TEST_F(InstrumentsScene_PartTreeItemTests, LinkLines_Selection)
{
    // [GIVEN] An instrument with three staves, the first and last linked
    const Part* part = addPart(3);
    part->staff(2)->linkTo(part->staff(0));

    m_partItem = appendPartItem(part);
    appendStaffItem(part->staff(0));
    appendStaffItem(part->staff(1));
    appendStaffItem(part->staff(2));

    StaffTreeItem* first = staffItem(0);
    StaffTreeItem* second = staffItem(1);
    StaffTreeItem* third = staffItem(2);

    // [THEN] The linked staves show their icons, without lines
    EXPECT_TRUE(first->linkLines().showsIcon);
    EXPECT_FALSE(second->linkLines().showsIcon);
    EXPECT_TRUE(third->linkLines().showsIcon);

    for (const StaffTreeItem* item : { first, second, third }) {
        EXPECT_FALSE(item->linkLines().up);
        EXPECT_FALSE(item->linkLines().down);
        EXPECT_FALSE(item->linkLines().dimmed);
    }

    // [WHEN] The staff between them is hovered
    m_partItem->setHoveredStaffId(second->id().toQString());

    // [THEN] Nothing changes: it isn't linked
    EXPECT_FALSE(first->linkLines().down);

    // [WHEN] The first staff is selected
    first->setIsSelected(true);

    // [THEN] A line joins the linked staves, through the staff between them
    EXPECT_FALSE(first->linkLines().up);
    EXPECT_TRUE(first->linkLines().down);
    EXPECT_TRUE(second->linkLines().up);
    EXPECT_TRUE(second->linkLines().down);
    EXPECT_TRUE(third->linkLines().up);
    EXPECT_FALSE(third->linkLines().down);

    EXPECT_TRUE(first->linkLines().showsIcon);
    EXPECT_TRUE(third->linkLines().showsIcon);

    // [WHEN] It's deselected
    first->setIsSelected(false);

    // [THEN] The line is gone
    EXPECT_FALSE(first->linkLines().down);
    EXPECT_FALSE(second->linkLines().up);
}

TEST_F(InstrumentsScene_PartTreeItemTests, LinkLines_HoverOverSelection)
{
    // [GIVEN] Four staves: the 1st linked with the 3rd, the 2nd with the 4th
    const Part* part = addPart(4);
    part->staff(2)->linkTo(part->staff(0));
    part->staff(3)->linkTo(part->staff(1));

    m_partItem = appendPartItem(part);
    appendStaffItem(part->staff(0));
    appendStaffItem(part->staff(1));
    appendStaffItem(part->staff(2));
    appendStaffItem(part->staff(3));

    StaffTreeItem* first = staffItem(0);
    StaffTreeItem* second = staffItem(1);
    const StaffTreeItem* third = staffItem(2);
    const StaffTreeItem* fourth = staffItem(3);

    // [GIVEN] The 2nd staff is selected
    second->setIsSelected(true);

    // [WHEN] The 1st staff is hovered
    m_partItem->setHoveredStaffId(first->id().toQString());

    // [THEN] The hovered staff's group is shown: its line passes through the 2nd staff, hiding its icon
    EXPECT_TRUE(first->linkLines().down);
    EXPECT_FALSE(second->linkLines().showsIcon);

    // [THEN] The other group's icons are dimmed
    EXPECT_TRUE(fourth->linkLines().showsIcon);
    EXPECT_TRUE(fourth->linkLines().dimmed);
    EXPECT_FALSE(first->linkLines().dimmed);
    EXPECT_FALSE(third->linkLines().dimmed);

    // [WHEN] The hover ends
    m_partItem->setHoveredStaffId(QString());

    // [THEN] The selected staff's group is shown instead
    EXPECT_FALSE(first->linkLines().down);
    EXPECT_TRUE(first->linkLines().dimmed);
    EXPECT_TRUE(fourth->linkLines().up);
    EXPECT_FALSE(fourth->linkLines().dimmed);
    EXPECT_FALSE(third->linkLines().showsIcon);
}

TEST_F(InstrumentsScene_PartTreeItemTests, ReplaceInstrument)
{
    // [GIVEN] A flute
    Part* part = addPart();
    part->instrument()->setId(u"flute");
    m_partItem = appendPartItem(part);

    auto isFluteKey = [part](const InstrumentKey& key) {
        return key.partId == part->id() && key.instrumentId == u"flute" && key.tick == Part::MAIN_INSTRUMENT_TICK;
    };

    // [THEN] The instrument dialog opens on the flute, and an oboe is picked
    EXPECT_CALL(*m_selectInstrumentsScenario, selectInstrument(Truly(isFluteKey))).WillOnce(Invoke([](const InstrumentKey&) {
        InstrumentTemplate oboe;
        oboe.id = u"oboe";

        return async::make_promise<InstrumentTemplate>([oboe](auto resolve, auto) {
            return resolve(oboe);
        });
    }));

    // [THEN] The flute is replaced by an oboe with the default staff type, on the main score
    EXPECT_CALL(*m_masterParts, replaceInstrument(Truly(isFluteKey), Property(&Instrument::id, String(u"oboe")),
                                                  StaffType::getDefaultPreset(StaffGroup::STANDARD)));

    // [WHEN] The instrument is replaced
    m_partItem->replaceInstrument();
    async::processMessages();
}

TEST_F(InstrumentsScene_PartTreeItemTests, ReplaceInstrument_Cancelled)
{
    // [GIVEN] An instrument
    const Part* part = addPart();
    m_partItem = appendPartItem(part);

    // [THEN] Nothing is replaced when the dialog is closed
    EXPECT_CALL(*m_selectInstrumentsScenario, selectInstrument(_)).WillOnce(Invoke([](const InstrumentKey&) {
        return async::make_promise<InstrumentTemplate>([](auto, auto reject) {
            return reject(static_cast<int>(Ret::Code::Cancel), "cancel");
        });
    }));
    EXPECT_CALL(*m_masterParts, replaceInstrument(_, _, _)).Times(0);

    // [WHEN] The instrument dialog is closed
    m_partItem->replaceInstrument();
    async::processMessages();
}

TEST_F(InstrumentsScene_PartTreeItemTests, ResetAllFormatting)
{
    // [GIVEN] An instrument
    const Part* part = addPart();
    m_partItem = appendPartItem(part);

    ON_CALL(*m_interactive, buttonData(_)).WillByDefault([](IInteractive::Button button) {
        return IInteractive::ButtonData(button, "");
    });

    // [THEN] The user is asked, and says yes
    EXPECT_CALL(*m_interactive, question(_, _, _, _, _, _)).WillOnce(Invoke([](auto&&...) {
        return async::make_promise<IInteractive::Result>([](auto resolve, auto) {
            return resolve(IInteractive::Result(static_cast<int>(IInteractive::Button::Yes)));
        });
    }));

    // [THEN] The part score's instrument is replaced by a copy of the main score's, without its shared part
    EXPECT_CALL(*m_parts, replacePart(part->id(), NotNull())).WillOnce(Invoke([part](const ID&, Part* newPart) {
        EXPECT_NE(newPart, part);
        EXPECT_EQ(newPart->sharedPart(), nullptr);
        delete newPart;
    }));

    // [WHEN] All formatting is reset
    m_partItem->resetAllFormatting();
    async::processMessages();
}

TEST_F(InstrumentsScene_PartTreeItemTests, ResetAllFormatting_Declined)
{
    // [GIVEN] An instrument
    const Part* part = addPart();
    m_partItem = appendPartItem(part);

    ON_CALL(*m_interactive, buttonData(_)).WillByDefault([](IInteractive::Button button) {
        return IInteractive::ButtonData(button, "");
    });

    // [THEN] The user is asked, and says no
    EXPECT_CALL(*m_interactive, question(_, _, _, _, _, _)).WillOnce(Invoke([](auto&&...) {
        return async::make_promise<IInteractive::Result>([](auto resolve, auto) {
            return resolve(IInteractive::Result(static_cast<int>(IInteractive::Button::No)));
        });
    }));

    // [THEN] Nothing is reset
    EXPECT_CALL(*m_parts, replacePart(_, _)).Times(0);

    // [WHEN] All formatting is reset
    m_partItem->resetAllFormatting();
    async::processMessages();
}

TEST_F(InstrumentsScene_PartTreeItemTests, SetVisible_HidesPart)
{
    // [GIVEN] A visible instrument
    const Part* part = addPart();
    m_partItem = appendPartItem(part);

    // [THEN] The instrument is hidden on the score
    EXPECT_CALL(*m_parts, setPartVisible(part->id(), false));
    EXPECT_CALL(*m_parts, insertPart(_, _)).Times(0);

    // [WHEN] Its row is hidden
    m_partItem->setIsVisible(false);
}

TEST_F(InstrumentsScene_PartTreeItemTests, SetVisible_AddsPartMissingFromPartScore)
{
    // [GIVEN] Three instruments, B isn't in the part score
    const Part* a = addPart();
    const Part* b = addPart();
    const Part* c = addPart();
    removeFromPartScore(b);

    appendPartItem(a);
    PartTreeItem* bItem = appendPartItem(b);
    appendPartItem(c);

    // [THEN] A copy of B without the main score's shared part goes before C, the next visible instrument
    EXPECT_CALL(*m_parts, setPartVisible(_, _)).Times(0);
    EXPECT_CALL(*m_parts, insertPart(NotNull(), 1)).WillOnce(Invoke([b](Part* part, size_t) {
        EXPECT_NE(part, b);
        EXPECT_EQ(part->sharedPart(), nullptr);
        delete part;
    }));

    // [WHEN] B's row is shown
    bItem->setIsVisible(true);
}

TEST_F(InstrumentsScene_PartTreeItemTests, SetVisible_AddsPartMissingFromPartScoreAtEnd)
{
    // [GIVEN] Two instruments, B isn't in the part score
    const Part* a = addPart();
    const Part* b = addPart();
    removeFromPartScore(b);

    appendPartItem(a);
    PartTreeItem* bItem = appendPartItem(b);

    // [THEN] A copy of B goes last, since no visible instrument follows it
    EXPECT_CALL(*m_parts, insertPart(NotNull(), 1)).WillOnce(Invoke([](Part* part, size_t) {
        delete part;
    }));

    // [WHEN] B's row is shown
    bItem->setIsVisible(true);
}

TEST_F(InstrumentsScene_PartTreeItemTests, OnScoreChanged_UpdatesTitleAndVisibility)
{
    // [GIVEN] A visible instrument
    Part* part = addPart(1, u"Flute");
    m_partItem = appendPartItem(part);

    // [THEN] Following the score doesn't change it back
    EXPECT_CALL(*m_parts, setPartVisible(_, _)).Times(0);

    // [WHEN] The instrument is renamed and hidden on the score
    part->setLongNameAll(u"Oboe");
    part->setShow(false);
    static_cast<AbstractLayoutPanelTreeItem*>(m_partItem)->onScoreChanged(ScoreChanges());

    // [THEN] The row follows
    EXPECT_EQ(m_partItem->title(), QString("Oboe"));
    EXPECT_FALSE(m_partItem->isVisible());
}
