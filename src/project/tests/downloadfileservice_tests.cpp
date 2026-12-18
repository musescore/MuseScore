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

#include <gmock/gmock.h>

#include <QIODevice>

#include "async/async.h"

#include "project/internal/downloadfileservice.h"
#include "project/projecterrors.h"

#include "global/tests/mocks/filesystemmock.h"
#include "network/networkerrors.h"
#include "network/tests/mocks/networkconfigurationmock.h"
#include "network/tests/mocks/networkmanagercreatormock.h"
#include "network/tests/mocks/networkmanagermock.h"
#include "network/tests/mocks/trustedhostsservicemock.h"

#include "mocks/notationreadermock.h"
#include "mocks/notationreadersregistermock.h"
#include "mocks/projectconfigurationmock.h"
#include "utils/promisetest.h"

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using namespace muse;
using namespace mu::project;

namespace mu::project {
class DownloadFileServiceTests : public PromiseTest
{
protected:
    void SetUp() override
    {
        m_service = std::make_shared<DownloadFileService>(modularity::globalCtx());

        m_configuration = std::make_shared<NiceMock<ProjectConfigurationMock> >();
        m_readers = std::make_shared<NiceMock<NotationReadersRegisterMock> >();
        m_fileSystem = std::make_shared<NiceMock<io::FileSystemMock> >();
        m_networkConfiguration = std::make_shared<NiceMock<network::NetworkConfigurationMock> >();
        m_networkManagerCreator = std::make_shared<NiceMock<network::NetworkManagerCreatorMock> >();
        m_networkManager = std::make_shared<NiceMock<network::NetworkManagerMock> >();
        m_trustedHostsService = std::make_shared<NiceMock<network::TrustedHostsServiceMock> >();

        m_service->configuration.set(m_configuration);
        m_service->readers.set(m_readers);
        m_service->fileSystem.set(m_fileSystem);
        m_service->networkConfiguration.set(m_networkConfiguration);
        m_service->networkManagerCreator.set(m_networkManagerCreator);
        m_service->trustedHostsService.set(m_trustedHostsService);

        // Only the test host is trusted
        ON_CALL(*m_trustedHostsService, isTrustedUrl(_)).WillByDefault([](const std::string& url) {
            return resolvedPromise(QUrl(QString::fromStdString(url)).host() == TRUSTED_HOST);
        });

        ON_CALL(*m_networkConfiguration, defaultHeaders(_)).WillByDefault([](const std::string&) {
            network::RequestHeaders headers;
            headers.knownHeaders[QNetworkRequest::UserAgentHeader] = "TestAgent";
            return headers;
        });

        // A download never finishes unless a test says otherwise (see givenFileDownloadFinishesWith)
        ON_CALL(*m_networkManagerCreator, makeNetworkManager()).WillByDefault(Return(m_networkManager));
        ON_CALL(*m_networkManager, get(_, _, _)).WillByDefault(Return(RetVal<Progress>::make_ok(Progress())));

        ON_CALL(*m_configuration, temporaryDownloadedFilePathTemplate(_))
        .WillByDefault([](const std::string& suffix) { return io::path_t("/data/downloadedFile_XXXXXX." + suffix); });
        ON_CALL(*m_fileSystem, writeFile(_, _)).WillByDefault(Return(make_ok()));

        for (const char* suffix : { "gp5", "gpx" }) {
            ON_CALL(*m_readers, reader(std::string(suffix)))
            .WillByDefault(Return(std::make_shared<NiceMock<NotationReaderMock> >()));
        }
    }

    void TearDown() override
    {
        // Let whatever the service queued after its result run, so that nothing outlives the mocks
        drainDeferredCalls();
    }

    static constexpr const char* TRUSTED_HOST = "files.example.com";
    static constexpr const char* FILE_URL = "https://files.example.com/scores/123/file";

