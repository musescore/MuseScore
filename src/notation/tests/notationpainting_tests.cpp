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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#include <gmock/gmock.h>

#include <algorithm>
#include <functional>
#include <optional>

#include "modularity/ioc.h"

#include "draw/bufferedpaintprovider.h"
#include "draw/painter.h"
#include "draw/utils/drawdatajson.h"
#include "ui/iuicontextconfiguration.h"

#include "engraving/iengravingcontextconfiguration.h"
#include "engraving/tests/utils/scorerw.h"

#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/stafftext.h"

#include "notation/inotationcontextconfiguration.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationpainting.h"
#include "notation/inotationundostack.h"
#include "notation/internal/notation.h"
#include "notation/tests/mocks/clipboardmock.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/tests/mocks/notationviewconfigurationmock.h"
#include "notation/tests/mocks/selectinstrumentsscenariomock.h"

using namespace ::testing;
using namespace muse;
using namespace muse::draw;
using namespace mu::engraving;
using namespace mu::notation;

namespace {
const String TEST_SCORE_PATH(u"data/test.mscx");
const std::string TEST_MODULE("notation_utests");
const modularity::IoCID TEST_CONTEXT_ID = 1;

class UiContextConfigurationMock : public muse::ui::IUiContextConfiguration
{
public:
    MOCK_METHOD(double, guiScaling, (), (const, override));
    MOCK_METHOD(double, physicalDpi, (), (const, override));
    MOCK_METHOD(double, logicalDpi, (), (const, override));
};

class EngravingContextConfigurationMock : public IEngravingContextConfiguration
{
public:
    MOCK_METHOD(double, guiScaling, (), (const, override));
    MOCK_METHOD(bool, isAccessibleEnabled, (), (const, override));
};

class NotationContextConfigurationMock : public INotationContextConfiguration
{
public:
    MOCK_METHOD(double, guiScaling, (), (const, override));
    MOCK_METHOD(double, notationScaling, (), (const, override));
    MOCK_METHOD(double, scalingFromZoomPercentage, (int), (const, override));
    MOCK_METHOD(int, zoomPercentageFromScaling, (double), (const, override));
};
}

