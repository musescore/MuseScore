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
#include "abstractaudiowriter.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QThread>

#include "global/containers.h"

#include "log.h"

using namespace muse;
using namespace muse::audio;
using namespace mu::iex::audioexport;
using namespace mu::project;
using namespace mu::notation;

static constexpr int PLAYBACK_INIT_TIMEOUT_MS = 60000;

std::vector<INotationWriter::UnitType> AbstractAudioWriter::supportedUnitTypes() const
{
    return { UnitType::PER_PART };
}

bool AbstractAudioWriter::supportsUnitType(UnitType unitType) const
{
    std::vector<UnitType> unitTypes = supportedUnitTypes();
    return std::find(unitTypes.cbegin(), unitTypes.cend(), unitType) != unitTypes.cend();
}

Ret AbstractAudioWriter::write(INotationPtr, io::IODevice&, const Options& options)
{
    IF_ASSERT_FAILED(unitTypeFromOptions(options) != UnitType::MULTI_PART) {
        return Ret(Ret::Code::NotSupported);
    }

    if (supportsUnitType(muse::value(options, OptionKey::UNIT_TYPE, Val(UnitType::PER_PAGE)).toEnum<UnitType>())) {
        NOT_IMPLEMENTED;
        return Ret(Ret::Code::NotImplemented);
    }

    NOT_SUPPORTED;
    return Ret(Ret::Code::NotSupported);
}

Ret AbstractAudioWriter::writeList(const INotationPtrList&, io::IODevice&, const Options& options)
{
    IF_ASSERT_FAILED(unitTypeFromOptions(options) == UnitType::MULTI_PART) {
        return Ret(Ret::Code::NotSupported);
    }

    if (supportsUnitType(muse::value(options, OptionKey::UNIT_TYPE, Val(UnitType::PER_PAGE)).toEnum<UnitType>())) {
        NOT_IMPLEMENTED;
        return Ret(Ret::Code::NotImplemented);
    }

    NOT_SUPPORTED;
    return Ret(Ret::Code::NotSupported);
}

void AbstractAudioWriter::abort()
{
    playback()->abortSavingAllSoundTracks();
    m_writeRet = make_ret(Ret::Code::Cancel);
    m_isCompleted = true;

    // No save was started yet, so nothing else will finish the progress
    if (m_isWaitingForPlayback) {
        m_progress.finish(m_writeRet);
    }
}

muse::Progress* AbstractAudioWriter::progress()
{
    return &m_progress;
}

Ret AbstractAudioWriter::doWriteAndWait(INotationPtr notation,
                                        io::IODevice& destinationDevice,
                                        const SoundTrackFormat& format,
                                        const Options& options)
{
    //!Note Temporary workaround, since QIODevice is the alias for QIODevice, which falls with SIGSEGV
    //!     on any call from background thread. Once we have our own implementation of QIODevice
    //!     we can pass QIODevice directly into IPlayback::IAudioOutput::saveSoundTrack

    QString path = QString::fromStdString(destinationDevice.meta("file_path"));
    IF_ASSERT_FAILED(!path.isEmpty()) {
        return make_ret(Ret::Code::InternalError);
    }

    //! NOTE Waiting for the audio system to start if it is not already running
    while (!startAudioController()->isAudioStarted()) {
        application()->processEvents();
        QThread::yieldCurrentThread();
    }

    m_isCompleted = false;
    m_writeRet = muse::Ret();
    m_isWaitingForPlayback = true;

    //! NOTE The playback sequence and its tracks are set up asynchronously
    QElapsedTimer timer;
    timer.start();
    while (!m_isCompleted && !playbackController()->isPlaybackInited()) {
        if (timer.hasExpired(PLAYBACK_INIT_TIMEOUT_MS)) {
            LOGE() << "timed out waiting for playback to initialize";
            m_isWaitingForPlayback = false;
            m_writeRet = make_ret(Ret::Code::InternalError);
            m_progress.finish(m_writeRet);
            return m_writeRet;
        }

        application()->processEvents();
        QThread::yieldCurrentThread();
    }
    m_isWaitingForPlayback = false;

    // Aborted while waiting
    if (m_isCompleted) {
        return m_writeRet;
    }

    playbackController()->setNotation(notation);
    playbackController()->setIsExportingAudio(true);

    SoundTrackFormat actualFormat = format;

    double leadingSilenceSec = muse::value(options, OptionKey::LEADING_SILENCE_SEC, Val(0.0)).toDouble();
    actualFormat.leadingSilenceDuration = std::isfinite(leadingSilenceSec)
                                          ? static_cast<msecs_t>(leadingSilenceSec * 1000000.0) : 0;

    double trailingSilenceSec = muse::value(options, OptionKey::TRAILING_SILENCE_SEC, Val(0.0)).toDouble();
    actualFormat.trailingSilenceDuration = std::isfinite(trailingSilenceSec)
                                           ? static_cast<msecs_t>(trailingSilenceSec * 1000000.0) : 0;

    doWrite(path, actualFormat);

    bool waitForCompletion = muse::value(options, OptionKey::WAIT_FOR_COMPLETION, Val(true)).toBool();
    if (waitForCompletion) {
        while (!m_isCompleted) {
            application()->processEvents();
            QThread::yieldCurrentThread();
        }
    }

    return m_writeRet;
}