    //! Downloads the file and hands back what its progress finished with: the path of the file or an error
    RetVal<io::path_t> downloadFile(const QString& fileUrl = FILE_URL)
    {
        return awaitFinished(m_service->downloadFile(QUrl(fileUrl), "tok"));
    }

    RetVal<io::path_t> awaitFinished(Progress progress)
    {
        auto results = std::make_shared<std::vector<ProgressResult> >();
        progress.finished().onReceive(this, [results](const ProgressResult& res) {
            results->push_back(res);
        });

        drainDeferredCalls();

        EXPECT_EQ(results->size(), 1) << "the progress should finish once";
        if (results->empty()) {
            return RetVal<io::path_t>::make_ret(Ret::Code::UnknownError);
        }

        const ProgressResult& res = results->front();
        return res.ret ? RetVal<io::path_t>::make_ok(res.val.toPath()) : RetVal<io::path_t>::make_ret(res.ret);
    }

    //! The file download reports back from a deferred call with the HTTP `status`,
    //! the Content-Disposition header and the body.
    void givenFileDownloadFinishesWith(int status, const QString& contentDisposition = QString(),
                                       const QByteArray& body = QByteArray("data"))
    {
        ON_CALL(*m_networkManager, get(_, _, _))
        .WillByDefault([status, contentDisposition, body](const QUrl&, network::IncomingDevicePtr device,
                                                          const network::RequestHeaders&) {
            Progress progress;
            async::Async::call(nullptr, [progress, device, status, contentDisposition, body]() mutable {
                device->open(QIODevice::WriteOnly);
                device->write(body);

                ProgressResult res;
                res.ret = status == 200 ? make_ok() : make_ret(Ret::Code::UnknownError);
                res.ret.setData("status", status);

                QVariantMap headers;
                if (!contentDisposition.isEmpty()) {
                    headers.insert("content-disposition", contentDisposition);
                }
                res.ret.setData("headers", headers);

                progress.finish(res);
            });
            return RetVal<Progress>::make_ok(progress);
        });
    }

    std::shared_ptr<DownloadFileService> m_service;

