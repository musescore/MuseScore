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
#include "brailleconfigurationstub.h"

using namespace mu;

namespace mu::braille {
muse::async::Notification BrailleConfigurationStub::braillePanelEnabledChanged() const
{
    return {};
}

bool BrailleConfigurationStub::braillePanelEnabled() const
{
    return false;
}

void BrailleConfigurationStub::setBraillePanelEnabled(const bool)
{
}

muse::async::Notification BrailleConfigurationStub::intervalDirectionChanged() const
{
    return {};
}

BrailleIntervalDirection BrailleConfigurationStub::intervalDirection() const
{
    return {};
}

void BrailleConfigurationStub::setIntervalDirection(const BrailleIntervalDirection)
{
}

muse::async::Notification BrailleConfigurationStub::brailleTableChanged() const
{
    return {};
}

QString BrailleConfigurationStub::brailleTable() const
{
    return {};
}

void BrailleConfigurationStub::setBrailleTable(const QString&)
{
}

QStringList BrailleConfigurationStub::brailleTableList() const
{
    return {};
}

muse::async::Notification BrailleConfigurationStub::barsToShowChanged() const
{
    return {};
}

BrailleBarsToShow BrailleConfigurationStub::barsToShow() const
{
    return BrailleBarsToShow::One;
}

void BrailleConfigurationStub::setBarsToShow(const BrailleBarsToShow)
{
}

muse::async::Notification BrailleConfigurationStub::barAlignmentChanged() const
{
    return {};
}

BrailleBarAlignment BrailleConfigurationStub::barAlignment() const
{
    return BrailleBarAlignment::BarOverBar;
}

void BrailleConfigurationStub::setBarAlignment(const BrailleBarAlignment)
{
}

bool BrailleConfigurationStub::showMeasureNumbers() const
{
    return true;
}

void BrailleConfigurationStub::setShowMeasureNumbers(bool)
{
}

muse::async::Notification BrailleConfigurationStub::showMeasureNumbersChanged() const
{
    return muse::async::Notification();
}
}
