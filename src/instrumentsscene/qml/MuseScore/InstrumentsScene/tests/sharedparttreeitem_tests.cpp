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

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/part.h"
#include "engraving/dom/sharedpart.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/text.h"

#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/roottreeitem.h"
#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/sharedparttreeitem.h"
#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/systemobjectslayertreeitem.h"

#include "notation/tests/mocks/masternotationmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationpartsmock.h"

using namespace ::testing;
using namespace mu::instrumentsscene;
using namespace mu::notation;
using namespace mu::engraving;
using namespace muse;

namespace mu::instrumentsscene {
class InstrumentsScene_SharedPartTreeItemTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_score = compat::ScoreAccess::createMasterScore(nullptr);

        m_parts = std::make_shared<NiceMock<NotationPartsMock> >();
        m_notation = std::make_shared<NiceMock<NotationMock> >();
        m_masterNotation = std::make_shared<NiceMock<MasterNotationMock> >();

        ON_CALL(*m_notation, parts()).WillByDefault(Return(m_parts));
        ON_CALL(*m_masterNotation, notation()).WillByDefault(Return(m_notation));
        ON_CALL(*m_masterNotation, parts()).WillByDefault(Return(m_parts));

        ON_CALL(*m_parts, part(_)).WillByDefault(Invoke([this](const ID& partId) {
            return m_score->partById(partId);
        }));

        ON_CALL(*m_parts, partExists(_)).WillByDefault(Invoke([this](const ID& partId) {
            return m_score->partById(partId) != nullptr;
        }));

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

    EngravingItem* addElement(const Staff* staff)
    {
        Text* text = Factory::createText(m_score->dummy(), TextStyleType::DEFAULT, false);
        text->setTrack(staff->idx() * VOICES);
        m_elements.push_back(text);

        return text;
    }

    Part* addPart(const String& name)
    {
        Part* part = new Part(m_score);
        part->setLongNameAll(name);
        m_score->appendPart(part);
        m_score->appendStaff(Factory::createStaff(part));

        return part;
    }

    //! A shared-staves group right before its instruments, as EditStaveSharing creates it
    SharedPart* addSharedPart(const std::vector<String>& memberNames, const String& name = u"")
    {
        SharedPart* sharedPart = new SharedPart(m_score);
        sharedPart->setLongNameAll(name);
        m_score->appendPart(sharedPart);
        m_score->appendStaff(Factory::createStaff(sharedPart));

        for (const String& memberName : memberNames) {
            sharedPart->addOriginPart(addPart(memberName));
        }

        return sharedPart;
    }

    void setStaveSharingEnabled(bool enabled)
    {
        m_score->style().set(Sid::enableStaveSharing, enabled);
    }

    SharedPartTreeItem* buildSharedPartTreeItem(const SharedPart* sharedPart)
    {
        SharedPartTreeItem* item = new SharedPartTreeItem(m_masterNotation, m_notation, m_root);
        item->init(sharedPart);

        return item;
    }

    PartTreeItem* buildPartTreeItem(const Part* part)
    {
        PartTreeItem* item = new PartTreeItem(m_masterNotation, m_notation, m_root);
        item->init(part);

        return item;
    }

    //! Its instruments' rows, as LayoutPanelTreeModel::load() adds them
    void appendMemberRows(SharedPartTreeItem* group, const SharedPart* sharedPart)
    {
        for (const Part* member : sharedPart->originParts()) {
            group->appendChild(buildPartTreeItem(member));
        }
    }

    SystemObjectsLayerTreeItem* buildMarkingsRow(const Staff* staff)
    {
        SystemObjectsLayerTreeItem* item = new SystemObjectsLayerTreeItem(m_masterNotation, m_notation, m_root);
        item->init(staff, {});

        return item;
    }

    static void notifyScoreChanged(AbstractLayoutPanelTreeItem* item, const ScoreChanges& changes = ScoreChanges())
    {
        item->onScoreChanged(changes);
    }

    //! "source row, row count, destination row", then "out" if into the item's parent, or "none"
    static std::string rowMove(const AbstractLayoutPanelTreeItem* item, int firstRow, int lastRow, int targetRow)
    {
        const std::optional<AbstractLayoutPanelTreeItem::RowMove> move = item->resolveMove(firstRow, lastRow, targetRow);
        if (!move) {
            return "none";
        }

        return std::to_string(move->sourceRow) + " " + std::to_string(move->count) + " " + std::to_string(move->destinationRow)
               + (move->destinationParent ? " out" : "");
    }