class Notation_NotationPaintingTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_iocCtx = std::make_shared<modularity::Context>(TEST_CONTEXT_ID);

        m_uiConfiguration = std::make_shared<NiceMock<UiContextConfigurationMock> >();
        ON_CALL(*m_uiConfiguration, logicalDpi()).WillByDefault(Return(96.0));
        modularity::ioc(m_iocCtx)->registerExport<muse::ui::IUiContextConfiguration>(TEST_MODULE, m_uiConfiguration);

        //! NOTE The page debug painting of engraving needs it
        m_engravingConfiguration = std::make_shared<NiceMock<EngravingContextConfigurationMock> >();
        ON_CALL(*m_engravingConfiguration, guiScaling()).WillByDefault(Return(1.0));
        modularity::ioc(m_iocCtx)->registerExport<IEngravingContextConfiguration>(TEST_MODULE, m_engravingConfiguration);

        //! NOTE The interaction scales the grips and the lasso by it
        m_notationContextConfiguration = std::make_shared<NiceMock<NotationContextConfigurationMock> >();
        ON_CALL(*m_notationContextConfiguration, guiScaling()).WillByDefault(Return(1.0));
        modularity::ioc(m_iocCtx)->registerExport<INotationContextConfiguration>(TEST_MODULE, m_notationContextConfiguration);

        m_selectInstrumentScenario = std::make_shared<NiceMock<SelectInstrumentsScenarioMock> >();
        modularity::ioc(m_iocCtx)->registerExport<ISelectInstrumentsScenario>(TEST_MODULE, m_selectInstrumentScenario);

        m_configuration = std::make_shared<NiceMock<NotationConfigurationMock> >();
        modularity::globalIoc()->registerExport<INotationConfiguration>(TEST_MODULE, m_configuration);

        m_viewConfiguration = std::make_shared<NiceMock<NotationViewConfigurationMock> >();
        modularity::globalIoc()->registerExport<INotationViewConfiguration>(TEST_MODULE, m_viewConfiguration);

        m_clipboard = std::make_shared<NiceMock<ClipboardMock> >();
        modularity::globalIoc()->registerExport<IClipboard>(TEST_MODULE, m_clipboard);

        m_score.reset(ScoreRW::readScore(TEST_SCORE_PATH, false, nullptr, m_iocCtx));
        m_notation = std::make_shared<Notation>(nullptr, m_iocCtx, m_score.get());
    }

    void TearDown() override
    {
        //! NOTE The notation doesn't own the score
        m_notation.reset();
        m_score.reset();

        modularity::globalIoc()->unregister<INotationConfiguration>(TEST_MODULE);
        modularity::globalIoc()->unregister<INotationViewConfiguration>(TEST_MODULE);
        modularity::globalIoc()->unregister<IClipboard>(TEST_MODULE);
        modularity::removeIoC(m_iocCtx);
    }

    //! NOTE Records the calls of the painter and returns them as a text, so they can be compared
    static std::string record(const std::function<void(Painter*)>& paint)
    {
        std::shared_ptr<BufferedPaintProvider> provider = std::make_shared<BufferedPaintProvider>();
        {
            Painter painter(provider, "test");
            paint(&painter);
        }

        const ByteArray json = DrawDataJson::toJson(provider->drawData());
        return std::string(json.constChar(), json.size());
    }

    static INotationPainting::ViewOptions viewOptions(bool isPaintInteraction)
    {
        INotationPainting::ViewOptions opt;
        opt.frameRect = RectF(0.0, 0.0, 100000.0, 100000.0);
        opt.isPaintInteraction = isPaintInteraction;
        return opt;
    }

    std::string recordViewAtOnce() const
    {
        return record([this](Painter* painter) {
            m_notation->painting()->paintView(painter, viewOptions(/*isPaintInteraction*/ true));
        });
    }

    std::string recordViewSeparately() const
    {
        return record([this](Painter* painter) {
            m_notation->painting()->paintView(painter, viewOptions(/*isPaintInteraction*/ false));
            m_notation->painting()->paintInteraction(painter);
        });
    }

    std::string recordScoreOnly() const
    {
        return record([this](Painter* painter) {
            m_notation->painting()->paintView(painter, viewOptions(/*isPaintInteraction*/ false));
        });
    }

    void selectFirstMeasure()
    {
        m_notation->interaction()->select({ m_score->firstMeasure() }, SelectType::SINGLE);
    }

    //! NOTE The grips of the edited element are painted with the color that depends on the inversion
    void startEditingHairpin()
    {
        for (const auto& pair : m_score->spanner()) {
            Spanner* spanner = pair.second;
            if (!spanner->isHairpin() || spanner->spannerSegments().empty()) {
                continue;
            }

            EngravingItem* segment = spanner->frontSegment();
            m_notation->interaction()->select({ segment }, SelectType::SINGLE);
            m_notation->interaction()->startEditElement(segment);
            return;
        }
    }

    std::string recordInteractionOnly() const
    {
        return record([this](Painter* painter) {
            m_notation->painting()->paintInteraction(painter);
        });
    }

    //! NOTE With "Show invisible" off, the hidden items are not in the page
    Note* hideFirstNote()
    {
        Segment* segment = m_score->firstMeasure()->first(SegmentType::ChordRest);
        EXPECT_TRUE(segment);
        EngravingItem* chord = segment ? segment->element(0) : nullptr;
        EXPECT_TRUE(chord && chord->isChord());
        Note* note = chord && chord->isChord() ? toChord(chord)->upNote() : nullptr;
        if (!note) {
            return nullptr;
        }

        note->setVisible(false);
        m_score->setShowInvisible(false);
        EXPECT_FALSE(note->visible());
        EXPECT_FALSE(m_score->isShowInvisible());
        EXPECT_FALSE(note->selected());
        return note;
    }

    //! NOTE The bounds of everything that the painting draws, in the coordinates of the canvas. Nothing if it draws nothing
    static std::optional<RectF> drawnBounds(const std::function<void(Painter*)>& paint)
    {
        std::shared_ptr<BufferedPaintProvider> provider = std::make_shared<BufferedPaintProvider>();
        {
            Painter painter(provider, "test");
            paint(&painter);
        }

        const DrawDataPtr data = provider->drawData();
        std::optional<RectF> bounds;
        auto add = [&](const Transform& transform, const RectF& rect) {
            const RectF mapped = transform.map(rect);
            // A text is a point, so a rect without a size counts as well
            const RectF corners(mapped.topLeft(), mapped.bottomRight());
            if (!bounds) {
                bounds = corners;
                return;
            }
            bounds = RectF(PointF(std::min(bounds->left(), corners.left()), std::min(bounds->top(), corners.top())),
                           PointF(std::max(bounds->right(), corners.right()), std::max(bounds->bottom(), corners.bottom())));
        };

        std::function<void(const DrawData::Item&)> visit = [&](const DrawData::Item& item) {
            for (const DrawData::Data& d : item.datas) {
                const auto it = data->states.find(d.state);
                const Transform transform = it != data->states.end() ? it->second.transform : Transform();
                for (const DrawPath& path : d.paths) {
                    add(transform, path.path.boundingRect());
                }
                for (const DrawPolygon& polygon : d.polygons) {
                    add(transform, polygon.polygon.boundingRect());
                }
                for (const DrawText& text : d.texts) {
                    add(transform, text.rect);
                }
            }
            for (const DrawData::Item& child : item.chilren) {
                visit(child);
            }
        };
        visit(data->item);
        return bounds;
    }

    std::optional<RectF> interactionBounds(const RectF& frameRect = RectF()) const
    {
        return drawnBounds([&](Painter* painter) {
            m_notation->painting()->paintInteraction(painter, frameRect);
        });
    }

    void loadScore(const String& path)
    {
        m_notation.reset();
        m_score.reset(ScoreRW::readScore(path, false, nullptr, m_iocCtx));
        m_notation = std::make_shared<Notation>(nullptr, m_iocCtx, m_score.get());
    }

    //! NOTE Puts the second measure to the second page
    void breakPageAfterFirstMeasure()
    {
        m_score->startCmd(TranslatableString::untranslatable("Notation painting test - page break"));
        m_score->firstMeasure()->undoSetPageBreak(true);
        m_score->endCmd();
        m_score->doLayout();
    }

    modularity::ContextPtr m_iocCtx;
    std::shared_ptr<UiContextConfigurationMock> m_uiConfiguration;
    std::shared_ptr<EngravingContextConfigurationMock> m_engravingConfiguration;
    std::shared_ptr<NotationContextConfigurationMock> m_notationContextConfiguration;
    std::shared_ptr<SelectInstrumentsScenarioMock> m_selectInstrumentScenario;
    std::shared_ptr<NotationConfigurationMock> m_configuration;
    std::shared_ptr<NotationViewConfigurationMock> m_viewConfiguration;
    std::shared_ptr<ClipboardMock> m_clipboard;
    std::unique_ptr<MasterScore> m_score;
    std::shared_ptr<Notation> m_notation;
};

