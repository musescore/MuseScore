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

    bool applyDrop(const AbstractLayoutPanelTreeItem* dragged) override;

    bool isSelectedInScore(const std::vector<mu::engraving::EngravingItem*>& selection) const override;

signals:
    void isCombinedChanged();

private:
    void onScoreChanged(const mu::engraving::ScoreChanges& changes) override;

    void updateCombined();
    bool isTitleAffected(const mu::engraving::ScoreChanges& changes) const;

    bool m_isCombined = false;
};
}
