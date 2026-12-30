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
#include "timesignaturesettingsmodel.h"

#include "dataformatter.h"
#include "translation.h"

#include "engraving/dom/layoutbreak.h"
#include "engraving/dom/measure.h"

#include "palette/palettecommands.h"

using namespace mu::propertiespanel;
using namespace mu::palette;

TimeSignatureSettingsModel::TimeSignatureSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                                       IElementRepositoryService* repository)
    : PropertiesPanelAbstractModel(parent, iocCtx, repository)
{
    setModelType(PropertiesPanelModelType::TYPE_TIME_SIGNATURE);
    setTitle(muse::qtrc("propertiespanel", "Time signature"));
    setIcon(muse::ui::IconCode::Code::TIME_SIGNATURE);
    createProperties();
}

void TimeSignatureSettingsModel::createProperties()
{
    m_parentheses = buildParenthesesPropertyItem();
    m_horizontalScale = buildPropertyItem(mu::engraving::Pid::SCALE,
                                          [this](const mu::engraving::Pid pid, const QVariant& newValue) {
        onPropertyValueChanged(pid, QSizeF(newValue.toDouble(), m_verticalScale->value().toDouble()));
    },
                                          [this](const mu::engraving::Sid sid, const QVariant& newValue) {
        updateStyleValue(sid, QSizeF(newValue.toDouble(), m_verticalScale->value().toDouble()));
        emit requestReloadPropertyItems();
    });

    m_verticalScale = buildPropertyItem(mu::engraving::Pid::SCALE,
                                        [this](const mu::engraving::Pid pid, const QVariant& newValue) {
        onPropertyValueChanged(pid, QSizeF(m_horizontalScale->value().toDouble(), newValue.toDouble()));
    },
                                        [this](const mu::engraving::Sid sid, const QVariant& newValue) {
        updateStyleValue(sid, QSizeF(m_horizontalScale->value().toDouble(), newValue.toDouble()));
        emit requestReloadPropertyItems();
    });

    m_shouldShowCourtesy = buildPropertyItem(mu::engraving::Pid::SHOW_COURTESY);
}

void TimeSignatureSettingsModel::requestElements()
{
    m_elementList = m_repository->findElementsByType(mu::engraving::ElementType::TIMESIG);
}

void TimeSignatureSettingsModel::loadProperties()
{
    loadParenthesesPropertyItem(m_parentheses);
    loadPropertyItem(m_horizontalScale, [](const QVariant& elementPropertyValue) -> QVariant {
        return muse::DataFormatter::roundDouble(elementPropertyValue.value<QSizeF>().width());
    });

    loadPropertyItem(m_verticalScale, [](const QVariant& elementPropertyValue) -> QVariant {
        return muse::DataFormatter::roundDouble(elementPropertyValue.value<QSizeF>().height());
    });

    loadPropertyItem(m_shouldShowCourtesy);

    bool enableCourtesy = true;

    for (const mu::engraving::EngravingItem* element : m_elementList) {
        if (element->generated()) {
            m_isGenerated = true;
        }

        const engraving::Measure* measure = element->findMeasure();
        const engraving::Measure* prevMeasure = measure ? measure->prevMeasure() : nullptr;
        const engraving::LayoutBreak* sectionBreak = prevMeasure ? prevMeasure->sectionBreakElement() : nullptr;
        if (sectionBreak && !sectionBreak->showCourtesy()) {
            enableCourtesy = false;
            break;
        }
    }

    m_shouldShowCourtesy->setIsEnabled(!m_isGenerated && enableCourtesy);
    m_horizontalScale->setIsEnabled(!m_isGenerated);
    m_verticalScale->setIsEnabled(!m_isGenerated);
}

void TimeSignatureSettingsModel::onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                                                   const mu::engraving::StyleIdSet& changedStyleIdSet)
{
    if (muse::contains(changedPropertyIdSet, mu::engraving::Pid::SCALE)
        || muse::contains(changedPropertyIdSet, mu::engraving::Pid::SHOW_COURTESY)) {
        loadProperties();
        return;
    }

    if (hasParenthesesChange(changedPropertyIdSet, changedStyleIdSet)) {
        loadParenthesesPropertyItem(m_parentheses);
    }
}

void TimeSignatureSettingsModel::showTimeSignatureProperties()
{
    commandDispatcher()->dispatch(OpenTimeSignaturePropertiesCommand {});
}

PropertyItem* TimeSignatureSettingsModel::parentheses() const
{
    return m_parentheses;
}

PropertyItem* TimeSignatureSettingsModel::horizontalScale() const
{
    return m_horizontalScale;
}

PropertyItem* TimeSignatureSettingsModel::verticalScale() const
{
    return m_verticalScale;
}

PropertyItem* TimeSignatureSettingsModel::shouldShowCourtesy() const
{
    return m_shouldShowCourtesy;
}