TEST_F(Notation_NotationPaintingTests, PaintViewWithoutInteraction_DoesNotPaintTheInteraction)
{
    //! [GIVEN] A selected measure, the selection is painted by the interaction
    selectFirstMeasure();

    //! [WHEN] Painting the view at once and only the score
    const std::string atOnce = recordViewAtOnce();
    const std::string scoreOnly = recordScoreOnly();

    //! [THEN] The score only has no selection
    EXPECT_NE(scoreOnly, atOnce);
}

TEST_F(Notation_NotationPaintingTests, PaintViewSeparately_PaintsTheSameAsAtOnce)
{
    //! [GIVEN] A selected measure, the selection is painted by the interaction
    selectFirstMeasure();

    //! [WHEN] Painting the view at once and the score and the interaction separately
    const std::string atOnce = recordViewAtOnce();
    const std::string separately = recordViewSeparately();

    //! [THEN] The calls of the painter are the same
    EXPECT_EQ(separately, atOnce);
}

TEST_F(Notation_NotationPaintingTests, PaintViewSeparately_InvertedScore_PaintsTheSameAsAtOnce)
{
    //! [GIVEN] The inverted score and an edited hairpin with grips
    ON_CALL(*m_viewConfiguration, shouldInvertScore()).WillByDefault(Return(true));
    startEditingHairpin();
    ASSERT_TRUE(m_notation->interaction()->isEditingElement());

    //! [WHEN] Painting the view at once and the score and the interaction separately
    const std::string atOnce = recordViewAtOnce();
    const std::string separately = recordViewSeparately();

    //! [THEN] The interaction is painted with the same inversion as at once
    EXPECT_EQ(separately, atOnce);
}

