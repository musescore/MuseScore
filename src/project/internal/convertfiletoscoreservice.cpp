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
#include "convertfiletoscoreservice.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <optional>
#include <unordered_map>

#include <QUrl>

#include "project/types/filecategory.h"
#include "project/projecterrors.h"

#include "network/networkerrors.h"
#include "cloud/clouderrors.h"
#include "multiwindows/resourcelockguard.h"

#include "global/serialization/json.h"
#include "global/types/bytearray.h"
#include "global/io/path.h"
#include "global/io/ioretcodes.h"
#include "global/log.h"

using namespace mu::project;
using namespace muse;
using namespace muse::cloud;

static bool isRetryableError(const Ret& ret)
{
    switch (static_cast<muse::network::Err>(ret.code())) {
    case muse::network::Err::Timeout:
    case muse::network::Err::NetworkError:
        return true;
    default: break;
    }

    switch (static_cast<muse::cloud::Err>(ret.code())) {
    case muse::cloud::Err::NetworkError:
    case muse::cloud::Err::Status429_RateLimitExceeded:
    case muse::cloud::Err::Status500_InternalServerError:
    case muse::cloud::Err::UnknownStatusCode:
        return true;
    default: break;
    }

    return false;
}

static FileCategory resolveFileCategory(const io::path_t& path, const ConvertConfig& config)
{
    const QString ext = QString::fromStdString(muse::io::suffix(path));
    if (ext == "pdf") {
        return FileCategory::Pdf;
    }

    if (config.omr.images.allowedExtensions.contains(ext)) {
        return FileCategory::Image;
    }

    if (config.audio2score.file.allowedExtensions.contains(ext)) {
        return FileCategory::Audio;
    }

    return FileCategory::Unknown;
}

static std::string errorCodeToString(ConvertErrorCode code)
{
    switch (code) {
    case ConvertErrorCode::Unknown: return "Something went wrong";
    case ConvertErrorCode::UnsupportedFormat: return "This file format is not supported";
    case ConvertErrorCode::FileTooLarge: return "The file is too large";
    case ConvertErrorCode::TooManyFiles: return "Too many files were provided";
    case ConvertErrorCode::FileOrLinkRequired: return "A file or a link is required";
    case ConvertErrorCode::InvalidLink: return "The provided link is invalid";
    case ConvertErrorCode::RateLimited: return "Too many conversion requests, please try again later";
    case ConvertErrorCode::MsczNotReady: return "The score is not ready yet";
    case ConvertErrorCode::NoNeedReview: return "This score does not require a review";
    case ConvertErrorCode::ReviewRequired: return "A review must be submitted first";
    case ConvertErrorCode::CommentRequired: return "A comment is required";
    case ConvertErrorCode::VariousFileIssues: return "Invalid format or file type";
    case ConvertErrorCode::TooComplex: return "The file is too large or there is a problem with access to this file";
    case ConvertErrorCode::DontRecognizeNotes: return "Invalid file, could not recognize notes";
    case ConvertErrorCode::GeneralFailure: return "Something went wrong";
    case ConvertErrorCode::BadParams: return "Invalid conversion parameters";
    }
    return std::string();
}

static const std::string WATCHED_CONVERTS_RESOURCE_NAME("WATCHED_CONVERTS");

static std::string convertIdAndType(ConvertType type, int itemId)
{
    return "id: " + std::to_string(itemId) + ", type: " + convertTypeToString(type);
}

