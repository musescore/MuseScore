/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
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

#include "notationviewinputcontroller.h"

#include <algorithm>
#include <map>
#include <set>

#include <QKeySequence>
#include <QtMath>

#include "defer.h"
#include "log.h"

#include "abstractelementpopupmodel.h"

#include "engraving/dom/drumset.h"
#include "engraving/dom/fret.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/shadownote.h"
#include "engraving/dom/staff.h"

#include "notation/inotation.h"
#include "notation/inotationelements.h" // IWYU pragma: keep
#include "notation/inotationnoteinput.h"
#include "notation/inotationpainting.h" // IWYU pragma: keep
#include "notation/inotationselection.h"
#include "notation/inotationstyle.h"
#include "notation/inotationviewstate.h" // IWYU pragma: keep

#include "notation/notationcommands.h"
#include "notationscene/internal/qt/qtconvert.h"
#include "playback/playbackcommands.h"

using namespace muse::rcommand;
using namespace mu;
using namespace mu::notation;
using namespace mu::engraving;

static constexpr int PIXELSSTEPSFACTOR = 5;

static bool seekAllowed(const mu::engraving::EngravingItem* element)
{
    if (!element) {
        return false;
    }

    static const ElementTypeSet ALLOWED_TYPES {
        ElementType::NOTE,
        ElementType::REST,
        ElementType::MMREST,
        ElementType::MEASURE,
        ElementType::BAR_LINE
    };

    return muse::contains(ALLOWED_TYPES, element->type());
}

NotationViewInputController::NotationViewInputController(IControlledView* view, const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx), m_view(view)
{
}

NotationViewInputController::~NotationViewInputController()
{
}

void NotationViewInputController::init()
{
    m_possibleZoomPercentages = configuration()->possibleZoomPercentageList();

    if (!m_readonly) {
        commandsController()->setViewController(this);

        onNotationChanged();
        projectSession()->currentNotationChanged().onNotify(this, [this]() {
            onNotationChanged();
        });

        playbackController()->isScrubbingChanged().onNotify(this, [this]() {
            onScrubbingChanged();
        });
    }
}

void NotationViewInputController::onScrubbingChanged()
{
    if (!playbackController()->isScrubbing()) {
        m_view->setHoverTrackingEnabled(false);
        m_view->setViewCursor(ViewCursor::Default);
        return;
    }

    m_scrubShortcutKeys.clear();
    m_scrubShortcutModifiers = {};

    //! NOTE The shortcut that started the scrub is the one whose modifiers are held now
    //! (if several shortcuts are assigned, the keys of the others are not part of it)
    std::vector<QKeyCombination> combinations;
    for (const std::string& sequence : commandShortcutsRegister()->shortcut(playback::SCRUB_COMMAND).sequences) {
        const QKeySequence keySequence = QKeySequence::fromString(QString::fromStdString(sequence), QKeySequence::PortableText);
        if (!keySequence.isEmpty()) {
            combinations.push_back(keySequence[0]);
        }
    }

    const engraving::KeyboardModifiers heldModifiers = m_view->keyboardModifiers();
    const bool anyMatches = std::any_of(combinations.cbegin(), combinations.cend(), [heldModifiers](const QKeyCombination& c) {
        return fromQtModifiers(c.keyboardModifiers()) == heldModifiers;
    });

    for (const QKeyCombination& combination : combinations) {
        const engraving::KeyboardModifiers modifiers = fromQtModifiers(combination.keyboardModifiers());
        if (anyMatches && modifiers != heldModifiers) {
            continue;
        }

        m_scrubShortcutKeys.insert(combination.key());
        m_scrubShortcutModifiers |= modifiers;
    }

    //! NOTE The scrub follows the mouse pointer, also when it does not hover the score
    m_view->setHoverTrackingEnabled(true);
    m_view->setViewCursor(ViewCursor::Scrub);

    if (const std::optional<PointF> pos = m_view->pointerPosition()) {
        scrubAtPosition(m_view->toLogical(pos.value()));
    }
}

void NotationViewInputController::viewDeactivated()
{
    //! NOTE The release of the scrub shortcut may be missed when the focus moves elsewhere
    if (!m_readonly && playbackController()->isScrubbing()) {
        playbackController()->stopScrub();
    }
}

bool NotationViewInputController::isScrubShortcutKeyReleased(const KeyEvent& event) const
{
    static const std::map<int, engraving::KeyboardModifier> MODIFIER_KEYS {
        { engraving::Key_Shift, engraving::ShiftModifier },
        { engraving::Key_Control, engraving::ControlModifier },
        { engraving::Key_Alt, engraving::AltModifier },
        { engraving::Key_Meta, engraving::MetaModifier },
    };

    //! NOTE Without a known shortcut, the release of any key stops the scrub
    if (m_scrubShortcutKeys.empty()) {
        return true;
    }

    const int key = event.key;

    auto it = MODIFIER_KEYS.find(key);
    if (it != MODIFIER_KEYS.end()) {
        return m_scrubShortcutModifiers.testFlag(it->second);
    }

    return muse::contains(m_scrubShortcutKeys, key);
}

void NotationViewInputController::scrubAtPosition(const PointF& logicalPos)
{
    const INotationPtr notation = currentNotation();
    const mu::engraving::Score* score = notation ? notation->elements()->msScore() : nullptr;
    if (!score) {
        return;
    }

    mu::engraving::staff_idx_t staffIdx = 0;
    mu::engraving::Measure* measure = score->pos2measure(logicalPos, &staffIdx, nullptr, nullptr, nullptr);
    if (!measure) {
        return;
    }

    //! NOTE The segment is searched on all the staves, so that the changes of every instrument are heard
    const double x = logicalPos.x() - measure->canvasPos().x();
    const mu::engraving::Segment* segment = measure->searchSegment(x, mu::engraving::SegmentType::ChordRest, 0, score->ntracks());
    if (!segment) {
        return;
    }

    playbackController()->scrubAt(segment->tick());
}

void NotationViewInputController::deinit()
{
    if (commandsController()->viewController() == this) {
        commandsController()->setViewController(nullptr);
    }
}

void NotationViewInputController::onNotationChanged()
{
    INotationPtr currNotation = currentNotation();
    if (!currNotation) {
        return;
    }

    currNotation->interaction()->selectionChanged().onNotify(this, [this]() {
        const INotationPtr notation = currentNotation();
        if (!notation) {
            return;
        }

        const EngravingItem* selectedItem = notation->interaction()->selection()->element();
        ElementType type = selectedItem ? selectedItem->type() : ElementType::INVALID;

        bool noChanges = selectedItem && m_prevSelectedElement == selectedItem;
        m_prevSelectedElement = selectedItem;

        if (noChanges) {
            return;
        }

        m_view->hideContextMenu();
        m_view->hideElementPopup();

        if (!(m_pressedButtons & engraving::RightButton)
            && AbstractElementPopupModel::hasElementEditPopup(selectedItem)) {
            m_view->showElementPopup(type);
        }
    }, Asyncable::Mode::SetReplace /* FIXME */);

    currNotation->interaction()->textEditingStarted().onNotify(this, [this] {
        const INotationPtr notation = currentNotation();
        if (!notation) {
            return;
        }

        m_view->hideContextMenu();

        const TextBase* item = notation->interaction()->editedText();
        if (AbstractElementPopupModel::hasTextStylePopup(item) && item->selected()) {
            static const std::set<ElementType> TYPES_NEEDING_STAFF {
                ElementType::LYRICS,
                ElementType::FINGERING,
                ElementType::STICKING,
                ElementType::HARMONY,
                ElementType::FIGURED_BASS
            };
            const bool needToSeeStaffWhileEnteringText = muse::contains(TYPES_NEEDING_STAFF, item->type());
            if (!needToSeeStaffWhileEnteringText || !item->empty()) {
                m_view->showElementPopup(item->type());
                return;
            }
        }

        if (item->isDynamic()) {
            m_view->showElementPopup(item->type());
            return;
        }

        m_view->hideElementPopup();
    }, Asyncable::Mode::SetReplace /* FIXME */);

    currNotation->interaction()->textEditingChanged().onNotify(this, [this] {
        const INotationPtr notation = currentNotation();
        if (!notation) {
            return;
        }

        if (!notation->interaction()->isTextEditingStarted()) {
            return;
        }

        const TextBase* item = notation->interaction()->editedText();
        if (AbstractElementPopupModel::hasTextStylePopup(item) && item->cursor()->hasSelection() && item->selected()) {
            m_view->showElementPopup(item->type());
        }
    }, Asyncable::Mode::SetReplace /* FIXME */);

    currNotation->interaction()->textEditingEnded().onReceive(this, [this](const TextBase*) {
        m_view->hideElementPopup(PopupModelType::TYPE_TEXT);
    }, Asyncable::Mode::SetReplace /* FIXME */);
}

