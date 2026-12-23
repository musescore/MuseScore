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

#include <qqmlintegration.h>

#include "propertiespanelabstractmodel.h"
#include "engraving/iengravingfontsprovider.h"

namespace mu::propertiespanel {
class SymbolSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * sym READ sym CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * scoreFont READ scoreFont CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * symbolSize READ symbolSize CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * symAngle READ symAngle CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * parentheses READ parentheses CONSTANT)

    Q_PROPERTY(QVariantList symFonts READ symFonts NOTIFY symFontsChanged)

    muse::GlobalInject<engraving::IEngravingFontsProvider> engravingFonts;

public:
    explicit SymbolSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository);

    void createProperties() override;
    void requestElements() override;
    void loadProperties() override;
    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;

    PropertyItem* sym() const;
    PropertyItem* scoreFont() const;
    PropertyItem* symbolSize() const;
    PropertyItem* symAngle() const;
    PropertyItem* parentheses() const;

    QVariantList symFonts();

signals:
    void symFontsChanged();

private:
    QList<mu::engraving::EngravingItem*> parenthesesTargetElements() const override;

    PropertyItem* m_sym = nullptr;
    PropertyItem* m_scoreFont = nullptr;
    PropertyItem* m_symbolSize = nullptr;
    PropertyItem* m_symAngle = nullptr;
    PropertyItem* m_parentheses = nullptr;

    QVariantList m_symFonts;
};
}