void AbstractAudioWriter::doWrite(const QString& path, const SoundTrackFormat& format)
{
    const std::string processingOnlineSoundsMsg = trc("iex_audio", "Processing online sounds…");

    auto restoreState = [this]() {
        playbackController()->setIsExportingAudio(false);
        playbackController()->setNotation(globalContext()->currentNotation());
    };

    auto sendProgress = [this, processingOnlineSoundsMsg](int64_t current, int64_t total, SaveSoundTrackStage stage) {
        switch (stage) {
        case SaveSoundTrackStage::ProcessingOnlineSounds:
            m_progress.progress(current, total, processingOnlineSoundsMsg);
            break;
        case SaveSoundTrackStage::WritingSoundTrack:
        case SaveSoundTrackStage::Unknown:
            m_progress.progress(current, total);
            break;
        }
    };

    playback()->sequenceIdList()
    .onResolve(this, [this, path, format, sendProgress, restoreState](const TrackSequenceIdList& sequenceIdList) {
        m_progress.start();

        for (const TrackSequenceId sequenceId : sequenceIdList) {
            playback()->saveSoundTrackProgressChanged(sequenceId)
            .onReceive(this, [sendProgress](int64_t current, int64_t total, SaveSoundTrackStage stage) {
                sendProgress(current, total, stage);
            });

            playback()->saveSoundTrack(sequenceId, muse::io::path_t(path), std::move(format))
            .onResolve(this, [this, path, sequenceId, restoreState](const bool /*result*/) {
                LOGI() << "Successfully saved sound track by path: " << path;
                m_writeRet = muse::make_ok();
                m_isCompleted = true;
                m_progress.finish(muse::make_ok());
                playback()->saveSoundTrackProgressChanged(sequenceId).disconnect(this);

                restoreState();
            })
            .onReject(this, [this, sequenceId, restoreState](int errorCode, const std::string& msg) {
                m_writeRet = Ret(errorCode, msg);
                m_isCompleted = true;
                m_progress.finish(make_ret(errorCode, msg));
                playback()->saveSoundTrackProgressChanged(sequenceId).disconnect(this);

                restoreState();
            });
        }
    })
    .onReject(this, [this, restoreState](int errorCode, const std::string& msg) {
        LOGE() << "errorCode: " << errorCode << ", " << msg;
        m_isCompleted = true;

        restoreState();
    });
}

INotationWriter::UnitType AbstractAudioWriter::unitTypeFromOptions(const Options& options) const
{
    std::vector<UnitType> supported = supportedUnitTypes();
    IF_ASSERT_FAILED(!supported.empty()) {
        return UnitType::PER_PART;
    }

    UnitType defaultUnitType = supported.front();
    UnitType unitType = muse::value(options, OptionKey::UNIT_TYPE, Val(defaultUnitType)).toEnum<UnitType>();
    if (!supportsUnitType(unitType)) {
        return defaultUnitType;
    }

    return unitType;
}
