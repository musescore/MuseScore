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

#include "gradualtempochangesettingsmodel.h"

#include <algorithm>

#include "engraving/dom/gradualtempochange.h"

using namespace mu::propertiespanel;
using namespace mu::engraving;

GradualTempoChangeSettingsModel::GradualTempoChangeSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                                                 IElementRepositoryService* repository)
    : TextLineSettingsModel(parent, iocCtx, repository, ElementType::GRADUAL_TEMPO_CHANGE)
{
    setModelType(PropertiesPanelModelType::TYPE_GRADUAL_TEMPO_CHANGE);
    setTitle(muse::qtrc("propertiespanel", "Tempo change"));
    setIcon(muse::ui::IconCode::Code::TEMPO_CHANGE);

    createProperties();
}

void GradualTempoChangeSettingsModel::createProperties()
{
    TextLineSettingsModel::createProperties();

    isLineVisible()->setIsVisible(true);
    allowDiagonal()->setIsVisible(true);
    placement()->setIsVisible(true);

    m_snapBefore = buildPropertyItem(mu::engraving::Pid::SNAP_BEFORE);
    m_snapAfter = buildPropertyItem(mu::engraving::Pid::SNAP_AFTER);
    m_avoidRehearsalMarks = buildPropertyItem(mu::engraving::Pid::TEMPO_AVOID_REHEARSAL_MARKS);
}

void GradualTempoChangeSettingsModel::loadProperties()
{
    TextLineSettingsModel::loadProperties();

    loadPropertyItem(m_snapBefore);
    loadPropertyItem(m_snapAfter);
    loadPropertyItem(m_avoidRehearsalMarks);

    m_avoidRehearsalMarks->setIsVisible(std::any_of(m_elementList.cbegin(), m_elementList.cend(), [](const EngravingItem* item) {
        const GradualTempoChange* tempoChange = toGradualTempoChange(item);
        return tempoChange->rehearsalMarkOnSameSide(true) || tempoChange->rehearsalMarkOnSameSide(false);
    }));
}

PropertyItem* GradualTempoChangeSettingsModel::snapBefore() const
{
    return m_snapBefore;
}

PropertyItem* GradualTempoChangeSettingsModel::snapAfter() const
{
    return m_snapAfter;
}

PropertyItem* GradualTempoChangeSettingsModel::avoidRehearsalMarks() const
{
    return m_avoidRehearsalMarks;
}
