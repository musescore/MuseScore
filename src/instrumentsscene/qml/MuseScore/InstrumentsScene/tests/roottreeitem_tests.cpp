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

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/part.h"
#include "engraving/dom/sharedpart.h"
#include "engraving/dom/staff.h"

#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/roottreeitem.h"
#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/parttreeitem.h"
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

using Moves = std::vector<INotationParts::SystemObjectsMove>;

namespace mu::instrumentsscene {
class InstrumentsScene_RootTreeItemTests : public ::testing::Test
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

        ON_CALL(*m_parts, staff(_)).WillByDefault(Invoke([this](const ID& staffId) {
            return m_score->staffById(staffId);
        }));

        ON_CALL(*m_parts, partList()).WillByDefault(Invoke([this]() {
            const std::vector<const Part*> parts(m_score->parts().begin(), m_score->parts().end());
            return async::NotifyList<const Part*>(parts, nullptr);
        }));
    }

    void TearDown() override
    {
        delete m_root;
        delete m_score;
    }

    const Part* addPart(const String& name, size_t staffCount = 1)
    {
        Part* part = new Part(m_score);
        part->setLongNameAll(name);
        m_score->appendPart(part);

        for (size_t i = 0; i < staffCount; ++i) {
            m_score->appendStaff(Factory::createStaff(part));
        }

        return part;
    }

    void addSystemObjects(Staff* staff, bool belowBottomStaff = false)
    {
        m_score->addSystemObjectStaff(staff);
        if (belowBottomStaff) {
            m_score->style().set(Sid::systemObjectsBelowBottomStaff, true);
        }
    }

    //! Shown as a shared-staves group row
    const Part* addSharedPart(const String& name)
    {
        SharedPart* part = new SharedPart(m_score);
        part->setLongNameAll(name);
        m_score->appendPart(part);
        m_score->appendStaff(Factory::createStaff(part));

        return part;
    }

    void addToSharedPart(const Part* sharedPart, const Part* part)
    {
        toSharedPart(m_score->partById(sharedPart->id()))->addOriginPart(m_score->partById(part->id()));
    }

    //! Same rows as LayoutPanelTreeModel::load() builds; part scores have no system markings rows
    void buildTree(bool withSystemObjects = true)
    {
        m_root = new RootTreeItem(m_masterNotation, m_notation);

        std::vector<Staff*> systemObjectStaves;
        if (withSystemObjects) {
            systemObjectStaves = m_score->systemObjectStavesWithTopStaff();
        }

        AbstractLayoutPanelTreeItem* currentGroup = nullptr;

        for (Part* part : m_score->parts()) {
            // A group's instruments, and the markings above them, are its rows
            const SharedPart* sharedPart = part->sharedPart();
            AbstractLayoutPanelTreeItem* parent = sharedPart && currentGroup && currentGroup->id() == sharedPart->id()
                                                  ? currentGroup : m_root;

            for (Staff* staff : part->staves()) {
                if (!staff->hasSystemObjectsBelowBottomStaff() && muse::contains(systemObjectStaves, staff)) {
                    appendSystemObjectsRow(staff, parent);
                }
            }

            PartTreeItem* partItem = part->isSharedPart() ? new SharedPartTreeItem(m_masterNotation, m_notation, m_root)
                                     : new PartTreeItem(m_masterNotation, m_notation, m_root);
            partItem->init(part);
            parent->appendChild(partItem);

            if (part->isSharedPart()) {
                currentGroup = partItem;
            }

            for (Staff* staff : part->staves()) {
                if (staff->hasSystemObjectsBelowBottomStaff() && muse::contains(systemObjectStaves, staff)) {
                    appendSystemObjectsRow(staff, m_root);
                }
            }
        }
    }

    //! The parts in the given order, none of them in a shared part
    static INotationParts::PartsLayout layout(const IDList& partIds, const Moves& moves)
    {
        INotationParts::PartsLayout result;
        result.parts.reserve(partIds.size());

        for (const ID& partId : partIds) {
            result.parts.push_back({ partId });
        }

        result.systemObjects = moves;

        return result;
    }

    //! Same as the up/down buttons: LayoutPanelTreeModel::moveRowRange()
    void moveRows(int row, int count, int toRow)
    {
        m_root->moveChildren(row, count, toRow > row ? toRow + 1 : toRow);
        m_root->applyChildrenOrderToScore();
    }

    void moveRow(int row, int toRow)
    {
        moveRows(row, 1, toRow);
    }

    //! "source row, row count, destination row", or "none"
    std::string rowMove(int firstRow, int lastRow, int targetRow) const
    {
        const std::optional<RootTreeItem::RowMove> move = m_root->resolveMove(firstRow, lastRow, targetRow);
        if (!move) {
            return "none";
        }

        return std::to_string(move->sourceRow) + " " + std::to_string(move->count) + " " + std::to_string(move->destinationRow);
    }

    //! E.g. "[A:0] A S(B [C:0] C) D": instrument titles, "[instrument:staff index]" for system markings rows,
    //! and a group's rows in brackets
    std::string childNames() const
    {
        return childNames(m_root).toStdString();
    }

    static String childNames(const AbstractLayoutPanelTreeItem* parent)
    {
        StringList names;
        for (const AbstractLayoutPanelTreeItem* item : parent->childItems()) {
            if (item->type() == LayoutPanelItemType::SYSTEM_OBJECTS_LAYER) {
                const Staff* staff = static_cast<const SystemObjectsLayerTreeItem*>(item)->staff();
                names << u"[" + staff->part()->partName() + u":" + String::number(staff->rstaff()) + u"]";
            } else if (item->type() == LayoutPanelItemType::SHARED_PART && !item->isEmpty()) {
                names << String::fromQString(item->title()) + u"(" + childNames(item) + u")";
            } else {
                names << String::fromQString(item->title());
            }
        }

        return names.join(u" ");
    }

    MasterScore* m_score = nullptr;
    RootTreeItem* m_root = nullptr;
    std::shared_ptr<NotationPartsMock> m_parts;

