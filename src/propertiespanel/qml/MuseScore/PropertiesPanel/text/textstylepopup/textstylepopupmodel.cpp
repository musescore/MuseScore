/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include "textstylepopupmodel.h"

#include "internal/elementrepositoryservice.h"

using namespace mu::notation;
using namespace mu::propertiespanel;

TextStylePopupModel::TextStylePopupModel(QObject* parent)
    : AbstractElementPopupModel(PopupModelType::TYPE_TEXT, parent)
    , m_elementRepositoryService{std::make_unique<ElementRepositoryService>()}
{
}

TextStylePopupModel::~TextStylePopupModel() = default;

void TextStylePopupModel::classBegin()
{
    doInit();
}

void TextStylePopupModel::doInit()
{
    AbstractElementPopupModel::init();

    IF_ASSERT_FAILED(m_item) {
        return;
    }

    m_textSettingsModel = new TextSettingsModel(this, iocContext(), m_elementRepositoryService.get());
    m_textSettingsModel->init();

    m_elementRepositoryService->updateElementList({ m_item }, engraving::SelState::LIST);
}

void TextStylePopupModel::init()
{
}

void TextStylePopupModel::onItemDestroyed()
{
    AbstractElementPopupModel::onItemDestroyed();
    m_elementRepositoryService->updateElementList({}, engraving::SelState::NONE);
}

TextSettingsModel* TextStylePopupModel::textSettingsModel() const
{
    return m_textSettingsModel;
}

void TextStylePopupModel::updateItemRect()
{
    QRect rect;
    bool placeAbove = true;

    if (m_item) {
        // See also `EditModeRenderer::drawTextBase`
        const double m = m_item->spatium();
        rect = fromLogical(m_item->canvasBoundingRect().adjusted(-m, -m, m, m)).toQRect();

        placeAbove = m_item->placeAbove() || !m_item->hasStaff();
    }

    if (m_itemRect != rect) {
        m_itemRect = rect;
        emit itemRectChanged(rect);
    }

    if (m_placeAbove != placeAbove) {
        m_placeAbove = placeAbove;
        emit placeAboveChanged();
    }
}

bool TextStylePopupModel::placeAbove() const
{
    return m_placeAbove;
}
