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

#include "layoutpaneltestutils.h"

using namespace ::testing;
using namespace mu::instrumentsscene;
using namespace mu::notation;
using namespace mu::engraving;
using namespace muse;

using MarkingsMove = INotationParts::SystemObjectsMove;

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

        m_root = new RootTreeItem(m_masterNotation, m_notation);
    }

    void TearDown() override
    {
        delete m_root;
        delete m_score;
    }

    Part* addPart(const String& name, size_t staffCount = 1)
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

    void appendPartItem(const Part* part, AbstractLayoutPanelTreeItem* parent = nullptr)
    {
        PartTreeItem* item = new PartTreeItem(m_masterNotation, m_notation, m_root);
        item->init(m_score->partById(part->id()));
        (parent ? parent : m_root)->appendChild(item);
    }

    SharedPartTreeItem* appendGroupItem(const Part* sharedPart)
    {
        SharedPartTreeItem* item = new SharedPartTreeItem(m_masterNotation, m_notation, m_root);
        item->init(m_score->partById(sharedPart->id()));
        m_root->appendChild(item);
        return item;
    }

    void appendMarkingsItem(Staff* staff, AbstractLayoutPanelTreeItem* parent = nullptr)
    {
        SystemObjectsLayerTreeItem* item = new SystemObjectsLayerTreeItem(m_masterNotation, m_notation, m_root);
        item->init(staff, {});
        (parent ? parent : m_root)->appendChild(item);
    }

    //! The parts in the given order, none of them in a shared part
    static INotationParts::PartsLayout layout(const std::vector<const Part*>& parts, const std::vector<MarkingsMove>& markings = {})
    {
        INotationParts::PartsLayout result;
        result.parts.reserve(parts.size());

        for (const Part* part : parts) {
            result.parts.push_back({ part->id() });
        }

        result.systemObjects = markings;

        return result;
    }

    static MarkingsMove markingsMove(const Staff* from, const Staff* to)
    {
        return { from->id(), to->id() };
    }

    //! Below the bottom staff
    static MarkingsMove markingsMoveBelow(const Staff* from, const Staff* to)
    {
        return { from->id(), to->id(), true };
    }

    //! Onto their own staff
    static MarkingsMove markingsStay(const Staff* staff)
    {
        return markingsMove(staff, staff);
    }

    //! The rows go before destinationRow, counted before the move
    void moveRows(int row, int count, int destinationRow)
    {
        m_root->moveChildren(row, count, destinationRow);
        m_root->applyChildrenOrderToScore();
    }

    void moveRow(int row, int destinationRow)
    {
        moveRows(row, 1, destinationRow);
    }

    //! E.g. "Markings (Flute)", "Flute", "Winds": a group's rows are in groups()
    Rows topLevelRows() const
    {
        return rowNames(m_root->childItems());
    }

    SharedGroups groups() const
    {
        return groupRows(m_root->childItems());
    }

    MasterScore* m_score = nullptr;
    RootTreeItem* m_root = nullptr;
    std::shared_ptr<NotationPartsMock> m_parts;

