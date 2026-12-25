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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include <qqmlintegration.h>

#include "modelwithstavecenteringoptions.h"

namespace mu::propertiespanel {
class LyricsLineSettingsModel : public ModelWithStaveCenteringOptions
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * thickness READ thickness CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * verse READ verse CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * placement READ placement CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * parentheses READ parentheses CONSTANT)

    Q_PROPERTY(bool isPartialLyricsLine READ isPartialLyricsLine CONSTANT)

public:
    enum ElementType {
        LyricsLine,
        PartialLyricsLine
    };
    explicit LyricsLineSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository,
                                     ElementType elementType);

    PropertyItem* thickness() const;
    PropertyItem* verse() const;
    PropertyItem* placement() const;
    PropertyItem* parentheses() const;
    bool isPartialLyricsLine() const;

private:
    void createProperties() override;
    void loadProperties() override;
    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;

    PropertyItem* m_thickness = nullptr;
    PropertyItem* m_verse = nullptr;
    PropertyItem* m_placement = nullptr;
    PropertyItem* m_parentheses = nullptr;

    bool m_isPartialLyricsLine = false;
};
}
