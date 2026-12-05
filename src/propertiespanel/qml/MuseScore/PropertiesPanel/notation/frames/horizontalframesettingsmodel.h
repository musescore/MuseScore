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
class HorizontalFrameSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * frameWidth READ frameWidth CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * leftGap READ leftGap CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * rightGap READ rightGap CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * shouldDisplayKeysAndBrackets READ shouldDisplayKeysAndBrackets CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * beforeInstrumentNames READ beforeInstrumentNames CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * isSizeSpatiumDependent READ isSizeSpatiumDependent CONSTANT)

public:
    explicit HorizontalFrameSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                          IElementRepositoryService* repository);

    PropertyItem* frameWidth() const;
    PropertyItem* leftGap() const;
    PropertyItem* rightGap() const;
    PropertyItem* shouldDisplayKeysAndBrackets() const;
    PropertyItem* beforeInstrumentNames() const;
    PropertyItem* isSizeSpatiumDependent() const;

private:
    void createProperties() override;
    void requestElements() override;
    void loadProperties() override;
    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;

    void loadProperties(const mu::engraving::PropertyIdSet& propertyIdSet);

    PropertyItem* m_frameWidth = nullptr;
    PropertyItem* m_leftGap = nullptr;
    PropertyItem* m_rightGap = nullptr;
    PropertyItem* m_shouldDisplayKeysAndBrackets = nullptr;
    PropertyItem* m_beforeInstrumentNames = nullptr;
    PropertyItem* m_isSizeSpatiumDependent = nullptr;
};
}
