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
class TempoSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * followText READ isFollowText CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * tempo READ tempo CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * avoidRehearsalMarks READ avoidRehearsalMarks CONSTANT)

public:
    explicit TempoSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository,
                                PropertiesPanelModelType modelType);

    void createProperties() override;
    void requestElements() override;
    void loadProperties() override;

    PropertyItem* isFollowText() const;
    PropertyItem* tempo() const;
    PropertyItem* avoidRehearsalMarks() const;

private:
    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;

    PropertyItem* m_isFollowText = nullptr;
    PropertyItem* m_tempo = nullptr;
    PropertyItem* m_avoidRehearsalMarks = nullptr;
};
}
