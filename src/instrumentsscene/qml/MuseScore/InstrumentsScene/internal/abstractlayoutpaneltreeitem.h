/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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

#include <QObject>
#include <QList>
#include <qqmlintegration.h>

#include "types/id.h"

#include "notation/imasternotation.h"
#include "notation/inotationparts.h"

#include "layoutpanelitemtype.h"

namespace mu::engraving {
class EngravingItem;
struct ScoreChanges;
}

namespace mu::instrumentsscene {
class AbstractLayoutPanelTreeItem : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString id READ idStr CONSTANT)
    Q_PROPERTY(int type READ typeInt CONSTANT)
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QString accessibleTitle READ accessibleTitle NOTIFY accessibleTitleChanged)
    Q_PROPERTY(bool isVisible READ isVisible NOTIFY isVisibleChanged)
    Q_PROPERTY(bool isExpandable READ isExpandable NOTIFY isExpandableChanged)
    Q_PROPERTY(bool isExpanded READ isExpanded NOTIFY isExpandedChanged)
    Q_PROPERTY(bool isRemovable READ isRemovable NOTIFY isRemovableChanged)
    Q_PROPERTY(bool isSelectable READ isSelectable CONSTANT)
    Q_PROPERTY(bool isSelected READ isSelected NOTIFY isSelectedChanged)
    Q_PROPERTY(bool settingsAvailable READ settingsAvailable CONSTANT)
    Q_PROPERTY(bool settingsEnabled READ settingsEnabled NOTIFY settingsEnabledChanged)
    Q_PROPERTY(bool isLastChild READ isLastChild NOTIFY isLastChildChanged)
    Q_PROPERTY(AbstractLayoutPanelTreeItem * parentItem READ parentItem NOTIFY parentItemChanged)

    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable as it is an abstract base class")

public:
    AbstractLayoutPanelTreeItem(LayoutPanelItemType::ItemType type, notation::IMasterNotationPtr masterNotation,
                                notation::INotationPtr notation, QObject* parent);
    virtual ~AbstractLayoutPanelTreeItem();

    muse::ID id() const;
    QString idStr() const;
    QString title() const;
    QString accessibleTitle() const;
    int typeInt() const;
    LayoutPanelItemType::ItemType type() const;
    bool isVisible() const;
    bool isExpandable() const;
    bool isExpanded() const;
    bool isRemovable() const;

    bool isSelectable() const;
    bool isSelected() const;

    bool settingsAvailable() const;
    bool settingsEnabled() const;

    Q_INVOKABLE virtual void appendNewItem();

    //! The dragged item moves onto this row while hovering at position, without a dropTarget()
    virtual bool canAcceptDrop(const AbstractLayoutPanelTreeItem* dragged, LayoutPanelItemType::DropPosition position) const;

    //! Takes the dragged item on release at position on this row, highlighted while hovering
    virtual AbstractLayoutPanelTreeItem* dropTarget(const AbstractLayoutPanelTreeItem* dragged,
                                                    LayoutPanelItemType::DropPosition position) const;

    //! Called on release on dropTarget(); false if the score is unchanged
    virtual bool applyDrop(const AbstractLayoutPanelTreeItem* dragged);

    struct RowMove {
        int sourceRow = 0;
        int count = 0;
        int destinationRow = 0; //! the rows go before it, counted before the move
        AbstractLayoutPanelTreeItem* destinationParent = nullptr; //! if set, instead of this item
    };

    //! Moves the child rows onto targetRow; nullopt if they can't move there
    virtual std::optional<RowMove> resolveMove(int firstRow, int lastRow, int targetRow) const;

    //! Whether a dragged child row can leave for this item's parent
    virtual bool canDragChildOut(int row) const;

    virtual void applyChildrenOrderToScore();

    virtual bool needsRemovalConfirmation() const;

    //! Whether these removable children can be removed together
    virtual bool canRemoveChildren(const QList<AbstractLayoutPanelTreeItem*>& children) const;

    //! Adds what removing this row removes from the score
    virtual void collectRemoval(notation::INotationParts::ItemsRemoval& removal) const;

    virtual void onScoreChanged(const mu::engraving::ScoreChanges& changes);

    //! Whether the row follows these selected score elements
    virtual bool isSelectedInScore(const std::vector<mu::engraving::EngravingItem*>& selection) const;

    AbstractLayoutPanelTreeItem* parentItem() const;
    void setParentItem(AbstractLayoutPanelTreeItem* parent);

    AbstractLayoutPanelTreeItem* childAtId(const muse::ID& id, LayoutPanelItemType::ItemType type) const;
    int childRowAtId(const muse::ID& id, LayoutPanelItemType::ItemType type) const;
    AbstractLayoutPanelTreeItem* childAtRow(int row) const;
    const QList<AbstractLayoutPanelTreeItem*>& childItems() const;

    LayoutPanelItemType::ItemType childType(int row) const;

    void moveChildren(int sourceRow, int count, int destinationRow);
    void removeChildren(int row, int count = 1);
    void appendChild(AbstractLayoutPanelTreeItem* child);
    void insertChild(AbstractLayoutPanelTreeItem* child, int beforeRow);
    void insertChildren(const QList<AbstractLayoutPanelTreeItem*>& children, int beforeRow);

    bool isEmpty() const;
    int childCount() const;
    int row() const;
    bool isLastChild() const;

public slots:
    void setTitle(QString title);
    void setAccessibleTitle(const QString& title);
    void setIsVisible(bool isVisible, bool setChildren = true);
    void setId(const muse::ID& id);
    void setIsExpandable(bool expandable);
    void setIsExpanded(bool expanded);
    void setIsRemovable(bool removable);
    void setIsSelectable(bool selectable);
    void setIsSelected(bool selected);
    void setSettingsAvailable(bool available);
    void setSettingsEnabled(bool enabled);

signals:
    void titleChanged(const QString& title);
    void accessibleTitleChanged(const QString& title);
    void isVisibleChanged(bool isVisible);
    void isExpandableChanged(bool isExpandable);
    void isExpandedChanged(bool isExpanded);
    void isRemovableChanged(bool isRemovable);
    void isSelectedChanged(bool isSelected);
    void settingsEnabledChanged(bool enabled);
    void isLastChildChanged(bool isLast);
    void parentItemChanged();

protected:
    notation::IMasterNotationPtr masterNotation() const;
    notation::INotationPtr notation() const;

    //! Whether its selection and visibility apply to its children too
    virtual bool passesStateToChildren() const;

    //! Called once after children are set, added, moved or removed
    virtual void onChildrenChanged();

private:
    int indexOf(const AbstractLayoutPanelTreeItem* item) const;
    void setIsLastChild(bool isLast);
    void doInsertChild(AbstractLayoutPanelTreeItem* child, int beforeRow);
    void doRemoveChildren(int row, int count);

    QList<AbstractLayoutPanelTreeItem*> m_children;
    AbstractLayoutPanelTreeItem* m_parent = nullptr;

    muse::ID m_id;
    QString m_title;
    QString m_accessibleTitle;
    LayoutPanelItemType::ItemType m_type = LayoutPanelItemType::UNDEFINED;
    bool m_isVisible = false;
    bool m_isExpandable = false;
    bool m_isExpanded = false;
    bool m_isRemovable = false;
    bool m_isSelectable = false;
    bool m_isSelected = false;
    bool m_settingsAvailable = false;
    bool m_settingsEnabled = false;
    bool m_isLastChild = false;

    notation::IMasterNotationPtr m_masterNotation = nullptr;
    notation::INotationPtr m_notation = nullptr;
};
}
