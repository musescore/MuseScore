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

        ON_CALL(*m_parts, partExists(_)).WillByDefault(Invoke([this](const ID& partId) {
            return m_score->partById(partId) != nullptr;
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
    void markAsSharedPart(const Part* part)
    {
        m_sharedParts.push_back(part);
    }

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

        for (Part* part : m_score->parts()) {
            for (Staff* staff : part->staves()) {
                if (!staff->hasSystemObjectsBelowBottomStaff() && muse::contains(systemObjectStaves, staff)) {
                    appendSystemObjectsRow(staff);
                }
            }

            const bool isSharedPart = part->isSharedPart() || muse::contains(m_sharedParts, static_cast<const Part*>(part));
            const LayoutPanelItemType::ItemType type = isSharedPart ? LayoutPanelItemType::SHARED_PART : LayoutPanelItemType::PART;
            PartTreeItem* partItem = new PartTreeItem(m_masterNotation, m_notation, m_root, type);
            partItem->init(part);
            m_root->appendChild(partItem);

            for (Staff* staff : part->staves()) {
                if (staff->hasSystemObjectsBelowBottomStaff() && muse::contains(systemObjectStaves, staff)) {
                    appendSystemObjectsRow(staff);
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

    //! Same as the up/down buttons: LayoutPanelTreeModel::moveRows()
    void moveRows(int row, int count, int toRow)
    {
        const int destinationRow = row + count - 1 > toRow ? toRow : toRow + 1;
        m_root->moveChildren(row, count, m_root, destinationRow, false);

        m_root->applyToScore();
    }

    void moveRow(int row, int toRow)
    {
        moveRows(row, 1, toRow);
    }

    //! "source row, row count, destination row", or "none"
    std::string rowMove(int firstRow, int lastRow, int targetRow, bool isDrag = false) const
    {
        const std::optional<RootTreeItem::RowMove> move = m_root->resolveMove(firstRow, lastRow, targetRow, isDrag);
        if (!move) {
            return "none";
        }

        return std::to_string(move->sourceRow) + " " + std::to_string(move->count) + " " + std::to_string(move->destinationRow);
    }

    //! Same as LayoutPanelTreeModel during a drag: moveRows() for each one-row step, endActiveDrag() on drop
    void dragRow(int row, int toRow)
    {
        const int step = toRow > row ? 1 : -1;
        for (int r = row; r != toRow; r += step) {
            const int destinationRow = step > 0 ? r + 2 : r - 1;
            m_root->moveChildren(r, 1, m_root, destinationRow, false);
        }

        m_root->applyToScore();
    }

    //! E.g. "[A:0] A B [C:0] C": instrument titles, and "[instrument:staff index]" for system markings rows
    std::string childNames() const
    {
        StringList names;
        for (const AbstractLayoutPanelTreeItem* item : m_root->childItems()) {
            if (item->type() == LayoutPanelItemType::SYSTEM_OBJECTS_LAYER) {
                const Staff* staff = static_cast<const SystemObjectsLayerTreeItem*>(item)->staff();
                names << u"[" + staff->part()->partName() + u":" + String::number(staff->rstaff()) + u"]";
            } else {
                names << String::fromQString(item->title());
            }
        }

        return names.join(u" ").toStdString();
    }

    MasterScore* m_score = nullptr;
    RootTreeItem* m_root = nullptr;
    std::shared_ptr<NotationPartsMock> m_parts;

private:
    void appendSystemObjectsRow(Staff* staff)
    {
        SystemObjectsLayerTreeItem* item = new SystemObjectsLayerTreeItem(m_masterNotation, m_notation, m_root);
        item->init(staff, {});
        m_root->appendChild(item);
    }

    std::vector<const Part*> m_sharedParts;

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

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_InstrumentUp)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    buildTree(); // [A:0] A B C

    // [THEN] C goes before B
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), c->id(), b->id() }, Moves {})));

    // [WHEN] C is moved up by one row
    moveRow(3, 2);

    // [THEN] C is above B
    EXPECT_EQ(m_root->childCount(), 4);
    EXPECT_EQ(childNames(), "[A:0] A C B");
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

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_MarkingsUp)
{
    // [GIVEN] Three instruments, system markings above A and C
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A B [C:0] C

    // [THEN] The markings move onto B
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), b->id(), c->id() },
                                                Moves { { c->staff(0)->id(), b->staff(0)->id() } })));

    // [WHEN] The markings row above C is moved up past B
    moveRow(3, 2);

    // [THEN] The markings row is above B, and shows B's staff
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(childNames(), "[A:0] A [B:0] B C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_MarkingsToEnd)
{
    // [GIVEN] Three instruments, C with two staves, system markings above A and C
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C", 2);
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A B [C:0] C

    // [THEN] The markings move below the bottom staff
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), b->id(), c->id() },
                                                Moves { { c->staff(0)->id(), c->staff(1)->id(), true } })));

    // [WHEN] The markings row above C is moved to the end
    moveRow(3, 4);

    // [THEN] The markings row is last, and shows C's bottom staff
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(childNames(), "[A:0] A B C [C:1]");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_MarkingsUpFromBottom)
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

    // [WHEN] The markings row below C is moved up past C
    moveRow(4, 3);

    // [THEN] The markings row is above C, and shows C's top staff
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(childNames(), "[A:0] A B [C:0] C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_LastInstrumentPastMarkings)
{
    // [GIVEN] Three instruments, system markings above A and C
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A B [C:0] C

    // [THEN] The markings move below the bottom staff
    EXPECT_CALL(*m_parts, removeSystemObjects(_)).Times(0);
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), b->id(), c->id() },
                                                Moves { { c->staff(0)->id(), c->staff(0)->id(), true } })));

    // [WHEN] C is moved up past its markings row
    moveRow(4, 3);

    // [THEN] The markings row is last
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(childNames(), "[A:0] A B C [C:0]");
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
    EXPECT_CALL(*m_parts, removeSystemObjects(_)).Times(0);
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
    dragRow(4, 2);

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
    dragRow(4, 2);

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
    dragRow(4, 1);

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
    const Part* s = addPart(u"S");
    const Part* c = addPart(u"C");
    markAsSharedPart(s);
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
    const Part* s = addPart(u"S");
    const Part* c = addPart(u"C");
    markAsSharedPart(s);
    buildTree(); // [A:0] A S C

    // [THEN] C goes before S
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), c->id(), s->id() }, Moves {})));

    // [WHEN] C is moved up past S
    moveRow(3, 2);

    // [THEN] C is above S
    EXPECT_EQ(m_root->childCount(), 4);
    EXPECT_EQ(childNames(), "[A:0] A C S");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_PartScore_InstrumentPastMissing)
{
    // [GIVEN] A part score with A and C, but not B
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    buildTree(false); // A B C
    ON_CALL(*m_parts, partExists(b->id())).WillByDefault(Return(false));

    // [THEN] A and C keep their order
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), c->id() }, Moves {})));

    // [WHEN] C is moved up past B
    moveRow(2, 1);

    // [THEN] C is above B
    EXPECT_EQ(m_root->childCount(), 3);
    EXPECT_EQ(childNames(), "A C B");
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_PartScore_MissingInstrument)
{
    // [GIVEN] A part score with A and C, but not B
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    buildTree(false); // A B C
    ON_CALL(*m_parts, partExists(b->id())).WillByDefault(Return(false));

    // [THEN] Only A and C are sent, in their old order
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ a->id(), c->id() }, Moves {})));

    // [WHEN] B is moved up past A
    moveRow(1, 0);

    // [THEN] B is above A
    EXPECT_EQ(m_root->childCount(), 3);
    EXPECT_EQ(childNames(), "B A C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, ApplyPanelOrderToScore_GroupMovedWithInstruments)
{
    // [GIVEN] A, B in a shared-staves group, then C
    const Part* a = addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addToSharedPart(s, b);
    buildTree(); // [A:0] A S B C

    // [THEN] The group and its instrument go below C, B still in the group
    INotationParts::PartsLayout expected;
    expected.parts = { { a->id() }, { c->id() }, { s->id() }, { b->id(), s->id() } };
    EXPECT_CALL(*m_parts, setPartsLayout(expected));

    // [WHEN] The group is moved down past C with its instrument
    moveRows(2, 2, 4);

    // [THEN] The group and its instrument are below C
    EXPECT_EQ(childNames(), "[A:0] A C S B");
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
    buildTree(); // [A:0] A S B C D

    // [THEN] C is below D and leaves the group; B stays in it
    INotationParts::PartsLayout expected;
    expected.parts = { { a->id() }, { s->id() }, { b->id(), s->id() }, { d->id() }, { c->id() } };
    EXPECT_CALL(*m_parts, setPartsLayout(expected));

    // [WHEN] C is dragged below D
    dragRow(4, 5);
}

TEST_F(InstrumentsScene_RootTreeItemTests, RemoveChildren_Instrument)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    addPart(u"A");
    const Part* b = addPart(u"B");
    addPart(u"C");
    buildTree(); // [A:0] A B C

    // [THEN] B is removed from the score
    EXPECT_CALL(*m_parts, removeParts(IDList { b->id() }));

    // [WHEN] B is removed
    m_root->removeChildren(2, 1, true);

    // [THEN] B's row is gone
    EXPECT_EQ(m_root->childCount(), 3);
    EXPECT_EQ(childNames(), "[A:0] A C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, RemoveChildren_Markings)
{
    // [GIVEN] Three instruments, system markings above A and C
    addPart(u"A");
    addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A B [C:0] C

    // [THEN] C's markings are removed from the score
    EXPECT_CALL(*m_parts, removeSystemObjects(IDList { c->staff(0)->id() }));

    // [WHEN] The markings row above C is removed
    m_root->removeChildren(3, 1, true);

    // [THEN] The markings row is gone
    EXPECT_EQ(m_root->childCount(), 4);
    EXPECT_EQ(childNames(), "[A:0] A B C");
}

TEST_F(InstrumentsScene_RootTreeItemTests, RemoveChildren_MarkingsAndInstrument)
{
    // [GIVEN] Three instruments, system markings above A and C
    addPart(u"A");
    addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A B [C:0] C

    // [THEN] C and its markings are removed from the score
    EXPECT_CALL(*m_parts, removeParts(IDList { c->id() }));
    EXPECT_CALL(*m_parts, removeSystemObjects(IDList { c->staff(0)->id() }));

    // [WHEN] The markings row above C and C are removed together
    m_root->removeChildren(3, 2, true);

    // [THEN] Both rows are gone
    EXPECT_EQ(m_root->childCount(), 3);
    EXPECT_EQ(childNames(), "[A:0] A B");
}

TEST_F(InstrumentsScene_RootTreeItemTests, RemoveChildren_WithoutDeleting)
{
    // [GIVEN] Three instruments, system markings above A and C
    addPart(u"A");
    addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A B [C:0] C

    // [THEN] Nothing is removed from the score
    EXPECT_CALL(*m_parts, removeParts(_)).Times(0);
    EXPECT_CALL(*m_parts, removeSystemObjects(_)).Times(0);

    // [WHEN] The markings row above C and C are removed from the panel only
    m_root->removeChildren(3, 2, false);

    // [THEN] The rows are gone
    EXPECT_EQ(m_root->childCount(), 3);
    EXPECT_EQ(childNames(), "[A:0] A B");
}

TEST_F(InstrumentsScene_RootTreeItemTests, OnScoreChanged_SharedPartChanged)
{
    // [GIVEN] B and C in a shared-staves group
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    buildTree(false); // S B C

    const PartTreeItem* bItem = qobject_cast<const PartTreeItem*>(m_root->childAtRow(1));
    const PartTreeItem* cItem = qobject_cast<const PartTreeItem*>(m_root->childAtRow(2));
    ASSERT_TRUE(bItem && cItem);

    // [WHEN] C leaves the group on the score, and the changes have no shared part
    toSharedPart(m_score->partById(s->id()))->removeOriginPart(m_score->partById(c->id()));

    ScoreChanges changes;
    changes.changedTypes = { ElementType::PART };
    m_root->onScoreChanged(changes);

    // [THEN] The roles stay
    EXPECT_EQ(bItem->sharedGroupRole(), LayoutPanelItemType::GROUP_MEMBER);
    EXPECT_EQ(cItem->sharedGroupRole(), LayoutPanelItemType::GROUP_LAST_MEMBER);

    // [WHEN] The changes have the shared part
    changes.changedTypes.insert(ElementType::SHARED_PART);
    m_root->onScoreChanged(changes);

    // [THEN] B is the group's last instrument, and C isn't in it
    EXPECT_EQ(bItem->sharedGroupRole(), LayoutPanelItemType::GROUP_LAST_MEMBER);
    EXPECT_EQ(cItem->sharedGroupRole(), LayoutPanelItemType::NOT_IN_GROUP);
}

TEST_F(InstrumentsScene_RootTreeItemTests, ResolveMove_GroupHeader)
{
    // [GIVEN] A, B and C in a shared-staves group, then D
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addPart(u"D");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    buildTree(); // [A:0] A S B C D

    // [THEN] The header moves down past D with its instruments, although the row below it is B
    EXPECT_EQ(rowMove(2, 2, 3), "2 3 5");

    // [THEN] The header moves up past A with its instruments
    EXPECT_EQ(rowMove(2, 2, 1), "2 3 1");
}

TEST_F(InstrumentsScene_RootTreeItemTests, ResolveMove_GroupHeaderWithMarkings)
{
    // [GIVEN] A, B and C in a shared-staves group, system markings above C, then D
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addPart(u"D");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    addSystemObjects(c->staff(0));
    buildTree(); // [A:0] A S B [C:0] C D

    // [THEN] The header moves with its instruments and the markings among them
    EXPECT_EQ(rowMove(2, 2, 6), "2 4 6");
}

TEST_F(InstrumentsScene_RootTreeItemTests, ResolveMove_PastGroup)
{
    // [GIVEN] A, B and C in a shared-staves group, then D
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addPart(u"D");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    buildTree(); // [A:0] A S B C D

    // [THEN] A moving down onto the header or an instrument of the group goes below the whole group
    EXPECT_EQ(rowMove(1, 1, 2), "1 1 4");
    EXPECT_EQ(rowMove(1, 1, 3), "1 1 4");

    // [THEN] D moving up onto an instrument or the header of the group goes above the whole group
    EXPECT_EQ(rowMove(5, 5, 4), "5 1 2");
    EXPECT_EQ(rowMove(5, 5, 2), "5 1 2");
}

TEST_F(InstrumentsScene_RootTreeItemTests, ResolveMove_InsideGroup)
{
    // [GIVEN] A, B and C in a shared-staves group, then D
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addPart(u"D");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    buildTree(); // [A:0] A S B C D

    // [THEN] Instruments of the group swap places
    EXPECT_EQ(rowMove(4, 4, 3), "4 1 3");
    EXPECT_EQ(rowMove(3, 3, 4), "3 1 4");

    // [THEN] The first instrument can't move up out of the group, nor the last one down
    EXPECT_EQ(rowMove(3, 3, 2), "none");
    EXPECT_EQ(rowMove(3, 3, 1), "none");
    EXPECT_EQ(rowMove(4, 4, 5), "none");

    // [THEN] Unless they're dragged
    EXPECT_EQ(rowMove(3, 3, 2, true /*isDrag*/), "3 1 2");
    EXPECT_EQ(rowMove(4, 4, 5, true /*isDrag*/), "4 1 5");
}

TEST_F(InstrumentsScene_RootTreeItemTests, ResolveMove_AcrossGroupEdge)
{
    // [GIVEN] A, B and C in a shared-staves group, then D
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addPart(u"D");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    buildTree(); // [A:0] A S B C D

    // [THEN] Rows with only part of the group don't move
    EXPECT_EQ(rowMove(1, 3, 4), "none"); // A S B
    EXPECT_EQ(rowMove(4, 5, 3), "none"); // C D

    // [THEN] Rows with the whole group do
    EXPECT_EQ(rowMove(1, 4, 5), "1 4 5"); // A S B C
}

TEST_F(InstrumentsScene_RootTreeItemTests, ResolveMove_DragOnlyMember)
{
    // [GIVEN] A, B in a shared-staves group, then C
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    addPart(u"C");
    addToSharedPart(s, b);
    buildTree(); // [A:0] A S B C

    // [THEN] The group's only instrument can't be dragged out
    EXPECT_EQ(rowMove(3, 3, 2, true /*isDrag*/), "none");
    EXPECT_EQ(rowMove(3, 3, 4, true /*isDrag*/), "none");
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
    EXPECT_EQ(rowMove(1, 1, 2), "1 1 2");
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

TEST_F(InstrumentsScene_RootTreeItemTests, IsLastChild_LastInstrumentMovedUp)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    addPart(u"A");
    addPart(u"B");
    addPart(u"C");
    buildTree(); // [A:0] A B C

    // [WHEN] C is moved up by one row
    moveRow(3, 2);

    // [THEN] B is the last child instead of C
    EXPECT_EQ(childNames(), "[A:0] A C B");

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
    m_root->removeChildren(3, 1, false);

    // [THEN] B is the last child
    EXPECT_EQ(childNames(), "[A:0] A B");

    const QList<AbstractLayoutPanelTreeItem*>& items = m_root->childItems();
    for (int i = 0; i < items.size(); ++i) {
        EXPECT_EQ(items.at(i)->isLastChild(), i == items.size() - 1);
    }
}