private:
    void appendSystemObjectsRow(Staff* staff, AbstractLayoutPanelTreeItem* parent)
    {
        SystemObjectsLayerTreeItem* item = new SystemObjectsLayerTreeItem(m_masterNotation, m_notation, m_root);
        item->init(staff, {});
        parent->appendChild(item);
    }

    std::shared_ptr<NotationMock> m_notation;
    std::shared_ptr<MasterNotationMock> m_masterNotation;
};
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_InstrumentDown)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    buildTree(); // [A:0] A B C

    // [THEN] A goes between B and C
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ b->id(), a->id(), c->id() }, Moves {})));

    // [WHEN] A is moved down by one row
    moveRow(1, 2);

    // [THEN] A is below B
    EXPECT_EQ(m_root->childCount(), 4);
    EXPECT_EQ(childNames(), "[A:0] B A C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_InstrumentPastMarkings)
{
    // [GIVEN] Three instruments, system markings above A and C
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A B [C:0] C

    // [THEN] The instruments keep their order, and the markings move onto B
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), b->id(), c->id() },
                                                Moves { { c->staff(0)->id(), b->staff(0)->id() } })));

    // [WHEN] B is moved down past the markings row above C
    moveRow(2, 3);

    // [THEN] The markings row is above B, and shows B's staff
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(childNames(), "[A:0] A [B:0] B C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_LastInstrumentWithTwoStavesPastMarkings)
{
    // [GIVEN] Three instruments, C with two staves, system markings above A and C
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C", 2);
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A B [C:0] C

    // [THEN] The markings move below the bottom staff
    EXPECT_CALL(*m_parts, removeItems(_)).Times(0);
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), b->id(), c->id() },
                                                Moves { { c->staff(0)->id(), c->staff(1)->id(), true } })));

    // [WHEN] C is moved up past its markings row
    moveRow(4, 3);

    // [THEN] The markings row is last, and shows C's bottom staff
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(childNames(), "[A:0] A B C [C:1]");
}

