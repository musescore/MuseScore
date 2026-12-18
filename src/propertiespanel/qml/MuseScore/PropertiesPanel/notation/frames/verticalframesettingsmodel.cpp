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
#include "verticalframesettingsmodel.h"

#include "engraving/dom/box.h"

#include "dataformatter.h"

#include "translation.h"

using namespace mu::propertiespanel;
using namespace mu::engraving;

VerticalFrameSettingsModel::VerticalFrameSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                                       IElementRepositoryService* repository)
    : PropertiesPanelAbstractModel(parent, iocCtx, repository)
{
    setModelType(PropertiesPanelModelType::TYPE_VERTICAL_FRAME);
    setTitle(muse::qtrc("propertiespanel", "Vertical frame"));
    setIcon(muse::ui::IconCode::Code::VERTICAL_FRAME);
    createProperties();
}

void VerticalFrameSettingsModel::createProperties()
{
    m_frameHeight = buildPropertyItem(Pid::BOX_HEIGHT,
                                      [this](const Pid pid, const QVariant& newValue) { onFrameHeightSet(pid, newValue); },
                                      nullptr,
                                      [this](const Pid pid) { onFrameHeightReset(pid); });
    m_autoSize = buildPropertyItem(Pid::BOX_AUTOSIZE,
                                   [this](Pid, const QVariant& newValue) { onAutoSizeSet(newValue.toBool()); });
    m_gapAbove = buildPropertyItem(Pid::TOP_GAP);
    m_gapBelow = buildPropertyItem(Pid::BOTTOM_GAP);
    m_frameLeftMargin = buildPropertyItem(Pid::LEFT_MARGIN);
    m_frameRightMargin = buildPropertyItem(Pid::RIGHT_MARGIN);
    m_frameTopMargin = buildPropertyItem(Pid::TOP_MARGIN);
    m_frameBottomMargin = buildPropertyItem(Pid::BOTTOM_MARGIN);
    m_isSizeSpatiumDependent = buildPropertyItem(Pid::SIZE_SPATIUM_DEPENDENT);
    m_paddingToNotationAbove = buildPropertyItem(Pid::PADDING_TO_NOTATION_ABOVE);
    m_paddingToNotationBelow = buildPropertyItem(Pid::PADDING_TO_NOTATION_BELOW);
}

void VerticalFrameSettingsModel::onFrameHeightSet(const Pid pid, const QVariant& newValue)
{
    if (m_elementList.empty()) {
        return;
    }

    beginCommand(TranslatableString("undoableAction", "Edit %1").arg(propertyUserName(pid)));

    for (EngravingItem* element : m_elementList) {
        VBox* vbox = toVBox(element);
        IF_ASSERT_FAILED(vbox) {
            continue;
        }

        vbox->undoChangeProperty(Pid::BOX_AUTOSIZE, false);

        mu::engraving::PropertyFlags ps = vbox->propertyFlags(pid);

        if (ps == mu::engraving::PropertyFlags::STYLED) {
            ps = mu::engraving::PropertyFlags::UNSTYLED;
        }

        PropertyValue propValue = valueToElementUnits(pid, newValue, vbox);
        vbox->undoChangeProperty(pid, propValue, ps);
    }

    updateNotation();
    endCommand();
    loadHeightProperties();
}

void VerticalFrameSettingsModel::onFrameHeightReset(const Pid pid)
{
    if (m_elementList.empty()) {
        return;
    }

    beginCommand(TranslatableString("undoableAction", "Reset %1").arg(propertyUserName(pid)));

    for (EngravingItem* element : m_elementList) {
        VBox* vbox = toVBox(element);
        IF_ASSERT_FAILED(vbox) {
            continue;
        }

        vbox->undoResetProperty(pid);
        vbox->undoChangeProperty(Pid::BOX_AUTOSIZE, true);
    }

    updateNotation();
    endCommand();
    loadHeightProperties();
}

void VerticalFrameSettingsModel::onAutoSizeSet(bool enabled)
{
    if (m_elementList.empty()) {
        return;
    }

    beginCommand(TranslatableString("undoableAction", "Adjust vertical frame height automatically"));

    for (EngravingItem* element : m_elementList) {
        VBox* vbox = toVBox(element);
        if (vbox->isAutoSizeEnabled() == enabled) {
            continue;
        }
        if (!enabled) {
            // Keep the current size when switching from automatic to manual height.
            vbox->undoChangeProperty(Pid::BOX_HEIGHT, vbox->renderedBoxHeight());
        }
        vbox->undoChangeProperty(Pid::BOX_AUTOSIZE, enabled);
    }

    updateNotation();
    endCommand();
    loadHeightProperties();
}

void VerticalFrameSettingsModel::requestElements()
{
    m_elementList = m_repository->findElementsByType(ElementType::VBOX);
}

