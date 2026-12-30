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
class AmbitusSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * noteheadGroup READ noteheadGroup CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * noteheadType READ noteheadType CONSTANT)

    Q_PROPERTY(mu::propertiespanel::PropertyItem * topTpc READ topTpc CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * bottomTpc READ bottomTpc CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * topOctave READ topOctave CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * bottomOctave READ bottomOctave CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * topPitch READ topPitch CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * bottomPitch READ bottomPitch CONSTANT)

    Q_PROPERTY(mu::propertiespanel::PropertyItem * direction READ direction CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * lineThickness READ lineThickness CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * parentheses READ parentheses CONSTANT)

public:
    explicit AmbitusSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository);

    Q_INVOKABLE void matchRangesToStaff();

    void createProperties() override;
    void requestElements() override;
    void loadProperties() override;
    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;

    PropertyItem* noteheadGroup() const;
    PropertyItem* noteheadType() const;

    PropertyItem* topTpc() const;
    PropertyItem* bottomTpc() const;
    PropertyItem* topOctave() const;
    PropertyItem* bottomOctave() const;
    PropertyItem* topPitch() const;
    PropertyItem* bottomPitch() const;

    PropertyItem* direction() const;
    PropertyItem* lineThickness() const;
    PropertyItem* parentheses() const;

private:
    PropertyItem* m_noteheadGroup = nullptr;
    PropertyItem* m_noteheadType = nullptr;

    PropertyItem* m_topTpc = nullptr;
    PropertyItem* m_bottomTpc = nullptr;
    PropertyItem* m_topOctave = nullptr;
    PropertyItem* m_bottomOctave = nullptr;
    PropertyItem* m_topPitch = nullptr;
    PropertyItem* m_bottomPitch = nullptr;

    PropertyItem* m_direction = nullptr;
    PropertyItem* m_lineThickness = nullptr;
    PropertyItem* m_parentheses = nullptr;
};
}
