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

#pragma once

#include <variant>
#include <set>
#include <string>

#include "global/types/number.h"
#include "global/types/secs.h"
#include "global/types/ratio.h"
#include "global/types/string.h"
#include "global/types/ret.h"
#include "global/realfn.h"
#include "global/async/channel.h"
#include "global/io/iodevice.h"

#include "mpe/events.h"

#include "log.h"

namespace muse::audio {
using msecs_t = int64_t;
using secs_t = muse::secs_t;

inline secs_t milisecsToSecs(msecs_t ms) { return secs_t(ms / 1000.0); }
inline secs_t microsecsToSecs(msecs_t us) { return secs_t(us / 1000000.0); }

inline msecs_t secsToMilisecs(secs_t s) { return msecs_t(s * 1000.0); }
inline msecs_t secsToMicrosecs(secs_t s) { return msecs_t(s * 1000000.0); }

using samples_t = uint64_t;
using sample_rate_t = uint64_t;
using audioch_t = uint8_t;
using volume_db_t = db_t;
using volume_dbfs_t = db_t;
using gain_t = float;
using balance_t = float;

using TrackSequenceId = int32_t;
using TrackSequenceIdList = std::vector<TrackSequenceId>;

using TrackId = int32_t;
using TrackIdList = std::vector<TrackId>;
using TrackName = std::string;

using aux_channel_idx_t = uint8_t;

using PlaybackData = std::variant<mpe::PlaybackData, io::IODevice*>;
using PlaybackSetupData = mpe::PlaybackSetupData;

static constexpr TrackId INVALID_TRACK_ID = -1;

static constexpr char DEFAULT_DEVICE_ID[] = "default";

#ifdef Q_OS_WIN
static constexpr samples_t MINIMUM_BUFFER_SIZE = 256;
#else
static constexpr samples_t MINIMUM_BUFFER_SIZE = 128;
#endif

static constexpr samples_t MAXIMUM_BUFFER_SIZE = 4096;

struct OutputSpec {
    sample_rate_t sampleRate = 0;
    samples_t samplesPerChannel = 0;
    audioch_t audioChannelCount = 0;

    inline bool isValid() const { return sampleRate > 0 && samplesPerChannel > 0 && audioChannelCount > 0; }

    inline bool operator==(const OutputSpec& other) const
    {
        return sampleRate == other.sampleRate
               && samplesPerChannel == other.samplesPerChannel
               && audioChannelCount == other.audioChannelCount;
    }

    inline bool operator!=(const OutputSpec& other) const { return !this->operator==(other); }
};

enum class SoundTrackType {
    Undefined = -1,
    MP3,
    OGG,
    FLAC,
    WAV,
    AAC
};

enum class AudioSampleFormat {
    Undefined = 0,
    Int16,
    Int24,
    Float32
};

struct SoundTrackFormat {
    SoundTrackType type = SoundTrackType::Undefined;
    OutputSpec outputSpec;
    AudioSampleFormat sampleFormat = AudioSampleFormat::Undefined;
    int bitRate = 0;
    msecs_t leadingSilenceDuration = 0;
    msecs_t trailingSilenceDuration = 0;

    bool operator==(const SoundTrackFormat& other) const
    {
        return type == other.type
               && outputSpec == other.outputSpec
               && sampleFormat == other.sampleFormat
               && bitRate == other.bitRate
               && leadingSilenceDuration == other.leadingSilenceDuration
               && trailingSilenceDuration == other.trailingSilenceDuration;
    }

