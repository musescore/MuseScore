/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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

#pragma once

#include <optional>
#include <set>

#include <QAbstractItemModel>
#include <QPersistentModelIndex>
#include <QQmlParserStatus>
#include <QVariant>
#include <qqmlintegration.h>

#include "async/asyncable.h"
#include "abstractlayoutpaneltreeitem.h"

#include "modularity/ioc.h"
#include "notationscene/iselectinstrumentscenario.h"
#include "project/iprojectsession.h"
#include "rcommand/icommanddispatcher.h"
#include "interactive/iinteractive.h"
#include "shortcuts_v2/icommandshortcutsregister.h"
#include "ui/inavigationcontroller.h"

#include "layoutpanelutils.h"

namespace muse::uicomponents {
class ItemMultiSelectionModel;
}

namespace mu::instrumentsscene {
class PartTreeItem;
class RootTreeItem;
class LayoutPanelTreeModel : public QAbstractItemModel, public QQmlParserStatus, public muse::async::Asyncable, public muse::Contextable
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)

    Q_PROPERTY(bool isMovingUpAvailable READ isMovingUpAvailable NOTIFY isMovingUpAvailableChanged)
    Q_PROPERTY(bool isMovingDownAvailable READ isMovingDownAvailable NOTIFY isMovingDownAvailableChanged)
    Q_PROPERTY(bool isRemovingAvailable READ isRemovingAvailable NOTIFY isRemovingAvailableChanged)
    Q_PROPERTY(bool isAddingAvailable READ isAddingAvailable NOTIFY isAddingAvailableChanged)
    Q_PROPERTY(bool isAddingSystemMarkingsAvailable READ isAddingSystemMarkingsAvailable NOTIFY isAddingSystemMarkingsAvailableChanged)
    Q_PROPERTY(bool isEmpty READ isEmpty NOTIFY isEmptyChanged)
    Q_PROPERTY(QString addInstrumentsKeyboardShortcut READ addInstrumentsKeyboardShortcut NOTIFY addInstrumentsKeyboardShortcutChanged)
    Q_PROPERTY(int selectedItemsType READ selectedItemsType NOTIFY selectedItemsTypeChanged)
    Q_PROPERTY(bool isStaveSharingEnabled READ isStaveSharingEnabled NOTIFY isStaveSharingEnabledChanged FINAL)
    Q_PROPERTY(bool isHideEmptyStavesEnabled READ isHideEmptyStavesEnabled NOTIFY isHideEmptyStavesEnabledChanged FINAL)
    Q_PROPERTY(bool isMasterScore READ isMasterScore NOTIFY scoreChanged FINAL)
    Q_PROPERTY(QString scoreName READ scoreName NOTIFY scoreChanged FINAL)
    Q_PROPERTY(bool hasHiddenOtherInstruments READ hasHiddenOtherInstruments NOTIFY hasHiddenOtherInstrumentsChanged FINAL)
    Q_PROPERTY(AbstractLayoutPanelTreeItem * draggedItem READ draggedItem NOTIFY draggedIndexChanged FINAL)
    Q_PROPERTY(AbstractLayoutPanelTreeItem * dropTarget READ dropTarget NOTIFY dropTargetChanged FINAL)

    QML_ELEMENT

