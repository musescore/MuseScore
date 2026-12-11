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

#include <QDir>

#include "async/async.h"

#include "project/internal/openprojectscenario.h"
#include "project/projecterrors.h"
#include "project/types/projecturis.h"

#include "cloud/clouderrors.h"
#include "engraving/engravingerrors.h"
#include "cloud/tests/mocks/authorizationservicemock.h"
#include "cloud/tests/mocks/musescorecomservicemock.h"
#include "global/tests/mocks/filesystemmock.h"
#include "interactive/tests/mocks/interactivemock.h"
#include "multiwindows/tests/mocks/multiwindowsprovidermock.h"
#include "network/networkerrors.h"
#include "network/tests/mocks/networkconfigurationmock.h"
#include "network/tests/mocks/networkmanagercreatormock.h"
#include "network/tests/mocks/networkmanagermock.h"
#include "network/tests/mocks/trustedhostsservicemock.h"
#include "musesounds/tests/mocks/musesamplercheckstatusscenariomock.h"
#include "musesounds/tests/mocks/musesoundscheckupdatescenariomock.h"
#include "notation/tests/mocks/masternotationmock.h"
#include "notation/tests/mocks/notationmock.h"

#include "mocks/convertfiletoscorescenariomock.h"
#include "mocks/mscmetareadermock.h"
#include "mocks/notationprojectmock.h"
#include "mocks/notationreadermock.h"
#include "mocks/notationreadersregistermock.h"
#include "mocks/projectautosavermock.h"
#include "mocks/projectconfigurationmock.h"
#include "mocks/projectcreatormock.h"
#include "mocks/projectmigratormock.h"
#include "mocks/recentfilescontrollermock.h"
#include "mocks/projectsessionmock.h"
#include "utils/promisetest.h"

using ::testing::_;
using ::testing::Field;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

using namespace muse;
using namespace mu::project;

namespace mu::project {
class OpenProjectScenarioTests : public PromiseTest
{
protected:
    void SetUp() override
    {
        m_scenario = std::make_shared<OpenProjectScenario>(modularity::globalCtx());

        m_configuration = std::make_shared<NiceMock<ProjectConfigurationMock> >();
        m_fileSystem = std::make_shared<NiceMock<io::FileSystemMock> >();
        m_multiwindows = std::make_shared<NiceMock<mi::MultiWindowsProviderMock> >();
        m_museScoreComService = std::make_shared<NiceMock<cloud::MuseScoreComServiceMock> >();
        m_authorization = std::make_shared<NiceMock<cloud::AuthorizationServiceMock> >();
        m_projectCreator = std::make_shared<NiceMock<ProjectCreatorMock> >();
        m_readers = std::make_shared<NiceMock<NotationReadersRegisterMock> >();
        m_autoSaver = std::make_shared<NiceMock<ProjectAutoSaverMock> >();
        m_recentFiles = std::make_shared<NiceMock<RecentFilesControllerMock> >();
        m_interactive = std::make_shared<NiceMock<InteractiveMock> >();
        m_projectSession = std::make_shared<NiceMock<ProjectSessionMock> >();
        m_museSounds = std::make_shared<NiceMock<musesounds::MuseSoundsCheckUpdateScenarioMock> >();
        m_museSampler = std::make_shared<NiceMock<musesounds::MuseSamplerCheckStatusScenarioMock> >();
        m_mscMetaReader = std::make_shared<NiceMock<notation::MscMetaReaderMock> >();
        m_convertFileToScoreScenario = std::make_shared<NiceMock<ConvertFileToScoreScenarioMock> >();
        m_migrator = std::make_shared<NiceMock<ProjectMigratorMock> >();
        m_networkConfiguration = std::make_shared<NiceMock<network::NetworkConfigurationMock> >();
        m_networkManagerCreator = std::make_shared<NiceMock<network::NetworkManagerCreatorMock> >();
        m_networkManager = std::make_shared<NiceMock<network::NetworkManagerMock> >();
        m_trustedHostsService = std::make_shared<NiceMock<network::TrustedHostsServiceMock> >();

        m_scenario->configuration.set(m_configuration);
        m_scenario->fileSystem.set(m_fileSystem);
        m_scenario->multiwindowsProvider.set(m_multiwindows);
        m_scenario->museScoreComService.set(m_museScoreComService);
        m_scenario->projectCreator.set(m_projectCreator);
        m_scenario->readers.set(m_readers);
        m_scenario->projectAutoSaver.set(m_autoSaver);
        m_scenario->recentFilesController.set(m_recentFiles);
        m_scenario->interactive.set(m_interactive);
        m_scenario->projectSession.set(m_projectSession);
        m_scenario->museSoundsCheckUpdateScenario.set(m_museSounds);
        m_scenario->museSamplerCheckStatusScenario.set(m_museSampler);
        m_scenario->mscMetaReader.set(m_mscMetaReader);
        m_scenario->convertFileToScoreScenario.set(m_convertFileToScoreScenario);
        m_scenario->migrator.set(m_migrator);
        m_scenario->networkConfiguration.set(m_networkConfiguration);
        m_scenario->networkManagerCreator.set(m_networkManagerCreator);
        m_scenario->trustedHostsService.set(m_trustedHostsService);

        m_project = std::make_shared<NiceMock<NotationProjectMock> >();
        m_masterNotation = std::make_shared<NiceMock<notation::MasterNotationMock> >();
        m_notation = std::make_shared<NiceMock<notation::NotationMock> >();

        ON_CALL(*m_project, masterNotation()).WillByDefault(Return(m_masterNotation));
        ON_CALL(*m_masterNotation, notation()).WillByDefault(Return(m_notation));
        ON_CALL(*m_museScoreComService, authorization()).WillByDefault(Return(m_authorization));

        // Nothing open, nothing in another window, and paths are taken at face value.
        ON_CALL(*m_projectSession, project()).WillByDefault(Return(nullptr));
        ON_CALL(*m_multiwindows, isProjectAlreadyOpened(_)).WillByDefault(Return(false));
        ON_CALL(*m_fileSystem, absoluteFilePath(_))
        .WillByDefault([](const io::path_t& p) { return p; });

        // An ordinary local score that loads successfully.
        ON_CALL(*m_configuration, isCloudProject(_)).WillByDefault(Return(false));
        ON_CALL(*m_projectCreator, newProject(_)).WillByDefault(Return(m_project));
        ON_CALL(*m_project, load(_, _, _)).WillByDefault(Return(make_ok()));
        ON_CALL(*m_project, cloudInfo()).WillByDefault(ReturnRef(m_cloudInfo));

        // The notation page is already up, so opening does not have to navigate.
        ON_CALL(*m_interactive, isOpened(::testing::An<const Uri&>()))
        .WillByDefault(Return(RetVal<bool>::make_ok(true)));

        // Dialogs answer immediately so that unstubbed paths do not abort the test.
        ON_CALL(*m_interactive, warning(_, _, _, _, _, _)).WillByDefault([] { return dialogResult(); });
        ON_CALL(*m_interactive, error(_, _, _, _, _, _)).WillByDefault([] { return dialogResult(); });
        ON_CALL(*m_interactive, info(_, _, _, _, _, _)).WillByDefault([] { return dialogResult(); });
        ON_CALL(*m_interactive, buttonData(_)).WillByDefault([](IInteractive::Button btn) {
            return IInteractive::ButtonData(btn, "");
        });
        ON_CALL(*m_interactive, open(_)).WillByDefault([] { return dialogAnswer(RetVal<Val>::make_ok(Val())); });

        // A logged-in account and a server that answers. The download hands back a progress that
        // never finishes, so the flow stops there unless a test says otherwise
        // (see givenDownloadFinishesWith).
        givenSignedIn();
        ON_CALL(*m_museScoreComService, downloadScoreInfo(::testing::An<int>()))
        .WillByDefault([] { return resolvedPromise(RetVal<cloud::ScoreInfo>::make_ok(cloud::ScoreInfo())); });
        ON_CALL(*m_authorization, accountInfo()).WillByDefault(ReturnRef(m_accountInfo));
        ON_CALL(*m_museScoreComService, downloadScore(_, _, _, _))
        .WillByDefault([](int, DevicePtr, const QString&, const QString&) {
            return std::make_shared<Progress>();
        });

        // Downloading writes a real file, so point it somewhere writable.
        m_downloadDir = io::path_t(QDir::tempPath().toStdString()) + "/musescore-open-tests";
        QDir().mkpath(m_downloadDir.toQString());
        ON_CALL(*m_configuration, cloudProjectPath(_))
        .WillByDefault([this](int id) { return m_downloadDir + "/" + std::to_string(id) + ".mscz"; });

        // Files from a link: only the test host is trusted, and a download never finishes
        // unless a test says otherwise (see givenFileDownloadFinishesWith).
        ON_CALL(*m_trustedHostsService, isTrustedUrl(_)).WillByDefault([](const std::string& url) {
            return resolvedPromise(QUrl(QString::fromStdString(url)).host() == TRUSTED_HOST);
        });
        ON_CALL(*m_networkConfiguration, defaultHeaders(_)).WillByDefault([](const std::string&) {
            network::RequestHeaders headers;
            headers.knownHeaders[QNetworkRequest::UserAgentHeader] = "TestAgent";
            return headers;
        });
        ON_CALL(*m_networkManagerCreator, makeNetworkManager()).WillByDefault(Return(m_networkManager));
        ON_CALL(*m_networkManager, get(_, _, _)).WillByDefault(Return(RetVal<Progress>::make_ok(Progress())));
        ON_CALL(*m_configuration, temporaryDownloadedFilePathTemplate(_))
        .WillByDefault([this](const std::string& suffix) { return m_downloadDir + "/downloadedFile_XXXXXX." + suffix.c_str(); });
        ON_CALL(*m_fileSystem, writeFile(_, _)).WillByDefault(Return(make_ok()));
        ON_CALL(*m_readers, reader(std::string("gp5")))
        .WillByDefault(Return(std::make_shared<NiceMock<NotationReaderMock> >()));
        ON_CALL(*m_readers, reader(std::string("gpx")))
        .WillByDefault(Return(std::make_shared<NiceMock<NotationReaderMock> >()));
    }