void ConvertFileToScoreService::init()
{
    TRACEFUNC;

    m_timer.setInterval(MIN_RETRY_INTERVAL_MS); // poll once a minute

    QObject::connect(&m_timer, &QTimer::timeout, [this]() { poll(); });

    //! NOTE: fallback is used if fetchConfig() fails
    m_config.omr.pdf.maxFileSizeBytes = 78643200;
    m_config.omr.pdf.maxFiles = 1;
    m_config.omr.pdf.maxPages = 50;
    m_config.omr.images.allowedExtensions = { "jpeg", "jpg", "png" };
    m_config.omr.images.maxFileSizeBytes = 78643200;
    m_config.omr.images.maxFiles = 15;
    m_config.audio2score.file.allowedExtensions = { "mp3", "wav", "flac" };
    m_config.audio2score.file.maxFileSizeBytes = 52428800;
    m_config.audio2score.file.maxFiles = 1;
    m_config.audio2score.link.maxLength = 2048;
    m_config.audio2score.link.allowedSources = LinkSource::YouTube | LinkSource::AudioCom;

    //! NOTE: prefetch and cache convert config
    // Local patch (web/android): the app-web build disables the cloud module
    // (MUSE_MODULE_CLOUD=OFF -> cloud_stub, which only registers
    // IAuthorizationService), so IMuseScoreComService is not registered and
    // ContextInject resolves to null. Skip the cloud prefetch instead of
    // crashing ProjectModule::onInit() (indirect call to null on wasm).
    if (museScoreComService()) {
        museScoreComService()->convert()->fetchConfig().onResolve(this, [this](const RetVal<ConvertConfig>& config) {
            if (!config.ret) {
                LOGE() << "Could not prefetch convert config: " << config.ret.toString();
            } else {
                m_config = config.val;
            }
        });
    }

    multiwindowsProvider()->resourceChanged().onReceive(this, [this](const std::string& resourceName) {
        if (resourceName == WATCHED_CONVERTS_RESOURCE_NAME && !m_isSaving) {
            loadWatchedScores();

            if (!m_watchedScores.empty() && !m_timer.isActive()) {
                m_timer.start();
            }

            m_watchedScoresChanged.notify();
        }
    });
}

void ConvertFileToScoreService::resumeConvert()
{
    loadWatchedScores();

    if (m_watchedScores.empty()) {
        return;
    }

    LOGI() << "Resuming watching " << m_watchedScores.size() << " pending conversion(s)";

    m_watchedScoresChanged.notify();
    m_timer.start();
    poll();
}

const ConvertConfig& ConvertFileToScoreService::config() const
{
    return m_config;
}

bool ConvertFileToScoreService::isFileSupported(const io::path_t& path) const
{
    return resolveFileCategory(path, m_config) != FileCategory::Unknown;
}

RetVal<ConvertFilesValidation> ConvertFileToScoreService::validateFiles(const io::paths_t& paths) const
{
    if (paths.empty()) {
        return RetVal<ConvertFilesValidation>::make_ret(make_ret(Err::ConvertValidationFailed));
    }

    std::optional<FileCategory> firstCategory;
    qint64 totalSizeBytes = 0;

    for (const io::path_t& path : paths) {
        const FileCategory category = resolveFileCategory(path, m_config);
        if (category == FileCategory::Unknown) {
            return RetVal<ConvertFilesValidation>::make_ret(make_ret(Err::ConvertUnsupportedFormat));
        }

        if (!firstCategory) {
            firstCategory = category;
        } else if (category != firstCategory) {
            return RetVal<ConvertFilesValidation>::make_ret(make_ret(Err::ConvertMixedFileTypes));
        }

        const RetVal<uint64_t> fileSizeResult = fileSystem()->fileSize(path);
        if (!fileSizeResult.ret) {
            return RetVal<ConvertFilesValidation>::make_ret(fileSizeResult.ret);
        }

        const qint64 fileSizeBytes = static_cast<qint64>(fileSizeResult.val);

        if (category == FileCategory::Audio
            && m_config.audio2score.file.maxFileSizeBytes > 0 && fileSizeBytes > m_config.audio2score.file.maxFileSizeBytes) {
            return RetVal<ConvertFilesValidation>::make_ret(make_ret(Err::ConvertAudioFileTooLarge));
        }

        totalSizeBytes += fileSizeBytes;
    }

    if (firstCategory == FileCategory::Pdf
        && m_config.omr.pdf.maxFiles > 0 && int(paths.size()) > m_config.omr.pdf.maxFiles) {
        return RetVal<ConvertFilesValidation>::make_ret(make_ret(Err::ConvertMultiplePdfFiles));
    }

    if (firstCategory == FileCategory::Audio) {
        if (m_config.audio2score.file.maxFiles > 0 && int(paths.size()) > m_config.audio2score.file.maxFiles) {
            return RetVal<ConvertFilesValidation>::make_ret(make_ret(Err::ConvertTooManyAudioFiles));
        }

        return RetVal<ConvertFilesValidation>::make_ok(ConvertFilesValidation { ConvertType::Audio2Score, FileCategory::Audio });
    }

    if (firstCategory == FileCategory::Image
        && m_config.omr.images.maxFiles > 0 && int(paths.size()) > m_config.omr.images.maxFiles) {
        return RetVal<ConvertFilesValidation>::make_ret(make_ret(Err::ConvertTooManyImages));
    }

    //! NOTE: maxFileSizeBytes is a combined budget across all selected images
    //! (or the single file's own size, for a PDF)
    const qint64 maxFileSizeBytes = firstCategory == FileCategory::Image
                                    ? m_config.omr.images.maxFileSizeBytes
                                    : m_config.omr.pdf.maxFileSizeBytes;
    if (maxFileSizeBytes > 0 && totalSizeBytes > maxFileSizeBytes) {
        if (firstCategory == FileCategory::Image) {
            return RetVal<ConvertFilesValidation>::make_ret(make_ret(Err::ConvertCombinedImageTooLarge));
        }
        return RetVal<ConvertFilesValidation>::make_ret(make_ret(Err::ConvertFileTooLarge));
    }

    return RetVal<ConvertFilesValidation>::make_ok(ConvertFilesValidation { ConvertType::Omr, *firstCategory });
}

