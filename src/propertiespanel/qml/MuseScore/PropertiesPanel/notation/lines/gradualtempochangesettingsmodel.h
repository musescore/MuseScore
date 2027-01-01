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

#include "textlinesettingsmodel.h"

namespace mu::propertiespanel {
class GradualTempoChangeSettingsModel : public TextLineSettingsModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * snapBefore READ snapBefore CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * snapAfter READ snapAfter CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * avoidRehearsalMarks READ avoidRehearsalMarks CONSTANT)

public:
    explicit GradualTempoChangeSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                             IElementRepositoryService* repository);

    PropertyItem* snapBefore() const;
    PropertyItem* snapAfter() const;
    PropertyItem* avoidRehearsalMarks() const;

private:
    void createProperties() override;
    void loadProperties() override;

    PropertyItem* m_snapBefore = nullptr;
    PropertyItem* m_snapAfter = nullptr;
    PropertyItem* m_avoidRehearsalMarks = nullptr;
};
}
