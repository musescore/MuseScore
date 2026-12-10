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
#pragma once

#include <qqmlintegration.h>
#include <QObject>

namespace mu::preferences {
class PracticePreferencesModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int audioAlignmentOffset READ audioAlignmentOffset WRITE setAudioAlignmentOffset NOTIFY settingsChanged)
    Q_PROPERTY(int accompanimentLookahead READ accompanimentLookahead
               WRITE setAccompanimentLookahead NOTIFY settingsChanged)
    Q_PROPERTY(int conductorInterval READ conductorInterval WRITE setConductorInterval NOTIFY settingsChanged)
    Q_PROPERTY(bool stopSessionOnPageExit READ stopSessionOnPageExit
               WRITE setStopSessionOnPageExit NOTIFY settingsChanged)

public:
    explicit PracticePreferencesModel(QObject* parent = nullptr);
    int audioAlignmentOffset() const;
    void setAudioAlignmentOffset(int value);
    int accompanimentLookahead() const;
    void setAccompanimentLookahead(int value);
    int conductorInterval() const;
    void setConductorInterval(int value);
    bool stopSessionOnPageExit() const;
    void setStopSessionOnPageExit(bool value);
    Q_INVOKABLE void resetToDefaults();

signals:
    void settingsChanged();
};
}
