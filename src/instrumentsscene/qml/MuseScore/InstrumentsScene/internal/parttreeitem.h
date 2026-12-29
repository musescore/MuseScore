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

#include <QVariantMap>

#include "abstractlayoutpaneltreeitem.h"
#include "stafftreeitem.h"

#include "async/asyncable.h"
#include "modularity/ioc.h"
#include "interactive/iinteractive.h"
#include "notation/iselectinstrumentscenario.h"

namespace mu::engraving {
class LinkedObjects;
}

namespace mu::instrumentsscene {
class PartTreeItem : public AbstractLayoutPanelTreeItem, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    Q_PROPERTY(mu::instrumentsscene::PartTreeItem * sharedGroupHeader READ sharedGroupHeader NOTIFY parentItemChanged)
    Q_PROPERTY(QVariantMap linkIndicators READ linkIndicators NOTIFY linkIndicatorsChanged FINAL)

    QML_ELEMENT;
    QML_UNCREATABLE("Must be created in C++ only")

public:
    muse::ContextInject<notation::ISelectInstrumentsScenario> selectInstrumentsScenario { this };
    muse::ContextInject<muse::IInteractive> interactive { this };

    PartTreeItem(notation::IMasterNotationPtr masterNotation, notation::INotationPtr notation, QObject* parent,
                 LayoutPanelItemType::ItemType type = LayoutPanelItemType::ItemType::PART);

    virtual void init(const notation::Part* masterPart);

    const notation::Part* part() const;
    bool existsInScore() const;

    PartTreeItem* sharedGroupHeader() const;

    void applyChildrenOrderToScore() override;

    bool needsRemovalConfirmation() const override;
    void collectRemoval(notation::INotationParts::ItemsRemoval& removal) const override;

    bool canAcceptDrop(const AbstractLayoutPanelTreeItem* dragged, LayoutPanelItemType::DropPosition position) const override;

    AbstractLayoutPanelTreeItem* dropTarget(const AbstractLayoutPanelTreeItem* dragged,
                                            LayoutPanelItemType::DropPosition position) const override;

    std::optional<RowMove> resolveMove(int firstRow, int lastRow, int targetRow) const override;

    bool isSelectedInScore(const std::vector<mu::engraving::EngravingItem*>& selection) const override;

    void updateStaffLinks();

    QVariantMap linkIndicators() const;

    Q_INVOKABLE QString instrumentId() const;
    Q_INVOKABLE void replaceInstrument();
    Q_INVOKABLE void resetAllFormatting();

signals:
    void linkIndicatorsChanged();

protected:
    void listenVisibilityChanged();
    void onScoreChanged(const mu::engraving::ScoreChanges& changes) override;
    void onChildrenChanged() override;
    void updateVisibility();

private:
    struct StaffRow {
        StaffTreeItem* item = nullptr;
        const mu::engraving::LinkedObjects* links = nullptr;
    };

    std::vector<StaffRow> staffRows() const;
    static std::vector<LinkIndicator> staffLinkIndicators(const std::vector<StaffRow>& rows,
                                                          const mu::engraving::LinkedObjects* activeLinks);
    void updateStaffLinkIndicators();
    void updateStaffLinkIndicators(const std::vector<StaffRow>& rows);

    PartTreeItem* groupToJoin(const AbstractLayoutPanelTreeItem* dragged) const;
    bool isAboveGroupDrop(const AbstractLayoutPanelTreeItem* dragged, LayoutPanelItemType::DropPosition position) const;

    void createAndAddPart(const muse::ID& masterPartId);

    size_t resolveNewPartIndex(const muse::ID& partId) const;

    const notation::Part* m_part = nullptr;
    bool m_ignoreVisibilityChange = true;
    bool m_partExists = false;
    QVariantMap m_linkIndicators;
};
}