TEST_F(InstrumentsScene_RootTreeItemTests, ApplyPanelOrderToScore_AfterDrag)
{
    // [GIVEN] Three instruments, system markings above A and B
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(b->staff(0));
    buildTree(); // [A:0] A [B:0] B C

    // [THEN] C goes before B, and the markings stay on B
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), c->id(), b->id() },
                                                Moves { { b->staff(0)->id(), b->staff(0)->id() } })));

    // [WHEN] C is dragged up past B and the markings row above B
    moveRow(4, 2);

    // [THEN] C is above the markings row and B
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(childNames(), "[A:0] A C [B:0] B");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_TwoInstrumentsUp)
{
    // [GIVEN] Four instruments, system markings only on the top staff
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    const Part* d = addPart(u"D");
    buildTree(); // [A:0] A B C D

    // [THEN] B and C go before A
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ b->id(), c->id(), a->id(), d->id() }, Moves {})));

    // [WHEN] B and C are moved up by one row
    moveRows(2, 2, 1);

    // [THEN] B and C are above A
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(childNames(), "[A:0] B C A D");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_TwoInstrumentsDown)
{
    // [GIVEN] Four instruments, system markings only on the top staff
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    const Part* d = addPart(u"D");
    buildTree(); // [A:0] A B C D

    // [THEN] A and B go between C and D
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ c->id(), a->id(), b->id(), d->id() }, Moves {})));

    // [WHEN] A and B are moved down by one row
    moveRows(1, 2, 3);

    // [THEN] A and B are below C
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(childNames(), "[A:0] C A B D");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_InstrumentToEnd)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    buildTree(); // [A:0] A B C

    // [THEN] B goes after C
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), c->id(), b->id() }, Moves {})));

    // [WHEN] B is moved down to the end
    moveRow(2, 3);

    // [THEN] B is last
    EXPECT_EQ(m_root->childCount(), 4);
    EXPECT_EQ(childNames(), "[A:0] A C B");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_MarkingsDown)
{
    // [GIVEN] Three instruments, system markings above A and B
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(b->staff(0));
    buildTree(); // [A:0] A [B:0] B C

    // [THEN] The markings move onto C
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), b->id(), c->id() },
                                                Moves { { b->staff(0)->id(), c->staff(0)->id() } })));

    // [WHEN] The markings row above B is moved down past B
    moveRow(2, 3);

    // [THEN] The markings row is above C, and shows C's staff
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(childNames(), "[A:0] A B [C:0] C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_MarkingsOntoMarkings)
{
    // [GIVEN] Three instruments, system markings above each of them
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(b->staff(0));
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A [B:0] B [C:0] C

    // [THEN] Both markings rows ask for C's staff, and the score replaces C's markings with B's
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), b->id(), c->id() },
                                                Moves { { b->staff(0)->id(), c->staff(0)->id() },
                                                    { c->staff(0)->id(), c->staff(0)->id() } })));

    // [WHEN] The markings row above B is moved down past B
    moveRow(2, 3);

    // [THEN] Both markings rows show C's staff until the panel rebuilds its markings rows
    EXPECT_EQ(m_root->childCount(), 6);
    EXPECT_EQ(childNames(), "[A:0] A B [C:0] [C:0] C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, ApplyPanelOrderToScore_MarkingsDraggedOntoMarkings)
{
    // [GIVEN] Three instruments, system markings above each of them
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(b->staff(0));
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A [B:0] B [C:0] C

    // [THEN] Both markings rows ask for B's staff, and the score replaces B's markings with C's
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), b->id(), c->id() },
                                                Moves { { c->staff(0)->id(), b->staff(0)->id() },
                                                    { b->staff(0)->id(), b->staff(0)->id() } })));

    // [WHEN] The markings row above C is dragged up onto the markings row above B
    moveRow(4, 2);

    // [THEN] Both markings rows show B's staff until the panel rebuilds its markings rows
    EXPECT_EQ(m_root->childCount(), 6);
    EXPECT_EQ(childNames(), "[A:0] A [B:0] [B:0] B C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_TwoInstrumentsDownPastMarkings)
{
    // [GIVEN] Four instruments, system markings above A, B and D
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    const Part* d = addPart(u"D");
    addSystemObjects(b->staff(0));
    addSystemObjects(d->staff(0));
    buildTree(); // [A:0] A [B:0] B C [D:0] D

    // [THEN] The instruments keep their order, and the score replaces B's markings with D's
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), b->id(), c->id(), d->id() },
                                                Moves { { b->staff(0)->id(), b->staff(0)->id() },
                                                    { d->staff(0)->id(), b->staff(0)->id() } })));

    // [WHEN] B and C are moved down past the markings row above D
    moveRows(3, 2, 5);

    // [THEN] Both markings rows show B's staff until the panel rebuilds its markings rows
    EXPECT_EQ(m_root->childCount(), 7);
    EXPECT_EQ(childNames(), "[A:0] A [B:0] [B:0] B C D");
}

