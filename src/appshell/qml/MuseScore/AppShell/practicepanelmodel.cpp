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
#include "practicepanelmodel.h"
#include "practicepartlist.h"

#include <cmath>
#include <numeric>

#include <QPointer>
#include <QStringList>
#include <QVariantMap>

#include "global/utils.h"
#include "async/notifylist.h"
#include "notation/imasternotation.h"
#include "notation/inotation.h"
#include "notation/inotationplayback.h"
#include "notation/inotationparts.h"
#include "practice/practiceconfiguration.h"
#include "translation.h"
#include "log.h"

using namespace mu::appshell;

namespace {
QString formatTolerance(int units)
{
    if (units <= 0) {
        return muse::qtrc("appshell", "None");
    }

    constexpr int denominator = 64;
    const int divisor = std::gcd(units, denominator);
    return muse::qtrc("appshell", "± %1/%2 quarter note").arg(units / divisor).arg(denominator / divisor);
}
}

PracticePanelModel::PracticePanelModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
}

void PracticePanelModel::init()
{
    if (const auto session = projectSession()) {
        session->currentNotationChanged().onNotify(this, [this]() {
            refreshParts();
            refreshSessionState();
        });
    }

    if (const auto port = midiInPort()) {
        port->availableDevicesChanged().onNotify(this, [this]() {
            refreshMidiInputDevice();
        });
        port->deviceChanged().onNotify(this, [this]() {
            refreshMidiInputDevice();
        });
    }

    if (const auto controller = practiceController()) {
        controller->sessionStateChanged().onNotify(this, [this]() {
            refreshSessionState();
        });
        controller->feedbackChanged().onNotify(this, [this]() {
            refreshSessionState();
        });
        controller->practiceModeChanged().onNotify(this, [this]() {
            refreshSessionState();
        });
        controller->practicePositionChanged().onNotify(this, [this]() {
            emit practicePositionChanged();
        });
        controller->practiceTracksChanged().onNotify(this, [this]() {
            emit availabilityChanged();
        });
    }
    if (const auto playback = playbackController()) {
        playback->playbackPositionChanged().onReceive(this, [this](muse::secs_t) {
            syncStartPosition();
        });
    }

    syncStartPosition();
    refreshParts();
    refreshSessionState();
    refreshMidiInputDevice();
}

void PracticePanelModel::syncStartPosition()
{
    if (isActive()) {
        return;
    }
    const auto masterNotation = projectSession() ? projectSession()->masterNotation() : nullptr;
    const auto playback = playbackController();
    const auto controller = practiceController();
    if (!masterNotation || !masterNotation->playback() || !playback || !controller) {
        return;
    }
    const int rawTick = masterNotation->playback()->secToTick(playback->playbackPosition());
    if (rawTick != m_sessionState.startPositionTick || m_sessionState.startOccurrenceCount <= 0) {
        controller->setStartPositionTick(rawTick);
        refreshSessionState();
    }
}

void PracticePanelModel::onPageVisibilityChanged(bool visible)
{
    mu::practice::initializePracticeSettings();
    if (visible) {
        if (playbackController()) {
            playbackController()->setPlayToggleHandler([guard = QPointer<PracticePanelModel>(this)]() {
                if (!guard) {
                    return muse::make_ok();
                }
                guard->togglePlayback();
                return muse::make_ok();
            });
        }
        syncStartPosition();
        refreshParts();
        refreshSessionState();
        refreshMidiInputDevice();
        LOGI() << "Practice availability: controller=" << bool(practiceController())
               << ", parts=" << m_parts.size() << ", selectedPart=" << m_selectedPartId
               << ", supportMessage=" << m_supportMessage;
        return;
    }

    if (playbackController()) {
        playbackController()->setPlayToggleHandler({});
    }
    if (!settings()->value(mu::practice::STOP_SESSION_ON_PAGE_EXIT).toBool() || !isActive()) {
        return;
    }

    stopSession();
}

