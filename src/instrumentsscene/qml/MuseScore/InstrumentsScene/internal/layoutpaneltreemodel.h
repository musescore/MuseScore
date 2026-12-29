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

#include <functional>
#include <optional>
#include <set>

#include <QAbstractItemModel>
#include <QItemSelection>
#include <QPersistentModelIndex>
#include <QQmlParserStatus>
#include <QVariant>
#include <qqmlintegration.h>

#include "async/asyncable.h"
#include "abstractlayoutpaneltreeitem.h"

#include "modularity/ioc.h"
#include "notation/iselectinstrumentscenario.h"
#include "project/iprojectsession.h"
#include "rcommand/icommanddispatcher.h"
#include "interactive/iinteractive.h"
#include "shortcuts/icommandshortcutsregister.h"
#include "ui/inavigationcontroller.h"

#include "layoutpanelutils.h"

namespace muse::uicomponents {
class ItemMultiSelectionModel;
}

namespace mu::instrumentsscene {
class PartTreeItem;
class RootTreeItem;
class SharedPartTreeItem;
class StaffControlTreeItem;
class StaffTreeItem;
class SystemObjectsLayerTreeItem;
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
    Q_PROPERTY(bool isStaveSharingAvailable READ isStaveSharingAvailable NOTIFY scoreChanged FINAL)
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

    bool isMovingUpAvailable() const;
    bool isMovingDownAvailable() const;
    bool isRemovingAvailable() const;
    bool isAddingAvailable() const;
    bool isAddingSystemMarkingsAvailable() const;
    bool isEmpty() const;
    QString addInstrumentsKeyboardShortcut() const;
    int selectedItemsType() const;

    bool isStaveSharingEnabled() const;
    bool isStaveSharingAvailable() const;
    bool isHideEmptyStavesEnabled() const;
    QString scoreName() const;
    bool hasHiddenOtherInstruments() const;

    AbstractLayoutPanelTreeItem* draggedItem() const;
    AbstractLayoutPanelTreeItem* dropTarget() const;

    bool isExpanded(const AbstractLayoutPanelTreeItem* item) const;

    Q_INVOKABLE void load();
    Q_INVOKABLE void showOtherInstruments();

    Q_INVOKABLE void toggleStaveSharing(bool on);
    Q_INVOKABLE void setSharedGroupCombined(const QModelIndex& index, bool combined);

    Q_INVOKABLE QVariantList sharedGroupMenuItems() const;
    Q_INVOKABLE void handleSharedGroupMenuItem(const QString& sharedPartId, const QString& itemId);

    Q_INVOKABLE void toggleHideEmptyStaves(bool on);
    Q_INVOKABLE void setLayoutPanelVisible(bool visible);

    Q_INVOKABLE void selectRow(const QModelIndex& rowIndex, bool extend = false);
    Q_INVOKABLE void clearSelection();

    Q_INVOKABLE void addInstruments();
    Q_INVOKABLE void addSystemMarkings();

    Q_INVOKABLE void moveSelectedRowsUp();
    Q_INVOKABLE void moveSelectedRowsDown();
    Q_INVOKABLE void removeSelectedRows();

    Q_INVOKABLE QVariantList rowContextMenuItems() const;
    Q_INVOKABLE void handleRowContextMenuItem(const QString& itemId);

    Q_INVOKABLE void changeVisibility(const QModelIndex& index, bool visible);

    Q_INVOKABLE void setExpanded(const QModelIndex& index, bool expand);
    Q_INVOKABLE void setAllExpanded(bool expand);

    Q_INVOKABLE void restoreNavigation();

    Q_INVOKABLE void startActiveDrag(const QModelIndex& draggedIndex);
    Q_INVOKABLE void dragMove(const QModelIndex& index, qreal y, qreal dropTargetHeight);
    Q_INVOKABLE void dragLeave();
    Q_INVOKABLE void endActiveDrag();
    Q_INVOKABLE bool cancelActiveDrag();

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
    void updateRemovingAvailability(const QModelIndexList& selectedIndexes);
    void updateSelectedItemsType(const QModelIndexList& selectedIndexes);
    void updateIsAddingSystemMarkingsAvailable();
    void updateIsStaveSharingEnabled();
    void updateIsHideEmptyStavesEnabled();

private:
    void classBegin() override;
    void componentComplete() override {}
    void init();

    enum RoleNames {
        ItemRole = Qt::UserRole + 1,
        ItemTypeRole,
        IsDraggedRole
    };

    void onMasterNotationChanged();
    void onNotationChanged();

    bool isMasterScore() const;
    bool shouldShowSystemObjectLayers() const;