Ret ConvertFileToScoreService::validateLink(const QUrl& link) const
{
    if (!link.isValid()) {
        return make_ret(Err::ConvertUnsupportedLink, link.errorString().toStdString());
    }

    const int maxLength = m_config.audio2score.link.maxLength;
    if (maxLength > 0 && link.toString().length() > maxLength) {
        return make_ret(Err::ConvertUnsupportedLink);
    }

    const QString host = link.host().toLower();

    if (m_config.audio2score.link.allowedSources.testFlag(LinkSource::YouTube)
        && (host == "youtube.com" || host.endsWith(".youtube.com") || host == "youtu.be")) {
        return make_ok();
    }

    if (m_config.audio2score.link.allowedSources.testFlag(LinkSource::AudioCom)
        && (host == "audio.com" || host.endsWith(".audio.com"))) {
        return make_ok();
    }

    return make_ret(Err::ConvertUnsupportedLink);
}

RetVal<Progress> ConvertFileToScoreService::uploadToConvert(const ConvertInput& input, const muse::String& convertedScoreName)
{
    const io::paths_t paths = convertPathsOf(input);
    const QUrl link = convertLinkOf(input);

    IF_ASSERT_FAILED(!paths.empty() || link.isValid()) {
        return RetVal<Progress>::make_ret(make_ret(Err::ConvertValidationFailed));
    }

    IF_ASSERT_FAILED(io::isAllowedFileName(io::path_t(convertedScoreName))) {
        return RetVal<Progress>::make_ret(make_ret(Err::ConvertValidationFailed));
    }

    ConvertFileDataList files;
    files.reserve(paths.size());
    for (const io::path_t& path : paths) {
        RetVal<ByteArray> fileData = fileSystem()->readFile(path);
        if (!fileData.ret) {
            return RetVal<Progress>::make_ret(fileData.ret);
        }

        files.push_back(ConvertFileData { std::move(fileData.val), io::filename(path) });
    }

    const ConvertType type = convertTypeOf(input);
    auto data = std::make_shared<const ConvertUploadData>(ConvertUploadData { type, std::move(files), link,
                                                                              convertedScoreName.toQString() });
    ProgressPtr uploadProgress = museScoreComService()->convert()->uploadToConvert(data);

    LOGI() << "Uploading \"" << convertedScoreName << "\" for conversion (type: " << convertTypeToString(type) << ")";

    const int uploadId = ++m_lastUploadId;
    m_uploadingScores.push_back(UploadingScore { uploadId, convertedScoreName });
    m_uploadProgresses[uploadId] = uploadProgress;
    m_uploadingScoresChanged.notify();

    Progress progress;
    progress.start();

    uploadProgress->progressChanged().onReceive(this, [convertedScoreName, progress](int64_t current, int64_t total,
                                                                                     const std::string& msg) mutable {
        LOGI() << "Uploading \"" << convertedScoreName << "\" for conversion: " << current << "/" << total;
        progress.progress(current, total, msg);
    });

    uploadProgress->finished().onReceive(this, [this, type, uploadId, convertedScoreName, progress](const ProgressResult& res) mutable {
        removeUpload(uploadId);

        if (res.ret.code() == int(Ret::Code::Cancel)) {
            LOGI() << "Upload of \"" << convertedScoreName << "\" was canceled";
            progress.finish(res.ret);
            return;
        }

        if (!res.ret) {
            LOGE() << "Could not upload files for \"" << convertedScoreName << "\" (type: "
                   << convertTypeToString(type) << "): " << res.ret.toString();

            const ConvertErrorCode errorCode = res.ret.data<ConvertErrorCode>(CONVERT_ERROR_CODE_KEY, ConvertErrorCode::Unknown);
            const Err err = errorCode == ConvertErrorCode::RateLimited ? Err::ConvertRateLimited : Err::ConvertUploadFailed;
            progress.finish(make_ret(err, res.ret.toString()));
            return;
        }

        const int itemId = res.val.toMap()["id"].toInt();
        watch(type, itemId, convertedScoreName);
        progress.finish(make_ok());
    });

    return RetVal<Progress>::make_ok(progress);
}