QVariantList PracticePanelModel::parts() const
{
    return m_parts;
}

QString PracticePanelModel::selectedPartId() const
{
    return m_selectedPartId;
}

void PracticePanelModel::setSelectedPartId(const QString& partId)
{
    if (isActive() || (partId == m_selectedPartId) || (!partId.isEmpty() && !hasPart(partId))) {
        return;
    }

    m_selectedPartId = partId;
    m_partError.clear();
    if (isPracticeModeEnabled() && !partId.isEmpty()) {
        const auto controller = practiceController();
        if (!controller || !controller->setPracticeModeEnabled(true, partId.toStdString())) {
            m_partError = muse::qtrc("appshell", "Could not initialize practice audio for the selected part.");
        }
    }
    emit selectedPartIdChanged();
    emit partsChanged();
    emit availabilityChanged();
    emit feedbackChanged();
}

QString PracticePanelModel::supportMessage() const
{
    return m_supportMessage;
}

QString PracticePanelModel::midiInputDeviceName() const
{
    return m_midiInputDeviceName;
}

QString PracticePanelModel::sessionStateName() const
{
    switch (m_sessionState.state) {
    case practice::PracticeState::Idle: return QStringLiteral("Idle");
    case practice::PracticeState::CountIn: return QStringLiteral("CountIn");
    case practice::PracticeState::Running: return QStringLiteral("Running");
    case practice::PracticeState::Waiting: return QStringLiteral("Waiting");
    case practice::PracticeState::Paused: return QStringLiteral("Paused");
    case practice::PracticeState::Complete: return QStringLiteral("Complete");
    case practice::PracticeState::Aborted: return QStringLiteral("Aborted");
    }

    return QStringLiteral("Unknown");
}

QString PracticePanelModel::sessionStatus() const
{
    if (!m_sessionState.statusText.empty()) {
        return QString::fromStdString(m_sessionState.statusText);
    }

    return muse::qtrc("appshell", "No active practice session.");
}

QString PracticePanelModel::feedbackMessage() const
{
    if (!m_supportMessage.isEmpty()) {
        return m_supportMessage;
    }
    if (!m_partError.isEmpty()) {
        return m_partError;
    }
    return QString::fromStdString(m_feedback.message);
}

QString PracticePanelModel::expectedTargetText() const
{
    if (m_feedback.expectedPitches && !m_feedback.expectedPitches->empty()) {
        QStringList pitchNames;
        pitchNames.reserve(static_cast<qsizetype>(m_feedback.expectedPitches->size()));
        for (const int pitch : *m_feedback.expectedPitches) {
            pitchNames.push_back(QString::fromStdString(muse::pitchToString(pitch)));
        }
        return pitchNames.join(QStringLiteral(" + "));
    }

    if (m_sessionState.state == practice::PracticeState::Complete) {
        return muse::qtrc("appshell", "All targets complete.");
    }

    return muse::qtrc("appshell", "No current target.");
}

int PracticePanelModel::correctTargets() const
{
    return m_sessionState.correctTargets;
}

int PracticePanelModel::incorrectNotes() const
{
    return m_sessionState.incorrectNotes;
}

QVariantList PracticePanelModel::toleranceOptions() const
{
    QVariantList options;
    for (int units = 0; units <= 16; ++units) {
        options.append(QVariantMap { { QStringLiteral("text"), formatTolerance(units) },
                                     { QStringLiteral("value"), units } });
    }
    return options;
}

int PracticePanelModel::toleranceUnits() const
{
    return static_cast<int>(std::llround(m_sessionState.toleranceQuarterNotes * 64.0));
}

bool PracticePanelModel::isActive() const
{
    return m_sessionState.isActive;
}

bool PracticePanelModel::isPaused() const
{
    return m_sessionState.state == practice::PracticeState::Paused;
}