    void TearDown() override
    {
        // Let whatever the flow queued after its result run, so that nothing outlives the mocks
        drainDeferredCalls();

        release(m_projectSession);
        release(m_project);
        release(m_masterNotation);
        release(m_notation);
    }

    async::Promise<Ret> startOpenProject(const ProjectFile& file)
    {
        return m_scenario->openProject(file);
    }

    async::Promise<Ret> startOpenProject(const io::path_t& path, const QString& displayNameOverride = QString())
    {
        return m_scenario->openProject(path, displayNameOverride);
    }

    Ret openProject(const ProjectFile& file)
    {
        return await(startOpenProject(file));
    }

    Ret openProject(const io::path_t& path, const QString& displayNameOverride = QString())
    {
        return await(startOpenProject(path, displayNameOverride));
    }

    Ret openProject(const rcommand::Params& params)
    {
        return await(m_scenario->openProject(params));
    }

    async::Promise<Ret> startDownloadAndOpenCloudProject(int scoreId, const QString& hash = QString(),
                                                         const QString& secret = QString(), bool isOwner = true)
    {
        return m_scenario->downloadAndOpenCloudProject(scoreId, hash, secret, isOwner);
    }

    Ret downloadAndOpenCloudProject(int scoreId, const QString& hash = QString(), const QString& secret = QString(),
                                    bool isOwner = true)
    {
        return await(startDownloadAndOpenCloudProject(scoreId, hash, secret, isOwner));
    }

    static ::testing::Matcher<const UriQuery&> IsLoginDialog()
    {
        return ::testing::Truly([](const UriQuery& q) {
            return q.uri().toString() == "muse://cloud/requireauthorization";
        });
    }

    //! The account is signed in, so nothing is asked.
    void givenSignedIn()
    {
        ValCh<bool> authorized;
        authorized.val = true;
        ON_CALL(*m_authorization, userAuthorized()).WillByDefault(Return(authorized));
    }

    //! The account is signed out, and the login dialog answers with `answer`.
    void givenLoginDialogAnswers(const RetVal<Val>& answer)
    {
        ValCh<bool> authorized;
        authorized.val = false;
        ON_CALL(*m_authorization, userAuthorized()).WillByDefault(Return(authorized));
        ON_CALL(*m_interactive, open(IsLoginDialog())).WillByDefault([answer] { return dialogAnswer(answer); });
    }

    //! The download reports back with `ret` from a deferred call, after the caller has subscribed.
    void givenDownloadFinishesWith(const Ret& ret)
    {
        ON_CALL(*m_museScoreComService, downloadScore(_, _, _, _))
        .WillByDefault([ret](int, DevicePtr, const QString&, const QString&) {
            auto progress = std::make_shared<Progress>();
            async::Async::call(nullptr, [progress, ret]() {
                ProgressResult res;
                res.ret = ret;
                progress->finish(res);
            });
            return progress;
        });
    }

    static constexpr const char* TRUSTED_HOST = "files.example.com";
    static constexpr const char* FILE_URL = "https://files.example.com/scores/123/file";