    MasterScore* m_score = nullptr;
    RootTreeItem* m_root = nullptr;
    std::shared_ptr<NotationPartsMock> m_parts;

private:
    std::vector<EngravingItem*> m_elements;

    std::shared_ptr<NotationMock> m_notation;
    std::shared_ptr<MasterNotationMock> m_masterNotation;
};
}

TEST_F(InstrumentsScene_SharedPartTreeItemTests, Init_Combined)
{
    // [GIVEN] Stave sharing is on, and three trumpets are combined
    setStaveSharingEnabled(true);
    const SharedPart* sharedPart = addSharedPart({ u"Trumpet 1", u"Trumpet 2", u"Trumpet 3" });

    // [THEN] Building the row doesn't change the score
    EXPECT_CALL(*m_parts, setSharedPartEnabled(_, _)).Times(0);

    // [WHEN] The group's row is built
    SharedPartTreeItem* item = buildSharedPartTreeItem(sharedPart);

    // [THEN] The row is named after the trumpets' number range
    EXPECT_EQ(item->id(), sharedPart->id());
    EXPECT_EQ(item->title(), QString("Trumpet 1–3"));

    // [THEN] It's combined and expandable, with settings
    EXPECT_TRUE(item->isCombined());
    EXPECT_TRUE(item->isExpandable());
    EXPECT_TRUE(item->settingsAvailable());
    EXPECT_TRUE(item->settingsEnabled());
}

TEST_F(InstrumentsScene_SharedPartTreeItemTests, Init_NotCombined)
{
    // [GIVEN] Stave sharing is on, but the group isn't combined
    setStaveSharingEnabled(true);
    SharedPart* sharedPart = addSharedPart({ u"Trumpet 1", u"Trumpet 2" });
    sharedPart->setProperty(Pid::SHARED_PART_ENABLED, false);

    // [THEN] Building the row doesn't change the score
    EXPECT_CALL(*m_parts, setSharedPartEnabled(_, _)).Times(0);

    // [WHEN] The group's row is built
    SharedPartTreeItem* item = buildSharedPartTreeItem(sharedPart);

    // [THEN] It isn't combined and can't be expanded
    EXPECT_FALSE(item->isCombined());
    EXPECT_FALSE(item->isExpandable());
}

TEST_F(InstrumentsScene_SharedPartTreeItemTests, Init_StaveSharingOff)
{
    // [GIVEN] A combined group, but stave sharing is off
    setStaveSharingEnabled(false);
    const SharedPart* sharedPart = addSharedPart({ u"Trumpet 1", u"Trumpet 2" });

    // [WHEN] The group's row is built
    SharedPartTreeItem* item = buildSharedPartTreeItem(sharedPart);

    // [THEN] It isn't combined and can't be expanded
    EXPECT_FALSE(item->isCombined());
    EXPECT_FALSE(item->isExpandable());
}

TEST_F(InstrumentsScene_SharedPartTreeItemTests, OnScoreChanged_FollowsCombinedState)
{
    // [GIVEN] A combined group
    setStaveSharingEnabled(true);
    SharedPart* sharedPart = addSharedPart({ u"Trumpet 1", u"Trumpet 2" });
    SharedPartTreeItem* item = buildSharedPartTreeItem(sharedPart);

    // [THEN] Following the score doesn't change it back
    EXPECT_CALL(*m_parts, setSharedPartEnabled(_, _)).Times(0);

    // [WHEN] The group is no longer combined on the score
    sharedPart->setProperty(Pid::SHARED_PART_ENABLED, false);
    notifyScoreChanged(item);

    // [THEN] The row follows
    EXPECT_FALSE(item->isCombined());
    EXPECT_FALSE(item->isExpandable());
}

