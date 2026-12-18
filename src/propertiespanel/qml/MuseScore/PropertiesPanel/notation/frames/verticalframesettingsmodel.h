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

#include "engraving/dom/property.h"

namespace mu::propertiespanel {
class VerticalFrameSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * frameHeight READ frameHeight CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * autoSize READ autoSize CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * gapAbove READ gapAbove CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * gapBelow READ gapBelow CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * frameLeftMargin READ frameLeftMargin CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * frameRightMargin READ frameRightMargin CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * frameTopMargin READ frameTopMargin CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * frameBottomMargin READ frameBottomMargin CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * isSizeSpatiumDependent READ isSizeSpatiumDependent CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * paddingToNotationAbove READ paddingToNotationAbove CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * paddingToNotationBelow READ paddingToNotationBelow CONSTANT)

public:
    explicit VerticalFrameSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository);

    PropertyItem* frameHeight() const;
    PropertyItem* autoSize() const;
    PropertyItem* gapAbove() const;
    PropertyItem* gapBelow() const;
    PropertyItem* frameLeftMargin() const;
    PropertyItem* frameRightMargin() const;
    PropertyItem* frameTopMargin() const;
    PropertyItem* frameBottomMargin() const;
    PropertyItem* isSizeSpatiumDependent() const;
    PropertyItem* paddingToNotationAbove() const;
    PropertyItem* paddingToNotationBelow() const;

private:
    void createProperties() override;
    void onFrameHeightSet(const mu::engraving::Pid pid, const QVariant& newValue);
    void onFrameHeightReset(const mu::engraving::Pid pid);
    void onAutoSizeSet(bool enabled);
    void requestElements() override;
    void loadProperties() override;
    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;

    void loadProperties(const mu::engraving::PropertyIdSet& propertyIdSet);
    void loadHeightProperties();

    PropertyItem* m_frameHeight = nullptr;
    PropertyItem* m_autoSize = nullptr;
    PropertyItem* m_gapAbove = nullptr;
    PropertyItem* m_gapBelow = nullptr;
    PropertyItem* m_frameLeftMargin = nullptr;
    PropertyItem* m_frameRightMargin = nullptr;
    PropertyItem* m_frameTopMargin = nullptr;
    PropertyItem* m_frameBottomMargin = nullptr;
    PropertyItem* m_isSizeSpatiumDependent = nullptr;
    PropertyItem* m_paddingToNotationAbove = nullptr;
    PropertyItem* m_paddingToNotationBelow = nullptr;
};
}
