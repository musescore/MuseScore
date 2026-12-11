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

#pragma once

#include <memory>

#include <QQmlParserStatus>
#include <qqmlintegration.h>

#include "notationscene/qml/MuseScore/NotationScene/abstractelementpopupmodel.h"

#include "text/textsettingsmodel.h"

namespace mu::propertiespanel {
class ElementRepositoryService;

class TextStylePopupModel : public notation::AbstractElementPopupModel, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)

    Q_PROPERTY(TextSettingsModel * textSettingsModel READ textSettingsModel CONSTANT)
    Q_PROPERTY(bool placeAbove READ placeAbove NOTIFY placeAboveChanged)

    QML_ELEMENT

public:
    explicit TextStylePopupModel(QObject* parent = nullptr);
    ~TextStylePopupModel();

    TextSettingsModel* textSettingsModel() const;

    Q_INVOKABLE void init() override;

    bool placeAbove() const;

signals:
    void placeAboveChanged();

private:
    void classBegin() override;
    void componentComplete() override {}
    void doInit();

    void updateItemRect() override;
    bool ignoreTextEditingChanges() const override { return false; }
    void onItemDestroyed() override;

    std::unique_ptr<ElementRepositoryService> m_elementRepositoryService;
    TextSettingsModel* m_textSettingsModel = nullptr;

    bool m_placeAbove = true;
};
}