    //! An open-file deep link to fileUrl
    static QUrl openFileLink(const QString& fileUrl = FILE_URL, const QString& token = "tok")
    {
        return QUrl(QStringLiteral("musescore://open-file?url=") + QUrl::toPercentEncoding(fileUrl)
                    + "&token=" + token + "&source=example&utm_source=example");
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

    std::shared_ptr<OpenProjectScenario> m_scenario;

    std::shared_ptr<ProjectConfigurationMock> m_configuration;
    std::shared_ptr<io::FileSystemMock> m_fileSystem;
    std::shared_ptr<mi::MultiWindowsProviderMock> m_multiwindows;
    std::shared_ptr<cloud::MuseScoreComServiceMock> m_museScoreComService;
    std::shared_ptr<cloud::AuthorizationServiceMock> m_authorization;
    std::shared_ptr<ProjectCreatorMock> m_projectCreator;
    std::shared_ptr<NotationReadersRegisterMock> m_readers;
    std::shared_ptr<ProjectAutoSaverMock> m_autoSaver;
    std::shared_ptr<RecentFilesControllerMock> m_recentFiles;
    std::shared_ptr<InteractiveMock> m_interactive;
    std::shared_ptr<ProjectSessionMock> m_projectSession;
    std::shared_ptr<musesounds::MuseSoundsCheckUpdateScenarioMock> m_museSounds;
    std::shared_ptr<musesounds::MuseSamplerCheckStatusScenarioMock> m_museSampler;
    std::shared_ptr<notation::MscMetaReaderMock> m_mscMetaReader;
    std::shared_ptr<ConvertFileToScoreScenarioMock> m_convertFileToScoreScenario;
    std::shared_ptr<ProjectMigratorMock> m_migrator;
    std::shared_ptr<network::NetworkConfigurationMock> m_networkConfiguration;
    std::shared_ptr<network::NetworkManagerCreatorMock> m_networkManagerCreator;
    std::shared_ptr<network::NetworkManagerMock> m_networkManager;
    std::shared_ptr<network::TrustedHostsServiceMock> m_trustedHostsService;

    std::shared_ptr<NotationProjectMock> m_project;
    std::shared_ptr<notation::MasterNotationMock> m_masterNotation;
    std::shared_ptr<notation::NotationMock> m_notation;

    CloudProjectInfo m_cloudInfo;
    cloud::AccountInfo m_accountInfo;
    io::path_t m_downloadDir;
};

// ─── Which kind of thing are we being asked to open ──────────────────────────

TEST_F(OpenProjectScenarioTests, OpenProject_LocalFileUrl_OpensThatFile)
{
    //! [GIVEN] A local file...
    ProjectFile file(QUrl::fromLocalFile("/score.mscz"));

    //! [THEN] It is loaded and becomes the current score
    EXPECT_CALL(*m_project, load(io::path_t("/score.mscz"), _, _)).Times(1);
    EXPECT_CALL(*m_projectSession, setProject(_)).Times(1);

    //! [WHEN] Opening it...
    Ret ret = openProject(file);

    EXPECT_TRUE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenProject_MuseScoreUrlThatIsNotAScore_IsRejected)
{
    //! [GIVEN] A musescore:// url that does not point at a score...
    ProjectFile file(QUrl("musescore://something-else/42"));

    //! [THEN] Nothing is loaded
    EXPECT_CALL(*m_project, load(_, _, _)).Times(0);

    //! [WHEN] Opening it...
    Ret ret = openProject(file);

    //! [THEN] It is refused as an unsupported address
    EXPECT_EQ(ret.code(), int(Err::UnsupportedUrl));
}

TEST_F(OpenProjectScenarioTests, OpenProject_ForeignUrl_IsRejected)
{
    //! [GIVEN] A url that is neither a local file nor a musescore:// link...
    ProjectFile file(QUrl("foreign-url"));

    //! [THEN] Nothing is loaded
    EXPECT_CALL(*m_project, load(_, _, _)).Times(0);

    //! [WHEN] Opening it...
    Ret ret = openProject(file);

    EXPECT_EQ(ret.code(), int(Err::UnsupportedUrl));
}

TEST_F(OpenProjectScenarioTests, OpenProject_NothingGiven_AsksTheUserForAFile)
{
    //! [GIVEN] No file named, and a user who picks one...
    const io::path_t picked = "dir/picked.mscz";
    ON_CALL(*m_interactive, selectOpeningFile(_, _, _))
    .WillByDefault([picked](const std::string&, const io::path_t&, const std::vector<std::string>&) {
        return async::make_promise<io::path_t>([picked](auto resolve, auto) { return resolve(picked); });
    });

    //! [THEN] The chosen file is opened, and its folder is remembered for next time
    EXPECT_CALL(*m_configuration, setLastOpenedProjectsPath(io::path_t("dir"))).Times(1);
    EXPECT_CALL(*m_project, load(picked, _, _)).Times(1);

    //! [WHEN] Opening without naming a file...
    Ret ret = openProject(ProjectFile());

    EXPECT_TRUE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenProject_FileDialogCancelled_OpensNothing)
{
    //! [GIVEN] No file named, and a user who dismisses the dialog...
    ON_CALL(*m_interactive, selectOpeningFile(_, _, _))
    .WillByDefault([](const std::string&, const io::path_t&, const std::vector<std::string>&) {
        return async::make_promise<io::path_t>([](auto resolve, auto) { return resolve(io::path_t()); });
    });

    //! [THEN] Nothing is loaded and nothing is remembered
    EXPECT_CALL(*m_configuration, setLastOpenedProjectsPath(_)).Times(0);
    EXPECT_CALL(*m_project, load(_, _, _)).Times(0);

    //! [WHEN] Opening without naming a file...
    Ret ret = openProject(ProjectFile());

    //! [THEN] ...and the flow says it was the user's choice
    EXPECT_EQ(ret.code(), int(Ret::Code::Cancel));
}

// ─── Deciding where the score should be opened ───────────────────────────────

TEST_F(OpenProjectScenarioTests, OpenProject_AlreadyOpenHere_JustShowsIt)
{
    //! [GIVEN] The very score that is already open in this window...
    ON_CALL(*m_projectSession, project()).WillByDefault(Return(m_project));
    ON_CALL(*m_project, path()).WillByDefault(Return(io::path_t("score.mscz")));

    //! [THEN] It is not loaded again and no second window is opened
    EXPECT_CALL(*m_project, load(_, _, _)).Times(0);
    EXPECT_CALL(*m_multiwindows, openNewWindow(_)).Times(0);

    //! [WHEN] Opening it again...
    Ret ret = openProject("score.mscz");

    EXPECT_TRUE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenProject_AlreadyOpenElsewhere_RaisesThatWindow)
{
    //! [GIVEN] A score already open in another window...
    ON_CALL(*m_multiwindows, isProjectAlreadyOpened(_)).WillByDefault(Return(true));

    //! [THEN] That window is brought forward instead of loading a second copy
    EXPECT_CALL(*m_multiwindows, activateWindowWithProject(io::path_t("score.mscz"))).Times(1);
    EXPECT_CALL(*m_project, load(_, _, _)).Times(0);

    //! [WHEN] Opening it...
    Ret ret = openProject("score.mscz");

    EXPECT_TRUE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenProject_ThisWindowIsTaken_OpensANewWindow)
{
    //! [GIVEN] A different score already open in this window...
    ON_CALL(*m_projectSession, project()).WillByDefault(Return(m_project));
    ON_CALL(*m_project, path()).WillByDefault(Return(io::path_t("other.mscz")));

    //! [THEN] The new score gets a window of its own, and this one is left alone
    EXPECT_CALL(*m_multiwindows, openNewWindow(QStringList { "score.mscz" })).Times(1);
    EXPECT_CALL(*m_projectSession, setProject(_)).Times(0);

    //! [WHEN] Opening it...
    Ret ret = openProject("score.mscz");

    EXPECT_TRUE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenProject_NewWindowWithDisplayName_PassesTheNameAlong)
{
    //! [GIVEN] A different score already open in this window...
    ON_CALL(*m_projectSession, project()).WillByDefault(Return(m_project));
    ON_CALL(*m_project, path()).WillByDefault(Return(io::path_t("other.mscz")));

    //! [THEN] The display name travels to the new window, so the title is not lost
    const QStringList expected { "score.mscz", "--score-display-name-override", "Cloud title" };
    EXPECT_CALL(*m_multiwindows, openNewWindow(expected)).Times(1);

    //! [WHEN] Opening it with a display name...
    openProject("score.mscz", "Cloud title");
}

TEST_F(OpenProjectScenarioTests, OpenProject_EmptyPath_IsRefused)
{
    //! [GIVEN] A path that resolves to nothing...
    ON_CALL(*m_fileSystem, absoluteFilePath(_)).WillByDefault(Return(io::path_t()));

    //! [THEN] Nothing is loaded
    EXPECT_CALL(*m_project, load(_, _, _)).Times(0);

    //! [WHEN] Opening it...
    Ret ret = openProject("score.mscz");

    EXPECT_FALSE(ret);
}

// ─── Which page a score opens on ─────────────────────────────────────────────

TEST_F(OpenProjectScenarioTests, ResolveNotationPageUri_NoCurrentProject_IsTheNotationPage)
{
    //! [GIVEN] No project is current...
    ON_CALL(*m_projectSession, project()).WillByDefault(Return(nullptr));

    //! [WHEN] Resolving which page to show...
    //! [THEN] It is the ordinary notation page
    EXPECT_EQ(m_scenario->resolveNotationPageUri(), Uri("musescore://notation"));
}

TEST_F(OpenProjectScenarioTests, ResolveNotationPageUri_NotACloudScore_IsTheNotationPage)
{
    //! [GIVEN] A local score with no cloud info...
    ON_CALL(*m_projectSession, project()).WillByDefault(Return(m_project));

    //! [WHEN] Resolving which page to show...
    //! [THEN] It is the ordinary notation page
    EXPECT_EQ(m_scenario->resolveNotationPageUri(), Uri("musescore://notation"));
}

TEST_F(OpenProjectScenarioTests, ResolveNotationPageUri_CloudScoreNotAwaitingReview_IsTheNotationPage)
{
    //! [GIVEN] A cloud score that is not a conversion awaiting review...
    ON_CALL(*m_projectSession, project()).WillByDefault(Return(m_project));
    m_cloudInfo.sourceUrl = QUrl("https://musescore.com/score/42");
    ON_CALL(*m_convertFileToScoreScenario, isAwaitingReview(42)).WillByDefault(Return(false));

    //! [WHEN] Resolving which page to show...
    //! [THEN] It is the ordinary notation page
    EXPECT_EQ(m_scenario->resolveNotationPageUri(), Uri("musescore://notation"));
}

TEST_F(OpenProjectScenarioTests, ResolveNotationPageUri_CloudScoreAwaitingReview_IsTheReviewPage)
{
    //! [GIVEN] A converted cloud score still awaiting a quality review...
    ON_CALL(*m_projectSession, project()).WillByDefault(Return(m_project));
    m_cloudInfo.sourceUrl = QUrl("https://musescore.com/score/42");
    ON_CALL(*m_convertFileToScoreScenario, isAwaitingReview(42)).WillByDefault(Return(true));

    //! [WHEN] Resolving which page to show...
    //! [THEN] It is the review page
    EXPECT_EQ(m_scenario->resolveNotationPageUri(), Uri("musescore://notation/review"));
}

// ─── Cloud scores ────────────────────────────────────────────────────────────

TEST_F(OpenProjectScenarioTests, OpenProject_CloudScoreAndCloudReachable_DownloadsTheLatestVersion)
{
    //! [GIVEN] A cloud score and a reachable cloud...
    ON_CALL(*m_configuration, isCloudProject(_)).WillByDefault(Return(true));
    ON_CALL(*m_configuration, isLegacyCloudProject(_)).WillByDefault(Return(false));
    ON_CALL(*m_configuration, cloudScoreIdFromPath(_)).WillByDefault(Return(42));
    ON_CALL(*m_authorization, checkCloudIsAvailable()).WillByDefault([] { return resolvedPromise(make_ok()); });

    //! [THEN] The freshest version is fetched rather than the local copy being loaded
    EXPECT_CALL(*m_museScoreComService, downloadScoreInfo(::testing::An<int>())).Times(1);
    EXPECT_CALL(*m_project, load(_, _, _)).Times(0);

    //! [WHEN] Opening it, and letting it get as far as the download...
    startOpenProject(io::path_t("cloud-42.mscz"));
    drainDeferredCalls();
}

TEST_F(OpenProjectScenarioTests, OpenProject_CloudScoreOffline_OpensTheLocalCopy)
{
    //! [GIVEN] A cloud score, an unreachable cloud, but the file is on disk...
    ON_CALL(*m_configuration, isCloudProject(_)).WillByDefault(Return(true));
    ON_CALL(*m_configuration, isLegacyCloudProject(_)).WillByDefault(Return(false));
    ON_CALL(*m_authorization, checkCloudIsAvailable()).WillByDefault([] { return resolvedPromise(make_ret(Ret::Code::InternalError)); });
    ON_CALL(*m_fileSystem, exists(_)).WillByDefault(Return(true));

    //! [THEN] The local copy is opened so the user can keep working offline
    EXPECT_CALL(*m_project, load(io::path_t("cloud-42.mscz"), _, _)).Times(1);
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(0);

    //! [WHEN] Opening it...
    openProject("cloud-42.mscz");
}

TEST_F(OpenProjectScenarioTests, OpenProject_CloudScoreOfflineAndNotOnDisk_ReportsTheNetwork)
{
    //! [GIVEN] A cloud score, an unreachable cloud, and no local copy...
    ON_CALL(*m_configuration, isCloudProject(_)).WillByDefault(Return(true));
    ON_CALL(*m_configuration, isLegacyCloudProject(_)).WillByDefault(Return(false));
    ON_CALL(*m_authorization, checkCloudIsAvailable()).WillByDefault([] { return resolvedPromise(make_ret(Ret::Code::InternalError)); });
    ON_CALL(*m_fileSystem, exists(_)).WillByDefault(Return(false));

    //! [THEN] There is nothing to open, and the user is told why
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(1);
    EXPECT_CALL(*m_project, load(_, _, _)).Times(0);

    //! [WHEN] Opening it...
    Ret ret = openProject("cloud-42.mscz");

    EXPECT_EQ(ret.code(), int(cloud::Err::NetworkError));
}

TEST_F(OpenProjectScenarioTests, OpenProject_LegacyCloudScore_IsOpenedAsAnOrdinaryFile)
{
    //! [GIVEN] A score from the old cloud layout...
    ON_CALL(*m_configuration, isCloudProject(_)).WillByDefault(Return(true));
    ON_CALL(*m_configuration, isLegacyCloudProject(_)).WillByDefault(Return(true));

    //! [THEN] It is loaded straight from disk, without consulting the cloud at all
    EXPECT_CALL(*m_authorization, checkCloudIsAvailable()).Times(0);
    EXPECT_CALL(*m_project, load(io::path_t("legacy.mscz"), _, _)).Times(1);

    //! [WHEN] Opening it...
    openProject("legacy.mscz");
}

// ─── One open at a time ──────────────────────────────────────────────────────

TEST_F(OpenProjectScenarioTests, OpenProject_AlreadyOpening_RefusesToStartAgain)
{
    //! [GIVEN] An open whose path resolution re-enters the open, the way a nested event loop does
    bool reentered = false;
    Ret nested = make_ret(Ret::Code::UnknownError);
    ON_CALL(*m_fileSystem, absoluteFilePath(_))
    .WillByDefault([this, &reentered, &nested](const io::path_t& p) {
        if (!reentered) {
            reentered = true;
            startOpenProject(io::path_t("other.mscz")).onResolve(this, [&nested](const Ret& ret) {
                nested = ret;
            });
        }
        return p;
    });

    //! [WHEN] Opening a score...
    openProject("score.mscz");
    drainDeferredCalls();

    //! [THEN] The re-entrant call really happened...
    ASSERT_TRUE(reentered);

    //! [THEN] ...and was refused
    EXPECT_EQ(nested.code(), int(Ret::Code::Busy));
}

// ─── Opening from a command ──────────────────────────────────────────────────

TEST_F(OpenProjectScenarioTests, OpenProject_FromCommandParams_UsesUrlAndDisplayName)
{
    //! [GIVEN] An "open" command carrying a file url and a display name...
    ON_CALL(*m_projectSession, project()).WillByDefault(Return(m_project));
    ON_CALL(*m_project, path()).WillByDefault(Return(io::path_t("other.mscz")));

    rcommand::Params params;
    params["url"] = Val(QUrl::fromLocalFile("/score.mscz").toString().toStdString());
    params["display_name"] = Val("Cloud title");

    //! [THEN] Both reach the new window
    const QStringList expected { "/score.mscz", "--score-display-name-override", "Cloud title" };
    EXPECT_CALL(*m_multiwindows, openNewWindow(expected)).Times(1);

    //! [WHEN] Handling the command...
    openProject(params);
}
// ─── Downloading a cloud score ───────────────────────────────────────────────

TEST_F(OpenProjectScenarioTests, DownloadCloudScore_NoScoreId_ReportsInsteadOfDownloading)
{
    //! [GIVEN] A cloud score whose id never made it to the server...
    //! [THEN] The user is told, and nothing is fetched
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(1);
    EXPECT_CALL(*m_museScoreComService, downloadScore(_, _, _, _)).Times(0);

    //! [WHEN] Opening it...
    Ret ret = downloadAndOpenCloudProject(0);

    //! [THEN] ...and the score is reported as one that cannot be identified
    EXPECT_EQ(ret.code(), int(Err::InvalidCloudScoreId));
}

TEST_F(OpenProjectScenarioTests, DownloadCloudScore_NotLoggedIn_FetchesNothing)
{
    //! [GIVEN] A signed-out user who dismisses the login dialog...
    givenLoginDialogAnswers(RetVal<Val>(make_ret(Ret::Code::Cancel)));

    //! [THEN] Nothing is fetched
    EXPECT_CALL(*m_museScoreComService, downloadScore(_, _, _, _)).Times(0);

    //! [WHEN] Opening it...
    downloadAndOpenCloudProject(42);
}

TEST_F(OpenProjectScenarioTests, DownloadCloudScore_ScoreInfoUnavailable_ReportsIt)
{
    //! [GIVEN] A server that will not say anything about the score...
    ON_CALL(*m_museScoreComService, downloadScoreInfo(::testing::An<int>()))
    .WillByDefault([] { return resolvedPromise(RetVal<cloud::ScoreInfo>(make_ret(Ret::Code::InternalError))); });

    //! [THEN] The user is told, and nothing is fetched
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(1);
    EXPECT_CALL(*m_museScoreComService, downloadScore(_, _, _, _)).Times(0);

    //! [WHEN] Opening it...
    downloadAndOpenCloudProject(42);
}

TEST_F(OpenProjectScenarioTests, DownloadCloudScore_LocalCopyIsUpToDate_SkipsTheDownload)
{
    //! [GIVEN] A local copy at the same revision as the server's...
    cloud::ScoreInfo remote;
    remote.revisionId = 7;
    remote.title = "Symphony";
    ON_CALL(*m_museScoreComService, downloadScoreInfo(::testing::An<int>()))
    .WillByDefault([remote] { return resolvedPromise(RetVal<cloud::ScoreInfo>::make_ok(remote)); });

    CloudProjectInfo local;
    local.revisionId = 7;
    ON_CALL(*m_mscMetaReader, readCloudProjectInfo(_))
    .WillByDefault(Return(RetVal<CloudProjectInfo>::make_ok(local)));

    //! [THEN] The copy on disk is opened as is, without going over the network again
    EXPECT_CALL(*m_museScoreComService, downloadScore(_, _, _, _)).Times(0);
    EXPECT_CALL(*m_projectSession, setProject(_)).Times(1);

    //! [WHEN] Opening it...
    downloadAndOpenCloudProject(42);
}

TEST_F(OpenProjectScenarioTests, DownloadCloudScore_LocalCopyIsStale_FetchesTheNewVersion)
{
    //! [GIVEN] A local copy older than the server's...
    cloud::ScoreInfo remote;
    remote.revisionId = 9;
    ON_CALL(*m_museScoreComService, downloadScoreInfo(::testing::An<int>()))
    .WillByDefault([remote] { return resolvedPromise(RetVal<cloud::ScoreInfo>::make_ok(remote)); });

    CloudProjectInfo local;
    local.revisionId = 7;
    ON_CALL(*m_mscMetaReader, readCloudProjectInfo(_))
    .WillByDefault(Return(RetVal<CloudProjectInfo>::make_ok(local)));

    //! [THEN] The newer version is fetched
    EXPECT_CALL(*m_museScoreComService, downloadScore(42, _, _, _)).Times(1);

    //! [WHEN] Opening it, and letting it get as far as the download...
    startDownloadAndOpenCloudProject(42);
    drainDeferredCalls();
}

TEST_F(OpenProjectScenarioTests, DownloadCloudScore_DownloadFails_ReportsAndOpensNothing)
{
    //! [GIVEN] A download that will fail...
    ON_CALL(*m_mscMetaReader, readCloudProjectInfo(_))
    .WillByDefault(Return(RetVal<CloudProjectInfo>(make_ret(Ret::Code::InternalError))));
    givenDownloadFinishesWith(make_ret(Ret::Code::InternalError));

    //! [THEN] The user is told, and no score becomes current
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(1);
    EXPECT_CALL(*m_projectSession, setProject(_)).Times(0);

    //! [WHEN] Opening it...
    Ret ret = downloadAndOpenCloudProject(42);

    EXPECT_FALSE(ret);
}

TEST_F(OpenProjectScenarioTests, DownloadCloudScore_DownloadSucceeds_OpensItWithItsCloudDetails)
{
    //! [GIVEN] A fresh download of a score the user owns...
    cloud::ScoreInfo remote;
    remote.revisionId = 9;
    remote.title = "Symphony";
    ON_CALL(*m_museScoreComService, downloadScoreInfo(::testing::An<int>()))
    .WillByDefault([remote] { return resolvedPromise(RetVal<cloud::ScoreInfo>::make_ok(remote)); });
    ON_CALL(*m_mscMetaReader, readCloudProjectInfo(_))
    .WillByDefault(Return(RetVal<CloudProjectInfo>(make_ret(Ret::Code::InternalError))));
    givenDownloadFinishesWith(make_ok());

    //! [THEN] The score opens carrying the details the server gave, and is remembered
    EXPECT_CALL(*m_project, setCloudInfo(::testing::Field(&CloudProjectInfo::revisionId, 9))).Times(1);
    EXPECT_CALL(*m_recentFiles, prependRecentFile(_)).Times(1);
    EXPECT_CALL(*m_projectSession, setProject(_)).Times(1);

    //! [WHEN] Opening it...
    Ret ret = downloadAndOpenCloudProject(42);

    EXPECT_TRUE(ret);
}

TEST_F(OpenProjectScenarioTests, DownloadCloudScore_SomeoneElsesScore_OpensAsAFreshUnsavedCopy)
{
    //! [GIVEN] A score belonging to another account...
    ON_CALL(*m_mscMetaReader, readCloudProjectInfo(_))
    .WillByDefault(Return(RetVal<CloudProjectInfo>(make_ret(Ret::Code::InternalError))));
    givenDownloadFinishesWith(make_ok());

    //! [THEN] It becomes an unsaved score of the user's own, and is not put in recent files
    EXPECT_CALL(*m_project, markAsNewlyCreated()).Times(1);
    EXPECT_CALL(*m_recentFiles, prependRecentFile(_)).Times(0);

    //! [WHEN] Opening it...
    downloadAndOpenCloudProject(42, QString(), QString(), false /*isOwner*/);
}

// ─── Opening a musescore.com link ────────────────────────────────────────────

TEST_F(OpenProjectScenarioTests, OpenScoreUrl_NotAScoreId_IsRejected)
{
    //! [GIVEN] An open-score link whose last segment is not a number...
    //! [WHEN] Following it...
    Ret ret = openProject(ProjectFile(QUrl("musescore://open-score/not-a-number")));

    //! [THEN] It is refused as malformed
    EXPECT_EQ(ret.code(), int(Err::MalformedOpenScoreUrl));
}

TEST_F(OpenProjectScenarioTests, OpenScoreUrl_OwnScoreAlreadyOpenElsewhere_RaisesThatWindow)
{
    //! [GIVEN] A link to the user's own score, already open in another window...
    cloud::ScoreInfo remote;
    remote.owner.id = 5;
    ON_CALL(*m_museScoreComService, downloadScoreInfo(::testing::An<int>()))
    .WillByDefault([remote] { return resolvedPromise(RetVal<cloud::ScoreInfo>::make_ok(remote)); });
    m_accountInfo.id = "5";
    ON_CALL(*m_multiwindows, isProjectAlreadyOpened(_)).WillByDefault(Return(true));

    //! [THEN] That window is raised instead of downloading a second copy
    EXPECT_CALL(*m_multiwindows, activateWindowWithProject(_)).Times(1);
    EXPECT_CALL(*m_museScoreComService, downloadScore(_, _, _, _)).Times(0);

    //! [WHEN] Following the link...
    Ret ret = openProject(ProjectFile(QUrl("musescore://open-score/42")));

    EXPECT_TRUE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenScoreUrl_WindowIsTaken_OpensANewWindowWithTheTitle)
{
    //! [GIVEN] A link to a score while this window already holds another...
    cloud::ScoreInfo remote;
    remote.title = "Cloud title";
    ON_CALL(*m_museScoreComService, downloadScoreInfo(::testing::An<int>()))
    .WillByDefault([remote] { return resolvedPromise(RetVal<cloud::ScoreInfo>::make_ok(remote)); });
    ON_CALL(*m_projectSession, project()).WillByDefault(Return(m_project));
    ON_CALL(*m_project, path()).WillByDefault(Return(io::path_t("other.mscz")));

    //! [THEN] The link and its title go to a new window
    const QStringList expected { "musescore://open-score/42", "--score-display-name-override", "Cloud title" };
    EXPECT_CALL(*m_multiwindows, openNewWindow(expected)).Times(1);

    //! [WHEN] Following the link...
    Ret ret = openProject(ProjectFile(QUrl("musescore://open-score/42")));

    EXPECT_TRUE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenScoreUrl_SharedLink_PassesHashAndSecretToTheDownload)
{
    //! [GIVEN] A shared link carrying its access parameters...
    ON_CALL(*m_mscMetaReader, readCloudProjectInfo(_))
    .WillByDefault(Return(RetVal<CloudProjectInfo>(make_ret(Ret::Code::InternalError))));

    //! [THEN] Both reach the download, otherwise a private score would be refused
    EXPECT_CALL(*m_museScoreComService, downloadScore(42, _, QString("abc"), QString("xyz"))).Times(1);

    //! [WHEN] Following the link, and letting it get as far as the download...
    startOpenProject(ProjectFile(QUrl("musescore://open-score/42?h=abc&secret=xyz")));
    drainDeferredCalls();
}

// ─── A file that will not load on the first try ──────────────────────────────

TEST_F(OpenProjectScenarioTests, OpenProject_FileFromAnOlderVersionAndUserAgrees_LoadsItForcibly)
{
    //! [GIVEN] A score saved by an older version, and a user who wants it opened anyway...
    ON_CALL(*m_project, load(_, _, _))
    .WillByDefault(Return(make_ret(engraving::Err::FileTooOld)));
    ON_CALL(*m_interactive, warning(_, _, _, _, _, _))
    .WillByDefault([] { return dialogResult(IInteractive::Button::CustomButton); });

    //! [THEN] It is read a second time, this time forcing the old format through
    EXPECT_CALL(*m_project, load(_, ::testing::Field(&OpenParams::forceMode, false), _)).Times(1);
    EXPECT_CALL(*m_project, load(_, ::testing::Field(&OpenParams::forceMode, true), _)).Times(1);

    //! [WHEN] Opening it...
    openProject("ancient.mscz");
}

TEST_F(OpenProjectScenarioTests, OpenProject_FileFromAnOlderVersionAndUserDeclines_GivesUp)
{
    //! [GIVEN] A score saved by an older version, and a user who cancels...
    ON_CALL(*m_project, load(_, _, _))
    .WillByDefault(Return(make_ret(engraving::Err::FileTooOld)));
    ON_CALL(*m_interactive, warning(_, _, _, _, _, _))
    .WillByDefault([] { return dialogResult(IInteractive::Button::Cancel); });

    //! [THEN] There is no second attempt, and no score becomes current
    EXPECT_CALL(*m_project, load(_, _, _)).Times(1);
    EXPECT_CALL(*m_projectSession, setProject(_)).Times(0);

    //! [WHEN] Opening it...
    Ret ret = openProject("ancient.mscz");

    EXPECT_FALSE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenProject_FileFromANewerVersion_RetriesOnlyIfCheckingIsOff)
{
    //! [GIVEN] A score saved by a newer version, with version checking switched off...
    ON_CALL(*m_project, load(_, _, _))
    .WillByDefault(Return(make_ret(engraving::Err::FileTooNew)));
    ON_CALL(*m_configuration, disableVersionChecking()).WillByDefault(Return(true));

    //! [THEN] The user is told, and the file is read again anyway
    EXPECT_CALL(*m_interactive, error(_, _, _, _, _, _)).Times(1);
    EXPECT_CALL(*m_project, load(_, ::testing::Field(&OpenParams::forceMode, false), _)).Times(1);
    EXPECT_CALL(*m_project, load(_, ::testing::Field(&OpenParams::forceMode, true), _)).Times(1);

    //! [WHEN] Opening it...
    openProject("future.mscz");
}

TEST_F(OpenProjectScenarioTests, OpenProject_FileFromANewerVersionAndCheckingIsOn_GivesUp)
{
    //! [GIVEN] A score saved by a newer version, with version checking left on...
    ON_CALL(*m_project, load(_, _, _))
    .WillByDefault(Return(make_ret(engraving::Err::FileTooNew)));
    ON_CALL(*m_configuration, disableVersionChecking()).WillByDefault(Return(false));

    //! [THEN] It is read once and abandoned
    EXPECT_CALL(*m_project, load(_, _, _)).Times(1);

    //! [WHEN] Opening it...
    openProject("future.mscz");
}

TEST_F(OpenProjectScenarioTests, OpenProject_CorruptedFileAndUserAgrees_LoadsItForcibly)
{
    //! [GIVEN] A corrupted score the user wants opened regardless...
    ON_CALL(*m_project, load(_, _, _))
    .WillByDefault(Return(make_ret(engraving::Err::FileCorrupted)));
    ON_CALL(*m_interactive, warning(_, _, _, _, _, _))
    .WillByDefault([] { return dialogResult(IInteractive::Button::CustomButton); });

    //! [THEN] It is read a second time, forcing past the damage
    EXPECT_CALL(*m_project, load(_, ::testing::Field(&OpenParams::forceMode, false), _)).Times(1);
    EXPECT_CALL(*m_project, load(_, ::testing::Field(&OpenParams::forceMode, true), _)).Times(1);

    //! [WHEN] Opening it...
    openProject("broken.mscz");
}

TEST_F(OpenProjectScenarioTests, OpenProject_CriticallyCorruptedFile_IsNeverRetried)
{
    //! [GIVEN] A score damaged beyond use...
    ON_CALL(*m_project, load(_, _, _))
    .WillByDefault(Return(make_ret(engraving::Err::FileCriticallyCorrupted)));

    //! [THEN] There is no second attempt, whatever the user answers
    EXPECT_CALL(*m_project, load(_, _, _)).Times(1);
    EXPECT_CALL(*m_projectSession, setProject(_)).Times(0);

    //! [WHEN] Opening it...
    Ret ret = openProject("ruined.mscz");

    EXPECT_FALSE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenProject_UnreadableFile_IsReportedAndNotRetried)
{
    //! [GIVEN] A file that cannot be read at all...
    ON_CALL(*m_project, load(_, _, _))
    .WillByDefault(Return(make_ret(engraving::Err::FileNotFound)));

    //! [THEN] The user is told once, and there is no second attempt
    EXPECT_CALL(*m_interactive, error(_, _, _, _, _, _)).Times(1);
    EXPECT_CALL(*m_project, load(_, _, _)).Times(1);

    //! [WHEN] Opening it...
    Ret ret = openProject("missing.mscz");

    EXPECT_FALSE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenProject_BadFormatWithDetails_ShowsThemAsDetails)
{
    //! [GIVEN] A file the importer cannot read, telling what exactly is wrong...
    ON_CALL(*m_project, load(_, _, _))
    .WillByDefault(Return(make_ret(engraving::Err::FileBadFormat, String(u"A is expected"))));

    //! [THEN] The user is told about it, and what is wrong is in the details
    EXPECT_CALL(*m_interactive, error(_, Field(&IInteractive::Text::detailedText, std::string("A is expected")), _, _, _, _))
    .Times(1);

    //! [WHEN] Opening it...
    Ret ret = openProject("broken.mid");

    EXPECT_FALSE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenProject_BadFormatWithoutDetails_ShowsNoDetails)
{
    //! [GIVEN] A file the importer cannot read, without telling why...
    ON_CALL(*m_project, load(_, _, _))
    .WillByDefault(Return(make_ret(engraving::Err::FileBadFormat)));

    //! [THEN] The user is told about it, without the details
    EXPECT_CALL(*m_interactive, error(_, Field(&IInteractive::Text::detailedText, std::string()), _, _, _, _))
    .Times(1);

    //! [WHEN] Opening it...
    Ret ret = openProject("broken.mid");

    EXPECT_FALSE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenProject_UserCancelledTheLoad_AsksNothingFurther)
{
    //! [GIVEN] A load the user cancelled from inside, for instance at a format prompt...
    ON_CALL(*m_project, load(_, _, _))
    .WillByDefault(Return(make_ret(Ret::Code::Cancel)));

    //! [THEN] Cancelling is not an error to report, and nothing is retried
    EXPECT_CALL(*m_interactive, error(_, _, _, _, _, _)).Times(0);
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(0);
    EXPECT_CALL(*m_project, load(_, _, _)).Times(1);

    //! [WHEN] Opening it...
    openProject("score.mscz");
}

// ─── Migrating a score from an older version ─────────────────────────────────

TEST_F(OpenProjectScenarioTests, OpenProject_FileToAskAboutMigration_AsksBeforeLoadingAndRemembersTheAnswer)
{
    //! [GIVEN] A score written by 3.6, about which the user is to be asked
    ProjectMeta meta;
    meta.mscVersion = 302;
    meta.musescoreVersion = "3.6.2";
    ON_CALL(*m_mscMetaReader, readMeta(_)).WillByDefault(Return(RetVal<ProjectMeta>::make_ok(meta)));
    ON_CALL(*m_migrator, migrationType(302)).WillByDefault(Return(MigrationType::Ver_3_6));

    ::testing::InSequence seq;

    //! [THEN] The dialog tells the version the file was written by, and the user answers
    EXPECT_CALL(*m_interactive, open(::testing::Matcher<const UriQuery&>(_)))
    .WillOnce([](const UriQuery& query) {
        EXPECT_EQ(query.uri(), MIGRATION_URI);
        EXPECT_EQ(query.param("appVersion").toString(), "3.6.2");

        return dialogAnswer(RetVal<Val>::make_ok(Val::fromQVariant(QVariantMap {
                { "isApplyMigration", true },
                { "isAskAgain", false },
                { "isApplyLeland", true },
                { "isApplyEdwin", false },
                { "isRemapPercussion", true },
            })));
    });

    //! [THEN] The answer is remembered for the migration, and only then the score is loaded
    EXPECT_CALL(*m_configuration, setMigrationOptions(MigrationType::Ver_3_6, _, _))
    .WillOnce([](MigrationType, const MigrationOptions& options, bool) {
        EXPECT_TRUE(options.isApplyMigration);
        EXPECT_FALSE(options.isAskAgain);
        EXPECT_FALSE(options.isApplyEdwin);
        EXPECT_TRUE(options.isValid());
    });
    EXPECT_CALL(*m_project, load(_, _, _)).WillOnce(Return(make_ok()));

    //! [WHEN] Opening it...
    Ret ret = openProject("score.mscz");

    EXPECT_TRUE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenProject_UserCancelsTheMigrationQuestion_LoadsNothing)
{
    //! [GIVEN] A score about which the user is to be asked, and a user who cancels
    ProjectMeta meta;
    meta.mscVersion = 302;
    ON_CALL(*m_mscMetaReader, readMeta(_)).WillByDefault(Return(RetVal<ProjectMeta>::make_ok(meta)));
    ON_CALL(*m_migrator, migrationType(_)).WillByDefault(Return(MigrationType::Ver_3_6));
    ON_CALL(*m_interactive, open(::testing::Matcher<const UriQuery&>(_)))
    .WillByDefault([] { return dialogAnswer(RetVal<Val>(make_ret(Ret::Code::Cancel))); });

    //! [THEN] Nothing is remembered, loaded or opened
    EXPECT_CALL(*m_configuration, setMigrationOptions(_, _, _)).Times(0);
    EXPECT_CALL(*m_project, load(_, _, _)).Times(0);
    EXPECT_CALL(*m_projectSession, setProject(_)).Times(0);

    //! [WHEN] Opening it...
    Ret ret = openProject("score.mscz");

    EXPECT_EQ(ret.code(), static_cast<int>(Ret::Code::Cancel));
}

TEST_F(OpenProjectScenarioTests, OpenProject_FileToAskAboutMigrationWithABrokenThumbnail_StillAsks)
{
    //! [GIVEN] A score written by 3.6, whose thumbnail cannot be decoded
    ProjectMeta meta;
    meta.mscVersion = 302;
    RetVal<ProjectMeta> rv;
    rv.ret = make_ret(Ret::Code::BadData);
    rv.val = meta;
    ON_CALL(*m_mscMetaReader, readMeta(_)).WillByDefault(Return(rv));
    ON_CALL(*m_migrator, migrationType(302)).WillByDefault(Return(MigrationType::Ver_3_6));

    //! [THEN] The user is still asked about the migration
    EXPECT_CALL(*m_interactive, open(::testing::Matcher<const UriQuery&>(_)))
    .WillOnce([] { return dialogAnswer(RetVal<Val>::make_ok(Val::fromQVariant(QVariantMap()))); });

    //! [WHEN] Opening it...
    openProject("score.mscz");
}

TEST_F(OpenProjectScenarioTests, OpenProject_UnreadableFile_AsksNothingAboutMigration)
{
    //! [GIVEN] A file whose version cannot be read
    ON_CALL(*m_mscMetaReader, readMeta(_)).WillByDefault(Return(RetVal<ProjectMeta>(make_ret(Ret::Code::InternalError))));

    //! [THEN] Nothing is asked, loading tells what is wrong with it
    EXPECT_CALL(*m_migrator, migrationType(_)).Times(0);
    EXPECT_CALL(*m_interactive, open(::testing::Matcher<const UriQuery&>(_))).Times(0);
    EXPECT_CALL(*m_project, load(_, _, _)).Times(1);

    //! [WHEN] Opening it...
    openProject("score.mscz");
}

TEST_F(OpenProjectScenarioTests, OpenProject_NothingToAskAboutMigration_JustLoads)
{
    //! [GIVEN] A score that needs no migration
    ProjectMeta meta;
    meta.mscVersion = 460;
    ON_CALL(*m_mscMetaReader, readMeta(_)).WillByDefault(Return(RetVal<ProjectMeta>::make_ok(meta)));
    ON_CALL(*m_migrator, migrationType(_)).WillByDefault(Return(MigrationType::Unknown));

    //! [THEN] No dialog, the score is loaded
    EXPECT_CALL(*m_interactive, open(::testing::Matcher<const UriQuery&>(_))).Times(0);
    EXPECT_CALL(*m_project, load(_, _, _)).Times(1);

    //! [WHEN] Opening it...
    openProject("score.mscz");
}

TEST_F(OpenProjectScenarioTests, OpenProject_UserChoseNotToBeAskedAgain_JustLoads)
{
    //! [GIVEN] A score written by 3.6, and the user chose not to be asked again
    ProjectMeta meta;
    meta.mscVersion = 302;
    ON_CALL(*m_mscMetaReader, readMeta(_)).WillByDefault(Return(RetVal<ProjectMeta>::make_ok(meta)));
    ON_CALL(*m_migrator, migrationType(302)).WillByDefault(Return(MigrationType::Ver_3_6));

    MigrationOptions saved;
    saved.isAskAgain = false;
    ON_CALL(*m_configuration, migrationOptions(MigrationType::Ver_3_6)).WillByDefault(Return(saved));

    //! [THEN] No dialog, the score is loaded
    EXPECT_CALL(*m_interactive, open(::testing::Matcher<const UriQuery&>(_))).Times(0);
    EXPECT_CALL(*m_project, load(_, _, _)).Times(1);

    //! [WHEN] Opening it...
    openProject("score.mscz");
}

// ─── Unsaved work from a previous session ────────────────────────────────────

TEST_F(OpenProjectScenarioTests, OpenProject_HasAnAutosave_LoadsItAndKeepsTheOriginalPath)
{
    //! [GIVEN] A score with unsaved changes left over from a crash...
    ON_CALL(*m_autoSaver, projectHasUnsavedChanges(_)).WillByDefault(Return(true));
    ON_CALL(*m_autoSaver, projectAutoSavePath(_))
    .WillByDefault(Return(io::path_t("score.mscz,")));

    //! [THEN] The autosave is what gets read, but the score keeps pointing at the real file
    //! and is marked unsaved, so the user is not fooled into thinking it is on disk
    EXPECT_CALL(*m_project, load(io::path_t("score.mscz,"), _, _)).Times(1);
    EXPECT_CALL(*m_project, setPath(io::path_t("score.mscz"))).Times(1);
    EXPECT_CALL(*m_project, markAsUnsaved()).Times(1);

    //! [WHEN] Opening it...
    openProject("score.mscz");
}

TEST_F(OpenProjectScenarioTests, OpenProject_AutosaveOfANeverSavedScore_OpensAsNewlyCreated)
{
    //! [GIVEN] An autosave of a score that was never saved anywhere...
    ON_CALL(*m_autoSaver, isAutosaveOfNewlyCreatedProject(_)).WillByDefault(Return(true));

    //! [THEN] It stays a new score, and does not enter the recent files list
    EXPECT_CALL(*m_project, markAsNewlyCreated()).Times(1);
    EXPECT_CALL(*m_recentFiles, prependRecentFile(_)).Times(0);

    //! [WHEN] Opening it...
    openProject("untitled.mscz");
}
// ─── Can the app open this at all ────────────────────────────────────────────

TEST_F(OpenProjectScenarioTests, IsFileSupported_MuseScoreFile_IsAccepted)
{
    //! [GIVEN] A native score file...
    //! [THEN] It is accepted without consulting the import readers
    EXPECT_CALL(*m_readers, reader(_)).Times(0);

    //! [WHEN] Asking whether it can be opened...
    EXPECT_TRUE(m_scenario->isFileSupported(io::path_t("score.mscz")));
}

TEST_F(OpenProjectScenarioTests, IsFileSupported_ForeignFormatWithAReader_IsAccepted)
{
    //! [GIVEN] A format the app has an import reader for...
    ON_CALL(*m_readers, reader(std::string("mid")))
    .WillByDefault(Return(std::make_shared<NiceMock<NotationReaderMock> >()));

    //! [WHEN] Asking whether it can be opened...
    EXPECT_TRUE(m_scenario->isFileSupported(io::path_t("tune.mid")));
}

TEST_F(OpenProjectScenarioTests, IsFileSupported_UnknownFormat_IsRefused)
{
    //! [GIVEN] A format nothing can read...
    ON_CALL(*m_readers, reader(_)).WillByDefault(Return(nullptr));

    //! [WHEN] Asking whether it can be opened...
    EXPECT_FALSE(m_scenario->isFileSupported(io::path_t("notes.txt")));
}

TEST_F(OpenProjectScenarioTests, IsUrlSupported_LocalFile_DefersToTheFileCheck)
{
    //! [GIVEN] A local file url of an unreadable format...
    ON_CALL(*m_readers, reader(_)).WillByDefault(Return(nullptr));

    //! [WHEN] Asking about the url...
    //! [THEN] The answer is the same as for the file itself
    EXPECT_FALSE(m_scenario->isUrlSupported(QUrl::fromLocalFile("/notes.txt")));
    EXPECT_TRUE(m_scenario->isUrlSupported(QUrl::fromLocalFile("/score.mscz")));
}

TEST_F(OpenProjectScenarioTests, IsUrlSupported_OpenScoreLink_IsAccepted)
{
    //! [GIVEN] A musescore.com open-score link...
    //! [WHEN] Asking about it...
    EXPECT_TRUE(m_scenario->isUrlSupported(QUrl("musescore://open-score/42")));
}

TEST_F(OpenProjectScenarioTests, IsUrlSupported_OtherMuseScoreLink_IsRefused)
{
    //! [GIVEN] A musescore:// link that is not about opening a score...
    //! [WHEN] Asking about it...
    EXPECT_FALSE(m_scenario->isUrlSupported(QUrl("musescore://something-else/42")));
}

TEST_F(OpenProjectScenarioTests, IsUrlSupported_ForeignScheme_IsRefused)
{
    //! [GIVEN] A url that is neither a local file nor a musescore:// link...
    //! [WHEN] Asking about it...
    EXPECT_FALSE(m_scenario->isUrlSupported(QUrl("foreign-url")));
}

TEST_F(OpenProjectScenarioTests, DownloadCloudScore_AlreadySignedIn_DoesNotAskToLogIn)
{
    //! [GIVEN] A signed-in account...
    givenSignedIn();
    ON_CALL(*m_mscMetaReader, readCloudProjectInfo(_))
    .WillByDefault(Return(RetVal<CloudProjectInfo>(make_ret(Ret::Code::InternalError))));

    //! [THEN] The login dialog is not shown, and the download goes ahead
    EXPECT_CALL(*m_interactive, open(IsLoginDialog())).Times(0);
    EXPECT_CALL(*m_museScoreComService, downloadScore(_, _, _, _)).Times(1);

    //! [WHEN] Opening a cloud score, and letting it get as far as the download...
    startDownloadAndOpenCloudProject(42);
    drainDeferredCalls();
}

TEST_F(OpenProjectScenarioTests, DownloadCloudScore_SignedOutButLogsIn_ProceedsWithTheDownload)
{
    //! [GIVEN] A signed-out user who goes through with logging in...
    givenLoginDialogAnswers(RetVal<Val>::make_ok(Val()));
    ON_CALL(*m_mscMetaReader, readCloudProjectInfo(_))
    .WillByDefault(Return(RetVal<CloudProjectInfo>(make_ret(Ret::Code::InternalError))));

    //! [THEN] They are asked once, and the download follows
    EXPECT_CALL(*m_interactive, open(IsLoginDialog())).Times(1);
    EXPECT_CALL(*m_museScoreComService, downloadScore(_, _, _, _)).Times(1);

    //! [WHEN] Opening a cloud score, and letting it get as far as the download...
    startDownloadAndOpenCloudProject(42);
    drainDeferredCalls();
}

// ─── Opening a file from a link (open-file) ──────────────────────────────────

TEST_F(OpenProjectScenarioTests, IsUrlSupported_OpenFileLink_IsAccepted)
{
    EXPECT_TRUE(m_scenario->isUrlSupported(openFileLink()));
}

TEST_F(OpenProjectScenarioTests, OpenFileUrl_NoFileUrl_IsRejected)
{
    //! [GIVEN] An open-file link without the file url...
    //! [THEN] Nothing is downloaded, and the user is told
    EXPECT_CALL(*m_networkManager, get(_, _, _)).Times(0);
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(1);

    //! [WHEN] Following it...
    Ret ret = openProject(ProjectFile(QUrl("musescore://open-file?token=tok")));

    EXPECT_EQ(ret.code(), int(Err::MalformedOpenFileUrl));
}

TEST_F(OpenProjectScenarioTests, OpenFileUrl_UntrustedHost_IsRejectedWithoutDownloading)
{
    //! [GIVEN] A link to a file on a host that is not trusted...
    //! [THEN] Nothing is requested, so the token never leaves the app
    EXPECT_CALL(*m_networkManager, get(_, _, _)).Times(0);
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(1);

    //! [WHEN] Following it...
    Ret ret = openProject(ProjectFile(openFileLink("https://evil.example.com/file.gp5")));

    EXPECT_EQ(ret.code(), int(Err::UntrustedOpenFileUrl));
}

TEST_F(OpenProjectScenarioTests, OpenFileUrl_TrustedHost_DownloadsWithTheTokenAndWithoutRedirects)
{
    //! [GIVEN] A link to a file on a trusted host...
    //! [THEN] The file is requested with the token, the app's user agent and no redirects followed
    auto expectedHeaders = ::testing::Truly([](const network::RequestHeaders& h) {
        return h.rawHeaders.value("Authorization") == "Bearer tok"
               && h.knownHeaders.value(QNetworkRequest::UserAgentHeader).toString() == "TestAgent"
               && h.attributes.contains(QNetworkRequest::RedirectPolicyAttribute)
               && h.attributes.value(QNetworkRequest::RedirectPolicyAttribute).toInt() == int(QNetworkRequest::ManualRedirectPolicy);
    });
    EXPECT_CALL(*m_networkManager, get(QUrl(FILE_URL), _, expectedHeaders)).Times(1);

    //! [THEN] No musescore.com sign-in is needed
    EXPECT_CALL(*m_interactive, open(IsLoginDialog())).Times(0);

    //! [WHEN] Following the link, and letting it get as far as the download...
    startOpenProject(ProjectFile(openFileLink()));
    drainDeferredCalls();
}

TEST_F(OpenProjectScenarioTests, OpenFileUrl_Downloaded_OpensAsANewUnsavedScore)
{
    //! [GIVEN] The server sends a Guitar Pro 5 file...
    givenFileDownloadFinishesWith(200, "attachment; filename=\"Song.gp5\"");

    //! [THEN] It is saved to a temporary file of its format, opened from there and removed
    io::path_t savedPath;
    EXPECT_CALL(*m_configuration, temporaryDownloadedFilePathTemplate(std::string("gp5"))).Times(1);
    EXPECT_CALL(*m_fileSystem, writeFile(_, _)).WillOnce([&savedPath](const io::path_t& path, const ByteArray&) {
        savedPath = path;
        return make_ok();
    });
    EXPECT_CALL(*m_project, load(_, _, _)).WillOnce([&savedPath](const io::path_t& path, const OpenParams&, const std::string&) {
        EXPECT_EQ(path, savedPath);
        return make_ok();
    });
    EXPECT_CALL(*m_fileSystem, remove(_, _)).WillOnce([&savedPath](const io::path_t& path, bool) {
        EXPECT_EQ(path, savedPath);
        return make_ok();
    });

    //! [THEN] As a new score that is not in the recent files
    EXPECT_CALL(*m_project, markAsNewlyCreated()).Times(1);
    EXPECT_CALL(*m_recentFiles, prependRecentFile(_)).Times(0);
    EXPECT_CALL(*m_projectSession, setProject(_)).Times(1);

    //! [WHEN] Following the link...
    Ret ret = openProject(ProjectFile(openFileLink()));

    EXPECT_TRUE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenFileUrl_ExtendedFileName_GivesTheFormat)
{
    //! [GIVEN] A Content-Disposition with both forms of the file name...
    givenFileDownloadFinishesWith(200, "attachment; filename=\"fallback.txt\"; filename*=UTF-8''Song%20Name.gpx");

    //! [THEN] The extended form wins
    EXPECT_CALL(*m_configuration, temporaryDownloadedFilePathTemplate(std::string("gpx"))).Times(1);

    //! [WHEN] Following the link...
    Ret ret = openProject(ProjectFile(openFileLink()));

    EXPECT_TRUE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenFileUrl_ParameterWithFileNameInItsName_IsNotTakenForTheFileName)
{
    //! [GIVEN] A Content-Disposition with other parameters that end with "filename"...
    givenFileDownloadFinishesWith(200, "attachment; x-filename*=UTF-8''evil.exe; x-filename=\"evil.exe\"; filename=\"Song.gp5\"");

    //! [THEN] The format comes from the filename parameter itself
    EXPECT_CALL(*m_configuration, temporaryDownloadedFilePathTemplate(std::string("gp5"))).Times(1);

    //! [WHEN] Following the link...
    Ret ret = openProject(ProjectFile(openFileLink()));

    EXPECT_TRUE(ret);
}

TEST_F(OpenProjectScenarioTests, OpenFileUrl_UnsupportedFormat_IsNotOpened)
{
    //! [GIVEN] The server sends a file no reader understands...
    givenFileDownloadFinishesWith(200, "attachment; filename=\"tool.exe\"");

    //! [THEN] Nothing is saved or loaded
    EXPECT_CALL(*m_fileSystem, writeFile(_, _)).Times(0);
    EXPECT_CALL(*m_project, load(_, _, _)).Times(0);

    //! [WHEN] Following the link...
    Ret ret = openProject(ProjectFile(openFileLink()));

    EXPECT_EQ(ret.code(), int(Err::OpenFileUnsupportedFormat));
}

TEST_F(OpenProjectScenarioTests, OpenFileUrl_LinkExpired_SendsTheUserBackWithoutRetry)
{
    //! [GIVEN] The token has expired...
    givenFileDownloadFinishesWith(410);

    //! [THEN] The user is told once, with no retry offered, and nothing is opened
    EXPECT_CALL(*m_interactive, warning(_, _, ::testing::IsEmpty(), _, _, _)).Times(1);
    EXPECT_CALL(*m_networkManager, get(_, _, _)).Times(1);
    EXPECT_CALL(*m_project, load(_, _, _)).Times(0);

    //! [WHEN] Following the link...
    Ret ret = openProject(ProjectFile(openFileLink()));

    EXPECT_EQ(ret.code(), int(Err::OpenFileDownloadFailed));
    EXPECT_EQ(ret.data<int>("status", -1), 410);
}

TEST_F(OpenProjectScenarioTests, OpenFileUrl_ServerErrorAndUserRetries_DownloadsAgain)
{
    //! [GIVEN] The server fails, and the user retries once and then gives up...
    givenFileDownloadFinishesWith(503);
    EXPECT_CALL(*m_interactive, warning(_, _, ::testing::SizeIs(2), _, _, _))
    .WillOnce([] { return dialogResult(IInteractive::Button::Retry); })
    .WillOnce([] { return dialogResult(IInteractive::Button::Cancel); });

    //! [THEN] The file is requested twice
    EXPECT_CALL(*m_networkManager, get(_, _, _)).Times(2);

    //! [WHEN] Following the link...
    Ret ret = openProject(ProjectFile(openFileLink()));

    EXPECT_EQ(ret.code(), int(Err::OpenFileDownloadFailed));
}

TEST_F(OpenProjectScenarioTests, OpenFileUrl_Downloading_ShowsTheProgress)
{
    //! [GIVEN] The file is downloaded...
    givenFileDownloadFinishesWith(200, "attachment; filename=\"song.gp5\"");

    //! [THEN] The user sees the progress of the download, named after the host
    EXPECT_CALL(*m_interactive, showProgress(::testing::HasSubstr(TRUSTED_HOST), _)).Times(1);

    //! [WHEN] Following the link...
    openProject(ProjectFile(openFileLink()));
}

TEST_F(OpenProjectScenarioTests, OpenFileUrl_UserCancelsTheDownload_NothingElseIsShownOrOpened)
{
    //! [GIVEN] The user cancels the download in the progress dialog...
    ON_CALL(*m_networkManager, get(_, _, _))
    .WillByDefault([](const QUrl&, network::IncomingDevicePtr, const network::RequestHeaders&) {
        Progress progress;
        async::Async::call(nullptr, [progress]() mutable {
            ProgressResult res;
            res.ret = make_ret(network::Err::Abort);
            progress.finish(res);
        });
        return RetVal<Progress>::make_ok(progress);
    });

    //! [THEN] No error is shown, nothing is downloaded again or opened
    EXPECT_CALL(*m_interactive, warning(_, _, _, _, _, _)).Times(0);
    EXPECT_CALL(*m_networkManager, get(_, _, _)).Times(1);
    EXPECT_CALL(*m_project, load(_, _, _)).Times(0);

    //! [WHEN] Following the link...
    Ret ret = openProject(ProjectFile(openFileLink()));

    EXPECT_EQ(ret.code(), int(Ret::Code::Cancel));
}

TEST_F(OpenProjectScenarioTests, OpenFileUrl_Redirect_IsNotFollowed)
{
    //! [GIVEN] The server answers with a redirect...
    givenFileDownloadFinishesWith(302);

    //! [THEN] Nothing is opened
    EXPECT_CALL(*m_project, load(_, _, _)).Times(0);

    //! [WHEN] Following the link...
    Ret ret = openProject(ProjectFile(openFileLink()));

    EXPECT_EQ(ret.code(), int(Err::OpenFileDownloadFailed));
}

TEST_F(OpenProjectScenarioTests, OpenFileUrl_WindowIsTaken_OpensTheLinkInANewWindow)
{
    //! [GIVEN] This window already holds a score...
    ON_CALL(*m_projectSession, project()).WillByDefault(Return(m_project));

    //! [THEN] The link goes to a new window, and nothing is downloaded here
    const QUrl link = openFileLink();
    EXPECT_CALL(*m_multiwindows, openNewWindow(QStringList { link.toString(QUrl::FullyEncoded) })).Times(1);
    EXPECT_CALL(*m_networkManager, get(_, _, _)).Times(0);

    //! [WHEN] Following the link...
    Ret ret = openProject(ProjectFile(link));

    EXPECT_TRUE(ret);
}
}
