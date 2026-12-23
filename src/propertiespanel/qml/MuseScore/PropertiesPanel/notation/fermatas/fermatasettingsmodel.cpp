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
#include "fermatasettingsmodel.h"

#include "translation.h"

using namespace mu::propertiespanel;

FermataSettingsModel::FermataSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                           IElementRepositoryService* repository)
    : PropertiesPanelAbstractModel(parent, iocCtx, repository)
{
    setModelType(PropertiesPanelModelType::TYPE_FERMATA);
    setTitle(muse::qtrc("propertiespanel", "Fermata"));
    setIcon(muse::ui::IconCode::Code::FERMATA);
    createProperties();
}

void FermataSettingsModel::createProperties()
{
    m_placementType = buildPropertyItem(mu::engraving::Pid::PLACEMENT);
    m_parentheses = buildParenthesesPropertyItem();
}

void FermataSettingsModel::requestElements()
{
    m_elementList = m_repository->findElementsByType(mu::engraving::ElementType::FERMATA);
}

void FermataSettingsModel::loadProperties()
{
    loadPropertyItem(m_placementType);
    loadParenthesesPropertyItem(m_parentheses);
}

void FermataSettingsModel::onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                                             const mu::engraving::StyleIdSet& changedStyleIdSet)
{
    if (muse::contains(changedPropertyIdSet, mu::engraving::Pid::PLACEMENT)) {
        loadPropertyItem(m_placementType);
    }

    if (hasParenthesesChange(changedPropertyIdSet, changedStyleIdSet)) {
        loadParenthesesPropertyItem(m_parentheses);
    }
}

PropertyItem* FermataSettingsModel::placementType() const
{
    return m_placementType;
}

PropertyItem* FermataSettingsModel::parentheses() const
{
    return m_parentheses;
}
