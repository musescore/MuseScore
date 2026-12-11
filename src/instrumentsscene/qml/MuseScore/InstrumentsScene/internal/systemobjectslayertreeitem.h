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

#include "abstractlayoutpaneltreeitem.h"

#include "notation/inotation.h"

#include "layoutpanelutils.h"

namespace mu::instrumentsscene {
class SystemObjectsLayerTreeItem : public AbstractLayoutPanelTreeItem
{
    Q_OBJECT

    QML_ELEMENT;
    QML_UNCREATABLE("Must be created in C++ only")

public:
    SystemObjectsLayerTreeItem(notation::IMasterNotationPtr masterNotation, notation::INotationPtr notation, QObject* parent);

    void init(const mu::engraving::Staff* staff, const SystemObjectGroups& systemObjects);

    const mu::engraving::Staff* staff() const;
    void setStaff(const mu::engraving::Staff* staff);
    void setSystemObjects(const SystemObjectGroups& systemObjects);

    Q_INVOKABLE QString staffId() const;

    bool canAcceptDrop(const AbstractLayoutPanelTreeItem* dragged, LayoutPanelItemType::DropPosition position) const override;

    void collectRemoval(notation::INotationParts::ItemsRemoval& removal) const override;

private:
    void onScoreChanged(const mu::engraving::ScoreChanges& changes) override;

    bool addSystemObject(mu::engraving::EngravingItem* obj);
    bool removeSystemObject(mu::engraving::EngravingItem* obj);

    void updateState();

    const mu::engraving::Staff* m_staff = nullptr;
    mu::engraving::staff_idx_t m_staffIdx = muse::nidx;
    SystemObjectGroups m_systemObjectGroups;
};
}