public:
    muse::GlobalInject<muse::shortcuts::ICommandShortcutsRegister> commandShortcutsRegister;
    muse::ContextInject<project::IProjectSession> context = { this };
    muse::ContextInject<notation::ISelectInstrumentsScenario> selectInstrumentsScenario = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::ContextInject<muse::ui::INavigationController> navigationController = { this };

    explicit LayoutPanelTreeModel(QObject* parent = nullptr);
    ~LayoutPanelTreeModel() override;

    QModelIndex index(int row, int column, const QModelIndex& parent) const override;
    QModelIndex parent(const QModelIndex& child) const override;
    int rowCount(const QModelIndex& parent) const override;
    int columnCount(const QModelIndex& parent) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE AbstractLayoutPanelTreeItem* modelIndexToItem(const QModelIndex& index) const;

    bool isMovingUpAvailable() const;
    bool isMovingDownAvailable() const;
    bool isRemovingAvailable() const;
    bool isAddingAvailable() const;
    bool isAddingSystemMarkingsAvailable() const;
    bool isEmpty() const;
    QString addInstrumentsKeyboardShortcut() const;
    int selectedItemsType() const;

    bool isStaveSharingEnabled() const;
    bool isHideEmptyStavesEnabled() const;
    bool isMasterScore() const;
    QString scoreName() const;
    bool hasHiddenOtherInstruments() const;

    AbstractLayoutPanelTreeItem* draggedItem() const;
    AbstractLayoutPanelTreeItem* dropTarget() const;

    Q_INVOKABLE void load();
    Q_INVOKABLE void showOtherInstruments();
    Q_INVOKABLE void toggleStaveSharing(bool on);
    Q_INVOKABLE void ungroupSharedGroup(const QString& sharedPartId);
    Q_INVOKABLE void toggleHideEmptyStaves(bool on);
    Q_INVOKABLE void setLayoutPanelVisible(bool visible);
    Q_INVOKABLE void selectRow(const QModelIndex& rowIndex);
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void addInstruments();
    Q_INVOKABLE void addSystemMarkings();
    Q_INVOKABLE void moveSelectedRowsUp();
    Q_INVOKABLE void moveSelectedRowsDown();
    Q_INVOKABLE void removeSelectedRows();

    Q_INVOKABLE QVariantList rowContextMenuItems() const;
    Q_INVOKABLE void handleRowContextMenuItem(const QString& itemId);

    Q_INVOKABLE void changeVisibilityOfSelectedRows(bool visible);
    Q_INVOKABLE void changeVisibility(const QModelIndex& index, bool visible);
    Q_INVOKABLE void changeEnabledOfSelectedRows(bool enable);
    Q_INVOKABLE void changeEnabled(const QModelIndex& index, bool enable);

    Q_INVOKABLE void setExpanded(const QModelIndex& index, bool expand);
    Q_INVOKABLE void setAllExpanded(bool expand);
    Q_INVOKABLE bool isRowHidden(const QModelIndex& index) const;

    Q_INVOKABLE void restoreNavigation();

    Q_INVOKABLE void startActiveDrag(const QModelIndex& draggedIndex);
    Q_INVOKABLE void dragEnter(const QModelIndex& index, LayoutPanelItemType::DropPosition position);
    Q_INVOKABLE void dragLeave(const QModelIndex& index);
    Q_INVOKABLE void endActiveDrag();

signals:
    void isMovingUpAvailableChanged(bool isMovingUpAvailable);
    void isMovingDownAvailableChanged(bool isMovingDownAvailable);
    void isAddingAvailableChanged(bool isAddingAvailable);
    void isAddingSystemMarkingsAvailableChanged(bool isAddingSystemMarkingsAvailable);
    void isRemovingAvailableChanged(bool isRemovingAvailable);
    void isEmptyChanged();
    void addInstrumentsKeyboardShortcutChanged();
    void selectedItemsTypeChanged(int type);
    void isStaveSharingEnabledChanged(bool enabled);
    void isHideEmptyStavesEnabledChanged(bool enabled);
    void scoreChanged();
    void hasHiddenOtherInstrumentsChanged();
    void draggedIndexChanged();
    void dropTargetChanged();

    void expandedChanged(const QModelIndex& index, bool expanded);

private slots:
    void updateRearrangementAvailability();
    void updateRemovingAvailability();
    void updateSelectedItemsType();
    void updateIsAddingSystemMarkingsAvailable();
    void updateIsStaveSharingEnabled();
    void updateIsHideEmptyStavesEnabled();