void NotationViewInputController::initZoom()
{
    IF_ASSERT_FAILED(currentNotation()) {
        return;
    }

    ZoomType defaultZoomType = configuration()->defaultZoomType();

    currentNotation()->viewState()->setZoomType(defaultZoomType);

    switch (defaultZoomType) {
    case ZoomType::Percentage:
        doSetZoom(configuration()->defaultZoom(), {});
        break;
    case ZoomType::PageWidth:
        doZoomToPageWidth();
        break;
    case ZoomType::WholePage:
        doZoomToWholePage();
        break;
    case ZoomType::TwoPages:
        doZoomToTwoPages();
        break;
    }

    currentNotation()->viewState()->setMatrixInited(true);
}

void NotationViewInputController::initCanvasPos()
{
    RectF notationContentRect = m_view->notationContentRect();
    double totalScoreWidth = notationContentRect.width();
    double totalScoreHeight = notationContentRect.height();

    double curScaling = m_view->currentScaling();
    double viewWidth = m_view->width() / curScaling;
    double viewHeight = m_view->height() / curScaling;

    const double canvasMargin = MScore::horizontalPageGapOdd;

    bool centerHorizontally = totalScoreWidth < viewWidth - 2 * canvasMargin;
    bool centerVertically = totalScoreHeight < viewHeight - 2 * canvasMargin;

    double xMove = centerHorizontally ? 0.5 * (viewWidth - totalScoreWidth) : canvasMargin;
    double yMove = centerVertically ? 0.5 * (viewHeight - totalScoreHeight) : canvasMargin;

    m_view->moveCanvas(xMove, yMove);
}

void NotationViewInputController::updateZoomAfterSizeChange()
{
    IF_ASSERT_FAILED(currentNotation()) {
        return;
    }

    switch (currentNotation()->viewState()->zoomType().val) {
    case ZoomType::Percentage:
        break;
    case ZoomType::PageWidth:
        doZoomToPageWidth();
        break;
    case ZoomType::WholePage:
        doZoomToWholePage();
        break;
    case ZoomType::TwoPages:
        doZoomToTwoPages();
        break;
    }
}

bool NotationViewInputController::readonly() const
{
    return m_readonly;
}

void NotationViewInputController::setReadonly(bool readonly)
{
    m_readonly = readonly;
}

INotationPtr NotationViewInputController::currentNotation() const
{
    return projectSession()->currentNotation();
}

INotationStylePtr NotationViewInputController::notationStyle() const
{
    return currentNotation() ? currentNotation()->style() : nullptr;
}

INotationInteractionPtr NotationViewInputController::viewInteraction() const
{
    return m_view->notationInteraction();
}

const INotationInteraction::HitElementContext& NotationViewInputController::hitElementContext() const
{
    return viewInteraction()->hitElementContext();
}

void NotationViewInputController::zoomIn()
{
    int maxIndex = m_possibleZoomPercentages.size() > 0 ? m_possibleZoomPercentages.size() - 1 : 0;
    int currentIndex = std::min(currentZoomIndex() + 1, maxIndex);
    int zoom = m_possibleZoomPercentages[currentIndex];
    doSetZoom(zoom, findZoomFocusPoint());
}

void NotationViewInputController::zoomOut()
{
    int currentIndex = std::max(currentZoomIndex() - 1, 0);
    int zoom = m_possibleZoomPercentages[currentIndex];
    doSetZoom(zoom, findZoomFocusPoint());
}

PointF NotationViewInputController::findZoomFocusPoint() const
{
    double resultX = 0.0;
    double resultY = 0.0;

    INotationSelectionPtr selection = m_view->notationInteraction()->selection();

    if (selection->isNone()) {
        // No selection: zoom at the center of the view
        resultX = m_view->width() / 2;
        resultY = m_view->height() / 2;
    } else {
        // Selection: zoom at the center of the selection
        PointF result = m_view->fromLogical(selection->canvasBoundingRect().center());
        resultX = result.x();
        resultY = result.y();
    }

    return PointF(std::clamp(resultX, 0.0, m_view->width()),
                  std::clamp(resultY, 0.0, m_view->height()));
}

void NotationViewInputController::zoomToPageWidth()
{
    IF_ASSERT_FAILED(currentNotation()) {
        return;
    }

    currentNotation()->viewState()->setZoomType(ZoomType::PageWidth);
    doZoomToPageWidth();
}

void NotationViewInputController::doZoomToPageWidth()
{
    if (!notationStyle()) {
        return;
    }

    qreal pageWidth = notationStyle()->styleValue(mu::engraving::Sid::pageWidth).toDouble() * mu::engraving::DPI
                      + 2 * MScore::horizontalPageGapOdd;
    double viewWidth = m_view->width();

    qreal scale = viewWidth / pageWidth;
    setScaling(scale, PointF(), false);
}

void NotationViewInputController::zoomToWholePage()
{
    IF_ASSERT_FAILED(currentNotation()) {
        return;
    }

    currentNotation()->viewState()->setZoomType(ZoomType::WholePage);
    doZoomToWholePage();
}

void NotationViewInputController::doZoomToWholePage()
{
    if (!notationStyle()) {
        return;
    }

    qreal pageWidth = notationStyle()->styleValue(mu::engraving::Sid::pageWidth).toDouble() * mu::engraving::DPI
                      + 2 * MScore::horizontalPageGapOdd;
    qreal pageHeight = notationStyle()->styleValue(mu::engraving::Sid::pageHeight).toDouble() * mu::engraving::DPI
                       + 2 * MScore::horizontalPageGapOdd;

    double viewWidth = m_view->width();
    double viewHeight = m_view->height();

    qreal pageWidthScale = viewWidth / pageWidth;
    qreal pageHeightScale = viewHeight / pageHeight;

    qreal scale = std::min(pageWidthScale, pageHeightScale);
    setScaling(scale, PointF(), false);
}

void NotationViewInputController::zoomToTwoPages()
{
    IF_ASSERT_FAILED(currentNotation()) {
        return;
    }

    currentNotation()->viewState()->setZoomType(ZoomType::TwoPages);
    doZoomToTwoPages();
}

void NotationViewInputController::doZoomToTwoPages()
{
    if (!notationStyle()) {
        return;
    }

    qreal viewWidth = m_view->width();
    qreal viewHeight = m_view->height();
    qreal pageWidth = notationStyle()->styleValue(mu::engraving::Sid::pageWidth).toDouble() * mu::engraving::DPI
                      + 2 * MScore::horizontalPageGapOdd;
    qreal pageHeight = notationStyle()->styleValue(mu::engraving::Sid::pageHeight).toDouble() * mu::engraving::DPI
                       + 2 * MScore::horizontalPageGapOdd;

    qreal pageHeightScale = 0.0;
    qreal pageWidthScale = 0.0;

    if (configuration()->canvasOrientation().val == muse::Orientation::Vertical) {
        constexpr qreal VERTICAL_PAGE_GAP = 5.0;
        pageHeightScale = viewHeight / (pageHeight * 2.0 + VERTICAL_PAGE_GAP);
        pageWidthScale = viewWidth / pageWidth;
    } else {
        constexpr qreal HORIZONTAL_PAGE_GAP = 50.0;
        pageHeightScale = viewHeight / pageHeight;
        pageWidthScale = viewWidth / (pageWidth * 2.0 + HORIZONTAL_PAGE_GAP);
    }

    qreal scale = std::min(pageHeightScale, pageWidthScale);
    setScaling(scale, PointF(), false);
}

