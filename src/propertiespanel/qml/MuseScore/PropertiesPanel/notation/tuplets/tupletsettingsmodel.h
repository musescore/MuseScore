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

namespace mu::propertiespanel {
class TupletSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * directionType READ directionType CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * numberType READ numberType CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * bracketType READ bracketType CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * lineThickness READ lineThickness CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * parentheses READ parentheses CONSTANT)

public:
    explicit TupletSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository);

    PropertyItem* directionType() const;
    PropertyItem* numberType() const;
    PropertyItem* bracketType() const;
    PropertyItem* lineThickness() const;
    PropertyItem* parentheses() const;

    Q_INVOKABLE QVariantList possibleNumberTypes() const;
    Q_INVOKABLE QVariantList possibleBracketTypes() const;

private:
    void createProperties() override;
    void loadProperties() override;
    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;

    PropertyItem* m_directionType = nullptr;
    PropertyItem* m_numberType = nullptr;
    PropertyItem* m_bracketType = nullptr;
    PropertyItem* m_lineThickness = nullptr;
    PropertyItem* m_parentheses = nullptr;
};
}
