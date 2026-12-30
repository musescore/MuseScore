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

#include "restsettingsmodel.h"

#include "engraving/editing/editparentheses.h"

using namespace mu::engraving;

namespace mu::propertiespanel {
RestSettingsModel::RestSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository)
    : PropertiesPanelAbstractModel(parent, iocCtx, repository)
{
    setModelType(PropertiesPanelModelType::TYPE_REST_REST);
    createProperties();
}

PropertyItem* RestSettingsModel::alignWithOtherRests() const
{
    return m_alignWithOtherRests;
}

PropertyItem* RestSettingsModel::parentheses() const
{
    return m_parentheses;
}

void RestSettingsModel::createProperties()
{
    m_alignWithOtherRests = buildPropertyItem(Pid::ALIGN_WITH_OTHER_RESTS);
    m_parentheses = buildParenthesesPropertyItem();
}

void RestSettingsModel::requestElements()
{
    m_elementList = m_repository->findElementsByType(ElementType::REST);
}

void RestSettingsModel::loadProperties()
{
    loadPropertyItem(m_alignWithOtherRests);
    loadParenthesesPropertyItem(m_parentheses);
}

void RestSettingsModel::onNotationChanged(const PropertyIdSet& changedPropertyIdSet, const StyleIdSet& changedStyleIdSet)
{
    if (muse::contains(changedPropertyIdSet, Pid::ALIGN_WITH_OTHER_RESTS)) {
        loadPropertyItem(m_alignWithOtherRests);
    }

    if (hasParenthesesChange(changedPropertyIdSet, changedStyleIdSet)) {
        loadParenthesesPropertyItem(m_parentheses);
    }
}

QList<EngravingItem*> RestSettingsModel::parenthesesTargetElements() const
{
    QList<EngravingItem*> targets;
    for (EngravingItem* item : m_elementList) {
        if (EditParentheses::canHaveParentheses(item)) {
            targets.push_back(item);
        }
    }
    return targets;
}
} // namespace mu::propertiespanel
