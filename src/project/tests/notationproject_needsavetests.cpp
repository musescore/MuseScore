/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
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

#include <QTemporaryDir>

#include "async/processevents.h"
#include "io/internal/filesystem.h"
#include "modularity/ioc.h"

#include "engraving/dom/box.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"

#include "notation/iexcerptnotation.h"
#include "notation/imasternotation.h"
#include "notation/inotation.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationundostack.h"
#include "notation/tests/mocks/clipboardmock.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/tests/mocks/selectinstrumentsscenariomock.h"
#include "playback/tests/mocks/playbackconfigurationmock.h"

#include "project/internal/notationproject.h"
#include "project/types/projectcreateoptions.h"
#include "mocks/projectconfigurationmock.h"

using namespace ::testing;
using namespace muse;
using namespace mu::engraving;
using namespace mu::notation;
using namespace mu::project;

namespace {
const std::string TEST_MODULE("project_needsave_utests");
const modularity::IoCID TEST_CONTEXT_ID = 7;
}

class Project_NotationProjectNeedSaveTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        modularity::ioc(m_iocCtx)->registerExport<ISelectInstrumentsScenario>(
            TEST_MODULE, std::make_shared<NiceMock<SelectInstrumentsScenarioMock> >());

        modularity::globalIoc()->registerExport<IProjectConfiguration>(
            TEST_MODULE, std::make_shared<NiceMock<ProjectConfigurationMock> >());
        modularity::globalIoc()->registerExport<INotationConfiguration>(
            TEST_MODULE, std::make_shared<NiceMock<NotationConfigurationMock> >());
        modularity::globalIoc()->registerExport<IClipboard>(TEST_MODULE, std::make_shared<NiceMock<ClipboardMock> >());
        modularity::globalIoc()->registerExport<mu::playback::IPlaybackConfiguration>(
            TEST_MODULE, std::make_shared<NiceMock<mu::playback::PlaybackConfigurationMock> >());
        modularity::globalIoc()->registerExport<io::IFileSystem>(TEST_MODULE, std::make_shared<io::FileSystem>());

        m_project = std::make_shared<NotationProject>(m_iocCtx);
    }

    void TearDown() override
    {
        async::processMessages();
        m_project.reset();

        modularity::globalIoc()->unregister<IProjectConfiguration>(TEST_MODULE);
        modularity::globalIoc()->unregister<INotationConfiguration>(TEST_MODULE);
        modularity::globalIoc()->unregister<IClipboard>(TEST_MODULE);
        modularity::globalIoc()->unregister<mu::playback::IPlaybackConfiguration>(TEST_MODULE);
        modularity::globalIoc()->unregister<io::IFileSystem>(TEST_MODULE);
        modularity::removeIoC(m_iocCtx);
    }

    //! NOTE a 4.x score with one part
    void loadScoreWithPart()
    {
        OpenParams params;
        params.disablePlayback = true;

        muse::io::path_t path(project_test_DATA_ROOT "/../../../engraving/tests/spanners_data/glissando-cloning05-ref.mscx");
        ASSERT_TRUE(m_project->load(path, params));
        async::processMessages();
        ASSERT_FALSE(m_project->isNeedSave());
    }

    void save()
    {
        ASSERT_TRUE(m_dir.isValid());
        ASSERT_TRUE(m_project->save(muse::io::path_t(m_dir.filePath("saved.mscx")), SaveMode::SaveAs, false));
        async::processMessages();
    }

    INotationPtr master() const
    {
        return m_project->masterNotation()->notation();
    }

    static void addStaffText(const INotationPtr& notation)
    {
        Score* score = notation->elements()->msScore();
        Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest);
        notation->interaction()->select({ segment->element(0) }, SelectType::SINGLE);
        notation->interaction()->addText(TextStyleType::STAFF);
        ASSERT_TRUE(notation->interaction()->isTextEditingStarted());
        async::processMessages();
    }

    static void endEdit(const INotationPtr& notation)
    {
        notation->interaction()->endEditText();
        async::processMessages();
    }

    void createNewWithTitle()
    {
        ProjectCreateOptions options;
        options.title = "Title";
        options.scoreOptions.globalTimesig = Fraction(4, 4);
        options.scoreOptions.totalMeasures = 2;
        ASSERT_TRUE(m_project->createNew(options));
        async::processMessages();
        ASSERT_TRUE(m_project->isNeedSave());
    }

    void enterAndLeaveTitleEdit()
    {
        Score* score = master()->elements()->msScore();
        score->doLayout();

        MeasureBase* first = score->first();
        ASSERT_TRUE(first && first->isVBox());

        EngravingItem* title = nullptr;
        for (EngravingItem* item : toVBox(first)->el()) {
            if (item->isText()) {
                title = item;
                break;
            }
        }
        ASSERT_TRUE(title);

        master()->interaction()->startEditText(title);
        ASSERT_TRUE(master()->interaction()->isTextEditingStarted());
        endEdit(master());
    }

    modularity::ContextPtr m_iocCtx;
    std::shared_ptr<NotationProject> m_project;
    QTemporaryDir m_dir;
};

