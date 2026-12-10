/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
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
#include "practicepreferencesmodel.h"

#include <algorithm>

#include "practice/practiceconfiguration.h"

using namespace muse;
using namespace mu::preferences;

PracticePreferencesModel::PracticePreferencesModel(QObject* parent)
    : QObject(parent)
{
    mu::practice::initializePracticeSettings();
}

int PracticePreferencesModel::audioAlignmentOffset() const
{
    return settings()->value(mu::practice::AUDIO_ALIGNMENT_OFFSET).toInt();
}

void PracticePreferencesModel::setAudioAlignmentOffset(int value)
{
    settings()->setSharedValue(mu::practice::AUDIO_ALIGNMENT_OFFSET, Val(std::clamp(value, -200, 200)));
    emit settingsChanged();
}

int PracticePreferencesModel::accompanimentLookahead() const
{
    return settings()->value(mu::practice::ACCOMPANIMENT_LOOKAHEAD).toInt();
}

void PracticePreferencesModel::setAccompanimentLookahead(int value)
{
    settings()->setSharedValue(mu::practice::ACCOMPANIMENT_LOOKAHEAD, Val(std::clamp(value, 0, 500)));
    emit settingsChanged();
}

int PracticePreferencesModel::conductorInterval() const
{
    return settings()->value(mu::practice::CONDUCTOR_INTERVAL).toInt();
}

void PracticePreferencesModel::setConductorInterval(int value)
{
    settings()->setSharedValue(mu::practice::CONDUCTOR_INTERVAL, Val(std::clamp(value, 1, 20)));
    emit settingsChanged();
}

bool PracticePreferencesModel::stopSessionOnPageExit() const
{
    return settings()->value(mu::practice::STOP_SESSION_ON_PAGE_EXIT).toBool();
}

void PracticePreferencesModel::setStopSessionOnPageExit(bool value)
{
    settings()->setSharedValue(mu::practice::STOP_SESSION_ON_PAGE_EXIT, Val(value));
    emit settingsChanged();
}

void PracticePreferencesModel::resetToDefaults()
{
    setAudioAlignmentOffset(0);
    setAccompanimentLookahead(50);
    setConductorInterval(5);
    setStopSessionOnPageExit(true);
}
