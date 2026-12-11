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
#include "horizontalframesettingsmodel.h"

#include <algorithm>

#include "translation.h"
#include "dataformatter.h"

using namespace mu::propertiespanel;
using namespace mu::engraving;

HorizontalFrameSettingsModel::HorizontalFrameSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                                           IElementRepositoryService* repository)
    : PropertiesPanelAbstractModel(parent, iocCtx, repository)
{
    setModelType(PropertiesPanelModelType::TYPE_HORIZONTAL_FRAME);
    setTitle(muse::qtrc("propertiespanel", "Horizontal frame"));
    setIcon(muse::ui::IconCode::Code::HORIZONTAL_FRAME);
    createProperties();
}

void HorizontalFrameSettingsModel::createProperties()
{
    m_frameWidth = buildPropertyItem(Pid::BOX_WIDTH);
    m_leftGap = buildPropertyItem(Pid::TOP_GAP);
    m_rightGap = buildPropertyItem(Pid::BOTTOM_GAP);
    m_shouldDisplayKeysAndBrackets = buildPropertyItem(Pid::CREATE_SYSTEM_HEADER);
    m_beforeInstrumentNames = buildPropertyItem(Pid::HBOX_BEFORE_INSTRUMENT_NAMES);
    m_isSizeSpatiumDependent = buildPropertyItem(Pid::SIZE_SPATIUM_DEPENDENT);
}

void HorizontalFrameSettingsModel::requestElements()
{
    m_elementList = m_repository->findElementsByType(ElementType::HBOX);
}

void HorizontalFrameSettingsModel::loadProperties()
{
    static const PropertyIdSet propertyIdSet {
        Pid::BOX_WIDTH,
        Pid::TOP_GAP,
        Pid::BOTTOM_GAP,
        Pid::CREATE_SYSTEM_HEADER,
        Pid::HBOX_BEFORE_INSTRUMENT_NAMES,
        Pid::SIZE_SPATIUM_DEPENDENT
    };

    loadProperties(propertyIdSet);
}

void HorizontalFrameSettingsModel::onNotationChanged(const PropertyIdSet& changedPropertyIdSet, const StyleIdSet&)
{
    loadProperties(changedPropertyIdSet);
}

void HorizontalFrameSettingsModel::loadProperties(const PropertyIdSet& propertyIdSet)
{
    if (muse::contains(propertyIdSet, Pid::BOX_WIDTH)) {
        loadPropertyItem(m_frameWidth, formatDoubleFunc);
    }

    if (muse::contains(propertyIdSet, Pid::TOP_GAP)) {
        loadPropertyItem(m_leftGap);
    }

    if (muse::contains(propertyIdSet, Pid::BOTTOM_GAP)) {
        loadPropertyItem(m_rightGap);
    }

    if (muse::contains(propertyIdSet, Pid::CREATE_SYSTEM_HEADER)) {
        loadPropertyItem(m_shouldDisplayKeysAndBrackets);
    }

    if (muse::contains(propertyIdSet, Pid::HBOX_BEFORE_INSTRUMENT_NAMES)) {
        // Legacy 1.x/2.x scores may contain frames nested inside other frames.
        // This property only applies to top-level frames.
        const bool topLevelFrames = std::none_of(m_elementList.cbegin(), m_elementList.cend(), [](const EngravingItem* frame) {
            const EngravingItem* parent = frame->ownershipParentItem();
            return parent && parent->isBox();
        });
        loadPropertyItem(m_beforeInstrumentNames);
        m_beforeInstrumentNames->setIsVisible(topLevelFrames);
    }

    if (muse::contains(propertyIdSet, Pid::SIZE_SPATIUM_DEPENDENT)) {
        loadPropertyItem(m_isSizeSpatiumDependent);
    }
}

PropertyItem* HorizontalFrameSettingsModel::frameWidth() const
{
    return m_frameWidth;
}

PropertyItem* HorizontalFrameSettingsModel::leftGap() const
{
    return m_leftGap;
}

PropertyItem* HorizontalFrameSettingsModel::rightGap() const
{
    return m_rightGap;
}

PropertyItem* HorizontalFrameSettingsModel::shouldDisplayKeysAndBrackets() const
{
    return m_shouldDisplayKeysAndBrackets;
}

PropertyItem* HorizontalFrameSettingsModel::beforeInstrumentNames() const
{
    return m_beforeInstrumentNames;
}

PropertyItem* HorizontalFrameSettingsModel::isSizeSpatiumDependent() const
{
    return m_isSizeSpatiumDependent;
}
