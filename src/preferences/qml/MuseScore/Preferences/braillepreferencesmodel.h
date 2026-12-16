/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2023 MuseScore Limited and others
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

#include "async/asyncable.h"
#include "modularity/ioc.h"
#include "braille/ibrailleconfiguration.h"

namespace mu::preferences {
class BraillePreferencesModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT
    QML_ELEMENT;

    Q_PROPERTY(bool braillePanelEnabled READ braillePanelEnabled WRITE setBraillePanelEnabled NOTIFY braillePanelEnabledChanged)
    Q_PROPERTY(QString brailleTable READ brailleTable WRITE setBrailleTable NOTIFY brailleTableChanged)
    Q_PROPERTY(int intervalDirection READ intervalDirection WRITE setIntervalDirection NOTIFY intervalDirectionChanged)
    Q_PROPERTY(int barsToShow READ barsToShow WRITE setBarsToShow NOTIFY barsToShowChanged)
    Q_PROPERTY(bool showMeasureNumbers READ showMeasureNumbers WRITE setShowMeasureNumbers NOTIFY showMeasureNumbersChanged)
    Q_PROPERTY(int barAlignment READ barAlignment WRITE setBarAlignment NOTIFY barAlignmentChanged)

    muse::GlobalInject<braille::IBrailleConfiguration> brailleConfiguration;

public:
    explicit BraillePreferencesModel(QObject* parent = nullptr);

    Q_INVOKABLE void load();

    bool braillePanelEnabled() const;
    QString brailleTable() const;
    int intervalDirection() const;
    int barsToShow() const;
    bool showMeasureNumbers() const;
    int barAlignment() const;

    Q_INVOKABLE QStringList brailleTables() const;
    Q_INVOKABLE QVariantList intervalDirections() const;
    Q_INVOKABLE QVariantList barsToShowOptions() const;
    Q_INVOKABLE QVariantList barAlignmentOptions() const;

public slots:
    void setBraillePanelEnabled(bool value);
    void setBrailleTable(QString table);
    void setIntervalDirection(int direction);
    void setBarsToShow(int value);
    void setShowMeasureNumbers(bool value);
    void setBarAlignment(int value);

signals:
    void braillePanelEnabledChanged(bool value);
    void brailleTableChanged(QString value);
    void intervalDirectionChanged(int value);
    void barsToShowChanged(int value);
    void showMeasureNumbersChanged(bool value);
    void barAlignmentChanged(int value);
};
}
