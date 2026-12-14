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

#include "layoutpaneltestutils.h"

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

    void setMarkingsBelowBottomStaff(bool below)
    {
        m_score->style().set(Sid::systemObjectsBelowBottomStaff, below);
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

    //! E.g. "Markings (Flute)", "Flute", "Winds": a group's rows are in groups()
    Rows topLevelRows() const
    {
        return rowNames(topLevelItems());
    }

    SharedGroups groups() const
    {
        return groupRows(topLevelItems());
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

    QList<AbstractLayoutPanelTreeItem*> topLevelItems() const
    {
        QList<AbstractLayoutPanelTreeItem*> items;
        for (int r = 0; r < rowCount(); ++r) {
            items << item(r);
        }

        return items;
    }

    std::vector<EngravingItem*> m_textElements;
};
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_BuildsRowsInScoreOrder)
{
    // [GIVEN] Flute with two staves and Oboe, system markings above Flute and Oboe
    const Part* flute = addPart(u"Flute", 2);
    const Part* oboe = addPart(u"Oboe");
    addSystemObjects(oboe->staff(0));

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] Each instrument has a markings row above it
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Markings (Oboe)", "Oboe" }));

    // [THEN] An instrument row has its staves, then the "add staff" row
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(childItem(1, 0)->id(), flute->staff(0)->id());
    EXPECT_EQ(childItem(1, 1)->id(), flute->staff(1)->id());
    EXPECT_FALSE(m_model->isEmpty());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_MarkingsBelowBottomStaff)
{
    // [GIVEN] Flute, and Oboe with two staves, system markings on the top staff and below the bottom staff
    addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe", 2);
    addSystemObjects(oboe->staff(1), true);

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] The markings row is below Oboe
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Markings (Oboe, staff 2)" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_EndsActiveDrag)
{
    // [GIVEN] An instrument being dragged
    addPart(u"Flute");
    addPart(u"Oboe");
    createModel(); // Markings (Flute), Flute, Oboe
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
    // [GIVEN] Flute, and Oboe in a shared-staves group
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    addToSharedPart(winds, oboe);

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] The group has its own row, with Oboe's row but no staff rows of its own
    ASSERT_EQ(rowCount(), 3);
    EXPECT_EQ(item(2)->type(), ItemType::SHARED_PART);
    EXPECT_EQ(item(2)->id(), winds->id());
    EXPECT_EQ(childTypes(2), (ItemTypes { ItemType::PART }));
    EXPECT_EQ(childItem(2, 0)->id(), oboe->id());

    // [THEN] Flute has the "add staff" row, Oboe only its staff
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(childTypes(childItem(2, 0)), (ItemTypes { ItemType::STAFF }));

    // [THEN] Oboe's staff is the last child
    EXPECT_TRUE(childItem(2, 0)->childAtRow(0)->isLastChild());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SharedPartsChanged_FirstMemberLeaves_OthersStay)
{
    // [GIVEN] Flute, and Oboe and Clarinet in a shared-staves group
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    createModel(); // Markings (Flute), Flute, Winds [Oboe, Clarinet]

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] Oboe leaves the group on the score
    toSharedPart(m_score->partById(winds->id()))->removeOriginPart(m_score->partById(oboe->id()));
    m_sharedPartsChanged.notify();

    // [THEN] Oboe moves out after the group and gets the "add staff" row, Clarinet stays in it, without reloading the panel
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds", "Oboe" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Clarinet" } } }));
    EXPECT_EQ(childTypes(3), (ItemTypes { ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SharedPartsChanged_InstrumentJoinsGroup)
{
    // [GIVEN] Flute, an empty shared-staves group, then Oboe
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    createModel(); // Markings (Flute), Flute, Winds, Oboe

    // [WHEN] Oboe joins the group on the score
    addToSharedPart(winds, oboe);
    m_sharedPartsChanged.notify();

    // [THEN] Oboe is in the group, without the "add staff" row
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe" } } }));
    EXPECT_EQ(childTypes(childItem(2, 0)), (ItemTypes { ItemType::STAFF }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_MarkingsInsideSharedGroup)
{
    // [GIVEN] Flute, and Oboe and Clarinet in a shared-staves group, system markings above Clarinet
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    addSystemObjects(clarinet->staff(0));

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] The markings row sits inside the group
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe", "Markings (Clarinet)", "Clarinet" } } }));

    // [THEN] Oboe and Clarinet both belong to the group, Clarinet as its last row
    const PartTreeItem* oboeItem = qobject_cast<const PartTreeItem*>(childItem(2, 0));
    const PartTreeItem* clarinetItem = qobject_cast<const PartTreeItem*>(childItem(2, 2));
    ASSERT_TRUE(oboeItem && clarinetItem);

    EXPECT_EQ(oboeItem->sharedGroupHeader(), item(2));
    EXPECT_EQ(clarinetItem->sharedGroupHeader(), item(2));
    EXPECT_TRUE(clarinetItem->isLastChild());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_PartScore)
{
    // [GIVEN] A part score with Clarinet, then Flute, and no Oboe; system markings above Oboe
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    addSystemObjects(oboe->staff(0));
    showPartScore({ clarinet, flute });

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] The instruments follow the part score's order, Oboe is hidden, and there are no markings rows
    EXPECT_EQ(topLevelRows(), (Rows { "Clarinet", "Flute" }));
    EXPECT_TRUE(m_model->hasHiddenOtherInstruments());
    EXPECT_FALSE(m_model->isMasterScore());
    EXPECT_FALSE(m_model->isAddingSystemMarkingsAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_PartScoreWithoutSharedStaves)
{
    // [GIVEN] A part score with Flute and Oboe; in the main score, Oboe is combined onto shared staves
    const Part* flute = addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    addToSharedPart(winds, oboe);
    m_score->style().set(Sid::enableStaveSharing, true);
    showPartScore({ flute, oboe });

    // [WHEN] The panel is loaded
    createModel();

    // [THEN] There's no group row, and nothing is hidden
    EXPECT_EQ(topLevelRows(), (Rows { "Flute", "Oboe" }));
    EXPECT_FALSE(m_model->hasHiddenOtherInstruments());

    // [THEN] Oboe isn't in a group
    const PartTreeItem* oboeItem = qobject_cast<const PartTreeItem*>(item(1));
    ASSERT_TRUE(oboeItem);
    EXPECT_EQ(oboeItem->sharedGroupHeader(), nullptr);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, ShowOtherInstruments)
{
    // [GIVEN] A part score with Clarinet, then Flute, and no Oboe
    const Part* flute = addPart(u"Flute");
    addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    showPartScore({ clarinet, flute });
    createModel(); // Clarinet, Flute

    std::shared_ptr<int> hiddenChanges = countEmits(&LayoutPanelTreeModel::hasHiddenOtherInstrumentsChanged);

    // [WHEN] The other instruments are shown
    m_model->showOtherInstruments();

    // [THEN] Oboe is listed last
    EXPECT_EQ(topLevelRows(), (Rows { "Clarinet", "Flute", "Oboe" }));
    EXPECT_FALSE(m_model->hasHiddenOtherInstruments());
    EXPECT_EQ(*hiddenChanges, 1);

    // [THEN] Oboe can't get a staff
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(childTypes(2), (ItemTypes { ItemType::STAFF }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, ShowOtherInstruments_KeptOnReload)
{
    // [GIVEN] A part score with Flute, and no Oboe; Oboe is shown
    const Part* flute = addPart(u"Flute");
    addPart(u"Oboe");
    showPartScore({ flute });
    createModel();
    m_model->showOtherInstruments(); // Flute, Oboe

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] The part score's instruments change
    m_partsNotifier.changed();

    // [THEN] The panel reloads, and Oboe stays listed
    EXPECT_EQ(*resets, 1);
    EXPECT_EQ(topLevelRows(), (Rows { "Flute", "Oboe" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, ShowOtherInstruments_ResetOnNotationChanged)
{
    // [GIVEN] A part score with Flute, and no Oboe; Oboe is shown
    const Part* flute = addPart(u"Flute");
    addPart(u"Oboe");
    showPartScore({ flute });
    createModel();
    m_model->showOtherInstruments(); // Flute, Oboe

    // [WHEN] Another score becomes current
    m_currentNotationChanged.notify();

    // [THEN] Oboe is hidden again
    EXPECT_EQ(topLevelRows(), Rows { "Flute" });
    EXPECT_TRUE(m_model->hasHiddenOtherInstruments());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, Load_ReadsScoreSettings)
{
    // [GIVEN] A score with stave sharing on and empty staves hidden
    addPart(u"Flute");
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
    addPart(u"Flute");
    createModel(); // Markings (Flute), Flute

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
    addPart(u"Flute");
    addPart(u"Oboe");
    addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet

    std::shared_ptr<int> downChanges = countEmits(&LayoutPanelTreeModel::isMovingDownAvailableChanged);

    // [WHEN] Flute is selected
    m_model->selectRow(row(1));

    // [THEN] It can only move down, since the top markings row stays first
    EXPECT_FALSE(m_model->isMovingUpAvailable());
    EXPECT_TRUE(m_model->isMovingDownAvailable());

    // [WHEN] Oboe is selected
    m_model->selectRow(row(2));

    // [THEN] It can move both ways
    EXPECT_TRUE(m_model->isMovingUpAvailable());
    EXPECT_TRUE(m_model->isMovingDownAvailable());

    // [WHEN] Clarinet is selected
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
    addPart(u"Flute", 3);
    createModel(); // Markings (Flute), Flute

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
    addPart(u"Flute");
    addPart(u"Oboe");
    addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet

    // [WHEN] Oboe and Clarinet are selected
    selectRows({ row(2), row(3) });

    // [THEN] They can only move up
    EXPECT_TRUE(m_model->isMovingUpAvailable());
    EXPECT_FALSE(m_model->isMovingDownAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsMovingUpAndDownAvailable_MarkingsAndInstrument)
{
    // [GIVEN] Three instruments, system markings above Flute and Oboe
    addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    addPart(u"Clarinet");
    addSystemObjects(oboe->staff(0));
    createModel(); // Markings (Flute), Flute, Markings (Oboe), Oboe, Clarinet

    // [WHEN] The markings row above Oboe and Oboe are selected
    selectRows({ row(2), row(3) });

    // [THEN] Rows of different kinds can't move together
    EXPECT_FALSE(m_model->isMovingUpAvailable());
    EXPECT_FALSE(m_model->isMovingDownAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsMovingUpAndDownAvailable_InstrumentBetween)
{
    // [GIVEN] Four instruments
    addPart(u"Flute");
    addPart(u"Oboe");
    addPart(u"Clarinet");
    addPart(u"Bassoon");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet, Bassoon

    // [THEN] Nothing is sent to the score
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] Oboe and Bassoon are selected
    selectRows({ row(2), row(4) });

    // [THEN] They can't move, as Clarinet between them would move too
    EXPECT_FALSE(m_model->isMovingUpAvailable());
    EXPECT_FALSE(m_model->isMovingDownAvailable());

    // [WHEN] They are moved up
    m_model->moveSelectedRowsUp();

    // [THEN] Nothing moves
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Clarinet", "Bassoon" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsMovingUpAndDownAvailable_MarkingsBetween)
{
    // [GIVEN] Three instruments, system markings above Flute and Clarinet
    addPart(u"Flute");
    addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    addSystemObjects(clarinet->staff(0));
    createModel(); // Markings (Flute), Flute, Oboe, Markings (Clarinet), Clarinet

    // [WHEN] Oboe and Clarinet are selected
    selectRows({ row(2), row(4) });

    // [THEN] They can move up, with the markings row between them
    EXPECT_TRUE(m_model->isMovingUpAvailable());
    EXPECT_FALSE(m_model->isMovingDownAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsRemovingAvailable_RootRows)
{
    // [GIVEN] Two instruments, system markings above Flute and Oboe
    addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    addSystemObjects(oboe->staff(0));
    createModel(); // Markings (Flute), Flute, Markings (Oboe), Oboe

    // [THEN] Nothing selected, nothing to remove
    EXPECT_FALSE(m_model->isRemovingAvailable());

    // [THEN] The top markings row can't be removed
    m_model->selectRow(row(0));
    EXPECT_FALSE(m_model->isRemovingAvailable());

    // [THEN] Other markings rows can
    m_model->selectRow(row(2));
    EXPECT_TRUE(m_model->isRemovingAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsRemovingAvailable_Staves)
{
    // [GIVEN] Flute with two staves, and Oboe with one
    addPart(u"Flute", 2);
    addPart(u"Oboe");
    createModel(); // Markings (Flute), Flute, Oboe

    // [THEN] One of Flute's staves can be removed
    m_model->selectRow(childRow(1, 0));
    EXPECT_TRUE(m_model->isRemovingAvailable());

    // [THEN] Not all of them
    selectRows({ childRow(1, 0), childRow(1, 1) });
    EXPECT_FALSE(m_model->isRemovingAvailable());

    // [THEN] Not Oboe's only staff
    m_model->selectRow(childRow(2, 0));
    EXPECT_FALSE(m_model->isRemovingAvailable());

    // [THEN] Not the "add staff" row
    m_model->selectRow(childRow(1, 2));
    EXPECT_FALSE(m_model->isRemovingAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsRemovingAvailable_DifferentParents)
{
    // [GIVEN] Flute with two staves, Oboe and Clarinet in a shared-staves group, then Bassoon
    addPart(u"Flute", 2);
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    addPart(u"Bassoon");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    createModel(); // Markings (Flute), Flute, Winds [Oboe, Clarinet], Bassoon

    // [WHEN] A staff of Flute and the instrument Bassoon are selected
    selectRows({ childRow(1, 0), row(3) });

    // [THEN] They can be removed together: each parent decides about its own rows
    EXPECT_TRUE(m_model->isRemovingAvailable());

    // [WHEN] Both staves of Flute and the instrument Bassoon are selected
    selectRows({ childRow(1, 0), childRow(1, 1), row(3) });

    // [THEN] They can't: Flute would have no staves left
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
    // [GIVEN] Flute with two staves, Oboe and Clarinet in a shared-staves group, then Bassoon
    const Part* flute = addPart(u"Flute", 2);
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    const Part* bassoon = addPart(u"Bassoon");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    createModel(); // Markings (Flute), Flute, Winds [Oboe, Clarinet], Bassoon

    // [THEN] Flute's staff and Bassoon are removed in one step
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { IDList { bassoon->id() }, IDList { flute->staff(0)->id() }, {} })).Times(1);

    // [WHEN] Flute's first staff and Bassoon are removed
    selectRows({ childRow(1, 0), row(3) });
    m_model->removeSelectedRows();

    // [THEN] Their rows are gone
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe", "Clarinet" } } }));
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));

    // [THEN] The group goes with all its instruments, Oboe only once
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { IDList { winds->id(), oboe->id(), clarinet->id() }, {}, {} })).Times(1);

    // [WHEN] The group and Oboe are removed
    selectRows({ row(2), childRow(2, 0) });
    m_model->removeSelectedRows();

    // [THEN] The group's row is gone
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_WithoutParts)
{
    // [GIVEN] Two instruments, no part scores
    addPart(u"Flute");
    addPart(u"Oboe");
    createModel(); // Markings (Flute), Flute, Oboe

    std::shared_ptr<int> emptyChanges = countEmits(&LayoutPanelTreeModel::isEmptyChanged);

    // [THEN] Oboe is removed without asking
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(0);
    EXPECT_CALL(*m_masterParts, removeItems(_)).Times(1);

    // [WHEN] Oboe is removed
    m_model->selectRow(row(2));
    m_model->removeSelectedRows();

    // [THEN] Its row is gone
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute" }));
    EXPECT_EQ(*emptyChanges, 1);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_WithParts_Confirmed)
{
    // [GIVEN] Two instruments and a part score
    addPart(u"Flute");
    addPart(u"Oboe");
    addExcerpt();
    createModel(); // Markings (Flute), Flute, Oboe

    ON_CALL(*m_interactive, buttonData(_)).WillByDefault([](IInteractive::Button button) {
        return IInteractive::ButtonData(button, "");
    });

    // [THEN] The user is asked, and says yes
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _))
    .WillOnce(Return(dialogResult(IInteractive::Button::Yes)));
    EXPECT_CALL(*m_masterParts, removeItems(_)).Times(1);

    // [WHEN] Oboe is removed
    m_model->selectRow(row(2));
    m_model->removeSelectedRows();
    async::processMessages(); // the answer

    // [THEN] Its row is gone
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_WithParts_Declined)
{
    // [GIVEN] Two instruments and a part score
    addPart(u"Flute");
    addPart(u"Oboe");
    addExcerpt();
    createModel(); // Markings (Flute), Flute, Oboe

    ON_CALL(*m_interactive, buttonData(_)).WillByDefault([](IInteractive::Button button) {
        return IInteractive::ButtonData(button, "");
    });

    // [THEN] The user is asked, and says no
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _))
    .WillOnce(Return(dialogResult(IInteractive::Button::No)));
    EXPECT_CALL(*m_masterParts, removeItems(_)).Times(0);

    // [WHEN] Oboe is removed
    m_model->selectRow(row(2));
    m_model->removeSelectedRows();
    async::processMessages(); // the answer

    // [THEN] Its row stays
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_MarkingsAndStavesWithParts)
{
    // [GIVEN] Flute with two staves and Oboe, system markings above Flute and Oboe, and a part score
    const Part* flute = addPart(u"Flute", 2);
    const Part* oboe = addPart(u"Oboe");
    addSystemObjects(oboe->staff(0));
    addExcerpt();
    createModel(); // Markings (Flute), Flute, Markings (Oboe), Oboe

    // [THEN] Markings and staves are removed without asking
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(0);
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { {}, {}, { oboe->staff(0)->id() } })).Times(1);
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { {}, { flute->staff(0)->id() }, {} })).Times(1);

    // [WHEN] The markings row above Oboe is removed
    m_model->selectRow(row(2));
    m_model->removeSelectedRows();

    // [THEN] Its row is gone
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe" }));

    // [WHEN] Flute's first staff is removed
    m_model->selectRow(childRow(1, 0));
    m_model->removeSelectedRows();

    // [THEN] Its row is gone
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_NotAvailable)
{
    // [GIVEN] Two instruments
    addPart(u"Flute");
    addPart(u"Oboe");
    createModel(); // Markings (Flute), Flute, Oboe

    // [THEN] Nothing is removed
    EXPECT_CALL(*m_masterParts, removeItems(_)).Times(0);

    // [WHEN] The top markings row is removed
    m_model->selectRow(row(0));
    m_model->removeSelectedRows();

    // [THEN] All rows stay
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_ScoreRemovesMarkings)
{
    // [GIVEN] Three instruments, system markings above Flute and Oboe
    addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    addPart(u"Clarinet");
    addSystemObjects(oboe->staff(0));
    createModel(); // Markings (Flute), Flute, Markings (Oboe), Oboe, Clarinet

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] Removing Clarinet also removes Oboe's markings from the score
    EXPECT_CALL(*m_masterParts, removeItems(_)).WillOnce(InvokeWithoutArgs([this, oboe]() {
        removeSystemObjects(oboe->staff(0));
        m_systemObjectStavesChanged.notify();
    }));

    // [WHEN] Clarinet is removed
    m_model->selectRow(row(4));
    m_model->removeSelectedRows();

    // [THEN] The markings row above Oboe follows the score without reloading the panel
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe" }));
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_NotAdjacent)
{
    // [GIVEN] Three instruments
    const Part* flute = addPart(u"Flute");
    addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet

    // [THEN] They are removed in one step
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { { flute->id(), clarinet->id() }, {}, {} })).Times(1);

    // [WHEN] Flute and Clarinet are removed
    selectRows({ row(1), row(3) });
    m_model->removeSelectedRows();

    // [THEN] Only their rows are gone
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Oboe" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RemoveSelectedRows_NotAdjacent_Confirmed)
{
    // [GIVEN] Three instruments and a part score
    const Part* flute = addPart(u"Flute");
    addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    addExcerpt();
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet

    ON_CALL(*m_interactive, buttonData(_)).WillByDefault([](IInteractive::Button button) {
        return IInteractive::ButtonData(button, "");
    });

    // [THEN] The user is asked, says yes, and they are removed in one step
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _))
    .WillOnce(Return(dialogResult(IInteractive::Button::Yes)));
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { { flute->id(), clarinet->id() }, {}, {} })).Times(1);

    // [WHEN] Flute and Clarinet are removed
    selectRows({ row(1), row(3) });
    m_model->removeSelectedRows();
    async::processMessages(); // the answer

    // [THEN] Only their rows are gone
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Oboe" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RowContextMenuItems_Instruments)
{
    // [GIVEN] Two instruments
    addPart(u"Flute");
    addPart(u"Oboe");
    createModel(); // Markings (Flute), Flute, Oboe

    // [WHEN] Oboe is selected
    m_model->selectRow(row(2));

    // [THEN] It can be removed, or moved into a new group
    EXPECT_EQ(rowContextMenuTitles(), (QStringList { QString("Remove instrument(s)"), QString("Move to shared stave group") }));
    EXPECT_EQ(moveToGroupMenuTitles(), QStringList { QString("New group with instrument(s)") });
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RowContextMenuItems_Markings)
{
    // [GIVEN] Two instruments, system markings above Flute and Oboe
    addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    addSystemObjects(oboe->staff(0));
    createModel(); // Markings (Flute), Flute, Markings (Oboe), Oboe

    // [WHEN] The markings row above Oboe is selected
    m_model->selectRow(row(2));

    // [THEN] The markings can be removed
    EXPECT_EQ(rowContextMenuTitles(), QStringList { QString("Remove system markings") });

    // [WHEN] The markings row and Oboe are selected
    selectRows({ row(2), row(3) });

    // [THEN] Both can be removed, and Oboe moved into a group; the markings stay
    EXPECT_EQ(rowContextMenuTitles(), (QStringList { QString("Remove selected"), QString("Move to shared stave group") }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RowContextMenuItems_NoMenu)
{
    // [GIVEN] Flute with two staves, then Oboe in a shared-staves group
    addPart(u"Flute", 2);
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    addToSharedPart(winds, oboe);
    createModel(); // Markings (Flute), Flute, Winds [Oboe]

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
    // [GIVEN] Two instruments, Oboe selected
    addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    createModel(); // Markings (Flute), Flute, Oboe
    m_model->selectRow(row(2));

    // [THEN] Oboe is removed
    EXPECT_CALL(*m_masterParts, removeItems(ItemsRemoval { { oboe->id() }, {}, {} })).Times(1);

    // [WHEN] "Remove instrument(s)" is chosen
    m_model->handleRowContextMenuItem(QString("remove"));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RowContextMenuItems_MoveToGroup)
{
    // [GIVEN] Flute, then Oboe in group Winds, then Clarinet in group Reeds, then Piano with two staves
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* reeds = addSharedPart(u"Reeds");
    const Part* clarinet = addPart(u"Clarinet");
    addPart(u"Piano", 2);

    addToSharedPart(winds, oboe);
    addToSharedPart(reeds, clarinet);

    createModel(); // Markings (Flute), Flute, Winds [Oboe], Reeds [Clarinet], Piano

    // [WHEN] Flute is selected
    m_model->selectRow(row(1));

    // [THEN] It can be moved into either group
    EXPECT_EQ(rowContextMenuTitles(), (QStringList { QString("Remove instrument(s)"), QString("Move to shared stave group") }));
    EXPECT_EQ(moveToGroupMenuIds(), (QStringList { moveToGroupMenuId(winds), moveToGroupMenuId(reeds) }));

    // [THEN] A new group comes after the groups, below a separator
    const QStringList titles = moveToGroupMenuTitles();
    ASSERT_EQ(titles.size(), 4);
    EXPECT_EQ(titles.at(2), QString());

    // [WHEN] Oboe is selected
    m_model->selectRow(childRow(2, 0));

    // [THEN] Not into its own group
    EXPECT_EQ(moveToGroupMenuIds(), QStringList { moveToGroupMenuId(reeds) });

    // [WHEN] Flute and Oboe are selected
    selectRows({ row(1), childRow(2, 0) });

    // [THEN] Into either group, as they aren't all in Winds
    EXPECT_EQ(moveToGroupMenuIds(), (QStringList { moveToGroupMenuId(winds), moveToGroupMenuId(reeds) }));

    // [WHEN] Oboe and Piano are selected
    selectRows({ childRow(2, 0), row(4) });

    // [THEN] Not into Winds: Piano can't share staves, and Oboe is already in Winds
    EXPECT_EQ(moveToGroupMenuIds(), QStringList { moveToGroupMenuId(reeds) });
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RowContextMenuItems_MoveToGroup_PartScore)
{
    // [GIVEN] A part score with Flute and Oboe; in the main score, Oboe is in a group
    const Part* flute = addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    addToSharedPart(winds, oboe);
    showPartScore({ flute, oboe });
    createModel(); // Flute, Oboe

    // [WHEN] Flute is selected
    m_model->selectRow(row(0));

    // [THEN] Groups aren't offered in part scores
    EXPECT_EQ(rowContextMenuTitles(), QStringList { QString("Remove instrument(s)") });
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, RowContextMenuItems_RemoveDisabled)
{
    // [GIVEN] A part score with Flute, and no Oboe; Oboe is shown
    const Part* flute = addPart(u"Flute");
    addPart(u"Oboe");
    showPartScore({ flute });
    createModel();
    m_model->showOtherInstruments(); // Flute, Oboe

    // [WHEN] Flute is selected
    m_model->selectRow(row(0));

    // [THEN] It can be removed
    EXPECT_TRUE(m_model->rowContextMenuItems().at(0).toMap().value("enabled").toBool());

    // [WHEN] Oboe is selected
    m_model->selectRow(row(1));

    // [THEN] Remove is offered, but disabled
    EXPECT_EQ(rowContextMenuTitles(), QStringList { QString("Remove instrument(s)") });
    EXPECT_FALSE(m_model->rowContextMenuItems().at(0).toMap().value("enabled").toBool());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, HandleRowContextMenuItem_MoveToGroup)
{
    // [GIVEN] Flute, then Oboe in group Winds, then Clarinet
    const Part* flute = addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addToSharedPart(winds, oboe);
    m_score->style().set(Sid::enableStaveSharing, true);

    createModel(); // Markings (Flute), Flute, Winds [Oboe], Clarinet

    // [THEN] Flute and Clarinet join Winds, in the panel's order
    EXPECT_CALL(*m_parts, movePartsToSharedPart(IDList { flute->id(), clarinet->id() }, winds->id())).Times(1);

    // [WHEN] Clarinet and Flute are selected, and Winds is chosen
    selectRows({ row(3), row(1) });
    m_model->handleRowContextMenuItem(moveToGroupMenuId(winds));

    // [THEN] Winds is open to show its new instruments
    EXPECT_TRUE(item(2)->isExpanded());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, HandleRowContextMenuItem_NewGroup)
{
    // [GIVEN] Three instruments, stave sharing off
    const Part* flute = addPart(u"Flute");
    addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet

    // [THEN] Flute and Clarinet form a group, in the panel's order, without a separate stave sharing toggle
    EXPECT_CALL(*m_parts, toggleStaveSharing(_)).Times(0);
    EXPECT_CALL(*m_parts, movePartsToNewSharedPart(IDList { flute->id(), clarinet->id() })).WillOnce(InvokeWithoutArgs([this]() {
        return static_cast<const SharedPart*>(addSharedPart(u"Brass"));
    }));

    // [WHEN] Clarinet and Flute are selected, and a new group is chosen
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
    // [GIVEN] Piano with two staves, stave sharing off
    addPart(u"Piano", 2);
    createModel(); // Markings (Piano), Piano

    // [WHEN] Piano is selected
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
    // [GIVEN] Piano with two staves, then Flute, stave sharing on
    addPart(u"Piano", 2);
    const Part* flute = addPart(u"Flute");
    m_score->style().set(Sid::enableStaveSharing, true);
    createModel(); // Markings (Piano), Piano, Flute

    // [THEN] Only Flute forms the group
    EXPECT_CALL(*m_parts, movePartsToNewSharedPart(IDList { flute->id() })).Times(1);

    // [WHEN] Piano and Flute are selected, and a new group is chosen
    selectRows({ row(1), row(2) });
    m_model->handleRowContextMenuItem(QString("move-to-new-group"));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragEnter_StaffOutOfPart_NotMoved)
{
    // [GIVEN] Flute with two staves and Oboe, system markings above Flute and Oboe
    const Part* flute = addPart(u"Flute", 2);
    const Part* oboe = addPart(u"Oboe");
    addSystemObjects(oboe->staff(0));
    createModel(); // Markings (Flute), Flute, Markings (Oboe), Oboe

    // [THEN] Nothing is sent to the score
    EXPECT_CALL(*m_parts, reorderStaves(_)).Times(0);
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] A staff of Flute is dragged onto the markings row above Oboe, and dropped
    m_model->startActiveDrag(childRow(1, 0));
    dragEnter(row(2), LayoutPanelItemType::ON_ITEM);
    m_model->endActiveDrag();

    // [THEN] Nothing moves
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Markings (Oboe)", "Oboe" }));
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(childItem(1, 0)->id(), flute->staff(0)->id());
    EXPECT_EQ(childItem(1, 1)->id(), flute->staff(1)->id());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUpAndDown)
{
    // [GIVEN] Three instruments
    addPart(u"Flute");
    addPart(u"Oboe");
    addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet

    // [THEN] Each move is sent to the score
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(2);

    // [WHEN] Oboe is moved down
    m_model->selectRow(row(2));
    m_model->moveSelectedRowsDown();

    // [THEN] Oboe is last, and still selected
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Clarinet", "Oboe" }));
    EXPECT_TRUE(item(3)->isSelected());

    // [WHEN] Oboe is moved up
    m_model->moveSelectedRowsUp();

    // [THEN] Oboe is back between Flute and Clarinet
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Clarinet" }));
    EXPECT_TRUE(item(2)->isSelected());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUpAndDown_NotAvailable)
{
    // [GIVEN] Two instruments
    addPart(u"Flute");
    addPart(u"Oboe");
    createModel(); // Markings (Flute), Flute, Oboe

    // [THEN] Nothing is sent to the score
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] Flute is moved up and Oboe is moved down
    m_model->selectRow(row(1));
    m_model->moveSelectedRowsUp();
    m_model->selectRow(row(2));
    m_model->moveSelectedRowsDown();

    // [THEN] Nothing moves
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsDown_Staff)
{
    // [GIVEN] An instrument with two staves
    const Part* flute = addPart(u"Flute", 2);
    createModel(); // Markings (Flute), Flute

    // [THEN] Only the staff order is sent to the score
    EXPECT_CALL(*m_parts, reorderStaves(_)).Times(1);
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] The first staff is moved down
    m_model->selectRow(childRow(1, 0));
    m_model->moveSelectedRowsDown();

    // [THEN] It's the last staff, above the "add staff" row
    EXPECT_EQ(childItem(1, 1)->id(), flute->staff(0)->id());
    EXPECT_FALSE(m_model->isMovingDownAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, StartActiveDrag_CollapsedWhileDragged)
{
    // [GIVEN] An expanded instrument, and a shared-staves group that isn't combined, so it can't collapse
    addPart(u"Flute");
    addSharedPart(u"Winds");
    createModel(); // Markings (Flute), Flute, Winds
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
    addPart(u"Flute");
    addPart(u"Oboe");
    addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet

    // [THEN] Nothing is sent to the score while dragging
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] Flute is dragged down onto Oboe, then onto Clarinet
    m_model->startActiveDrag(row(1));
    dragEnter(row(2), LayoutPanelItemType::ON_ITEM);
    dragEnter(row(3), LayoutPanelItemType::ON_ITEM);

    Mock::VerifyAndClearExpectations(m_parts.get());

    // [THEN] The order is sent once, on drop
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(1);

    // [WHEN] Flute is dropped
    m_model->endActiveDrag();

    // [THEN] Flute is last
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Oboe", "Clarinet", "Flute" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, EndActiveDrag_WithoutMoves)
{
    // [GIVEN] Two instruments
    addPart(u"Flute");
    addPart(u"Oboe");
    createModel(); // Markings (Flute), Flute, Oboe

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
    addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addSystemObjects(oboe->staff(0));
    addSystemObjects(clarinet->staff(0));

    createModel(); // Markings (Flute), Flute, Markings (Oboe), Oboe, Markings (Clarinet), Clarinet

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] The score replaces Clarinet's markings with Oboe's
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(InvokeWithoutArgs([this, oboe]() {
        removeSystemObjects(oboe->staff(0));
        m_systemObjectStavesChanged.notify();
        return true;
    }));

    // [WHEN] The markings row above Oboe is moved down past Oboe, onto Clarinet's markings
    m_model->selectRow(row(2));
    m_model->moveSelectedRowsDown();

    // [THEN] One markings row is left above Clarinet, without reloading the panel
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Markings (Clarinet)", "Clarinet" }));
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragMarkingsBelowMarkedBottomStaff)
{
    // [GIVEN] Three instruments
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    // [GIVEN] System markings on Oboe and on the bottom instrument
    addSystemObjects(oboe->staff(0));
    addSystemObjects(clarinet->staff(0));
    createModel(); // Markings (Flute), Flute, Markings (Oboe), Oboe, Markings (Clarinet), Clarinet

    // [THEN] The score moves the markings
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(Invoke([&](const INotationParts::PartsLayout& layout) {
        EXPECT_THAT(layout.parts, ::testing::ElementsAre(
                        INotationParts::PartPlacement { flute->id() },
                        INotationParts::PartPlacement { oboe->id() },
                        INotationParts::PartPlacement { clarinet->id() }));
        EXPECT_THAT(layout.systemObjects, ::testing::UnorderedElementsAre(
                        INotationParts::SystemObjectsMove { oboe->staff(0)->id(), clarinet->staff(0)->id(), true },
                        INotationParts::SystemObjectsMove { clarinet->staff(0)->id(), clarinet->staff(0)->id(), false }));
        removeSystemObjects(oboe->staff(0));
        setMarkingsBelowBottomStaff(true);
        m_systemObjectStavesChanged.notify();
        return true;
    }));

    // [WHEN] The row is dragged
    m_model->startActiveDrag(row(2));
    dragEnter(row(5), LayoutPanelItemType::BELOW_ITEM);
    m_model->endActiveDrag();

    // [THEN] The panel shows one markings row, below Clarinet
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Clarinet", "Markings (Clarinet)" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragMarkingsAboveMarkedBottomStaff)
{
    // [GIVEN] Three instruments
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    // [GIVEN] System markings on Oboe and on Clarinet
    addSystemObjects(oboe->staff(0));
    addSystemObjects(clarinet->staff(0));
    createModel(); // Markings (Flute), Flute, Markings (Oboe), Oboe, Markings (Clarinet), Clarinet

    // [THEN] The score moves the markings
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(Invoke([&](const INotationParts::PartsLayout& layout) {
        EXPECT_THAT(layout.parts, ::testing::ElementsAre(
                        INotationParts::PartPlacement { flute->id() },
                        INotationParts::PartPlacement { oboe->id() },
                        INotationParts::PartPlacement { clarinet->id() }));
        EXPECT_THAT(layout.systemObjects, ::testing::UnorderedElementsAre(
                        INotationParts::SystemObjectsMove { oboe->staff(0)->id(), clarinet->staff(0)->id(), false },
                        INotationParts::SystemObjectsMove { clarinet->staff(0)->id(), clarinet->staff(0)->id(), false }));
        removeSystemObjects(oboe->staff(0));
        m_systemObjectStavesChanged.notify();
        return true;
    }));

    // [WHEN] The row is dragged
    m_model->startActiveDrag(row(2));
    dragEnter(row(4), LayoutPanelItemType::ON_ITEM);
    m_model->endActiveDrag();

    // [THEN] The panel shows one markings row, above Clarinet
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Markings (Clarinet)", "Clarinet" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragMarkingsBelowUnmarkedBottomStaff)
{
    // [GIVEN] Three instruments
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    Part* clarinet = addPart(u"Clarinet");

    // [GIVEN] System markings on Oboe only, with its measure numbers hidden
    m_score->style().set(Sid::measureNumberPlacementMode, MeasureNumberPlacement::ON_SYSTEM_OBJECT_STAVES);
    addSystemObjects(oboe->staff(0));
    createModel(); // Markings (Flute), Flute, Markings (Oboe), Oboe, Clarinet

    // [THEN] The score moves the markings
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(Invoke([&](const INotationParts::PartsLayout& layout) {
        EXPECT_THAT(layout.parts, ::testing::ElementsAre(
                        INotationParts::PartPlacement { flute->id() },
                        INotationParts::PartPlacement { oboe->id() },
                        INotationParts::PartPlacement { clarinet->id() }));
        EXPECT_THAT(layout.systemObjects, ::testing::UnorderedElementsAre(
                        INotationParts::SystemObjectsMove { oboe->staff(0)->id(), clarinet->staff(0)->id(), true }));
        removeSystemObjects(oboe->staff(0));
        addSystemObjects(clarinet->staff(0), true);
        // Oboe's are hidden, so only a row refreshed from Clarinet shows them
        clarinet->staff(0)->setProperty(Pid::SHOW_MEASURE_NUMBERS, AutoOnOff::ON);
        m_systemObjectStavesChanged.notify();
        return true;
    }));

    // [WHEN] The row is dragged
    const AbstractLayoutPanelTreeItem* dragged = item(2);
    ASSERT_EQ(dragged->type(), ItemType::SYSTEM_OBJECTS_LAYER);
    ASSERT_FALSE(dragged->isVisible());
    m_model->startActiveDrag(row(2));
    dragEnter(row(4), LayoutPanelItemType::BELOW_ITEM);
    m_model->endActiveDrag();

    // [THEN] The rows stay as dragged, with the markings below Clarinet; the move itself is checked on the sent layout
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Clarinet", "Markings (Clarinet)" }));
    EXPECT_EQ(item(4), dragged); // moved, not rebuilt, so it stays selected
    EXPECT_EQ(dragged->title(), QString("Measure number(s)"));
    EXPECT_TRUE(dragged->isVisible());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragLowestMarkingsBelowBottomStaff)
{
    // [GIVEN] Three instruments
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    // [GIVEN] System markings above the bottom instrument
    addSystemObjects(clarinet->staff(0));
    createModel(); // Markings (Flute), Flute, Oboe, Markings (Clarinet), Clarinet

    // [THEN] The score moves the markings
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(Invoke([&](const INotationParts::PartsLayout& layout) {
        EXPECT_THAT(layout.parts, ::testing::ElementsAre(
                        INotationParts::PartPlacement { flute->id() },
                        INotationParts::PartPlacement { oboe->id() },
                        INotationParts::PartPlacement { clarinet->id() }));
        EXPECT_THAT(layout.systemObjects, ::testing::UnorderedElementsAre(
                        INotationParts::SystemObjectsMove { clarinet->staff(0)->id(), clarinet->staff(0)->id(), true }));
        setMarkingsBelowBottomStaff(true); // the staff list is unchanged, so the score doesn't notify
        return true;
    }));

    // [WHEN] The row is dragged
    m_model->startActiveDrag(row(3));
    dragEnter(row(4), LayoutPanelItemType::BELOW_ITEM);
    m_model->endActiveDrag();

    // [THEN] The rows stay as dragged, with the markings below Clarinet; the move itself is checked on the sent layout
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Clarinet", "Markings (Clarinet)" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragMarkingsBelowBottomStaffBackUp)
{
    // [GIVEN] Three instruments
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    // [GIVEN] System markings below the bottom instrument
    addSystemObjects(clarinet->staff(0), true);
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet, Markings (Clarinet)

    // [THEN] The score moves the markings
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(Invoke([&](const INotationParts::PartsLayout& layout) {
        EXPECT_THAT(layout.parts, ::testing::ElementsAre(
                        INotationParts::PartPlacement { flute->id() },
                        INotationParts::PartPlacement { oboe->id() },
                        INotationParts::PartPlacement { clarinet->id() }));
        EXPECT_THAT(layout.systemObjects, ::testing::UnorderedElementsAre(
                        INotationParts::SystemObjectsMove { clarinet->staff(0)->id(), clarinet->staff(0)->id(), false }));
        setMarkingsBelowBottomStaff(false); // the staff list is unchanged, so the score doesn't notify
        return true;
    }));

    // [WHEN] The row is dragged
    m_model->startActiveDrag(row(4));
    dragEnter(row(3), LayoutPanelItemType::ON_ITEM);
    m_model->endActiveDrag();

    // [THEN] The rows stay as dragged, with the markings above Clarinet; the move itself is checked on the sent layout
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Markings (Clarinet)", "Clarinet" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragInstrumentPastMarkings)
{
    // [GIVEN] Four instruments
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    const Part* bassoon = addPart(u"Bassoon");

    // [GIVEN] System markings on Clarinet
    addSystemObjects(clarinet->staff(0));
    createModel(); // Markings (Flute), Flute, Oboe, Markings (Clarinet), Clarinet, Bassoon

    // [THEN] The score gets the new order, and the markings stay on their staff
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(Invoke([&](const INotationParts::PartsLayout& layout) {
        EXPECT_THAT(layout.parts, ::testing::ElementsAre(
                        INotationParts::PartPlacement { flute->id() },
                        INotationParts::PartPlacement { clarinet->id() },
                        INotationParts::PartPlacement { oboe->id() },
                        INotationParts::PartPlacement { bassoon->id() }));
        EXPECT_THAT(layout.systemObjects, ::testing::UnorderedElementsAre(
                        INotationParts::SystemObjectsMove { clarinet->staff(0)->id(), clarinet->staff(0)->id(), false }));

        return true;
    }));

    // [WHEN] The row is dragged
    m_model->startActiveDrag(row(2));
    dragEnter(row(4), LayoutPanelItemType::ON_ITEM);
    m_model->endActiveDrag();

    // [THEN] The rows stay as dragged; the order and the markings' staff are checked on the sent layout
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Markings (Clarinet)", "Clarinet", "Oboe", "Bassoon" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragMarkingsBelowBottomSharedGroup)
{
    // [GIVEN] Flute, Oboe with system markings, then Clarinet in a shared-staves group
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* winds = addSharedPart(u"Winds");
    const Part* clarinet = addPart(u"Clarinet");
    addToSharedPart(winds, clarinet);
    addSystemObjects(oboe->staff(0));
    createModel(); // Markings (Flute), Flute, Markings (Oboe), Oboe, Winds [Clarinet]

    // [THEN] The score moves the markings below the bottom staff
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(Invoke([&](const INotationParts::PartsLayout& layout) {
        // Clarinet stays in its group
        EXPECT_THAT(layout.parts, ::testing::ElementsAre(
                        INotationParts::PartPlacement { flute->id() },
                        INotationParts::PartPlacement { oboe->id() },
                        INotationParts::PartPlacement { winds->id() },
                        INotationParts::PartPlacement { clarinet->id(), winds->id() }));
        EXPECT_THAT(layout.systemObjects, ::testing::UnorderedElementsAre(
                        INotationParts::SystemObjectsMove { oboe->staff(0)->id(), clarinet->staff(0)->id(), true }));
        removeSystemObjects(oboe->staff(0));
        addSystemObjects(clarinet->staff(0), true);
        m_systemObjectStavesChanged.notify();
        return true;
    }));

    // [WHEN] The markings row is dragged below the group
    const AbstractLayoutPanelTreeItem* dragged = item(2);
    ASSERT_EQ(dragged->type(), ItemType::SYSTEM_OBJECTS_LAYER);
    m_model->startActiveDrag(row(2));
    dragEnter(row(4), LayoutPanelItemType::BELOW_ITEM);
    m_model->endActiveDrag();

    // [THEN] The markings row stays below the group, where it was dragged; the move itself is checked on the sent layout
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Winds", "Markings (Clarinet)" }));
    EXPECT_EQ(item(4), dragged); // moved, not rebuilt, so it stays selected
}

// A later staff list change, as an undo makes. A style-only undo, such as below to above, doesn't notify the panel
TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragMarkings_LaterStavesChangeReloadsOnce)
{
    // [GIVEN] Three instruments, system markings on Oboe
    addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    addSystemObjects(oboe->staff(0));
    createModel(); // Markings (Flute), Flute, Markings (Oboe), Oboe, Clarinet

    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(InvokeWithoutArgs([&]() {
        removeSystemObjects(oboe->staff(0));
        addSystemObjects(clarinet->staff(0), true);
        m_systemObjectStavesChanged.notify();
        return true;
    }));

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] The markings are dragged below the bottom staff
    const AbstractLayoutPanelTreeItem* dragged = item(2);
    ASSERT_EQ(dragged->type(), ItemType::SYSTEM_OBJECTS_LAYER);
    m_model->startActiveDrag(row(2));
    dragEnter(row(4), LayoutPanelItemType::BELOW_ITEM);
    m_model->endActiveDrag();

    // [THEN] The panel shows them there, without reloading
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Clarinet", "Markings (Clarinet)" }));
    EXPECT_EQ(item(4), dragged); // moved, not rebuilt, so it stays selected
    EXPECT_EQ(*resets, 0);

    // [WHEN] The score reports the original markings again
    removeSystemObjects(clarinet->staff(0));
    m_score->style().set(Sid::systemObjectsBelowBottomStaff, false);
    addSystemObjects(oboe->staff(0));
    m_systemObjectStavesChanged.notify();

    // [THEN] The panel reloads once, with the original rows
    EXPECT_EQ(*resets, 1);
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Markings (Oboe)", "Oboe", "Clarinet" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragTopMarkings_StaysFirst)
{
    // [GIVEN] Two instruments
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    createModel(); // Markings (Flute), Flute, Oboe

    // [THEN] Nothing is sent to the score
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] The top staff's markings row is dragged below the bottom instrument
    m_model->startActiveDrag(row(0));
    dragEnter(row(2), LayoutPanelItemType::BELOW_ITEM);
    m_model->endActiveDrag();

    // [THEN] It stays first
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe" }));

    // The top markings row has no legal move, so another row shows that dragging works here at all
    ::testing::Mock::VerifyAndClearExpectations(m_parts.get());
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(Invoke([&](const INotationParts::PartsLayout& layout) {
        EXPECT_THAT(layout.parts, ::testing::ElementsAre(
                        INotationParts::PartPlacement { oboe->id() },
                        INotationParts::PartPlacement { flute->id() }));
        return true;
    }));

    // [WHEN] Oboe is dragged above Flute
    m_model->startActiveDrag(row(2));
    dragEnter(row(1), LayoutPanelItemType::ON_ITEM);
    m_model->endActiveDrag();

    // [THEN] It moves, below the top markings
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Oboe", "Flute" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUp_MarkingsRowsNotRebuiltAfterReload)
{
    // [GIVEN] Four instruments, the panel reloaded after the score added markings to Oboe
    addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    addPart(u"Bassoon");
    createModel();

    addSystemObjects(oboe->staff(0));
    m_systemObjectStavesChanged.notify(); // Markings (Flute), Flute, Markings (Oboe), Oboe, Clarinet, Bassoon

    // [GIVEN] The score has markings on Clarinet that the panel wasn't told about
    addSystemObjects(clarinet->staff(0));

    // [WHEN] Bassoon is moved up past Clarinet
    m_model->selectRow(row(5));
    m_model->moveSelectedRowsUp();

    // [THEN] The markings rows are not rebuilt from the score
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Markings (Oboe)", "Oboe", "Bassoon", "Clarinet" }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUp_ScoreAddsMarkings)
{
    // [GIVEN] Three instruments
    addPart(u"Flute");
    addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] While the order is applied, the score adds markings to Clarinet
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(InvokeWithoutArgs([this, clarinet]() {
        addSystemObjects(clarinet->staff(0));
        m_systemObjectStavesChanged.notify();
        return true;
    }));

    // [WHEN] Clarinet is moved up past Oboe
    m_model->selectRow(row(3));
    m_model->moveSelectedRowsUp();

    // [THEN] A markings row is added above Clarinet without reloading the panel
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Markings (Clarinet)", "Clarinet", "Oboe" }));
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUp_PartsChangeDuringMove)
{
    // [GIVEN] Three instruments
    addPart(u"Flute");
    addPart(u"Oboe");
    addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] The score reports changed instruments while the order is applied
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(InvokeWithoutArgs([this]() {
        m_partsNotifier.changed();
        return true;
    }));

    // [WHEN] Clarinet is moved up
    m_model->selectRow(row(3));
    m_model->moveSelectedRowsUp();

    // [THEN] The panel keeps its rows
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Clarinet", "Oboe" }));
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUp_NotationChangeDuringMove)
{
    // [GIVEN] Three instruments
    addPart(u"Flute");
    addPart(u"Oboe");
    addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] Another score becomes current while the order is applied, and the panel waits
    EXPECT_CALL(*m_parts, setPartsLayout(_)).WillOnce(InvokeWithoutArgs([this, resets]() {
        m_currentNotationChanged.notify();
        EXPECT_EQ(*resets, 0);
        return true;
    }));

    // [WHEN] Clarinet is moved up
    m_model->selectRow(row(3));
    m_model->moveSelectedRowsUp();

    // [THEN] The panel reloads once the move is done
    EXPECT_EQ(*resets, 1);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragEnter_StaffRow)
{
    // [GIVEN] Flute with three staves, then Oboe in a shared-staves group, then Clarinet
    const Part* flute = addPart(u"Flute", 3);
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    addPart(u"Clarinet");
    addToSharedPart(winds, oboe);
    createModel(); // Markings (Flute), Flute, Winds [Oboe], Clarinet

    // [WHEN] Flute's first staff is dragged onto its third, which has the group header's row number
    m_model->startActiveDrag(childRow(1, 0));
    dragEnter(childRow(1, 2), LayoutPanelItemType::ON_ITEM);

    // [THEN] Only the staff moves, and the dragged row follows it
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds", "Clarinet" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe" } } }));
    EXPECT_EQ(childItem(1, 2)->id(), flute->staff(0)->id());
    EXPECT_EQ(m_model->draggedItem(), item(1)->childAtRow(2));

    m_model->endActiveDrag();

    // [WHEN] The group header is dragged onto Flute's second staff
    m_model->startActiveDrag(row(2));
    dragEnter(childRow(1, 1), LayoutPanelItemType::ON_ITEM);

    // [THEN] Same as onto Flute: the group moves above Flute, and the dragged row follows the header
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Winds", "Flute", "Clarinet" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe" } } }));
    EXPECT_EQ(m_model->draggedItem(), item(1));

    m_model->endActiveDrag();

    // [WHEN] Clarinet is dragged onto Flute's last staff
    m_model->startActiveDrag(row(3));
    dragEnter(childRow(2, 2), LayoutPanelItemType::ON_ITEM);

    // [THEN] Same as onto Flute: Clarinet moves above Flute, and there is no drop target
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Winds", "Clarinet", "Flute" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe" } } }));
    EXPECT_EQ(m_model->draggedItem(), item(2));
    EXPECT_EQ(m_model->dropTarget(), nullptr);

    m_model->endActiveDrag();

    // [WHEN] Clarinet is dragged onto Oboe's staff
    m_model->startActiveDrag(row(2));
    dragEnter(childRow(childRow(1, 0), 0), LayoutPanelItemType::ON_ITEM);

    // [THEN] Same as onto the group: nothing moves, and the group is the drop target
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Winds", "Clarinet", "Flute" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe" } } }));
    EXPECT_EQ(m_model->dropTarget(), item(1));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragEnter_OtherGroup_JoinsOnDrop)
{
    // [GIVEN] Flute, Oboe in a shared-staves group, then Clarinet
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    addToSharedPart(winds, oboe);
    createModel(); // Markings (Flute), Flute, Winds [Oboe], Clarinet

    // [WHEN] Clarinet is dragged onto Oboe
    m_model->startActiveDrag(row(3));
    dragEnter(childRow(2, 0), LayoutPanelItemType::ON_ITEM);

    // [THEN] Nothing moves, and the group is the drop target
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds", "Clarinet" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe" } } }));
    EXPECT_EQ(m_model->dropTarget(), item(2));

    // [WHEN] Clarinet is dropped
    EXPECT_CALL(*m_parts, movePartsToSharedPart(IDList { clarinet->id() }, winds->id())).WillOnce(Return(true));
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);
    m_model->endActiveDrag();

    // [THEN] Clarinet joins the group, and there is no drop target
    EXPECT_EQ(m_model->dropTarget(), nullptr);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, EndActiveDrag_BackOntoOwnGroup_RestoresOrder)
{
    // [GIVEN] Flute, Oboe and Clarinet in a shared-staves group, then Bassoon
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    addPart(u"Bassoon");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    createModel(); // Markings (Flute), Flute, Winds [Oboe, Clarinet], Bassoon

    // [WHEN] Clarinet is dragged onto Bassoon, out of the group, then back onto Oboe
    m_model->startActiveDrag(childRow(2, 1));
    dragEnter(row(3), LayoutPanelItemType::ON_ITEM);
    dragEnter(childRow(2, 0), LayoutPanelItemType::ON_ITEM);

    // [THEN] The group is the drop target
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds", "Bassoon", "Clarinet" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe" } } }));
    EXPECT_EQ(m_model->dropTarget(), item(2));

    // [THEN] On drop, the score is unchanged
    EXPECT_CALL(*m_parts, movePartsToSharedPart(IDList { clarinet->id() }, winds->id())).WillOnce(Return(false));
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] Clarinet is dropped
    m_model->endActiveDrag();

    // [THEN] Clarinet is back in its place in the group
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds", "Bassoon" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe", "Clarinet" } } }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragEnter_BelowGroup_MovesAfterGroup)
{
    // [GIVEN] Clarinet, then Flute, Oboe in a shared-staves group
    addPart(u"Flute");
    addPart(u"Clarinet");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    addToSharedPart(winds, oboe);
    createModel(); // Markings (Flute), Flute, Clarinet, Winds [Oboe]

    // [WHEN] Clarinet is dragged into the gap below the group
    m_model->startActiveDrag(row(2));
    dragEnter(childRow(3, 0), LayoutPanelItemType::BELOW_ITEM);

    // [THEN] Clarinet moves after the group, which isn't the drop target
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds", "Clarinet" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe" } } }));
    EXPECT_EQ(m_model->dropTarget(), nullptr);

    // [WHEN] Clarinet is dropped
    EXPECT_CALL(*m_parts, movePartsToSharedPart(_, _)).Times(0);
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(1);
    m_model->endActiveDrag();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragEnter_OffGroup_ClearsDropTarget)
{
    // [GIVEN] Flute, Oboe in a shared-staves group, then Clarinet
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    addPart(u"Clarinet");
    addToSharedPart(winds, oboe);
    createModel(); // Markings (Flute), Flute, Winds [Oboe], Clarinet

    // [WHEN] Clarinet is dragged onto Oboe, then back onto its own row
    m_model->startActiveDrag(row(3));
    dragEnter(childRow(2, 0), LayoutPanelItemType::ON_ITEM);
    dragEnter(row(3), LayoutPanelItemType::ON_ITEM);

    // [THEN] The group is no longer the drop target
    EXPECT_EQ(m_model->dropTarget(), nullptr);

    // [WHEN] Clarinet is dropped
    EXPECT_CALL(*m_parts, movePartsToSharedPart(_, _)).Times(0);
    m_model->endActiveDrag();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragLeave_NoGroupJoined)
{
    // [GIVEN] Flute, Oboe in a shared-staves group, then Clarinet
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    addPart(u"Clarinet");
    addToSharedPart(winds, oboe);
    createModel(); // Markings (Flute), Flute, Winds [Oboe], Clarinet

    // [WHEN] Clarinet is dragged onto Oboe, then off all rows
    m_model->startActiveDrag(row(3));
    dragEnter(childRow(2, 0), LayoutPanelItemType::ON_ITEM);
    dragLeave(childRow(2, 0));

    // [THEN] The group is no longer the drop target
    EXPECT_EQ(m_model->dropTarget(), nullptr);

    // [WHEN] Clarinet is dropped
    EXPECT_CALL(*m_parts, movePartsToSharedPart(_, _)).Times(0);
    m_model->endActiveDrag();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragEnter_MemberOutOfGroup)
{
    // [GIVEN] Flute, Oboe and Clarinet in a shared-staves group, then Bassoon
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    addPart(u"Bassoon");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    createModel(); // Markings (Flute), Flute, Winds [Oboe, Clarinet], Bassoon

    // [WHEN] Clarinet is dragged onto Bassoon
    m_model->startActiveDrag(childRow(2, 1));
    dragEnter(row(3), LayoutPanelItemType::ON_ITEM);

    // [THEN] Clarinet moves below Bassoon, out of the group, which the up/down buttons can't do
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds", "Bassoon", "Clarinet" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe" } } }));

    // [THEN] On drop, the move and the leave are sent to the score at once
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(1);
    EXPECT_CALL(*m_parts, movePartsToSharedPart(_, _)).Times(0);

    // [WHEN] Clarinet is dropped
    m_model->endActiveDrag();

    // [WHEN] Oboe, the group's only instrument now, is dragged onto Bassoon
    m_model->startActiveDrag(childRow(2, 0));
    dragEnter(row(3), LayoutPanelItemType::ON_ITEM);

    // [THEN] Oboe stays in the group
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds", "Bassoon", "Clarinet" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe" } } }));

    // [THEN] On drop, nothing is sent to the score
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] Oboe is dropped
    m_model->endActiveDrag();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, MoveSelectedRowsUp_MarkingsOutOfGroup)
{
    // [GIVEN] Flute, Oboe and Clarinet in a shared-staves group, system markings above Flute and Oboe
    const Part* flute = addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    addSystemObjects(oboe->staff(0));

    createModel(); // Markings (Flute), Flute, Winds [Markings (Oboe), Oboe, Clarinet]

    // [THEN] The markings can move up
    m_model->selectRow(childRow(2, 0));
    EXPECT_TRUE(m_model->isMovingUpAvailable());

    // [THEN] The new order is applied to the score, the markings move to the group's staff
    INotationParts::PartsLayout expected;
    expected.parts = { { flute->id() }, { winds->id() }, { oboe->id(), winds->id() }, { clarinet->id(), winds->id() } };
    expected.systemObjects = { { oboe->staff(0)->id(), winds->staff(0)->id() } };
    EXPECT_CALL(*m_parts, setPartsLayout(expected));

    // [WHEN] The markings are moved up
    m_model->moveSelectedRowsUp();

    // [THEN] They leave the group, above it
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Markings (Winds)", "Winds" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe", "Clarinet" } } }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, DragLeave_PreviousRow_KeepsDropTarget)
{
    // [GIVEN] Flute, Oboe in a shared-staves group, then Clarinet
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    addPart(u"Clarinet");
    addToSharedPart(winds, oboe);
    createModel(); // Markings (Flute), Flute, Winds [Oboe], Clarinet

    // [WHEN] Clarinet is dragged onto Oboe, and Clarinet's own row reports the leave after that
    m_model->startActiveDrag(row(3));
    dragEnter(childRow(2, 0), LayoutPanelItemType::ON_ITEM);
    dragLeave(row(3));

    // [THEN] The group is still the drop target
    EXPECT_EQ(m_model->dropTarget(), item(2));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, EndActiveDrag_PendingDragEnter_JoinsGroup)
{
    // [GIVEN] Flute, Oboe in a shared-staves group, then Clarinet
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    addToSharedPart(winds, oboe);
    createModel(); // Markings (Flute), Flute, Winds [Oboe], Clarinet

    // [GIVEN] Clarinet is dragged onto Oboe, and the panel hasn't handled it yet
    m_model->startActiveDrag(row(3));
    m_model->dragEnter(childRow(2, 0), LayoutPanelItemType::ON_ITEM);

    // [THEN] On drop, Clarinet joins the group
    EXPECT_CALL(*m_parts, movePartsToSharedPart(IDList { clarinet->id() }, winds->id())).WillOnce(Return(true));
    EXPECT_CALL(*m_parts, setPartsLayout(_)).Times(0);

    // [WHEN] Clarinet is dropped
    m_model->endActiveDrag();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SelectRow_MarksItemsSelected)
{
    // [GIVEN] Two instruments
    addPart(u"Flute");
    addPart(u"Oboe");
    createModel(); // Markings (Flute), Flute, Oboe

    // [WHEN] Flute is selected
    m_model->selectRow(row(1));

    // [THEN] Flute's row is selected
    EXPECT_TRUE(item(1)->isSelected());
    EXPECT_FALSE(item(2)->isSelected());

    // [WHEN] Oboe is selected
    m_model->selectRow(row(2));

    // [THEN] Only Oboe's row is selected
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
    addPart(u"Flute");
    createModel(); // Markings (Flute), Flute

    // [WHEN] The top markings row is selected
    m_model->selectRow(row(0));

    // [THEN] Its row doesn't show as selected
    EXPECT_FALSE(item(0)->isSelected());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SelectedItemsType)
{
    // [GIVEN] An instrument with two staves
    addPart(u"Flute", 2);
    createModel(); // Markings (Flute), Flute

    std::shared_ptr<int> typeChanges = countEmits(&LayoutPanelTreeModel::selectedItemsTypeChanged);

    // [THEN] Nothing is selected
    EXPECT_EQ(m_model->selectedItemsType(), static_cast<int>(ItemType::UNDEFINED));

    // [WHEN] Flute is selected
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
    // [GIVEN] Flute, Oboe in a shared-staves group, then Clarinet
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    addToSharedPart(winds, oboe);
    createModel(); // Markings (Flute), Flute, Winds [Oboe], Clarinet

    // [WHEN] Elements of Oboe and Clarinet are selected in the score
    m_selectedElements = { addTextElement(oboe->staff(0)), addTextElement(clarinet->staff(0)) };
    m_selectionChanged.notify();

    // [THEN] Oboe's and Clarinet's rows are selected, not the group's
    EXPECT_FALSE(item(1)->isSelected());
    EXPECT_TRUE(childItem(2, 0)->isSelected());
    EXPECT_FALSE(item(2)->isSelected());
    EXPECT_TRUE(item(3)->isSelected());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SelectRow_ExtendAcrossGroupEdge)
{
    // [GIVEN] Flute, Oboe and Clarinet in a shared-staves group, then Bassoon
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    addPart(u"Bassoon");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    createModel(); // Markings (Flute), Flute, Winds [Oboe, Clarinet], Bassoon

    // [WHEN] Flute is selected, then Oboe with Shift
    m_model->selectRow(row(1));
    m_model->selectRow(childRow(2, 0), true);

    // [THEN] The rows from Flute to Oboe are selected, in score order
    EXPECT_TRUE(item(1)->isSelected());
    EXPECT_TRUE(item(2)->isSelected());
    EXPECT_TRUE(childItem(2, 0)->isSelected());
    EXPECT_FALSE(childItem(2, 1)->isSelected());
    EXPECT_FALSE(item(3)->isSelected());

    // [WHEN] Clarinet is selected, then Bassoon with Shift
    m_model->selectRow(childRow(2, 1));
    m_model->selectRow(row(3), true);

    // [THEN] Only Clarinet and Bassoon are selected
    EXPECT_FALSE(item(1)->isSelected());
    EXPECT_FALSE(item(2)->isSelected());
    EXPECT_FALSE(childItem(2, 0)->isSelected());
    EXPECT_TRUE(childItem(2, 1)->isSelected());
    EXPECT_TRUE(item(3)->isSelected());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SelectRow_ExtendOverGroup)
{
    // [GIVEN] Flute, Oboe and Clarinet in a shared-staves group, then Bassoon
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    addPart(u"Bassoon");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    createModel(); // Markings (Flute), Flute, Winds [Oboe, Clarinet], Bassoon

    // [WHEN] Flute is selected, then Bassoon with Shift
    m_model->selectRow(row(1));
    m_model->selectRow(row(3), true);

    // [THEN] The group's instruments are selected too
    EXPECT_TRUE(item(1)->isSelected());
    EXPECT_TRUE(item(2)->isSelected());
    EXPECT_TRUE(childItem(2, 0)->isSelected());
    EXPECT_TRUE(childItem(2, 1)->isSelected());
    EXPECT_TRUE(item(3)->isSelected());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, UpdateSelectedRows_WithoutInstrument)
{
    // [GIVEN] Two instruments, Flute selected in the panel
    addPart(u"Flute");
    addPart(u"Oboe");
    createModel(); // Markings (Flute), Flute, Oboe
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
    addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    createModel(); // Markings (Flute), Flute, Oboe
    m_model->setLayoutPanelVisible(false);

    // [WHEN] An element of Oboe is selected in the score
    m_selectedElements = { addTextElement(oboe->staff(0)) };
    m_selectionChanged.notify();

    // [THEN] The hidden panel doesn't follow
    EXPECT_FALSE(item(2)->isSelected());

    // [WHEN] The panel is shown
    m_model->setLayoutPanelVisible(true);

    // [THEN] Oboe's row is selected
    EXPECT_TRUE(item(2)->isSelected());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, IsAddingSystemMarkingsAvailable)
{
    // [GIVEN] Three instruments, system markings only on the top staff
    addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet

    // [THEN] Markings can be added
    EXPECT_TRUE(m_model->isAddingSystemMarkingsAvailable());

    // [WHEN] The score adds markings to Oboe
    addSystemObjects(oboe->staff(0));
    m_systemObjectStavesChanged.notify(); // Markings (Flute), Flute, Markings (Oboe), Oboe, Clarinet

    // [THEN] Markings can still be added
    EXPECT_TRUE(m_model->isAddingSystemMarkingsAvailable());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, AddSystemMarkings_SelectedInstrument)
{
    // [GIVEN] Three instruments
    addPart(u"Flute");
    addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet

    // [THEN] Markings are added to Clarinet's top staff
    EXPECT_CALL(*m_masterParts, addSystemObjects(IDList { clarinet->staff(0)->id() }));

    // [WHEN] Clarinet is selected and markings are added
    m_model->selectRow(row(3));
    m_model->addSystemMarkings();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, AddSystemMarkings_FirstInstrumentWithoutMarkings)
{
    // [GIVEN] Three instruments, Flute selected, it has the top markings
    addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet
    m_model->selectRow(row(1));

    // [THEN] Markings are added to Oboe, the first instrument without them
    EXPECT_CALL(*m_masterParts, addSystemObjects(IDList { oboe->staff(0)->id() }));

    // [WHEN] Markings are added
    m_model->addSystemMarkings();
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, AddSystemMarkings_AllInstrumentsHaveMarkings)
{
    // [GIVEN] Two instruments, system markings above both
    addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    addSystemObjects(oboe->staff(0));
    createModel(); // Markings (Flute), Flute, Markings (Oboe), Oboe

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
    addPart(u"Flute");
    addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] The score adds markings to Clarinet
    addSystemObjects(clarinet->staff(0));
    m_systemObjectStavesChanged.notify();

    // [THEN] The panel reloads with a markings row above Clarinet
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe", "Markings (Clarinet)", "Clarinet" }));
    EXPECT_EQ(*resets, 1);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, OnScoreChanged_UpdatesSettings)
{
    // [GIVEN] An instrument
    addPart(u"Flute");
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
    addPart(u"Flute");
    addSharedPart(u"Winds");
    createModel(); // Markings (Flute), Flute, Winds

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
    addPart(u"Flute");
    addSharedPart(u"Winds");
    m_score->style().set(Sid::enableStaveSharing, true);
    createModel(); // Markings (Flute), Flute, Winds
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
    addPart(u"Flute");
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
    addPart(u"Flute");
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
    // [GIVEN] Flute, Oboe and Clarinet in a shared-staves group, the panel is hidden
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    createModel(); // Markings (Flute), Flute, Winds [Oboe, Clarinet]
    m_model->setLayoutPanelVisible(false);

    // [WHEN] The score adds system markings above Clarinet, and the panel is shown
    addSystemObjects(clarinet->staff(0));
    m_scoreChanges.send(ScoreChanges());
    m_model->setLayoutPanelVisible(true);

    // [THEN] The markings row is in the group, above Clarinet
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe", "Markings (Clarinet)", "Clarinet" } } }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetLayoutPanelVisible_MarkingsAddedBelowGroup)
{
    // [GIVEN] Flute, Oboe and Clarinet in a shared-staves group, the panel is hidden
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");

    addToSharedPart(winds, oboe);
    addToSharedPart(winds, clarinet);

    createModel(); // Markings (Flute), Flute, Winds [Oboe, Clarinet]
    m_model->setLayoutPanelVisible(false);

    // [WHEN] The score adds system markings below Clarinet's staff, the bottom one, and the panel is shown
    addSystemObjects(clarinet->staff(0), true);
    m_scoreChanges.send(ScoreChanges());
    m_model->setLayoutPanelVisible(true);

    // [THEN] The markings row is after the group
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Winds", "Markings (Clarinet)" }));
    EXPECT_EQ(groups(), (SharedGroups { { "Winds", { "Oboe", "Clarinet" } } }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, OnNotationChanged)
{
    // [GIVEN] An instrument
    addPart(u"Flute");
    createModel(); // Markings (Flute), Flute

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
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute" }));
    EXPECT_TRUE(m_model->isAddingAvailable());
    EXPECT_EQ(*addingChanges, 2);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupPartsConnections_PartListChanged)
{
    // [GIVEN] An instrument
    addPart(u"Flute");
    createModel(); // Markings (Flute), Flute

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] The score adds Oboe
    addPart(u"Oboe");
    m_partsNotifier.changed();

    // [THEN] The panel reloads with Oboe
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Flute)", "Flute", "Oboe" }));
    EXPECT_EQ(*resets, 1);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupPartsConnections_PartChanged)
{
    // [GIVEN] An instrument
    Part* flute = addPart(u"Flute");
    createModel(); // Markings (Flute), Flute

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] The score renames it
    flute->setLongNameAll(u"Piccolo");
    m_partsNotifier.itemChanged(flute);

    // [THEN] Its row follows without reloading the panel
    EXPECT_EQ(topLevelRows(), (Rows { "Markings (Piccolo)", "Piccolo" }));
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupStavesConnections_StaffAdded)
{
    // [GIVEN] An instrument with one staff
    Part* flute = addPart(u"Flute");
    createModel(); // Markings (Flute), Flute

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] The score adds a staff to it
    Staff* staff = Factory::createStaff(flute);
    m_score->appendStaff(staff);
    m_staffNotifiers[flute->id()].itemAdded(staff);

    // [THEN] A staff row is added above the "add staff" row, without reloading the panel
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(childItem(1, 1)->id(), staff->id());
    EXPECT_EQ(*resets, 0);

    // [WHEN] The score reports the same staff again
    m_staffNotifiers[flute->id()].itemAdded(staff);

    // [THEN] No row is added
    EXPECT_EQ(m_model->rowCount(row(1)), 3);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupStavesConnections_StaffRemoved)
{
    // [GIVEN] An instrument with two staves
    const Part* flute = addPart(u"Flute", 2);
    createModel(); // Markings (Flute), Flute

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [WHEN] The score removes the second staff
    m_staffNotifiers[flute->id()].itemRemoved(flute->staff(1));

    // [THEN] Its row is gone, without reloading the panel
    EXPECT_EQ(childTypes(1), (ItemTypes { ItemType::STAFF, ItemType::CONTROL_ADD_STAFF }));
    EXPECT_EQ(childItem(1, 0)->id(), flute->staff(0)->id());
    EXPECT_EQ(*resets, 0);
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupStavesConnections_StaffChanged)
{
    // [GIVEN] An instrument with a visible staff
    const Part* flute = addPart(u"Flute");
    createModel(); // Markings (Flute), Flute
    ASSERT_TRUE(childItem(1, 0)->isVisible());

    // [WHEN] The score hides the staff
    flute->staff(0)->setVisible(false);
    m_staffNotifiers[flute->id()].itemChanged(flute->staff(0));

    // [THEN] Its row follows
    EXPECT_FALSE(childItem(1, 0)->isVisible());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetupExcerptNameConnection)
{
    // [GIVEN] A part score
    addPart(u"Flute");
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
    addPart(u"Flute");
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
    addPart(u"Flute");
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
    addPart(u"Flute");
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
    addPart(u"Flute");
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
    // [GIVEN] Three instruments, Flute and Oboe selected
    const Part* flute = addPart(u"Flute");
    const Part* oboe = addPart(u"Oboe");
    const Part* clarinet = addPart(u"Clarinet");
    createModel(); // Markings (Flute), Flute, Oboe, Clarinet
    selectRows({ row(1), row(2) });

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] Flute and Oboe are hidden, and the score reports changed instruments meanwhile
    EXPECT_CALL(*m_parts, setPartVisible(flute->id(), false)).WillOnce(InvokeWithoutArgs([this]() {
        m_partsNotifier.changed();
    }));
    EXPECT_CALL(*m_parts, setPartVisible(oboe->id(), false));
    EXPECT_CALL(*m_parts, setPartVisible(clarinet->id(), _)).Times(0);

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
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    Part* sharedPart = m_score->partById(winds->id());
    sharedPart->setProperty(Pid::SHARED_PART_ENABLED, false);
    m_score->style().set(Sid::enableStaveSharing, true);
    createModel(); // Markings (Flute), Flute, Winds
    m_model->selectRow(row(2));

    std::shared_ptr<int> resets = countEmits(&QAbstractItemModel::modelReset);

    // [THEN] The group is combined, and the score reports changed instruments meanwhile
    EXPECT_CALL(*m_parts, setSharedPartEnabled(winds->id(), true)).WillOnce(InvokeWithoutArgs([this, sharedPart]() {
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
    addPart(u"Flute");
    addPart(u"Oboe");
    const Part* winds = addSharedPart(u"Winds");
    const Part* clarinet = addPart(u"Clarinet");
    addToSharedPart(winds, clarinet);
    m_score->style().set(Sid::enableStaveSharing, true);
    createModel(); // Markings (Flute), Flute, Oboe, Winds [Clarinet]

    EXPECT_FALSE(item(1)->isExpanded());
    EXPECT_FALSE(item(3)->isExpanded());

    // [WHEN] Flute and the group are expanded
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

    // [THEN] Both are still open, and Oboe is still collapsed
    EXPECT_TRUE(item(1)->isExpanded());
    EXPECT_FALSE(item(2)->isExpanded());
    EXPECT_TRUE(item(3)->isExpanded());

    // [THEN] Only they are reported, so that the view shows their rows again
    EXPECT_EQ(reportedRows, (std::vector<int> { 1, 3 }));
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetExpanded_NotExpandable)
{
    // [GIVEN] An instrument and a shared-staves group that isn't combined
    addPart(u"Flute");
    addSharedPart(u"Winds");
    createModel(); // Markings (Flute), Flute, Winds

    // [WHEN] The group is collapsed
    m_model->setExpanded(row(2), false);

    // [THEN] It stays open
    EXPECT_TRUE(item(2)->isExpanded());
}

TEST_F(InstrumentsScene_LayoutPanelTreeModelTests, SetAllExpanded)
{
    // [GIVEN] An instrument and two combined shared-staves groups
    addPart(u"Flute");
    addSharedPart(u"Winds");
    addSharedPart(u"Reeds");
    m_score->style().set(Sid::enableStaveSharing, true);
    createModel(); // Markings (Flute), Flute, Winds, Reeds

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
    addPart(u"Flute");
    createModel(); // Markings (Flute), Flute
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
    addPart(u"Flute");
    createModel(); // Markings (Flute), Flute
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
    addPart(u"Flute");
    createModel(); // Markings (Flute), Flute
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
    addPart(u"Flute");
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

    addPart(u"Flute");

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
    addPart(u"Flute");
    const Part* winds = addSharedPart(u"Winds");
    createModel();

    // [THEN] The group is removed from the main score
    EXPECT_CALL(*m_masterParts, ungroupSharedPart(winds->id())).Times(1);

    // [WHEN] The group is ungrouped
    m_model->ungroupSharedGroup(winds->id().toQString());
}
