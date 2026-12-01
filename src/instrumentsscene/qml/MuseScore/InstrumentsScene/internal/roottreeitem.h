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

#include "abstractlayoutpaneltreeitem.h"

namespace mu::instrumentsscene {
class PartTreeItem;
class RootTreeItem : public AbstractLayoutPanelTreeItem
{
    Q_OBJECT

    QML_ELEMENT;
    QML_UNCREATABLE("Must be created in C++ only")

public:
    RootTreeItem(notation::IMasterNotationPtr masterNotation, notation::INotationPtr notation, QObject* parent = nullptr);

    void moveChildren(int sourceRow, int count, AbstractLayoutPanelTreeItem* destinationParent, int destinationRow,
                      bool updateNotation) override;

    void applyToScore() override;

    void removeChildrenFromScore(const QList<AbstractLayoutPanelTreeItem*>& children) override;

    void onScoreChanged(const mu::engraving::ScoreChanges& changes) override;

    std::optional<RowMove> resolveMove(int firstRow, int lastRow, int targetRow, bool isDrag) const override;

private:
    struct RowRange {
        int first = 0;
        int last = 0;
    };

    void onChildrenChanged() override;
    void updateSharedGroupRoles();

    std::optional<RowRange> sharedGroupRange(int row) const;
    int partItemCount(const RowRange& range) const;
    static bool crossesGroupEdge(const std::optional<RowRange>& group, int firstRow, int lastRow);
};
}
