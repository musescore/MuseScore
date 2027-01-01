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

#include <qqmlintegration.h>

#include "propertiespanelabstractmodel.h"

#include "modularity/ioc.h"
#include "notation/inotationconfiguration.h"

namespace mu::propertiespanel {
class AppearanceSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * leadingSpace READ leadingSpace CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * measureWidth READ measureWidth CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * minimumDistance READ minimumDistance CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * color READ color CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * arrangeOrder READ arrangeOrder CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * offset READ offset CONSTANT)
    Q_PROPERTY(bool isSnappedToGrid READ isSnappedToGrid WRITE setIsSnappedToGrid NOTIFY isSnappedToGridChanged)
    Q_PROPERTY(QString freezeCurrentPlacementShortcut READ freezeCurrentPlacementShortcut CONSTANT)
    Q_PROPERTY(bool isVerticalOffsetAvailable READ isVerticalOffsetAvailable NOTIFY isVerticalOffsetAvailableChanged)
    Q_PROPERTY(bool isFreezePlacementAvailable READ isFreezePlacementAvailable NOTIFY isFreezePlacementAvailableChanged)

    muse::GlobalInject<notation::INotationConfiguration> notationConfiguration;

public:
    explicit AppearanceSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository);

    Q_INVOKABLE void pushBackwardsInOrder();
    Q_INVOKABLE void pushForwardsInOrder();
    Q_INVOKABLE void pushToBackInOrder();
    Q_INVOKABLE void pushToFrontInOrder();

    Q_INVOKABLE void configureGrid();

    Q_INVOKABLE void freezeCurrentPlacement();

    void createProperties() override;
    void requestElements() override;
    void loadProperties() override;

    PropertyItem* leadingSpace() const;
    PropertyItem* measureWidth() const;
    PropertyItem* minimumDistance() const;
    PropertyItem* color() const;
    PropertyItem* arrangeOrder() const;
    PropertyItem* offset() const;

    bool isSnappedToGrid() const;

    QString freezeCurrentPlacementShortcut() const;

    bool isVerticalOffsetAvailable() const;

    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;
    bool isFreezePlacementAvailable() const;

public slots:
    void setIsSnappedToGrid(bool isSnapped);
    void setIsVerticalOffsetAvailable(bool isAvailable);
    void setIsFreezePlacementAvailable(bool isAvailable);

signals:
    void isSnappedToGridChanged(bool isSnappedToGrid);
    void isVerticalOffsetAvailableChanged(bool isVerticalOffsetAvailable);
    void isFreezePlacementAvailableChanged(bool isFreezePlacementAvailable);

private:
    void loadProperties(const mu::engraving::PropertyIdSet& allowedPropertyIdSet);

    void updateIsVerticalOffsetAvailable();
    void updateIsFreezePlacementAvailable();

    mu::engraving::Page* page() const;
    std::vector<mu::engraving::EngravingItem*> allElementsInPage() const;
    std::vector<mu::engraving::EngravingItem*> allOverlappingElements() const;

    PropertyItem* m_leadingSpace = nullptr;
    PropertyItem* m_measureWidth = nullptr;
    PropertyItem* m_minimumDistance = nullptr;
    PropertyItem* m_color = nullptr;
    PropertyItem* m_arrangeOrder = nullptr;
    PointFPropertyItem* m_offset = nullptr;

    bool m_isVerticalOffsetAvailable = true;
    bool m_isFreezePlacementAvailable = true;

    QList<engraving::EngravingItem*> m_elementsForOffsetProperty;
    QList<engraving::EngravingItem*> m_elementsForArrangeProperty;
};
}