async::Channel<Ret, WatchedScore> ConvertFileToScoreService::convertFinished() const
{
    return m_convertFinished;
}

ValNt<UploadingScoreList> ConvertFileToScoreService::uploadingScores() const
{
    ValNt<UploadingScoreList> result;
    result.val = m_uploadingScores;
    result.notification = m_uploadingScoresChanged;

    return result;
}

ValNt<WatchedScoreList> ConvertFileToScoreService::watchedScores() const
{
    ValNt<WatchedScoreList> result;
    result.val = m_watchedScores;
    result.notification = m_watchedScoresChanged;

    return result;
}

const WatchedScore* ConvertFileToScoreService::watchedScoreById(int scoreId) const
{
    auto it = std::find_if(m_watchedScores.cbegin(), m_watchedScores.cend(), [scoreId](const WatchedScore& watched) {
        return watched.scoreId == scoreId;
    });

    return it != m_watchedScores.cend() ? &*it : nullptr;
}

async::Channel<PollingStatus> ConvertFileToScoreService::pollingStatusChanged() const
{
    return m_pollingStatusChanged;
}

int64_t ConvertFileToScoreService::nowMs() const
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

void ConvertFileToScoreService::retryPolling()
{
    resetPollState();
    m_manualRetryRequested = true;
    m_timer.start();
    poll();
}

void ConvertFileToScoreService::submitReview(int scoreId, ReviewRating rating, const QString& comment)
{
    IF_ASSERT_FAILED(rating == ReviewRating::Bad || comment.isEmpty()) {
        return;
    }

    const WatchedScore* watched = watchedScoreById(scoreId);
    IF_ASSERT_FAILED(watched) {
        return;
    }

    const ConvertType type = watched->conversion.type;
    const int convertId = watched->conversion.id;

    museScoreComService()->convert()->submitReview(type, convertId, rating, comment)
    .onResolve(this, [this, type, convertId](const RetVal<ConvertResult>& submitRes) {
        if (!submitRes.ret) {
            LOGE() << "Could not submit the review for conversion ("
                   << convertIdAndType(type, convertId) << "): " << submitRes.ret.toString();
            return;
        }

        const auto it = std::find_if(m_watchedScores.begin(), m_watchedScores.end(), [type, convertId](const WatchedScore& watched) {
            return watched.conversion.type == type && watched.conversion.id == convertId;
        });

        if (it == m_watchedScores.end()) {
            return;
        }

        updateStatus(*it, submitRes.val.status, ConvertErrorCode::Unknown);

        if (it->conversion.status == ConvertStatus::Done) {
            m_watchedScores.erase(it);
        }

        saveWatchedScores();
        m_watchedScoresChanged.notify();
    });
}