TEST_F(InstrumentsScene_SharedPartTreeItemTests, OnScoreChanged_UpdatesTitleAndRows)
{
    // [GIVEN] A group of two trumpets
    SharedPart* sharedPart = addSharedPart({ u"Trumpet 1", u"Trumpet 2" });
    SharedPartTreeItem* item = buildSharedPartTreeItem(sharedPart);
    appendMemberRows(item, sharedPart);

    // [WHEN] Both trumpets are renamed, without the changed objects, e.g. when the panel is shown again
    sharedPart->originParts().at(0)->setLongNameAll(u"Cornet 1");
    sharedPart->originParts().at(1)->setLongNameAll(u"Cornet 2");
    notifyScoreChanged(item);

    // [THEN] The title and the trumpets' rows follow
    EXPECT_EQ(item->title(), QString("Cornet 1–2"));
    EXPECT_EQ(item->childAtRow(0)->title(), QString("Cornet 1"));
}

TEST_F(InstrumentsScene_SharedPartTreeItemTests, ApplyDrop_JoinsGroup)
{
    // [GIVEN] A group of two trumpets, and a third trumpet
    SharedPart* sharedPart = addSharedPart({ u"Trumpet 1", u"Trumpet 2" });
    const Part* part = addPart(u"Trumpet 3");
    SharedPartTreeItem* item = buildSharedPartTreeItem(sharedPart);
    const PartTreeItem* partItem = buildPartTreeItem(part);

    // [THEN] The third trumpet joins the group on the score
    EXPECT_CALL(*m_parts, movePartsToSharedPart(IDList { part->id() }, sharedPart->id())).WillOnce(Return(true));

    // [WHEN] It's dropped on the group
    EXPECT_TRUE(item->applyDrop(partItem));
}

TEST_F(InstrumentsScene_SharedPartTreeItemTests, IsSelectedInScore_NotSelected)
{
    // [GIVEN] A group of two trumpets
    SharedPart* sharedPart = addSharedPart({ u"Trumpet 1", u"Trumpet 2" });
    SharedPartTreeItem* item = buildSharedPartTreeItem(sharedPart);

    // [THEN] The header doesn't follow the selection of the combined staff, nor of its trumpets
    EXPECT_FALSE(item->isSelectedInScore({ addElement(sharedPart->staff(0)) }));
    EXPECT_FALSE(item->isSelectedInScore({ addElement(sharedPart->originParts().at(0)->staff(0)) }));
}

TEST_F(InstrumentsScene_SharedPartTreeItemTests, ResolveMove_Instruments)
{
    // [GIVEN] A group of two trumpets
    SharedPart* sharedPart = addSharedPart({ u"Trumpet 1", u"Trumpet 2" });
    SharedPartTreeItem* item = buildSharedPartTreeItem(sharedPart);
    appendMemberRows(item, sharedPart);

    // [THEN] The trumpets swap places
    EXPECT_EQ(rowMove(item, 1, 1, 0), "1 1 0");
    EXPECT_EQ(rowMove(item, 0, 0, 1), "0 1 2");

    // [THEN] The first can't move up out of the group, nor the last one down
    EXPECT_EQ(rowMove(item, 0, 0, -1), "none");
    EXPECT_EQ(rowMove(item, 1, 1, 2), "none");
}

TEST_F(InstrumentsScene_SharedPartTreeItemTests, ResolveMove_MarkingsAtEdgesLeaveGroup)
{
    // [GIVEN] A, then a group of two trumpets, system markings above each trumpet
    const Part* a = addPart(u"A");
    SharedPart* sharedPart = addSharedPart({ u"Trumpet 1", u"Trumpet 2" });
    m_root->appendChild(buildPartTreeItem(a));

    SharedPartTreeItem* item = buildSharedPartTreeItem(sharedPart);
    m_root->appendChild(item);
    appendMemberRows(item, sharedPart);
    item->insertChild(buildMarkingsRow(sharedPart->originParts().at(0)->staff(0)), 0);
    item->insertChild(buildMarkingsRow(sharedPart->originParts().at(1)->staff(0)), 2); // A S([T1:0] T1 [T2:0] T2)

    // [THEN] The top markings move up out of the group, above it
    EXPECT_EQ(rowMove(item, 0, 0, -1), "0 1 1 out");

    // [THEN] Markings moving down past the last trumpet leave the group, below it
    EXPECT_EQ(rowMove(item, 2, 2, 3), "2 1 2 out");

    // [THEN] Markings between the trumpets stay in the group
    EXPECT_EQ(rowMove(item, 2, 2, 1), "2 1 1");
    EXPECT_EQ(rowMove(item, 0, 0, 1), "0 1 2");
}