    bool isValid() const
    {
        if (!outputSpec.isValid()) {
            return false;
        }

        switch (type) {
        case SoundTrackType::WAV:
        case SoundTrackType::FLAC:
            // For lossless/uncompressed, sample format must be defined
            return sampleFormat != AudioSampleFormat::Undefined;

        case SoundTrackType::MP3:
        case SoundTrackType::OGG:
        case SoundTrackType::AAC:
            // For lossy, bitrate must be positive
            return bitRate > 0;

        default:
            return false;
        }
    }
};

struct AudioEngineConfig {
    bool autoProcessOnlineSoundsInBackground = false;
    bool isLazyProcessingOfOnlineSoundsEnabled = false;
    bool useSoundFontLowPassFilter = false;
};

using AudioSourceName = std::string;
using AudioResourceId = std::string;
using AudioResourceIdList = std::vector<AudioResourceId>;
using AudioResourceVendor = std::string;
using AudioResourceAttributes = std::map<String, String>;
using AudioUnitConfig = std::map<std::string, std::string>;

static const String PLAYBACK_SETUP_DATA_ATTRIBUTE(u"playbackSetupData");
static const String CATEGORIES_ATTRIBUTE(u"categories");

enum class AudioResourceType {
    Undefined = -1,
    FluidSoundfont,
    VstPlugin,
    MusePlugin,
    MuseSamplerSoundPack,
    Lv2Plugin,
    AudioUnit,
};

#ifdef NO_QT_SUPPORT
static const std::map<AudioResourceType, String> RESOURCE_TYPE_MAP = {
    { AudioResourceType::Undefined, String::fromAscii("undefined") },
    { AudioResourceType::MuseSamplerSoundPack, String::fromAscii("muse_sampler_sound_pack") },
    { AudioResourceType::FluidSoundfont, String::fromAscii("fluid_soundfont") },
    { AudioResourceType::VstPlugin, String::fromAscii("vst_plugin") },
    { AudioResourceType::MusePlugin, String::fromAscii("muse_plugin") },
};
#else
static const std::map<AudioResourceType, QString> RESOURCE_TYPE_MAP = {
    { AudioResourceType::Undefined, "undefined" },
    { AudioResourceType::MuseSamplerSoundPack, "muse_sampler_sound_pack" },
    { AudioResourceType::FluidSoundfont, "fluid_soundfont" },
    { AudioResourceType::VstPlugin, "vst_plugin" },
    { AudioResourceType::MusePlugin, "muse_plugin" },
};
#endif

struct AudioResourceMeta {
    AudioResourceId id;
    AudioResourceVendor vendor;
    AudioResourceAttributes attributes;
    AudioResourceType type = AudioResourceType::Undefined;
    bool hasNativeEditorSupport = false;

    const String& attributeVal(const String& key) const
    {
        auto search = attributes.find(key);
        if (search != attributes.cend()) {
            return search->second;
        }

        static String empty;
        return empty;
    }

    bool isValid() const
    {
        return !id.empty()
               && !vendor.empty()
               && type != AudioResourceType::Undefined;
    }

    bool operator==(const AudioResourceMeta& other) const
    {
        return id == other.id
               && vendor == other.vendor
               && type == other.type
               && hasNativeEditorSupport == other.hasNativeEditorSupport
               && attributes == other.attributes;
    }

    bool operator!=(const AudioResourceMeta& other) const
    {
        return !(*this == other);
    }

    bool operator<(const AudioResourceMeta& other) const
    {
        return id < other.id
               || vendor < other.vendor;
    }
};

using AudioResourceMetaList = std::vector<AudioResourceMeta>;
using AudioResourceMetaSet = std::set<AudioResourceMeta>;

static const AudioResourceId MUSE_REVERB_ID("Muse Reverb");

enum class AudioFxType {
    Undefined = -1,
    VstFx,
    MuseFx,
};

enum class AudioFxCategory {
    Undefined = -1,
    FxEqualizer,
    FxAnalyzer,
    FxDelay,
    FxDistortion,
    FxDynamics,
    FxFilter,
    FxGenerator,
    FxMastering,
    FxModulation,
    FxPitchShift,
    FxRestoration,
    FxReverb,
    FxSurround,
    FxTools,
    FxOther,
};

inline const std::unordered_map<AudioFxCategory, String> AUDIO_FX_CATEGORY_TO_STRING_MAP {
    { AudioFxCategory::FxEqualizer, u"EQ" },
    { AudioFxCategory::FxAnalyzer, u"Analyzer" },
    { AudioFxCategory::FxDelay, u"Delay" },
    { AudioFxCategory::FxDistortion, u"Distortion" },
    { AudioFxCategory::FxDynamics, u"Dynamics" },
    { AudioFxCategory::FxFilter, u"Filter" },
    { AudioFxCategory::FxGenerator, u"Generator" },
    { AudioFxCategory::FxMastering, u"Mastering" },
    { AudioFxCategory::FxModulation, u"Modulation" },
    { AudioFxCategory::FxPitchShift, u"Pitch Shift" },
    { AudioFxCategory::FxRestoration, u"Restoration" },
    { AudioFxCategory::FxReverb, u"Reverb" },
    { AudioFxCategory::FxSurround, u"Surround" },
    { AudioFxCategory::FxTools, u"Tools" },
    { AudioFxCategory::FxOther, u"Fx" },
};

using AudioFxCategories = std::set<AudioFxCategory>;
using AudioFxChainOrder = int8_t;

struct AudioFxParams {
    AudioFxCategories categories;
    AudioUnitConfig configuration;
    AudioResourceMeta resourceMeta;
    AudioFxChainOrder chainOrder = -1;
    bool active = false;

