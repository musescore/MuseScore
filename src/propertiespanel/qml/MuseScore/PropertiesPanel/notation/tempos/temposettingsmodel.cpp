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
#include "temposettingsmodel.h"

#include <algorithm>

#include "engraving/dom/tempotext.h"

#include "dataformatter.h"

#include "translation.h"

using namespace mu::propertiespanel;

TempoSettingsModel::TempoSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository,
                                       PropertiesPanelModelType modelType)
    : PropertiesPanelAbstractModel(parent, iocCtx, repository)
{
    Q_ASSERT(modelType == PropertiesPanelModelType::TYPE_TEMPO
             || modelType == PropertiesPanelModelType::TYPE_A_TEMPO
             || modelType == PropertiesPanelModelType::TYPE_TEMPO_PRIMO
             );

    setModelType(modelType);

    switch (modelType) {
    case PropertiesPanelModelType::TYPE_TEMPO:
        setTitle(muse::qtrc("propertiespanel", "Tempo"));
        break;
    case PropertiesPanelModelType::TYPE_A_TEMPO:
        setTitle(muse::qtrc("propertiespanel", "A tempo"));
        break;
    case PropertiesPanelModelType::TYPE_TEMPO_PRIMO:
        setTitle(muse::qtrc("propertiespanel", "Tempo primo"));
        break;
    default:
        break;
    }

    setIcon(muse::ui::IconCode::Code::METRONOME);
    createProperties();
}

void TempoSettingsModel::createProperties()
{
    m_isFollowText
        = buildPropertyItem(mu::engraving::Pid::TEMPO_FOLLOW_TEXT, [this](const mu::engraving::Pid pid, const QVariant& newValue) {
        onPropertyValueChanged(pid, newValue);

        emit requestReloadPropertyItems();
    });

    m_tempo = buildPropertyItem(mu::engraving::Pid::TEMPO);
    m_avoidRehearsalMarks = buildPropertyItem(mu::engraving::Pid::TEMPO_AVOID_REHEARSAL_MARKS);
}

void TempoSettingsModel::requestElements()
{
    m_elementList = m_repository->findElementsByType(mu::engraving::ElementType::TEMPO_TEXT);
}

void TempoSettingsModel::loadProperties()
{
    loadPropertyItem(m_isFollowText);
    loadPropertyItem(m_tempo, formatDoubleFunc);
    loadPropertyItem(m_avoidRehearsalMarks);

    m_avoidRehearsalMarks->setIsVisible(std::any_of(m_elementList.cbegin(), m_elementList.cend(),
                                                    [](const mu::engraving::EngravingItem* item) {
        return toTempoText(item)->rehearsalMarkOnSameSide();
    }));
}

void TempoSettingsModel::onNotationChanged(const mu::engraving::PropertyIdSet&, const mu::engraving::StyleIdSet&)
{
    loadProperties();
}

PropertyItem* TempoSettingsModel::isFollowText() const
{
    return m_isFollowText;
}

PropertyItem* TempoSettingsModel::tempo() const
{
    return m_tempo;
}

PropertyItem* TempoSettingsModel::avoidRehearsalMarks() const
{
    return m_avoidRehearsalMarks;
}
