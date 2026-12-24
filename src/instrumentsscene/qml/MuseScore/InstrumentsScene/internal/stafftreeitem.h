/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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

#include <QVariantMap>

#include "abstractlayoutpaneltreeitem.h"

#include "notation/inotation.h"

namespace mu::instrumentsscene {
struct LinkIndicator {
    bool up = false;
    bool down = false;
    bool showsIcon = false;
    bool dimmed = false;

    bool operator==(const LinkIndicator&) const = default;
    QVariantMap toMap() const;
};

class StaffTreeItem : public AbstractLayoutPanelTreeItem
{
    Q_OBJECT

    Q_PROPERTY(bool isLinked READ isLinked NOTIFY linkedStavesChanged FINAL)
    Q_PROPERTY(QString linkDescription READ linkDescription NOTIFY linkedStavesChanged FINAL)
    Q_PROPERTY(QVariantMap linkIndicator READ linkIndicatorMap NOTIFY linkIndicatorChanged FINAL)

    QML_ELEMENT;
    QML_UNCREATABLE("Must be created in C++ only")

public:
    StaffTreeItem(notation::IMasterNotationPtr masterNotation, notation::INotationPtr notation, QObject* parent);

    void init(const notation::Staff* masterStaff);

    QString staffName() const;

    bool isLinked() const;
    QString linkDescription() const;
    void setLinkedStaffTitles(const QStringList& titles);

    const LinkIndicator& linkIndicator() const;
    QVariantMap linkIndicatorMap() const;
    void setLinkIndicator(const LinkIndicator& indicator);

    void collectRemoval(notation::INotationParts::ItemsRemoval& removal) const override;

signals:
    void linkedStavesChanged();
    void linkIndicatorChanged();

private:
    void updateAccessibleTitle();

    bool m_isInited = false;
    QString m_staffName;
    QStringList m_linkedStaffTitles;
    LinkIndicator m_linkIndicator;
};
}