    AudioFxType type() const
    {
        switch (resourceMeta.type) {
        case AudioResourceType::VstPlugin: return AudioFxType::VstFx;
        case AudioResourceType::MusePlugin: return AudioFxType::MuseFx;
        case AudioResourceType::AudioUnit:
        case AudioResourceType::Lv2Plugin:
        case AudioResourceType::FluidSoundfont:
        case AudioResourceType::MuseSamplerSoundPack:
        case AudioResourceType::Undefined: break;
        }

        return AudioFxType::Undefined;
    }

    bool operator ==(const AudioFxParams& other) const
    {
        return active == other.active
               && chainOrder == other.chainOrder
               && resourceMeta == other.resourceMeta
               && categories == other.categories
               && configuration == other.configuration;
    }

    bool operator !=(const AudioFxParams& other) const
    {
        return !(*this == other);
    }

    bool operator<(const AudioFxParams& other) const
    {
        return resourceMeta < other.resourceMeta
               && chainOrder < other.chainOrder;
    }

    bool isValid() const
    {
        return resourceMeta.isValid();
    }
};

using AudioFxChain = std::map<AudioFxChainOrder, AudioFxParams>;

struct AuxSendParams {
    gain_t signalAmount = 0.f; // [0; 1]
    bool active = false;

    bool operator ==(const AuxSendParams& other) const
    {
        return RealIsEqual(signalAmount, other.signalAmount) && active == other.active;
    }
};

using AuxSendsParams = std::vector<AuxSendParams>;

struct AudioOutputParams {
    AudioFxChain fxChain;
    volume_db_t volume = 0.f;
    balance_t balance = 0.f;
    AuxSendsParams auxSends;
    bool solo = false;
    bool muted = false;
    bool forceMute = false;

    bool operator ==(const AudioOutputParams& other) const
    {
        return fxChain == other.fxChain
               && RealIsEqual(volume, other.volume)
               && RealIsEqual(balance, other.balance)
               && auxSends == other.auxSends
               && solo == other.solo
               && muted == other.muted
               && forceMute == other.forceMute;
    }
};

enum class AudioSourceType {
    Undefined = -1,
    Fluid,
    Vsti,
    MuseSampler
};

inline AudioSourceType sourceTypeFromResourceType(AudioResourceType type)
{
    switch (type) {
    case AudioResourceType::FluidSoundfont: return AudioSourceType::Fluid;
    case AudioResourceType::VstPlugin: return AudioSourceType::Vsti;
    case AudioResourceType::MuseSamplerSoundPack: return AudioSourceType::MuseSampler;
    case AudioResourceType::AudioUnit:
    case AudioResourceType::Lv2Plugin:
    case AudioResourceType::MusePlugin:
    case AudioResourceType::Undefined: break;
    }

    return AudioSourceType::Undefined;
}

struct AudioSourceParams {
    AudioResourceMeta resourceMeta;
    AudioUnitConfig configuration;

    AudioSourceType type() const
    {
        return sourceTypeFromResourceType(resourceMeta.type);
    }

    bool isValid() const
    {
        return type() != AudioSourceType::Undefined
               && resourceMeta.isValid();
    }

    bool operator ==(const AudioSourceParams& other) const
    {
        return type() == other.type()
               && resourceMeta == other.resourceMeta
               && configuration == other.configuration;
    }
};

using AudioInputParams = AudioSourceParams;

struct AudioParams {
    AudioInputParams in;
    AudioOutputParams out;
};

struct AudioSignalVal {
    volume_dbfs_t pressure = 0.f;

