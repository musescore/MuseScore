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
#include "stafftreeitem.h"

#include "engraving/dom/part.h"

#include "log.h"

using namespace mu::instrumentsscene;
using namespace mu::notation;

StaffTreeItem::StaffTreeItem(IMasterNotationPtr masterNotation, INotationPtr notation, QObject* parent)
    : AbstractLayoutPanelTreeItem(LayoutPanelItemType::STAFF, masterNotation, notation, parent)
{
    connect(this, &AbstractLayoutPanelTreeItem::isVisibleChanged, [this](bool isVisible) {
        if (!m_isInited) {
            return;
        }
        if (isVisible && !this->parentItem()->isVisible()) {
            this->parentItem()->setIsVisible(true, false);
        }

        this->notation()->parts()->setStaffVisible(id(), isVisible);
    });

    // After setTitle() has set the title as the accessible title
    connect(this, &AbstractLayoutPanelTreeItem::titleChanged, this, &StaffTreeItem::updateAccessibleTitle);

    setSettingsAvailable(true);
    setSettingsEnabled(true);
    setIsRemovable(true);
    setIsSelectable(true);
}

void StaffTreeItem::init(const Staff* masterStaff)
{
    IF_ASSERT_FAILED(masterStaff) {
        return;
    }

    const Staff* staff = notation()->parts()->staff(masterStaff->id());

    // Staff::show() would be false while the instrument is combined; the row is disabled instead (see PartTreeItem)
    bool visible = staff && staff->visible() && staff->part()->isVisible();

    if (!staff) {
        staff = masterStaff;
    }

    m_staffName = staff->staffType()->longName();
    if (m_staffName.isEmpty()) {
        m_staffName = staff->staffName();
    }

    setId(staff->id());
    setTitle(m_staffName);
    setIsVisible(visible);

    m_isInited = true;
}

QString StaffTreeItem::staffName() const
{
    return m_staffName;
}

bool StaffTreeItem::isLinked() const
{
    return !m_linkedStaffTitles.isEmpty();
}

QString StaffTreeItem::linkDescription() const
{
    if (m_linkedStaffTitles.isEmpty()) {
        return QString();
    }

    //: Tooltip of a linked staff's link icon, e.g. "Linked to Tablature (1)"
    return muse::qtrc("layoutpanel", "Linked to %1").arg(m_linkedStaffTitles.join(", "));
}

void StaffTreeItem::setLinkedStaffTitles(const QStringList& titles)
{
    if (m_linkedStaffTitles == titles) {
        return;
    }

    m_linkedStaffTitles = titles;
    emit linkedStavesChanged();
    updateAccessibleTitle();
}

const StaffTreeItem::LinkLines& StaffTreeItem::linkLines() const
{
    return m_linkLines;
}

QVariantMap StaffTreeItem::linkLinesMap() const
{
    return {
        { "up", m_linkLines.up },
        { "down", m_linkLines.down },
        { "showsIcon", m_linkLines.showsIcon },
        { "dimmed", m_linkLines.dimmed },
    };
}

void StaffTreeItem::setLinkLines(const LinkLines& lines)
{
    if (m_linkLines == lines) {
        return;
    }

    m_linkLines = lines;
    emit linkLinesChanged();
}

void StaffTreeItem::collectRemoval(INotationParts::ItemsRemoval& removal) const
{
    removal.staffIds.push_back(id());
}

void StaffTreeItem::updateAccessibleTitle()
{
    if (m_linkedStaffTitles.isEmpty()) {
        setAccessibleTitle(title());
        return;
    }

    //: Screen reader name of a linked staff: its title, then the staves it's linked to,
    //: e.g. "Tablature (1). Linked to Tablature (2)"
    setAccessibleTitle(muse::qtrc("layoutpanel", "%1. Linked to %2").arg(title(), m_linkedStaffTitles.join(", ")));
}
