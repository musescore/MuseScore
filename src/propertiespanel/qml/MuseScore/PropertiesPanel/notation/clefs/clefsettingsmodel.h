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
class ClefSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * parentheses READ parentheses CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * shouldShowCourtesy READ shouldShowCourtesy CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * clefToBarlinePosition READ clefToBarlinePosition CONSTANT)
    Q_PROPERTY(bool isClefToBarPosAvailable READ isClefToBarPosAvailable NOTIFY isClefToBarPosAvailableChanged)
    Q_PROPERTY(bool isCourtesyClefAvailable READ isCourtesyClefAvailable NOTIFY isCourtesyClefAvailableChanged)

public:
    explicit ClefSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository);

    void createProperties() override;
    void requestElements() override;
    void loadProperties() override;
    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;

    PropertyItem* parentheses() const;
    PropertyItem* shouldShowCourtesy() const;
    PropertyItem* clefToBarlinePosition() const;

    bool isClefToBarPosAvailable() const;
    bool isCourtesyClefAvailable() const;

private slots:
    void setIsClefToBarPosAvailable(bool available);
    void setIsCourtesyClefAvailable(bool available);

signals:
    void isClefToBarPosAvailableChanged(bool newValue);
    void isCourtesyClefAvailableChanged(bool newValue);

private:
    PropertyItem* m_parentheses = nullptr;
    PropertyItem* m_shouldShowCourtesy = nullptr;
    PropertyItem* m_clefToBarlinePosition = nullptr;

    bool m_isClefToBarPosAvailable = true;
    bool m_isCourtesyClefAvailable = true;
    void updatePropertiesAvailable();
};
}