TEST_F(InstrumentsScene_RootTreeItemTests, ApplyPanelOrderToScore_MarkingsDraggedBelowTopMarkings)
{
    // [GIVEN] Three instruments, system markings on the top staff and below the bottom staff
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(c->staff(0), true);
    buildTree(); // [A:0] A B C [C:0]

    // [THEN] C's markings replace the top staff's
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), b->id(), c->id() },
                                                Moves { { c->staff(0)->id(), a->staff(0)->id() } })));

    // [WHEN] The markings row below C is dragged up right below the top markings row
    moveRow(4, 1);

    // [THEN] Both markings rows show A's staff until the panel rebuilds its markings rows
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(childNames(), "[A:0] [A:0] A B C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_InstrumentPastBottomMarkings)
{
    // [GIVEN] Three instruments, C with two staves, system markings on the top staff and below the bottom staff
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C", 2);
    addSystemObjects(c->staff(1), true);
    buildTree(); // [A:0] A B C [C:1]

    // [THEN] The markings move onto C's top staff, above it
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), b->id(), c->id() },
                                                Moves { { c->staff(1)->id(), c->staff(0)->id() } })));

    // [WHEN] C is moved down past the markings row below it
    moveRow(3, 4);

    // [THEN] The markings row is above C, and shows C's top staff
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(childNames(), "[A:0] A B [C:0] C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_MarkingsOntoSharedPart)
{
    // [GIVEN] An instrument, a shared-staves group and an instrument, system markings above A and C
    const Part* a = addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* c = addPart(u"C");
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A S [C:0] C

    // [THEN] The markings move onto S
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), s->id(), c->id() },
                                                Moves { { c->staff(0)->id(), s->staff(0)->id() } })));

    // [WHEN] The markings row above C is moved up past S
    moveRow(3, 2);

    // [THEN] The markings row is above S, and shows S's staff
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(childNames(), "[A:0] A [S:0] S C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_InstrumentPastSharedPart)
{
    // [GIVEN] An instrument, a shared-staves group and an instrument
    const Part* a = addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* c = addPart(u"C");
    buildTree(); // [A:0] A S C

    // [THEN] C goes before S
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), c->id(), s->id() }, Moves {})));

    // [WHEN] C is moved up past S
    moveRow(3, 2);

    // [THEN] C is above S
    EXPECT_EQ(m_root->childCount(), 4);
    EXPECT_EQ(childNames(), "[A:0] A C S");
}

TEST_F(InstrumentsScene_RootTreeItemTests, ApplyPanelOrderToScore_GroupMovedWithInstruments)
{
    // [GIVEN] A, B in a shared-staves group, then C
    const Part* a = addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addToSharedPart(s, b);
    buildTree(); // [A:0] A S(B) C

    // [THEN] The group and its instrument go below C, B still in the group
    INotationParts::PartsLayout expected;
    expected.parts = { { a->id() }, { c->id() }, { s->id() }, { b->id(), s->id() } };
    EXPECT_CALL(*m_parts, setPartsLayout(expected));

    // [WHEN] The group is moved down past C
    moveRow(2, 3);

    // [THEN] The group and its instrument are below C
    EXPECT_EQ(childNames(), "[A:0] A C S(B)");
}