TEST_F(Notation_NotationPaintingTests, HiddenSelected_ShowInvisibleOff_PaintedByTheInteraction)
{
    //! [GIVEN] A hidden note, "Show invisible" is off
    Note* note = hideFirstNote();
    ASSERT_TRUE(note);
    const std::string pageBefore = recordScoreOnly();
    const std::string viewBefore = recordViewSeparately();

    //! [WHEN] Selecting it
    m_notation->interaction()->select({ note }, SelectType::SINGLE);
    ASSERT_TRUE(note->selected());

    //! [THEN] The page is the same, the interaction paints the note
    EXPECT_EQ(recordScoreOnly(), pageBefore);
    EXPECT_NE(recordViewSeparately(), viewBefore);
}

TEST_F(Notation_NotationPaintingTests, HiddenSelected_Deselected_NotPainted)
{
    //! [GIVEN] A selected hidden note
    Note* note = hideFirstNote();
    ASSERT_TRUE(note);
    const std::string viewBefore = recordViewSeparately();
    m_notation->interaction()->select({ note }, SelectType::SINGLE);
    ASSERT_TRUE(note->selected());
    ASSERT_NE(recordViewSeparately(), viewBefore);

    //! [WHEN] Deselecting it
    m_notation->interaction()->clearSelection();
    ASSERT_FALSE(note->selected());

    //! [THEN] It is not painted anymore
    EXPECT_EQ(recordViewSeparately(), viewBefore);
}

TEST_F(Notation_NotationPaintingTests, HiddenSelected_ShowInvisibleOn_NotPaintedByTheInteraction)
{
    //! [GIVEN] A hidden note, "Show invisible" is on, the page paints the note
    Note* note = hideFirstNote();
    ASSERT_TRUE(note);
    m_score->setShowInvisible(true);
    ASSERT_TRUE(m_score->isShowInvisible());
    const std::string interactionBefore = recordInteractionOnly();

    //! [WHEN] Selecting it
    m_notation->interaction()->select({ note }, SelectType::SINGLE);
    ASSERT_TRUE(note->selected());

    //! [THEN] The interaction paints nothing for it, the page has it already
    EXPECT_EQ(recordInteractionOnly(), interactionBefore);
}

TEST_F(Notation_NotationPaintingTests, HiddenSelected_Printing_NotPainted)
{
    //! [GIVEN] A hidden note, "Show invisible" is off
    Note* note = hideFirstNote();
    ASSERT_TRUE(note);

    INotationPainting::ViewOptions printingView = viewOptions(/*isPaintInteraction*/ true);
    printingView.isPrinting = true;
    INotationPainting::Options options;
    options.frameRect = RectF(0.0, 0.0, 100000.0, 100000.0);
    options.deviceDpi = 96;

    auto recordAll = [&]() {
        return std::vector<std::string> {
            record([&](Painter* painter) { m_notation->painting()->paintView(painter, printingView); }),
            record([&](Painter* painter) { m_notation->painting()->paintPng(painter, options); }),
            record([&](Painter* painter) { m_notation->painting()->paintPdf(painter, options); }),
            record([&](Painter* painter) { m_notation->painting()->paintPrint(painter, options); }),
        };
    };
    const std::vector<std::string> before = recordAll();

    //! [WHEN] Selecting it
    m_notation->interaction()->select({ note }, SelectType::SINGLE);
    ASSERT_TRUE(note->selected());

    //! [THEN] The printing, the PDF and the PNG do not have it
    EXPECT_EQ(recordAll(), before);
}

