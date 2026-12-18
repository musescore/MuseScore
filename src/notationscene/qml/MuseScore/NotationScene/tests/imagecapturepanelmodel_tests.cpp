/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
 */

#include <gmock/gmock.h>

#include <QQmlContext>
#include <QQmlEngine>
#include <QTemporaryDir>

#include "modularity/ioc.h"

#include "notation/tests/mocks/notationinteractionmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationnoteinputmock.h"
#include "async/processevents.h"
#include "global/tests/mocks/filesystemmock.h"
#include "interactive/tests/mocks/interactivemock.h"

#include "project/tests/mocks/notationwritermock.h"
#include "project/tests/mocks/notationwritersregistermock.h"
#include "project/tests/mocks/notationprojectmock.h"
#include "project/tests/mocks/projectsessionmock.h"

#include "notationscene/qml/MuseScore/NotationScene/imagecapture/imagecapturepanelmodel.h"

using namespace ::testing;
using namespace muse;
using namespace mu::notation;
using namespace mu::project;

namespace {
const std::string TEST_MODULE("imagecapturepanel_tests");

class ImagesExportConfigurationMock : public mu::iex::imagesexport::IImagesExportConfiguration
{
public:
    MOCK_METHOD(int, exportPdfDpiResolution, (), (const, override));
    MOCK_METHOD(void, setExportPdfDpiResolution, (int), (override));
    MOCK_METHOD(bool, exportPdfWithTransparentBackground, (), (const, override));
    MOCK_METHOD(void, setExportPdfWithTransparentBackground, (bool), (override));
    MOCK_METHOD(bool, exportPdfWithGrayscale, (), (const, override));
    MOCK_METHOD(void, setExportPdfWithGrayscale, (bool), (override));
    MOCK_METHOD(float, exportPngDpiResolution, (), (const, override));
    MOCK_METHOD(void, setExportPngDpiResolution, (float), (override));
    MOCK_METHOD(void, setExportPngDpiResolutionOverride, (std::optional<float>), (override));
    MOCK_METHOD(bool, exportPngWithTransparentBackground, (), (const, override));
    MOCK_METHOD(void, setExportPngWithTransparentBackground, (bool), (override));
    MOCK_METHOD(bool, exportPngWithGrayscale, (), (const, override));
    MOCK_METHOD(void, setExportPngWithGrayscale, (bool), (override));
    MOCK_METHOD(bool, exportSvgWithTransparentBackground, (), (const, override));
    MOCK_METHOD(void, setExportSvgWithTransparentBackground, (bool), (override));
    MOCK_METHOD(bool, exportSvgWithIllustratorCompat, (), (const, override));
    MOCK_METHOD(void, setExportSvgWithIllustratorCompat, (bool), (override));
    MOCK_METHOD(int, trimMarginPixelSize, (), (const, override));
    MOCK_METHOD(void, setTrimMarginPixelSize, (std::optional<int>), (override));
};

//! One notation tab: its own interaction with its own capture mode flag
struct Tab {
    std::shared_ptr<NiceMock<NotationMock> > notation = std::make_shared<NiceMock<NotationMock> >();
    std::shared_ptr<NiceMock<NotationInteractionMock> > interaction = std::make_shared<NiceMock<NotationInteractionMock> >();
    std::shared_ptr<NiceMock<NotationNoteInputMock> > noteInput = std::make_shared<NiceMock<NotationNoteInputMock> >();
    async::Notification selectionChanged;
    async::Notification noteInputStateChanged;
    bool captureMode = false;
    bool noteInputMode = false;

    Tab()
    {
        ON_CALL(*notation, interaction()).WillByDefault(Return(interaction));
        ON_CALL(*interaction, noteInput()).WillByDefault(Return(noteInput));
        ON_CALL(*noteInput, isNoteInputMode()).WillByDefault([this]() { return noteInputMode; });
        ON_CALL(*noteInput, stateChanged()).WillByDefault(Return(noteInputStateChanged));
        ON_CALL(*interaction, selectionChanged()).WillByDefault(Return(selectionChanged));
        ON_CALL(*interaction, isImageCaptureMode()).WillByDefault([this]() { return captureMode; });
        ON_CALL(*interaction, setImageCaptureMode(_)).WillByDefault([this](bool v) { captureMode = v; });
    }
};
}

