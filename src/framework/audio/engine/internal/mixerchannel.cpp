/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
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
#include "mixerchannel.h"

#include <algorithm>

#include "audio/common/audiosanitizer.h"

#include "dsp/audiomathutils.h"
#include "igetplaybackposition.h"

#include "log.h"

using namespace muse;
using namespace muse::async;
using namespace muse::audio;
using namespace muse::audio::engine;

MixerChannel::MixerChannel(const TrackId trackId, const OutputSpec& outputSpec, ITrackAudioInputPtr source,
                           const IGetPlaybackPosition* getPlaybackPosition,
                           const modularity::ContextPtr& iocCtx)
    : Contextable(iocCtx), m_trackId(trackId),
    m_outputSpec(outputSpec),
    m_audioSource(std::move(source)),
    m_getPlaybackPosition(getPlaybackPosition)
{
    ONLY_AUDIO_ENGINE_THREAD;
}

MixerChannel::MixerChannel(const TrackId trackId, const OutputSpec& outputSpec,
                           const IGetPlaybackPosition* getPlaybackPosition,
                           const modularity::ContextPtr& iocCtx)
    : MixerChannel(trackId, outputSpec, nullptr, getPlaybackPosition, iocCtx)
{
    ONLY_AUDIO_ENGINE_THREAD;
}

TrackId MixerChannel::trackId() const
{
    return m_trackId;
}

ITrackAudioInputPtr MixerChannel::source() const
{
    return m_audioSource;
}

bool MixerChannel::muted() const
{
    return m_params.muted;
}

async::Notification MixerChannel::mutedChanged() const
{
    return m_mutedChanged;
}

const AudioOutputParams& MixerChannel::outputParams() const
{
    return m_params;
}

void MixerChannel::applyOutputParams(const AudioOutputParams& requiredParams)
{
    ONLY_AUDIO_ENGINE_THREAD;

    if (m_params == requiredParams) {
        return;
    }

    m_fxProcessors.clear();
    m_fxProcessors = fxResolver()->resolveFxList(m_trackId, requiredParams.fxChain, m_outputSpec);

    for (IFxProcessorPtr& fx : m_fxProcessors) {
        fx->setOutputSpec(m_outputSpec);

        if (m_audioSource) {
            fx->setPlaying(m_audioSource->isActive());
        }

        fx->paramsChanged().onReceive(this, [this](const AudioFxParams& fxParams) {
            m_params.fxChain.insert_or_assign(fxParams.chainOrder, fxParams);
            m_paramsChanges.send(m_params);
            updateShouldProcessDuringSilence();
        }, async::Asyncable::Mode::SetReplace);
    }

    AudioOutputParams resultParams = requiredParams;

    auto findFxProcessor = [this](const std::pair<AudioFxChainOrder, AudioFxParams>& params) -> IFxProcessor* {
        for (IFxProcessorPtr& fx : m_fxProcessors) {
            if (fx->params().chainOrder != params.first) {
                continue;
            }

            if (fx->params().resourceMeta == params.second.resourceMeta) {
                return fx.get();
            }
        }

        return nullptr;
    };

    for (auto it = resultParams.fxChain.begin(); it != resultParams.fxChain.end();) {
        if (IFxProcessor* fx = findFxProcessor(*it)) {
            fx->setActive(it->second.active);
            ++it;
        } else {
            it = resultParams.fxChain.erase(it);
        }
    }

    bool mutedChanged = m_params.muted != resultParams.muted;

    m_params = resultParams;
    m_paramsChanges.send(std::move(resultParams));

    if (mutedChanged) {
        m_mutedChanged.notify();
    }

    updateShouldProcessDuringSilence();
}

async::Channel<AudioOutputParams> MixerChannel::outputParamsChanged() const
{
    return m_paramsChanges;
}

AudioSignalChanges MixerChannel::audioSignalChanges() const
{
    return m_audioSignalNotifier.audioSignalChanges;
}

bool MixerChannel::isActive() const
{
    ONLY_AUDIO_ENGINE_THREAD;

    return m_audioSource ? m_audioSource->isActive() : true;
}

void MixerChannel::setIsActive(bool arg)
{
    ONLY_AUDIO_ENGINE_THREAD;

    if (m_audioSource) {
        m_audioSource->setIsActive(arg);
    }

    for (IFxProcessorPtr& fx : m_fxProcessors) {
        fx->setPlaying(arg);
    }
}

