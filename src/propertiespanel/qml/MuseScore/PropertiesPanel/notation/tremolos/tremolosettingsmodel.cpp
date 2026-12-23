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
#include "tremolosettingsmodel.h"

#include <QList>

#include "translation.h"

#include "engraving/dom/tremolotwochord.h"
#include "engraving/editing/editparentheses.h"

using namespace mu::propertiespanel;
using namespace mu::engraving;

TremoloSettingsModel::TremoloSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                           IElementRepositoryService* repository)
    : PropertiesPanelAbstractModel(parent, iocCtx, repository)
{
    setModelType(PropertiesPanelModelType::TYPE_TREMOLO);
    setTitle(muse::qtrc("propertiespanel", "Tremolos"));
    setIcon(muse::ui::IconCode::Code::TREMOLO_TWO_NOTES);
    createProperties();
}

void TremoloSettingsModel::createProperties()
{
    m_style = buildPropertyItem(mu::engraving::Pid::TREMOLO_STYLE,
                                [this](const Pid pid, const QVariant& newValue) {
        setPropertyValue(m_twoChordTremolos, pid, newValue);
        loadProperties();
    },
                                nullptr,
                                [this](const Pid pid) {
        resetPropertyValue(m_twoChordTremolos, pid);
        loadProperties();
    });
    m_direction = buildPropertyItem(mu::engraving::Pid::STEM_DIRECTION,
                                    [this](const Pid pid, const QVariant& newValue) {
        setPropertyValue(m_twoChordTremolos, pid, newValue);
        loadProperties();
    },
                                    nullptr,
                                    [this](const Pid pid) {
        resetPropertyValue(m_twoChordTremolos, pid);
        loadProperties();
    });
    m_parentheses = buildParenthesesPropertyItem();
}

void TremoloSettingsModel::requestElements()
{
    m_elementList.clear();
    m_twoChordTremolos.clear();

    for (EngravingItem* it : m_repository->findElementsByType(ElementType::TREMOLO_TWOCHORD)) {
        if (item_cast<TremoloTwoChord*>(it)->customStyleApplicable()) {
            m_twoChordTremolos << it;
            m_elementList << it;
        }
    }

    for (EngravingItem* it : m_repository->findElementsByType(ElementType::TREMOLO_SINGLECHORD)) {
        m_elementList << it;
    }
}

void TremoloSettingsModel::loadProperties(const PropertyIdSet& propertyIdSet)
{
    if (muse::contains(propertyIdSet, Pid::TREMOLO_STYLE)) {
        if (m_twoChordTremolos.isEmpty()) {
            m_style->setIsVisible(false);
            m_style->setIsEnabled(false);
        } else {
            loadPropertyItem(m_style, m_twoChordTremolos);
            m_style->setIsVisible(true);
        }
    }
    if (muse::contains(propertyIdSet, Pid::STEM_DIRECTION)) {
        if (m_twoChordTremolos.isEmpty()) {
            m_direction->setIsVisible(false);
            m_direction->setIsEnabled(false);
        } else {
            loadPropertyItem(m_direction, m_twoChordTremolos);
            m_direction->setIsVisible(true);
        }
    }
}

void TremoloSettingsModel::loadProperties()
{
    loadProperties(PropertyIdSet { Pid::TREMOLO_STYLE, Pid::STEM_DIRECTION });
    loadParenthesesPropertyItem(m_parentheses);
}

void TremoloSettingsModel::onNotationChanged(const PropertyIdSet& changedPropertyIdSet, const StyleIdSet& changedStyleIdSet)
{
    loadProperties(changedPropertyIdSet);

    if (hasParenthesesChange(changedPropertyIdSet, changedStyleIdSet)) {
        loadParenthesesPropertyItem(m_parentheses);
    }
}

QList<EngravingItem*> TremoloSettingsModel::parenthesesTargetElements() const
{
    QList<EngravingItem*> targets;
    for (EngravingItem* item : m_elementList) {
        if (item && item->type() == ElementType::TREMOLO_SINGLECHORD && EditParentheses::canHaveParentheses(item)) {
            targets.push_back(item);
        }
    }
    return targets;
}

PropertyItem* TremoloSettingsModel::style() const
{
    return m_style;
}

PropertyItem* TremoloSettingsModel::direction() const
{
    return m_direction;
}

PropertyItem* TremoloSettingsModel::parentheses() const
{
    return m_parentheses;
}