private:
    void classBegin() override;
    void componentComplete() override {}
    void init();

    enum RoleNames {
        ItemRole = Qt::UserRole + 1
    };

    void onMasterNotationChanged();
    void onNotationChanged();

    bool shouldShowSystemObjectLayers() const;

    void setLoadingBlocked(bool blocked);

    using PartList = std::vector<const engraving::Part*>;
    static void sortParts(PartList& parts, const PartList& referenceParts);

    void setupPartsConnections();
    void setupStavesConnections(const muse::ID& partId);
    void setupNotationConnections();
    void setupExcerptNameConnection();

    void updateSelectedRows();
    void onScoreChanged(const mu::engraving::ScoreChanges& changes);

    void clear();
    void deleteItems();

    void setIsMovingUpAvailable(bool isMovingUpAvailable);
    void setIsMovingDownAvailable(bool isMovingDownAvailable);
    void setIsRemovingAvailable(bool isRemovingAvailable);
    void setHasHiddenOtherInstruments(bool hasHidden);

    void setItemsSelected(const QModelIndexList& indexes, bool selected);

    void initExpanded(AbstractLayoutPanelTreeItem* item);
    void applyExpanded(AbstractLayoutPanelTreeItem* item, bool expand);
    void updateExpanded(AbstractLayoutPanelTreeItem* item);

    QModelIndexList sortedSelectedIndexes() const;
    void removeChildRows(const QModelIndexList& indexes);
    bool isMovableSelection(const QModelIndexList& sortedIndexes) const;
    bool moveRows(const QModelIndex& sourceParent, int sourceRow, int count, const QModelIndex& destinationParent,
                  int destinationChild) override;
    bool moveRowRange(const QModelIndex& parent, int firstRow, int lastRow, int targetRow, bool isDrag);
    AbstractLayoutPanelTreeItem* itemOrRoot(const QModelIndex& index) const;
    void queueDragHover();
    void applyDragHover();
    void dragOver(const QModelIndex& targetIndex, LayoutPanelItemType::DropPosition position);
    void moveDraggedRow(int targetRow);
    void setDropTarget(AbstractLayoutPanelTreeItem* target);

    muse::async::Promise<bool> askAboutRemovingInstruments(int count);

    std::vector<const PartTreeItem*> sharedGroupsToMoveInto(const std::vector<const PartTreeItem*>& parts) const;
    std::vector<const PartTreeItem*> selectedPartItems() const;
    std::vector<const PartTreeItem*> selectedSharablePartItems() const;

    void movePartsToSharedGroup(const muse::IDList& partIds, const muse::ID& sharedPartId);
    void movePartsToNewSharedGroup(const muse::IDList& partIds);
    void expandSharedGroup(const muse::ID& sharedPartId);

    AbstractLayoutPanelTreeItem* buildSharedPartItem(const notation::Part* part);
    AbstractLayoutPanelTreeItem* buildMasterPartItem(const notation::Part* masterPart);
    AbstractLayoutPanelTreeItem* buildMasterStaffItem(const mu::notation::Staff* masterStaff, QObject* parent);
    AbstractLayoutPanelTreeItem* buildSystemObjectsLayerItem(const mu::notation::Staff* masterStaff,
                                                             const SystemObjectGroups& systemObjects);
    AbstractLayoutPanelTreeItem* buildAddStaffControlItem(const muse::ID& partId, QObject* parent);

    void updateSystemObjectLayers();
    void updateAddStaffControls();

    const PartTreeItem* findPartItemByStaff(const notation::Staff* staff) const;
    const notation::Staff* resolveNewSystemObjectStaff() const;

    bool m_isMovingUpAvailable = false;
    bool m_isMovingDownAvailable = false;
    bool m_isRemovingAvailable = false;
    bool m_isLoadingBlocked = false;
    bool m_notationChangedWhileLoadingWasBlocked = false;
    bool m_isAddingSystemMarkingsAvailable = false;

    bool m_isStaveSharingEnabled = false;
    bool m_isHideEmptyStavesEnabled = false;

    bool m_showsOtherInstruments = false;
    bool m_hasHiddenOtherInstruments = false;

    LayoutPanelItemType::ItemType m_selectedItemsType = LayoutPanelItemType::ItemType::UNDEFINED;

    RootTreeItem* m_rootItem = nullptr;
    muse::uicomponents::ItemMultiSelectionModel* m_selectionModel = nullptr;
    mu::notation::IMasterNotationPtr m_masterNotation = nullptr;
    mu::notation::INotationPtr m_notation = nullptr;
    std::shared_ptr<muse::async::Asyncable> m_partsNotifyReceiver = nullptr;

    using NotationKey = QString;

    bool m_layoutPanelVisible = true;
    bool m_scoreChanged = false;
    bool m_shouldUpdateSystemObjectLayers = false;

    bool m_dragInProgress = false;
    AbstractLayoutPanelTreeItem* m_dragSourceParentItem = nullptr;
    QPersistentModelIndex m_draggedIndex;
    AbstractLayoutPanelTreeItem* m_dropTarget = nullptr;
    QPersistentModelIndex m_dragHoverIndex;
    LayoutPanelItemType::DropPosition m_dragHoverPosition = LayoutPanelItemType::ON_ITEM;
    bool m_isDragHoverPending = false;

    std::set<muse::ID> m_expandedItems;

    struct NavigationTarget {
        std::string section;
        std::string panel;
        muse::ui::INavigation::Index index;
    };
    std::optional<NavigationTarget> m_navigationToRestore;

    muse::ID m_systemStaffToSelect;
};
}