int NotationViewInputController::currentZoomIndex() const
{
    for (int index = 0; index < m_possibleZoomPercentages.size(); ++index) {
        if (m_possibleZoomPercentages[index] >= currentZoomPercentage()) {
            return index;
        }
    }

    return m_possibleZoomPercentages.isEmpty() ? 0 : m_possibleZoomPercentages.size() - 1;
}

int NotationViewInputController::currentZoomPercentage() const
{
    return zoomPercentageFromScaling(m_view->currentScaling());
}

void NotationViewInputController::setScaling(qreal scaling, const PointF& pos, bool overrideZoomType)
{
    qreal minScaling = scalingFromZoomPercentage(m_possibleZoomPercentages.first());
    qreal maxScaling = scalingFromZoomPercentage(m_possibleZoomPercentages.last());
    qreal correctedScaling = std::clamp(scaling, minScaling, maxScaling);

    m_view->setScaling(correctedScaling, pos, overrideZoomType);
}

void NotationViewInputController::setZoom(int zoomPercentage)
{
    doSetZoom(zoomPercentage, findZoomFocusPoint());
}

void NotationViewInputController::doSetZoom(int zoomPercentage, const PointF& pos)
{
    int minZoom = m_possibleZoomPercentages.first();
    int maxZoom = m_possibleZoomPercentages.last();
    int correctedZoom = std::clamp(zoomPercentage, minZoom, maxZoom);

    qreal scaling = scalingFromZoomPercentage(correctedZoom);
    m_view->setScaling(scaling, pos);
}

qreal NotationViewInputController::scalingFromZoomPercentage(int zoomPercentage) const
{
    return contextConfiguration()->scalingFromZoomPercentage(zoomPercentage);
}

int NotationViewInputController::zoomPercentageFromScaling(qreal scaling) const
{
    return contextConfiguration()->zoomPercentageFromScaling(scaling);
}

void NotationViewInputController::setViewMode(ViewMode viewMode)
{
    auto notation = projectSession()->currentNotation();
    if (notation) {
        notation->viewState()->setViewMode(viewMode);
        notation->painting()->setViewMode(viewMode);
    }
}

void NotationViewInputController::openContextMenuOfSelection()
{
    m_view->showContextMenu(selectionType(), m_view->fromLogical(selectionElementPos()));
}

constexpr qreal scrollStep = .8;
constexpr qreal notationScreenPadding = 25.0;

void NotationViewInputController::moveScreen(int direction)
{
    auto notation = currentNotation();
    if (!notation || muse::RealIsNull(m_view->width())) {
        return;
    }
    auto scale = m_view->currentScaling();
    if (notation->viewMode() == ViewMode::LINE) {
        m_view->moveCanvasHorizontal(m_view->width() * direction * scrollStep / scale);
    } else {
        auto offset = m_view->toLogical(PointF());
        auto rect = m_view->notationContentRect();
        if (direction > 0 && offset.y() <= 0.0) {
            if (offset.x() >= -notationScreenPadding) {
                m_view->moveCanvas(m_view->width() * direction * scrollStep / scale,
                                   offset.y() - notationScreenPadding - (rect.height() - m_view->height() / scale));
            }
        } else if (direction < 0 && offset.y() >= (rect.height() - m_view->height() / scale)) {
            auto dx = m_view->width() * direction * scrollStep / scale;
            if (offset.x() < rect.width() + notationScreenPadding + dx) {
                m_view->moveCanvas(dx, offset.y() + notationScreenPadding);
            }
        } else {
            m_view->moveCanvasVertical(m_view->height() * direction * scrollStep / scale);
        }
    }
}

void NotationViewInputController::movePage(int direction)
{
    auto notation = currentNotation();
    if (!notation) {
        return;
    }
    if (notation->viewMode() != ViewMode::PAGE) {
        moveScreen(direction);
        return;
    }
    Page* page = notation->elements()->msScore()->pages().back();
    if (configuration()->canvasOrientation().val == muse::Orientation::Vertical) {
        qreal offset = std::min((page->height() + notationScreenPadding) * direction,
                                m_view->toLogical(PointF()).y() + notationScreenPadding);
        m_view->moveCanvasVertical(offset);
    } else {
        qreal offset = std::min((page->width() + notationScreenPadding) * direction,
                                m_view->toLogical(PointF()).x() + notationScreenPadding);
        m_view->moveCanvasHorizontal(offset);
    }
}

void NotationViewInputController::nextScreen()
{
    moveScreen(-1);
}

void NotationViewInputController::previousScreen()
{
    moveScreen(1);
}

void NotationViewInputController::nextPage()
{
    movePage(-1);
}

void NotationViewInputController::previousPage()
{
    movePage(1);
}

void NotationViewInputController::startOfScore()
{
    auto offset = m_view->toLogical(PointF());
    m_view->moveCanvas(offset.x() + notationScreenPadding, offset.y() + notationScreenPadding);
}

void NotationViewInputController::endOfScore()
{
    auto notation = currentNotation();
    if (!notation) {
        return;
    }
    mu::engraving::MeasureBase* lastMeasure = notation->elements()->msScore()->lastMeasureMM();
    auto lmRect = lastMeasure->canvasBoundingRect();
    auto scale = m_view->currentScaling();
    qreal desiredX = std::max(-notationScreenPadding, lmRect.right() + notationScreenPadding - m_view->width() / scale);
    qreal desiredY = std::max(-notationScreenPadding, lmRect.bottom()
                              + lastMeasure->score()->style().styleD(mu::engraving::Sid::spatium) * 5 - m_view->height() / scale);
    auto offset = m_view->toLogical(PointF());
    m_view->moveCanvas(offset.x() - desiredX, offset.y() - desiredY);
}

void NotationViewInputController::pinchToZoom(qreal scaleFactor, const PointF& pos)
{
    double scale = m_view->currentScaling() * scaleFactor;
    setScaling(scale, pos);
}

void NotationViewInputController::wheelEvent(const WheelEvent& event)
{
    const muse::Point pixelsScrolled = event.pixelDelta;
    const muse::Point stepsScrolled = event.angleDelta;
    const bool hasPixelsScrolled = pixelsScrolled.x() != 0 || pixelsScrolled.y() != 0;
    const bool hasStepsScrolled = stepsScrolled.x() != 0 || stepsScrolled.y() != 0;

    int dx = 0;
    int dy = 0;
    qreal stepsX = 0.0;
    qreal stepsY = 0.0;

    if (hasPixelsScrolled) {
        dx = pixelsScrolled.x();
        dy = pixelsScrolled.y();
        stepsX = dx / static_cast<qreal>(PIXELSSTEPSFACTOR);
        stepsY = dy / static_cast<qreal>(PIXELSSTEPSFACTOR);
    } else if (hasStepsScrolled) {
        dx = (stepsScrolled.x() * qMax(2.0, m_view->width() / 10.0)) / static_cast<qreal>(WheelEvent::DefaultDeltasPerStep);
        dy = (stepsScrolled.y() * qMax(2.0, m_view->height() / 10.0)) / static_cast<qreal>(WheelEvent::DefaultDeltasPerStep);
        stepsX = static_cast<qreal>(stepsScrolled.x()) / static_cast<qreal>(WheelEvent::DefaultDeltasPerStep);
        stepsY = static_cast<qreal>(stepsScrolled.y()) / static_cast<qreal>(WheelEvent::DefaultDeltasPerStep);
    }

    engraving::KeyboardModifiers keyState = event.modifiers;

    // Windows touch pad pinches also execute this
    if (keyState & engraving::ControlModifier) {
        double zoomSpeed = qPow(2.0, 1.0 / configuration()->mouseZoomPrecision());
        qreal absSteps = sqrt(stepsX * stepsX + stepsY * stepsY) * (stepsY > -stepsX ? 1 : -1);
        double scale = m_view->currentScaling() * qPow(zoomSpeed, absSteps);
        setScaling(scale, event.position);
    } else {
        qreal correction = 1.0 / m_view->currentScaling();
        if (keyState & engraving::ShiftModifier) {
            int abs = sqrt(dx * dx + dy * dy) * (dy > -dx ? 1 : -1);
            m_view->moveCanvasHorizontal(abs * correction);
        } else {
            m_view->moveCanvas(dx * correction, dy * correction);
        }
    }
}