void ConvertFileToScoreService::submitReviewComment(int scoreId, const QString& comment)
{
    const WatchedScore* watched = watchedScoreById(scoreId);
    IF_ASSERT_FAILED(watched) {
        return;
    }

    const ConvertType type = watched->conversion.type;
    const int convertId = watched->conversion.id;

    museScoreComService()->convert()->submitReviewComment(type, convertId, comment)
    .onResolve(this, [type, convertId](const Ret& ret) {
        if (!ret) {
            LOGE() << "Could not submit the comment for conversion ("
                   << convertIdAndType(type, convertId) << "): " << ret.toString();
        }
    });
}

void ConvertFileToScoreService::cancelUpload(int uploadId)
{
    auto it = m_uploadProgresses.find(uploadId);
    if (it == m_uploadProgresses.end()) {
        return;
    }

    //! NOTE: the upload's finished() handler removes it
    ProgressPtr progress = it->second;
    progress->cancel();
}

void ConvertFileToScoreService::cancelConversion(ConvertType type, int convertId)
{
    museScoreComService()->convert()->deleteConversion(type, convertId)
    .onResolve(this, [this, type, convertId](const Ret& ret) {
        if (!ret) {
            LOGE() << "Could not delete conversion (" << convertIdAndType(type, convertId) << "): " << ret.toString();
            return;
        }

        const auto it = std::find_if(m_watchedScores.begin(), m_watchedScores.end(), [type, convertId](const WatchedScore& watched) {
            return watched.conversion.type == type && watched.conversion.id == convertId;
        });

        if (it == m_watchedScores.end()) {
            return;
        }

        m_watchedScores.erase(it);
        saveWatchedScores();
        m_watchedScoresChanged.notify();
    });
}

void ConvertFileToScoreService::loadWatchedScores()
{
    TRACEFUNC;

    RetVal<ByteArray> data;
    {
        muse::mi::ReadResourceLockGuard resource_guard(multiwindowsProvider(), WATCHED_CONVERTS_RESOURCE_NAME);
        data = fileSystem()->readFile(configuration()->watchedConvertsJsonPath());
    }

    if (!data.ret || data.val.empty()) {
        if (!data.ret && data.ret.code() != static_cast<int>(io::Err::FSNotExist)) {
            LOGE() << "Could not read the pending conversions file: " << data.ret;
        }
        return;
    }

    std::string err;
    const JsonDocument json = JsonDocument::fromJson(data.val, &err);
    if (!err.empty() || !json.isArray()) {
        if (!err.empty()) {
            LOGE() << "Could not parse the pending conversions file: " << err;
        }
        return;
    }

    const JsonArray array = json.rootArray();
    m_watchedScores.clear();
    m_watchedScores.reserve(array.size());

    for (size_t i = 0; i < array.size(); ++i) {
        const JsonObject obj = array.at(i).toObject();
        const int typeInt = obj.value("type").toInt();
        if (typeInt < 0 || typeInt > static_cast<int>(ConvertType::Last)) {
            LOGW() << "Skipping conversion with unknown type: " << typeInt;
            continue;
        }

        int statusInt = obj.value("status").toInt();
        if (statusInt < 0 || statusInt > static_cast<int>(ConvertStatus::Unknown)) {
            LOGW() << "Unknown conversion status: " << statusInt;
            statusInt = static_cast<int>(ConvertStatus::Unknown);
        }

        WatchedScore& watched = m_watchedScores.emplace_back();
        watched.conversion.id = obj.value("id").toInt();
        watched.conversion.type = static_cast<ConvertType>(typeInt);
        watched.conversion.status = static_cast<ConvertStatus>(statusInt);
        watched.scoreId = obj.contains("scoreId") ? std::optional<int>(obj.value("scoreId").toInt()) : std::nullopt;
        watched.startedLocally = obj.value("startedLocally").toBool();
        watched.name = muse::String::fromStdString(obj.value("convertedScoreName").toStdString());
    }
}