TEST_F(Notation_NotationPaintingTests, HiddenSelected_InHiddenStaff_NotPainted)
{
    //! [GIVEN] A hidden note in a hidden staff
    Note* note = hideFirstNote();
    ASSERT_TRUE(note);
    m_score->staff(0)->part()->setShow(false);
    ASSERT_FALSE(m_score->staff(0)->show());
    const std::string interactionBefore = recordInteractionOnly();

    //! [WHEN] Selecting it
    m_notation->interaction()->select({ note }, SelectType::SINGLE);
    ASSERT_TRUE(note->selected());

    //! [THEN] The interaction paints nothing for it
    EXPECT_EQ(recordInteractionOnly(), interactionBefore);
}

TEST_F(Notation_NotationPaintingTests, HiddenSelected_DeletedWhileSelected_NotPainted)
{
    //! [GIVEN] A selected hidden note
    Note* note = hideFirstNote();
    ASSERT_TRUE(note);
    const std::string viewBefore = recordViewSeparately();
    m_notation->interaction()->select({ note }, SelectType::SINGLE);
    ASSERT_NE(recordViewSeparately(), viewBefore);

    //! [WHEN] Deleting it and undoing and redoing that
    m_notation->interaction()->deleteSelection();
    m_notation->undoStack()->undo(nullptr);
    m_notation->undoStack()->redo(nullptr);

    //! [THEN] Nothing hidden remains selected, and nothing is painted for the deleted note
    for (const EngravingItem* item : m_score->selection().elements()) {
        EXPECT_TRUE(item->visible());
    }
    const std::string interactionNow = recordInteractionOnly();
    m_notation->interaction()->clearSelection();
    EXPECT_EQ(interactionNow, recordInteractionOnly());
}

TEST_F(Notation_NotationPaintingTests, HiddenSelected_OnSecondPage_PaintedAtItsPlace)
{
    //! [GIVEN] A score of two pages, the rest of the second one is hidden, "Show invisible" is off
    breakPageAfterFirstMeasure();
    ASSERT_EQ(m_score->pages().size(), 2u);
    Measure* second = m_score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(second);
    Segment* segment = second->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    EngravingItem* rest = segment->element(0);
    ASSERT_TRUE(rest && rest->isRest());
    ASSERT_EQ(rest->findAncestor(ElementType::PAGE), m_score->pages().back());
    rest->setVisible(false);
    m_score->setShowInvisible(false);
    ASSERT_FALSE(rest->visible());

    //! [WHEN] Selecting it
    m_notation->interaction()->select({ rest }, SelectType::SINGLE);
    ASSERT_TRUE(rest->selected());

    //! [THEN] It is painted where it is on the second page, not at the same place of the first one
    const std::optional<RectF> bounds = interactionBounds();
    const RectF place = rest->canvasBoundingRect();
    ASSERT_TRUE(bounds);
    EXPECT_TRUE(place.adjusted(-5.0, -5.0, 5.0, 5.0).contains(bounds->center()))
        << "painted around " << bounds->center().x() << "," << bounds->center().y() << ", the rest is at " << place.x() << ","
        << place.y();
}

TEST_F(Notation_NotationPaintingTests, HiddenSelected_OutsideTheFrame_NotPainted)
{
    //! [GIVEN] The same, and a view that shows only the first page
    breakPageAfterFirstMeasure();
    ASSERT_EQ(m_score->pages().size(), 2u);
    Segment* segment = m_score->firstMeasure()->nextMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    EngravingItem* rest = segment->element(0);
    ASSERT_TRUE(rest && rest->isRest());
    rest->setVisible(false);
    m_score->setShowInvisible(false);
    m_notation->interaction()->select({ rest }, SelectType::SINGLE);
    ASSERT_TRUE(rest->selected());
    const Page* first = m_score->pages().front();
    const RectF firstPage(first->pos(), first->ldata()->bbox().size());
    const RectF secondPage = rest->canvasBoundingRect().adjusted(-10.0, -10.0, 10.0, 10.0);
    ASSERT_FALSE(firstPage.intersects(rest->canvasBoundingRect()));

    //! [THEN] It is painted for the view over its page, and not for the view over the first one
    EXPECT_TRUE(interactionBounds(secondPage));
    EXPECT_FALSE(interactionBounds(firstPage));
}