class NotationScene_ImageCapturePanelModelTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_iocCtx = std::make_shared<modularity::Context>(77);
        m_session = std::make_shared<NiceMock<ProjectSessionMock> >();
        ON_CALL(*m_session, currentNotation()).WillByDefault([this]() -> INotationPtr { return m_current; });
        ON_CALL(*m_session, currentNotationChanged()).WillByDefault(Return(m_currentChanged));
        modularity::ioc(m_iocCtx)->registerExport<IProjectSession>(TEST_MODULE, m_session);
        m_interactive = std::make_shared<NiceMock<InteractiveMock> >();
        modularity::ioc(m_iocCtx)->registerExport<IInteractive>(TEST_MODULE, m_interactive);

        auto qmlIoc = new QmlIoCContext(&m_engine);
        qmlIoc->ctx = m_iocCtx;
        m_engine.rootContext()->setContextProperty("ioc_context", QVariant::fromValue(qmlIoc));
        m_qmlCtx = std::make_unique<QQmlContext>(m_engine.rootContext());

        m_current = m_score.notation;
        createModel();
    }

    void TearDown() override
    {
        m_model.reset();
        modularity::removeIoC(m_iocCtx);
    }

    void createModel()
    {
        m_model = std::make_unique<ImageCapturePanelModel>();
        QQmlEngine::setContextForObject(m_model.get(), m_qmlCtx.get());
        static_cast<QQmlParserStatus*>(m_model.get())->classBegin();
    }

    void switchTo(Tab& tab)
    {
        m_current = tab.notation;
        m_currentChanged.notify();
    }

    void setCapture(bool enabled)
    {
        m_model->setProperty("captureModeEnabled", enabled);
    }

    bool toggle() const
    {
        return m_model->property("captureModeEnabled").toBool();
    }

    //! Exports five bytes through the file system and expects the outcome to be reported
    void expectExportResult(const std::shared_ptr<io::IFileSystem>& fileSystem, const io::path_t& path, bool success)
    {
        const std::shared_ptr<io::IFileSystem> realFileSystem = modularity::globalIoc()->resolve<io::IFileSystem>(TEST_MODULE);
        modularity::globalIoc()->unregister<io::IFileSystem>(TEST_MODULE);
        modularity::globalIoc()->registerExport<io::IFileSystem>(TEST_MODULE, fileSystem);

        //! NOTE The image writers ignore the result of writing to the device
        auto writer = std::make_shared<NiceMock<NotationWriterMock> >();
        ON_CALL(*writer, writeSync(_, _, _)).WillByDefault([](INotationPtr, io::IODevice& device, const INotationWriter::Options&) {
            device.write(ByteArray("image"));
            return make_ok();
        });
        auto writers = std::make_shared<NiceMock<NotationWritersRegisterMock> >();
        ON_CALL(*writers, writer("png")).WillByDefault(Return(writer));
        modularity::globalIoc()->registerExport<INotationWritersRegister>(TEST_MODULE, writers);

        ON_CALL(*m_score.interaction, captureBounds()).WillByDefault(Return(RectF(0, 0, 10, 10)));
        async::Promise<io::path_t>::Resolve chooseFile;
        ON_CALL(*m_interactive, selectSavingFile(_, _, _, _)).WillByDefault([&chooseFile](auto, auto, auto, auto) {
            return async::make_promise<io::path_t>([&chooseFile](auto resolve, auto) {
                chooseFile = resolve;
                return async::Promise<io::path_t>::dummy_result();
            }, async::PromiseType::AsyncByBody);
        });
        auto project = std::make_shared<NiceMock<NotationProjectMock> >();
        ON_CALL(*m_score.notation, project()).WillByDefault(Return(project.get()));

        auto configuration = std::make_shared<NiceMock<ImagesExportConfigurationMock> >();
        modularity::globalIoc()->registerExport<mu::iex::imagesexport::IImagesExportConfiguration>(TEST_MODULE, configuration);

        const auto dialog = [](auto...) {
            return async::make_promise<IInteractive::Result>([](auto, auto) {
                return async::Promise<IInteractive::Result>::dummy_result();
            }, async::PromiseType::AsyncByBody);
        };
        ON_CALL(*m_interactive, error(_, _, _, _, _, _)).WillByDefault(dialog);
        ON_CALL(*m_interactive, info(_, _, _, _, _, _)).WillByDefault(dialog);

        //! [THEN] Exactly one outcome is reported
        EXPECT_CALL(*m_interactive, error("Export failed", _, _, _, _, _)).Times(success ? 0 : 1);
        EXPECT_CALL(*m_interactive, info(std::string("Export successful"), _, _, _, _, _)).Times(success ? 1 : 0);

        //! [WHEN] Exporting
        m_model->exportCapture();
        async::processMessages();
        ASSERT_TRUE(chooseFile);
        (void)chooseFile(path);
        async::processMessages();

        modularity::globalIoc()->unregister<io::IFileSystem>(TEST_MODULE);
        modularity::globalIoc()->registerExport<io::IFileSystem>(TEST_MODULE, realFileSystem);
        modularity::globalIoc()->unregister<INotationWritersRegister>(TEST_MODULE);
        modularity::globalIoc()->unregister<mu::iex::imagesexport::IImagesExportConfiguration>(TEST_MODULE);
    }

    modularity::ContextPtr m_iocCtx;
    std::shared_ptr<NiceMock<ProjectSessionMock> > m_session;
    std::shared_ptr<NiceMock<InteractiveMock> > m_interactive;
    async::Notification m_currentChanged;
    QQmlEngine m_engine;
    std::unique_ptr<QQmlContext> m_qmlCtx;
    Tab m_score;
    Tab m_part;
    INotationPtr m_current;
    std::unique_ptr<ImageCapturePanelModel> m_model;
};