    inline bool operator ==(const AudioSignalVal& other) const
    {
        return pressure == other.pressure;
    }
};

using AudioSignalValuesMap = std::map<audioch_t, AudioSignalVal>;
using AudioSignalChanges = async::Channel<AudioSignalValuesMap>;

enum class PlaybackStatus {
    Stopped = 0,
    Paused,
    Running
};

using AudioDeviceID = std::string;
struct AudioDevice {
    AudioDeviceID id;
    std::string name;

    bool operator==(const AudioDevice& other) const
    {
        return id == other.id;
    }
};

using AudioDeviceList = std::vector<AudioDevice>;

using SoundPresetAttributes = std::map<String, String>;
static const String PLAYING_TECHNIQUES_ATTRIBUTE(u"playing_techniques");

struct SoundPreset
{
    String code;
    String name;
    bool isDefault = false;
    SoundPresetAttributes attributes;

    bool operator==(const SoundPreset& other) const
    {
        return code == other.code && name == other.name && isDefault == other.isDefault && attributes == other.attributes;
    }

    bool isValid() const
    {
        return !code.empty();
    }
};

using SoundPresetList = std::vector<SoundPreset>;

enum class RenderMode {
    Undefined = -1,
    RealTimeMode,
    IdleMode,
    OfflineMode
};

//! NOTE When commands arrive at the engine, it exec them.
//! These can be quick commands like changing the volume,
//! or longer commands like add a new track.
enum class OperationType {
    Undefined = -1,
    NoOperation,
    QuickOperation,
    LongOperation,
};

struct InputProcessingProgress {
    struct ChunkInfo {
        secs_t start = 0.0;
        secs_t end = 0.0;

        bool operator==(const ChunkInfo& c) const
        {
            return start == c.start && end == c.end;
        }
    };

    using ChunkInfoList = std::vector<ChunkInfo>;

    struct ProgressInfo {
        int64_t current = 0;
        int64_t total = 0;
    };

    enum Status : unsigned int {
        Undefined = 0,
        Started,
        Processing,
        Finished
    };

    struct StatusInfo {
        Status status = Status::Undefined;
        int errorCode = 0;
        std::string errorText;
        using StatusData = std::map<std::string, std::string>;
        StatusData data;
    };

    void start()
    {
        isStarted = true;
        processedChannel.send({ Status::Started, 0, {}, {} }, {}, {});
    }

    void process(const ChunkInfoList& chunks, int64_t current, int64_t total)
    {
        processedChannel.send({ Status::Processing, 0, {}, {} }, chunks, { current, total });
    }

    void finish(int errcode, const std::string& err = {}, const StatusInfo::StatusData& data = {})
    {
        isStarted = false;
        processedChannel.send({ Status::Finished, errcode, err, data }, {}, {});
    }

    bool isStarted = false;
    async::Channel<StatusInfo, ChunkInfoList, ProgressInfo> processedChannel;
};

enum SaveSoundTrackStage {
    Unknown = 0,
    ProcessingOnlineSounds,
    WritingSoundTrack,
};

using SaveSoundTrackProgress = async::Channel<int64_t /*current*/, int64_t /*total*/, SaveSoundTrackStage>;

struct TransportEvent {
    enum class Type : unsigned char {
        Unknown = 0,
        Play,
        Pause,
        Stop,
        Seek,
    };

    struct SeekData {
        secs_t position = 0.;
    };

    static TransportEvent play() { return { Type::Play, {} }; }
    static TransportEvent pause() { return { Type::Pause, {} }; }
    static TransportEvent stop() { return { Type::Stop, {} }; }
    static TransportEvent seek(secs_t pos) { return { Type::Seek, SeekData { pos } }; }

    Type type = Type::Unknown;
    std::variant<std::monostate, SeekData> data;
};
using TransportEvents = std::vector<TransportEvent>;
}

inline muse::logger::Stream& operator<<(muse::logger::Stream& s, const muse::audio::OutputSpec& spec)
{
    s << "sampleRate: " << spec.sampleRate
      << ", channels: " << spec.audioChannelCount
      << ", samplesPerChannel: " << spec.samplesPerChannel;
    return s;
}
