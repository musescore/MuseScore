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
#ifndef MU_BRAILLE_IBRAILLECONFIGURATION_H
#define MU_BRAILLE_IBRAILLECONFIGURATION_H

#include <QString>

#include "modularity/imoduleinterface.h"
#include "async/notification.h"

#include "brailletypes.h"

namespace mu::braille {
class IBrailleConfiguration : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(IBrailleConfiguration)

public:
    virtual ~IBrailleConfiguration() = default;

    virtual muse::async::Notification braillePanelEnabledChanged() const = 0;
    virtual bool braillePanelEnabled() const = 0;
    virtual void setBraillePanelEnabled(const bool enabled) = 0;

    virtual muse::async::Notification intervalDirectionChanged() const = 0;
    virtual BrailleIntervalDirection intervalDirection() const = 0;
    virtual void setIntervalDirection(const BrailleIntervalDirection direction) = 0;

    virtual muse::async::Notification brailleTableChanged() const = 0;
    virtual QString brailleTable() const = 0;
    virtual void setBrailleTable(const QString& table) = 0;
    virtual QStringList brailleTableList() const = 0;

    virtual muse::async::Notification barsToShowChanged() const = 0;
    virtual BrailleBarsToShow barsToShow() const = 0;
    virtual void setBarsToShow(const BrailleBarsToShow barsToShow) = 0;

    virtual bool showMeasureNumbers() const = 0;
    virtual void setShowMeasureNumbers(bool show) = 0;
    virtual muse::async::Notification showMeasureNumbersChanged() const = 0;

    virtual muse::async::Notification barAlignmentChanged() const = 0;
    virtual BrailleBarAlignment barAlignment() const = 0;
    virtual void setBarAlignment(const BrailleBarAlignment barAlignment) = 0;
};
}

#endif // MU_BRAILLE_IBRAILLECONFIGURATION_H