//! Control for finding 1: the case the PR fixes
TEST_F(Project_NotationProjectNeedSaveTests, EscOnNewEmptyText_InScore_LeavesNeedSaveFalse)
{
    loadScoreWithPart();

    addStaffText(master());
    ASSERT_TRUE(m_project->isNeedSave());
    endEdit(master());

    EXPECT_FALSE(master()->undoStack()->canUndo());
    EXPECT_FALSE(m_project->isNeedSave());
}

//! Finding 1
TEST_F(Project_NotationProjectNeedSaveTests, EscOnNewEmptyText_InPart_LeavesNeedSaveFalse)
{
    loadScoreWithPart();
    ASSERT_FALSE(m_project->masterNotation()->excerpts().empty());
    INotationPtr part = m_project->masterNotation()->excerpts().front()->notation();

    //! [GIVEN] An open part in a saved project
    part->setIsOpen(true);
    part->elements()->msScore()->doLayout();
    async::processMessages();
    save();
    //! NOTE cleared here so that the result doesn't depend on finding 3
    ASSERT_FALSE(m_project->isNeedSave());

    //! [WHEN] Esc on a new empty staff text in the part
    addStaffText(part);
    ASSERT_TRUE(m_project->isNeedSave());
    endEdit(part);

    //! [THEN] The score is not modified
    EXPECT_FALSE(part->undoStack()->canUndo());
    EXPECT_TRUE(part->undoStack()->isStackClean());
    EXPECT_FALSE(m_project->isNeedSave());
}

//! Finding 2, without the project becoming current
TEST_F(Project_NotationProjectNeedSaveTests, CreateNew_EnterAndLeaveTitleEdit_KeepsNeedSave)
{
    createNewWithTitle();
    enterAndLeaveTitleEdit();
    EXPECT_TRUE(m_project->isNeedSave());
}

//! Finding 2, as in the app: ProjectSession opens the master notation after createNew
TEST_F(Project_NotationProjectNeedSaveTests, CreateNew_OpenedThenTitleEdit_KeepsNeedSave)
{
    createNewWithTitle();
    master()->setIsOpen(true);
    async::processMessages();
    enterAndLeaveTitleEdit();
    EXPECT_TRUE(m_project->isNeedSave());
}

//! Finding 2, the other explicit needSave
TEST_F(Project_NotationProjectNeedSaveTests, MarkAsNewlyCreated_KeepsNeedSave)
{
    loadScoreWithPart();
    m_project->markAsNewlyCreated();
    async::processMessages();
    EXPECT_TRUE(m_project->isNeedSave());
}

//! Cancelling a new text must not clear needSave which was set explicitly
TEST_F(Project_NotationProjectNeedSaveTests, MarkAsNewlyCreated_EscOnNewEmptyText_KeepsNeedSave)
{
    loadScoreWithPart();
    m_project->markAsNewlyCreated();
    async::processMessages();

    addStaffText(master());
    endEdit(master());

    EXPECT_TRUE(master()->undoStack()->isStackClean());
    EXPECT_TRUE(m_project->isNeedSave());
}

//! Finding 3
TEST_F(Project_NotationProjectNeedSaveTests, SaveAfterEdit_NeedSaveFalse)
{
    loadScoreWithPart();

    addStaffText(master());
    EditTextInput input;
    input.commitString = u"abc";
    master()->interaction()->editText(input);
    endEdit(master());
    ASSERT_TRUE(m_project->isNeedSave());

    save();

    EXPECT_FALSE(m_project->isNeedSave());
}