TEST_F(InstrumentsScene_RootTreeItemTests, ApplyPanelOrderToScore_MemberOutOfGroup)
{
    // [GIVEN] A, B and C in a shared-staves group, then D
    const Part* a = addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    const Part* d = addPart(u"D");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    buildTree(); // [A:0] A S(B C) D

    // [THEN] C is below D and leaves the group; B stays in it
    INotationParts::PartsLayout expected;
    expected.parts = { { a->id() }, { s->id() }, { b->id(), s->id() }, { d->id() }, { c->id() } };
    EXPECT_CALL(*m_parts, setPartsLayout(expected));

    // [WHEN] C is dragged out of the group, below D
    AbstractLayoutPanelTreeItem* group = m_root->childAtRow(2);
    AbstractLayoutPanelTreeItem* cItem = group->childAtRow(1);
    group->removeChildren(1);
    m_root->insertChild(cItem, 4);
    m_root->applyChildrenOrderToScore();

    // [THEN] C is below D
    EXPECT_EQ(childNames(), "[A:0] A S(B) D C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, CanRemoveChildren_AllRows)
{
    // [GIVEN] Two instruments
    addPart(u"A");
    addPart(u"B");
    buildTree(); // [A:0] A B

    // [THEN] All instruments can be removed together
    EXPECT_TRUE(m_root->canRemoveChildren({ m_root->childAtRow(1), m_root->childAtRow(2) }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, PartLevelRows_GroupRowsAfterGroup)
{
    // [GIVEN] A, B and C in a shared-staves group, then D; system markings above A and C
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addPart(u"D");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A S(B [C:0] C) D

    // [THEN] The rows are in score order, the group's rows right after the group
    AbstractLayoutPanelTreeItem* group = m_root->childAtRow(2);
    const std::vector<AbstractLayoutPanelTreeItem*> expected {
        m_root->childAtRow(0), m_root->childAtRow(1), group,
        group->childAtRow(0), group->childAtRow(1), group->childAtRow(2),
        m_root->childAtRow(3)
    };

    EXPECT_EQ(m_root->partLevelRows(), expected);
}

TEST_F(InstrumentsScene_RootTreeItemTests, RemoveChildren_ScoreUnchanged)
{
    // [GIVEN] Three instruments, system markings above A and C
    addPart(u"A");
    addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A B [C:0] C

    // [THEN] Nothing is removed from the score
    EXPECT_CALL(*m_parts, removeItems(_)).Times(0);

    // [WHEN] The markings row above C and C are removed from the panel only
    m_root->removeChildren(3, 2);

    // [THEN] The rows are gone
    EXPECT_EQ(m_root->childCount(), 3);
    EXPECT_EQ(childNames(), "[A:0] A B");
}

TEST_F(InstrumentsScene_RootTreeItemTests, ResolveMove_GroupIsOneRow)
{
    // [GIVEN] A, B and C in a shared-staves group, then D
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addPart(u"D");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    buildTree(); // [A:0] A S(B C) D

    // [THEN] The header moves past D or A in one step, with its instruments
    EXPECT_EQ(rowMove(2, 2, 3), "2 1 4");
    EXPECT_EQ(rowMove(2, 2, 1), "2 1 1");

    // [THEN] A and D move past the whole group in one step
    EXPECT_EQ(rowMove(1, 1, 2), "1 1 3");
    EXPECT_EQ(rowMove(3, 3, 2), "3 1 2");
}

TEST_F(InstrumentsScene_RootTreeItemTests, ResolveMove_Ends)
{
    // [GIVEN] Two instruments, system markings above A
    addPart(u"A");
    addPart(u"B");
    buildTree(); // [A:0] A B

    // [THEN] Nothing moves above the first markings row, nor below the last row, nor onto itself
    EXPECT_EQ(rowMove(1, 1, 0), "none");
    EXPECT_EQ(rowMove(2, 2, 3), "none");
    EXPECT_EQ(rowMove(1, 1, 1), "none");

    // [THEN] The first markings row doesn't move
    EXPECT_EQ(rowMove(0, 0, 1), "none");

    // [THEN] The instruments swap places
    EXPECT_EQ(rowMove(1, 1, 2), "1 1 3");
    EXPECT_EQ(rowMove(2, 2, 1), "2 1 1");
}

TEST_F(InstrumentsScene_RootTreeItemTests, IsLastChild_AfterAppend)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    addPart(u"A");
    addPart(u"B");
    addPart(u"C");

    // [WHEN] The rows are appended one by one
    buildTree(); // [A:0] A B C

    // [THEN] Only C is the last child
    const QList<AbstractLayoutPanelTreeItem*>& items = m_root->childItems();
    for (int i = 0; i < items.size(); ++i) {
        EXPECT_EQ(items.at(i)->isLastChild(), i == items.size() - 1);
    }
}

TEST_F(InstrumentsScene_RootTreeItemTests, IsLastChild_InstrumentMovedToEnd)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    addPart(u"A");
    addPart(u"B");
    addPart(u"C");
    buildTree(); // [A:0] A B C

    // [WHEN] B is moved down to the end
    moveRow(2, 3);

    // [THEN] B is the last child instead of C
    EXPECT_EQ(childNames(), "[A:0] A C B");

    const QList<AbstractLayoutPanelTreeItem*>& items = m_root->childItems();
    for (int i = 0; i < items.size(); ++i) {
        EXPECT_EQ(items.at(i)->isLastChild(), i == items.size() - 1);
    }
}

TEST_F(InstrumentsScene_RootTreeItemTests, IsLastChild_LastInstrumentRemoved)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    addPart(u"A");
    addPart(u"B");
    addPart(u"C");
    buildTree(); // [A:0] A B C

    // [WHEN] C is removed from the panel only
    m_root->removeChildren(3, 1);

    // [THEN] B is the last child
    EXPECT_EQ(childNames(), "[A:0] A B");

    const QList<AbstractLayoutPanelTreeItem*>& items = m_root->childItems();
    for (int i = 0; i < items.size(); ++i) {
        EXPECT_EQ(items.at(i)->isLastChild(), i == items.size() - 1);
    }
}