void ConvertFileToScoreService::saveWatchedScores()
{
    TRACEFUNC;

    JsonArray array;
    for (const WatchedScore& watched : m_watchedScores) {
        JsonObject obj;
        obj["id"] = watched.conversion.id;
        obj["type"] = static_cast<int>(watched.conversion.type);
        obj["status"] = static_cast<int>(watched.conversion.status);
        obj["startedLocally"] = watched.startedLocally;

        if (!watched.name.isEmpty()) {
            obj["convertedScoreName"] = watched.name.toStdString();
        }

        if (watched.scoreId) {
            obj["scoreId"] = *watched.scoreId;
        }

        array << obj;
    }

    JsonDocument json(array);

    m_isSaving = true;
    {
        muse::mi::WriteResourceLockGuard resource_guard(multiwindowsProvider(), WATCHED_CONVERTS_RESOURCE_NAME);
        Ret ret = fileSystem()->writeFile(configuration()->watchedConvertsJsonPath(), json.toJson());
        if (!ret) {
            LOGE() << "Could not save the pending conversions list: " << ret.toString();
        }
    }
    m_isSaving = false;
}

void ConvertFileToScoreService::removeUpload(int uploadId)
{
    m_uploadProgresses.erase(uploadId);

    auto it = std::find_if(m_uploadingScores.begin(), m_uploadingScores.end(), [uploadId](const UploadingScore& uploading) {
        return uploading.uploadId == uploadId;
    });
    if (it != m_uploadingScores.end()) {
        m_uploadingScores.erase(it);
        m_uploadingScoresChanged.notify();
    }
}

void ConvertFileToScoreService::watch(ConvertType type, int itemId, const muse::String& convertedScoreName)
{
    LOGI() << "Start watching conversion of \"" << convertedScoreName << "\" (" << convertIdAndType(type, itemId) << ")";

    const auto it = std::find_if(m_watchedScores.begin(), m_watchedScores.end(), [type, itemId](const WatchedScore& watched) {
        return watched.conversion.type == type && watched.conversion.id == itemId;
    });
    WatchedScore& watched = it != m_watchedScores.end() ? *it : m_watchedScores.emplace_back();
    watched.conversion.id = itemId;
    watched.conversion.type = type;
    watched.conversion.status = ConvertStatus::Processing;
    watched.startedLocally = true;
    watched.name = convertedScoreName;

    saveWatchedScores();
    m_watchedScoresChanged.notify();

    if (!m_timer.isActive()) {
        m_timer.start();
    }
}

bool ConvertFileToScoreService::hasAnyScoresToPoll() const
{
    return std::any_of(m_watchedScores.begin(), m_watchedScores.end(), [](const WatchedScore& watched) {
        return watched.conversion.status == ConvertStatus::Processing
               || watched.conversion.status == ConvertStatus::Unknown;
    });
}

void ConvertFileToScoreService::poll()
{
    if (!hasAnyScoresToPoll()) {
        LOGDA() << "Nothing active to poll, stopping timer";
        m_timer.stop();
        m_manualRetryRequested = false;
        return;
    }

    if (m_pollInProgress) {
        LOGDA() << "Polling already in progress, skipping";
        return;
    }

    m_pollInProgress = true;

    //! NOTE: Take a snapshot of what we're checking
    //! Items added to m_watchedScores while this request is running
    //! were not part of it, so don't compare them with the response
    const WatchedScoreList snapshot = m_watchedScores;

    museScoreComService()->convert()->fetchQueue().onResolve(this, [this, snapshot](const RetVal<ConvertQueueList>& result) {
        m_pollInProgress = false;

        if (!result.ret) {
            handlePollFailure(result.ret);
            return;
        }

        resetPollState();
        m_pollingStatusChanged.send(PollingSuccess {});
        updateWatchedScores(result.val, snapshot);
    });
}

void ConvertFileToScoreService::resetPollState()
{
    m_pollFailureCount = 0;
    m_pollIntervalMs = MIN_RETRY_INTERVAL_MS;
    m_timer.setInterval(MIN_RETRY_INTERVAL_MS);
    m_manualRetryRequested = false;
}