void NotationViewInputController::mousePressEvent(const PointerEvent& event)
{
    if (!m_readonly && playbackController()->isScrubbing()) {
        playbackController()->stopScrub();
    }

    m_pressedButtons = event.buttons;
    PointF logicPos = m_view->toLogical(event.position);
    const engraving::MouseButton button = event.button;

    m_mouseDownInfo = {
        /*.dragAction =*/ MouseDownInfo::Other,
        /*.physicalBeginPoint =*/ event.position,
        /*.logicalBeginPoint =*/ logicPos
    };

    m_shouldStartEditOnLeftClickRelease = false;
    m_ignoreNextMouseContextMenuEvent = false;

    // When using MiddleButton, just start moving the canvas
    if (button == engraving::MiddleButton) {
        return;
    }

    EngravingItem* hitElement = nullptr;
    staff_idx_t hitStaffIndex = muse::nidx;

    if (!m_readonly) {
        INotationInteraction::HitElementContext context;
        context.element = viewInteraction()->hitElement(logicPos, hitWidth());
        context.staff = viewInteraction()->hitStaff(logicPos);
        viewInteraction()->setHitElementContext(context);

        hitElement = context.element;
        hitStaffIndex = context.staff ? context.staff->idx() : muse::nidx;
    }

    // note enter mode
    if (m_view->isNoteEnterMode()) {
        handleClickInNoteInputMode(event);
        return;
    }

    // triple click
    if (isTripleClickPending()) {
        if (viewInteraction()->isTextEditingStarted()) {
            viewInteraction()->selectText(mu::engraving::SelectTextType::All);
            return;
        }
    }

    if (playbackController()->isPlaying()) {
        playbackController()->seekElement(hitElement);
        return;
    }

    ClickContext ctx;
    ctx.logicClickPos = logicPos;
    ctx.hitElement = hitElement;
    ctx.hitStaff = hitStaffIndex;
    ctx.isHitGrip = viewInteraction()->isHitGrip(logicPos);
    ctx.event = &event;

    // Grip
    bool consumed = mousePress_considerGrip(ctx);
    if (consumed) {
        return;
    }

    // End editing
    if (!ctx.hitElement) {
        viewInteraction()->endEditElement();
    }

    // Drag outgoing: element
    consumed = mousePress_considerDragOutgoingElement(ctx);
    if (consumed) {
        return;
    }

    // Drag outgoing: range
    consumed = mousePress_considerDragOutgoingRange(ctx);
    if (consumed) {
        return;
    }

    // Alt+click to paste range
    consumed = mousePress_considerStartPasteRangeOnRelease(ctx);
    if (consumed) {
        return;
    }

    // Select
    mousePress_considerSelect(ctx);

    // Seek
    mousePress_seekSelection(ctx);

    // Misc
    if (button == engraving::LeftButton) {
        handleLeftClick(ctx);
    } else if (button == engraving::RightButton) {
        handleRightClick();
    }
}

void NotationViewInputController::handleClickInNoteInputMode(const PointerEvent& event)
{
    const PointF logicPos = m_view->toLogical(event.position);

    if (event.button == engraving::RightButton) {
        m_ignoreNextMouseContextMenuEvent = true;
        muse::rcommand::CommandQuery query(SCREEN_REMOVE_NOTE_COMMAND);
        query.set("pos_x", muse::Val(logicPos.x()));
        query.set("pos_y", muse::Val(logicPos.y()));
        commandDispatcher()->dispatch(query);
    } else {
        const engraving::KeyboardModifiers keyState = event.modifiers;
        const bool replace = keyState & engraving::ShiftModifier;
        const bool insert = keyState & engraving::ControlModifier;

        muse::rcommand::CommandQuery query(SCREEN_PUT_NOTE_COMMAND);
        query.set("pos_x", muse::Val(logicPos.x()));
        query.set("pos_y", muse::Val(logicPos.y()));
        query.set("replace", replace);
        query.set("insert", insert);
        commandDispatcher()->dispatch(query);
    }
}

bool NotationViewInputController::mousePress_considerGrip(const ClickContext& ctx)
{
    if (ctx.isHitGrip && ctx.event->button == engraving::LeftButton) {
        viewInteraction()->startEditGrip(ctx.logicClickPos);
        return true;
    } else if (viewInteraction()->isGripEditStarted()) {
        viewInteraction()->endEditGrip();
    }

    return false;
}

bool NotationViewInputController::mousePress_considerDragOutgoingElement(const ClickContext& ctx)
{
    if (ctx.event->button != engraving::LeftButton
        || ctx.event->modifiers != (engraving::ShiftModifier | engraving::ControlModifier)) {
        return false;
    }

    if (!ctx.hitElement || !viewInteraction()->isOutgoingDragElementAllowed(ctx.hitElement)) {
        return false;
    }

    viewInteraction()->select({ ctx.hitElement }, SelectType::SINGLE, ctx.hitStaff);
    playbackController()->seekElement(ctx.hitElement);
    m_mouseDownInfo.dragAction = MouseDownInfo::DragOutgoingElement;

    return true;
}

bool NotationViewInputController::mousePress_considerStartPasteRangeOnRelease(const ClickContext& ctx)
{
    // Check if this is a left click with Alt modifier
    if (ctx.event->button != engraving::LeftButton || !(ctx.event->modifiers & engraving::AltModifier)) {
        return false;
    }

    // Check if we have a range selection that can be copied
    const INotationSelectionPtr selection = viewInteraction()->selection();
    if (!selection->isRange() || !selection->canCopy()) {
        return false;
    }

    const INotationSelectionRangePtr range = selection->range();
    const Fraction sourceTick = range->startTick();
    const Fraction tickLength = range->endTick() - range->startTick();
    const engraving::staff_idx_t sourceStaffIdx = range->startStaffIndex();
    const size_t numStaves = range->endStaffIndex() - range->startStaffIndex();

    const bool started = viewInteraction()->startDropRange(sourceTick, tickLength, sourceStaffIdx, numStaves,
                                                           /*preserveMeasureAlignment=*/ true);
    if (!started) {
        return false;
    }

    m_mouseDownInfo.dragAction = MouseDownInfo::PasteRangeOnRelease;

    const bool canDrop = viewInteraction()->updateDropRange(ctx.logicClickPos);
    m_view->setViewCursor(canDrop ? ViewCursor::DragCopy : ViewCursor::Forbidden);

    return true;
}

void NotationViewInputController::mousePress_considerSelect(const ClickContext& ctx)
{
    if (!ctx.hitElement) {
        return;
    }

    m_hitElementWasAlreadySingleSelected = ctx.hitElement == viewInteraction()->selection()->element();

    if (ctx.event->button == engraving::LeftButton) {
        if (ctx.event->modifiers & engraving::ControlModifier) {
            const std::vector<EngravingItem*> overlappingHitElements = viewInteraction()->hitElements(ctx.logicClickPos, hitWidth());
            if (overlappingHitElements.size() > 1) {
                cycleOverlappingHitElements(overlappingHitElements, ctx.hitStaff, ctx.event->modifiers);
                return;
            }
        }
    } else if (ctx.event->button == engraving::RightButton) {
        if (ctx.hitElement->selected()) {
            return;
        }
    }

    SelectType selectType = SelectType::SINGLE;
    if (ctx.event->modifiers & engraving::ShiftModifier) {
        selectType = SelectType::RANGE;
    } else if (ctx.event->modifiers & engraving::ControlModifier) {
        selectType = SelectType::ADD;
    } else {
        const INotationSelectionPtr selection = viewInteraction()->selection();

        if (selection->isRange()
            && (selection->range()->containsItem(ctx.hitElement, ctx.hitStaff)
                || selection->range()->containsPoint(ctx.logicClickPos))) {
            m_shouldSelectOnLeftClickRelease = true;
            return;
        } else if (ctx.hitElement->selected()) {
            if (selection->elements().size() > 1) {
                m_shouldSelectOnLeftClickRelease = true;
            }
            return;
        }
    }

    viewInteraction()->select({ ctx.hitElement }, selectType, ctx.hitStaff, ctx.event->modifiers);
}