    void setLoadingBlocked(bool blocked);
    QModelIndexList affectedIndexes(const QModelIndex& index) const;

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
    bool applyExpanded(const AbstractLayoutPanelTreeItem* item, bool expand);
    void notifyExpanded(const AbstractLayoutPanelTreeItem* item);

    void forEachShownRow(const AbstractLayoutPanelTreeItem* item,
                         const std::function<void(const AbstractLayoutPanelTreeItem*)>& visit) const;
    int shownRowCount(const AbstractLayoutPanelTreeItem* item) const;
    std::vector<const AbstractLayoutPanelTreeItem*> visibleRows() const;

    QModelIndexList sortedSelectedIndexes() const;
    bool isMovableSelection(const QModelIndexList& sortedIndexes) const;
    QItemSelection rowRange(const QModelIndex& from, const QModelIndex& to) const;

    struct ChildRows {
        AbstractLayoutPanelTreeItem* parent = nullptr;
        QList<AbstractLayoutPanelTreeItem*> children;
    };

    std::vector<ChildRows> childRowsByParent(const QModelIndexList& indexes) const;

    void moveSelectedRows(bool up);
    bool moveRowRange(const QModelIndex& parent, int firstRow, int lastRow, int targetRow);
    bool moveItemRows(AbstractLayoutPanelTreeItem* sourceParent, int sourceRow, int count, AbstractLayoutPanelTreeItem* destinationParent,
                      int destinationRow);
    void removeChildRows(const QModelIndexList& indexes);

    AbstractLayoutPanelTreeItem* modelIndexToItem(const QModelIndex& index) const;
    AbstractLayoutPanelTreeItem* itemOrRoot(const QModelIndex& index) const;
    QModelIndex indexOf(const AbstractLayoutPanelTreeItem* item) const;

    bool isDragInProgress() const;
    void resetDrag();
    void dragEnter(const QModelIndex& index, LayoutPanelItemType::DropPosition position);
    void queueDragHover();
    void applyDragHover();
    void dragOver(const QModelIndex& targetIndex, LayoutPanelItemType::DropPosition position);
    bool isDraggedRowAbove(const AbstractLayoutPanelTreeItem* target) const;
    bool isInTargetBottomHalf(const AbstractLayoutPanelTreeItem* target, const AbstractLayoutPanelTreeItem* hovered,
                              LayoutPanelItemType::DropPosition position) const;
    bool moveDraggedRowOnto(const AbstractLayoutPanelTreeItem* target, LayoutPanelItemType::DropPosition position);
    void setDropTarget(AbstractLayoutPanelTreeItem* target);

    muse::async::Promise<bool> askAboutRemovingInstruments(int count);

    std::vector<const PartTreeItem*> sharedGroupsToMoveInto(const std::vector<const PartTreeItem*>& parts) const;
    std::vector<const PartTreeItem*> selectedPartItems() const;
    std::vector<const PartTreeItem*> selectedSharablePartItems() const;

    void movePartsToSharedGroup(const muse::IDList& partIds, const muse::ID& sharedPartId);
    void movePartsToNewSharedGroup(const muse::IDList& partIds);
    void expandSharedGroup(const muse::ID& sharedPartId);

    SharedPartTreeItem* buildSharedPartItem(const notation::Part* part);
    PartTreeItem* buildMasterPartItem(const notation::Part* masterPart);
    StaffTreeItem* buildMasterStaffItem(const mu::notation::Staff* masterStaff, QObject* parent);
    SystemObjectsLayerTreeItem* buildSystemObjectsLayerItem(const mu::notation::Staff* masterStaff,
                                                            const SystemObjectGroups& systemObjects);
    StaffControlTreeItem* buildAddStaffControlItem(const muse::ID& partId, QObject* parent);

    void updateSystemObjectLayers();

    void syncSharedGroups();
    void updateAddStaffControls();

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

    bool m_layoutPanelVisible = true;
    bool m_scoreChanged = false;
    bool m_shouldUpdateSystemObjectLayers = false;

    QPersistentModelIndex m_draggedIndex;
    int m_dragStartRow = -1;
    AbstractLayoutPanelTreeItem* m_dragStartParent = nullptr;
    AbstractLayoutPanelTreeItem* m_dropTarget = nullptr;
    QPersistentModelIndex m_dragHoverIndex;
    LayoutPanelItemType::DropPosition m_dragHoverPosition = LayoutPanelItemType::ON_ITEM_TOP_HALF;
    bool m_isDragHoverPending = false;

    std::set<muse::ID> m_userExpandedItems;

    struct NavigationTarget {
        std::string section;
        std::string panel;
        muse::ui::INavigation::Index index;
    };
    std::optional<NavigationTarget> m_navigationToRestore;

    muse::ID m_systemStaffToSelect;
};
}