void ConvertFileToScoreService::handlePollFailure(const Ret& ret)
{
    if (m_pollFailureCount == 0) {
        m_pollRetryStartMs = nowMs();
    }
    ++m_pollFailureCount;

    const int64_t elapsedMs = nowMs() - m_pollRetryStartMs;
    const int64_t remainingMs = MAX_POLL_RETRY_DURATION_MS - elapsedMs;
    const secs_t elapsedSecs(elapsedMs / 1000.0);

    if (!m_manualRetryRequested && isRetryableError(ret) && remainingMs > 0) {
        m_pollIntervalMs = static_cast<int>(std::min<int64_t>(m_pollIntervalMs * 2, remainingMs));
        m_timer.setInterval(m_pollIntervalMs);
        const secs_t intervalSecs(m_pollIntervalMs / 1000.0);
        LOGW() << "Could not check the conversion status, retrying in " << intervalSecs
               << "s (elapsed " << elapsedSecs << "s): " << ret.toString();
        m_pollingStatusChanged.send(PollingFailure { ret, elapsedSecs, intervalSecs, false });
        return;
    }

    giveUpPolling(ret, elapsedSecs);
}

void ConvertFileToScoreService::giveUpPolling(const Ret& ret, secs_t elapsed)
{
    LOGE() << "Could not check the conversion status, stopping polling for now, "
           << m_watchedScores.size() << " pending conversion(s) remain watched: " << ret.toString();

    m_timer.stop();
    resetPollState();

    m_pollingStatusChanged.send(PollingFailure { ret, elapsed, secs_t(0), true });
}

