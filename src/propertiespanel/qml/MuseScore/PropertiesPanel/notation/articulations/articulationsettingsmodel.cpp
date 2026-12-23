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
#include "articulationsettingsmodel.h"

#include "engraving/dom/articulation.h"
#include "engraving/dom/tapping.h"
#include "engraving/editing/editparentheses.h"

#include "log.h"
#include "translation.h"

using namespace mu::propertiespanel;
using namespace mu::engraving;

ArticulationSettingsModel::ArticulationSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                                     IElementRepositoryService* repository, PropertiesPanelModelType type)
    : PropertiesPanelAbstractModel(parent, iocCtx, repository)
{
    setModelType(type);
    setTitle(type == PropertiesPanelModelType::TYPE_ARTICULATION ? muse::qtrc("propertiespanel",
                                                                              "Articulation") : muse::qtrc("propertiespanel", "Tapping"));
    setIcon(muse::ui::IconCode::Code::ARTICULATION);
    createProperties();
}

void ArticulationSettingsModel::createProperties()
{
    m_placement = buildPropertyItem(mu::engraving::Pid::ARTICULATION_ANCHOR);
    m_parentheses = buildParenthesesPropertyItem();
}

void ArticulationSettingsModel::requestElements()
{
    m_elementList = m_repository->findElementsByType(mu::engraving::ElementType::ARTICULATION);

    QList<mu::engraving::EngravingItem*> tappings = m_repository->findElementsByType(mu::engraving::ElementType::TAPPING);
    for (mu::engraving::EngravingItem* tapping : tappings) {
        m_elementList.push_back(tapping);
    }

    QList<mu::engraving::EngravingItem*> halfSlurSegs
        = m_repository->findElementsByType(mu::engraving::ElementType::TAPPING_HALF_SLUR_SEGMENT);
    for (mu::engraving::EngravingItem* halfSlurSeg : halfSlurSegs) {
        TappingHalfSlur* halfSlur = toTappingHalfSlur(toTappingHalfSlurSegment(halfSlurSeg)->spanner());
        Tapping* tapping = halfSlur->tapping();
        m_elementList.push_back(tapping);
    }
}

void ArticulationSettingsModel::loadProperties()
{
    loadPropertyItem(m_placement);
    loadParenthesesPropertyItem(m_parentheses);
    updateIsPlacementAvailable();
}

void ArticulationSettingsModel::onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                                                  const mu::engraving::StyleIdSet& changedStyleIdSet)
{
    if (muse::contains(changedPropertyIdSet, Pid::ARTICULATION_ANCHOR)) {
        loadPropertyItem(m_placement);
    }

    if (hasParenthesesChange(changedPropertyIdSet, changedStyleIdSet)) {
        loadParenthesesPropertyItem(m_parentheses);
    }
}

void ArticulationSettingsModel::updateIsPlacementAvailable()
{
    bool available = false;
    for (EngravingItem* item : m_elementList) {
        if (!item->isTapping()) {
            available = true;
            break;
        }

        Tapping* tapping = toTapping(item);
        bool hasSymbol = tapping->hand() == TappingHand::RIGHT || tapping->lhShowItems() != LHTappingShowItems::HALF_SLUR;
        if (hasSymbol) {
            available = true;
            break;
        }
    }

    if (available != m_isPlacementAvailable) {
        m_isPlacementAvailable = available;
        emit isPlacementAvailableChanged(m_isPlacementAvailable);
    }
}

QList<EngravingItem*> ArticulationSettingsModel::parenthesesTargetElements() const
{
    QList<EngravingItem*> targets;
    for (EngravingItem* item : m_elementList) {
        if (EditParentheses::canHaveParentheses(item)) {
            targets.push_back(item);
        }
    }
    return targets;
}

PropertyItem* ArticulationSettingsModel::placement() const
{
    return m_placement;
}

PropertyItem* ArticulationSettingsModel::parentheses() const
{
    return m_parentheses;
}

bool ArticulationSettingsModel::isPlacementAvailable() const
{
    return m_isPlacementAvailable;
}
