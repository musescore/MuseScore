/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2022 MuseScore Limited and others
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

#include "openprojectscenario.h"

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTemporaryFile>
#include <QTimer>
#include <QUrlQuery>

#include "async/async.h"
#include "translation.h"

#include "cloud/clouderrors.h"
#include "cloud/cloudtypes.h"
#include "engraving/engravingerrors.h"
#include "engraving/infrastructure/mscio.h"
#include "engraving/types/constants.h"

#include "network/networkerrors.h"
#include "notation/imasternotation.h"
#include "notation/inotation.h"

#include "inotationproject.h"
#include "projecterrors.h"
#include "types/projectmeta.h"
#include "types/projecturis.h"

#include "log.h"

using namespace mu::project;
using namespace mu::notation;
using namespace muse;
using muse::async::Promise;

//! NOTE The downloaded file is kept in memory until it's complete. Not a limit of a format or a host,
//! but a guard against a server that never stops sending: real scores are far smaller
static constexpr int64_t MAX_OPEN_FILE_SIZE = 200 * 1024 * 1024;

static QString fileNameFromContentDisposition(const QString& contentDisposition)
{
    //! NOTE RFC 6266: filename*=UTF-8''name takes precedence over filename="name".
    //! Only whole parameter names count, not e.g. x-filename
    static const QRegularExpression extFileNameRe(QStringLiteral(R"((?:^|;)\s*filename\*\s*=\s*[^']*'[^']*'([^;]+))"),
                                                  QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression quotedFileNameRe(QStringLiteral(R"re((?:^|;)\s*filename\s*=\s*"([^"]*)")re"),
                                                     QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression fileNameRe(QStringLiteral(R"((?:^|;)\s*filename\s*=\s*([^;\s]+))"),
                                               QRegularExpression::CaseInsensitiveOption);

    QString fileName;

    if (const QRegularExpressionMatch m = extFileNameRe.match(contentDisposition); m.hasMatch()) {
        fileName = QUrl::fromPercentEncoding(m.captured(1).trimmed().toUtf8());
    } else if (const QRegularExpressionMatch m = quotedFileNameRe.match(contentDisposition); m.hasMatch()) {
        fileName = m.captured(1);
    } else if (const QRegularExpressionMatch m = fileNameRe.match(contentDisposition); m.hasMatch()) {
        fileName = m.captured(1);
    }

    //! NOTE Only the name is used, never a path that comes from the server
    fileName.replace(u'\\', u'/');
    return QFileInfo(fileName).fileName();
}

//! NOTE A deep link may carry a token: it must not get into the log
static QString urlForLog(const QUrl& url)
{
    QUrlQuery query(url);
    if (!query.hasQueryItem(QStringLiteral("token"))) {
        return url.toString();
    }

    query.removeAllQueryItems(QStringLiteral("token"));
    query.addQueryItem(QStringLiteral("token"), QStringLiteral("***"));

    QUrl redacted(url);
    redacted.setQuery(query);
    return redacted.toString();
}

bool OpenProjectScenario::isBusy(BusyStatus status) const
{
    return m_busyStatuses.contains(status);
}

void OpenProjectScenario::setBusy(BusyStatus status, bool isBusy)
{
    bool wasBusy = m_busyStatuses.contains(status);
    if (wasBusy == isBusy) {
        return;
    }

    if (isBusy) {
        m_busyStatuses.insert(status);
    } else {
        m_busyStatuses.erase(status);
    }

    m_busyChanged.notify();
}

muse::async::Notification OpenProjectScenario::busyChanged() const
{
    return m_busyChanged;
}

Promise<Ret> OpenProjectScenario::runIfNotBusy(BusyStatus status, const std::function<Promise<Ret>()>& flow)
{
    if (isBusy(status)) {
        return resolvedPromise(make_ret(Ret::Code::Busy));
    }

    setBusy(status, true);

    return flow().then<Ret>(this, [this, status](const Ret& ret, auto resolve) {
        setBusy(status, false);
        return resolve(ret);
    });
}

Promise<RetVal<Val> > OpenProjectScenario::openDialog(const UriQuery& query) const
{
    return async::make_promise<RetVal<Val> >([this, query](auto resolve) {
        interactive()->open(query)
        .onResolve(this, [resolve](const Val& val) {
            (void)resolve(RetVal<Val>::make_ok(val));
        })
        .onReject(this, [resolve](int code, const std::string& err) {
            (void)resolve(RetVal<Val>(muse::make_ret(code, err)));
        });

        return Promise<RetVal<Val> >::dummy_result();
    });
}

static std::string cloudStatusCodeErrorMessage(const Ret& ret, bool withHelp = false)
{
    std::string message;

    switch (ret.code()) {
    case int(cloud::Err::Status400_InvalidRequest):
        //: %1 will be replaced with the error code that MuseScore.com returned; this might contain english text
        //: that is deliberately not translated
        message = muse::qtrc("project/cloud", "MuseScore.com returned an error code: %1.")
                  .arg("400 Invalid request").toStdString();
        break;
    case int(cloud::Err::Status401_AuthorizationRequired):
        //: %1 will be replaced with the error code that MuseScore.com returned; this might contain english text
        //: that is deliberately not translated
        message = muse::qtrc("project/cloud", "MuseScore.com returned an error code: %1.")
                  .arg("401 Authorization required").toStdString();
        break;
    case int(cloud::Err::Status422_ValidationFailed):
        //: %1 will be replaced with the error code that MuseScore.com returned; this might contain english text
        //: that is deliberately not translated
        message = muse::qtrc("project/cloud", "MuseScore.com returned an error code: %1.")
                  .arg("422 Validation failed").toStdString();
        break;
    case int(cloud::Err::Status429_RateLimitExceeded):
        //: %1 will be replaced with the error code that MuseScore.com returned; this might contain english text
        //: that is deliberately not translated
        message = muse::qtrc("project/cloud", "MuseScore.com returned an error code: %1.")
                  .arg("429 Rate limit exceeded").toStdString();
        break;
    case int(cloud::Err::Status500_InternalServerError):
        //: %1 will be replaced with the error code that MuseScore.com returned; this might contain english text
        //: that is deliberately not translated
        message = muse::qtrc("project/cloud", "MuseScore.com returned an error code: %1.")
                  .arg("500 Internal server error").toStdString();
        break;
    case int(cloud::Err::UnknownStatusCode): {
        if (const auto status = ret.data<int>("status", -1); status != -1) {
            //: %1 will be replaced with the error code that MuseScore.com returned, which is a number.
            message = muse::qtrc("project/cloud", "MuseScore.com returned an unknown error code: %1.")
                      .arg(status).toStdString();
        } else {
            message = muse::trc("project/cloud", "MuseScore.com returned an unknown error code.");
        }
    } break;
    }

    if (withHelp) {
        message += "\n\n" + muse::trc("project/cloud", "Please try again later, or get help for this problem on MuseScore.com.");
    }

    return message;
}

void OpenProjectScenario::showCloudOpenError(const Ret& ret) const
{
    std::string title = muse::trc("project", "Your score could not be opened");
    std::string message;

    switch (ret.code()) {
    case int(Err::InvalidCloudScoreId):
        message = muse::trc("project", "This score is invalid.");
        break;
    case int(Err::FileOpenError):
        message = muse::trc("project/cloud", "The file could not be downloaded to your disk.");
        break;
    case int(cloud::Err::Status403_AccountNotActivated):
        message = muse::trc("project/cloud", "Your MuseScore.com account needs to be verified first. "
                                             "Please activate your account via the link in the activation email.");
        break;
    case int(cloud::Err::Status403_NotOwner):
        message = muse::trc("project/cloud", "This score does not belong to this account. To access this score, make sure you are logged in "
                                             "to the desktop app with the account to which this score belongs.");
        break;
    case int(cloud::Err::Status404_NotFound):
        message = muse::trc("project/cloud", "The score could not be found, or cannot be accessed by your account.");
        break;

    case int(cloud::Err::Status400_InvalidRequest):
    case int(cloud::Err::Status401_AuthorizationRequired):
    case int(cloud::Err::Status422_ValidationFailed):
    case int(cloud::Err::Status429_RateLimitExceeded):
    case int(cloud::Err::Status500_InternalServerError):
    case int(cloud::Err::UnknownStatusCode):
        message = cloudStatusCodeErrorMessage(ret);
        break;

    case int(cloud::Err::NetworkError):
        message = muse::mtrc("project/cloud", "Could not connect to <a href=\"%1\">MuseScore.com</a>. "
                                              "Please check your internet connection or try again later.")
                  .arg(u"https://musescore.com").toStdString();
        break;
    default:
        message = muse::trc("project/cloud", "Please try again later.");
        break;
    }

    interactive()->warning(title, message);
}

bool OpenProjectScenario::isUrlSupported(const QUrl& url) const
{
    if (url.isLocalFile()) {
        return isFileSupported(muse::io::path_t(url));
    }

    if (url.scheme() == MUSESCORE_URL_SCHEME) {
        if (url.host() == OPEN_SCORE_URL_HOSTNAME || url.host() == OPEN_FILE_URL_HOSTNAME) {
            return true;
        }
    }

    return false;
}

bool OpenProjectScenario::isFileSupported(const muse::io::path_t& path) const
{
    std::string suffix = io::suffix(path);
    if (engraving::isMuseScoreFile(suffix)) {
        return true;
    }

    if (readers()->reader(suffix)) {
        return true;
    }

    return false;
}

Promise<Ret> OpenProjectScenario::openProject(const muse::rcommand::Params& params)
{
    const QString url = params.at("url").toQString();
    const QString displayNameOverride = params.at("display_name").toQString();

    return openProject(ProjectFile(QUrl(url), displayNameOverride))
           .then<Ret>(this, [](const Ret& ret, auto resolve) {
        if (!ret) {
            LOGE() << ret.toString();
        }

        return resolve(ret);
    });
}

Promise<Ret> OpenProjectScenario::openProject(const ProjectFile& file)
{
    LOGI() << "Try open project: url = " << urlForLog(file.url) << ", displayNameOverride = " << file.displayNameOverride;

    if (file.isNull()) {
        return selectScoreOpeningFile().then<Ret>(this, [this](const io::path_t& askedPath, auto resolve) {
            if (askedPath.empty()) {
                return resolve(make_ret(Ret::Code::Cancel));
            }

            configuration()->setLastOpenedProjectsPath(io::dirpath(askedPath));

            openProject(askedPath).onResolve(this, [resolve](const Ret& ret) {
                (void)resolve(ret);
            });

            return Promise<Ret>::dummy_result();
        });
    }

    if (file.url.isLocalFile()) {
        return openProject(file.path(), file.displayNameOverride);
    }

    if (file.url.scheme() == MUSESCORE_URL_SCHEME) {
        return openMuseScoreUrl(file.url);
    }

    return resolvedPromise(make_ret(Err::UnsupportedUrl));
}

Promise<Ret> OpenProjectScenario::openProject(const muse::io::path_t& givenPath, const QString& displayNameOverride)
{
    return runIfNotBusy(BusyStatus::Opening, [this, givenPath, displayNameOverride]() -> Promise<Ret> {
        //! Step 1. Take absolute path
        muse::io::path_t actualPath = fileSystem()->absoluteFilePath(givenPath);
        if (actualPath.empty()) {
            // We assume that a valid path has been specified to this method
            return resolvedPromise(make_ret(Ret::Code::UnknownError));
        }

        //! Step 2. If the project is already open in the current window, then just switch to showing the notation
        if (isProjectOpened(actualPath)) {
            return resolvedPromise(finishOpening());
        }

        //! Step 3. Check, if the project already opened in another window, then activate the window with the project
        if (multiwindowsProvider()->isProjectAlreadyOpened(actualPath)) {
            multiwindowsProvider()->activateWindowWithProject(actualPath);
            return resolvedPromise(make_ok());
        }

        //! Step 4. Check, if a any project is already open in the current window,
        //! then create a new instance
        if (projectSession()->project()) {
            QStringList args;
            args << actualPath.toQString();

            if (!displayNameOverride.isEmpty()) {
                args << "--score-display-name-override" << displayNameOverride;
            }

            multiwindowsProvider()->openNewWindow(args);
            return resolvedPromise(make_ok());
        }

        //! Step 5. If it's a cloud project, download the latest version
        if (configuration()->isCloudProject(actualPath) && !configuration()->isLegacyCloudProject(actualPath)) {
            return museScoreComService()->authorization()->checkCloudIsAvailable()
                   .then<Ret>(this, [this, actualPath, displayNameOverride](const Ret& isCloudAvailable, auto resolve) {
                if (isCloudAvailable) {
                    downloadAndOpenCloudProject(configuration()->cloudScoreIdFromPath(actualPath))
                    .onResolve(this, [resolve](const Ret& ret) {
                        (void)resolve(ret);
                    });

                    return Promise<Ret>::dummy_result();
                }

                if (fileSystem()->exists(actualPath)) {
                    doOpenCloudProjectOffline(actualPath, displayNameOverride).onResolve(this, [resolve](const Ret& ret) {
                        (void)resolve(ret);
                    });

                    return Promise<Ret>::dummy_result();
                }

                Ret ret = make_ret(cloud::Err::NetworkError);
                showCloudOpenError(ret);
                return resolve(ret);
            });
        }

        //! Step 6. Open project in the current window
        return doOpenProject(actualPath);
    });
}

Promise<RetVal<INotationProjectPtr> > OpenProjectScenario::loadProject(const muse::io::path_t& filePath)
{
    TRACEFUNC;

    const auto project = projectCreator()->newProject(iocContext());
    IF_ASSERT_FAILED(project) {
        return resolvedPromise(RetVal<INotationProjectPtr>(make_ret(Ret::Code::InternalError)));
    }

    const bool hasUnsavedChanges = projectAutoSaver()->projectHasUnsavedChanges(filePath);

    const muse::io::path_t loadPath = hasUnsavedChanges ? projectAutoSaver()->projectAutoSavePath(filePath) : filePath;
    const std::string format = io::suffix(filePath);

    return loadWithFallback(project, loadPath, format)
           .then<RetVal<INotationProjectPtr> >(this, [this, project, filePath, hasUnsavedChanges](const Ret& result, auto resolve) {
        if (!result) {
            return resolve(RetVal<INotationProjectPtr>(result));
        }

        if (hasUnsavedChanges) {
            //! NOTE: redirect the project to the original file path
            project->setPath(filePath);

            project->markAsUnsaved();
        }

        if (projectAutoSaver()->isAutosaveOfNewlyCreatedProject(filePath)) {
            project->markAsNewlyCreated();
        }

        return resolve(RetVal<INotationProjectPtr>::make_ok(project));
    });
}

Promise<Ret> OpenProjectScenario::loadWithFallback(const std::shared_ptr<INotationProject>& project,
                                                   const muse::io::path_t& loadPath,
                                                   const std::string& format)
{
    return askAboutMigrationIfNeed(loadPath)
           .then<Ret>(this, [this, project, loadPath, format](const Ret& answered, auto resolve) {
        if (!answered) {
            return resolve(answered);
        }

        Ret result = project->load(loadPath, OpenParams(), format);

        if (result || result.code() == static_cast<int>(Ret::Code::Cancel)) {
            return resolve(result);
        }

        shouldRetryLoadAfterError(result, loadPath)
        .onResolve(this, [project, loadPath, format, result, resolve](bool forceLoad) {
            if (!forceLoad) {
                (void)resolve(result);
                return;
            }

            OpenParams params;
            params.forceMode = forceLoad;
            (void)resolve(project->load(loadPath, params, format));
        });

        return Promise<Ret>::dummy_result();
    });
}

Promise<Ret> OpenProjectScenario::askAboutMigrationIfNeed(const muse::io::path_t& filePath)
{
    //! NOTE The version is read even if the thumbnail is broken; without it, loading tells what is wrong with the file
    const RetVal<ProjectMeta> meta = mscMetaReader()->readMeta(filePath);
    if (meta.val.mscVersion == 0) {
        return resolvedPromise(make_ok());
    }

    const MigrationType migrationType = migrator()->migrationType(meta.val.mscVersion);
    if (migrationType == MigrationType::Unknown) {
        return resolvedPromise(make_ok());
    }

    const MigrationOptions options = configuration()->migrationOptions(migrationType);
    if (!options.isAskAgain) {
        return resolvedPromise(make_ok());
    }

    UriQuery query(MIGRATION_URI);
    query.addParam("appVersion", Val(meta.val.musescoreVersion));
    query.addParam("migrationType", Val(migrationType));
    query.addParam("isApplyLeland", Val(options.isApplyLeland));
    query.addParam("isApplyEdwin", Val(options.isApplyEdwin));
    query.addParam("isRemapPercussion", Val(options.isRemapPercussion));

    return openDialog(query).then<Ret>(this, [this, migrationType](const RetVal<Val>& rv, auto resolve) {
        if (!rv.ret) {
            return resolve(rv.ret);
        }

        const QVariantMap vals = rv.val.toQVariant().toMap();

        MigrationOptions answer;
        answer.appVersion = mu::engraving::Constants::MSC_VERSION;
        answer.isApplyMigration = vals.value("isApplyMigration").toBool();
        answer.isAskAgain = vals.value("isAskAgain").toBool();
        answer.isApplyLeland = vals.value("isApplyLeland").toBool();
        answer.isApplyEdwin = vals.value("isApplyEdwin").toBool();
        answer.isRemapPercussion = vals.value("isRemapPercussion").toBool();

        configuration()->setMigrationOptions(migrationType, answer);

        return resolve(make_ok());
    });
}

Promise<Ret> OpenProjectScenario::doOpenProject(const muse::io::path_t& filePath)
{
    TRACEFUNC;

    return loadProject(filePath).then<Ret>(this, [this, filePath](const RetVal<INotationProjectPtr>& rv, auto resolve) {
        if (!rv.ret) {
            return resolve(rv.ret);
        }

        INotationProjectPtr project = rv.val;

        bool isNewlyCreated = projectAutoSaver()->isAutosaveOfNewlyCreatedProject(filePath);
        if (!isNewlyCreated) {
            recentFilesController()->prependRecentFile(makeRecentFile(project));
        }

        projectSession()->setProject(project);

        return resolve(finishOpening());
    });
}

Promise<Ret> OpenProjectScenario::doOpenCloudProject(const muse::io::path_t& filePath, const CloudProjectInfo& info, bool isOwner)
{
    return loadProject(filePath).then<Ret>(this, [this, filePath, info, isOwner](const RetVal<INotationProjectPtr>& rv, auto resolve) {
        if (!rv.ret) {
            return resolve(rv.ret);
        }

        INotationProjectPtr project = rv.val;

        if (isOwner) {
            project->setCloudInfo(info);
        } else {
            project->markAsNewlyCreated();
            project->setCloudInfo(CloudProjectInfo());
        }

        bool isNewlyCreated = projectAutoSaver()->isAutosaveOfNewlyCreatedProject(filePath)
                              || !isOwner;
        if (!isNewlyCreated) {
            recentFilesController()->prependRecentFile(makeRecentFile(project));
        }

        projectSession()->setProject(project);

        return resolve(finishOpening());
    });
}

Promise<Ret> OpenProjectScenario::doOpenCloudProjectOffline(const muse::io::path_t& filePath, const QString& displayNameOverride)
{
    return loadProject(filePath)
           .then<Ret>(this, [this, displayNameOverride](const RetVal<INotationProjectPtr>& rv, auto resolve) {
        if (!rv.ret) {
            return resolve(rv.ret);
        }

        INotationProjectPtr project = rv.val;
        CloudProjectInfo info = project->cloudInfo();
        info.name = displayNameOverride;
        project->setCloudInfo(info);

        recentFilesController()->prependRecentFile(makeRecentFile(project));
        projectSession()->setProject(project);

        return resolve(finishOpening());
    });
}

Ret OpenProjectScenario::finishOpening()
{
    const Uri pageUri = resolveNotationPageUri();

    //! Show MuseSounds / MuseSampler update if need
    auto showUpdateNotification = [this]() {
        QTimer::singleShot(1000, &m_timersContext, [this]() {
            if (museSoundsCheckUpdateScenario()->hasUpdate()) {
                museSoundsCheckUpdateScenario()->showUpdate();
            } else if (!museSamplerCheckStatusScenario()->alreadyChecked()) {
                museSamplerCheckStatusScenario()->checkAndShowStatusIfNeed();
            }
        });
    };

    if (pageUri == NOTATION_PAGE_URI) {
        if (interactive()->isOpened(NOTATION_PAGE_URI).val) {
            showUpdateNotification();
        } else {
            async::Channel<Uri> opened = interactive()->opened();
            opened.onReceive(this, [this, opened, showUpdateNotification](const Uri&) {
                async::Async::call(this, [this, opened, showUpdateNotification]() {
                    async::Channel<Uri> mut = opened;
                    mut.disconnect(this);

                    showUpdateNotification();
                });
            });
        }
    }

    return openPageIfNeed(pageUri);
}

Uri OpenProjectScenario::resolveNotationPageUri() const
{
    INotationProjectPtr project = projectSession()->project();
    if (!project || !project->cloudInfo().isValid()) {
        return NOTATION_PAGE_URI;
    }

    int scoreId = static_cast<int>(muse::cloud::idFromCloudUrl(project->cloudInfo().sourceUrl).toUint64());
    if (convertFileToScoreScenario()->isAwaitingReview(scoreId)) {
        return NOTATION_REVIEW_PAGE_URI;
    }

    return NOTATION_PAGE_URI;
}

Promise<Ret> OpenProjectScenario::downloadAndOpenCloudProject(int scoreId, const QString& hash, const QString& secret, bool isOwner)
{
    return runIfNotBusy(BusyStatus::Downloading, [this, scoreId, hash, secret, isOwner]() -> Promise<Ret> {
        if (!scoreId) {
            // Might happen when user tries to open score that saved as a cloud score but upload did not fully succeed
            LOGE() << "invalid cloud score id";

            Ret ret = make_ret(Err::InvalidCloudScoreId);
            showCloudOpenError(ret);
            return resolvedPromise(ret);
        }

        return ensureAuthorization().then<Ret>(this, [this, scoreId, hash, secret, isOwner](const RetVal<Val>& auth, auto resolve) {
            if (!auth.ret) {
                return resolve(auth.ret);
            }

            doDownloadAndOpenCloudProject(scoreId, hash, secret, isOwner).onResolve(this, [resolve](const Ret& ret) {
                (void)resolve(ret);
            });

            return Promise<Ret>::dummy_result();
        });
    });
}

Promise<Ret> OpenProjectScenario::doDownloadAndOpenCloudProject(int scoreId, const QString& hash, const QString& secret, bool isOwner)
{
    muse::io::path_t localPath = configuration()->cloudProjectPath(scoreId);

    if (!isOwner) {
        return downloadCloudProject(scoreId, localPath, hash, secret, CloudProjectInfo(), isOwner);
    }

    return museScoreComService()->downloadScoreInfo(scoreId)
           .then<Ret>(this, [this, scoreId, localPath, hash, secret, isOwner](const RetVal<muse::cloud::ScoreInfo>& scoreInfo,
                                                                              auto resolve) {
        if (!scoreInfo.ret) {
            LOGE() << "Error while downloading score info: " << scoreInfo.ret.toString();
            showCloudOpenError(scoreInfo.ret);
            return resolve(scoreInfo.ret);
        }

        CloudProjectInfo info;
        info.name = scoreInfo.val.title;
        info.visibility = scoreInfo.val.visibility;
        info.sourceUrl = scoreInfo.val.url;
        info.revisionId = scoreInfo.val.revisionId;

        RetVal<CloudProjectInfo> localInfo = mscMetaReader()->readCloudProjectInfo(localPath);

        if (localInfo.ret) {
            if (localInfo.val.revisionId == scoreInfo.val.revisionId) {
                doOpenCloudProject(localPath, info, isOwner).onResolve(this, [resolve](const Ret& ret) {
                    (void)resolve(ret);
                });

                return Promise<Ret>::dummy_result();
            }
        } else {
            LOGE() << localInfo.ret;
        }

        downloadCloudProject(scoreId, localPath, hash, secret, info, isOwner).onResolve(this, [resolve](const Ret& ret) {
            (void)resolve(ret);
        });

        return Promise<Ret>::dummy_result();
    });
}

Promise<Ret> OpenProjectScenario::downloadCloudProject(int scoreId, const muse::io::path_t& localPath, const QString& hash,
                                                       const QString& secret, const CloudProjectInfo& info, bool isOwner)
{
    return async::make_promise<Ret>([this, scoreId, localPath, hash, secret, info, isOwner](auto resolve) {
        // TODO(cloud): conflict checking (don't recklessly overwrite the existing file)
        auto projectData = std::make_shared<QFile>(localPath.toQString());
        if (!projectData->open(QIODevice::WriteOnly)) {
            Ret ret = make_ret(Err::FileOpenError);
            showCloudOpenError(ret);
            return resolve(ret);
        }

        m_projectBeingDownloaded.scoreId = scoreId;
        m_projectBeingDownloaded.progress = museScoreComService()->downloadScore(scoreId, projectData, hash, secret);

        m_projectBeingDownloaded.progress->finished().onReceive(this, [this, localPath, info, isOwner, resolve](const ProgressResult& res) {
            m_projectBeingDownloaded = {};
            m_projectBeingDownloadedChanged.notify();

            if (!res.ret) {
                LOGE() << res.ret.toString();
                showCloudOpenError(res.ret);
                (void)resolve(res.ret);
                return;
            }

            doOpenCloudProject(localPath, info, isOwner).onResolve(this, [resolve](const Ret& ret) {
                (void)resolve(ret);
            });
        });

        m_projectBeingDownloadedChanged.notify();

        return Promise<Ret>::dummy_result();
    });
}

Promise<Ret> OpenProjectScenario::openMuseScoreUrl(const QUrl& url)
{
    if (url.host() == OPEN_SCORE_URL_HOSTNAME) {
        return openScoreFromMuseScoreCom(url);
    }

    if (url.host() == OPEN_FILE_URL_HOSTNAME) {
        return openFileFromUrl(url);
    }

    return resolvedPromise(make_ret(Err::UnsupportedUrl));
}

Promise<Ret> OpenProjectScenario::openScoreFromMuseScoreCom(const QUrl& url)
{
    if (isBusy(BusyStatus::Downloading)) {
        // TODO: instead of ignoring the open request, queue it?
        return resolvedPromise(make_ret(Ret::Code::Busy));
    }

    return runIfNotBusy(BusyStatus::Opening, [this, url]() -> Promise<Ret> {
        // Retrieve score id from URL
        bool ok = false;
        int scoreId = url.fileName().toInt(&ok);
        if (!ok || scoreId <= 0) {
            return resolvedPromise(make_ret(Err::MalformedOpenScoreUrl));
        }

        // Ensure logged in
        return ensureAuthorization().then<Ret>(this, [this, url, scoreId](const RetVal<Val>& auth, auto resolve) {
            if (!auth.ret) {
                return resolve(auth.ret);
            }

            // Check if user is owner
            museScoreComService()->downloadScoreInfo(scoreId)
            .onResolve(this, [this, url, scoreId, resolve](const RetVal<muse::cloud::ScoreInfo>& scoreInfo) {
                if (!scoreInfo.ret) {
                    LOGE() << "Error while downloading score info: " << scoreInfo.ret.toString();
                    showCloudOpenError(scoreInfo.ret);

                    (void)resolve(scoreInfo.ret);
                    return;
                }

                openScoreFromMuseScoreCom(url, scoreId, scoreInfo.val).onResolve(this, [resolve](const Ret& ret) {
                    (void)resolve(ret);
                });
            });

            return Promise<Ret>::dummy_result();
        });
    });
}

Promise<Ret> OpenProjectScenario::openScoreFromMuseScoreCom(const QUrl& url, int scoreId, const muse::cloud::ScoreInfo& scoreInfo)
{
    return async::make_promise<Ret>([this, url, scoreId, scoreInfo](auto resolve) {
        bool isOwner = QString::number(scoreInfo.owner.id) == museScoreComService()->authorization()->accountInfo().id;

        // If yes, score will be opened as regular cloud score; check if not yet opened
        if (isOwner) {
            muse::io::path_t projectPath = configuration()->cloudProjectPath(scoreId);

            // either in this instance
            if (isProjectOpened(projectPath)) {
                return resolve(finishOpening());
            }

            // or in another one
            if (multiwindowsProvider()->isProjectAlreadyOpened(projectPath)) {
                multiwindowsProvider()->activateWindowWithProject(projectPath);
                return resolve(muse::make_ok());
            }
        }

        // Check if this instance already has an open project
        if (projectSession()->project()) {
            QStringList args;
            args << url.toString();

            if (!scoreInfo.title.isEmpty()) {
                args << "--score-display-name-override" << scoreInfo.title;
            }

            multiwindowsProvider()->openNewWindow(args);
            return resolve(muse::make_ok());
        }

        QUrlQuery query(url);
        QString hash = query.queryItemValue("h");
        QString secret = query.queryItemValue("secret");

        downloadAndOpenCloudProject(scoreId, hash, secret, isOwner).onResolve(this, [resolve](const Ret& ret) {
            (void)resolve(ret);
        });

        return Promise<Ret>::dummy_result();
    });
}

Promise<Ret> OpenProjectScenario::openFileFromUrl(const QUrl& url)
{
    const QUrlQuery query(url);
    const QUrl fileUrl(query.queryItemValue(QStringLiteral("url"), QUrl::FullyDecoded), QUrl::StrictMode);
    //! NOTE The user is told where the file comes from by its host, whatever the link says about its source
    const QString sourceName = fileUrl.host();

    if (fileUrl.isEmpty() || !fileUrl.isValid()) {
        LOGE() << "malformed open-file url";
        Ret ret = make_ret(Err::MalformedOpenFileUrl);
        showOpenFileError(ret, sourceName);
        return resolvedPromise(ret);
    }

    const QString token = query.queryItemValue(QStringLiteral("token"), QUrl::FullyDecoded);

    return runIfNotBusy(BusyStatus::Downloading, [this, url, fileUrl, token, sourceName]() {
        return trustedHostsService()->isTrustedUrl(fileUrl.toString(QUrl::FullyEncoded).toStdString()).then<Ret>(this,
                                                                                                                 [this, url, fileUrl, token,
                                                                                                                  sourceName](bool trusted,
                                                                                                                              auto resolve)
        {
            if (!trusted) {
                LOGE() << "untrusted open-file url, host: " << fileUrl.host();
                Ret ret = make_ret(Err::UntrustedOpenFileUrl);
                showOpenFileError(ret, sourceName);
                return resolve(ret);
            }

            //! NOTE If this instance already has an open project, open the file in a new one
            if (projectSession()->project()) {
                multiwindowsProvider()->openNewWindow({ url.toString(QUrl::FullyEncoded) });
                return resolve(make_ok());
            }

            downloadAndOpenFile(fileUrl, token, sourceName).onResolve(this, [resolve](const Ret& ret) {
                (void)resolve(ret);
            });

            return Promise<Ret>::dummy_result();
        });
    });
}

Promise<Ret> OpenProjectScenario::downloadAndOpenFile(const QUrl& fileUrl, const QString& token, const QString& sourceName)
{
    return async::make_promise<Ret>([this, fileUrl, token, sourceName](auto resolve) {
        downloadFile(fileUrl, token, sourceName).onResolve(this, [this, fileUrl, token, sourceName, resolve](const RetVal<io::path_t>& rv) {
            if (rv.ret.code() == int(Ret::Code::Cancel)) {
                (void)resolve(rv.ret);
                return;
            }

            if (rv.ret) {
                doOpenCloudProject(rv.val, CloudProjectInfo(), /*isOwner*/ false).onResolve(this,
                                                                                            [this, path = rv.val, resolve](const Ret& ret) {
                    if (Ret removed = fileSystem()->remove(path); !removed) {
                        LOGW() << "failed to remove the downloaded file " << path << ": " << removed.toString();
                    }
                    (void)resolve(ret);
                });
                return;
            }

            showOpenFileError(rv.ret, sourceName).onResolve(this, [this, fileUrl, token, sourceName, resolve, ret = rv.ret](bool retry) {
                if (!retry) {
                    (void)resolve(ret);
                    return;
                }

                downloadAndOpenFile(fileUrl, token, sourceName).onResolve(this, [resolve](const Ret& ret) {
                    (void)resolve(ret);
                });
            });
        });

        return Promise<Ret>::dummy_result();
    });
}

Promise<RetVal<io::path_t> > OpenProjectScenario::downloadFile(const QUrl& fileUrl, const QString& token, const QString& sourceName)
{
    return async::make_promise<RetVal<io::path_t> >([this, fileUrl, token, sourceName](auto resolve) {
        if (!m_fileNetworkManager) {
            m_fileNetworkManager = networkManagerCreator()->makeNetworkManager();
        }

        network::RequestHeaders headers = networkConfiguration()->defaultHeaders();
        if (!token.isEmpty()) {
            headers.rawHeaders["Authorization"] = "Bearer " + token.toUtf8();
        }

        //! NOTE The url is checked to be trusted, but a redirect could lead anywhere (and take the token with it)
        headers.attributes[QNetworkRequest::RedirectPolicyAttribute] = QNetworkRequest::ManualRedirectPolicy;

        auto buffer = std::make_shared<QBuffer>();
        RetVal<Progress> progress = m_fileNetworkManager->get(fileUrl, buffer, headers);
        if (!progress.ret) {
            LOGE() << progress.ret.toString();
            return resolve(RetVal<io::path_t>::make_ret(make_ret(Err::OpenFileDownloadFailed)));
        }

        //! NOTE The dialog shows how much is downloaded and lets the user cancel the download
        interactive()->showProgress(muse::qtrc("project", "Downloading from %1…").arg(sourceName).toStdString(), progress.val);

        auto tooLarge = std::make_shared<bool>(false);

        progress.val.progressChanged().onReceive(this, [buffer, tooLarge](int64_t current, int64_t total, const std::string&) {
            if (*tooLarge) {
                return;
            }

            if (current > MAX_OPEN_FILE_SIZE || total > MAX_OPEN_FILE_SIZE) {
                //! NOTE The network manager aborts the request when it can't store the incoming data
                *tooLarge = true;
                buffer->close();
            }
        });

        progress.val.finished().onReceive(this, [this, fileUrl, buffer, tooLarge, resolve](const ProgressResult& res) {
            if (*tooLarge) {
                (void)resolve(RetVal<io::path_t>::make_ret(make_ret(Err::OpenFileTooLarge)));
                return;
            }

            if (res.ret.code() == int(muse::network::Err::Abort)) {
                LOGI() << "the download was canceled by the user";
                (void)resolve(RetVal<io::path_t>::make_ret(make_ret(Ret::Code::Cancel)));
                return;
            }

            const int status = res.ret.data<int>("status", -1);
            if (!res.ret || status != 200) {
                LOGE() << "failed to download file, status: " << status << ", " << res.ret.toString();

                Ret ret = make_ret(Err::OpenFileDownloadFailed);
                ret.setData("status", status);
                (void)resolve(RetVal<io::path_t>::make_ret(ret));
                return;
            }

            const QVariantMap responseHeaders = res.ret.data<QVariantMap>("headers", {});
            const QString fileName = fileNameFromContentDisposition(responseHeaders.value("content-disposition").toString());

            QString suffix = QFileInfo(fileName).suffix().toLower();
            if (suffix.isEmpty()) {
                suffix = QFileInfo(fileUrl.path()).suffix().toLower();
            }

            const io::path_t pathTemplate = configuration()->temporaryDownloadedFilePathTemplate(suffix.toStdString());
            if (suffix.isEmpty() || !isFileSupported(pathTemplate)) {
                LOGE() << "unsupported file format: " << suffix;
                (void)resolve(RetVal<io::path_t>::make_ret(make_ret(Err::OpenFileUnsupportedFormat)));
                return;
            }

            //! NOTE Only a unique name is taken here: the file is written below and removed after opening
            io::path_t path;
            {
                QTemporaryFile tempFile(pathTemplate.toQString());
                if (!tempFile.open()) {
                    LOGE() << "could not create a temp file";
                    (void)resolve(RetVal<io::path_t>::make_ret(make_ret(Err::FileOpenError)));
                    return;
                }

                path = QFileInfo(tempFile).absoluteFilePath();
            }

            Ret ret = fileSystem()->writeFile(path, ByteArray::fromQByteArrayNoCopy(buffer->data()));
            if (!ret) {
                LOGE() << "failed to save downloaded file: " << ret.toString();
                fileSystem()->remove(path);
                (void)resolve(RetVal<io::path_t>::make_ret(make_ret(Err::FileOpenError)));
                return;
            }

            (void)resolve(RetVal<io::path_t>::make_ok(path));
        });

        return Promise<RetVal<io::path_t> >::dummy_result();
    });
}

Promise<bool> OpenProjectScenario::showOpenFileError(const Ret& ret, const QString& sourceName)
{
    const std::string title = muse::trc("project", "Couldn’t open the file");
    const QString source = sourceName.isEmpty() ? muse::qtrc("project", "the website") : sourceName;

    std::string message;
    bool canRetry = false;

    switch (static_cast<Err>(ret.code())) {
    case Err::MalformedOpenFileUrl:
        message = muse::trc("project", "The link is invalid.");
        break;
    case Err::UntrustedOpenFileUrl:
        message = muse::qtrc("project", "MuseScore Studio can’t open files from %1.").arg(source).toStdString();
        break;
    case Err::OpenFileUnsupportedFormat:
        message = muse::trc("project", "The format of this file is not supported.");
        break;
    case Err::OpenFileTooLarge:
        message = muse::trc("project", "The file is too large.");
        break;
    case Err::OpenFileDownloadFailed: {
        const int status = ret.data<int>("status", -1);
        if (status == 403) {
            message = muse::qtrc("project", "This link is no longer valid, or the file is no longer available. "
                                            "Go back to %1 and try again.").arg(source).toStdString();
        } else if (status == 410) {
            message = muse::qtrc("project", "This link has expired. Go back to %1 and try again.").arg(source).toStdString();
        } else if (status == 429) {
            message = muse::trc("project", "Too many requests. Please wait a few minutes and try again.");
        } else {
            message = muse::qtrc("project", "Could not download the file from %1. "
                                            "Please check your internet connection or try again later.").arg(source).toStdString();
            canRetry = true;
        }
    } break;
    default:
        message = muse::trc("project", "Please try again later.");
        break;
    }

    if (!canRetry) {
        interactive()->warning(title, message);
        return resolvedPromise(false);
    }

    return interactive()->warning(title, message, { IInteractive::Button::Retry, IInteractive::Button::Cancel },
                                  IInteractive::Button::Retry)
           .then<bool>(this, [](const IInteractive::Result& res, auto resolve) {
        return resolve(res.standardButton() == IInteractive::Button::Retry);
    });
}

const ProjectBeingDownloaded& OpenProjectScenario::projectBeingDownloaded() const
{
    return m_projectBeingDownloaded;
}

muse::async::Notification OpenProjectScenario::projectBeingDownloadedChanged() const
{
    return m_projectBeingDownloadedChanged;
}

Ret OpenProjectScenario::openPageIfNeed(Uri pageUri)
{
    if (!interactive()->isOpened(pageUri).val) {
        interactive()->open(pageUri);
    }
    return make_ret(Ret::Code::Ok);
}

bool OpenProjectScenario::isProjectOpened(const muse::io::path_t& scorePath) const
{
    auto project = projectSession()->project();
    if (!project) {
        return false;
    }

    LOGD() << "project->path: " << project->path() << ", check path: " << scorePath;
    if (project->path() == scorePath) {
        return true;
    }

    return false;
}

RecentFile OpenProjectScenario::makeRecentFile(INotationProjectPtr project)
{
    RecentFile file;
    file.path = project->path();

    if (project->isCloudProject()) {
        file.displayNameOverride = project->cloudInfo().name;
    }

    return file;
}

Promise<Ret> OpenProjectScenario::revertToLastSaved()
{
    TRACEFUNC;

    auto currentProject = projectSession()->project();
    if (!currentProject) {
        return resolvedPromise(make_ret(Err::NoProjectError));
    }

    muse::io::path_t filePath = currentProject->path();

    bool hasUnsavedChanges = projectAutoSaver()->projectHasUnsavedChanges(filePath);
    if (hasUnsavedChanges) {
        muse::io::path_t autoSavePath = projectAutoSaver()->projectAutoSavePath(filePath);
        fileSystem()->remove(autoSavePath);
    }

    return runIfNotBusy(BusyStatus::Opening, [this, filePath]() {
        return doOpenProject(filePath);
    });
}

Promise<bool> OpenProjectScenario::shouldRetryLoadAfterError(const Ret& ret, const muse::io::path_t& filepath)
{
    if (ret) {
        return resolvedPromise(true);
    }

    switch (static_cast<engraving::Err>(ret.code())) {
    case engraving::Err::FileTooOld:
    case engraving::Err::FileOld300Format:
        return askIfUserAgreesToOpenProjectWithIncompatibleVersion(ret.text());
    case engraving::Err::FileTooNew:
        warnFileTooNew(filepath);
        return resolvedPromise(configuration()->disableVersionChecking());
    case engraving::Err::FileCorrupted:
        return askIfUserAgreesToOpenCorruptedProject(io::filename(filepath).toString(), ret.text());
    case engraving::Err::FileCriticallyCorrupted:
        warnProjectCriticallyCorrupted(io::filename(filepath).toString(), ret.text());
        return resolvedPromise(false);
    default:
        warnProjectCannotBeOpened(ret, filepath);
        break;
    }

    return resolvedPromise(false);
}

Promise<bool> OpenProjectScenario::askIfUserAgreesToOpenProjectWithIncompatibleVersion(const std::string& errorText)
{
    IInteractive::ButtonData openAnywayBtn(IInteractive::Button::CustomButton, muse::trc("project", "Open anyway"), true /*accent*/);

    return interactive()->warning(errorText, IInteractive::Text(), {
        interactive()->buttonData(IInteractive::Button::Cancel),
        openAnywayBtn
    }, openAnywayBtn.btn)
           .then<bool>(this, [openAnywayBtn](const IInteractive::Result& res, auto resolve) {
        return resolve(res.isButton(openAnywayBtn.btn));
    });
}

void OpenProjectScenario::warnFileTooNew(const muse::io::path_t& filepath)
{
    interactive()->error(muse::qtrc("project", "Cannot read file %1").arg(io::toNativeSeparators(filepath).toQString()).toStdString(),
                         muse::mtrc("project", "This file was saved using a newer version of MuseScore Studio. "
                                               "Please visit <a href=\"%1\">MuseScore.org</a> to obtain the latest version.")
                         .arg(u"https://musescore.org").toStdString());
}

Promise<bool> OpenProjectScenario::askIfUserAgreesToOpenCorruptedProject(const String& projectName, const std::string& errorText)
{
    std::string title = muse::mtrc("project", "File “%1” is corrupted").arg(projectName).toStdString();
    IInteractive::Text text;
    text.text = muse::trc("project", "This file contains errors that could cause MuseScore Studio to malfunction.");
    text.detailedText = errorText;

    IInteractive::ButtonData openAnywayBtn(IInteractive::Button::CustomButton, muse::trc("project", "Open anyway"), true /*accent*/);

    return interactive()->warning(title, text, {
        interactive()->buttonData(IInteractive::Button::Cancel),
        openAnywayBtn
    }, openAnywayBtn.btn)
           .then<bool>(this, [openAnywayBtn](const IInteractive::Result& res, auto resolve) {
        return resolve(res.isButton(openAnywayBtn.btn));
    });
}

void OpenProjectScenario::warnProjectCriticallyCorrupted(const String& projectName, const std::string& errorText)
{
    std::string title = muse::mtrc("project", "File “%1” is corrupted and cannot be opened").arg(projectName).toStdString();
    IInteractive::Text text;
    text.text = muse::trc("project", "Get help for this issue on MuseScore.org.");
    text.detailedText = errorText;

    IInteractive::ButtonData getHelpBtn(IInteractive::Button::CustomButton, muse::trc("project", "Get help"), true /*accent*/);

    interactive()->error(title, text, {
        interactive()->buttonData(IInteractive::Button::Cancel),
        getHelpBtn
    }, getHelpBtn.btn).onResolve(this, [this, getHelpBtn](const IInteractive::Result& res) {
        if (res.isButton(getHelpBtn.btn)) {
            platformInteractive()->openUrl(configuration()->supportForumUrl());
        }
    });
}

void OpenProjectScenario::warnProjectCannotBeOpened(const Ret& ret, const muse::io::path_t& filepath)
{
    std::string title = muse::mtrc("project", "Cannot read file %1").arg(io::toNativeSeparators(filepath).toString()).toStdString();
    IInteractive::Text text;

    switch (ret.code()) {
    case int(engraving::Err::FileNotFound):
        text.text = muse::trc("project", "This file does not exist or cannot be accessed at the moment.");
        break;
    case int(engraving::Err::FileOpenError):
        text.text = muse::trc("project",
                              "This file could not be opened. Please make sure that MuseScore Studio has permission to read this file.");
        break;
    case int(engraving::Err::FileBadFormat):
        text.text = muse::trc("project", "This file is damaged or is not in a supported format.");

        //! NOTE An importer may tell what exactly is wrong with the file
        if (ret.text() != engraving::make_ret(engraving::Err::FileBadFormat).text()) {
            text.detailedText = ret.text();
        }
        break;
    default:
        if (!ret.text().empty()) {
            text.text = ret.text();
        } else {
            text.text = muse::trc("project", "An error occurred while reading this file.");
        }
    }

    interactive()->error(title, text);
}

async::Promise<io::path_t> OpenProjectScenario::selectScoreOpeningFile() const
{
    std::string allExt = "*.mscz *.mxl *.musicxml *.xml *.mid *.midi *.kar *.md *.mgu *.sgu *.cap *.capx "
                         "*.ove *.scw *.bmw *.bww *.gtp *.gp3 *.gp4 *.gp5 *.gpx *.gp *.ptb *.mei *.mnx *.json *.tef *.mscx *.mscs *.mscz~";

    std::vector<std::string> filter { muse::trc("project", "All supported files") + " (" + allExt + ")",
                                      muse::trc("project", "MuseScore files") + " (*.mscz)",
                                      muse::trc("project", "MusicXML files") + " (*.mxl *.musicxml *.xml)",
                                      muse::trc("project", "MIDI files") + " (*.mid *.midi *.kar)",
                                      muse::trc("project", "MNX files [experimental]") + " (*.mnx *.json)",
                                      muse::trc("project", "MuseData files") + " (*.md)",
                                      muse::trc("project", "Capella files") + " (*.cap *.capx)",
                                      muse::trc("project", "BB files [experimental]") + " (*.mgu *.sgu)",
                                      muse::trc("project", "Overture / Score Writer files [experimental]") + " (*.ove *.scw)",
                                      muse::trc("project", "Bagpipe Music Writer files [experimental]") + " (*.bmw *.bww)",
                                      muse::trc("project", "Guitar Pro files") + " (*.gtp *.gp3 *.gp4 *.gp5 *.gpx *.gp)",
                                      muse::trc("project", "Power Tab Editor files [experimental]") + " (*.ptb)",
                                      muse::trc("project", "MEI files") + " (*.mei)",
                                      muse::trc("project", "TablEdit files [experimental]") + " (*.tef)",
                                      muse::trc("project", "Uncompressed MuseScore folders [experimental]") + " (*.mscx)",
                                      muse::trc("project", "MuseScore developer files") + " (*.mscs)",
                                      muse::trc("project", "MuseScore backup files") + " (*.mscz~)" };

    muse::io::path_t defaultDir = configuration()->lastOpenedProjectsPath();

    if (defaultDir.empty()) {
        defaultDir = configuration()->userProjectsPath();
    }

    if (defaultDir.empty()) {
        defaultDir = configuration()->defaultUserProjectsPath();
    }

    return interactive()->selectOpeningFile(muse::trc("project", "Open"), defaultDir, filter);
}

Promise<RetVal<Val> > OpenProjectScenario::ensureAuthorization() const
{
    bool userAuthorized = museScoreComService()->authorization()->userAuthorized().val;

    if (userAuthorized) {
        return resolvedPromise(RetVal<Val>::make_ok(Val()));
    }

    const std::string dialogText = muse::trc("project/save", "Log in or create a free account on MuseScore.com to open this score.");

    UriQuery query("muse://cloud/requireauthorization");
    query.addParam("text", Val(dialogText));
    query.addParam("cloudCode", Val(muse::cloud::MUSESCORE_COM_CLOUD_CODE));
    query.addParam("publishingScore", Val(false));
    return openDialog(query);
}