TEST_F(NotationScene_ImageCapturePanelModelTests, SwitchTab_ToggleAndInteractionAgree)
{
    setCapture(true);
    ASSERT_TRUE(m_score.captureMode);

    switchTo(m_part);

    EXPECT_EQ(m_part.captureMode, toggle());
}

TEST_F(NotationScene_ImageCapturePanelModelTests, DisableOnAnotherTab_DisablesTheFirstOne)
{
    setCapture(true);
    switchTo(m_part);
    setCapture(false);
    switchTo(m_score);

    EXPECT_FALSE(m_score.captureMode);
}

TEST_F(NotationScene_ImageCapturePanelModelTests, ClosePanel_DisablesCaptureMode)
{
    setCapture(true);

    m_model.reset();

    EXPECT_FALSE(m_score.captureMode);
}

TEST_F(NotationScene_ImageCapturePanelModelTests, NoteInputState_FollowsTheCurrentNotation)
{
    const auto noteInputMode = [this]() { return m_model->property("noteInputMode").toBool(); };
    EXPECT_FALSE(noteInputMode());

    int changes = 0;
    QObject::connect(m_model.get(), &ImageCapturePanelModel::noteInputModeChanged, [&changes]() { ++changes; });

    m_score.noteInputMode = true;
    m_score.noteInputStateChanged.notify();
    EXPECT_TRUE(noteInputMode());
    EXPECT_EQ(changes, 1);

    switchTo(m_part);
    EXPECT_FALSE(noteInputMode());
}

TEST_F(NotationScene_ImageCapturePanelModelTests, ExportToUnwritableFile_ReportsFailure)
{
    //! [GIVEN] A file that opens, but cannot be written (full disk, removed volume)
    auto fileSystem = std::make_shared<NiceMock<io::FileSystemMock> >();
    ON_CALL(*fileSystem, isWritable(_)).WillByDefault(Return(make_ok()));
    ON_CALL(*fileSystem, writeFile(_, _)).WillByDefault(Return(make_ret(Ret::Code::UnknownError)));

    expectExportResult(fileSystem, "/nowhere/capture.png", false);
}

TEST_F(NotationScene_ImageCapturePanelModelTests, ExportToWritableFile_ReportsSuccess)
{
    //! [GIVEN] The real file system and a writable folder
    const std::shared_ptr<io::IFileSystem> fileSystem = modularity::globalIoc()->resolve<io::IFileSystem>(TEST_MODULE);
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const io::path_t path = io::path_t(dir.path()) + "/capture.png";

    expectExportResult(fileSystem, path, true);

    //! [THEN] The whole image is on disk
    const RetVal<uint64_t> size = fileSystem->fileSize(path);
    ASSERT_TRUE(size.ret);
    EXPECT_EQ(size.val, 5u);
}

TEST_F(NotationScene_ImageCapturePanelModelTests, ExportLosingDataOnClose_ReportsFailure)
{
    //! [GIVEN] A file system that reports success, but leaves an incomplete file (lost flush error)
    auto fileSystem = std::make_shared<NiceMock<io::FileSystemMock> >();
    ON_CALL(*fileSystem, isWritable(_)).WillByDefault(Return(make_ok()));
    ON_CALL(*fileSystem, writeFile(_, _)).WillByDefault(Return(make_ok()));
    ON_CALL(*fileSystem, fileSize(_)).WillByDefault(Return(RetVal<uint64_t>::make_ok(2)));

    expectExportResult(fileSystem, "/nowhere/capture.png", false);
}
