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
class GlissandoSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * lineType READ lineType CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * showText READ showText CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * text READ text CONSTANT)

    Q_PROPERTY(mu::propertiespanel::PropertyItem * thickness READ thickness CONSTANT)

    Q_PROPERTY(mu::propertiespanel::PropertyItem * lineStyle READ lineStyle CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * dashLineLength READ dashLineLength CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * dashGapLength READ dashGapLength CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * parentheses READ parentheses CONSTANT)

public:
    explicit GlissandoSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository);

    PropertyItem* lineType() const;
    PropertyItem* showText() const;
    PropertyItem* text() const;

    PropertyItem* thickness() const;

    PropertyItem* lineStyle() const;
    PropertyItem* dashLineLength() const;
    PropertyItem* dashGapLength() const;
    PropertyItem* parentheses() const;

    Q_INVOKABLE QVariantList possibleLineTypes() const;

private:
    void createProperties() override;
    void loadProperties() override;
    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;
    void onUpdateGlissPropertiesAvailability();

    PropertyItem* m_lineType = nullptr;
    PropertyItem* m_showText = nullptr;
    PropertyItem* m_text = nullptr;

    PropertyItem* m_thickness = nullptr;

    PropertyItem* m_lineStyle = nullptr;
    PropertyItem* m_dashLineLength = nullptr;
    PropertyItem* m_dashGapLength = nullptr;
    PropertyItem* m_parentheses = nullptr;
};
}
