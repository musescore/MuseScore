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

#include <algorithm>

#include <QCoreApplication>
#include <QItemSelectionModel>

#include "async/changednotify.h"
#include "async/notifylist.h"
#include "async/processevents.h"
#include "async/promise.h"

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/part.h"
#include "engraving/dom/sharedpart.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/text.h"
#include "engraving/editing/editstavesharing.h"

#include "instrumentsscene/instrumentscommands.h"
#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/layoutpaneltreemodel.h"
#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/parttreeitem.h"
#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/sharedparttreeitem.h"
#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/systemobjectslayertreeitem.h"

#include "interactive/tests/mocks/interactivemock.h"
#include "notation/tests/mocks/excerptnotationmock.h"
#include "notation/tests/mocks/masternotationmock.h"
#include "notation/tests/mocks/notationelementsmock.h"
#include "notation/tests/mocks/notationinteractionmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationpartsmock.h"
#include "notation/tests/mocks/notationselectionmock.h"
#include "notation/tests/mocks/notationstylemock.h"
#include "notation/tests/mocks/notationundostackmock.h"
#include "project/tests/mocks/projectsessionmock.h"
#include "rcommand/tests/mocks/commanddispatchermock.h"
#include "shortcuts_v2/tests/mocks/commandshortcutsregistermock.h"
#include "ui/tests/mocks/navigationmocks.h"

using namespace ::testing;
using namespace mu::instrumentsscene;
using namespace mu::notation;
using namespace mu::engraving;
using namespace muse;

using ItemType = LayoutPanelItemType::ItemType;
using ItemTypes = std::vector<ItemType>;
using ItemsRemoval = INotationParts::ItemsRemoval;

namespace mu::instrumentsscene {
class InstrumentsScene_LayoutPanelTreeModelTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_score = compat::ScoreAccess::createMasterScore(nullptr);

        m_session = std::make_shared<NiceMock<mu::project::ProjectSessionMock> >();
        m_masterNotation = std::make_shared<NiceMock<MasterNotationMock> >();
        m_notation = std::make_shared<NiceMock<NotationMock> >();
        m_parts = std::make_shared<NiceMock<NotationPartsMock> >();
        m_masterParts = std::make_shared<NiceMock<NotationPartsMock> >();
        m_interaction = std::make_shared<NiceMock<NotationInteractionMock> >();
        m_selection = std::make_shared<NiceMock<NotationSelectionMock> >();
        m_undoStack = std::make_shared<NiceMock<NotationUndoStackMock> >();
        m_style = std::make_shared<NiceMock<NotationStyleMock> >();
        m_elements = std::make_shared<NiceMock<NotationElementsMock> >();
        m_interactive = std::make_shared<NiceMock<InteractiveMock> >();
        m_dispatcher = std::make_shared<NiceMock<muse::rcommand::CommandDispatcherMock> >();
        m_shortcuts = std::make_shared<NiceMock<muse::shortcuts::CommandShortcutsRegisterMock> >();
        m_navigation = std::make_shared<NiceMock<muse::ui::NavigationControllerMock> >();

        ON_CALL(*m_session, masterNotation()).WillByDefault(Return(m_masterNotation));
        ON_CALL(*m_session, masterNotationChanged()).WillByDefault(Return(m_masterNotationChanged));
        ON_CALL(*m_session, currentNotation()).WillByDefault(Return(m_notation));
        ON_CALL(*m_session, currentNotationChanged()).WillByDefault(Return(m_currentNotationChanged));

        ON_CALL(*m_masterNotation, notation()).WillByDefault(Return(m_notation));
        ON_CALL(*m_masterNotation, parts()).WillByDefault(Return(m_masterParts));
        ON_CALL(*m_masterNotation, excerpts()).WillByDefault(ReturnRef(m_excerpts));

        ON_CALL(*m_notation, isMaster()).WillByDefault(Return(true));
        ON_CALL(*m_notation, name()).WillByDefault(Return(muse::String(u"Score")));
        ON_CALL(*m_notation, parts()).WillByDefault(Return(m_parts));
        ON_CALL(*m_notation, interaction()).WillByDefault(Return(m_interaction));
        ON_CALL(*m_notation, undoStack()).WillByDefault(Return(m_undoStack));
        ON_CALL(*m_notation, style()).WillByDefault(Return(m_style));
        ON_CALL(*m_notation, elements()).WillByDefault(Return(m_elements));

        ON_CALL(*m_elements, msScore()).WillByDefault(Return(m_score));

        ON_CALL(*m_interaction, selection()).WillByDefault(Return(m_selection));
        ON_CALL(*m_interaction, selectionChanged()).WillByDefault(Return(m_selectionChanged));
        ON_CALL(*m_selection, elements()).WillByDefault(ReturnRef(m_selectedElements));

        ON_CALL(*m_undoStack, changesChannel()).WillByDefault(Return(m_scoreChanges));

        ON_CALL(*m_style, styleValue(_)).WillByDefault(Invoke([this](const StyleId& styleId) -> const PropertyValue& {
            return m_score->style().styleV(styleId);
        }));
        ON_CALL(*m_style, setStyleValue(_, _)).WillByDefault(Invoke([this](const StyleId& styleId, const PropertyValue& value) {
            m_score->style().set(styleId, value);
        }));

        setUpScoreParts(*m_parts);
        setUpScoreParts(*m_masterParts);

        ON_CALL(*m_parts, systemObjectStaves()).WillByDefault(ReturnRef(m_systemObjectStaves));
        ON_CALL(*m_parts, systemObjectStavesChanged()).WillByDefault(Return(m_systemObjectStavesChanged));
        ON_CALL(*m_parts, sharedPartsChanged()).WillByDefault(Return(m_sharedPartsChanged));