qint64 PracticePanelModel::practicePositionTick() const
{
    const auto controller = practiceController();
    return controller ? static_cast<qint64>(controller->practicePositionTick()) : 0;
}

bool PracticePanelModel::isPracticeModeEnabled() const
{
    const auto controller = practiceController();
    return controller && controller->isPracticeModeEnabled();
}

bool PracticePanelModel::canTogglePracticeMode() const
{
    return !isActive();
}

void PracticePanelModel::setPracticeModeEnabled(bool enabled)
{
    const auto controller = practiceController();
    if (!controller) {
        m_partError = muse::qtrc("appshell", "Practice controller is unavailable.");
        emit feedbackChanged();
        return;
    }
    if (enabled == isPracticeModeEnabled()) {
        return;
    }

    if (enabled) {
        LOGI() << "Practice mode enable requested for part " << m_selectedPartId;
        if (m_selectedPartId.isEmpty()) {
            m_partError = muse::qtrc("appshell", "Select a part before enabling Practice mode.");
            emit feedbackChanged();
            return;
        }
        m_partError.clear();
        if (!controller->setPracticeModeEnabled(true, m_selectedPartId.toStdString())) {
            m_partError = muse::qtrc(
                "appshell", "Practice mode could not start because its audio feedback track is unavailable.");
        }
        LOGI() << "Practice mode enable result: " << isPracticeModeEnabled()
               << ", feedback: " << feedbackMessage();
    } else {
        LOGI() << "Practice mode disable requested";
        m_partError.clear();
        controller->setPracticeModeEnabled(false);
    }
    refreshSessionState();
}

int PracticePanelModel::countInBars() const
{
    const auto controller = practiceController();
    return controller ? controller->countInBars() : 0;
}

void PracticePanelModel::setCountInBars(int bars)
{
    if (const auto controller = practiceController()) {
        controller->setCountInBars(bars);
        emit countInBarsChanged();
    }
}

QVariantList PracticePanelModel::startOccurrences() const
{
    QVariantList result;
    for (int index = 0; index < startOccurrenceCount(); ++index) {
        result.append(QVariantMap {
            { QStringLiteral("text"),
              muse::qtrc("appshell", "Pass %1 of %2").arg(index + 1).arg(startOccurrenceCount()) },
            { QStringLiteral("value"), index }
        });
    }
    return result;
}

int PracticePanelModel::startOccurrenceIndex() const
{
    return std::max(0, m_sessionState.startOccurrenceIndex);
}

int PracticePanelModel::startOccurrenceCount() const
{
    return std::max(1, m_sessionState.startOccurrenceCount);
}

bool PracticePanelModel::canStart() const
{
    const auto controller = practiceController();
    return controller && isPracticeModeEnabled() && !controller->practiceTrackIds().empty() && !isActive()
           && m_supportMessage.isEmpty() && !m_selectedPartId.isEmpty();
}

bool PracticePanelModel::canStop() const
{
    return m_sessionState.state != practice::PracticeState::Idle;
}

void PracticePanelModel::startSession()
{
    if (canStart()) {
        practiceController()->startSession(m_selectedPartId.toStdString());
        refreshSessionState();
    }
}

void PracticePanelModel::stopSession()
{
    if (canStop()) {
        practiceController()->stopSession();
        refreshSessionState();
    }
}

void PracticePanelModel::pauseSession()
{
    if (practiceController()) {
        practiceController()->pauseSession();
        refreshSessionState();
    }
}

void PracticePanelModel::resumeSession()
{
    if (practiceController()) {
        practiceController()->resumeSession();
        refreshSessionState();
    }
}

void PracticePanelModel::togglePlayback()
{
    if (isPaused()) {
        resumeSession();
    } else if (isActive()) {
        pauseSession();
    } else {
        startSession();
    }
}

