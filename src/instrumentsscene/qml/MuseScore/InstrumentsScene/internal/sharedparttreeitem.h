/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited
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

#include "parttreeitem.h"

namespace mu::instrumentsscene {
class SharedPartTreeItem : public PartTreeItem
{
    Q_OBJECT

    Q_PROPERTY(bool isCombined READ isCombined NOTIFY isCombinedChanged)

    QML_ELEMENT;
    QML_UNCREATABLE("Must be created in C++ only")

public:
    SharedPartTreeItem(notation::IMasterNotationPtr masterNotation, notation::INotationPtr notation, QObject* parent);

    void init(const notation::Part* part) override;

    bool isCombined() const;
    bool isAlwaysExpanded() const override;

    bool applyDrop(const AbstractLayoutPanelTreeItem* dragged) override;

    std::optional<RowMove> resolveMove(int firstRow, int lastRow, int targetRow) const override;
    bool canDragChildOut(int row) const override;

    void applyChildrenOrderToScore() override;
    bool canRemoveChildren(const QList<AbstractLayoutPanelTreeItem*>& children) const override;
    void collectRemoval(notation::INotationParts::ItemsRemoval& removal) const override;

    bool isSelectedInScore(const std::vector<mu::engraving::EngravingItem*>& selection) const override;

signals:
    void isCombinedChanged();

private:
    bool passesStateToChildren() const override;
    void onScoreChanged(const mu::engraving::ScoreChanges& changes) override;

    bool hasPartOutside(const QList<AbstractLayoutPanelTreeItem*>& children) const;
    int lastPartRow() const;

    void updateCombined();

    bool m_isCombined = false;
};
}
