/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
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
#include "breathsettingsmodel.h"

#include "translation.h"

using namespace mu::propertiespanel;
using namespace mu::engraving;

BreathSettingsModel::BreathSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                         IElementRepositoryService* repository)
    : PropertiesPanelAbstractModel(parent, iocCtx, repository)
{
    setModelType(PropertiesPanelModelType::TYPE_BREATH_NOTATION);
    setTitle(muse::qtrc("propertiespanel", "Breath & pause"));
    setIcon(muse::ui::IconCode::Code::FERMATA);
    createProperties();
}

void BreathSettingsModel::createProperties()
{
    m_placement = buildPropertyItem(Pid::PLACEMENT);
    m_parentheses = buildParenthesesPropertyItem();
}

void BreathSettingsModel::requestElements()
{
    m_elementList = m_repository->findElementsByType(ElementType::BREATH);
}

void BreathSettingsModel::loadProperties()
{
    loadPropertyItem(m_placement);
    loadParenthesesPropertyItem(m_parentheses);
}

void BreathSettingsModel::onNotationChanged(const PropertyIdSet& changedPropertyIdSet, const StyleIdSet& changedStyleIdSet)
{
    if (muse::contains(changedPropertyIdSet, Pid::PLACEMENT)) {
        loadPropertyItem(m_placement);
    }

    if (hasParenthesesChange(changedPropertyIdSet, changedStyleIdSet)) {
        loadParenthesesPropertyItem(m_parentheses);
    }
}

PropertyItem* BreathSettingsModel::placement() const
{
    return m_placement;
}

PropertyItem* BreathSettingsModel::parentheses() const
{
    return m_parentheses;
}
