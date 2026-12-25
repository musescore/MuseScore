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
class StemSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * parentheses READ parentheses CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * thickness READ thickness CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * length READ length CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * offset READ offset CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * stemDirection READ stemDirection CONSTANT)

    Q_PROPERTY(bool useStraightNoteFlags READ useStraightNoteFlags WRITE setUseStraightNoteFlags NOTIFY useStraightNoteFlagsChanged)

public:
    explicit StemSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository);

    PropertyItem* parentheses() const;
    PropertyItem* thickness() const;
    PropertyItem* length() const;

    PropertyItem* offset() const;
    PropertyItem* stemDirection() const;

    bool useStraightNoteFlags() const;
    void setUseStraightNoteFlags(bool use);

signals:
    void useStraightNoteFlagsChanged();

private:
    void onStemDirectionChanged(mu::engraving::DirectionV newDirection);

    void createProperties() override;
    void requestElements() override;
    void loadProperties() override;
    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;

    void loadProperties(const mu::engraving::PropertyIdSet& propertyIdSet);

    bool shouldUpdateWhenEmpty() const override;

    PropertyItem* m_parentheses = nullptr;
    PropertyItem* m_thickness = nullptr;
    PropertyItem* m_length = nullptr;
    PointFPropertyItem* m_offset = nullptr;
    PropertyItem* m_stemDirection = nullptr;
};
}
