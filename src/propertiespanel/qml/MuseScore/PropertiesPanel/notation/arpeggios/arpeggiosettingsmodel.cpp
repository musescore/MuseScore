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
#include "arpeggiosettingsmodel.h"

#include "translation.h"

using namespace mu::propertiespanel;
using namespace mu::engraving;

ArpeggioSettingsModel::ArpeggioSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                             IElementRepositoryService* repository)
    : PropertiesPanelAbstractModel(parent, iocCtx, repository)
{
    setModelType(PropertiesPanelModelType::TYPE_ARPEGGIO_NOTATION);
    setTitle(muse::qtrc("propertiespanel", "Arpeggio"));
    setIcon(muse::ui::IconCode::Code::MINIMAL_UI_ARPEGGIOS);
    createProperties();
}

void ArpeggioSettingsModel::createProperties()
{
    m_parentheses = buildParenthesesPropertyItem();
}

void ArpeggioSettingsModel::requestElements()
{
    m_elementList = m_repository->findElementsByType(ElementType::ARPEGGIO);
}

void ArpeggioSettingsModel::loadProperties()
{
    loadParenthesesPropertyItem(m_parentheses);
}

void ArpeggioSettingsModel::onNotationChanged(const PropertyIdSet& changedPropertyIdSet, const StyleIdSet& changedStyleIdSet)
{
    if (hasParenthesesChange(changedPropertyIdSet, changedStyleIdSet)) {
        loadParenthesesPropertyItem(m_parentheses);
    }
}

PropertyItem* ArpeggioSettingsModel::parentheses() const
{
    return m_parentheses;
}
