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
#include <vector>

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

    void applyChildrenOrderToScore() override;

    bool canRemoveChildren(const QList<AbstractLayoutPanelTreeItem*>& children) const override;

    std::optional<RowMove> resolveMove(int firstRow, int lastRow, int targetRow) const override;

    //! The instrument, group and markings rows in score order, a group's rows after it
    std::vector<AbstractLayoutPanelTreeItem*> partLevelRows() const;
    PartTreeItem* partItem(const muse::ID& partId) const;
};
}
