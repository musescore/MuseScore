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
#include "downloadfileservice.h"

#include <algorithm>
#include <cctype>
#include <regex>

#include <QBuffer>
#include <QUrl>
#include <QUuid>

#include "async/async.h"
#include "engraving/infrastructure/mscio.h"

#include "projecterrors.h"

#include "log.h"

using namespace mu::project;
using namespace muse;
using muse::async::Promise;

//! NOTE The downloaded file is kept in memory until it's complete. Not a limit of a format or a host,
//! but a guard against a server that never stops sending: real scores are far smaller
static constexpr int64_t MAX_OPEN_FILE_SIZE = 200 * 1024 * 1024;

static std::string percentDecoded(const std::string& str)
{
    std::string result;
    result.reserve(str.size());

    for (size_t i = 0; i < str.size(); ++i) {
        if (str[i] == '%' && i + 2 < str.size()
            && std::isxdigit(static_cast<unsigned char>(str[i + 1])) && std::isxdigit(static_cast<unsigned char>(str[i + 2]))) {
            result.push_back(static_cast<char>(std::stoi(str.substr(i + 1, 2), nullptr, 16)));
            i += 2;
        } else {
            result.push_back(str[i]);
        }
    }

    return result;
}

static std::string fileNameFromContentDisposition(const std::string& contentDisposition)
{
    //! NOTE RFC 6266: filename*=UTF-8''name takes precedence over filename="name".
    //! Only whole parameter names count, not e.g. x-filename
    static const std::regex extFileNameRe(R"((?:^|;)\s*filename\*\s*=\s*[^']*'[^']*'([^;\s]+))", std::regex::icase);
    //! NOTE A quoted name may hold quoted pairs, e.g. "My \"Best\" Song.mscz"
    static const std::regex quotedFileNameRe(R"re((?:^|;)\s*filename\s*=\s*"((?:[^"\\]|\\.)*)")re", std::regex::icase);
    static const std::regex quotedPairRe(R"(\\(.))");
    static const std::regex fileNameRe(R"((?:^|;)\s*filename\s*=\s*([^;\s]+))", std::regex::icase);

    std::string fileName;
    std::smatch m;

    if (std::regex_search(contentDisposition, m, extFileNameRe)) {
        fileName = percentDecoded(m.str(1));
    } else if (std::regex_search(contentDisposition, m, quotedFileNameRe)) {
        fileName = std::regex_replace(m.str(1), quotedPairRe, "$1");
    } else if (std::regex_search(contentDisposition, m, fileNameRe)) {
        fileName = m.str(1);
    }

    //! NOTE Only the name is used, never a path that comes from the server
    std::replace(fileName.begin(), fileName.end(), '\\', '/');
    return io::filename(fileName).toStdString();
}

Promise<Ret> DownloadFileService::validateUrl(const QUrl& fileUrl)
{
    if (fileUrl.isEmpty() || !fileUrl.isValid()) {
        LOGE() << "malformed open-file url";
        return async::make_promise<Ret>([](auto resolve) {
            return resolve(make_ret(Err::MalformedOpenFileUrl));
        });
    }

    return trustedHostsService()->isTrustedUrl(fileUrl.toString(QUrl::FullyEncoded).toStdString()).then<Ret>(this,
                                                                                                             [fileUrl](bool trusted,
                                                                                                                       auto resolve) {
        if (!trusted) {
            LOGE() << "untrusted open-file url, host: " << fileUrl.host();
            return resolve(make_ret(Err::UntrustedOpenFileUrl));
        }

        return resolve(make_ok());
    });
}

Progress DownloadFileService::downloadFile(const QUrl& fileUrl, const QString& token)
{
    Progress progress;
    progress.start();

    //! NOTE Deferred, so that the caller is subscribed to the progress before it may finish.
    //! The url is checked here as well, so that nothing can be downloaded from an untrusted host
    async::Async::call(this, [this, fileUrl, token, progress]() {
        validateUrl(fileUrl).onResolve(this, [this, fileUrl, token, progress](const Ret& ret) mutable {
            if (progress.isCanceled()) {
                return;
            }

            if (!ret) {
                progress.finish(ProgressResult::make_ret(ret));
                return;
            }

            startDownload(fileUrl, token, progress);
        });
    });

    return progress;
}

void DownloadFileService::startDownload(const QUrl& fileUrl, const QString& token, Progress progress)
{
    if (!m_networkManager) {
        m_networkManager = networkManagerCreator()->makeNetworkManager();
    }

    network::RequestHeaders headers = networkConfiguration()->defaultHeaders();
    if (!token.isEmpty()) {
        headers.rawHeaders["Authorization"] = "Bearer " + token.toUtf8();
    }

    //! NOTE The url is checked to be trusted, but a redirect could lead anywhere (and take the token with it)
    headers.attributes[QNetworkRequest::RedirectPolicyAttribute] = QNetworkRequest::ManualRedirectPolicy;

    auto buffer = std::make_shared<QBuffer>();
    RetVal<Progress> request = m_networkManager->get(fileUrl, buffer, headers);
    if (!request.ret) {
        LOGE() << request.ret.toString();
        progress.finish(ProgressResult::make_ret(make_ret(Err::OpenFileDownloadFailed)));
        return;
    }

    progress.canceled().onNotify(this, [request = request.val]() mutable {
        request.cancel();
    });

    auto tooLarge = std::make_shared<bool>(false);

    request.val.progressChanged().onReceive(this, [buffer, tooLarge, progress](int64_t current, int64_t total,
                                                                               const std::string& msg) mutable {
        if (*tooLarge) {
            return;
        }

        if (current > MAX_OPEN_FILE_SIZE || total > MAX_OPEN_FILE_SIZE) {
            //! NOTE The network manager aborts the request when it can't store the incoming data
            *tooLarge = true;
            buffer->close();
            return;
        }

        progress.progress(current, total, msg);
    });

    request.val.finished().onReceive(this, [this, fileUrl, buffer, tooLarge, progress](const ProgressResult& res) mutable {
        progress.canceled().disconnect(this);

        //! NOTE Canceling has already finished the progress
        if (progress.isCanceled()) {
            LOGI() << "the download was canceled by the user";
            return;
        }

        if (*tooLarge) {
            progress.finish(ProgressResult::make_ret(make_ret(Err::OpenFileTooLarge)));
            return;
        }

        const RetVal<io::path_t> path = saveDownloadedFile(fileUrl, res, buffer->data());
        progress.finish(path.ret ? ProgressResult::make_ok(Val(path.val)) : ProgressResult::make_ret(path.ret));
    });
}

RetVal<io::path_t> DownloadFileService::saveDownloadedFile(const QUrl& fileUrl, const ProgressResult& res, const QByteArray& data)
{
    const int status = res.ret.data<int>("status", -1);
    if (!res.ret || status != 200) {
        LOGE() << "failed to download file, status: " << status << ", " << res.ret.toString();

        Ret ret = make_ret(Err::OpenFileDownloadFailed);
        ret.setData("status", status);
        return RetVal<io::path_t>::make_ret(ret);
    }

    const QVariantMap responseHeaders = res.ret.data<QVariantMap>("headers", {});
    const std::string fileName = fileNameFromContentDisposition(responseHeaders.value("content-disposition").toString().toStdString());

    std::string suffix = io::suffix(fileName);
    if (suffix.empty()) {
        suffix = io::suffix(fileUrl.path());
    }

    if (suffix.empty() || !isFileSupported(suffix)) {
        LOGE() << "unsupported file format: " << suffix;
        return RetVal<io::path_t>::make_ret(make_ret(Err::OpenFileUnsupportedFormat));
    }

    //! NOTE The XXXXXX of the template is replaced with a unique id. The file is removed by the caller after opening
    QString path = configuration()->temporaryDownloadedFilePathTemplate(suffix).toQString();
    path.replace(path.lastIndexOf(u"XXXXXX"), 6, QUuid::createUuid().toString(QUuid::Id128));

    Ret ret = fileSystem()->writeFile(path, ByteArray::fromQByteArrayNoCopy(data));
    if (!ret) {
        LOGE() << "failed to save downloaded file: " << ret.toString();
        fileSystem()->remove(path);
        return RetVal<io::path_t>::make_ret(make_ret(Err::FileOpenError));
    }

    return RetVal<io::path_t>::make_ok(path);
}

bool DownloadFileService::isFileSupported(const std::string& suffix) const
{
    return engraving::isMuseScoreFile(suffix) || readers()->reader(suffix) != nullptr;
}