void NotationViewInputController::mousePress_seekSelection(const ClickContext& ctx)
{
    const INotationSelectionPtr selection = viewInteraction()->selection();
    const std::vector<EngravingItem*>& elements = selection->elements();
    if (elements.empty()) {
        return;
    }

    if (!selection->isRange()) {
        playbackController()->seekElement(elements.back());
        return;
    }

    EngravingItem* elementToSeek = ctx.hitElement;

    for (EngravingItem* element: elements) {
        if (!element || element == elementToSeek) {
            continue;
        }

        if (!seekAllowed(element)) {
            continue;
        }

        if (elementToSeek && elementToSeek->tick() <= element->tick()) {
            continue;
        }

        elementToSeek = element;
    }

    playbackController()->seekElement(elementToSeek);
}

void NotationViewInputController::cycleOverlappingHitElements(const std::vector<EngravingItem*>& hitElements,
                                                              staff_idx_t hitStaffIndex, engraving::KeyboardModifiers modifiers)
{
    const size_t numHitElements = hitElements.size();
    size_t currTop = numHitElements - 1;
    EngravingItem* e = hitElements[currTop];
    std::set<EngravingItem*> selectedAtPosition;
    bool found = false;

    // e is the topmost element in stacking order,
    // but we want to replace it with "first non-measure element after a selected element"
    // (if such an element exists)
    for (size_t i = 0; i <= numHitElements; ++i) {
        if (found) {
            e = hitElements[currTop];
            if (!e->isMeasure()) {
                break;
            }
        } else if (hitElements[currTop]->selected()) {
            found = true;
            selectedAtPosition.emplace(hitElements[currTop]);
            e = nullptr;
        }
        currTop = (currTop + 1) % numHitElements;
    }

    if (e && !e->selected()) {
        for (EngravingItem* selectedElem : selectedAtPosition) {
            selectedElem->score()->deselect(selectedElem);
        }
        viewInteraction()->select({ e }, SelectType::ADD, hitStaffIndex, modifiers);
    }
}

bool NotationViewInputController::mousePress_considerDragOutgoingRange(const ClickContext& ctx)
{
    if (ctx.event->button != engraving::LeftButton) {
        return false;
    }

    if (!ctx.hitElement || ctx.hitElement->isMeasure()) {
        const INotationSelectionPtr selection = viewInteraction()->selection();

        if (selection->isRange() && selection->range()->containsPoint(ctx.logicClickPos)) {
            m_mouseDownInfo.dragAction = MouseDownInfo::DragOutgoingRange;
            return true;
        }
    }

    return false;
}

void NotationViewInputController::handleLeftClick(const ClickContext& ctx)
{
    if (!ctx.hitElement || !ctx.hitElement->selected()) {
        return;
    }

    // If it is the only selected element, start editing if needed
    if (ctx.hitElement == viewInteraction()->selection()->element()
        && ctx.hitElement->needStartEditingAfterSelecting()) {
        viewInteraction()->startEditElement(ctx.hitElement);
    }

    if (ctx.hitElement->isPlayable()) {
        playbackController()->playElements({ ctx.hitElement });
    }

    if (viewInteraction()->isTextSelected()) {
        updateTextCursorPosition();
    }
}

void NotationViewInputController::handleRightClick()
{
    m_mouseDownInfo.dragAction = MouseDownInfo::Nothing;

    // See also AbstractNotationPaintView::event for context menu event handling
}

bool NotationViewInputController::startTextEditingAllowed() const
{
    INotationInteractionPtr interaction = viewInteraction();
    return interaction->isTextSelected() && !interaction->isTextEditingStarted();
}

void NotationViewInputController::updateTextCursorPosition()
{
    if (viewInteraction()->isTextEditingStarted()) {
        viewInteraction()->changeTextCursorPosition(m_mouseDownInfo.logicalBeginPoint);

        // Show text style popup
        const TextBase* item = viewInteraction()->editedText();
        if (AbstractElementPopupModel::hasTextStylePopup(item)
            && (!item->isLyrics() || !item->empty()) && item->selected()) {
            m_view->showElementPopup(item->type());
        }
    }
}

bool NotationViewInputController::tryPercussionShortcut(const KeyEvent& event)
{
    INotationNoteInputPtr noteInput = viewInteraction()->noteInput();
    const mu::engraving::Drumset* drumset = noteInput ? noteInput->state().drumset() : nullptr;
    if (!drumset) {
        return false;
    }

    const QKeyCombination noModifiers(Qt::Key(event.key));
    const int pitchToWrite = drumset->pitchForShortcut(QKeySequence(noModifiers).toString());
    if (pitchToWrite < 0) {
        return false;
    }

    const engraving::KeyboardModifiers mods = event.modifiers;
    NoteAddingMode addingMode = NoteAddingMode::NextChord;

    if (mods & engraving::ShiftModifier
        && (mods & engraving::ControlModifier || mods & engraving::MetaModifier)) {
        addingMode = NoteAddingMode::InsertChord;
    } else if (mods & engraving::ShiftModifier) {
        addingMode = NoteAddingMode::CurrentChord;
    } else if (mods & ~engraving::NoModifier) {
        // Not a supported modifier combination...
        return false;
    }

    commandDispatcher()->dispatch(AddDrumNoteCommand { pitchToWrite, addingMode });

    return true;
}

