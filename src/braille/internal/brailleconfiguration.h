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

#ifndef MU_BRAILLE_BRAILLECONFIGURATION_H
#define MU_BRAILLE_BRAILLECONFIGURATION_H

#include "async/asyncable.h"

#include "ibrailleconfiguration.h"

namespace mu::engraving {
class BrailleConfiguration : public mu::braille::IBrailleConfiguration, public muse::async::Asyncable
{
public:
    void init();

    muse::async::Notification braillePanelEnabledChanged() const override;
    bool braillePanelEnabled() const override;
    void setBraillePanelEnabled(const bool enabled) override;

    muse::async::Notification intervalDirectionChanged() const override;
    braille::BrailleIntervalDirection intervalDirection() const override;
    void setIntervalDirection(const braille::BrailleIntervalDirection) override;

    muse::async::Notification brailleTableChanged() const override;
    QString brailleTable() const override;
    void setBrailleTable(const QString& table) override;
    QStringList brailleTableList() const override;

    muse::async::Notification barsToShowChanged() const override;
    braille::BrailleBarsToShow barsToShow() const override;
    void setBarsToShow(const braille::BrailleBarsToShow barsToShow) override;

    bool showMeasureNumbers() const override;
    void setShowMeasureNumbers(bool show) override;
    muse::async::Notification showMeasureNumbersChanged() const override;

    muse::async::Notification barAlignmentChanged() const override;
    braille::BrailleBarAlignment barAlignment() const override;
    void setBarAlignment(const braille::BrailleBarAlignment barAlignment) override;

private:
    muse::async::Notification m_braillePanelEnabledChanged;
    muse::async::Notification m_brailleTableChanged;
    muse::async::Notification m_intervalDirectionChanged;
    muse::async::Notification m_barsToShowChanged;
    muse::async::Notification m_showMeasureNumbersChanged;
    muse::async::Notification m_barAlignmentChanged;
};
}

#endif // MU_BRAILLE_BRAILLECONFIGURATION_H