        ON_CALL(*m_shortcuts, shortcutsChanged()).WillByDefault(Return(m_shortcutsChanged));
    }

    void TearDown() override
    {
        delete m_model;

        for (EngravingItem* item : m_textElements) {
            delete item;
        }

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

    void addSystemObjects(Staff* staff, bool belowBottomStaff = false)
    {
        m_score->addSystemObjectStaff(staff);
        if (belowBottomStaff) {
            m_score->style().set(Sid::systemObjectsBelowBottomStaff, true);
        }

        syncSystemObjectStaves();
    }

    void removeSystemObjects(Staff* staff)
    {
        m_score->removeSystemObjectStaff(staff);
        syncSystemObjectStaves();
    }

    //! A text on the staff, or without a staff for nullptr
    EngravingItem* addTextElement(const Staff* staff)
    {
        Text* text = Factory::createText(m_score->dummy(), TextStyleType::DEFAULT, false);
        text->setTrack(staff ? staff->idx() * VOICES : muse::nidx);
        m_textElements.push_back(text);

        return text;
    }

    void addExcerpt()
    {
        m_excerpts.push_back(std::make_shared<NiceMock<ExcerptNotationMock> >());
    }

    //! The panel shows a part score with these instruments, in this order
    void showPartScore(const std::vector<const Part*>& parts)
    {
        auto contains = [parts](const ID& partId) {
            return std::any_of(parts.begin(), parts.end(), [&partId](const Part* part) {
                return part->id() == partId;
            });
        };

        ON_CALL(*m_notation, isMaster()).WillByDefault(Return(false));

        ON_CALL(*m_parts, partList()).WillByDefault(Invoke([this, parts]() {
            return async::NotifyList<const Part*>(parts, m_partsNotifier.notify());
        }));

        ON_CALL(*m_parts, part(_)).WillByDefault(Invoke([this, contains](const ID& partId) -> const Part* {
            return contains(partId) ? m_score->partById(partId) : nullptr;
        }));

        ON_CALL(*m_parts, partExists(_)).WillByDefault(Invoke(contains));
    }

    //! Keyboard focus on the control at the index of the "Section" section's "Panel" panel
    void focusNavigationControl(const muse::ui::INavigation::Index& index)
    {
        m_focusedControlIndex = index;

        ON_CALL(m_navigationSection, name()).WillByDefault(Return(QString("Section")));
        ON_CALL(m_navigationPanel, name()).WillByDefault(Return(QString("Panel")));
        ON_CALL(m_navigationPanel, section()).WillByDefault(Return(&m_navigationSection));
        ON_CALL(m_navigationControl, panel()).WillByDefault(Return(&m_navigationPanel));
        ON_CALL(m_navigationControl, index()).WillByDefault(ReturnRef(m_focusedControlIndex));
        ON_CALL(*m_navigation, activeControl()).WillByDefault(Return(&m_navigationControl));
    }

    //! Same as QML: classBegin() runs init(), which loads the current notation
    void createModel()
    {
        syncSystemObjectStaves();

        m_model = new LayoutPanelTreeModel();
        m_model->context.set(m_session);
        m_model->interactive.set(m_interactive);
        m_model->commandDispatcher.set(m_dispatcher);
        m_model->commandShortcutsRegister.set(m_shortcuts);
        m_model->navigationController.set(m_navigation);

        static_cast<QQmlParserStatus*>(m_model)->classBegin();
    }

    QModelIndex row(int r) const
    {
        return m_model->index(r, 0, QModelIndex());
    }

    QModelIndex childRow(int parentRow, int r) const
    {
        return childRow(row(parentRow), r);
    }

    QModelIndex childRow(const QModelIndex& parentIndex, int r) const
    {
        return m_model->index(r, 0, parentIndex);
    }

    AbstractLayoutPanelTreeItem* itemAt(const QModelIndex& index) const
    {
        const int itemRole = m_model->roleNames().key("item");
        return m_model->data(index, itemRole).value<AbstractLayoutPanelTreeItem*>();
    }

    AbstractLayoutPanelTreeItem* item(int r) const
    {
        return itemAt(row(r));
    }

    SharedPartTreeItem* sharedPartItem(int r) const
    {
        return qobject_cast<SharedPartTreeItem*>(item(r));
    }

    AbstractLayoutPanelTreeItem* childItem(int parentRow, int r) const
    {
        return itemAt(childRow(parentRow, r));
    }

    int rowCount() const
    {
        return m_model->rowCount(QModelIndex());
    }

    //! Same as the dragged card entering a row, once the panel handles it
    void dragEnter(const QModelIndex& index, LayoutPanelItemType::DropPosition position)
    {
        m_model->dragEnter(index, position);
        QCoreApplication::processEvents();
    }

    //! Same as the dragged card leaving a row, once the panel handles it
    void dragLeave(const QModelIndex& index)
    {
        m_model->dragLeave(index);
        QCoreApplication::processEvents();
    }

    //! Same as Shift/Ctrl+click in the panel
    void selectRows(const QModelIndexList& indexes)
    {
        QItemSelection selection;
        selection.reserve(indexes.size());

        for (const QModelIndex& index : indexes) {
            selection.select(index, index);
        }

        m_model->findChild<QItemSelectionModel*>()->select(selection, QItemSelectionModel::ClearAndSelect);
    }

    static async::Promise<IInteractive::Result> dialogResult(IInteractive::Button button)
    {
        return async::make_promise<IInteractive::Result>([button](auto resolve) {
            return resolve(IInteractive::Result(static_cast<int>(button)));
        });
    }

    template<typename Signal>
    std::shared_ptr<int> countEmits(Signal signal)
    {
        std::shared_ptr<int> count = std::make_shared<int>(0);
        QObject::connect(m_model, signal, m_model, [count]() {
            ++(*count);
        });

        return count;
    }

    //! The titles in the selected rows' right-click menu
    QStringList rowContextMenuTitles() const
    {
        QStringList titles;
        for (const QVariant& menuItem : m_model->rowContextMenuItems()) {
            titles << menuItem.toMap().value("title").toString();
        }

        return titles;
    }

    //! The ids in the right-click menu's "Move to shared stave group" submenu
    QStringList moveToGroupMenuIds() const
    {
        QStringList ids;
        for (const QVariant& subitem : moveToGroupSubmenu()) {
            const QString id = subitem.toMap().value("id").toString();
            if (id.startsWith(QString("move-to-group:"))) {
                ids << id;
            }
        }

        return ids;
    }

    //! The titles in the "Move to shared stave group" submenu; an empty one is a separator
    QStringList moveToGroupMenuTitles() const
    {
        QStringList titles;
        for (const QVariant& subitem : moveToGroupSubmenu()) {
            titles << subitem.toMap().value("title").toString();
        }

        return titles;
    }

    QVariantList moveToGroupSubmenu() const
    {
        for (const QVariant& menuItem : m_model->rowContextMenuItems()) {
            const QVariantMap item = menuItem.toMap();
            if (item.contains("subitems")) {
                return item.value("subitems").toList();
            }
        }

        return {};
    }

    static QString moveToGroupMenuId(const Part* sharedPart)
    {
        return QString("move-to-group:") + sharedPart->id().toQString();
    }

    //! E.g. "[A:0] A S(B [C:0] C) D": instrument titles, "[instrument:staff index]" for system markings rows,
    //! and a group's rows in brackets
    std::string rowNames() const
    {
        return rowNames(QModelIndex()).toStdString();
    }

    String rowNames(const QModelIndex& parentIndex) const
    {
        const int count = m_model->rowCount(parentIndex);

        StringList names;
        names.reserve(count);

        for (int r = 0; r < count; ++r) {
            const QModelIndex index = m_model->index(r, 0, parentIndex);
            const AbstractLayoutPanelTreeItem* rowItem = itemAt(index);
            if (rowItem->type() == LayoutPanelItemType::SYSTEM_OBJECTS_LAYER) {
                const Staff* staff = static_cast<const SystemObjectsLayerTreeItem*>(rowItem)->staff();
                names << u"[" + staff->part()->partName() + u":" + String::number(staff->rstaff()) + u"]";
            } else if (rowItem->type() == LayoutPanelItemType::SHARED_PART && !rowItem->isEmpty()) {
                names << String::fromQString(rowItem->title()) + u"(" + rowNames(index) + u")";
            } else {
                names << String::fromQString(rowItem->title());
            }
        }

        return names.join(u" ");
    }

    ItemTypes childTypes(int parentRow) const
    {
        return childTypes(item(parentRow));
    }

    static ItemTypes childTypes(const AbstractLayoutPanelTreeItem* parent)
    {
        const QList<AbstractLayoutPanelTreeItem*>& children = parent->childItems();

        ItemTypes types;
        types.reserve(children.size());

        for (const AbstractLayoutPanelTreeItem* child : children) {
            types.push_back(child->type());
        }

        return types;
    }

    MasterScore* m_score = nullptr;
    LayoutPanelTreeModel* m_model = nullptr;

    //! The parts of the score the panel shows, and of the main score
    std::shared_ptr<NotationPartsMock> m_parts;
    std::shared_ptr<NotationPartsMock> m_masterParts;

    std::shared_ptr<mu::project::ProjectSessionMock> m_session;
    std::shared_ptr<MasterNotationMock> m_masterNotation;
    std::shared_ptr<NotationMock> m_notation;
    std::shared_ptr<NotationInteractionMock> m_interaction;
    std::shared_ptr<NotationSelectionMock> m_selection;
    std::shared_ptr<NotationUndoStackMock> m_undoStack;
    std::shared_ptr<NotationStyleMock> m_style;
    std::shared_ptr<NotationElementsMock> m_elements;
    std::shared_ptr<InteractiveMock> m_interactive;
    std::shared_ptr<muse::rcommand::CommandDispatcherMock> m_dispatcher;
    std::shared_ptr<muse::shortcuts::CommandShortcutsRegisterMock> m_shortcuts;
    std::shared_ptr<muse::ui::NavigationControllerMock> m_navigation;
    NiceMock<muse::ui::NavigationSectionMock> m_navigationSection;
    NiceMock<muse::ui::NavigationPanelMock> m_navigationPanel;
    NiceMock<muse::ui::NavigationControlMock> m_navigationControl;
    muse::ui::INavigation::Index m_focusedControlIndex;

    async::ChangedNotifier<const Part*> m_partsNotifier;
    std::map<ID, async::ChangedNotifier<const Staff*> > m_staffNotifiers;

    async::Notification m_masterNotationChanged;
    async::Notification m_currentNotationChanged;
    async::Notification m_selectionChanged;
    async::Notification m_systemObjectStavesChanged;
    async::Notification m_sharedPartsChanged;
    async::Notification m_shortcutsChanged;
    async::Channel<ScoreChanges> m_scoreChanges;

    std::vector<EngravingItem*> m_selectedElements;
    std::vector<Staff*> m_systemObjectStaves;
    ExcerptNotationList m_excerpts;
    Excerpt m_excerpt;

private:
    void setUpScoreParts(NotationPartsMock& parts)
    {
        ON_CALL(parts, partList()).WillByDefault(Invoke([this]() {
            const std::vector<const Part*> list(m_score->parts().begin(), m_score->parts().end());
            return async::NotifyList<const Part*>(list, m_partsNotifier.notify());
        }));

        ON_CALL(parts, staffList(_)).WillByDefault(Invoke([this](const ID& partId) {
            std::vector<const Staff*> staves;
            if (const Part* part = m_score->partById(partId)) {
                staves.assign(part->staves().begin(), part->staves().end());
            }

            return async::NotifyList<const Staff*>(staves, m_staffNotifiers[partId].notify());
        }));

        ON_CALL(parts, part(_)).WillByDefault(Invoke([this](const ID& partId) {
            return m_score->partById(partId);
        }));

        ON_CALL(parts, partExists(_)).WillByDefault(Invoke([this](const ID& partId) {
            return m_score->partById(partId) != nullptr;
        }));

        ON_CALL(parts, staff(_)).WillByDefault(Invoke([this](const ID& staffId) {
            return m_score->staffById(staffId);
        }));

        ON_CALL(parts, canShareStaves(_)).WillByDefault(Invoke([](const Part* part) {
            return EditStaveSharing::canShareStaves(part);
        }));
    }

    void syncSystemObjectStaves()
    {
        m_systemObjectStaves = m_score->systemObjectStavesWithTopStaff();
    }

    std::vector<EngravingItem*> m_textElements;
};
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_BuildsRowsInScoreOrder)
{
    // [GIVEN] A with two staves and B, system markings above A and B
    const Part* a = addPart(u"A", 2);
    const Part* b = addPart(u"B");
    addSystemObjects(b->staff(0));

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] Each instrument has a markings row above it
    EXPECT_EQ(rowNames(), "[A:0] A [B:0] B");

    // [THEN] An instrument row has its staves, then the "add staff" row
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(childItem(1, 0)->id(), a->staff(0)->id());
    EXPECT_EQ(childItem(1, 1)->id(), a->staff(1)->id());
    EXPECT_FALSE(m_model->isEmpty());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_MarkingsBelowBottomStaff)
{
    // [GIVEN] A, and B with two staves, system markings on the top staff and below the bottom staff
    addPart(u"A");
    const Part* b = addPart(u"B", 2);
    addSystemObjects(b->staff(1), true);

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] The markings row is below B
    EXPECT_EQ(rowNames(), "[A:0] A B [B:1]");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_SharedPart)
{
    // [GIVEN] An instrument and a shared-staves group
    addPart(u"A");
    const Part* s = addSharedPart(u"S");

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] The group has its own row, without staff rows
    ASSERT_EQ(rowCount(), 3);
    EXPECT_EQ(item(2)->type(), ItemType::SHARED_PART);
    EXPECT_EQ(item(2)->id(), s->id());
    EXPECT_TRUE(item(2)->isEmpty());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_EndsActiveDrag)
{
    // [GIVEN] An instrument being dragged
    addPart(u"A");
    addPart(u"B");
    createModel(); // [A:0] A B
    m_model->startActiveDrag(row(1));

    // [WHEN] The panel reloads
    m_partsNotifier.changed();

    // [THEN] Nothing is dragged any more
    EXPECT_EQ(m_model->draggedItem(), nullptr);

    // [THEN] Ending the drag sends nothing to the score
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);
    m_model->endActiveDrag();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_GroupedInstrumentWithoutAddStaffRow)
{
    // [GIVEN] A, and B in a shared-staves group
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    addToSharedPart(s, b);

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] A has the "add staff" row, B only its staff
    ASSERT_EQ(rowCount(), 3);
    EXPECT_EQ(item(2)->type(), ItemType::SHARED_PART);
    EXPECT_EQ(childItem(2, 0)->id(), b->id());
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(childTypes(childItem(2, 0)), (ItemTypes { ItemType::STAFF }));

    // [THEN] B's staff is the last child
    EXPECT_TRUE(childItem(2, 0)->childAtRow(0)->isLastChild());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SharedPartsChanged_AddStaffRowFollowsGroup)
{
    // [GIVEN] A, and B in a shared-staves group
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    addToSharedPart(s, b);
    createModel(); // [A:0] A S(B)

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] B leaves the group on the score
    toSharedPart(m_score->partById(s->id()))->removeOriginPart(m_score->partById(b->id()));
    m_sharedPartsChanged.notify();

    // [THEN] B moves out of the group and gets the "add staff" row, without reloading the panel
    EXPECT_EQ(rowNames(), "[A:0] A S B");
    EXPECT_EQ(childTypes(3), (ItemTypes { ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(*resets, 0);

    // [WHEN] B joins the group again
    addToSharedPart(s, b);
    m_sharedPartsChanged.notify();

    // [THEN] B is back in the group, and the row goes again
    EXPECT_EQ(rowNames(), "[A:0] A S(B)");
    EXPECT_EQ(childTypes(childItem(2, 0)), (ItemTypes { ItemType::STAFF }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SharedPartsChanged_FirstMemberLeaves_OthersStay)
{
    // [GIVEN] A, and B and C in a shared-staves group
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");

    addToSharedPart(s, b);
    addToSharedPart(s, c);

    createModel(); // [A:0] A S(B C)

    // [WHEN] B leaves the group on the score
    toSharedPart(m_score->partById(s->id()))->removeOriginPart(m_score->partById(b->id()));
    m_sharedPartsChanged.notify();

    // [THEN] B moves out after the group, C stays in it
    EXPECT_EQ(rowNames(), "[A:0] A S(C) B");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_MarkingsInsideSharedGroup)
{
    // [GIVEN] A, and B and C in a shared-staves group, system markings above C
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    addSystemObjects(c->staff(0));

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] The markings row sits inside the group
    EXPECT_EQ(rowNames(), "[A:0] A S(B [C:0] C)");

    // [THEN] B and C both belong to the group, C as its last row
    const PartTreeItem* bItem = qobject_cast<const PartTreeItem*>(childItem(2, 0));
    const PartTreeItem* cItem = qobject_cast<const PartTreeItem*>(childItem(2, 2));
    ASSERT_TRUE(bItem && cItem);

    EXPECT_EQ(bItem->sharedGroupHeader(), item(2));
    EXPECT_EQ(cItem->sharedGroupHeader(), item(2));
    EXPECT_TRUE(cItem->isLastChild());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_PartScore)
{
    // [GIVEN] A part score with C, then A, and no B; system markings above B
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(b->staff(0));
    showPartScore({ c, a });

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] The instruments follow the part score's order, B is hidden, and there are no markings rows
    EXPECT_EQ(rowNames(), "C A");
    EXPECT_TRUE(m_model->hasHiddenOtherInstruments());
    EXPECT_FALSE(m_model->isMasterScore());
    EXPECT_FALSE(m_model->isAddingSystemMarkingsAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_PartScoreWithoutSharedStaves)
{
    // [GIVEN] A part score with A and B; in the main score, B is combined onto shared staves
    const Part* a = addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    addToSharedPart(s, b);
    m_score->style().set(Sid::enableStaveSharing, true);
    showPartScore({ a, b });

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] There's no group row, and nothing is hidden
    EXPECT_EQ(rowNames(), "A B");
    EXPECT_FALSE(m_model->hasHiddenOtherInstruments());

    // [THEN] B isn't in a group
    const PartTreeItem* bItem = qobject_cast<const PartTreeItem*>(item(1));
    ASSERT_TRUE(bItem);
    EXPECT_EQ(bItem->sharedGroupHeader(), nullptr);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, ShowOtherInstruments)
{
    // [GIVEN] A part score with C, then A, and no B
    const Part* a = addPart(u"A");
    addPart(u"B");
    const Part* c = addPart(u"C");
    showPartScore({ c, a });
    createModel(); // C A

    std::shared_ptr<int> hiddenChanges = countEmits(&LayoutPanelTreeModel::hasHiddenOtherInstrumentsChanged);

    // [WHEN] The other instruments are shown
    m_model->showOtherInstruments();

    // [THEN] B is listed last
    EXPECT_EQ(rowNames(), "C A B");
    EXPECT_FALSE(m_model->hasHiddenOtherInstruments());
    EXPECT_EQ(*hiddenChanges, 1);

    // [THEN] B can't get a staff
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(childTypes(2), (ItemTypes { ItemType::STAFF }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, ShowOtherInstruments_KeptOnReload)
{
    // [GIVEN] A part score with A, and no B; B is shown
    const Part* a = addPart(u"A");
    addPart(u"B");
    showPartScore({ a });
    createModel();
    m_model->showOtherInstruments(); // A B

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] The part score's instruments change
    m_partsNotifier.changed();

    // [THEN] The panel reloads, and B stays listed
    EXPECT_EQ(*resets, 1);
    EXPECT_EQ(rowNames(), "A B");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, ShowOtherInstruments_ResetOnNotationChanged)
{
    // [GIVEN] A part score with A, and no B; B is shown
    const Part* a = addPart(u"A");
    addPart(u"B");
    showPartScore({ a });
    createModel();
    m_model->showOtherInstruments(); // A B

    // [WHEN] Another score becomes current
    m_currentNotationChanged.notify();

    // [THEN] B is hidden again
    EXPECT_EQ(rowNames(), "A");
    EXPECT_TRUE(m_model->hasHiddenOtherInstruments());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_ReadsScoreSettings)
{
    // [GIVEN] A score with stave sharing on and empty staves hidden
    addPart(u"A");
    m_score->style().set(Sid::enableStaveSharing, true);
    m_score->style().set(Sid::hideEmptyStaves, true);

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] The panel shows the score's name and settings
    EXPECT_EQ(m_model->scoreName(), QString("Score"));
    EXPECT_TRUE(m_model->isMasterScore());
    EXPECT_TRUE(m_model->isAddingAvailable());
    EXPECT_TRUE(m_model->isStaveSharingEnabled());
    EXPECT_TRUE(m_model->isHideEmptyStavesEnabled());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Index_ParentAndData)
{
    // [GIVEN] An instrument with one staff
    addPart(u"A");
    createModel(); // [A:0] A

    const QModelIndex partIndex = row(1);
    const QModelIndex staffIndex = childRow(1, 0);

    // [THEN] A staff row's parent is its instrument row, and instrument rows have no parent
    EXPECT_EQ(m_model->parent(staffIndex), partIndex);
    EXPECT_FALSE(m_model->parent(partIndex).isValid());
    EXPECT_EQ(m_model->rowCount(partIndex), 2);
    EXPECT_EQ(m_model->columnCount(QModelIndex()), 1);

    // [THEN] There are no rows past the end
    EXPECT_FALSE(m_model->index(2, 0, QModelIndex()).isValid());
    EXPECT_FALSE(m_model->index(2, 0, partIndex).isValid());

    // [THEN] Only the "item" role gives the row's item
    const int itemRole = m_model->roleNames().key("item");
    EXPECT_EQ(m_model->data(staffIndex, itemRole).value<AbstractLayoutPanelTreeItem*>(), item(1)->childAtRow(0));
    EXPECT_FALSE(m_model->data(staffIndex, Qt::DisplayRole).isValid());
    EXPECT_FALSE(m_model->data(QModelIndex(), itemRole).isValid());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsMovingUpAndDownAvailable_Instruments)
{
    // [GIVEN] Three instruments
    addPart(u"A");
    addPart(u"B");
    addPart(u"C");
    createModel(); // [A:0] A B C

    std::shared_ptr<int> downChanges = countEmits(&LayoutPanelTreeModel::isMovingDownAvailableChanged);

    // [WHEN] A is selected
    m_model->selectRow(row(1));

    // [THEN] It can only move down, since the top markings row stays first
    EXPECT_FALSE(m_model->isMovingUpAvailable());
    EXPECT_TRUE(m_model->isMovingDownAvailable());

    // [WHEN] B is selected
    m_model->selectRow(row(2));

    // [THEN] It can move both ways
    EXPECT_TRUE(m_model->isMovingUpAvailable());
    EXPECT_TRUE(m_model->isMovingDownAvailable());

    // [WHEN] C is selected
    m_model->selectRow(row(3));

    // [THEN] It can only move up
    EXPECT_TRUE(m_model->isMovingUpAvailable());
    EXPECT_FALSE(m_model->isMovingDownAvailable());

    // [THEN] "Move down" changed only twice
    EXPECT_EQ(*downChanges, 2);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsMovingUpAndDownAvailable_Staves)
{
    // [GIVEN] An instrument with three staves
    addPart(u"A", 3);
    createModel(); // [A:0] A

    // [WHEN] The first staff is selected
    m_model->selectRow(childRow(1, 0));

    // [THEN] It can only move down
    EXPECT_FALSE(m_model->isMovingUpAvailable());
    EXPECT_TRUE(m_model->isMovingDownAvailable());

    // [WHEN] The last staff is selected
    m_model->selectRow(childRow(1, 2));

    // [THEN] It can't move below the "add staff" row
    EXPECT_TRUE(m_model->isMovingUpAvailable());
    EXPECT_FALSE(m_model->isMovingDownAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsMovingUpAndDownAvailable_AdjacentInstruments)
{
    // [GIVEN] Three instruments
    addPart(u"A");
    addPart(u"B");
    addPart(u"C");
    createModel(); // [A:0] A B C

    // [WHEN] B and C are selected
    selectRows({ row(2), row(3) });

    // [THEN] They can only move up
    EXPECT_TRUE(m_model->isMovingUpAvailable());
    EXPECT_FALSE(m_model->isMovingDownAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsMovingUpAndDownAvailable_MarkingsAndInstrument)
{
    // [GIVEN] Three instruments, system markings above A and B
    addPart(u"A");
    const Part* b = addPart(u"B");
    addPart(u"C");
    addSystemObjects(b->staff(0));
    createModel(); // [A:0] A [B:0] B C

    // [WHEN] The markings row above B and B are selected
    selectRows({ row(2), row(3) });

    // [THEN] Rows of different kinds can't move together
    EXPECT_FALSE(m_model->isMovingUpAvailable());
    EXPECT_FALSE(m_model->isMovingDownAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsMovingUpAndDownAvailable_InstrumentBetween)
{
    // [GIVEN] Four instruments
    addPart(u"A");
    addPart(u"B");
    addPart(u"C");
    addPart(u"D");
    createModel(); // [A:0] A B C D

    // [THEN] Nothing is sent to the score
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] B and D are selected
    selectRows({ row(2), row(4) });

    // [THEN] They can't move, as C between them would move too
    EXPECT_FALSE(m_model->isMovingUpAvailable());
    EXPECT_FALSE(m_model->isMovingDownAvailable());

    // [WHEN] They are moved up
    m_model->moveSelectedRowsUp();

    // [THEN] Nothing moves
    EXPECT_EQ(rowNames(), "[A:0] A B C D");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsMovingUpAndDownAvailable_MarkingsBetween)
{
    // [GIVEN] Three instruments, system markings above A and C
    addPart(u"A");
    addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(c->staff(0));
    createModel(); // [A:0] A B [C:0] C

    // [WHEN] B and C are selected
    selectRows({ row(2), row(4) });

    // [THEN] They can move up, with the markings row between them
    EXPECT_TRUE(m_model->isMovingUpAvailable());
    EXPECT_FALSE(m_model->isMovingDownAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsRemovingAvailable_RootRows)
{
    // [GIVEN] Two instruments, system markings above A and B
    addPart(u"A");
    const Part* b = addPart(u"B");
    addSystemObjects(b->staff(0));
    createModel(); // [A:0] A [B:0] B

    // [THEN] Nothing selected, nothing to remove
    EXPECT_FALSE(m_model->isRemovingAvailable());

    // [THEN] The top markings row can't be removed
    m_model->selectRow(row(0));
    EXPECT_FALSE(m_model->isRemovingAvailable());

    // [THEN] Other markings rows can
    m_model->selectRow(row(2));
    EXPECT_TRUE(m_model->isRemovingAvailable());

    // [THEN] All instruments can be removed together
    selectRows({ row(1), row(3) });
    EXPECT_TRUE(m_model->isRemovingAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsRemovingAvailable_Staves)
{
    // [GIVEN] A with two staves, and B with one
    addPart(u"A", 2);
    addPart(u"B");
    createModel(); // [A:0] A B

    // [THEN] One of A's staves can be removed
    m_model->selectRow(childRow(1, 0));
    EXPECT_TRUE(m_model->isRemovingAvailable());

    // [THEN] Not all of them
    selectRows({ childRow(1, 0), childRow(1, 1) });
    EXPECT_FALSE(m_model->isRemovingAvailable());

    // [THEN] Not B's only staff
    m_model->selectRow(childRow(2, 0));
    EXPECT_FALSE(m_model->isRemovingAvailable());

    // [THEN] Not the "add staff" row
    m_model->selectRow(childRow(1, 2));
    EXPECT_FALSE(m_model->isRemovingAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsRemovingAvailable_DifferentParents)
{
    // [GIVEN] A with two staves, B and C in a shared-staves group, then D
    addPart(u"A", 2);
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addPart(u"D");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    createModel(); // [A:0] A S(B C) D

    // [WHEN] A staff of A and the instrument D are selected
    selectRows({ childRow(1, 0), row(3) });

    // [THEN] They can be removed together: each parent decides about its own rows
    EXPECT_TRUE(m_model->isRemovingAvailable());

    // [WHEN] Both staves of A and the instrument D are selected
    selectRows({ childRow(1, 0), childRow(1, 1), row(3) });

    // [THEN] They can't: A would have no staves left
    EXPECT_FALSE(m_model->isRemovingAvailable());

    // [THEN] An instrument of the group can be removed, also with one outside it
    m_model->selectRow(childRow(2, 0));
    EXPECT_TRUE(m_model->isRemovingAvailable());

    selectRows({ row(1), childRow(2, 0) });
    EXPECT_TRUE(m_model->isRemovingAvailable());

    // [THEN] Not all of the group's instruments: removing the group does that
    selectRows({ childRow(2, 0), childRow(2, 1) });
    EXPECT_FALSE(m_model->isRemovingAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_DifferentParents)
{
    // [GIVEN] A with two staves, B and C in a shared-staves group, then D
    const Part* a = addPart(u"A", 2);
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    const Part* d = addPart(u"D");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    createModel(); // [A:0] A S(B C) D

    // [THEN] A's staff and D are removed in one step
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { IDList { d->id() }, IDList { a->staff(0)->id() }, {} })).Times(1);

    // [WHEN] A's first staff and D are removed
    selectRows({ childRow(1, 0), row(3) });
    m_model->removeSelectedRows();

    // [THEN] Their rows are gone
    EXPECT_EQ(rowNames(), "[A:0] A S(B C)");
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));

    // [THEN] The group goes with all its instruments, B only once
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { IDList { s->id(), b->id(), c->id() }, {}, {} })).Times(1);

    // [WHEN] The group and B are removed
    selectRows({ row(2), childRow(2, 0) });
    m_model->removeSelectedRows();

    // [THEN] The group's row is gone
    EXPECT_EQ(rowNames(), "[A:0] A");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_WithoutParts)
{
    // [GIVEN] Two instruments, no part scores
    addPart(u"A");
    addPart(u"B");
    createModel(); // [A:0] A B

    std::shared_ptr<int> emptyChanges = countEmits(&LayoutPanelTreeModel::isEmptyChanged);

    // [THEN] B is removed without asking
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(0);
    EXPECT_CALL(*m_masterParts, removeItems(_)).Times(1);

    // [WHEN] B is removed
    m_model->selectRow(row(2));
    m_model->removeSelectedRows();

    // [THEN] Its row is gone
    EXPECT_EQ(rowNames(), "[A:0] A");
    EXPECT_EQ(*emptyChanges, 1);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_WithParts_Confirmed)
{
    // [GIVEN] Two instruments and a part score
    addPart(u"A");
    addPart(u"B");
    addExcerpt();
    createModel(); // [A:0] A B

    ON_CALL(*m_interactive, buttonData(_)).WillByDefault([](IInteractive::Button button) {
        return IInteractive::ButtonData(button, "");
    });

    // [THEN] The user is asked, and says yes
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _))
    .WillOnce(Return(dialogResult(IInteractive::Button::Yes)));
    EXPECT_CALL(*m_masterParts, removeItems(_)).Times(1);

    // [WHEN] B is removed
    m_model->selectRow(row(2));
    m_model->removeSelectedRows();
    async::processMessages(); // the answer

    // [THEN] Its row is gone
    EXPECT_EQ(rowNames(), "[A:0] A");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_WithParts_Declined)
{
    // [GIVEN] Two instruments and a part score
    addPart(u"A");
    addPart(u"B");
    addExcerpt();
    createModel(); // [A:0] A B

    ON_CALL(*m_interactive, buttonData(_)).WillByDefault([](IInteractive::Button button) {
        return IInteractive::ButtonData(button, "");
    });

    // [THEN] The user is asked, and says no
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _))
    .WillOnce(Return(dialogResult(IInteractive::Button::No)));
    EXPECT_CALL(*m_masterParts, removeItems(_)).Times(0);

    // [WHEN] B is removed
    m_model->selectRow(row(2));
    m_model->removeSelectedRows();
    async::processMessages(); // the answer

    // [THEN] Its row stays
    EXPECT_EQ(rowNames(), "[A:0] A B");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_MarkingsAndStavesWithParts)
{
    // [GIVEN] A with two staves and B, system markings above A and B, and a part score
    const Part* a = addPart(u"A", 2);
    const Part* b = addPart(u"B");
    addSystemObjects(b->staff(0));
    addExcerpt();
    createModel(); // [A:0] A [B:0] B

    // [THEN] Markings and staves are removed without asking
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(0);
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { {}, {}, { b->staff(0)->id() } })).Times(1);
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { {}, { a->staff(0)->id() }, {} })).Times(1);

    // [WHEN] The markings row above B is removed
    m_model->selectRow(row(2));
    m_model->removeSelectedRows();

    // [THEN] Its row is gone
    EXPECT_EQ(rowNames(), "[A:0] A B");

    // [WHEN] A's first staff is removed
    m_model->selectRow(childRow(1, 0));
    m_model->removeSelectedRows();

    // [THEN] Its row is gone
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_NotAvailable)
{
    // [GIVEN] Two instruments
    addPart(u"A");
    addPart(u"B");
    createModel(); // [A:0] A B

    // [THEN] Nothing is removed
    EXPECT_CALL(*m_masterParts, removeItems(_)).Times(0);

    // [WHEN] The top markings row is removed
    m_model->selectRow(row(0));
    m_model->removeSelectedRows();

    // [THEN] All rows stay
    EXPECT_EQ(rowNames(), "[A:0] A B");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_ScoreRemovesMarkings)
{
    // [GIVEN] Three instruments, system markings above A and B
    addPart(u"A");
    const Part* b = addPart(u"B");
    addPart(u"C");
    addSystemObjects(b->staff(0));
    createModel(); // [A:0] A [B:0] B C

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] Removing C also removes B's markings from the score
    EXPECT_CALL(*m_masterParts, removeItems(_)).WillOnce(InvokeWithoutArgs([this, b]() {
        removeSystemObjects(b->staff(0));
        m_systemObjectStavesChanged.notify();
    }));

    // [WHEN] C is removed
    m_model->selectRow(row(4));
    m_model->removeSelectedRows();

    // [THEN] The markings row above B follows the score without reloading the panel
    EXPECT_EQ(rowNames(), "[A:0] A B");
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_NotAdjacent)
{
    // [GIVEN] Three instruments
    const Part* a = addPart(u"A");
    addPart(u"B");
    const Part* c = addPart(u"C");
    createModel(); // [A:0] A B C

    // [THEN] They are removed in one step
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { { a->id(), c->id() }, {}, {} })).Times(1);

    // [WHEN] A and C are removed
    selectRows({ row(1), row(3) });
    m_model->removeSelectedRows();

    // [THEN] Only their rows are gone
    EXPECT_EQ(rowNames(), "[A:0] B");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_NotAdjacent_Confirmed)
{
    // [GIVEN] Three instruments and a part score
    const Part* a = addPart(u"A");
    addPart(u"B");
    const Part* c = addPart(u"C");
    addExcerpt();
    createModel(); // [A:0] A B C

    ON_CALL(*m_interactive, buttonData(_)).WillByDefault([](IInteractive::Button button) {
        return IInteractive::ButtonData(button, "");
    });

    // [THEN] The user is asked, says yes, and they are removed in one step
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _))
    .WillOnce(Return(dialogResult(IInteractive::Button::Yes)));
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { { a->id(), c->id() }, {}, {} })).Times(1);

    // [WHEN] A and C are removed
    selectRows({ row(1), row(3) });
    m_model->removeSelectedRows();
    async::processMessages(); // the answer

    // [THEN] Only their rows are gone
    EXPECT_EQ(rowNames(), "[A:0] B");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RowContextMenuItems_Instruments)
{
    // [GIVEN] Two instruments
    addPart(u"A");
    addPart(u"B");
    createModel(); // [A:0] A B

    // [WHEN] B is selected
    m_model->selectRow(row(2));

    // [THEN] It can be removed, or moved into a new group
    EXPECT_EQ(rowContextMenuTitles(), (QStringList { QString("Remove instrument(s)"), QString("Move to shared stave group") }));
    EXPECT_EQ(moveToGroupMenuTitles(), QStringList { QString("New group with instrument(s)") });
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RowContextMenuItems_Markings)
{
    // [GIVEN] Two instruments, system markings above A and B
    addPart(u"A");
    const Part* b = addPart(u"B");
    addSystemObjects(b->staff(0));
    createModel(); // [A:0] A [B:0] B

    // [WHEN] The markings row above B is selected
    m_model->selectRow(row(2));

    // [THEN] The markings can be removed
    EXPECT_EQ(rowContextMenuTitles(), QStringList { QString("Remove system markings") });

    // [WHEN] The markings row and B are selected
    selectRows({ row(2), row(3) });

    // [THEN] Both can be removed, and B moved into a group; the markings stay
    EXPECT_EQ(rowContextMenuTitles(), (QStringList { QString("Remove selected"), QString("Move to shared stave group") }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RowContextMenuItems_NoMenu)
{
    // [GIVEN] A with two staves, then B in a shared-staves group
    addPart(u"A", 2);
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    addToSharedPart(s, b);
    createModel(); // [A:0] A S(B)

    // [WHEN] A staff is selected
    m_model->selectRow(childRow(1, 0));

    // [THEN] There's no menu
    EXPECT_TRUE(rowContextMenuTitles().isEmpty());

    // [WHEN] The group header is selected
    m_model->selectRow(row(2));

    // [THEN] There's no menu either
    EXPECT_TRUE(rowContextMenuTitles().isEmpty());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, HandleRowContextMenuItem_Remove)
{
    // [GIVEN] Two instruments, B selected
    addPart(u"A");
    const Part* b = addPart(u"B");
    createModel(); // [A:0] A B
    m_model->selectRow(row(2));

    // [THEN] B is removed
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { { b->id() }, {}, {} })).Times(1);

    // [WHEN] "Remove instrument(s)" is chosen
    m_model->handleRowContextMenuItem(QString("remove"));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RowContextMenuItems_MoveToGroup)
{
    // [GIVEN] A, then B in group S, then C in group T, then P with two staves
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* t = addSharedPart(u"T");
    const Part* c = addPart(u"C");
    addPart(u"P", 2);
    addToSharedPart(s, b);
    addToSharedPart(t, c);
    createModel(); // [A:0] A S(B) T(C) P

    // [WHEN] A is selected
    m_model->selectRow(row(1));

    // [THEN] It can be moved into either group
    EXPECT_EQ(rowContextMenuTitles(), (QStringList { QString("Remove instrument(s)"), QString("Move to shared stave group") }));
    EXPECT_EQ(moveToGroupMenuIds(), (QStringList { moveToGroupMenuId(s), moveToGroupMenuId(t) }));

    // [THEN] A new group comes after the groups, below a separator
    const QStringList titles = moveToGroupMenuTitles();
    ASSERT_EQ(titles.size(), 4);
    EXPECT_EQ(titles.at(2), QString());

    // [WHEN] B is selected
    m_model->selectRow(childRow(2, 0));

    // [THEN] Not into its own group
    EXPECT_EQ(moveToGroupMenuIds(), QStringList { moveToGroupMenuId(t) });

    // [WHEN] A and B are selected
    selectRows({ row(1), childRow(2, 0) });

    // [THEN] Into either group, as they aren't all in S
    EXPECT_EQ(moveToGroupMenuIds(), (QStringList { moveToGroupMenuId(s), moveToGroupMenuId(t) }));

    // [WHEN] B and P are selected
    selectRows({ childRow(2, 0), row(4) });

    // [THEN] Not into S: P can't share staves, and B is already in S
    EXPECT_EQ(moveToGroupMenuIds(), QStringList { moveToGroupMenuId(t) });
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RowContextMenuItems_MoveToGroup_PartScore)
{
    // [GIVEN] A part score with A and B; in the main score, B is in a group
    const Part* a = addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    addToSharedPart(s, b);
    showPartScore({ a, b });
    createModel(); // A B

    // [WHEN] A is selected
    m_model->selectRow(row(0));

    // [THEN] Groups aren't offered in part scores
    EXPECT_EQ(rowContextMenuTitles(), QStringList { QString("Remove instrument(s)") });
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RowContextMenuItems_RemoveDisabled)
{
    // [GIVEN] A part score with A, and no B; B is shown
    const Part* a = addPart(u"A");
    addPart(u"B");
    showPartScore({ a });
    createModel();
    m_model->showOtherInstruments(); // A B

    // [WHEN] A is selected
    m_model->selectRow(row(0));

    // [THEN] It can be removed
    EXPECT_TRUE(m_model->rowContextMenuItems().at(0).toMap().value("enabled").toBool());

    // [WHEN] B is selected
    m_model->selectRow(row(1));

    // [THEN] Remove is offered, but disabled
    EXPECT_EQ(rowContextMenuTitles(), QStringList { QString("Remove instrument(s)") });
    EXPECT_FALSE(m_model->rowContextMenuItems().at(0).toMap().value("enabled").toBool());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, HandleRowContextMenuItem_MoveToGroup)
{
    // [GIVEN] A, then B in group S, then C
    const Part* a = addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addToSharedPart(s, b);
    m_score->style().set(Sid::enableStaveSharing, true);
    createModel(); // [A:0] A S(B) C

    // [THEN] A and C join S, in the panel's order
    EXPECT_CALL(*m_parts, movePartsToSharedPart(IDList { a->id(), c->id() }, s->id())).Times(1);

    // [WHEN] C and A are selected, and S is chosen
    selectRows({ row(3), row(1) });
    m_model->handleRowContextMenuItem(moveToGroupMenuId(s));

    // [THEN] S is open to show its new instruments
    EXPECT_TRUE(item(2)->isExpanded());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, HandleRowContextMenuItem_NewGroup)
{
    // [GIVEN] Three instruments, stave sharing off
    const Part* a = addPart(u"A");
    addPart(u"B");
    const Part* c = addPart(u"C");
    createModel(); // [A:0] A B C

    // [THEN] A and C form a group, in the panel's order, without a separate stave sharing toggle
    EXPECT_CALL(*m_parts, toggleStaveSharing(_)).Times(0);
    EXPECT_CALL(*m_parts, movePartsToNewSharedPart(IDList { a->id(), c->id() })).WillOnce(InvokeWithoutArgs([this]() {
        return static_cast<const SharedPart*>(addSharedPart(u"N"));
    }));

    // [WHEN] C and A are selected, and a new group is chosen
    selectRows({ row(3), row(1) });
    m_model->handleRowContextMenuItem(QString("move-to-new-group"));

    // [WHEN] The score turns on stave sharing, and the panel reloads with the new group
    m_score->style().set(Sid::enableStaveSharing, true);
    m_partsNotifier.changed();

    // [THEN] The group can collapse, and is open
    EXPECT_EQ(item(4)->type(), ItemType::SHARED_PART);
    EXPECT_TRUE(item(4)->isExpandable());
    EXPECT_TRUE(item(4)->isExpanded());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RowContextMenuItems_CantShare)
{
    // [GIVEN] P with two staves, stave sharing off
    addPart(u"P", 2);
    createModel(); // [P:0] P

    // [WHEN] P is selected
    m_model->selectRow(row(1));

    // [THEN] It can only be removed, as it can't share staves
    EXPECT_EQ(rowContextMenuTitles(), QStringList { QString("Remove instrument(s)") });

    // [THEN] Stave sharing stays off, and no group is made
    EXPECT_CALL(*m_parts, toggleStaveSharing(_)).Times(0);
    EXPECT_CALL(*m_parts, movePartsToNewSharedPart(_)).Times(0);

    // [WHEN] A new group is chosen anyway
    m_model->handleRowContextMenuItem(QString("move-to-new-group"));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, HandleRowContextMenuItem_NewGroup_SomeCantShare)
{
    // [GIVEN] P with two staves, then A, stave sharing on
    addPart(u"P", 2);
    const Part* a = addPart(u"A");
    m_score->style().set(Sid::enableStaveSharing, true);
    createModel(); // [P:0] P A

    // [THEN] Only A forms the group
    EXPECT_CALL(*m_parts, movePartsToNewSharedPart(IDList { a->id() })).Times(1);

    // [WHEN] P and A are selected, and a new group is chosen
    selectRows({ row(1), row(2) });
    m_model->handleRowContextMenuItem(QString("move-to-new-group"));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragEnter_StaffOutOfPart_NotMoved)
{
    // [GIVEN] A with two staves and B, system markings above A and B
    const Part* a = addPart(u"A", 2);
    const Part* b = addPart(u"B");
    addSystemObjects(b->staff(0));
    createModel(); // [A:0] A [B:0] B

    // [THEN] Nothing is sent to the score
    EXPECT_CALL(*m_parts, reorderStaves(_)).Times(0);
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] A staff of A is dragged onto the markings row above B, and dropped
    m_model->startActiveDrag(childRow(1, 0));
    dragEnter(row(2), LayoutPanelItemType::ON_ITEM);
    m_model->endActiveDrag();

    // [THEN] Nothing moves
    EXPECT_EQ(rowNames(), "[A:0] A [B:0] B");
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(childItem(1, 0)->id(), a->staff(0)->id());
    EXPECT_EQ(childItem(1, 1)->id(), a->staff(1)->id());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUpAndDown)
{
    // [GIVEN] Three instruments
    addPart(u"A");
    addPart(u"B");
    addPart(u"C");
    createModel(); // [A:0] A B C

    // [THEN] Each move is sent to the score
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(2);

    // [WHEN] B is moved down
    m_model->selectRow(row(2));
    m_model->moveSelectedRowsDown();

    // [THEN] B is last, and still selected
    EXPECT_EQ(rowNames(), "[A:0] A C B");
    EXPECT_TRUE(item(3)->isSelected());

    // [WHEN] B is moved up
    m_model->moveSelectedRowsUp();

    // [THEN] B is back between A and C
    EXPECT_EQ(rowNames(), "[A:0] A B C");
    EXPECT_TRUE(item(2)->isSelected());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUpAndDown_NotAvailable)
{
    // [GIVEN] Two instruments
    addPart(u"A");
    addPart(u"B");
    createModel(); // [A:0] A B

    // [THEN] Nothing is sent to the score
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] A is moved up and B is moved down
    m_model->selectRow(row(1));
    m_model->moveSelectedRowsUp();
    m_model->selectRow(row(2));
    m_model->moveSelectedRowsDown();

    // [THEN] Nothing moves
    EXPECT_EQ(rowNames(), "[A:0] A B");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsDown_Staff)
{
    // [GIVEN] An instrument with two staves
    const Part* a = addPart(u"A", 2);
    createModel(); // [A:0] A

    // [THEN] Only the staff order is sent to the score
    EXPECT_CALL(*m_parts, reorderStaves(_)).Times(1);
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] The first staff is moved down
    m_model->selectRow(childRow(1, 0));
    m_model->moveSelectedRowsDown();

    // [THEN] It's the last staff, above the "add staff" row
    EXPECT_EQ(childItem(1, 1)->id(), a->staff(0)->id());
    EXPECT_FALSE(m_model->isMovingDownAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, StartActiveDrag_CollapsedWhileDragged)
{
    // [GIVEN] An expanded instrument, and a shared-staves group that isn't combined, so it can't collapse
    addPart(u"A");
    addSharedPart(u"S");
    createModel(); // [A:0] A S
    m_model->setExpanded(row(1), true);

    std::shared_ptr<int> expandedChanges = countEmits(&LayoutPanelTreeModel::expandedChanged);

    // [WHEN] The instrument is dragged
    m_model->startActiveDrag(row(1));

    // [THEN] It's shown collapsed
    EXPECT_FALSE(item(1)->isExpanded());

    // [WHEN] It's dropped
    m_model->endActiveDrag();

    // [THEN] It's expanded again
    EXPECT_TRUE(item(1)->isExpanded());
    EXPECT_EQ(*expandedChanges, 2);

    // [WHEN] The group is dragged
    m_model->startActiveDrag(row(2));

    // [THEN] It's shown collapsed
    EXPECT_FALSE(item(2)->isExpanded());

    // [WHEN] It's dropped
    m_model->endActiveDrag();

    // [THEN] It's open again
    EXPECT_TRUE(item(2)->isExpanded());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, EndActiveDrag_AppliesOrder)
{
    // [GIVEN] Three instruments
    addPart(u"A");
    addPart(u"B");
    addPart(u"C");
    createModel(); // [A:0] A B C

    // [THEN] Nothing is sent to the score while dragging
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] A is dragged down onto B, then onto C
    m_model->startActiveDrag(row(1));
    dragEnter(row(2), LayoutPanelItemType::ON_ITEM);
    dragEnter(row(3), LayoutPanelItemType::ON_ITEM);

    Mock::VerifyAndClearExpectations(m_parts.get());

    // [THEN] The order is sent once, on drop
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(1);

    // [WHEN] A is dropped
    m_model->endActiveDrag();

    // [THEN] A is last
    EXPECT_EQ(rowNames(), "[A:0] B C A");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, EndActiveDrag_WithoutMoves)
{
    // [GIVEN] Two instruments
    addPart(u"A");
    addPart(u"B");
    createModel(); // [A:0] A B

    std::shared_ptr<int> dragChanges = countEmits(&LayoutPanelTreeModel::draggedIndexChanged);

    // [THEN] Nothing is sent to the score
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] A drag ends that never started
    m_model->endActiveDrag();

    // [THEN] Nothing is reported
    EXPECT_EQ(*dragChanges, 0);

    // [WHEN] A drag ends without moving anything
    m_model->startActiveDrag(row(1));
    m_model->endActiveDrag();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsDown_MarkingsOntoMarkings)
{
    // [GIVEN] Three instruments, system markings above each of them
    addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addSystemObjects(b->staff(0));
    addSystemObjects(c->staff(0));
    createModel(); // [A:0] A [B:0] B [C:0] C

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] The score replaces C's markings with B's
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(InvokeWithoutArgs([this, b]() {
        removeSystemObjects(b->staff(0));
        m_systemObjectStavesChanged.notify();
        return true;
    }));

    // [WHEN] The markings row above B is moved down past B, onto C's markings
    m_model->selectRow(row(2));
    m_model->moveSelectedRowsDown();

    // [THEN] One markings row is left above C, without reloading the panel
    EXPECT_EQ(rowNames(), "[A:0] A B [C:0] C");
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUp_MarkingsRowsNotRebuiltAfterReload)
{
    // [GIVEN] Four instruments, the panel reloaded after the score added markings to B
    addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addPart(u"D");
    createModel();
    addSystemObjects(b->staff(0));
    m_systemObjectStavesChanged.notify(); // [A:0] A [B:0] B C D

    // [GIVEN] The score has markings on C that the panel wasn't told about
    addSystemObjects(c->staff(0));

    // [WHEN] D is moved up past C
    m_model->selectRow(row(5));
    m_model->moveSelectedRowsUp();

    // [THEN] The markings rows are not rebuilt from the score
    EXPECT_EQ(rowNames(), "[A:0] A [B:0] B D C");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUp_ScoreAddsMarkings)
{
    // [GIVEN] Three instruments
    addPart(u"A");
    addPart(u"B");
    const Part* c = addPart(u"C");
    createModel(); // [A:0] A B C

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] While the order is applied, the score adds markings to C
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(InvokeWithoutArgs([this, c]() {
        addSystemObjects(c->staff(0));
        m_systemObjectStavesChanged.notify();
        return true;
    }));

    // [WHEN] C is moved up past B
    m_model->selectRow(row(3));
    m_model->moveSelectedRowsUp();

    // [THEN] A markings row is added above C without reloading the panel
    EXPECT_EQ(rowNames(), "[A:0] A [C:0] C B");
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUp_PartsChangeDuringMove)
{
    // [GIVEN] Three instruments
    addPart(u"A");
    addPart(u"B");
    addPart(u"C");
    createModel(); // [A:0] A B C

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] The score reports changed instruments while the order is applied
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(InvokeWithoutArgs([this]() {
        m_partsNotifier.changed();
        return true;
    }));

    // [WHEN] C is moved up
    m_model->selectRow(row(3));
    m_model->moveSelectedRowsUp();

    // [THEN] The panel keeps its rows
    EXPECT_EQ(rowNames(), "[A:0] A C B");
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUp_NotationChangeDuringMove)
{
    // [GIVEN] Three instruments
    addPart(u"A");
    addPart(u"B");
    addPart(u"C");
    createModel(); // [A:0] A B C

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] Another score becomes current while the order is applied, and the panel waits
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(InvokeWithoutArgs([this, resets]() {
        m_currentNotationChanged.notify();
        EXPECT_EQ(*resets, 0);
        return true;
    }));

    // [WHEN] C is moved up
    m_model->selectRow(row(3));
    m_model->moveSelectedRowsUp();

    // [THEN] The panel reloads once the move is done
    EXPECT_EQ(*resets, 1);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragEnter_StaffRow)
{
    // [GIVEN] A with three staves, then B in a shared-staves group, then C
    const Part* a = addPart(u"A", 3);
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    addPart(u"C");
    addToSharedPart(s, b);
    createModel(); // [A:0] A S(B) C

    // [WHEN] A's first staff is dragged onto its third, which has the group header's row number
    m_model->startActiveDrag(childRow(1, 0));
    dragEnter(childRow(1, 2), LayoutPanelItemType::ON_ITEM);

    // [THEN] Only the staff moves, and the dragged row follows it
    EXPECT_EQ(rowNames(), "[A:0] A S(B) C");
    EXPECT_EQ(childItem(1, 2)->id(), a->staff(0)->id());
    EXPECT_EQ(m_model->draggedItem(), item(1)->childAtRow(2));

    m_model->endActiveDrag();

    // [WHEN] The group header is dragged onto A's second staff
    m_model->startActiveDrag(row(2));
    dragEnter(childRow(1, 1), LayoutPanelItemType::ON_ITEM);

    // [THEN] Same as onto A: the group moves above A, and the dragged row follows the header
    EXPECT_EQ(rowNames(), "[A:0] S(B) A C");
    EXPECT_EQ(m_model->draggedItem(), item(1));

    m_model->endActiveDrag();

    // [WHEN] C is dragged onto A's last staff
    m_model->startActiveDrag(row(3));
    dragEnter(childRow(2, 2), LayoutPanelItemType::ON_ITEM);

    // [THEN] Same as onto A: C moves above A, and there is no drop target
    EXPECT_EQ(rowNames(), "[A:0] S(B) C A");
    EXPECT_EQ(m_model->draggedItem(), item(2));
    EXPECT_EQ(m_model->dropTarget(), nullptr);

    m_model->endActiveDrag();

    // [WHEN] C is dragged onto B's staff
    m_model->startActiveDrag(row(2));
    dragEnter(childRow(childRow(1, 0), 0), LayoutPanelItemType::ON_ITEM);

    // [THEN] Same as onto the group: nothing moves, and the group is the drop target
    EXPECT_EQ(rowNames(), "[A:0] S(B) C A");
    EXPECT_EQ(m_model->dropTarget(), item(1));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragEnter_OtherGroup_JoinsOnDrop)
{
    // [GIVEN] A, B in a shared-staves group, then C
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addToSharedPart(s, b);
    createModel(); // [A:0] A S(B) C

    // [WHEN] C is dragged onto B
    m_model->startActiveDrag(row(3));
    dragEnter(childRow(2, 0), LayoutPanelItemType::ON_ITEM);

    // [THEN] Nothing moves, and the group is the drop target
    EXPECT_EQ(rowNames(), "[A:0] A S(B) C");
    EXPECT_EQ(m_model->dropTarget(), item(2));

    // [WHEN] C is dropped
    EXPECT_CALL(*m_parts, movePartsToSharedPart(IDList { c->id() }, s->id())).WillOnce(Return(true));
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);
    m_model->endActiveDrag();

    // [THEN] C joins the group, and there is no drop target
    EXPECT_EQ(m_model->dropTarget(), nullptr);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, EndActiveDrag_BackOntoOwnGroup_RestoresOrder)
{
    // [GIVEN] A, B and C in a shared-staves group, then D
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addPart(u"D");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    createModel(); // [A:0] A S(B C) D

    // [WHEN] C is dragged onto D, out of the group, then back onto B
    m_model->startActiveDrag(childRow(2, 1));
    dragEnter(row(3), LayoutPanelItemType::ON_ITEM);
    dragEnter(childRow(2, 0), LayoutPanelItemType::ON_ITEM);

    // [THEN] The group is the drop target
    EXPECT_EQ(rowNames(), "[A:0] A S(B) D C");
    EXPECT_EQ(m_model->dropTarget(), item(2));

    // [THEN] On drop, the score is unchanged
    EXPECT_CALL(*m_parts, movePartsToSharedPart(IDList { c->id() }, s->id())).WillOnce(Return(false));
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] C is dropped
    m_model->endActiveDrag();

    // [THEN] C is back in its place in the group
    EXPECT_EQ(rowNames(), "[A:0] A S(B C) D");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragEnter_BelowGroup_MovesAfterGroup)
{
    // [GIVEN] C, then A, B in a shared-staves group
    addPart(u"A");
    addPart(u"C");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    addToSharedPart(s, b);
    createModel(); // [A:0] A C S(B)

    // [WHEN] C is dragged into the gap below the group
    m_model->startActiveDrag(row(2));
    dragEnter(childRow(3, 0), LayoutPanelItemType::BELOW_ITEM);

    // [THEN] C moves after the group, which isn't the drop target
    EXPECT_EQ(rowNames(), "[A:0] A S(B) C");
    EXPECT_EQ(m_model->dropTarget(), nullptr);

    // [WHEN] C is dropped
    EXPECT_CALL(*m_parts, movePartsToSharedPart(_, _)).Times(0);
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(1);
    m_model->endActiveDrag();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragEnter_OffGroup_ClearsDropTarget)
{
    // [GIVEN] A, B in a shared-staves group, then C
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    addPart(u"C");
    addToSharedPart(s, b);
    createModel(); // [A:0] A S(B) C

    // [WHEN] C is dragged onto B, then back onto its own row
    m_model->startActiveDrag(row(3));
    dragEnter(childRow(2, 0), LayoutPanelItemType::ON_ITEM);
    dragEnter(row(3), LayoutPanelItemType::ON_ITEM);

    // [THEN] The group is no longer the drop target
    EXPECT_EQ(m_model->dropTarget(), nullptr);

    // [WHEN] C is dropped
    EXPECT_CALL(*m_parts, movePartsToSharedPart(_, _)).Times(0);
    m_model->endActiveDrag();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragLeave_NoGroupJoined)
{
    // [GIVEN] A, B in a shared-staves group, then C
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    addPart(u"C");
    addToSharedPart(s, b);
    createModel(); // [A:0] A S(B) C

    // [WHEN] C is dragged onto B, then off all rows
    m_model->startActiveDrag(row(3));
    dragEnter(childRow(2, 0), LayoutPanelItemType::ON_ITEM);
    dragLeave(childRow(2, 0));

    // [THEN] The group is no longer the drop target
    EXPECT_EQ(m_model->dropTarget(), nullptr);

    // [WHEN] C is dropped
    EXPECT_CALL(*m_parts, movePartsToSharedPart(_, _)).Times(0);
    m_model->endActiveDrag();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragEnter_MemberOutOfGroup)
{
    // [GIVEN] A, B and C in a shared-staves group, then D
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addPart(u"D");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    createModel(); // [A:0] A S(B C) D

    // [WHEN] C is dragged onto D
    m_model->startActiveDrag(childRow(2, 1));
    dragEnter(row(3), LayoutPanelItemType::ON_ITEM);

    // [THEN] C moves below D, out of the group, which the up/down buttons can't do
    EXPECT_EQ(rowNames(), "[A:0] A S(B) D C");

    // [THEN] On drop, the move and the leave are sent to the score at once
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(1);
    EXPECT_CALL(*m_parts, movePartsToSharedPart(_, _)).Times(0);

    // [WHEN] C is dropped
    m_model->endActiveDrag();

    // [WHEN] B, the group's only instrument now, is dragged onto D
    m_model->startActiveDrag(childRow(2, 0));
    dragEnter(row(3), LayoutPanelItemType::ON_ITEM);

    // [THEN] B stays in the group
    EXPECT_EQ(rowNames(), "[A:0] A S(B) D C");

    // [THEN] On drop, nothing is sent to the score
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] B is dropped
    m_model->endActiveDrag();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUp_MarkingsOutOfGroup)
{
    // [GIVEN] A, B and C in a shared-staves group, system markings above A and B
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    addSystemObjects(b->staff(0));
    createModel(); // [A:0] A S([B:0] B C)

    // [THEN] The markings can move up
    m_model->selectRow(childRow(2, 0));
    EXPECT_TRUE(m_model->isMovingUpAvailable());

    // [THEN] The new order is applied to the score
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(1);

    // [WHEN] The markings are moved up
    m_model->moveSelectedRowsUp();

    // [THEN] They leave the group, above it
    EXPECT_EQ(rowNames(), "[A:0] A [B:0] S(B C)");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragLeave_PreviousRow_KeepsDropTarget)
{
    // [GIVEN] A, B in a shared-staves group, then C
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    addPart(u"C");
    addToSharedPart(s, b);
    createModel(); // [A:0] A S(B) C

    // [WHEN] C is dragged onto B, and C's own row reports the leave after that
    m_model->startActiveDrag(row(3));
    dragEnter(childRow(2, 0), LayoutPanelItemType::ON_ITEM);
    dragLeave(row(3));

    // [THEN] The group is still the drop target
    EXPECT_EQ(m_model->dropTarget(), item(2));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, EndActiveDrag_PendingDragEnter_JoinsGroup)
{
    // [GIVEN] A, B in a shared-staves group, then C
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addToSharedPart(s, b);
    createModel(); // [A:0] A S(B) C

    // [GIVEN] C is dragged onto B, and the panel hasn't handled it yet
    m_model->startActiveDrag(row(3));
    m_model->dragEnter(childRow(2, 0), LayoutPanelItemType::ON_ITEM);

    // [THEN] On drop, C joins the group
    EXPECT_CALL(*m_parts, movePartsToSharedPart(IDList { c->id() }, s->id())).WillOnce(Return(true));
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] C is dropped
    m_model->endActiveDrag();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SelectRow_MarksItemsSelected)
{
    // [GIVEN] Two instruments
    addPart(u"A");
    addPart(u"B");
    createModel(); // [A:0] A B

    // [WHEN] A is selected
    m_model->selectRow(row(1));

    // [THEN] A's row is selected
    EXPECT_TRUE(item(1)->isSelected());
    EXPECT_FALSE(item(2)->isSelected());

    // [WHEN] B is selected
    m_model->selectRow(row(2));

    // [THEN] Only B's row is selected
    EXPECT_FALSE(item(1)->isSelected());
    EXPECT_TRUE(item(2)->isSelected());

    // [WHEN] The selection is cleared
    m_model->clearSelection();

    // [THEN] Nothing is selected, and nothing can be moved or removed
    EXPECT_FALSE(item(2)->isSelected());
    EXPECT_FALSE(m_model->isMovingUpAvailable());
    EXPECT_FALSE(m_model->isMovingDownAvailable());
    EXPECT_FALSE(m_model->isRemovingAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SelectRow_TopMarkingsNotMarkedSelected)
{
    // [GIVEN] An instrument
    addPart(u"A");
    createModel(); // [A:0] A

    // [WHEN] The top markings row is selected
    m_model->selectRow(row(0));

    // [THEN] Its row doesn't show as selected
    EXPECT_FALSE(item(0)->isSelected());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SelectedItemsType)
{
    // [GIVEN] An instrument with two staves
    addPart(u"A", 2);
    createModel(); // [A:0] A

    std::shared_ptr<int> typeChanges = countEmits(&LayoutPanelTreeModel::selectedItemsTypeChanged);

    // [THEN] Nothing is selected
    EXPECT_EQ(m_model->selectedItemsType(), static_cast<int>(ItemType::UNDEFINED));

    // [WHEN] A is selected
    m_model->selectRow(row(1));
    EXPECT_EQ(m_model->selectedItemsType(), static_cast<int>(ItemType::PART));

    // [WHEN] The first staff, then the second staff is selected
    m_model->selectRow(childRow(1, 0));
    m_model->selectRow(childRow(1, 1));
    EXPECT_EQ(m_model->selectedItemsType(), static_cast<int>(ItemType::STAFF));

    // [WHEN] The selection is cleared
    m_model->clearSelection();
    EXPECT_EQ(m_model->selectedItemsType(), static_cast<int>(ItemType::UNDEFINED));

    // [THEN] The type changed three times
    EXPECT_EQ(*typeChanges, 3);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, UpdateSelectedRows_SelectsInstrumentRows)
{
    // [GIVEN] A, B in a shared-staves group, then C
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addToSharedPart(s, b);
    createModel(); // [A:0] A S(B) C

    // [WHEN] Elements of B and C are selected in the score
    m_selectedElements = { addTextElement(b->staff(0)), addTextElement(c->staff(0)) };
    m_selectionChanged.notify();

    // [THEN] B's and C's rows are selected, not the group's
    EXPECT_FALSE(item(1)->isSelected());
    EXPECT_TRUE(childItem(2, 0)->isSelected());
    EXPECT_FALSE(item(2)->isSelected());
    EXPECT_TRUE(item(3)->isSelected());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SelectRow_ExtendAcrossGroupEdge)
{
    // [GIVEN] A, B and C in a shared-staves group, then D
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addPart(u"D");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    createModel(); // [A:0] A S(B C) D

    // [WHEN] A is selected, then B with Shift
    m_model->selectRow(row(1));
    m_model->selectRow(childRow(2, 0), true);

    // [THEN] The rows from A to B are selected, in score order
    EXPECT_TRUE(item(1)->isSelected());
    EXPECT_TRUE(item(2)->isSelected());
    EXPECT_TRUE(childItem(2, 0)->isSelected());
    EXPECT_FALSE(childItem(2, 1)->isSelected());
    EXPECT_FALSE(item(3)->isSelected());

    // [WHEN] C is selected, then D with Shift
    m_model->selectRow(childRow(2, 1));
    m_model->selectRow(row(3), true);

    // [THEN] Only C and D are selected
    EXPECT_FALSE(item(1)->isSelected());
    EXPECT_FALSE(item(2)->isSelected());
    EXPECT_FALSE(childItem(2, 0)->isSelected());
    EXPECT_TRUE(childItem(2, 1)->isSelected());
    EXPECT_TRUE(item(3)->isSelected());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, UpdateSelectedRows_WithoutInstrument)
{
    // [GIVEN] Two instruments, A selected in the panel
    addPart(u"A");
    addPart(u"B");
    createModel(); // [A:0] A B
    m_model->selectRow(row(1));

    // [WHEN] An element without a staff is selected in the score
    m_selectedElements = { addTextElement(nullptr) };
    m_selectionChanged.notify();

    // [THEN] Nothing is selected in the panel
    EXPECT_FALSE(item(1)->isSelected());
    EXPECT_FALSE(item(2)->isSelected());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetLayoutPanelVisible_Selection)
{
    // [GIVEN] Two instruments, the panel is hidden
    addPart(u"A");
    const Part* b = addPart(u"B");
    createModel(); // [A:0] A B
    m_model->setLayoutPanelVisible(false);

    // [WHEN] An element of B is selected in the score
    m_selectedElements = { addTextElement(b->staff(0)) };
    m_selectionChanged.notify();

    // [THEN] The hidden panel doesn't follow
    EXPECT_FALSE(item(2)->isSelected());

    // [WHEN] The panel is shown
    m_model->setLayoutPanelVisible(true);

    // [THEN] B's row is selected
    EXPECT_TRUE(item(2)->isSelected());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsAddingSystemMarkingsAvailable)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    addPart(u"A");
    const Part* b = addPart(u"B");
    addPart(u"C");
    createModel(); // [A:0] A B C

    // [THEN] Markings can be added
    EXPECT_TRUE(m_model->isAddingSystemMarkingsAvailable());

    // [WHEN] The score adds markings to B
    addSystemObjects(b->staff(0));
    m_systemObjectStavesChanged.notify(); // [A:0] A [B:0] B C

    // [THEN] Markings can still be added
    EXPECT_TRUE(m_model->isAddingSystemMarkingsAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, AddSystemMarkings_SelectedInstrument)
{
    // [GIVEN] Three instruments
    addPart(u"A");
    addPart(u"B");
    const Part* c = addPart(u"C");
    createModel(); // [A:0] A B C

    // [THEN] Markings are added to C's top staff
    EXPECT_CALL(*m_masterParts, addSystemObjects(IDList { c->staff(0)->id() }));

    // [WHEN] C is selected and markings are added
    m_model->selectRow(row(3));
    m_model->addSystemMarkings();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, AddSystemMarkings_FirstInstrumentWithoutMarkings)
{
    // [GIVEN] Three instruments, A selected, it has the top markings
    addPart(u"A");
    const Part* b = addPart(u"B");
    addPart(u"C");
    createModel(); // [A:0] A B C
    m_model->selectRow(row(1));

    // [THEN] Markings are added to B, the first instrument without them
    EXPECT_CALL(*m_masterParts, addSystemObjects(IDList { b->staff(0)->id() }));

    // [WHEN] Markings are added
    m_model->addSystemMarkings();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, AddSystemMarkings_AllInstrumentsHaveMarkings)
{
    // [GIVEN] Two instruments, system markings above both
    addPart(u"A");
    const Part* b = addPart(u"B");
    addSystemObjects(b->staff(0));
    createModel(); // [A:0] A [B:0] B

    // [THEN] No more markings can be added
    EXPECT_FALSE(m_model->isAddingSystemMarkingsAvailable());

    // [THEN] Nothing is added
    EXPECT_CALL(*m_masterParts, addSystemObjects(_)).Times(0);

    // [WHEN] Markings are added
    m_model->addSystemMarkings();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupPartsConnections_SystemObjectStavesChanged)
{
    // [GIVEN] Three instruments
    addPart(u"A");
    addPart(u"B");
    const Part* c = addPart(u"C");
    createModel(); // [A:0] A B C

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] The score adds markings to C
    addSystemObjects(c->staff(0));
    m_systemObjectStavesChanged.notify();

    // [THEN] The panel reloads with a markings row above C
    EXPECT_EQ(rowNames(), "[A:0] A B [C:0] C");
    EXPECT_EQ(*resets, 1);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, OnScoreChanged_UpdatesSettings)
{
    // [GIVEN] An instrument
    addPart(u"A");
    createModel();

    std::shared_ptr<int> hideChanges = countEmits(&LayoutPanelTreeModel::isHideEmptyStavesEnabledChanged);

    // [WHEN] The score turns on stave sharing and hides empty staves
    m_score->style().set(Sid::enableStaveSharing, true);
    m_score->style().set(Sid::hideEmptyStaves, true);
    m_scoreChanges.send(ScoreChanges());

    // [THEN] The panel follows
    EXPECT_TRUE(m_model->isStaveSharingEnabled());
    EXPECT_TRUE(m_model->isHideEmptyStavesEnabled());
    EXPECT_EQ(*hideChanges, 1);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, OnScoreChanged_CombinedGroupCollapses)
{
    // [GIVEN] An instrument and a shared-staves group, stave sharing off
    addPart(u"A");
    addSharedPart(u"S");
    createModel(); // [A:0] A S

    std::shared_ptr<int> expandedChanges = countEmits(&LayoutPanelTreeModel::expandedChanged);

    // [THEN] The group can't collapse, so it's open
    EXPECT_TRUE(item(2)->isExpanded());

    // [WHEN] The score turns on stave sharing
    m_score->style().set(Sid::enableStaveSharing, true);
    m_scoreChanges.send(ScoreChanges());

    // [THEN] The group is now combined and collapsed, and the panel reports it
    EXPECT_TRUE(sharedPartItem(2)->isCombined());
    EXPECT_FALSE(item(2)->isExpanded());
    EXPECT_EQ(*expandedChanges, 1);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, OnScoreChanged_RecombinedGroupKeepsExpanded)
{
    // [GIVEN] An instrument and an expanded, combined shared-staves group
    addPart(u"A");
    addSharedPart(u"S");
    m_score->style().set(Sid::enableStaveSharing, true);
    createModel(); // [A:0] A S
    m_model->setExpanded(row(2), true);

    // [WHEN] The score turns stave sharing off and on again
    m_score->style().set(Sid::enableStaveSharing, false);
    m_scoreChanges.send(ScoreChanges());
    m_score->style().set(Sid::enableStaveSharing, true);
    m_scoreChanges.send(ScoreChanges());

    // [THEN] The group is still expanded
    EXPECT_TRUE(item(2)->isExpanded());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupNotationConnections_TextEditingIgnored)
{
    // [GIVEN] An instrument
    addPart(u"A");
    createModel();

    // [WHEN] Empty staves are hidden while text is being edited
    m_score->style().set(Sid::hideEmptyStaves, true);

    ScoreChanges changes;
    changes.isTextEditing = true;
    m_scoreChanges.send(changes);

    // [THEN] The panel doesn't follow
    EXPECT_FALSE(m_model->isHideEmptyStavesEnabled());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetLayoutPanelVisible_ScoreChanges)
{
    // [GIVEN] An instrument, the panel is hidden
    addPart(u"A");
    createModel();
    m_model->setLayoutPanelVisible(false);

    // [WHEN] The score hides empty staves
    m_score->style().set(Sid::hideEmptyStaves, true);
    m_scoreChanges.send(ScoreChanges());

    // [THEN] The hidden panel doesn't follow
    EXPECT_FALSE(m_model->isHideEmptyStavesEnabled());

    // [WHEN] The panel is shown
    m_model->setLayoutPanelVisible(true);

    // [THEN] It catches up
    EXPECT_TRUE(m_model->isHideEmptyStavesEnabled());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetLayoutPanelVisible_MarkingsAddedInGroup)
{
    // [GIVEN] A, B and C in a shared-staves group, the panel is hidden
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    createModel(); // [A:0] A S(B C)
    m_model->setLayoutPanelVisible(false);

    // [WHEN] The score adds system markings above C, and the panel is shown
    addSystemObjects(c->staff(0));
    m_scoreChanges.send(ScoreChanges());
    m_model->setLayoutPanelVisible(true);

    // [THEN] The markings row is in the group, above C
    EXPECT_EQ(rowNames(), "[A:0] A S(B [C:0] C)");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetLayoutPanelVisible_MarkingsAddedBelowGroup)
{
    // [GIVEN] A, B and C in a shared-staves group, the panel is hidden
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    addToSharedPart(s, b);
    addToSharedPart(s, c);
    createModel(); // [A:0] A S(B C)
    m_model->setLayoutPanelVisible(false);

    // [WHEN] The score adds system markings below C's staff, the bottom one, and the panel is shown
    addSystemObjects(c->staff(0), true);
    m_scoreChanges.send(ScoreChanges());
    m_model->setLayoutPanelVisible(true);

    // [THEN] The markings row is after the group
    EXPECT_EQ(rowNames(), "[A:0] A S(B C) [C:0]");
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, OnNotationChanged)
{
    // [GIVEN] An instrument
    addPart(u"A");
    createModel(); // [A:0] A

    std::shared_ptr<int> addingChanges = countEmits(&LayoutPanelTreeModel::isAddingAvailableChanged);

    // [WHEN] The score is closed
    ON_CALL(*m_session, currentNotation()).WillByDefault(Return(INotationPtr()));
    m_currentNotationChanged.notify();

    // [THEN] The panel is empty and nothing can be added
    EXPECT_EQ(rowCount(), 0);
    EXPECT_TRUE(m_model->isEmpty());
    EXPECT_FALSE(m_model->isAddingAvailable());
    EXPECT_FALSE(m_model->isAddingSystemMarkingsAvailable());
    EXPECT_FALSE(m_model->isMasterScore());
    EXPECT_TRUE(m_model->scoreName().isEmpty());

    // [WHEN] The score is opened again
    ON_CALL(*m_session, currentNotation()).WillByDefault(Return(m_notation));
    m_currentNotationChanged.notify();

    // [THEN] The panel shows it
    EXPECT_EQ(rowNames(), "[A:0] A");
    EXPECT_TRUE(m_model->isAddingAvailable());
    EXPECT_EQ(*addingChanges, 2);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupPartsConnections_PartListChanged)
{
    // [GIVEN] An instrument
    addPart(u"A");
    createModel(); // [A:0] A

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] The score adds B
    addPart(u"B");
    m_partsNotifier.changed();

    // [THEN] The panel reloads with B
    EXPECT_EQ(rowNames(), "[A:0] A B");
    EXPECT_EQ(*resets, 1);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupPartsConnections_PartChanged)
{
    // [GIVEN] An instrument
    const Part* a = addPart(u"A");
    createModel(); // [A:0] A

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] The score renames it
    const_cast<Part*>(a)->setLongNameAll(u"Oboe");
    m_partsNotifier.itemChanged(a);

    // [THEN] Its row follows without reloading the panel
    EXPECT_EQ(rowNames(), "[Oboe:0] Oboe");
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupStavesConnections_StaffAdded)
{
    // [GIVEN] An instrument with one staff
    const Part* a = addPart(u"A");
    createModel(); // [A:0] A

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] The score adds a staff to it
    Staff* staff = Factory::createStaff(const_cast<Part*>(a));
    m_score->appendStaff(staff);
    m_staffNotifiers[a->id()].itemAdded(staff);

    // [THEN] A staff row is added above the "add staff" row, without reloading the panel
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(childItem(1, 1)->id(), staff->id());
    EXPECT_EQ(*resets, 0);

    // [WHEN] The score reports the same staff again
    m_staffNotifiers[a->id()].itemAdded(staff);

    // [THEN] No row is added
    EXPECT_EQ(m_model->rowCount(row(1)), 3);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupStavesConnections_StaffRemoved)
{
    // [GIVEN] An instrument with two staves
    const Part* a = addPart(u"A", 2);
    createModel(); // [A:0] A

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] The score removes the second staff
    m_staffNotifiers[a->id()].itemRemoved(a->staff(1));

    // [THEN] Its row is gone, without reloading the panel
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(childItem(1, 0)->id(), a->staff(0)->id());
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupStavesConnections_StaffChanged)
{
    // [GIVEN] An instrument with a visible staff
    const Part* a = addPart(u"A");
    createModel(); // [A:0] A
    ASSERT_TRUE(childItem(1, 0)->isVisible());

    // [WHEN] The score hides the staff
    a->staff(0)->setVisible(false);
    m_staffNotifiers[a->id()].itemChanged(a->staff(0));

    // [THEN] Its row follows
    EXPECT_FALSE(childItem(1, 0)->isVisible());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupExcerptNameConnection)
{
    // [GIVEN] A part score
    addPart(u"A");
    m_score->setExcerpt(&m_excerpt);
    createModel();

    std::shared_ptr<int> scoreChanges = countEmits(&LayoutPanelTreeModel::scoreChanged);

    // [WHEN] The part score is renamed
    m_excerpt.setName(u"Flute");

    // [THEN] The panel's score name is updated
    EXPECT_EQ(*scoreChanges, 1);

    m_score->setExcerpt(nullptr);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupPartsConnections_SharedPartsChanged)
{
    // [GIVEN] An instrument, stave sharing off
    addPart(u"A");
    createModel();

    // [WHEN] The score turns on stave sharing
    m_score->style().set(Sid::enableStaveSharing, true);
    m_sharedPartsChanged.notify();

    // [THEN] The panel follows
    EXPECT_TRUE(m_model->isStaveSharingEnabled());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, ToggleHideEmptyStaves)
{
    // [GIVEN] An instrument, empty staves shown
    addPart(u"A");
    createModel();

    // [THEN] The style is changed in one undoable step
    {
        InSequence seq;
        EXPECT_CALL(*m_undoStack, prepareChanges(_));
        EXPECT_CALL(*m_style, setStyleValue(StyleId::hideEmptyStaves, _));
        EXPECT_CALL(*m_undoStack, commitChanges());
    }

    // [WHEN] Empty staves are hidden
    m_model->toggleHideEmptyStaves(true);

    // [THEN] The panel follows
    EXPECT_TRUE(m_model->isHideEmptyStavesEnabled());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, ToggleHideEmptyStaves_Unchanged)
{
    // [GIVEN] An instrument, empty staves shown
    addPart(u"A");
    createModel();

    // [THEN] Nothing changes
    EXPECT_CALL(*m_undoStack, prepareChanges(_)).Times(0);
    EXPECT_CALL(*m_style, setStyleValue(_, _)).Times(0);

    // [WHEN] Empty staves are shown
    m_model->toggleHideEmptyStaves(false);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, ToggleStaveSharing)
{
    // [GIVEN] An instrument, stave sharing off
    addPart(u"A");
    createModel();

    // [THEN] The score turns on stave sharing
    EXPECT_CALL(*m_parts, toggleStaveSharing(true)).WillOnce(InvokeWithoutArgs([this]() {
        m_score->style().set(Sid::enableStaveSharing, true);
    }));

    // [WHEN] Stave sharing is turned on
    m_model->toggleStaveSharing(true);

    // [THEN] The panel follows
    EXPECT_TRUE(m_model->isStaveSharingEnabled());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, ChangeVisibilityOfSelectedRows)
{
    // [GIVEN] Three instruments, A and B selected
    const Part* a = addPart(u"A");
    const Part* b = addPart(u"B");
    const Part* c = addPart(u"C");
    createModel(); // [A:0] A B C
    selectRows({ row(1), row(2) });

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] A and B are hidden, and the score reports changed instruments meanwhile
    EXPECT_CALL(*m_parts, setPartVisible(a->id(), false)).WillOnce(InvokeWithoutArgs([this]() {
        m_partsNotifier.changed();
    }));
    EXPECT_CALL(*m_parts, setPartVisible(b->id(), false));
    EXPECT_CALL(*m_parts, setPartVisible(c->id(), _)).Times(0);

    // [WHEN] The selected rows are hidden
    m_model->changeVisibilityOfSelectedRows(false);

    // [THEN] The panel keeps its rows
    EXPECT_FALSE(item(1)->isVisible());
    EXPECT_FALSE(item(2)->isVisible());
    EXPECT_TRUE(item(3)->isVisible());
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetSelectedSharedGroupsCombined)
{
    // [GIVEN] An instrument and a shared-staves group that isn't combined, the group selected
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    Part* sharedPart = m_score->partById(s->id());
    sharedPart->setProperty(Pid::SHARED_PART_ENABLED, false);
    m_score->style().set(Sid::enableStaveSharing, true);
    createModel(); // [A:0] A S
    m_model->selectRow(row(2));

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] The group is combined, and the score reports changed instruments meanwhile
    EXPECT_CALL(*m_parts, setSharedPartEnabled(s->id(), true)).WillOnce(InvokeWithoutArgs([this, sharedPart]() {
        sharedPart->setProperty(Pid::SHARED_PART_ENABLED, true);
        m_scoreChanges.send(ScoreChanges());
        m_partsNotifier.changed();
    }));

    // [WHEN] The selected groups are combined
    m_model->setSelectedSharedGroupsCombined(true);

    // [THEN] The panel keeps its rows, and the group row follows the score
    EXPECT_TRUE(sharedPartItem(2)->isCombined());
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetExpanded_KeptOnReload)
{
    // [GIVEN] Two instruments and a combined shared-staves group, all collapsed
    addPart(u"A");
    addPart(u"B");
    addSharedPart(u"S");
    m_score->style().set(Sid::enableStaveSharing, true);
    createModel(); // [A:0] A B S

    EXPECT_FALSE(item(1)->isExpanded());
    EXPECT_FALSE(item(3)->isExpanded());

    // [WHEN] A and the group are expanded
    m_model->setExpanded(row(1), true);
    m_model->setExpanded(row(3), true);

    // [THEN] Both are open
    EXPECT_TRUE(item(1)->isExpanded());
    EXPECT_TRUE(item(3)->isExpanded());

    std::vector<int> reportedRows;
    QObject::connect(m_model, &LayoutPanelTreeModel::expandedChanged, m_model, [&reportedRows](const QModelIndex& index) {
        reportedRows.push_back(index.row());
    });

    // [WHEN] The panel reloads
    m_partsNotifier.changed();

    // [THEN] Both are still open, and B is still collapsed
    EXPECT_TRUE(item(1)->isExpanded());
    EXPECT_FALSE(item(2)->isExpanded());
    EXPECT_TRUE(item(3)->isExpanded());

    // [THEN] Only they are reported, so that the view shows their rows again
    EXPECT_EQ(reportedRows, (std::vector<int> { 1, 3 }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetExpanded_NotExpandable)
{
    // [GIVEN] An instrument and a shared-staves group that isn't combined
    addPart(u"A");
    addSharedPart(u"S");
    createModel(); // [A:0] A S

    // [WHEN] The group is collapsed
    m_model->setExpanded(row(2), false);

    // [THEN] It stays open
    EXPECT_TRUE(item(2)->isExpanded());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetAllExpanded)
{
    // [GIVEN] An instrument and two combined shared-staves groups
    addPart(u"A");
    addSharedPart(u"S");
    addSharedPart(u"T");
    m_score->style().set(Sid::enableStaveSharing, true);
    createModel(); // [A:0] A S T

    // [WHEN] Everything is expanded
    m_model->setAllExpanded(true);

    // [THEN] The instrument and both groups are open
    EXPECT_TRUE(item(1)->isExpanded());
    EXPECT_TRUE(item(2)->isExpanded());
    EXPECT_TRUE(item(3)->isExpanded());

    // [WHEN] Everything is collapsed
    m_model->setAllExpanded(false);

    // [THEN] All three are collapsed
    EXPECT_FALSE(item(1)->isExpanded());
    EXPECT_FALSE(item(2)->isExpanded());
    EXPECT_FALSE(item(3)->isExpanded());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RestoreNavigation_AfterExpanding)
{
    // [GIVEN] An instrument, and keyboard focus on a control
    addPart(u"A");
    createModel(); // [A:0] A
    focusNavigationControl({ 2, 1 });

    // [WHEN] The instrument is expanded
    m_model->setExpanded(row(1), true);

    // [THEN] The control is focused again once the view is relaid out
    EXPECT_CALL(*m_navigation, requestActivateByIndex("Section", "Panel", m_focusedControlIndex)).Times(1);
    m_model->restoreNavigation();

    Mock::VerifyAndClearExpectations(m_navigation.get());

    // [THEN] Only once
    EXPECT_CALL(*m_navigation, requestActivateByIndex(_, _, _)).Times(0);
    m_model->restoreNavigation();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RestoreNavigation_NothingChanged)
{
    // [GIVEN] An expanded instrument, and keyboard focus on a control
    addPart(u"A");
    createModel(); // [A:0] A
    m_model->setExpanded(row(1), true);
    focusNavigationControl({ 2, 1 });

    // [WHEN] The instrument is expanded again
    m_model->setExpanded(row(1), true);

    // [THEN] There's nothing to bring back
    EXPECT_CALL(*m_navigation, requestActivateByIndex(_, _, _)).Times(0);
    m_model->restoreNavigation();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RestoreNavigation_AfterExpandingAll)
{
    // [GIVEN] An instrument, and keyboard focus on a control, e.g. in the menu
    addPart(u"A");
    createModel(); // [A:0] A
    focusNavigationControl({ 2, 1 });

    // [WHEN] Everything is expanded
    m_model->setAllExpanded(true);

    // [THEN] There's nothing to bring back: no row's own control was used
    EXPECT_CALL(*m_navigation, requestActivateByIndex(_, _, _)).Times(0);
    m_model->restoreNavigation();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, AddInstruments)
{
    // [GIVEN] An instrument
    addPart(u"A");
    createModel();

    // [THEN] The instruments dialog is requested
    EXPECT_CALL(*m_dispatcher, dispatch(Field(&muse::rcommand::Request::command, INSTRUMENTS_SELECT_COMMAND), _))
    .WillOnce([](const muse::rcommand::Request& request, bool) {
        return async::make_promise<muse::rcommand::Response>([request](auto resolve) {
            return resolve(muse::rcommand::make_response(request, make_ok()));
        });
    });

    // [WHEN] Instruments are added
    m_model->addInstruments();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, AddInstrumentsKeyboardShortcut)
{
    // [GIVEN] The instruments dialog has two shortcuts
    muse::shortcuts::Shortcut shortcut;
    shortcut.sequences = { "I", "Shift+I" };
    ON_CALL(*m_shortcuts, shortcut(INSTRUMENTS_SELECT_COMMAND)).WillByDefault(ReturnRef(shortcut));

    addPart(u"A");
    createModel();

    // [THEN] The panel shows the first one
    EXPECT_EQ(m_model->addInstrumentsKeyboardShortcut(), QString("I"));

    // [WHEN] The shortcuts are removed
    std::shared_ptr<int> shortcutChanges = countEmits(&LayoutPanelTreeModel::addInstrumentsKeyboardShortcutChanged);
    shortcut.sequences.clear();
    m_shortcutsChanged.notify();

    // [THEN] The panel shows none
    EXPECT_EQ(*shortcutChanges, 1);
    EXPECT_TRUE(m_model->addInstrumentsKeyboardShortcut().isEmpty());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, UngroupSharedGroup)
{
    // [GIVEN] An instrument and a shared-staves group
    addPart(u"A");
    const Part* s = addSharedPart(u"S");
    createModel();

    // [THEN] The group is removed from the main score
    EXPECT_CALL(*m_masterParts, ungroupSharedPart(s->id())).Times(1);

    // [WHEN] The group is ungrouped
    m_model->ungroupSharedGroup(s->id().toQString());
}