void MixerChannel::setOutputSpec(const OutputSpec& spec)
{
    ONLY_AUDIO_ENGINE_THREAD;

    m_outputSpec = spec;

    if (m_audioSource) {
        m_audioSource->setOutputSpec(spec);
    }

    for (IFxProcessorPtr& fx : m_fxProcessors) {
        fx->setOutputSpec(spec);
    }
}

unsigned int MixerChannel::audioChannelsCount() const
{
    ONLY_AUDIO_ENGINE_THREAD;

    return m_audioSource ? m_audioSource->audioChannelsCount() : m_outputSpec.audioChannelCount;
}

async::Channel<unsigned int> MixerChannel::audioChannelsCountChanged() const
{
    ONLY_AUDIO_ENGINE_THREAD;

    return m_audioSource ? m_audioSource->audioChannelsCountChanged() : async::Channel<unsigned int>();
}

samples_t MixerChannel::process(float* buffer, samples_t samplesPerChannel)
{
    ONLY_AUDIO_ENGINE_THREAD;

    samples_t processedSamplesCount = samplesPerChannel;

    if (m_audioSource) {
        if (!m_params.muted || !m_isSilent) {
            processedSamplesCount = m_audioSource->process(buffer, samplesPerChannel);
        }
    }

    if (processedSamplesCount == 0 || (m_params.muted && m_isSilent)) {
        std::fill(buffer, buffer + samplesPerChannel * audioChannelsCount(), 0.f);
        setNoAudioSignal();

        return processedSamplesCount;
    }

    for (IFxProcessorPtr& fx : m_fxProcessors) {
        if (fx->active()) {
            const samples_t pos = m_getPlaybackPosition ? m_getPlaybackPosition->playbackPositionSamples() : 0;
            fx->process(buffer, samplesPerChannel, pos);
        }
    }

    completeOutput(buffer, samplesPerChannel);

    return processedSamplesCount;
}

void MixerChannel::completeOutput(float* buffer, unsigned int samplesCount)
{
    const unsigned int channelsCount = audioChannelsCount();
    const float volume = muse::db_to_linear(m_params.volume);
    float globalPeak = 0.f;

    for (audioch_t audioChNum = 0; audioChNum < channelsCount; ++audioChNum) {
        const gain_t totalGain = dsp::balanceGain(m_params.balance, audioChNum) * volume;
        float peak = 0.f;

        for (unsigned int s = 0; s < samplesCount; ++s) {
            const unsigned int idx = s * channelsCount + audioChNum;
            const float resultSample = buffer[idx] * totalGain;
            const float absSample = std::fabs(resultSample);

            buffer[idx] = resultSample;

            if (absSample > peak) {
                peak = absSample;
            }
        }

        m_audioSignalNotifier.updateSignalValue(audioChNum, peak);

        if (peak > globalPeak) {
            globalPeak = peak;
        }
    }

    m_isSilent = RealIsNull(globalPeak);
}

void MixerChannel::updateShouldProcessDuringSilence()
{
    bool shouldProcessDuringSilence = false;
    for (const IFxProcessorPtr& fx : m_fxProcessors) {
        if (fx->shouldProcessDuringSilence()) {
            shouldProcessDuringSilence = true;
            break;
        }
    }

    if (shouldProcessDuringSilence != m_shouldProcessDuringSilence) {
        m_shouldProcessDuringSilence = shouldProcessDuringSilence;
        m_shouldProcessDuringSilenceChanged.send(shouldProcessDuringSilence);
    }
}

bool MixerChannel::isSilent() const
{
    return m_isSilent;
}

bool MixerChannel::shouldProcessDuringSilence() const
{
    return m_shouldProcessDuringSilence;
}

async::Channel<bool> MixerChannel::shouldProcessDuringSilenceChanged() const
{
    return m_shouldProcessDuringSilenceChanged;
}

AudioSignalsNotifier& MixerChannel::signalNotifier() const
{
    return m_audioSignalNotifier;
}

void MixerChannel::setNoAudioSignal()
{
    unsigned int channelsCount = audioChannelsCount();

    for (audioch_t audioChNum = 0; audioChNum < channelsCount; ++audioChNum) {
        m_audioSignalNotifier.updateSignalValue(audioChNum, 0.f);
    }
}