TEST_F(InstrumentsScene_SharedPartTreeItemTests, CanDragChildOut_NotLastInstrument)
{
    // [GIVEN] A group of two trumpets, system markings above the second
    SharedPart* sharedPart = addSharedPart({ u"Trumpet 1", u"Trumpet 2" });
    SharedPartTreeItem* item = buildSharedPartTreeItem(sharedPart);
    appendMemberRows(item, sharedPart);
    item->insertChild(buildMarkingsRow(sharedPart->originParts().at(1)->staff(0)), 1); // T1 [T2:0] T2

    // [THEN] A trumpet and the markings can be dragged out
    EXPECT_TRUE(item->canDragChildOut(0));
    EXPECT_TRUE(item->canDragChildOut(1));

    // [WHEN] The first trumpet's row is gone
    item->removeChildren(0);

    // [THEN] The last trumpet can't be dragged out, the markings still can
    EXPECT_FALSE(item->canDragChildOut(1));
    EXPECT_TRUE(item->canDragChildOut(0));
}

TEST_F(InstrumentsScene_SharedPartTreeItemTests, CanRemoveChildren_NotAllInstruments)
{
    // [GIVEN] A group of two trumpets, system markings above the second
    SharedPart* sharedPart = addSharedPart({ u"Trumpet 1", u"Trumpet 2" });
    SharedPartTreeItem* item = buildSharedPartTreeItem(sharedPart);
    appendMemberRows(item, sharedPart);
    item->insertChild(buildMarkingsRow(sharedPart->originParts().at(1)->staff(0)), 1); // T1 [T2:0] T2

    AbstractLayoutPanelTreeItem* first = item->childAtRow(0);
    AbstractLayoutPanelTreeItem* markings = item->childAtRow(1);
    AbstractLayoutPanelTreeItem* second = item->childAtRow(2);

    // [THEN] A trumpet can be removed, with or without the markings
    EXPECT_TRUE(item->canRemoveChildren({ first }));
    EXPECT_TRUE(item->canRemoveChildren({ markings, second }));

    // [THEN] Not both trumpets: removing the group does that
    EXPECT_FALSE(item->canRemoveChildren({ first, second }));
    EXPECT_FALSE(item->canRemoveChildren({ first, markings, second }));
}

TEST_F(InstrumentsScene_SharedPartTreeItemTests, CollectRemoval_GroupAndInstruments)
{
    // [GIVEN] A group of two trumpets, system markings above the second
    SharedPart* sharedPart = addSharedPart({ u"Trumpet 1", u"Trumpet 2" });
    SharedPartTreeItem* item = buildSharedPartTreeItem(sharedPart);
    appendMemberRows(item, sharedPart);
    item->insertChild(buildMarkingsRow(sharedPart->originParts().at(1)->staff(0)), 1); // T1 [T2:0] T2

    // [WHEN] The group's removal is collected
    INotationParts::ItemsRemoval removal;
    item->collectRemoval(removal);

    // [THEN] The group, then its trumpets, are in it; the markings go with the second trumpet's staff
    const ID& first = sharedPart->originParts().at(0)->id();
    const ID& second = sharedPart->originParts().at(1)->id();
    EXPECT_EQ(removal, (INotationParts::ItemsRemoval { IDList { sharedPart->id(), first, second }, {}, {} }));
}

TEST_F(InstrumentsScene_SharedPartTreeItemTests, ApplyChildrenOrderToScore_WholeScore)
{
    // [GIVEN] A group of two trumpets, the panel's only row
    SharedPart* sharedPart = addSharedPart({ u"Trumpet 1", u"Trumpet 2" });
    SharedPartTreeItem* item = buildSharedPartTreeItem(sharedPart);
    m_root->appendChild(item);
    appendMemberRows(item, sharedPart);

    // [THEN] The whole score's order is applied, the trumpets in the group
    const ID& first = sharedPart->originParts().at(0)->id();
    const ID& second = sharedPart->originParts().at(1)->id();

    INotationParts::PartsLayout expected;
    expected.parts = { { sharedPart->id() }, { first, sharedPart->id() }, { second, sharedPart->id() } };
    EXPECT_CALL(*m_parts, setPartsLayout(expected));

    // [WHEN] The order of the group's rows is applied
    item->applyChildrenOrderToScore();
}