    std::shared_ptr<ProjectConfigurationMock> m_configuration;
    std::shared_ptr<NotationReadersRegisterMock> m_readers;
    std::shared_ptr<io::FileSystemMock> m_fileSystem;
    std::shared_ptr<network::NetworkConfigurationMock> m_networkConfiguration;
    std::shared_ptr<network::NetworkManagerCreatorMock> m_networkManagerCreator;
    std::shared_ptr<network::NetworkManagerMock> m_networkManager;
    std::shared_ptr<network::TrustedHostsServiceMock> m_trustedHostsService;
};

TEST_F(DownloadFileServiceTests, ValidateUrl_NoUrl_IsMalformed)
{
    //! [WHEN] Checking an empty url
    Ret ret = await(m_service->validateUrl(QUrl()));

    //! [THEN] It is malformed
    EXPECT_EQ(ret.code(), int(Err::MalformedOpenFileUrl));
}

TEST_F(DownloadFileServiceTests, ValidateUrl_UntrustedHost_IsRejected)
{
    //! [WHEN] Checking a url on a host that is not trusted
    Ret ret = await(m_service->validateUrl(QUrl("https://evil.example.com/file.gp5")));

    //! [THEN] It is rejected
    EXPECT_EQ(ret.code(), int(Err::UntrustedOpenFileUrl));
}

TEST_F(DownloadFileServiceTests, ValidateUrl_TrustedHost_IsAccepted)
{
    //! [WHEN] Checking a url on a trusted host
    Ret ret = await(m_service->validateUrl(QUrl(FILE_URL)));

    //! [THEN] It is accepted
    EXPECT_TRUE(ret);
}

TEST_F(DownloadFileServiceTests, DownloadFile_UntrustedHost_NothingIsRequested)
{
    //! [GIVEN] A file on a host that is not trusted...
    //! [THEN] Nothing is requested, so the token never leaves the app
    EXPECT_CALL(*m_networkManager, get(_, _, _)).Times(0);

    //! [WHEN] Downloading it
    RetVal<io::path_t> rv = downloadFile("https://evil.example.com/file.gp5");

    EXPECT_EQ(rv.ret.code(), int(Err::UntrustedOpenFileUrl));
}

TEST_F(DownloadFileServiceTests, DownloadFile_TrustedHost_IsRequestedWithTheTokenAndWithoutRedirects)
{
    //! [GIVEN] A file on a trusted host...
    //! [THEN] It is requested with the token, the app's user agent and no redirects followed
    auto expectedHeaders = ::testing::Truly([](const network::RequestHeaders& h) {
        return h.rawHeaders.value("Authorization") == "Bearer tok"
               && h.knownHeaders.value(QNetworkRequest::UserAgentHeader).toString() == "TestAgent"
               && h.attributes.contains(QNetworkRequest::RedirectPolicyAttribute)
               && h.attributes.value(QNetworkRequest::RedirectPolicyAttribute).toInt() == int(QNetworkRequest::ManualRedirectPolicy);
    });
    EXPECT_CALL(*m_networkManager, get(QUrl(FILE_URL), _, expectedHeaders)).Times(1);

    //! [WHEN] Downloading it, and letting it get as far as the request
    m_service->downloadFile(QUrl(FILE_URL), "tok");
    drainDeferredCalls();
}

TEST_F(DownloadFileServiceTests, DownloadFile_Downloaded_IsSavedToATemporaryFileOfItsFormat)
{
    //! [GIVEN] The server sends a Guitar Pro 5 file...
    givenFileDownloadFinishesWith(200, "attachment; filename=\"Song.gp5\"", "gp5 data");

    //! [THEN] Its content is saved to a temporary file of its format
    io::path_t savedPath;
    EXPECT_CALL(*m_configuration, temporaryDownloadedFilePathTemplate(std::string("gp5"))).Times(1);
    EXPECT_CALL(*m_fileSystem, writeFile(_, _)).WillOnce([&savedPath](const io::path_t& path, const ByteArray& data) {
        EXPECT_EQ(data, ByteArray("gp5 data"));
        savedPath = path;
        return make_ok();
    });

    //! [WHEN] Downloading it
    RetVal<io::path_t> rv = downloadFile();

    //! [THEN] The path of that file is handed back
    EXPECT_TRUE(rv.ret);
    EXPECT_EQ(rv.val, savedPath);
    EXPECT_EQ(io::suffix(rv.val), "gp5");

    //! [THEN] Named after the template, with a unique id in place of XXXXXX
    EXPECT_TRUE(rv.val.toStdString().starts_with("/data/downloadedFile_"));
    EXPECT_EQ(rv.val.toStdString().find("XXXXXX"), std::string::npos);
}

TEST_F(DownloadFileServiceTests, DownloadFile_DownloadedTwice_GetsTwoFiles)
{
    //! [GIVEN] The server sends a file...
    givenFileDownloadFinishesWith(200, "attachment; filename=\"Song.gp5\"");

    //! [WHEN] Downloading it twice
    RetVal<io::path_t> first = downloadFile();
    RetVal<io::path_t> second = downloadFile();

    //! [THEN] Each download gets a file of its own
    EXPECT_TRUE(first.ret);
    EXPECT_TRUE(second.ret);
    EXPECT_NE(first.val, second.val);
}

TEST_F(DownloadFileServiceTests, DownloadFile_NoFileName_TheFormatComesFromTheUrl)
{
    //! [GIVEN] The server does not name the file, but the url has an extension...
    givenFileDownloadFinishesWith(200);

    //! [THEN] The format comes from the url
    EXPECT_CALL(*m_configuration, temporaryDownloadedFilePathTemplate(std::string("gpx"))).Times(1);

    //! [WHEN] Downloading it
    RetVal<io::path_t> rv = downloadFile("https://files.example.com/scores/123/Song.GPX");

    EXPECT_TRUE(rv.ret);
}

TEST_F(DownloadFileServiceTests, DownloadFile_ExtendedFileName_GivesTheFormat)
{
    //! [GIVEN] A Content-Disposition with both forms of the file name...
    givenFileDownloadFinishesWith(200, "attachment; filename=\"fallback.txt\"; filename*=UTF-8''Song%20Name.gpx");

    //! [THEN] The extended form wins
    EXPECT_CALL(*m_configuration, temporaryDownloadedFilePathTemplate(std::string("gpx"))).Times(1);

    //! [WHEN] Downloading the file
    RetVal<io::path_t> rv = downloadFile();

    EXPECT_TRUE(rv.ret);
}

TEST_F(DownloadFileServiceTests, DownloadFile_ParameterWithFileNameInItsName_IsNotTakenForTheFileName)
{
    //! [GIVEN] A Content-Disposition with other parameters that end with "filename"...
    givenFileDownloadFinishesWith(200, "attachment; x-filename*=UTF-8''evil.exe; x-filename=\"evil.exe\"; filename=\"Song.gp5\"");

    //! [THEN] The format comes from the filename parameter itself
    EXPECT_CALL(*m_configuration, temporaryDownloadedFilePathTemplate(std::string("gp5"))).Times(1);

    //! [WHEN] Downloading the file
    RetVal<io::path_t> rv = downloadFile();

    EXPECT_TRUE(rv.ret);
}

TEST_F(DownloadFileServiceTests, DownloadFile_QuotedFileNameWithEscapedQuotes_GivesTheFormat)
{
    //! [GIVEN] A quoted file name with escaped quotes inside...
    givenFileDownloadFinishesWith(200, "attachment; filename=\"My \\\"Best\\\" Song.mscz\"");

    //! [THEN] The whole name is taken, so the format is known
    EXPECT_CALL(*m_configuration, temporaryDownloadedFilePathTemplate(std::string("mscz"))).Times(1);

    //! [WHEN] Downloading the file
    RetVal<io::path_t> rv = downloadFile();

    EXPECT_TRUE(rv.ret);
}

TEST_F(DownloadFileServiceTests, DownloadFile_UnsupportedFormat_NothingIsSaved)
{
    //! [GIVEN] The server sends a file no reader understands...
    givenFileDownloadFinishesWith(200, "attachment; filename=\"tool.exe\"");

    //! [THEN] Nothing is saved
    EXPECT_CALL(*m_fileSystem, writeFile(_, _)).Times(0);

    //! [WHEN] Downloading it
    RetVal<io::path_t> rv = downloadFile();

    EXPECT_EQ(rv.ret.code(), int(Err::OpenFileUnsupportedFormat));
}

TEST_F(DownloadFileServiceTests, DownloadFile_ServerError_KeepsTheStatus)
{
    //! [GIVEN] The token has expired...
    givenFileDownloadFinishesWith(410);

    //! [THEN] Nothing is saved
    EXPECT_CALL(*m_fileSystem, writeFile(_, _)).Times(0);

    //! [WHEN] Downloading the file
    RetVal<io::path_t> rv = downloadFile();

    //! [THEN] The caller learns the status, to tell the user what happened
    EXPECT_EQ(rv.ret.code(), int(Err::OpenFileDownloadFailed));
    EXPECT_EQ(rv.ret.data<int>("status", -1), 410);
}

TEST_F(DownloadFileServiceTests, DownloadFile_Redirect_IsNotFollowed)
{
    //! [GIVEN] The server answers with a redirect...
    givenFileDownloadFinishesWith(302);

    //! [THEN] Nothing is saved
    EXPECT_CALL(*m_fileSystem, writeFile(_, _)).Times(0);

    //! [WHEN] Downloading the file
    RetVal<io::path_t> rv = downloadFile();

    EXPECT_EQ(rv.ret.code(), int(Err::OpenFileDownloadFailed));
}

TEST_F(DownloadFileServiceTests, DownloadFile_TooLarge_IsStopped)
{
    //! [GIVEN] The server announces a file larger than the limit...
    auto device = std::make_shared<network::IncomingDevicePtr>();
    ON_CALL(*m_networkManager, get(_, _, _))
    .WillByDefault([device](const QUrl&, network::IncomingDevicePtr incoming, const network::RequestHeaders&) {
        *device = incoming;
        incoming->open(QIODevice::WriteOnly);

        Progress progress;
        async::Async::call(nullptr, [progress]() mutable {
            progress.progress(0, int64_t(300) * 1024 * 1024);

            //! NOTE The network manager aborts the request when it can't store the incoming data
            ProgressResult res;
            res.ret = make_ret(network::Err::Abort);
            progress.finish(res);
        });
        return RetVal<Progress>::make_ok(progress);
    });

    //! [THEN] Nothing is saved
    EXPECT_CALL(*m_fileSystem, writeFile(_, _)).Times(0);

    //! [WHEN] Downloading it
    RetVal<io::path_t> rv = downloadFile();

    //! [THEN] Nothing more is stored, and the caller learns why
    EXPECT_FALSE((*device)->isOpen());
    EXPECT_EQ(rv.ret.code(), int(Err::OpenFileTooLarge));
}

TEST_F(DownloadFileServiceTests, DownloadFile_Downloading_ReportsTheProgressAndFinishesIt)
{
    //! [GIVEN] The download goes half way, and then completes...
    ON_CALL(*m_networkManager, get(_, _, _))
    .WillByDefault([](const QUrl&, network::IncomingDevicePtr device, const network::RequestHeaders&) {
        Progress progress;
        async::Async::call(nullptr, [progress, device]() mutable {
            device->open(QIODevice::WriteOnly);
            progress.progress(50, 100);
            device->write("data");

            ProgressResult res;
            res.ret = make_ok();
            res.ret.setData("status", 200);
            res.ret.setData("headers", QVariantMap { { "content-disposition", "attachment; filename=\"song.gp5\"" } });
            progress.finish(res);
        });
        return RetVal<Progress>::make_ok(progress);
    });

    //! [WHEN] Downloading the file
    Progress progress = m_service->downloadFile(QUrl(FILE_URL), "tok");

    std::vector<std::pair<int64_t, int64_t> > reported;
    progress.progressChanged().onReceive(this, [&reported](int64_t current, int64_t total, const std::string&) {
        reported.emplace_back(current, total);
    });

    RetVal<io::path_t> rv = awaitFinished(progress);

    //! [THEN] The progress shows how much is downloaded, and finishes with the file
    EXPECT_TRUE(rv.ret);
    EXPECT_EQ(reported, (std::vector<std::pair<int64_t, int64_t> > { { 50, 100 } }));
}

TEST_F(DownloadFileServiceTests, DownloadFile_CallerCancels_TheRequestIsCanceled)
{
    //! [GIVEN] A download that is under way...
    Progress requestProgress;
    ON_CALL(*m_networkManager, get(_, _, _)).WillByDefault(Return(RetVal<Progress>::make_ok(requestProgress)));

    //! [THEN] Nothing is saved
    EXPECT_CALL(*m_fileSystem, writeFile(_, _)).Times(0);

    Progress progress = m_service->downloadFile(QUrl(FILE_URL), "tok");
    drainDeferredCalls();

    auto results = std::make_shared<std::vector<ProgressResult> >();
    progress.finished().onReceive(this, [results](const ProgressResult& res) {
        results->push_back(res);
    });

    //! [WHEN] The user cancels it in the progress dialog
    progress.cancel();
    drainDeferredCalls();

    //! [THEN] The request is canceled too, and the progress is finished only by canceling it
    ASSERT_EQ(results->size(), 1);
    EXPECT_TRUE(requestProgress.isCanceled());
    EXPECT_EQ(results->front().ret.code(), int(Ret::Code::Cancel));
}
}