private:
    std::shared_ptr<NotationMock> m_notation;
    std::shared_ptr<MasterNotationMock> m_masterNotation;
};
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_InstrumentDown)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendPartItem(oboe);
    appendPartItem(clarinet);

    // [THEN] Flute goes between Oboe and Clarinet
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ oboe, flute, clarinet })));

    // [WHEN] Flute is moved down by one row
    moveRow(1, 3);

    // [THEN] Flute is below Oboe
    EXPECT_EQ(m_root->childCount(), 4);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Oboe", "Flute", "Clarinet" }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_InstrumentPastMarkings)
{
    // [GIVEN] Three instruments, system markings above Flute and Clarinet
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addSystemObjects(clarinet->staff(0));

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendPartItem(oboe);
    appendMarkingsItem(clarinet->staff(0));
    appendPartItem(clarinet);

    // [THEN] The instruments keep their order, and the markings move onto Oboe
    const std::vector<MarkingsMove> markings { markingsMove(clarinet->staff(0), oboe->staff(0)) };
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ flute, oboe, clarinet }, markings)));

    // [WHEN] Oboe is moved down past the markings row above Clarinet
    moveRow(2, 4);

    // [THEN] The markings row is above Oboe, and shows Oboe's staff
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Markings (Oboe)", "Oboe", "Clarinet" }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_LastInstrumentWithTwoStavesPastMarkings)
{
    // [GIVEN] Three instruments, Clarinet with two staves, system markings above Flute and Clarinet
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet", 2);

    addSystemObjects(clarinet->staff(0));

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendPartItem(oboe);
    appendMarkingsItem(clarinet->staff(0));
    appendPartItem(clarinet);

    // [THEN] The markings move below the bottom staff
    EXPECT_CALL(*m_parts, removeItems(_)).Times(0);
    const std::vector<MarkingsMove> markings { markingsMoveBelow(clarinet->staff(0), clarinet->staff(1)) };
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ flute, oboe, clarinet }, markings)));

    // [WHEN] Clarinet is moved up past its markings row
    moveRow(4, 3);

    // [THEN] The markings row is last, and shows Clarinet's bottom staff
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Clarinet", "Markings (Clarinet, staff 2)" }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, ApplyPanelOrderToScore_AfterDrag)
{
    // [GIVEN] Three instruments, system markings above Flute and Oboe
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addSystemObjects(oboe->staff(0));

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendMarkingsItem(oboe->staff(0));
    appendPartItem(oboe);
    appendPartItem(clarinet);

    // [THEN] Clarinet goes before Oboe, and the markings stay on Oboe
    const std::vector<MarkingsMove> markings { markingsStay(oboe->staff(0)) };
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ flute, clarinet, oboe }, markings)));

    // [WHEN] Clarinet is dragged up past Oboe and the markings row above Oboe
    moveRow(4, 2);

    // [THEN] Clarinet is above the markings row and Oboe
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Clarinet", "Markings (Oboe)", "Oboe" }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_TwoInstrumentsUp)
{
    // [GIVEN] Four instruments, system markings only on the top staff
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    const Part* bassoon = addPart(u"Bassoon");

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendPartItem(oboe);
    appendPartItem(clarinet);
    appendPartItem(bassoon);

    // [THEN] Oboe and Clarinet go before Flute
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ oboe, clarinet, flute, bassoon })));

    // [WHEN] Oboe and Clarinet are moved up by one row
    moveRows(2, 2, 1);

    // [THEN] Oboe and Clarinet are above Flute
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Oboe", "Clarinet", "Flute", "Bassoon" }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_TwoInstrumentsDown)
{
    // [GIVEN] Four instruments, system markings only on the top staff
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    const Part* bassoon = addPart(u"Bassoon");

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendPartItem(oboe);
    appendPartItem(clarinet);
    appendPartItem(bassoon);

    // [THEN] Flute and Oboe go between Clarinet and Bassoon
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ clarinet, flute, oboe, bassoon })));

    // [WHEN] Flute and Oboe are moved down by one row
    moveRows(1, 2, 4);

    // [THEN] Flute and Oboe are below Clarinet
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Clarinet", "Flute", "Oboe", "Bassoon" }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_InstrumentToEnd)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendPartItem(oboe);
    appendPartItem(clarinet);

    // [THEN] Oboe goes after Clarinet
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ flute, clarinet, oboe })));

    // [WHEN] Oboe is moved down to the end
    moveRow(2, 4);

    // [THEN] Oboe is last, and the last child instead of Clarinet
    EXPECT_EQ(m_root->childCount(), 4);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Clarinet", "Oboe" }));

    const QList<AbstractLayoutPanelTreeItem*>& items = m_root->childItems();
    for (int i = 0; i < items.size(); ++i) {
        EXPECT_EQ(items.at(i)->isLastChild(), i == items.size() - 1);
    }
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_MarkingsDown)
{
    // [GIVEN] Three instruments, system markings above Flute and Oboe
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addSystemObjects(oboe->staff(0));

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendMarkingsItem(oboe->staff(0));
    appendPartItem(oboe);
    appendPartItem(clarinet);

    // [THEN] The markings move onto Clarinet
    const std::vector<MarkingsMove> markings { markingsMove(oboe->staff(0), clarinet->staff(0)) };
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ flute, oboe, clarinet }, markings)));

    // [WHEN] The markings row above Oboe is moved down past Oboe
    moveRow(2, 4);

    // [THEN] The markings row is above Clarinet, and shows Clarinet's staff
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Markings (Clarinet)", "Clarinet" }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_MarkingsOntoMarkings)
{
    // [GIVEN] Three instruments, system markings above each of them
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addSystemObjects(oboe->staff(0));
    addSystemObjects(clarinet->staff(0));

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendMarkingsItem(oboe->staff(0));
    appendPartItem(oboe);
    appendMarkingsItem(clarinet->staff(0));
    appendPartItem(clarinet);

    // [THEN] Both markings rows ask for Clarinet's staff, and the score replaces Clarinet's markings with Oboe's
    const std::vector<MarkingsMove> markings {
        markingsMove(oboe->staff(0), clarinet->staff(0)),
        markingsStay(clarinet->staff(0)),
    };
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ flute, oboe, clarinet }, markings)));

    // [WHEN] The markings row above Oboe is moved down past Oboe
    moveRow(2, 4);

    // [THEN] Both markings rows show Clarinet's staff until the panel rebuilds its markings rows
    EXPECT_EQ(m_root->childCount(), 6);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Markings (Clarinet)", "Markings (Clarinet)", "Clarinet" }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, ApplyPanelOrderToScore_MarkingsDraggedOntoMarkings)
{
    // [GIVEN] Three instruments, system markings above each of them
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addSystemObjects(oboe->staff(0));
    addSystemObjects(clarinet->staff(0));

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendMarkingsItem(oboe->staff(0));
    appendPartItem(oboe);
    appendMarkingsItem(clarinet->staff(0));
    appendPartItem(clarinet);

    // [THEN] Both markings rows ask for Oboe's staff, and the score replaces Oboe's markings with Clarinet's
    const std::vector<MarkingsMove> markings {
        markingsMove(clarinet->staff(0), oboe->staff(0)),
        markingsStay(oboe->staff(0)),
    };
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ flute, oboe, clarinet }, markings)));

    // [WHEN] The markings row above Clarinet is dragged up onto the markings row above Oboe
    moveRow(4, 2);

    // [THEN] Both markings rows show Oboe's staff until the panel rebuilds its markings rows
    EXPECT_EQ(m_root->childCount(), 6);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Markings (Oboe)", "Markings (Oboe)", "Oboe", "Clarinet" }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_TwoInstrumentsDownPastMarkings)
{
    // [GIVEN] Four instruments, system markings above Flute, Oboe and Bassoon
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    const Part* bassoon = addPart(u"Bassoon");

    addSystemObjects(oboe->staff(0));
    addSystemObjects(bassoon->staff(0));

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendMarkingsItem(oboe->staff(0));
    appendPartItem(oboe);
    appendPartItem(clarinet);
    appendMarkingsItem(bassoon->staff(0));
    appendPartItem(bassoon);

    // [THEN] The instruments keep their order, and the score replaces Oboe's markings with Bassoon's
    const std::vector<MarkingsMove> markings {
        markingsStay(oboe->staff(0)),
        markingsMove(bassoon->staff(0), oboe->staff(0)),
    };
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ flute, oboe, clarinet, bassoon }, markings)));

    // [WHEN] Oboe and Clarinet are moved down past the markings row above Bassoon
    moveRows(3, 2, 6);

    // [THEN] Both markings rows show Oboe's staff until the panel rebuilds its markings rows
    EXPECT_EQ(m_root->childCount(), 7);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Markings (Oboe)", "Markings (Oboe)", "Oboe", "Clarinet", "Bassoon" }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, ApplyPanelOrderToScore_MarkingsDraggedBelowTopMarkings)
{
    // [GIVEN] Three instruments, system markings on the top staff and below the bottom staff
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addSystemObjects(clarinet->staff(0), true);

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendPartItem(oboe);
    appendPartItem(clarinet);
    appendMarkingsItem(clarinet->staff(0));

    // [THEN] Clarinet's markings replace the top staff's
    const std::vector<MarkingsMove> markings { markingsMove(clarinet->staff(0), flute->staff(0)) };
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ flute, oboe, clarinet }, markings)));

    // [WHEN] The markings row below Clarinet is dragged up right below the top markings row
    moveRow(4, 1);

    // [THEN] Both markings rows show Flute's staff until the panel rebuilds its markings rows
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Markings (Flute)", "Flute", "Oboe", "Clarinet" }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_InstrumentPastBottomMarkings)
{
    // [GIVEN] Three instruments, Clarinet with two staves, system markings on the top staff and below the bottom staff
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet", 2);

    addSystemObjects(clarinet->staff(1), true);

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendPartItem(oboe);
    appendPartItem(clarinet);
    appendMarkingsItem(clarinet->staff(1));

    // [THEN] The markings move onto Clarinet's top staff, above it
    const std::vector<MarkingsMove> markings { markingsMove(clarinet->staff(1), clarinet->staff(0)) };
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ flute, oboe, clarinet }, markings)));

    // [WHEN] Clarinet is moved down past the markings row below it
    moveRow(3, 5);

    // [THEN] The markings row is above Clarinet, and shows Clarinet's top staff
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Markings (Clarinet)", "Clarinet" }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_MarkingsOntoSharedPart)
{
    // [GIVEN] An instrument, a shared-staves group and an instrument, system markings above Flute and Clarinet
    const Part* flute = addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* clarinet = addPart(u"Clarinet");

    addSystemObjects(clarinet->staff(0));

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendGroupItem(winds);
    appendMarkingsItem(clarinet->staff(0));
    appendPartItem(clarinet);

    // [THEN] The markings move onto Winds
    const std::vector<MarkingsMove> markings { markingsMove(clarinet->staff(0), winds->staff(0)) };
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ flute, winds, clarinet }, markings)));

    // [WHEN] The markings row above Clarinet is moved up past Winds
    moveRow(3, 2);

    // [THEN] The markings row is above Winds, and shows the group's staff
    EXPECT_EQ(m_root->childCount(), 5);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Markings (Winds)", "Winds", "Clarinet" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", {} } }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, MoveChildren_InstrumentPastSharedPart)
{
    // [GIVEN] An instrument, a shared-staves group and an instrument
    const Part* flute = addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* clarinet = addPart(u"Clarinet");

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendGroupItem(winds);
    appendPartItem(clarinet);

    // [THEN] Clarinet goes before Winds
    EXPECT_CALL(*m_parts, setPartsLayout(layout({ flute, clarinet, winds })));

    // [WHEN] Clarinet is moved up past Winds
    moveRow(3, 2);

    // [THEN] Clarinet is above Winds
    EXPECT_EQ(m_root->childCount(), 4);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Clarinet", "Winds" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", {} } }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, ApplyPanelOrderToScore_GroupMovedWithInstruments)
{
    // [GIVEN] Flute, Oboe in a shared-staves group, then Clarinet
    const Part* flute = addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addToSharedPart(winds, oboe);

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);

    SharedPartTreeItem* windsItem = appendGroupItem(winds);
    appendPartItem(oboe, windsItem);

    appendPartItem(clarinet);

    // [THEN] The group and its instrument go below Clarinet, Oboe still in the group
    INotationParts::PartsLayout expected;
    expected.parts = { { flute->id() }, { clarinet->id() }, { winds->id() }, { oboe->id(), winds->id() } };
    EXPECT_CALL(*m_parts, setPartsLayout(expected));

    // [WHEN] The group is moved down past Clarinet
    moveRow(2, 4);

    // [THEN] The group and its instrument are below Clarinet
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Clarinet", "Winds" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe" } } }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, ApplyPanelOrderToScore_MemberOutOfGroup)
{
    // [GIVEN] Flute, Oboe and Clarinet in a shared-staves group, then Bassoon
    const Part* flute = addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    const Part* bassoon = addPart(u"Bassoon");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);

    SharedPartTreeItem* windsItem = appendGroupItem(winds);
    appendPartItem(oboe, windsItem);
    appendPartItem(clarinet, windsItem);

    appendPartItem(bassoon);

    // [THEN] Clarinet is below Bassoon and leaves the group; Oboe stays in it
    INotationParts::PartsLayout expected;
    expected.parts = { { flute->id() }, { winds->id() }, { oboe->id(), winds->id() }, { bassoon->id() }, { clarinet->id() } };
    EXPECT_CALL(*m_parts, setPartsLayout(expected));

    // [WHEN] Clarinet is dragged out of the group, below Bassoon
    AbstractLayoutPanelTreeItem* group = m_root->childAtRow(2);
    AbstractLayoutPanelTreeItem* clarinetItem = group->childAtRow(1);
    group->removeChildren(1);
    m_root->insertChild(clarinetItem, 4);
    m_root->applyChildrenOrderToScore();

    // [THEN] Clarinet is below Bassoon
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds", "Bassoon", "Clarinet" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe" } } }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, CanRemoveChildren_AllRows)
{
    // [GIVEN] Two instruments
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendPartItem(oboe);

    // [THEN] All instruments can be removed together
    EXPECT_TRUE(m_root->canRemoveChildren({ m_root->childAtRow(1), m_root->childAtRow(2) }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, PartLevelRows_GroupRowsAfterGroup)
{
    // [GIVEN] Flute, Oboe and Clarinet in a shared-staves group, then Bassoon; system markings above Flute and Clarinet
    const Part* flute = addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    const Part* bassoon = addPart(u"Bassoon");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    addSystemObjects(clarinet->staff(0));

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);

    SharedPartTreeItem* windsItem = appendGroupItem(winds);
    appendPartItem(oboe, windsItem);
    appendMarkingsItem(clarinet->staff(0), windsItem);
    appendPartItem(clarinet, windsItem);

    appendPartItem(bassoon);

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
    // [GIVEN] Three instruments, system markings above Flute and Clarinet
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addSystemObjects(clarinet->staff(0));

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendPartItem(oboe);
    appendMarkingsItem(clarinet->staff(0));
    appendPartItem(clarinet);

    // [THEN] Nothing is removed from the score
    EXPECT_CALL(*m_parts, removeItems(_)).Times(0);

    // [WHEN] The markings row above Clarinet and Clarinet are removed from the panel only
    m_root->removeChildren(3, 2);

    // [THEN] The rows are gone
    EXPECT_EQ(m_root->childCount(), 3);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe" }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, ResolveMove_GroupIsOneRow)
{
    // [GIVEN] Flute, Oboe and Clarinet in a shared-staves group, then Bassoon
    const Part* flute = addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    const Part* bassoon = addPart(u"Bassoon");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);

    SharedPartTreeItem* windsItem = appendGroupItem(winds);
    appendPartItem(oboe, windsItem);
    appendPartItem(clarinet, windsItem);

    appendPartItem(bassoon);

    // [THEN] The header moves past Bassoon or Flute in one step, with its instruments
    EXPECT_EQ(m_root->resolveMove(2, 2, 3), (RowMove { 2, 1, 4 }));
    EXPECT_EQ(m_root->resolveMove(2, 2, 1), (RowMove { 2, 1, 1 }));

    // [THEN] Flute and Bassoon move past the whole group in one step
    EXPECT_EQ(m_root->resolveMove(1, 1, 2), (RowMove { 1, 1, 3 }));
    EXPECT_EQ(m_root->resolveMove(3, 3, 2), (RowMove { 3, 1, 2 }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, ResolveMove_Ends)
{
    // [GIVEN] Two instruments, system markings above Flute
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendPartItem(oboe);

    // [THEN] Nothing moves above the first markings row, nor below the last row, nor onto itself
    EXPECT_FALSE(m_root->resolveMove(1, 1, 0));
    EXPECT_FALSE(m_root->resolveMove(2, 2, 3));
    EXPECT_FALSE(m_root->resolveMove(1, 1, 1));

    // [THEN] The first markings row doesn't move
    EXPECT_FALSE(m_root->resolveMove(0, 0, 1));

    // [THEN] The instruments swap places
    EXPECT_EQ(m_root->resolveMove(1, 1, 2), (RowMove { 1, 1, 3 }));
    EXPECT_EQ(m_root->resolveMove(2, 2, 1), (RowMove { 2, 1, 1 }));
}

TEST_F(InstrumentsScene_RootTreeItemTests, IsLastChild_AfterAppend)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    // [WHEN] The rows are appended one by one
    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendPartItem(oboe);
    appendPartItem(clarinet);

    // [THEN] Only Clarinet is the last child
    const QList<AbstractLayoutPanelTreeItem*>& items = m_root->childItems();
    for (int i = 0; i < items.size(); ++i) {
        EXPECT_EQ(items.at(i)->isLastChild(), i == items.size() - 1);
    }
}

TEST_F(InstrumentsScene_RootTreeItemTests, IsLastChild_LastInstrumentRemoved)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    appendMarkingsItem(flute->staff(0));
    appendPartItem(flute);
    appendPartItem(oboe);
    appendPartItem(clarinet);

    // [WHEN] Clarinet is removed from the panel only
    m_root->removeChildren(3, 1);

    // [THEN] Oboe is the last child
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe" }));

    const QList<AbstractLayoutPanelTreeItem*>& items = m_root->childItems();
    for (int i = 0; i < items.size(); ++i) {
        EXPECT_EQ(items.at(i)->isLastChild(), i == items.size() - 1);
    }
}
