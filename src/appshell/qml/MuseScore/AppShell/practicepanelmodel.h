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

#include <QString>
#include <QVariantList>
#include <QTime>
#include <qqmlintegration.h>

#include "async/asyncable.h"
#include "context/iglobalcontext.h"
#include "midi/imidiconfiguration.h"
#include "midi/imidiinport.h"
#include "modularity/ioc.h"
#include "notation/inotationconfiguration.h"
#include "playback/iplaybackcontroller.h"
#include "practice/ipracticecontroller.h"

namespace mu::appshell {
class PracticePanelModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QVariantList parts READ parts NOTIFY partsChanged)
    Q_PROPERTY(QString selectedPartId READ selectedPartId WRITE setSelectedPartId NOTIFY selectedPartIdChanged)
    Q_PROPERTY(QString supportMessage READ supportMessage NOTIFY supportMessageChanged)
    Q_PROPERTY(QString midiInputDeviceName READ midiInputDeviceName NOTIFY midiInputDeviceChanged)
    Q_PROPERTY(QString sessionStateName READ sessionStateName NOTIFY sessionStateChanged)
    Q_PROPERTY(QString sessionStatus READ sessionStatus NOTIFY sessionStateChanged)
    Q_PROPERTY(QString feedbackMessage READ feedbackMessage NOTIFY feedbackChanged)
    Q_PROPERTY(QString expectedTargetText READ expectedTargetText NOTIFY feedbackChanged)
    Q_PROPERTY(int correctTargets READ correctTargets NOTIFY sessionStateChanged)
    Q_PROPERTY(int incorrectNotes READ incorrectNotes NOTIFY sessionStateChanged)
    Q_PROPERTY(QVariantList toleranceOptions READ toleranceOptions CONSTANT)
    Q_PROPERTY(int toleranceUnits READ toleranceUnits NOTIFY sessionStateChanged)
    Q_PROPERTY(bool isActive READ isActive NOTIFY sessionStateChanged)
    Q_PROPERTY(bool canStart READ canStart NOTIFY availabilityChanged)
    Q_PROPERTY(bool canStop READ canStop NOTIFY sessionStateChanged)
    Q_PROPERTY(bool practiceModeEnabled READ isPracticeModeEnabled
               WRITE setPracticeModeEnabled NOTIFY practiceModeChanged)
    Q_PROPERTY(bool canTogglePracticeMode READ canTogglePracticeMode NOTIFY availabilityChanged)
    Q_PROPERTY(int countInBars READ countInBars WRITE setCountInBars NOTIFY countInBarsChanged)
    Q_PROPERTY(int repeatOccurrenceIndex READ repeatOccurrenceIndex NOTIFY repeatOccurrenceChanged)
    Q_PROPERTY(int repeatOccurrenceCount READ repeatOccurrenceCount NOTIFY repeatOccurrenceChanged)
    Q_PROPERTY(bool isPlaybackRunning READ isPlaybackRunning NOTIFY sessionStateChanged)
    Q_PROPERTY(bool canTogglePlayback READ canTogglePlayback NOTIFY sessionStateChanged)
    Q_PROPERTY(QTime playTime READ playTime NOTIFY playbackPositionChanged)
    Q_PROPERTY(int measureNumber READ measureNumber NOTIFY playbackPositionChanged)
    Q_PROPERTY(int beatNumber READ beatNumber NOTIFY playbackPositionChanged)

    muse::ContextInject<mu::context::IGlobalContext> globalContext = { this };
    muse::ContextInject<mu::practice::IPracticeController> practiceController = { this };
    muse::ContextInject<mu::playback::IPlaybackController> playbackController = { this };
    muse::GlobalInject<mu::notation::INotationConfiguration> notationConfiguration;

public:
    explicit PracticePanelModel(QObject* parent = nullptr);

    Q_INVOKABLE void init();
    Q_INVOKABLE void onPageVisibilityChanged(bool visible);

    QVariantList parts() const;
    QString selectedPartId() const;
    void setSelectedPartId(const QString& partId);
    QString supportMessage() const;
    QString midiInputDeviceName() const;
    QString sessionStateName() const;
    QString sessionStatus() const;
    QString feedbackMessage() const;
    QString expectedTargetText() const;
    int correctTargets() const;
    int incorrectNotes() const;
    QVariantList toleranceOptions() const;
    int toleranceUnits() const;
    bool isActive() const;
    bool canStart() const;
    bool canStop() const;
    bool isPracticeModeEnabled() const;
    bool canTogglePracticeMode() const;
    void setPracticeModeEnabled(bool enabled);
    int countInBars() const;
    void setCountInBars(int bars);
    Q_INVOKABLE void startSession();
    Q_INVOKABLE void stopSession();
    Q_INVOKABLE bool setToleranceUnits(int units);
    Q_INVOKABLE void setRepeatOccurrenceIndex(int index);
    Q_INVOKABLE void togglePlayback();
    int repeatOccurrenceIndex() const;
    int repeatOccurrenceCount() const;
    bool isPlaybackRunning() const;
    bool canTogglePlayback() const;
    QTime playTime() const;
    int measureNumber() const;
    int beatNumber() const;

signals:
    void partsChanged();
    void selectedPartIdChanged();
    void supportMessageChanged();
    void midiInputDeviceChanged();
    void sessionStateChanged();
    void feedbackChanged();
    void availabilityChanged();
    void practiceModeChanged();
    void countInBarsChanged();
    void repeatOccurrenceChanged();
    void playbackPositionChanged();

private:
    void refreshParts();
    void refreshSessionState();
    void refreshMidiInputDevice();
    bool hasPart(const QString& partId) const;

    muse::GlobalInject<muse::midi::IMidiConfiguration> midiConfiguration;
    muse::ContextInject<muse::midi::IMidiInPort> midiInPort = { this };

    QVariantList m_parts;
    QString m_selectedPartId;
    QString m_supportMessage;
    QString m_partError;
    QString m_midiInputDeviceName;
    bool m_initialized = false;
    practice::PracticeSessionState m_sessionState;
    practice::PracticeFeedback m_feedback;
};
}