void NotationViewInputController::mouseMoveEvent(const PointerEvent& event)
{
    m_pressedButtons = event.buttons;
    if (m_mouseDownInfo.dragAction == MouseDownInfo::Nothing) {
        return;
    }

    const PointF physicalDragDelta = event.position - m_mouseDownInfo.physicalBeginPoint;

    const bool isDragStarted = m_isCanvasDragged
                               || viewInteraction()->isDragStarted()
                               || m_view->isOutgoingDragStarted();
    if (!isDragStarted) {
        // only start drag operations after a minimum of movement:
        const bool canStartDrag = physicalDragDelta.manhattanLength() > 4;
        if (!canStartDrag) {
            return;
        }
    }

    switch (m_mouseDownInfo.dragAction) {
    case MouseDownInfo::DragOutgoingElement: {
        if (!isDragStarted) {
            const EngravingItem* element = viewInteraction()->hitElementContext().element;
            const PointF hotSpot = m_mouseDownInfo.logicalBeginPoint - element->canvasBoundingRect().topLeft();

            if (const std::optional<OutgoingDrag> drag = viewInteraction()->outgoingDragElement(element)) {
                m_view->startOutgoingDrag(*drag, hotSpot);
            }
        }
        return;
    }
    case MouseDownInfo::DragOutgoingRange: {
        if (!isDragStarted) {
            if (const std::optional<OutgoingDrag> drag = viewInteraction()->outgoingDragRange()) {
                m_view->startOutgoingDrag(*drag, PointF());
            }
        }
        return;
    }
    case MouseDownInfo::PasteRangeOnRelease: {
        const PointF logicPos = m_view->toLogical(event.position);

        std::optional<bool> preserveMeasureAlignment;
        if (physicalDragDelta.manhattanLength() > 4) {
            preserveMeasureAlignment = false;
        }

        const bool canDrop = viewInteraction()->updateDropRange(logicPos, preserveMeasureAlignment);
        m_view->setViewCursor(canDrop ? ViewCursor::DragCopy : ViewCursor::Forbidden);
        return;
    }
    case MouseDownInfo::Nothing:
        return;
    case MouseDownInfo::Other:
        break;
    }

    const engraving::KeyboardModifiers keyState = event.modifiers;

    m_view->hideContextMenu();
    if (!viewInteraction()->isTextEditingStarted()) {
        m_view->hideElementPopup();
    }

    const PointF logicPos = m_view->toLogical(event.position);

    const bool isNoteEnterMode = m_view->isNoteEnterMode();
    const bool isMiddleButton  = (event.buttons & engraving::MiddleButton);
    const bool isDragObjectsAllowed = !(readonly() || isNoteEnterMode || playbackController()->isPlaying() || isMiddleButton);
    if (isDragObjectsAllowed) {
        const EngravingItem* hitElement = hitElementContext().element;

        // drag element
        if ((hitElement && (hitElement->isMovable() || viewInteraction()->isEditingElement()))
            || viewInteraction()->isGripEditStarted()) {
            if (hitElement && !viewInteraction()->isDragStarted()) {
                startDragElements(hitElement->type(), hitElement->offset(), keyState);
            }

            if (viewInteraction()->isGripEditStarted() && !viewInteraction()->isDragStarted()) {
                const EngravingItem* selectedElement = viewInteraction()->selection()->element();
                ElementType type = selectedElement ? selectedElement->type() : ElementType::INVALID;
                startDragElements(type, selectedElement->offset(), keyState);
            }

            DragMode mode = DragMode::BothXY;
            if (keyState & engraving::ShiftModifier) {
                mode = DragMode::OnlyY;
            } else if (keyState & engraving::ControlModifier) {
                mode = DragMode::OnlyX;
            }

            const std::vector<int> oldPitches = pitchesBeingDragged();
            viewInteraction()->drag(m_mouseDownInfo.logicalBeginPoint, logicPos, mode, keyState);

            if (!oldPitches.empty() && oldPitches != pitchesBeingDragged()) {
                playbackController()->playElements(m_notesBeingDragged);
            }

            return;
        } else if (hitElement == nullptr && (keyState & engraving::ShiftModifier)) {
            if (!viewInteraction()->isDragStarted()) {
                viewInteraction()->startDrag(std::vector<EngravingItem*>(), PointF(), [](const EngravingItem*) { return false; }, keyState);
            }
            viewInteraction()->drag(m_mouseDownInfo.logicalBeginPoint, logicPos, DragMode::BothXY, keyState);

            return;
        }
    }

    // move canvas
    if (!isNoteEnterMode || isMiddleButton) {
        const PointF logicalDragDelta = logicPos - m_mouseDownInfo.logicalBeginPoint;
        m_view->moveCanvas(logicalDragDelta.x(), logicalDragDelta.y());

        m_isCanvasDragged = true;
    }
}

void NotationViewInputController::startDragElements(ElementType elementsType, const PointF& elementsOffset,
                                                    engraving::KeyboardModifiers modifiers)
{
    if (elementsType == ElementType::INVALID) {
        return;
    }

    const std::vector<EngravingItem*>& elements = viewInteraction()->selection()->elements();
    if (elements.empty()) {
        return;
    }

    bool isFilterType = viewInteraction()->selection()->isRange();
    auto isDraggable = [isFilterType, elementsType](const EngravingItem* element) {
        return element && element->selected() && (!isFilterType || elementsType == element->type());
    };

    viewInteraction()->startDrag(elements, elementsOffset, isDraggable, modifiers);

    if (!viewInteraction()->isDragStarted()) {
        return;
    }

    for (const EngravingItem* item : elements) {
        if (item->isNote()) {
            m_notesBeingDragged.push_back(item);
        }
    }
}

void NotationViewInputController::mouseReleaseEvent(const PointerEvent& event)
{
    m_pressedButtons = event.buttons;
    if (m_mouseDownInfo.dragAction == MouseDownInfo::Nothing) {
        return;
    }

    INotationInteractionPtr interaction = viewInteraction();
    INotationNoteInputPtr noteInput = interaction->noteInput();
    const EngravingItem* hitElement = hitElementContext().element;

    DEFER {
        m_mouseDownInfo.dragAction = MouseDownInfo::Nothing;
        m_view->setViewCursor(ViewCursor::Default);
    };

    if (m_mouseDownInfo.dragAction == MouseDownInfo::PasteRangeOnRelease) {
        INotationSelectionPtr selection = interaction->selection();
        if (!selection->isRange() || !selection->canCopy()) {
            viewInteraction()->endDrop();
            return;
        }
        muse::ByteArray rangeData = selection->mimeData();
        if (rangeData.empty()) {
            viewInteraction()->endDrop();
            return;
        }
        PointF logicPos = m_view->toLogical(event.position);
        viewInteraction()->dropRange(rangeData, logicPos, false);
        return;
    }

    if (event.modifiers != engraving::ControlModifier && event.modifiers != engraving::ShiftModifier) {
        if (!hitElement && !m_isCanvasDragged && !interaction->isGripEditStarted()
            && !interaction->isDragStarted() && !noteInput->isNoteInputMode()) {
            interaction->clearSelection();
        }
    }

    if (event.button == engraving::LeftButton && event.modifiers == engraving::NoModifier) {
        handleLeftClickRelease(event.position);
    }

    m_isCanvasDragged = false;

    if (interaction->isDragStarted()) {
        bool isDraggingHairpinSegmentStartEndGrip
            = interaction->isGripEditStarted()
              && interaction->selection()->element()
              && interaction->selection()->element()->isHairpinSegment()
              && interaction->isStartEndGripSelected();

        interaction->endDrag();

        // When dragging start or end of hairpin to a note or rest, open dynamic popup
        // Check for note or rest happens in Score::addText which is called through addTextToItem in toggleDynamicPopup
        if (isDraggingHairpinSegmentStartEndGrip) {
            interaction->toggleDynamicPopup();
        }
    }

    if (m_view->isOutgoingDragStarted()) {
        m_view->endOutgoingDrag();
    }

    m_notesBeingDragged.clear();
}

void NotationViewInputController::handleLeftClickRelease(const PointF& releasePoint)
{
    if (m_view->isNoteEnterMode() || playbackController()->isPlaying()) {
        return;
    }

    if (m_shouldStartEditOnLeftClickRelease) {
        muse::rcommand::CommandQuery query(SCREEN_EDIT_ELEMENT_COMMAND);
        query.set("pos_x", muse::Val(m_mouseDownInfo.logicalBeginPoint.x()));
        query.set("pos_y", muse::Val(m_mouseDownInfo.logicalBeginPoint.y()));
        commandDispatcher()->dispatch(query);
        m_shouldStartEditOnLeftClickRelease = false;
        return;
    }

    const INotationInteraction::HitElementContext& ctx = hitElementContext();
    if (!ctx.element) {
        return;
    }

    if (releasePoint != m_mouseDownInfo.physicalBeginPoint) {
        return;
    }

    if (m_shouldSelectOnLeftClickRelease) {
        m_shouldSelectOnLeftClickRelease = false;
        engraving::staff_idx_t staffIndex = ctx.staff ? ctx.staff->idx() : muse::nidx;

        INotationInteractionPtr interaction = viewInteraction();
        interaction->select({ ctx.element }, SelectType::SINGLE, staffIndex);

        if (ctx.element->needStartEditingAfterSelecting()) {
            viewInteraction()->startEditElement(ctx.element);
            return;
        }
    }

    if (!m_hitElementWasAlreadySingleSelected) {
        return;
    }

    // Same element clicked again while it was already selected.
    // Either toggle popup or start text editing.

    if (viewInteraction()->textEditingAllowed(ctx.element)) {
        if (!viewInteraction()->isTextEditingStarted()) {
            viewInteraction()->startEditText(ctx.element, m_mouseDownInfo.logicalBeginPoint);
        }
    } else {
        togglePopupForItemIfSupports(ctx.element);
    }
}