void VerticalFrameSettingsModel::loadProperties()
{
    static const PropertyIdSet propertyIdSet {
        Pid::BOX_HEIGHT,
        Pid::BOX_AUTOSIZE,
        Pid::TOP_GAP,
        Pid::BOTTOM_GAP,
        Pid::LEFT_MARGIN,
        Pid::RIGHT_MARGIN,
        Pid::TOP_MARGIN,
        Pid::BOTTOM_MARGIN,
        Pid::SIZE_SPATIUM_DEPENDENT,
        Pid::PADDING_TO_NOTATION_ABOVE,
        Pid::PADDING_TO_NOTATION_BELOW,
    };

    loadProperties(propertyIdSet);
}

void VerticalFrameSettingsModel::onNotationChanged(const PropertyIdSet& changedPropertyIdSet, const StyleIdSet&)
{
    loadProperties(changedPropertyIdSet);
}

void VerticalFrameSettingsModel::loadProperties(const mu::engraving::PropertyIdSet& propertyIdSet)
{
    if (muse::contains(propertyIdSet, Pid::BOX_HEIGHT) || muse::contains(propertyIdSet, Pid::BOX_AUTOSIZE)) {
        loadHeightProperties();
    }

    if (muse::contains(propertyIdSet, Pid::TOP_GAP)) {
        loadPropertyItem(m_gapAbove, formatDoubleFunc);
    }

    if (muse::contains(propertyIdSet, Pid::BOTTOM_GAP)) {
        loadPropertyItem(m_gapBelow, formatDoubleFunc);
    }

    if (muse::contains(propertyIdSet, Pid::LEFT_MARGIN)) {
        loadPropertyItem(m_frameLeftMargin);
    }

    if (muse::contains(propertyIdSet, Pid::RIGHT_MARGIN)) {
        loadPropertyItem(m_frameRightMargin);
    }

    if (muse::contains(propertyIdSet, Pid::TOP_MARGIN)) {
        loadPropertyItem(m_frameTopMargin);
    }

    if (muse::contains(propertyIdSet, Pid::BOTTOM_MARGIN)) {
        loadPropertyItem(m_frameBottomMargin);
    }

    if (muse::contains(propertyIdSet, Pid::SIZE_SPATIUM_DEPENDENT)) {
        loadPropertyItem(m_isSizeSpatiumDependent);
    }

    if (muse::contains(propertyIdSet, Pid::PADDING_TO_NOTATION_ABOVE)) {
        loadPropertyItem(m_paddingToNotationAbove);
    }

    if (muse::contains(propertyIdSet, Pid::PADDING_TO_NOTATION_BELOW)) {
        loadPropertyItem(m_paddingToNotationBelow);
    }
}

void VerticalFrameSettingsModel::loadHeightProperties()
{
    loadPropertyItem(m_autoSize);
    m_frameHeight->setIsEnabled(!m_elementList.empty());
    if (m_elementList.empty()) {
        return;
    }

    QVariant height;
    bool mixedHeight = false;
    bool hasManualHeight = false;
    for (const EngravingItem* element : m_elementList) {
        const VBox* vbox = toVBox(element);
        const Spatium size = vbox->isAutoSizeEnabled() ? vbox->renderedBoxHeight() : vbox->boxHeight();
        const double displayedHeight = formatDoubleFunc(size.val());
        if (!height.isValid()) {
            height = displayedHeight;
        } else if (height.toDouble() != displayedHeight) {
            mixedHeight = true;
        }
        hasManualHeight |= !vbox->isAutoSizeEnabled();
    }
    m_frameHeight->updateCurrentValue(mixedHeight ? QVariant() : height);
    m_frameHeight->setIsModified(hasManualHeight);
}

PropertyItem* VerticalFrameSettingsModel::frameHeight() const
{
    return m_frameHeight;
}

PropertyItem* VerticalFrameSettingsModel::autoSize() const
{
    return m_autoSize;
}

PropertyItem* VerticalFrameSettingsModel::gapAbove() const
{
    return m_gapAbove;
}

PropertyItem* VerticalFrameSettingsModel::gapBelow() const
{
    return m_gapBelow;
}

PropertyItem* VerticalFrameSettingsModel::frameLeftMargin() const
{
    return m_frameLeftMargin;
}

PropertyItem* VerticalFrameSettingsModel::frameRightMargin() const
{
    return m_frameRightMargin;
}

PropertyItem* VerticalFrameSettingsModel::frameTopMargin() const
{
    return m_frameTopMargin;
}

PropertyItem* VerticalFrameSettingsModel::frameBottomMargin() const
{
    return m_frameBottomMargin;
}

PropertyItem* VerticalFrameSettingsModel::isSizeSpatiumDependent() const
{
    return m_isSizeSpatiumDependent;
}

PropertyItem* VerticalFrameSettingsModel::paddingToNotationAbove() const
{
    return m_paddingToNotationAbove;
}

PropertyItem* VerticalFrameSettingsModel::paddingToNotationBelow() const
{
    return m_paddingToNotationBelow;
}
