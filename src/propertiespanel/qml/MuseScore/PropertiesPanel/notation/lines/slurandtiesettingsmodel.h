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
class SlurAndTieSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * lineStyle READ lineStyle CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * direction READ direction CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * tiePlacement READ tiePlacement CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * minLength READ minLength CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * maskSlurTieSignatures READ maskSlurTieSignatures CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * maskSlurTieMeasureNumbers READ maskSlurTieMeasureNumbers CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * parentheses READ parentheses CONSTANT)
    Q_PROPERTY(bool isTiePlacementAvailable READ isTiePlacementAvailable NOTIFY isTiePlacementAvailableChanged)
    Q_PROPERTY(bool isMinLengthAvailable READ isMinLengthAvailable NOTIFY isMinLengthAvailableChanged)
    Q_PROPERTY(bool isLineStyleAvailable READ isLineStyleAvailable NOTIFY isLineStyleAvailableChanged)
    Q_PROPERTY(bool isLaissezVib READ isLaissezVib CONSTANT)

public:
    enum ElementType {
        Slur,
        Tie,
        LaissezVib,
        PartialTie,
        HammerOnPullOff,
    };

    explicit SlurAndTieSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository,
                                     ElementType elementType);

    PropertyItem* lineStyle() const;
    PropertyItem* direction() const;
    PropertyItem* tiePlacement() const;
    PropertyItem* minLength() const;
    PropertyItem* maskSlurTieSignatures() const;
    PropertyItem* maskSlurTieMeasureNumbers() const;
    PropertyItem* parentheses() const;

    bool isLaissezVib() const;

    bool isTiePlacementAvailable() const;
    bool isMinLengthAvailable() const;
    bool isLineStyleAvailable() const;

    Q_INVOKABLE QVariantList possibleLineStyles() const;

signals:
    void isTiePlacementAvailableChanged(bool available);
    void isMinLengthAvailableChanged(bool available);
    void isLineStyleAvailableChanged(bool available);

private:
    void createProperties() override;
    void loadProperties() override;
    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;

    void updateIsTiePlacementAvailable();
    void updateIsMinLengthAvailable();
    void updateisLineStyleAvailable();

    PropertyItem* m_lineStyle = nullptr;
    PropertyItem* m_direction = nullptr;
    PropertyItem* m_tiePlacement = nullptr;
    PropertyItem* m_minLength = nullptr;
    PropertyItem* m_maskSlurTieSignatures = nullptr;
    PropertyItem* m_maskSlurTieMeasureNumbers = nullptr;
    PropertyItem* m_parentheses = nullptr;

    bool m_isTiePlacementAvailable = false;
    bool m_isMinLengthAvailable = false;
    bool m_isLineStyleAvailable = false;

    bool m_isLaissezVib = false;
};
}