void NotationViewInputController::mouseDoubleClickEvent(const PointerEvent& event)
{
    if (m_view->isNoteEnterMode()) {
        return;
    }

    m_lastDoubleClickTime = std::chrono::steady_clock::now();

    if (viewInteraction()->isTextEditingStarted()) {
        viewInteraction()->selectText(mu::engraving::SelectTextType::Word);
        return;
    }

    EngravingItem* hitElement = hitElementContext().element;
    if (!hitElement) {
        return;
    }

    if (viewInteraction()->textEditingAllowed(hitElement) && !playbackController()->isPlaying()) {
        viewInteraction()->startEditText(hitElement, m_mouseDownInfo.logicalBeginPoint);
        return;
    }

    const engraving::KeyboardModifiers modifiers = event.modifiers;

    std::optional<SelectType> selectType;
    switch (modifiers) {
    case engraving::NoModifier: {
        selectType = SelectType::REPLACE;
        break;
    }
    case engraving::ControlModifier: {
        selectType = SelectType::ADD;
        break;
    }
    default: {
        selectType = std::nullopt;
        break;
    }
    }

    switch (hitElement->type()) {
    case ElementType::INSTRUMENT_NAME: {
        if (modifiers != engraving::NoModifier) {
            break;     // Doesn't support modifiers...
        }
        m_shouldStartEditOnLeftClickRelease = true;
        break;
    }
    case ElementType::MEASURE: {
        if (modifiers != engraving::NoModifier) {
            break;     // Doesn't support modifiers...
        }
        commandDispatcher()->dispatch(ToggleNoteInputDefaultCommand {});
        break;
    }
    case ElementType::NOTE: {
        if (!selectType.has_value()) {
            break;     // Unsupported modifier(s)...
        }
        const Chord* chord = toNote(hitElement)->chord();
        IF_ASSERT_FAILED(chord) {
            break;
        }
        const std::vector<Note*>& notes = chord->notes();
        if (selectType.value() == SelectType::ADD && std::all_of(notes.begin(), notes.end(), [](Note* n){ return n->selected(); })) {
            for (Note* n : notes) {
                n->score()->deselect(n);
            }
        } else {
            viewInteraction()->select({ notes.begin(), notes.end() }, selectType.value(), 0, modifiers);
        }
        break;
    }
    case ElementType::FRET_DIAGRAM: {
        if (!selectType.has_value()) {
            return;     // Unsupported modifier(s)...
        }
        if (Harmony* harmony = toFretDiagram(hitElement)->harmony()) {
            viewInteraction()->select({ hitElement, harmony }, selectType.value(), 0, modifiers);
        }
        break;
    }
    default: break;
    }
}

void NotationViewInputController::hoverMoveEvent(const HoverEvent& event)
{
    if (!m_readonly && playbackController()->isScrubbing()) {
        scrubAtPosition(m_view->toLogical(event.position));
    }

    if (!m_view->isNoteEnterMode()) {
        return;
    }

    const PointF oldPos = m_view->toLogical(event.oldPosition);
    PointF pos = m_view->toLogical(event.position);

    const ShadowNote* shadowNote = viewInteraction()->shadowNote();
    if (shadowNote && m_view->elementPopupIsOpen(shadowNote->type())) {
        // Lock the X position to the shadow note X (prevents the popup from jumping horizontally to other input positions)
        pos.setX(shadowNote->canvasX());
    }

    if (oldPos == pos) {
        return;
    }

    viewInteraction()->showShadowNoteForPosition(pos);

    if (event.modifiers == engraving::ShiftModifier) {
        updateShadowNotePopupVisibility();
    }
}

void NotationViewInputController::hoverLeaveEvent(const HoverEvent&)
{
    viewInteraction()->hideShadowNote();
}

bool NotationViewInputController::isAnchorEditingEvent(const KeyEvent& event) const
{
    bool anchorEditingKeyCombo = (event.key == engraving::Key_Left || event.key == engraving::Key_Right)
                                 && event.modifiers & engraving::ShiftModifier;
    EngravingItem* selectedItem = viewInteraction()->selection()->element();
    return selectedItem && selectedItem->allowTimeAnchor() && anchorEditingKeyCombo;
}

static EditKeyInput toEditKeyInput(const KeyEvent& event)
{
    EditKeyInput input;
    input.key = event.key;
    input.modifiers = event.modifiers;
    input.text = event.text;
    input.isRelease = event.type == KeyEvent::Type::Release;
    return input;
}

bool NotationViewInputController::shortcutOverrideEvent(const KeyEvent& event)
{
    auto key = event.key;

    const bool editTextKeysFound = key == engraving::Key_Return || key == engraving::Key_Enter;
    if (editTextKeysFound && startTextEditingAllowed()) {
        return true;
    }

    if (key == engraving::Key_Escape && m_mouseDownInfo.dragAction == MouseDownInfo::PasteRangeOnRelease) {
        return true;
    }

    if (viewInteraction()->isEditingElement()) {
        return viewInteraction()->isEditAllowed(toEditKeyInput(event));
    }

    if (isAnchorEditingEvent(event)) {
        return true;
    }

    return tryPercussionShortcut(event);
}

void NotationViewInputController::keyPressEvent(KeyEvent& event)
{
    auto key = event.key;

    if (startTextEditingAllowed() && (event.key == engraving::Key_Return || event.key == engraving::Key_Enter)) {
        commandDispatcher()->dispatch(SCREEN_EDIT_TEXT_COMMAND);
        event.accept();
    } else if (event.key == engraving::Key_Escape && m_mouseDownInfo.dragAction == MouseDownInfo::PasteRangeOnRelease) {
        // Cancel "Alt+click to paste range"
        viewInteraction()->endDrop();
        m_mouseDownInfo.dragAction = MouseDownInfo::Nothing;
        m_view->setViewCursor(ViewCursor::Default);
        event.accept();
    } else if (viewInteraction()->isEditingElement()) {
        if (viewInteraction()->editElement(toEditKeyInput(event))) {
            event.accept();
        }
        if (key == engraving::Key_Shift) {
            viewInteraction()->updateTimeTickAnchors(toEditKeyInput(event));
        }
    } else if (key == engraving::Key_Shift) {
        viewInteraction()->updateTimeTickAnchors(toEditKeyInput(event));
        updateShadowNotePopupVisibility();
        return;
    } else if (isAnchorEditingEvent(event)) {
        viewInteraction()->moveElementAnchors(toEditKeyInput(event));
    }

    updateShadowNotePopupVisibility(/*forceHide*/ true);
}

void NotationViewInputController::keyReleaseEvent(KeyEvent& event)
{
    //! NOTE The scrub lasts while its shortcut is held
    if (!m_readonly && !event.isAutoRepeat && playbackController()->isScrubbing() && isScrubShortcutKeyReleased(event)) {
        playbackController()->stopScrub();
    }

    if (event.key != engraving::Key_Shift) {
        return;
    }

    const EditKeyInput input = toEditKeyInput(event);
    if (viewInteraction()->editElement(input)) {
        event.accept();
    }
    updateShadowNotePopupVisibility(/*forceHide*/ true);
    viewInteraction()->updateTimeTickAnchors(input);
}

void NotationViewInputController::inputMethodEvent(InputMethodEvent& event)
{
    if (viewInteraction()->isTextEditingStarted()) {
        EditTextInput input;
        input.commitString = event.commitString;
        input.preeditString = event.preeditString;
        if (viewInteraction()->editText(input)) {
            event.accept();
        }
    }
}

//! NOTE: Copied from ScoreView::inputMethodQuery
std::optional<RectF> NotationViewInputController::textCursorRect() const
{
    if (!viewInteraction()->isTextEditingStarted()) {
        return std::nullopt;
    }

    const TextBase* editedText = viewInteraction()->editedText();
    RectF cursorRect = editedText->cursor()->cursorRect().translated(editedText->canvasPos());

    return m_view->fromLogical(cursorRect);
}

bool NotationViewInputController::isTripleClickPending() const
{
    const auto elapsed = std::chrono::steady_clock::now() - m_lastDoubleClickTime;
    return elapsed < std::chrono::milliseconds(platformUiSettings()->doubleClickIntervalMs());
}

