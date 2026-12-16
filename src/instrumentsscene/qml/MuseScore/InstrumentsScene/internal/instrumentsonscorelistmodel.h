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

#include <map>
#include <vector>

#include <QAbstractListModel>
#include <qqmlintegration.h>

#include "modularity/ioc.h"
#include "project/iprojectsession.h"
#include "notation/iinstrumentsrepository.h"

namespace muse::uicomponents {
class ItemMultiSelectionModel;
}

namespace mu::instrumentsscene {
class InstrumentsOnScoreListModel : public QAbstractListModel, public muse::Contextable
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)

    Q_PROPERTY(bool isMovingUpAvailable READ isMovingUpAvailable NOTIFY isMovingUpAvailableChanged)
    Q_PROPERTY(bool isMovingDownAvailable READ isMovingDownAvailable NOTIFY isMovingDownAvailableChanged)

    Q_PROPERTY(QStringList orders READ orders NOTIFY ordersChanged)
    Q_PROPERTY(int currentOrderIndex READ currentOrderIndex WRITE setCurrentOrderIndex NOTIFY currentOrderChanged)

    Q_PROPERTY(bool isSoloistAvailable READ isSoloistAvailable NOTIFY isSoloistAvailableChanged)
    Q_PROPERTY(bool isSelectionSoloist READ isSelectionSoloist NOTIFY isSelectionSoloistChanged)

    QML_ELEMENT

public:
    muse::GlobalInject<notation::IInstrumentsRepository> repository;
    muse::ContextInject<project::IProjectSession> context = { this };

    //! Groups are listed only while shared staves are enabled
    enum SharedGroupRole {
        NotInGroup = 0,
        GroupHeader,
        GroupMember,
        GroupLastMember, // the group's last instrument: the group ends below it
    };
    Q_ENUM(SharedGroupRole)

    InstrumentsOnScoreListModel(QObject* parent = nullptr);

    QVariant data(const QModelIndex& index, int role) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role) override;
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool hasSelection() const;
    bool isMovingUpAvailable() const;
    bool isMovingDownAvailable() const;

    QStringList orders() const;
    int currentOrderIndex() const;

    bool isSoloistAvailable() const;
    bool isSelectionSoloist() const;

    Q_INVOKABLE void load();

    //! Returns the first added instrument's row, or -1 if none was added
    Q_INVOKABLE int addInstruments(const QStringList& instrumentIdList);

    //! extend: Shift+click
    Q_INVOKABLE void selectRow(int row, bool extend = false);

    Q_INVOKABLE void moveSelectionUp();
    Q_INVOKABLE void moveSelectionDown();

    Q_INVOKABLE void removeSelection();

    Q_INVOKABLE int toggleSoloistForSelection();

    Q_INVOKABLE QVariant currentOrder() const;
    Q_INVOKABLE QVariantList instruments() const;

    Q_INVOKABLE bool isSharedGroupSelected(const QString& sharedGroupId) const;

public slots:
    void setCurrentOrderIndex(int index);

signals:
    void countChanged();
    void selectionChanged();
    void isMovingUpAvailableChanged();
    void isMovingDownAvailableChanged();
    void isSoloistAvailableChanged();
    void isSelectionSoloistChanged();

    void ordersChanged();
    void currentOrderChanged();

private:
    struct InstrumentItem {
        int id = 0;
        QString instrumentId; // the instrument (template) id
        muse::ID partId; // existing instruments only
        muse::ID sharedPartId; // the shared part the instrument is on, or (group header) the shared part itself
        QString name;
        QString description; // new instruments only
        bool isSoloist = false;
        bool isExistingPart = false;
        bool isSharedGroupHeader = false; // the header of a shared-staves group
        bool hasTablatureVersion = false; // new instruments only: they can be added as tablature
        notation::TablatureOption tablatureOption = notation::TablatureOption::Notation;

        bool isGroupMember() const { return !isSharedGroupHeader && sharedPartId.isValid(); }
        bool isInGroupOf(const InstrumentItem& other) const { return isGroupMember() && sharedPartId == other.sharedPartId; }
    };

    using InstrumentList = QList<InstrumentItem>;

    enum Roles {
        RoleIsSelected = Qt::UserRole + 1,
        RoleName,
        RoleDescription,
        RoleIsSoloist,
        RoleSharedGroupRole,
        RoleSharedGroupId, // the group's shared part id, or empty
        RoleIsNew, // added in the dialog, not yet in the score
        RoleTablatureOption // for new instruments that have a tablature version, else -1
    };

    struct RowRange {
        int first = 0;
        int last = 0;

        int count() const { return last - first + 1; }
    };

    InstrumentItem createItem(const mu::engraving::Part* part);
    void loadOrders();

    QList<int> selectedInstrumentRows() const;
    bool isSelectionMovable(const QList<int>& rows) const;

    void updateMovingAvailability();
    void setIsMovingUpAvailable(bool available);
    void setIsMovingDownAvailable(bool available);

    SharedGroupRole sharedGroupRole(int row) const;

    std::vector<RowRange> blocks(const InstrumentList& instruments) const;
    int blockFirst(int row) const;
    int blockLast(int row) const;
    int sortingIndex(const InstrumentList& instruments, const RowRange& block) const;

    std::vector<RowRange> selectedBlocks() const;

    void setInstruments(const InstrumentList& instruments, bool keepSelection = false);
    void moveBlock(const RowRange& block, int destinationRow);

    void updateInstrumentsOrder();
    void sortInstruments(InstrumentList& instruments);
    int insertInstrument(InstrumentList& instruments, const InstrumentItem& newInstrument);

    const InstrumentItem* modelIndexToItem(const QModelIndex& index) const;
    const notation::ScoreOrder& currentScoreOrder() const;

    void doSetCurrentOrderIndex(int index);
    bool matchesScoreOrder() const;
    void verifyScoreOrder();
    int createCustomizedScoreOrder(const notation::ScoreOrder& order);
    void removeCustomizedScoreOrder(const notation::ScoreOrder& order);

    InstrumentList m_instruments;
    int m_lastInstrumentItemId = 0;
    muse::uicomponents::ItemMultiSelectionModel* m_selection = nullptr;
    bool m_isMovingUpAvailable = false;
    bool m_isMovingDownAvailable = false;

    notation::ScoreOrderList m_scoreOrders;
    int m_currentOrderIndex = 0;

    bool m_showsSharedGroups = false;

    std::map<muse::ID, QString> m_sharedParts; // part id -> instrument id
};
}
