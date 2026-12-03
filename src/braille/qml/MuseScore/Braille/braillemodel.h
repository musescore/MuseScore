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

#pragma once

#include <QObject>
#include <qqmlintegration.h>

#include "async/asyncable.h"
#include "project/iprojectsession.h"
#include "modularity/ioc.h"
#include "notation/inotationconfiguration.h"

#include "ibrailleconfiguration.h"
#include "inotationbraille.h"

namespace mu::braille {
class BrailleModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    Q_PROPERTY(QString brailleInfo READ brailleInfo NOTIFY brailleInfoChanged)
    Q_PROPERTY(int cursorPosition READ cursorPosition WRITE setCursorPosition NOTIFY cursorPositionChanged)
    Q_PROPERTY(int currentItemPositionStart READ currentItemPositionStart NOTIFY currentItemChanged)
    Q_PROPERTY(int currentItemPositionEnd READ currentItemPositionEnd NOTIFY currentItemChanged)
    Q_PROPERTY(QString keys READ keys WRITE setKeys NOTIFY keysFired)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY braillePanelEnabledChanged)
    Q_PROPERTY(int inputMethod READ inputMethod NOTIFY inputMethodChanged)
    Q_PROPERTY(bool noteInputActive READ noteInputActive NOTIFY cursorColorChanged)
    Q_PROPERTY(QString cursorColor READ cursorColor NOTIFY cursorColorChanged)

    QML_ELEMENT

    muse::GlobalInject<notation::INotationConfiguration> notationConfiguration;
    muse::GlobalInject<braille::IBrailleConfiguration> brailleConfiguration;
    muse::ContextInject<project::IProjectSession> context = { this };
    muse::ContextInject<braille::INotationBraille> notationBraille = { this };

public:
    explicit BrailleModel(QObject* parent = nullptr);

    Q_INVOKABLE void load();

    QString brailleInfo() const;

    int cursorPosition() const;
    void setCursorPosition(int pos);

    int currentItemPositionStart() const;
    int currentItemPositionEnd() const;

    QString keys() const;
    void setKeys(const QString& sequence);

    bool enabled() const;
    void setEnabled(bool e);

    int inputMethod() const;
    bool noteInputActive() const;
    Q_INVOKABLE void toggleInputMethod();
    bool isNavigationMode();
    bool isBrailleInputMode();

    QString cursorColor() const;

signals:
    void brailleInfoChanged();
    void cursorPositionChanged();
    void currentItemChanged();
    void keysFired();
    void braillePanelEnabledChanged();
    void inputMethodChanged();
    void cursorColorChanged();

private:
    void onCurrentNotationChanged();

    void listenChangesInBraille();
    void listenChangesInnotationBraille();
    void listenCursorPositionChanges();
    void listenCurrentItemChanges();
    void listenKeys();
    void listenBraillePanelEnabledChanges();
    void listenInputMethodChanges();
    void listenCursorColorChanges();
};
}