TEST_F(Notation_NotationPaintingTests, HiddenSelected_TextInsideNewMultimeasureRest_NotPainted)
{
    //! [GIVEN] Seven empty measures, the fourth has a text on its third beat, so it splits the multimeasure rest
    loadScore(u"data/mmrest_text.mscx");
    m_score->setShowInvisible(false);
    Measure* fourth = m_score->firstMeasure()->nextMeasure()->nextMeasure()->nextMeasure();
    ASSERT_TRUE(fourth);
    m_score->startCmd(TranslatableString::untranslatable("Notation painting test - add text"));
    Segment* segment = fourth->undoGetSegmentR(SegmentType::TimeTick, Fraction(1, 2));
    ASSERT_TRUE(segment);
    StaffText* text = Factory::createStaffText(segment);
    text->setTrack(0);
    text->setPlainText(u"text");
    m_score->undoAddElement(text);
    m_score->endCmd();
    m_score->doLayout();
    ASSERT_TRUE(text->findAncestor(ElementType::SYSTEM));
    ASSERT_FALSE(fourth->isMMRest());
    ASSERT_TRUE(m_score->firstMeasure()->mmRest());
    ASSERT_EQ(m_score->firstMeasure()->mmRest()->mmRestCount(), 3);

    //! [WHEN] Hiding it, the measures turn into a multimeasure rest, and selecting it
    m_score->startCmd(TranslatableString::untranslatable("Notation painting test - hide text"));
    text->undoChangeProperty(Pid::VISIBLE, false);
    m_score->endCmd();
    ASSERT_FALSE(text->visible());
    ASSERT_FALSE(m_score->firstMeasure()->isMMRest());
    //! The layout of the edit does not regroup the rests, the next layout of the whole score does
    m_score->doLayout();
    ASSERT_EQ(m_score->firstMeasure()->mmRest()->mmRestCount(), 7);
    ASSERT_FALSE(fourth->system()) << "underlying measure of the multimeasure rest is on a system";
    ASSERT_FALSE(text->findAncestor(ElementType::SYSTEM));
    m_notation->interaction()->select({ text }, SelectType::SINGLE);
    ASSERT_TRUE(text->selected());

    //! [THEN] It is not painted, it is on no page
    EXPECT_FALSE(interactionBounds());
}

TEST_F(Notation_NotationPaintingTests, HiddenSelected_SystemItemOfHiddenStaff_PaintedOverTheShownOne)
{
    //! [GIVEN] A tempo mark of the first of two staves, and the first one is not shown
    loadScore(u"data/two_staves_tempo.mscx");
    m_score->setShowInvisible(false);
    ASSERT_EQ(m_score->nstaves(), 2u);
    EngravingItem* tempo = nullptr;
    for (Segment* s = m_score->firstMeasure()->nextMeasure()->first(); s && !tempo; s = s->next()) {
        for (EngravingItem* annotation : s->annotations()) {
            tempo = annotation;
        }
    }
    ASSERT_TRUE(tempo && tempo->isTempoText());
    m_score->staff(0)->part()->setShow(false);
    m_score->doLayout();
    ASSERT_FALSE(m_score->staff(0)->show());
    ASSERT_TRUE(m_score->staff(1)->show());
    ASSERT_TRUE(tempo->systemFlag());
    ASSERT_TRUE(tempo->findAncestor(ElementType::SYSTEM));
    tempo->setVisible(false);

    //! [WHEN] Selecting it
    m_notation->interaction()->select({ tempo }, SelectType::SINGLE);
    ASSERT_TRUE(tempo->selected());

    //! [THEN] It is painted like the one of the shown staff
    EXPECT_TRUE(interactionBounds());
}