void ConvertFileToScoreService::updateWatchedScores(const ConvertQueueList& queue, const WatchedScoreList& snapshot)
{
    TRACEFUNC;

    LOGDA() << "Received queue: " << queue.size() << ", snapshot: " << snapshot.size();

    constexpr size_t CONVERT_TYPE_COUNT = static_cast<size_t>(ConvertType::Last) + 1;
    std::array<std::unordered_map<int /*itemId*/, size_t /*index*/>, CONVERT_TYPE_COUNT> snapshotByTypeAndId;
    for (size_t i = 0; i < snapshot.size(); ++i) {
        const WatchedScore& watched = snapshot[i];
        snapshotByTypeAndId[static_cast<size_t>(watched.conversion.type)][watched.conversion.id] = i;
    }

    std::vector<bool> seenInSnapshot(snapshot.size(), false);

    //! NOTE: m_watchedScores also covers items watched while a poll is in progress
    std::array<std::unordered_map<int /*itemId*/, size_t /*index*/>, CONVERT_TYPE_COUNT> liveByTypeAndId;
    for (size_t i = 0; i < m_watchedScores.size(); ++i) {
        const WatchedScore& watched = m_watchedScores[i];
        liveByTypeAndId[static_cast<size_t>(watched.conversion.type)][watched.conversion.id] = i;
    }

    std::vector<bool> seenInWatchedScores(m_watchedScores.size(), false);

    //! NOTE: the queue is the source of truth - rebuild m_watchedScores from it every time,
    //! since it may also contain conversions started outside MuseScore
    std::vector<WatchedScore> newWatchedScores;
    newWatchedScores.reserve(queue.size());

    for (const ConvertQueueItem& queueItem : queue) {
        if (queueItem.type == ConvertType::Unknown) {
            LOGW() << "Skipping queue item with unrecognized type (" << convertIdAndType(queueItem.type, queueItem.id) << ")";
            continue;
        }

        const std::unordered_map<int, size_t>& liveIndexById = liveByTypeAndId[static_cast<size_t>(queueItem.type)];
        const auto liveIt = liveIndexById.find(queueItem.id);

        if (liveIt == liveIndexById.end()
            && queueItem.status != ConvertStatus::Processing && queueItem.status != ConvertStatus::AwaitingReview) {
            //! NOTE: not previously watched, and already terminal - nothing to watch for anymore
            continue;
        }

        WatchedScore watched;
        if (liveIt != liveIndexById.end()) {
            //! NOTE: already watched - whether known before the poll started, or watched mid-poll
            watched = m_watchedScores.at(liveIt->second);
            seenInWatchedScores[liveIt->second] = true;
        } else {
            LOGI() << "Found new external conversion (" << convertIdAndType(queueItem.type, queueItem.id) << ")";
        }

        const std::unordered_map<int, size_t>& snapshotIndexById = snapshotByTypeAndId[static_cast<size_t>(queueItem.type)];
        const auto snapshotIt = snapshotIndexById.find(queueItem.id);
        if (snapshotIt != snapshotIndexById.end()) {
            seenInSnapshot[snapshotIt->second] = true;
        }

        watched.conversion.id = queueItem.id;
        watched.conversion.type = queueItem.type;
        if (!queueItem.filename.isEmpty()) {
            watched.name = queueItem.filename;
        }
        watched.scoreId = queueItem.scoreId;

        updateStatus(watched, queueItem.status, queueItem.errorCode);

        if (watched.conversion.status != ConvertStatus::Done) {
            newWatchedScores.push_back(watched);
        }
    }

    for (size_t i = 0; i < snapshot.size(); ++i) {
        if (seenInSnapshot.at(i)) {
            continue;
        }

        WatchedScore dropped = snapshot.at(i);

        if (dropped.scoreId) {
            LOGI() << "Conversion of \"" << dropped.name << "\" (" << convertIdAndType(dropped.conversion.type, dropped.conversion.id)
                   << ") was dropped from the queue, recovering as Done with scoreId " << *dropped.scoreId;

            //! NOTE: always terminal, so never added back to newWatchedScores
            updateStatus(dropped, ConvertStatus::Done, ConvertErrorCode::Unknown);
        } else {
            LOGW() << "Conversion of \"" << dropped.name << "\" (" << convertIdAndType(dropped.conversion.type, dropped.conversion.id)
                   << ") was dropped from the queue without ever reporting a scoreId";
        }
    }

    //! NOTE: items watched mid-poll that never appeared in the queue response at all (the server
    //! hasn't listed them yet) - carry them over untouched
    for (size_t i = 0; i < m_watchedScores.size(); ++i) {
        if (seenInWatchedScores[i]) {
            continue;
        }

        const WatchedScore& watched = m_watchedScores[i];
        const std::unordered_map<int, size_t>& snapshotIndexById = snapshotByTypeAndId[static_cast<size_t>(watched.conversion.type)];
        if (snapshotIndexById.find(watched.conversion.id) != snapshotIndexById.end()) {
            continue;
        }

        newWatchedScores.push_back(watched);
    }

    if (m_watchedScores != newWatchedScores) {
        m_watchedScores = std::move(newWatchedScores);
        saveWatchedScores();
        m_watchedScoresChanged.notify();
    }
}

void ConvertFileToScoreService::updateStatus(WatchedScore& watched, ConvertStatus newStatus, ConvertErrorCode errorCode)
{
    const ConvertStatus previousStatus = watched.conversion.status;
    if (previousStatus == newStatus) {
        return;
    }

    LOGI() << "Conversion of \"" << watched.name << "\" (" << convertIdAndType(watched.conversion.type, watched.conversion.id) << ")"
           << " status changed: " << convertStatusToString(previousStatus) << " -> " << convertStatusToString(newStatus);

    const bool wasDone = previousStatus == ConvertStatus::Done
                         || previousStatus == ConvertStatus::AwaitingReview;

    watched.conversion.status = newStatus;

    switch (newStatus) {
    case ConvertStatus::Processing:
    case ConvertStatus::Unknown:
        break;
    case ConvertStatus::AwaitingReview:
    case ConvertStatus::Done:
        if (!wasDone && watched.scoreId && watched.startedLocally) {
            m_convertFinished.send(make_ok(), watched);
        }
        break;
    case ConvertStatus::Failed: {
        Ret ret = make_ret(Err::ConvertProcessingFailed);
        ret.setText("Conversion failed for \"" + watched.name.toStdString() + "\": " + errorCodeToString(errorCode));

        LOGE() << ret.toString();

        if (watched.startedLocally) {
            m_convertFinished.send(ret, watched);
        }
        break;
    }
    }
}