void PracticePanelModel::setStartOccurrenceIndex(int index)
{
    if (practiceController() && !isActive()) {
        const auto masterNotation = projectSession() ? projectSession()->masterNotation() : nullptr;
        if (playbackController() && masterNotation && masterNotation->playback()) {
            const int rawTick = masterNotation->playback()->secToTick(playbackController()->playbackPosition());
            practiceController()->setStartPositionOccurrence(rawTick, index);
        }
    }
}

bool PracticePanelModel::setToleranceUnits(int units)
{
    if (units < 0 || units > 16 || !practiceController()) {
        return false;
    }

    const bool updated = practiceController()->setTimingTolerance(static_cast<double>(units) / 64.0);
    refreshSessionState();
    return updated;
}

void PracticePanelModel::refreshParts()
{
    const QString previouslySelectedPartId = m_selectedPartId;
    m_parts.clear();
    m_supportMessage.clear();
    m_partError.clear();

    const auto context = projectSession();
    mu::notation::INotationPtr notation;
    if (context) {
        notation = context->currentNotation();
    }
    if (!notation) {
        m_supportMessage = muse::qtrc("appshell", "Open a master score to start practice.");
    } else {
        const auto masterNotation = context ? context->masterNotation() : nullptr;
        mu::notation::INotationPartsPtr notationParts;
        if (masterNotation) {
            notationParts = masterNotation->parts();
        }
        if (!notationParts) {
            m_supportMessage = muse::qtrc("appshell", "The master score's parts are unavailable.");
        } else {
            notationParts->partsChanged().onNotify(this, [this]() {
                refreshParts();
            }, muse::async::Asyncable::Mode::SetReplace);

            m_parts = practicePartList(notationParts->partList());

            if (m_parts.isEmpty()) {
                m_supportMessage = muse::qtrc("appshell", "The score contains no parts to practice.");
            }
        }
    }

    if (hasPart(previouslySelectedPartId)) {
        m_selectedPartId = previouslySelectedPartId;
    } else if (!m_parts.isEmpty()) {
        m_selectedPartId = m_parts.front().toMap().value(QStringLiteral("value")).toString();
    } else {
        m_selectedPartId.clear();
    }

    emit partsChanged();
    emit selectedPartIdChanged();
    emit supportMessageChanged();
    emit availabilityChanged();
    emit feedbackChanged();
}

void PracticePanelModel::refreshSessionState()
{
    if (const auto controller = practiceController()) {
        m_sessionState = controller->sessionState();
        m_feedback = controller->feedback();
    }

    emit sessionStateChanged();
    emit feedbackChanged();
    emit availabilityChanged();
    emit practiceModeChanged();
    emit countInBarsChanged();
}

void PracticePanelModel::refreshMidiInputDevice()
{
    QString deviceName = muse::qtrc("appshell", "No MIDI input device");
    const auto port = midiInPort();
    if (port) {
        const auto currentDeviceId = port->deviceID();
        if (!currentDeviceId.empty()) {
            const auto availableDevices = port->availableDevices();
            for (const auto& device : availableDevices) {
                if (device.id == currentDeviceId) {
                    deviceName = QString::fromStdString(device.name);
                    break;
                }
            }
            if (deviceName.isEmpty()) {
                deviceName = QString::fromStdString(currentDeviceId);
            }
        } else if (midiConfiguration()) {
            const auto preferredDeviceId = midiConfiguration()->midiInputDeviceId();
            if (!preferredDeviceId.empty()) {
                deviceName = QString::fromStdString(preferredDeviceId);
            }
        }
    }

    if (m_midiInputDeviceName != deviceName) {
        m_midiInputDeviceName = deviceName;
        emit midiInputDeviceChanged();
    }
}

bool PracticePanelModel::hasPart(const QString& partId) const
{
    for (const QVariant& part : m_parts) {
        if (part.toMap().value(QStringLiteral("value")).toString() == partId) {
            return true;
        }
    }

    return false;
}