void NotationViewInputController::dragEnterEvent(DragDropEvent& event)
{
    //! NOTE Another drop would replace the one that waits for the user's answer
    if (m_readonly || m_pendingDrop) {
        event.ignore();
        return;
    }

    const engraving::IMimeData* mimeData = event.mimeData.get();
    if (!mimeData) {
        event.ignore();
        return;
    }

    if (mimeData->hasFormat(mimeSymbolFormat)) {
        event.setDropAction(DropAction::Copy);
        if (event.dropAction != DropAction::Copy) {
            event.ignore();
            return;
        }

        if (viewInteraction()->startDropSingle(mimeData->data(mimeSymbolFormat))) {
            event.accept();
            return;
        }

        event.ignore();
        return;
    }

    if (mimeData->hasFormat(mimeStaffListFormat)) {
        bool isInternal = event.isFromThisView;
        if (!isInternal || event.modifiers & engraving::AltModifier) {
            event.setDropAction(DropAction::Copy);
            if (event.dropAction != DropAction::Copy) {
                event.ignore();
                return;
            }
        } else {
            event.setDropAction(DropAction::Move);
            if (event.dropAction != DropAction::Move) {
                event.ignore();
                return;
            }
        }

        if (viewInteraction()->startDropRange(mimeData->data(mimeStaffListFormat))) {
            event.accept();
            return;
        }

        event.ignore();
        return;
    }

    for (const muse::io::path_t& path : event.localFiles) {
        if (viewInteraction()->startDropImage(path)) {
            event.accept();
            return;
        }
    }

    event.ignore();
}

void NotationViewInputController::dragMoveEvent(DragDropEvent& event)
{
    PointF pos = m_view->toLogical(event.position);
    const engraving::KeyboardModifiers modifiers = event.modifiers;

    bool isAccepted = false;
    if (event.mimeData->hasFormat(mimeStaffListFormat)) {
        bool isInternal = event.isFromThisView;
        if (!isInternal || modifiers & engraving::AltModifier) {
            event.setDropAction(DropAction::Copy);
        } else {
            event.setDropAction(DropAction::Move);
        }

        isAccepted = viewInteraction()->updateDropRange(pos);
    } else {
        event.setDropAction(DropAction::Copy);

        isAccepted = viewInteraction()->updateDropSingle(pos, modifiers);
    }

    event.setAccepted(isAccepted);

    if (!uiConfiguration()->isSystemDragSupported()) {
        m_lastDragMoveEvent = event;
    }
}

void NotationViewInputController::dragLeaveEvent()
{
    if (!uiConfiguration()->isSystemDragSupported()) {
        doDrop(m_lastDragMoveEvent);
    }

    //! NOTE The drop that waits for the user's answer is ended after the answer
    if (!m_pendingDrop) {
        viewInteraction()->endDrop();
    }
    m_mouseDownInfo.dragAction = MouseDownInfo::Nothing;
}

void NotationViewInputController::dropEvent(DragDropEvent& event)
{
    if (!uiConfiguration()->isSystemDragSupported()) {
        event.setAccepted(false);
        return;
    }

    event.setAccepted(doDrop(event));
}

bool NotationViewInputController::doDrop(const DragDropEvent& event)
{
    if (m_readonly) {
        return false;
    }

    PointF pos = m_view->toLogical(event.position);

    bool isAccepted = false;
    if (event.mimeData->hasFormat(mimeStaffListFormat)) {
        bool isInternal = event.isFromThisView;
        bool isMove = isInternal && event.dropAction == DropAction::Move;
        isAccepted = viewInteraction()->dropRange(event.mimeData->data(mimeStaffListFormat), pos, isMove);
    } else {
        isAccepted = dropSingle(pos, event.modifiers);
    }

    return isAccepted;
}

bool NotationViewInputController::dropSingle(const PointF& pos, engraving::KeyboardModifiers modifiers)
{
    INotationInteractionPtr interaction = viewInteraction();
    const Ret canDrop = interaction->canDropSingle(pos);
    const bool needsInstrument = interaction->isDroppingInstrumentChange();

    if (canDrop && !needsInstrument) {
        return interaction->dropSingle(pos, modifiers);
    }

    //! NOTE The element is dropped once the user confirms the drop and/or chooses the instrument,
    //! and the drop is kept until then
    m_pendingDrop = PendingDrop { interaction, pos, modifiers };

    if (canDrop) {
        selectInstrumentForPendingDrop();
        return true;
    }

    interactive()->askToContinue(canDrop).onResolve(this, [this, needsInstrument](bool proceed) {
        if (proceed && needsInstrument) {
            selectInstrumentForPendingDrop();
        } else {
            finishPendingDrop(proceed);
        }
    });

    return true;
}

void NotationViewInputController::selectInstrumentForPendingDrop()
{
    //! NOTE The notation may be closed while the user confirms the drop
    if (m_pendingDrop->interaction.expired()) {
        finishPendingDrop(false);
        return;
    }

    selectInstrumentScenario()->selectInstrument()
    .onResolve(this, [this](const InstrumentTemplate& instrument) {
        finishPendingDrop(true, instrument);
    })
    .onReject(this, [this](int, const std::string&) {
        finishPendingDrop(false);
    });
}

void NotationViewInputController::finishPendingDrop(bool drop, const std::optional<InstrumentTemplate>& instrument)
{
    IF_ASSERT_FAILED(m_pendingDrop) {
        return;
    }

    const PendingDrop pendingDrop = *m_pendingDrop;
    m_pendingDrop.reset();

    INotationInteractionPtr interaction = pendingDrop.interaction.lock();
    if (!interaction) {
        return;
    }

    if (drop) {
        interaction->dropSingle(pendingDrop.pos, pendingDrop.modifiers, instrument);
    }

    interaction->endDrop();
}

std::vector<int> NotationViewInputController::pitchesBeingDragged() const
{
    std::vector<int> pitches;
    pitches.reserve(m_notesBeingDragged.size());

    for (const EngravingItem* item : m_notesBeingDragged) {
        pitches.push_back(toNote(item)->pitch());
    }

    return pitches;
}

float NotationViewInputController::hitWidth() const
{
    return configuration()->selectionProximity() * 0.5 / m_view->currentScaling();
}

ElementType NotationViewInputController::selectionType() const
{
    ElementType type = ElementType::INVALID;

    auto selection = viewInteraction()->selection();
    if (!selection) {
        return type;
    }

    if (auto hitElement = hitElementContext().element) {
        return hitElement->type();
    } else if (selection->isRange()) {
        return ElementType::MEASURE;
    } else if (auto selectedElement = selection->element()) {
        return selectedElement->type();
    }

    return ElementType::PAGE;
}

muse::PointF NotationViewInputController::selectionElementPos() const
{
    auto selection = viewInteraction()->selection();
    if (!selection) {
        return muse::PointF();
    }

    if (auto hitElement = hitElementContext().element) {
        return hitElement->canvasBoundingRect().center();
    } else if (selection->isRange()) {
        auto range = selection->range();
        return range->boundingArea().front().center();
    } else if (auto selectedElement = selection->element()) {
        return selectedElement->canvasBoundingRect().center();
    }

    return muse::PointF();
}

bool NotationViewInputController::elementHasEditPopup(const EngravingItem* item) const
{
    return AbstractElementPopupModel::hasElementEditPopup(item);
}

void NotationViewInputController::togglePopupForItemIfSupports(const EngravingItem* item)
{
    if (!item) {
        return;
    }

    ElementType type = item->type();

    if (elementHasEditPopup(item)) {
        m_view->toggleElementPopup(type);
    }
}

void NotationViewInputController::showSearch()
{
    m_view->showSearch();
}

void NotationViewInputController::updateShadowNotePopupVisibility(bool forceHide)
{
    const mu::engraving::ShadowNote* shadowNote = viewInteraction()->shadowNote();
    if (forceHide || !shadowNote || !AbstractElementPopupModel::hasElementEditPopup(shadowNote)) {
        m_view->hideElementPopup(ElementType::SHADOW_NOTE);
        return;
    }

    m_view->showElementPopup(ElementType::SHADOW_NOTE);
}

void NotationViewInputController::redrawView()
{
    m_view->scheduleRedraw();
}
