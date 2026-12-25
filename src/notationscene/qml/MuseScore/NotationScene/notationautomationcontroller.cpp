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

#include "notationautomationcontroller.h"

#include "automation/notationautomationaccessibility.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <utility>

#include "uicomponents/qml/Muse/UiComponents/polylineplot.h"

#include "engraving/iengravingconfiguration.h" // IWYU pragma: keep
#include "engraving/automation/automationdata.h"
#include "engraving/automation/automationregion.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/system.h"
#include "engraving/editing/transaction/undoablecommand.h"

#include "notation/imasternotation.h"
#include "notation/inotation.h"
#include "notation/inotationaccessibility.h" // IWYU pragma: keep
#include "notation/inotationautomation.h"
#include "notation/inotationinteraction.h" // IWYU pragma: keep
#include "notation/inotationelements.h" // IWYU pragma: keep
#include "notation/utilities/notationautomationdisplaymapping.h"

#include "project/inotationproject.h" // IWYU pragma: keep
#include "project/iprojectaudiosettings.h"

#include "audio/common/audiotypes.h"

#include "global/async/async.h"
#include "global/containers.h"
#include "global/realfn.h"

#include "log.h"

using namespace mu::notation;
using namespace mu::engraving;
using namespace muse::uicomponents;

using SetPoint = mu::engraving::AutomationPointEdit::SetPoint;
using ErasePoint = mu::engraving::AutomationPointEdit::ErasePoint;

constexpr static qreal POLYLINE_LINE_WIDTH = 1.5;

constexpr static qreal POLYLINE_STANDARD_CENTER_RADIUS = 3.0;
constexpr static qreal POLYLINE_HOVERED_CENTER_RADIUS = 3.5;
constexpr static qreal POLYLINE_SELECTED_CENTER_RADIUS = 3.5;

constexpr static qreal POLYLINE_SELECTED_MIDDLE_RING_WIDTH = 1.5;

constexpr static int POLYLINE_SELECTED_HOVERED_ALPHA = 127;
constexpr static int POLYLINE_GENERATED_AREA_ALPHA = 51;
constexpr static int POLYLINE_EDITED_AREA_ALPHA = 102;

// Space between top of staff and automation widget
constexpr static qreal AUTOMATION_WIDGET_STAFF_DISTANCE = 12;

static bool polylinePointIndexIsValid(const PolylinePlot* polyline, int pointIdx)
{
    IF_ASSERT_FAILED(polyline) {
        return false;
    }
    return pointIdx > -1 && pointIdx < static_cast<int>(polyline->points().size());
}

// TODO: we plan on removing Qt types from PolylinePlot entirely - until then we'll need this conversion...
static QVector<QPointF> toQPointFs(const std::vector<PointData>& pointsData)
{
    QVector<QPointF> points;
    points.reserve(static_cast<qsizetype>(pointsData.size()));
    for (const PointData& pointData : pointsData) {
        points.emplace_back(pointData.pointF.toQPointF());
    }
    return points;
}

//! NOTE: A "both" point is shown as a single BOTH point, which matches either its in or out value
static int pointIndexOf(const std::vector<PointData>& pointsData, const mu::engraving::AutomationPointKey& ref)
{
    for (int i = 0; i < static_cast<int>(pointsData.size()); ++i) {
        const PointData& pointData = pointsData.at(i);
        if (pointData.tick != ref.tick || pointData.isPending) {
            continue;
        }

        const bool inValue = pointData.pointType == PointData::PointType::IN;
        if (pointData.pointType == PointData::PointType::BOTH || inValue == ref.inValue) {
            return i;
        }
    }

    return -1;
}

static int tickOfPointBefore(const AutomationCurve& curve, int tick)
{
    auto it = curve.lower_bound(tick);
    if (it == curve.begin()) {
        return -1;
    }
    --it;
    return it->first;
}

static int tickOfPointAfter(const AutomationCurve& curve, int tick)
{
    const auto it = curve.upper_bound(tick);
    if (it == curve.end()) {
        return -1;
    }
    return it->first;
}

// The curve's value at a tick lying between two of its points...
static double curveValueBetween(const AutomationCurve& curve, int tickBefore, int tickAfter, int tick)
{
    IF_ASSERT_FAILED(tickBefore >= 0 || tickAfter >= 0) {
        return 0.0;
    }

    if (tickAfter == -1) {
        // No point after - the curve stays flat at the last point's out value...
        const mu::engraving::AutomationPoint pointBefore = muse::value(curve, tickBefore, mu::engraving::AutomationPoint());
        return static_cast<double>(pointBefore.value.outValue);
    }

    const mu::engraving::AutomationPoint pointAfter = muse::value(curve, tickAfter, mu::engraving::AutomationPoint());
    if (tickBefore == -1) {
        // No point before - the curve is flat at the first point's in value...
        return static_cast<double>(muse::mpe::resolveInValue(pointAfter.value, std::nullopt));
    }

    const mu::engraving::AutomationPoint pointBefore = muse::value(curve, tickBefore, mu::engraving::AutomationPoint());
    const muse::real_t ratio = static_cast<muse::real_t>(tick - tickBefore) / static_cast<muse::real_t>(tickAfter - tickBefore);
    return static_cast<double>(muse::mpe::evaluateAt(pointAfter.value, pointBefore.value.outValue, ratio));
}

//! NOTE: Editing automation points records the score itself as the changed object, but only automation data changes (and that
//! is applied through the automation data's own changes). Instrument and score scoped curves have no staff, so such an edit
//! never has a valid boundary...
static bool isAutomationEditOnly(const mu::engraving::ScoreChanges& changes)
{
    for (const auto& [object, commandTypes] : changes.changedObjects) {
        for (const mu::engraving::CommandType commandType : commandTypes) {
            if (commandType != mu::engraving::CommandType::EditAutomationPoints) {
                return false;
            }
        }
    }

    return true;
}

static bool isStructuralChange(const mu::engraving::ScoreChanges& changes)
{
    if (!changes.changedObjects.empty() && !changes.isValidBoundary() && !isAutomationEditOnly(changes)) {
        return true;
    }

    static const std::unordered_set<mu::engraving::ElementType> STRUCTURAL_TYPES {
        mu::engraving::ElementType::MEASURE,
        mu::engraving::ElementType::PART,
        mu::engraving::ElementType::HBOX,
    };

    for (const mu::engraving::ElementType type : changes.changedTypes) {
        if (muse::contains(STRUCTURAL_TYPES, type)) {
            return true;
        }
    }

    return false;
}

NotationAutomationController::NotationAutomationController(QQuickItem* linesParent, const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx), m_linesParent(linesParent)
{
}

void NotationAutomationController::init()
{
    IF_ASSERT_FAILED(automation() && currentNotation()) {
        return;
    }

    onCurrentNotationChanged();

    automation()->automationModeEnabledChanged().onNotify(this, [this]() {
        if (!automation()->isAutomationModeEnabled()) {
            hideValueTooltip();
            releaseAccessibleFocus(/*restoreScoreFocus*/ true);
        }

        if (automation()->isAutomationModeEnabled() && !m_pendingChanges.isEmpty()) {
            applyAutomationChanges(m_pendingChanges);
            m_pendingChanges.clear();
        } else {
            updatePolylinesGeometry();
        }
    }, Asyncable::Mode::SetReplace /* FIXME */);

    automation()->resetEditStateRequested().onNotify(this, [this]() {
        if (m_currentlyEditedPolyline) {
            m_currentlyEditedPolyline->cancelEdit();
            // Rebuild all because changes to this polyline may have affected those on other systems...
            // TODO: As above - e.g. changes to the end of a polyline in one system should affect the polyline on
            // the next system (probably requires the implementation of "startY" in PolylinePlot)...
            rebuildAllPolylines();
        } else {
            // Leave automation mode if we're not currently editing a point...
            automation()->setAutomationModeEnabled(false);
        }
        m_currentlyEditedPolyline = nullptr;
    }, Asyncable::Mode::SetReplace /* FIXME */);

    automation()->selectedPointsChanged().onNotify(this, [this]() {
        hideValueTooltip();
        applySelectedPoints();
    }, Asyncable::Mode::SetReplace /* FIXME */);

    notationConfiguration()->currentAutomationLaneChanged().onNotify(this, [this]() {
        rebuildAllPolylines();
    }, Asyncable::Mode::SetReplace /* FIXME */);

    projectSession()->currentNotationChanged().onNotify(this, [this]() {
        onCurrentNotationChanged();
    }, Asyncable::Mode::SetReplace /* FIXME */);

    notationViewConfiguration()->scoreInversionChanged().onNotify(this, [this]() {
        updatePolylinesColors();
    }, Asyncable::Mode::SetReplace /* FIXME */);

    notationViewConfiguration()->isOnlyInvertInDarkThemeChanged().onNotify(this, [this]() {
        updatePolylinesColors();
    }, Asyncable::Mode::SetReplace /* FIXME */);

    uiConfiguration()->currentThemeChanged().onNotify(this, [this]() {
        updatePolylinesColors();
    }, Asyncable::Mode::SetReplace /* FIXME */);

    engravingConfiguration()->selectionColorChanged().onReceive(this, [this](voice_idx_t idx, const muse::draw::Color&) {
        // voice 1 color is used for the centre of selected points, "all voices color" is used for the area under lines
        if (idx == 0 || idx == mu::engraving::VOICES) {
            updatePolylinesColors();
        }
    }, Asyncable::Mode::SetReplace /* FIXME */);
}

void NotationAutomationController::buildAndAddPolylinesForSystem(const System* system)
{
    IF_ASSERT_FAILED(system && m_linesParent && score()) {
        return;
    }

    staff_idx_t staffIdx = system->firstVisibleStaff();
    while (staffIdx != muse::nidx) {
        buildAndAddPolylinesForStaff(system, staffIdx);
        staffIdx = system->nextVisibleStaff(staffIdx);
    }
}

void NotationAutomationController::buildAndAddPolylinesForStaff(const System* system, staff_idx_t staffIdx)
{
    IF_ASSERT_FAILED(score() && system && staffIdx != muse::nidx) {
        return;
    }

    const Staff* staff = score()->staff(staffIdx);
    IF_ASSERT_FAILED(staff) {
        return;
    }

    if (!currentCurveKey(staff).isValid()) {
        return;
    }

    for (const AutomationRegion& region : AutomationRegion::regions(system)) {
        buildAndAddPolylineForStaffRegion(staff, region);
    }
}

void NotationAutomationController::buildAndAddPolylineForStaffRegion(const Staff* staff, const AutomationRegion& region)
{
    IF_ASSERT_FAILED(score() && staff && region.isValid() && m_linesParent) {
        return;
    }

    const staff_idx_t staffIdx = staff->idx();
    IF_ASSERT_FAILED(region.canvasRect(staffIdx).isValid()) {
        return;
    }

    PolylinePlot* polyline = new PolylinePlot(m_linesParent);

    const std::vector<PointData> pointsData = pointsDataInStaffRegion(staff, region);

    const PolylineKey key(region.system, staffIdx, region.startTick());
    const bool inserted = m_polylinesDataMap.emplace(key, PolylineData(polyline, pointsData, region)).second;
    IF_ASSERT_FAILED(inserted) {
        delete polyline;
        return;
    }

    //! NOTE: There can't be a 1-to-1 match between the number of points in the automation model and
    //! points on the polyline. A point with equal in/out values (i.e. a "BOTH" point) is represented
    //! as 1 polyline point, whereas a point with different in/out values will be represented with 2
    //! separate polyline points...
    polyline->setPoints(toQPointFs(pointsData));

    applyPolylineStyle(polyline, key);
    applyPolylineEdgeValues(polyline, key);
    polyline->setVisible(false);

    QObject::connect(polyline, &muse::uicomponents::PolylinePlot::pointMoved,
                     [this, key, polyline](int pointIdx, qreal x, qreal y, bool completed) {
        IF_ASSERT_FAILED(polylinePointIndexIsValid(polyline, pointIdx)) {
            return;
        }

        const PolylineData data = polylineData(key);
        IF_ASSERT_FAILED(data.polyline) {
            return;
        }

        const std::vector<PointData>& pointsData = data.pointsData;
        IF_ASSERT_FAILED(pointIdx >= 0 && pointIdx < static_cast<int>(pointsData.size())) {
            return;
        }

        // Points can't be dragged past the region's first/last segments (TODO: we shouldn't need to enforce it like this,
        // the polyline should start end at the first/last segments)...
        const std::optional<std::pair<double, double> > xRange = data.region.pointXRange();
        IF_ASSERT_FAILED(xRange) {
            return;
        }

        const qreal minX = xRange->first;
        const qreal maxX = xRange->second;

        const PointData& oldPointData = pointsData[pointIdx];
        const mu::engraving::AutomationPoint* automationPoint = automationPointAt(key, oldPointData.tick);
        const bool editRestricted = !oldPointData.isPending
                                    && (!automationPoint || automationPoint->generated || automationPoint->itemId.has_value());
        const qreal clampedX = editRestricted ? oldPointData.pointF.x() : std::clamp(x, minX, maxX);

        const auto setPreviewPoint = [this, polyline, pointIdx, key](const QPointF& point) {
            QVector<QPointF> points = polyline->points();
            points.replace(pointIdx, point);
            polyline->setPoints(points);
            applyPolylineColorsUnderLine(polyline, key);
            polyline->update(); // TODO: pass update rect?
        };

        if (completed) {
            m_editedPointDataChannel.send(QPointF(), QString());
            m_currentlyEditedPolyline = nullptr;

            if (oldPointData.isPending) {
                // Not in the model yet - add it where it was dropped
                const std::optional<mu::engraving::AutomationPointKey> added = requestAddPoint(key, clampedX, y, /*useCurveValue*/ false);
                rebuildPolylinePoints(key);
                if (added) {
                    selectPoints({ *added });
                }
                return;
            }

            const std::optional<mu::engraving::AutomationPointKey> edited = requestEditPoint(oldPointData, key, clampedX, y);
            if (!edited) {
                // Edit was rejected - snap the point back to where it actually is instead of
                // leaving the live-drag preview stuck at the rejected position
                setPreviewPoint(oldPointData.pointF.toQPointF());
                return;
            }

            rebuildPolylinePoints(key);
            selectPoints({ *edited });
            return;
        }

        updateEditedPoint(polyline, clampedX, y);

        // Live drag preview
        setPreviewPoint({ clampedX, y });
    });

    QObject::connect(polyline, &muse::uicomponents::PolylinePlot::pointAdded,
                     [this, key, polyline](qreal x, qreal y, bool completed) {
        if (completed) {
            m_editedPointDataChannel.send(QPointF(), QString());
            m_currentlyEditedPolyline = nullptr;
            const std::optional<mu::engraving::AutomationPointKey> added = requestAddPoint(key, x, y, /*useCurveValue*/ true);
            rebuildPolylinePoints(key);
            if (added) {
                selectPoints({ *added });
            }
            return;
        }

        const PolylineData data = polylineData(key);
        IF_ASSERT_FAILED(data.polyline) {
            return;
        }

        const std::optional<int> tick = data.region.tickAtX(x);
        if (!tick) {
            return;
        }

        updateEditedPoint(polyline, x, y);

        std::vector<PointData> pointsData = data.pointsData;

        int insertIdx = 0;
        while (insertIdx < static_cast<int>(pointsData.size()) && pointsData.at(insertIdx).tick < *tick) {
            ++insertIdx;
        }
        pointsData.insert(pointsData.begin() + insertIdx, PointData(-1, *tick, { x, y }, PointData::PointType::BOTH, /*isPending*/ true));
        setPolylinePointsData(key, pointsData);

        QVector<QPointF> points = polyline->points();
        points.insert(insertIdx, { x, y });
        polyline->setPoints(points);
        applyPolylineColorsUnderLine(polyline, key);
    });

    QObject::connect(polyline, &muse::uicomponents::PolylinePlot::pointRemoved,
                     [this, key](int pointIdx, bool completed) {
        if (!completed) {
            return;
        }
        const PolylineData data = polylineData(key);
        IF_ASSERT_FAILED(data.polyline) {
            return;
        }

        const std::vector<PointData>& pointsData = data.pointsData;
        IF_ASSERT_FAILED(pointIdx >= 0 && pointIdx < static_cast<int>(pointsData.size())) {
            return;
        }
        requestRemovePoint(pointsData.at(pointIdx), key);
    });

    QObject::connect(polyline, &muse::uicomponents::PolylinePlot::selectedPointsChanged, [this, key]() {
        if (!m_applyingSelection) {
            onPolylineSelectionChanged(key);
        }
    });
}

std::vector<PointData> NotationAutomationController::pointsDataInStaffRegion(const mu::engraving::Staff* staff,
                                                                             const AutomationRegion& region) const
{
    std::vector<PointData> points;
    IF_ASSERT_FAILED(staff && automationData() && region.isValid()) {
        return points;
    }

    const AutomationType type = currentAutomationType();

    int currentPointIndex = 0;
    const mu::engraving::AutomationCurveKey key = currentCurveKey(staff);
    const mu::engraving::AutomationCurve& curve = automationData()->curve(key);

    // Start at the first point >= startTick rather than curve.begin() - resolvedInValue() only ever
    // looks backward via std::prev(it), which works on any valid iterator, not just one reached by
    // walking from the beginning
    for (auto it = curve.lower_bound(region.startTick()); it != curve.end() && it->first <= region.lastTick(); ++it) {
        const int tick = it->first;
        const bool isMuseSampler = isMuseSamplerDynamics(staff, tick);

        const std::optional<double> x = region.xAtTick(tick);
        if (!x) { //! FIXME: fix automation curve on measure repeats
            continue;
        }
        const double pointXInRegion = *x;

        // Point in/out values are rescaled to the display range - higher value == lower Y...
        const mu::engraving::AutomationPoint& autoPoint = it->second;
        const mu::engraving::real_t resolvedIn = mu::engraving::resolveInValue(curve, it);
        if (resolvedIn == autoPoint.value.outValue) {
            const muse::PointF point(pointXInRegion, 1.0 - NotationAutomationDisplayMapping::toDisplay(type, isMuseSampler, resolvedIn));
            points.emplace_back(PointData(currentPointIndex++, tick, point, PointData::PointType::BOTH));
        } else {
            const muse::PointF pointIn(pointXInRegion, 1.0 - NotationAutomationDisplayMapping::toDisplay(type, isMuseSampler, resolvedIn));
            points.emplace_back(PointData(currentPointIndex++, tick, pointIn, PointData::PointType::IN));

            const muse::PointF pointOut(pointXInRegion,
                                        1.0 - NotationAutomationDisplayMapping::toDisplay(type, isMuseSampler, autoPoint.value.outValue));
            points.emplace_back(PointData(currentPointIndex++, tick, pointOut, PointData::PointType::OUT));
        }
    }

    return points;
}

void NotationAutomationController::applyPolylineStyle(PolylinePlot* polyline, const PolylineKey& key) const
{
    IF_ASSERT_FAILED(polyline) {
        return;
    }

    polyline->setLineWidth(POLYLINE_LINE_WIDTH);
    polyline->setDrawBackground(false);

    //! NOTE: The polyline resets its baseline to its default value whenever it has no points. Higher value == lower Y...
    const qreal defaultValue = NotationAutomationDisplayMapping::defaultDisplayValue(currentAutomationType());
    polyline->setDefaultValue(1.0 - defaultValue);
    polyline->setBaselineN(defaultValue);

    polyline->setGhostPointsEnabled(false);
    polyline->setSelectedPointsEnabled(true);
    polyline->setDoubleClickDeleteEnabled(false);

    PolylinePointStyle* standard = polyline->standardPointStyle();
    standard->setCenterRadius(POLYLINE_STANDARD_CENTER_RADIUS);
    standard->setOutlineWidth(POLYLINE_LINE_WIDTH);

    standard->setCenterRadiusHovered(POLYLINE_HOVERED_CENTER_RADIUS);
    standard->setOutlineWidthHovered(POLYLINE_LINE_WIDTH);

    PolylinePointStyle* selected = polyline->selectedPointStyle();
    selected->setCenterRadius(POLYLINE_SELECTED_CENTER_RADIUS);
    selected->setMiddleRingWidth(POLYLINE_SELECTED_MIDDLE_RING_WIDTH);
    selected->setOutlineWidth(POLYLINE_LINE_WIDTH);

    selected->setCenterRadiusHovered(POLYLINE_SELECTED_CENTER_RADIUS);
    selected->setMiddleRingWidthHovered(POLYLINE_SELECTED_MIDDLE_RING_WIDTH);
    selected->setOutlineWidthHovered(POLYLINE_LINE_WIDTH);

    applyPolylineColors(polyline, key);
}

void NotationAutomationController::applyPolylineColors(PolylinePlot* polyline, const PolylineKey& key) const
{
    IF_ASSERT_FAILED(polyline) {
        return;
    }

    const QColor lineColor = inversionRelativeColor(muse::ui::FONT_PRIMARY_COLOR);
    polyline->setLineColor(lineColor);

    const QColor foregroundColor = notationViewConfiguration()->foregroundColor().toQColor();

    PolylinePointStyle* standard = polyline->standardPointStyle();
    standard->setCenterColor(foregroundColor);
    standard->setOutlineColor(lineColor);

    standard->setCenterColorHovered(inversionRelativeColor(muse::ui::BUTTON_COLOR));
    standard->setOutlineColorHovered(lineColor);

    QColor selectionColor = engravingConfiguration()->selectionColor().toQColor();

    PolylinePointStyle* selected = polyline->selectedPointStyle();
    selected->setCenterColor(selectionColor);
    selected->setMiddleRingColor(foregroundColor);
    selected->setOutlineColor(lineColor);

    selectionColor.setAlpha(POLYLINE_SELECTED_HOVERED_ALPHA);
    selected->setCenterColorHovered(selectionColor);
    selected->setMiddleRingColorHovered(foregroundColor);
    selected->setOutlineColorHovered(lineColor);

    applyPolylineColorsUnderLine(polyline, key);
}

void NotationAutomationController::applyPolylineColorsUnderLine(PolylinePlot* polyline, const PolylineKey& key) const
{
    const PolylineData data = polylineData(key);
    const Staff* staff = score() ? score()->staff(key.staffIdx) : nullptr;
    IF_ASSERT_FAILED(polyline && data.polyline && staff && automationData()) {
        return;
    }

    // TODO: Cache these colors?
    const QColor allVoicesColor = engravingConfiguration()->selectionColor(mu::engraving::VOICES).toQColor();

    QColor generatedColor = allVoicesColor;
    generatedColor.setAlpha(POLYLINE_GENERATED_AREA_ALPHA);

    QColor editedColor = allVoicesColor;
    editedColor.setAlpha(POLYLINE_EDITED_AREA_ALPHA);

    const std::vector<PointData>& pointsData = data.pointsData;

    //! NOTE: The first and last segments run to/from the points just outside the region (if any), which can be in other polylines...
    const AutomationCurve& curve = automationData()->curve(currentCurveKey(staff));
    const int tickBeforeRegion = tickOfPointBefore(curve, data.region.startTick());
    const int tickAfterRegion = tickOfPointAfter(curve, data.region.lastTick());

    QVector<QColor> colorsUnderLine;
    colorsUnderLine.reserve(pointsData.size() + 1); // +1 for the "trailing color" (see below)

    bool prevPointGenerated = tickBeforeRegion == -1 || curve.find(tickBeforeRegion)->second.generated;
    for (const PointData& pointData : pointsData) {
        //! NOTE: The following can be null for newly created (always non-generated) points because they're not in the model yet
        const mu::engraving::AutomationPoint* automationPoint = automationPointAt(key, pointData.tick);
        const bool currPointGenerated = automationPoint && automationPoint->generated;

        // Colors either side of an edited point should use the "edited color"...
        const bool useEditedColor = !prevPointGenerated || !currPointGenerated;
        colorsUnderLine.emplace_back(useEditedColor ? editedColor : generatedColor);

        prevPointGenerated = currPointGenerated;
    }

    // This is the trailing color (after the last point) - it follows the last point, as well as the point after the region...
    const bool nextPointGenerated = tickAfterRegion == -1 || curve.find(tickAfterRegion)->second.generated;
    colorsUnderLine.emplace_back(!prevPointGenerated || !nextPointGenerated ? editedColor : generatedColor);

    polyline->setColorsUnderLine(colorsUnderLine);
}

void NotationAutomationController::applyPolylineEdgeValues(PolylinePlot* polyline, const PolylineKey& key) const
{
    const PolylineData data = polylineData(key);
    const Staff* staff = score() ? score()->staff(key.staffIdx) : nullptr;
    IF_ASSERT_FAILED(polyline && data.polyline && staff && automationData()) {
        return;
    }

    const AutomationType type = currentAutomationType();
    const AutomationCurve& curve = automationData()->curve(currentCurveKey(staff));

    //! NOTE: The curve carries on beyond the region, so the line at the region's edges is taken from the points either side
    //! of them (which may belong to other polylines) rather than from the points inside the region...
    const int startTick = data.region.startTick();
    const int lastTick = data.region.lastTick();
    const int endTick = data.region.endMeasure->endTick().ticks();

    if (curve.empty()) {
        polyline->setLeftEdgeValue(polyline->defaultValue());
        polyline->setRightEdgeValue(polyline->defaultValue());
        return;
    }

    // Left edge - between the last point before the region and the first point in or after it...
    const int tickBeforeStart = tickOfPointBefore(curve, startTick);
    const int tickAtOrAfterStart = tickOfPointAfter(curve, startTick - 1);
    const double left = curveValueBetween(curve, tickBeforeStart, tickAtOrAfterStart, startTick);

    // Right edge - between the last point in or before the region and the first point after it...
    const int tickAtOrBeforeLast = tickOfPointBefore(curve, lastTick + 1);
    const int tickAfterLast = tickOfPointAfter(curve, lastTick);
    const double right = curveValueBetween(curve, tickAtOrBeforeLast, tickAfterLast, endTick);

    // Higher value == lower Y...
    const bool isMuseSamplerAtStart = isMuseSamplerDynamics(staff, startTick);
    const bool isMuseSamplerAtEnd = isMuseSamplerDynamics(staff, endTick);
    polyline->setLeftEdgeValue(1.0 - NotationAutomationDisplayMapping::toDisplay(type, isMuseSamplerAtStart, left));
    polyline->setRightEdgeValue(1.0 - NotationAutomationDisplayMapping::toDisplay(type, isMuseSamplerAtEnd, right));
}

QColor NotationAutomationController::inversionRelativeColor(const muse::ui::ThemeStyleKey& key) const
{
    // This method is necessary because automation colors are relative to the score inversion as opposed to the current UI theme. In an
    // inverted score we use dark theme colors, and in a non-inverted score we use light theme colors...

    // TODO: High contrast colors should actually be fully customizable (issue #34154)
    const bool isHighContrast = uiConfiguration()->isHighContrast();
    const muse::ui::ThemeCode lightTheme = isHighContrast ? muse::ui::HIGH_CONTRAST_WHITE_THEME_CODE : muse::ui::LIGHT_THEME_CODE;
    const muse::ui::ThemeCode darkTheme = isHighContrast ? muse::ui::HIGH_CONTRAST_BLACK_THEME_CODE : muse::ui::DARK_THEME_CODE;

    const bool inverted = notationViewConfiguration()->shouldInvertScore();

    const muse::ui::ThemeList& themes = uiConfiguration()->themes();
    for (const muse::ui::ThemeInfo& theme : themes) {
        // Set line colors based on score inversion as opposed to current UI themes...
        const bool foundLightTheme = !inverted && theme.codeKey == lightTheme;
        const bool foundDarkTheme = inverted && theme.codeKey == darkTheme;
        if (foundLightTheme || foundDarkTheme) {
            return theme.values[key].toString();
        }
    }

    ASSERT_X("Error scanning themes");

    return QColor();
}

void NotationAutomationController::updatePolylinesGeometry()
{
    const bool visible = automation() && automation()->isAutomationModeEnabled();

    for (const auto& [key, data] : m_polylinesDataMap) {
        PolylinePlot* polyline = data.polyline;
        IF_ASSERT_FAILED(key.isValid() && polyline) {
            continue;
        }

        const muse::RectF regionRect = data.region.canvasRect(key.staffIdx);
        const bool shown = visible && regionRect.isValid();
        polyline->setVisible(shown);
        if (!shown) {
            if (visible) {
                ASSERT_X("Invalid region rect");
            }
            continue;
        }

        //! NOTE: Here we should only update properties of the polyline that change relative to the view matrix. Polyline points are
        //! placed relative to the polylines themselves, and thus do not need to be modified in here...
        const muse::RectF viewRect = m_viewMatrix.map(regionRect);

        polyline->setWidth(viewRect.width());
        polyline->setHeight(viewRect.height());
        polyline->setX(viewRect.x());
        polyline->setY(viewRect.y());

        applyPolylineColors(polyline, key);
    }

    if (m_valueTooltipShown) {
        showValueTooltip();
    }
}

void NotationAutomationController::updatePolylinesColors()
{
    for (const auto& [key, data] : m_polylinesDataMap) {
        PolylinePlot* polyline = data.polyline;
        IF_ASSERT_FAILED(key.isValid() && polyline) {
            continue;
        }
        applyPolylineColors(polyline, key);
    }
}

void NotationAutomationController::setViewMatrix(const muse::draw::Transform& viewMatrix)
{
    if (viewMatrix == m_viewMatrix) {
        return;
    }
    m_viewMatrix = viewMatrix;

    if (automation() && automation()->isAutomationModeEnabled()) {
        updatePolylinesGeometry();
    }
}

void NotationAutomationController::onCurrentNotationChanged()
{
    m_pendingChanges.clear();
    m_pendingScoreState = PendingScoreState();
    rebuildAllPolylines();

    if (automationData()) {
        automationData()->changed().onReceive(this, [this](const mu::engraving::AutomationChanges& changes) {
            mergePendingChanges(changes);
            scheduleUpdate();
        }, Asyncable::Mode::SetReplace /* FIXME */);
    }

    if (score()) {
        score()->changesChannel().onReceive(this, [this](const mu::engraving::ScoreChanges& changes) {
            mergePendingScoreChanges(changes);
            scheduleUpdate();
        }, Asyncable::Mode::SetReplace /* FIXME */);
    }

    if (currentNotation()) {
        currentNotation()->viewModeChanged().onNotify(this, [this]() {
            rebuildAllPolylines();
        }, Asyncable::Mode::SetReplace /* FIXME */);

        currentNotation()->interaction()->selectionChanged().onNotify(this, [this]() {
            releaseAccessibleFocus(/*restoreScoreFocus*/ true);
        }, Asyncable::Mode::SetReplace /* FIXME */);
    }

    const project::INotationProjectPtr notationProject = projectSession()->project();
    if (const project::IProjectAudioSettingsPtr settings = notationProject ? notationProject->audioSettings() : nullptr) {
        // The Dynamics display range depends on the track's sound
        settings->trackInputParamsChanged().onReceive(this, [this](const InstrumentTrackId&) {
            if (currentAutomationType() != AutomationType::Dynamics) {
                return;
            }
            m_pendingScoreState.hasChanges = true;
            m_pendingScoreState.structural = true;
            scheduleUpdate();
        }, Asyncable::Mode::SetReplace /* FIXME */);
    }
}

void NotationAutomationController::mergePendingScoreChanges(const mu::engraving::ScoreChanges& changes)
{
    const bool firstChange = !m_pendingScoreState.hasChanges;
    m_pendingScoreState.hasChanges = true;
    m_pendingScoreState.structural = m_pendingScoreState.structural || isStructuralChange(changes);

    if (!changes.isValidBoundary()) {
        m_pendingScoreState.boundary = std::nullopt;
        return;
    }
    if (!firstChange && !m_pendingScoreState.boundary) {
        return;
    }

    const TickStaffRange changeRange { changes.tickFrom, changes.tickTo, changes.staffIdxFrom, changes.staffIdxTo };
    TickStaffRange range = m_pendingScoreState.boundary.value_or(changeRange);
    range.tickFrom = std::min(range.tickFrom, changeRange.tickFrom);
    range.tickTo = std::max(range.tickTo, changeRange.tickTo);
    range.staffIdxFrom = std::min(range.staffIdxFrom, changeRange.staffIdxFrom);
    range.staffIdxTo = std::max(range.staffIdxTo, changeRange.staffIdxTo);
    m_pendingScoreState.boundary = range;
}

void NotationAutomationController::scheduleUpdate()
{
    if (m_updateScheduled) {
        return;
    }
    m_updateScheduled = true;

    muse::async::Async::call(this, [this]() {
        m_updateScheduled = false;
        processPendingChanges();
    });
}

void NotationAutomationController::processPendingChanges()
{
    if (!m_pendingScoreState.hasChanges && m_pendingChanges.isEmpty()) {
        return;
    }
    const PendingScoreState scoreState = m_pendingScoreState;
    m_pendingScoreState = PendingScoreState();

    const bool automationVisible = automation() && automation()->isAutomationModeEnabled();

    if (!automationVisible) {
        if (scoreState.hasChanges) {
            // The layout may have deleted the systems our keys point to, so drop the polylines
            // and defer the rebuild until automation mode is enabled again
            deleteAllPolylines();
            m_pendingChanges.isFullReset = true;
        }
        // Otherwise m_pendingChanges keeps accumulating for next time
        return;
    }

    if (scoreState.structural) {
        rebuildAllPolylines();
        m_pendingChanges.clear();
        return;
    }

    if (!m_pendingChanges.isEmpty()) {
        applyAutomationChanges(m_pendingChanges);
        m_pendingChanges.clear();
        return;
    }

    // No automation-data change and nothing structural - just layout drift
    // (e.g. measure widths shifted); refresh point positions using the batch's own range
    for (const auto& [key, data] : m_polylinesDataMap) {
        IF_ASSERT_FAILED(key.isValid()) {
            continue;
        }
        const Staff* staff = score()->staff(key.staffIdx);
        if (!staff) {
            continue;
        }

        const int regionStartTick = data.region.startTick();
        const int regionEndTick = data.region.endMeasure->endTick().ticks();
        if (scoreState.boundary) {
            const TickStaffRange& range = *scoreState.boundary;
            if (staff->idx() < range.staffIdxFrom || staff->idx() > range.staffIdxTo) {
                continue;
            }
            if (regionEndTick < range.tickFrom || regionStartTick > range.tickTo) {
                continue;
            }
        }

        rebuildPolylinePoints(key);
    }

    updatePolylinesGeometry();
}

void NotationAutomationController::deleteAllPolylines()
{
    if (m_currentlyEditedPolyline) {
        m_editedPointDataChannel.send(QPointF(), QString());
        m_currentlyEditedPolyline = nullptr;
    }

    hideValueTooltip();

    for (const auto& [key, data] : m_polylinesDataMap) {
        delete data.polyline;
    }
    m_polylinesDataMap.clear();
}

void NotationAutomationController::rebuildAllPolylines()
{
    // TODO: More efficient if we don't clear/recreate the polylines every time...
    deleteAllPolylines();
    m_staffCurveKeys.clear();

    if (!score()) {
        // Happens on close...
        return;
    }

    if (const INotationAutomationPtr notationAutomation = automation()) {
        m_staffCurveKeys = notationAutomation->staffCurveKeys(score());
    }

    for (const System* system : score()->systems()) {
        buildAndAddPolylinesForSystem(system);
    }

    applySelectedPoints();
    updatePolylinesGeometry();
}

void NotationAutomationController::rebuildPolylinePoints(const PolylineKey& key)
{
    const PolylineData data = polylineData(key);
    PolylinePlot* polyline = data.polyline;
    IF_ASSERT_FAILED(key.isValid() && polyline) {
        return;
    }

    const Staff* staff = score() ? score()->staff(key.staffIdx) : nullptr;
    IF_ASSERT_FAILED(staff && data.region.canvasRect(key.staffIdx).isValid()) {
        return;
    }

    //! NOTE: A polyline only holds the points inside its own region. Whatever lies outside it (which can still affect
    //! the polyline) is covered by the edge values...
    const std::vector<PointData> pointsData = pointsDataInStaffRegion(staff, data.region);
    setPolylinePointsData(key, pointsData);

    polyline->setPoints(toQPointFs(pointsData));

    applyPolylineEdgeValues(polyline, key);
    applyPolylineColorsUnderLine(polyline, key);

    if (const INotationAutomationPtr notationAutomation = automation()) {
        applySelectedPoints(notationAutomation->selectedPoints(), key, polylineData(key));
    }

    polyline->update();
}

void NotationAutomationController::mergePendingChanges(const mu::engraving::AutomationChanges& changes)
{
    if (changes.isFullReset) {
        m_pendingChanges.isFullReset = true;
        return;
    }
    for (const mu::engraving::AutomationCurveKey& key : changes.affectedKeys) {
        m_pendingChanges.extend(key, changes.tickFrom, changes.tickTo);
    }
}

void NotationAutomationController::applyAutomationChanges(const mu::engraving::AutomationChanges& changes)
{
    if (changes.isFullReset || !score()) {
        rebuildAllPolylines();
        return;
    }

    IF_ASSERT_FAILED(automationData()) {
        return;
    }

    std::set<muse::ID> affectedStaffIds;
    std::set<mu::engraving::InstrumentTrackId> affectedTrackIds;
    bool globalAffected = false;
    for (const mu::engraving::AutomationCurveKey& key : changes.affectedKeys) {
        if (const std::optional<muse::ID> staffId = key.staffId()) {
            affectedStaffIds.insert(*staffId);
        } else if (const std::optional<mu::engraving::InstrumentTrackId> trackId = key.trackId()) {
            affectedTrackIds.insert(*trackId);
        } else if (key.isGlobal()) {
            globalAffected = true;
        }
    }

    //! NOTE: A change can affect any polyline of an affected staff, even ones in other systems (the line between the
    //! changed points and the points either side of them can span many regions), so they're all rebuilt...
    for (const auto& [key, data] : m_polylinesDataMap) {
        IF_ASSERT_FAILED(key.isValid()) {
            continue;
        }
        const Staff* staff = score()->staff(key.staffIdx);
        if (!staff) {
            continue;
        }
        const bool staffAffected = affectedStaffIds.find(staff->id()) != affectedStaffIds.end();
        const mu::engraving::InstrumentTrackId staffTrackId { staff->part()->id(), staff->part()->instrumentId() };
        const bool trackAffected = affectedTrackIds.find(staffTrackId) != affectedTrackIds.end();
        const bool globalCurveAffected = globalAffected && currentCurveKey(staff).isGlobal();
        if (staffAffected || trackAffected || globalCurveAffected) {
            rebuildPolylinePoints(key);
        }
    }

    updatePolylinesGeometry();
}

std::optional<mu::engraving::AutomationPointKey> NotationAutomationController::requestEditPoint(const PointData& oldPointData,
                                                                                                const PolylineKey& key, qreal x, qreal y)
{
    // STEP 1 - Check that all of our parameters are valid...
    const PointData::PointType pointType = oldPointData.pointType;
    IF_ASSERT_FAILED(key.isValid() && pointType != PointData::PointType::UNKNOWN) {
        return std::nullopt;
    }
    const Staff* staff = score() ? score()->staff(key.staffIdx) : nullptr;
    IF_ASSERT_FAILED(staff) {
        return std::nullopt;
    }

    const PolylineData data = polylineData(key);
    IF_ASSERT_FAILED(data.polyline) {
        return std::nullopt;
    }

    // STEP 2 - Determine the new tick value based on the x parameter...
    const int newTick = data.region.tickAtX(x).value_or(oldPointData.tick);

    // STEP 3 - Fetch the point being edited...
    const mu::engraving::AutomationPointKey ref = pointKey(key, oldPointData);

    const mu::engraving::AutomationCurve& curve = automationData()->curve(ref.curveKey);

    //! NOTE: Point in/out values are rescaled to the display range - higher value == lower Y...
    const std::optional<mu::engraving::real_t> referenceValue = mu::engraving::pointInOutValue(curve, oldPointData.tick, ref.inValue);
    IF_ASSERT_FAILED(referenceValue) {
        return std::nullopt;
    }
    const bool isMuseSampler = isMuseSamplerDynamics(staff, newTick);
    const mu::engraving::real_t newValue = NotationAutomationDisplayMapping::fromDisplay(currentAutomationType(), isMuseSampler, 1.0 - y,
                                                                                         *referenceValue);

    // STEP 4 - Update the point's value, and move it to the new tick if necessary...
    mu::engraving::AutomationPointEdits edits = mu::engraving::pointEdits(curve, ref, newTick, newValue);
    editAutomationPoints(ref.curveKey, edits);

    //! NOTE: A point that has been moved to another tick is a "both" point
    const bool inValue = newTick == ref.tick && ref.inValue;
    return mu::engraving::AutomationPointKey { ref.curveKey, newTick, inValue };
}

std::optional<mu::engraving::AutomationPointKey> NotationAutomationController::requestAddPoint(const PolylineKey& key, qreal x, qreal y,
                                                                                               bool useCurveValue)
{
    IF_ASSERT_FAILED(key.isValid()) {
        return std::nullopt;
    }

    const Staff* staff = score() ? score()->staff(key.staffIdx) : nullptr;
    IF_ASSERT_FAILED(staff) {
        return std::nullopt;
    }

    const PolylineData data = polylineData(key);
    IF_ASSERT_FAILED(data.polyline) {
        return std::nullopt;
    }

    //! NOTE: No need to clamp x here - tickAtX can't resolve to a tick outside the region...
    const std::optional<int> newTick = data.region.tickAtX(x);
    if (!newTick) {
        return std::nullopt;
    }

    const mu::engraving::AutomationCurveKey curveKey = currentCurveKey(staff);
    const mu::engraving::AutomationCurve& curve = automationData()->curve(curveKey);

    //! A click lands on the drawn line, which may be clamped, so keep the curve's own value. A dragged point
    //! is placed wherever the user dropped it, so its y is used instead...
    const std::optional<muse::real_t> curveValue = useCurveValue ? mu::engraving::evaluateCurveAt(curve, *newTick) : std::nullopt;

    const bool isMuseSampler = isMuseSamplerDynamics(staff, *newTick);

    mu::engraving::AutomationPoint newPoint;
    newPoint.value.outValue = curveValue ? *curveValue
                              : NotationAutomationDisplayMapping::fromDisplay(currentAutomationType(), isMuseSampler, 1.0 - y);
    newPoint.value.inValue = mu::engraving::AutomationPoint::ExplicitArrival { newPoint.value.outValue,
                                                                               mu::engraving::AutomationPoint::Ease::none() };
    newPoint.generated = false;

    mu::engraving::AutomationPointEdits edits {
        { *newTick, SetPoint { newPoint } }
    };

    editAutomationPoints(curveKey, edits);

    return mu::engraving::AutomationPointKey { curveKey, *newTick, false };
}

bool NotationAutomationController::requestRemovePoint(const PointData& pointData, const PolylineKey& key)
{
    IF_ASSERT_FAILED(key.isValid()) {
        return false;
    }

    const mu::engraving::AutomationPoint* automationPoint = automationPointAt(key, pointData.tick);
    if (!automationPoint || automationPoint->generated || automationPoint->itemId.has_value()) {
        return false;
    }

    const Staff* staff = score() ? score()->staff(key.staffIdx) : nullptr;
    IF_ASSERT_FAILED(staff) {
        return false;
    }

    const mu::engraving::AutomationCurveKey curveKey = currentCurveKey(staff);

    mu::engraving::AutomationPointEdits edits {
        { pointData.tick, ErasePoint {} }
    };

    editAutomationPoints(curveKey, edits);

    return true;
}

void NotationAutomationController::editAutomationPoints(const mu::engraving::AutomationCurveKey& key,
                                                        mu::engraving::AutomationPointEdits& edits)
{
    const INotationAutomationPtr notationAutomation = automation();
    IF_ASSERT_FAILED(notationAutomation) {
        return;
    }

    notationAutomation->editPoints(key, edits);
}

PolylineData NotationAutomationController::polylineData(const PolylineKey& key) const
{
    const auto it = m_polylinesDataMap.find(key);
    IF_ASSERT_FAILED(it != m_polylinesDataMap.end()) {
        return PolylineData();
    }

    return it->second;
}

void NotationAutomationController::setPolylinePointsData(const PolylineKey& key, const std::vector<PointData>& pointsData)
{
    const auto it = m_polylinesDataMap.find(key);
    IF_ASSERT_FAILED(it != m_polylinesDataMap.end()) {
        return;
    }

    it->second.pointsData = pointsData;
}

const mu::engraving::AutomationPoint* NotationAutomationController::automationPointAt(const PolylineKey& key, int tick) const
{
    const Staff* staff = score() ? score()->staff(key.staffIdx) : nullptr;
    IF_ASSERT_FAILED(staff && automationData()) {
        return nullptr;
    }

    const mu::engraving::AutomationCurveKey curveKey = currentCurveKey(staff);
    const mu::engraving::AutomationCurve& curve = automationData()->curve(curveKey);
    const auto it = curve.find(tick);
    if (it == curve.end()) {
        return nullptr;
    }

    return &it->second;
}

bool NotationAutomationController::isMuseSamplerDynamics(const Staff* staff, int tick) const
{
    if (currentAutomationType() != AutomationType::Dynamics) {
        return false;
    }

    const project::INotationProjectPtr notationProject = projectSession()->project();
    const project::IProjectAudioSettingsPtr settings = notationProject ? notationProject->audioSettings() : nullptr;
    const Part* part = staff ? staff->part() : nullptr;
    if (!settings || !part) {
        return false;
    }

    const InstrumentTrackId trackId { part->id(), part->instrumentId(Fraction::fromTicks(tick)) };
    return muse::audio::isResourceType(settings->trackInputParams(trackId).resourceMeta,
                                       muse::audio::AudioResourceType::MuseSamplerSoundPack);
}

void NotationAutomationController::updateEditedPoint(PolylinePlot* polyline, qreal x, qreal y)
{
    IF_ASSERT_FAILED(polyline && m_linesParent) {
        return;
    }

    // x & y are normalized (0..1) relative to the polyline
    const QPointF pointPos(x * polyline->width(), y * polyline->height());
    const QPointF viewPos = polyline->mapToItem(m_linesParent, pointPos);
    const QString val = QString::number(1.0 - y, 'f', 1); // TODO: Use the actual units of the edited parameter...

    m_editedPointDataChannel.send(viewPos, val);
    m_currentlyEditedPolyline = polyline;
}

muse::async::Channel<const QPointF&, const QString&> NotationAutomationController::editedPointDataChannel() const
{
    return m_editedPointDataChannel;
}

std::vector<muse::PointF> NotationAutomationController::automationWidgetAnchorPositions(const muse::RectF& viewport) const
{
    std::vector<muse::PointF> positions;
    if (!score()) {
        return positions;
    }

    for (const System* system : score()->systems()) {
        if (!system->firstMeasure() || system->firstVisibleStaff() == muse::nidx) {
            continue;
        }

        const muse::RectF systemRect = system->canvasBoundingRect();
        if (!systemRect.intersects(viewport)) {
            continue;
        }

        const SysStaff* sysStaff = system->staff(system->firstVisibleStaff());
        const muse::RectF staffCanvasRect = sysStaff->bbox().translated(system->canvasPos());

        const Segment* firstSeg = system->firstMeasure()->first(SegmentType::Duration);
        const qreal x = firstSeg ? firstSeg->canvasX() : staffCanvasRect.x();

        const muse::PointF staffTopView = m_viewMatrix.map(muse::PointF(x, staffCanvasRect.y()));
        positions.emplace_back(std::max(AUTOMATION_WIDGET_STAFF_DISTANCE, staffTopView.x()),
                               staffTopView.y() - AUTOMATION_WIDGET_STAFF_DISTANCE);
    }

    return positions;
}

bool NotationAutomationController::selectPointAtPosition(const QPointF& viewPos)
{
    IF_ASSERT_FAILED(m_linesParent) {
        return false;
    }

    for (const auto& [key, data] : m_polylinesDataMap) {
        PolylinePlot* polyline = data.polyline;
        if (!polyline || !polyline->isVisible()) {
            continue;
        }

        const QPointF posInPolyline = polyline->mapFromItem(m_linesParent, viewPos);
        const int pointIdx = polyline->pointIndexAtPx(posInPolyline);
        if (pointIdx < 0 || pointIdx >= static_cast<int>(data.pointsData.size())) {
            continue;
        }

        selectPoints({ pointKey(key, data.pointsData.at(pointIdx)) });
        return true;
    }

    return false;
}

void NotationAutomationController::onActionFinished(const AutomationActionResult& result)
{
    using Action = AutomationActionResult::Action;
    using Status = AutomationActionResult::Status;

    if (!m_linesParent || !m_linesParent->isVisible()) {
        return;
    }

    //! NOTE: The polylines follow changes to the automation data asynchronously, so they're brought up to date first
    processPendingChanges();

    switch (result.status) {
    case Status::Done:
        break;
    case Status::NoTarget:
        announce(NotationAutomationAccessibility::noTargetDescription(result.direction, !result.previousSelection.empty()));
        return;
    case Status::NoSelection:
        announce(NotationAutomationAccessibility::noSelectionDescription());
        return;
    case Status::NotAllowed:
        announce(result.action == Action::Delete ? NotationAutomationAccessibility::cannotDeleteDescription()
                 : NotationAutomationAccessibility::cannotMoveDescription());
        return;
    }

    const std::vector<mu::engraving::AutomationPointKey> selection = automation() ? automation()->selectedPoints()
                                                                     : std::vector<mu::engraving::AutomationPointKey>();
    int pointIdx = -1;
    const std::optional<PolylineKey> polylineKey = selection.empty() ? std::nullopt : findPolylinePoint(selection.front(), pointIdx);

    switch (result.action) {
    case Action::Navigate: {
        if (!polylineKey) {
            return;
        }

        const mu::engraving::AutomationCurveKey& curveKey = selection.front().curveKey;
        const bool scopeChanged = std::none_of(result.previousSelection.begin(), result.previousSelection.end(),
                                               [&curveKey](const mu::engraving::AutomationPointKey& ref) {
                return ref.curveKey == curveKey;
            });

        showPoint(*polylineKey, pointIdx);
        announcePoint(*polylineKey, pointIdx, scopeChanged);
        break;
    }
    case Action::NudgeValue: {
        int selectedPointIdx = -1;
        if (const std::optional<PolylineKey> selectedPolylineKey = firstSelectedPolylinePoint(selectedPointIdx)) {
            const PolylineData data = polylineData(*selectedPolylineKey);
            const PointData& pointData = data.pointsData.at(selectedPointIdx);

            NotationAutomationAccessibility::PointInfo info;
            info.lane = notationConfiguration()->currentAutomationLane();
            info.pointType = pointData.pointType;
            info.value = pointValue(*selectedPolylineKey, pointData);
            announce(NotationAutomationAccessibility::valueDescription(info));
        }

        showValueTooltip();
        break;
    }
    case Action::NudgePosition: {
        if (polylineKey) {
            showPoint(*polylineKey, pointIdx);
        }

        if (!selection.empty()) {
            NotationAutomationAccessibility::PointInfo info;
            info.staff = staffOfCurve(selection.front().curveKey);
            info.tick = selection.front().tick;
            announce(NotationAutomationAccessibility::positionDescription(info));
        }

        showValueTooltip();
        break;
    }
    case Action::Delete: {
        if (!polylineKey) {
            announce(NotationAutomationAccessibility::deletedDescription());
            return;
        }

        showPoint(*polylineKey, pointIdx);
        announcePoint(*polylineKey, pointIdx, /*includeScope*/ false, NotationAutomationAccessibility::deletedDescription());
        break;
    }
    }
}

mu::engraving::AutomationPointKey NotationAutomationController::pointKey(const PolylineKey& key, const PointData& pointData) const
{
    const Staff* staff = score() ? score()->staff(key.staffIdx) : nullptr;
    const bool inValue = pointData.pointType == PointData::PointType::IN;
    return mu::engraving::AutomationPointKey { currentCurveKey(staff), pointData.tick, inValue };
}

bool NotationAutomationController::isInPolyline(const mu::engraving::AutomationPointKey& ref, const PolylineKey& key,
                                                const PolylineData& data) const
{
    const Staff* staff = score() ? score()->staff(key.staffIdx) : nullptr;
    return data.region.contains(ref.tick) && currentCurveKey(staff) == ref.curveKey;
}

std::optional<PolylineKey> NotationAutomationController::findPolylinePoint(const mu::engraving::AutomationPointKey& ref,
                                                                           int& pointIdx) const
{
    for (const auto& [key, data] : m_polylinesDataMap) {
        if (!isInPolyline(ref, key, data)) {
            continue;
        }

        const int idx = pointIndexOf(data.pointsData, ref);
        if (idx != -1) {
            pointIdx = idx;
            return key;
        }
    }

    return std::nullopt;
}

std::optional<PolylineKey> NotationAutomationController::firstSelectedPolylinePoint(int& pointIdx) const
{
    for (const auto& [key, data] : m_polylinesDataMap) {
        if (!data.polyline || !data.polyline->hasSelectedPoints()) {
            continue;
        }

        for (const int idx : data.polyline->selectedPointsIndices()) {
            if (idx < static_cast<int>(data.pointsData.size())) {
                pointIdx = idx;
                return key;
            }
        }
    }

    return std::nullopt;
}

const Staff* NotationAutomationController::staffOfCurve(const mu::engraving::AutomationCurveKey& key) const
{
    return score() && key.isValid() ? score()->staff(muse::indexOf(m_staffCurveKeys, key)) : nullptr;
}

void NotationAutomationController::selectPoints(const std::vector<mu::engraving::AutomationPointKey>& points)
{
    if (const INotationAutomationPtr notationAutomation = automation()) {
        notationAutomation->setSelectedPoints(points);
    }
}

//! NOTE: Only one polyline holds the selection at a time (e.g. clicking a point deselects the points of the others)
void NotationAutomationController::onPolylineSelectionChanged(const PolylineKey& key)
{
    const INotationAutomationPtr notationAutomation = automation();
    const PolylineData data = polylineData(key);
    if (!notationAutomation || !data.polyline) {
        return;
    }

    std::vector<mu::engraving::AutomationPointKey> selection;
    if (data.polyline->hasSelectedPoints()) {
        for (const int pointIdx : data.polyline->selectedPointsIndices()) {
            if (pointIdx < static_cast<int>(data.pointsData.size()) && !data.pointsData.at(pointIdx).isPending) {
                selection.push_back(pointKey(key, data.pointsData.at(pointIdx)));
            }
        }
    } else {
        selection = notationAutomation->selectedPoints();
        muse::remove_if(selection, [this, &key, &data](const mu::engraving::AutomationPointKey& ref) {
            return isInPolyline(ref, key, data);
        });
    }

    //! NOTE: The polyline already shows this selection (and may hold a point that isn't in the model yet)
    m_selectionSourcePolyline = data.polyline;
    notationAutomation->setSelectedPoints(selection);
    m_selectionSourcePolyline = nullptr;
}

void NotationAutomationController::applySelectedPoints()
{
    const INotationAutomationPtr notationAutomation = automation();
    const std::vector<mu::engraving::AutomationPointKey> selection = notationAutomation ? notationAutomation->selectedPoints()
                                                                     : std::vector<mu::engraving::AutomationPointKey>();

    for (const auto& [key, data] : m_polylinesDataMap) {
        applySelectedPoints(selection, key, data);
    }
}

void NotationAutomationController::applySelectedPoints(const std::vector<mu::engraving::AutomationPointKey>& selection,
                                                       const PolylineKey& key, const PolylineData& data)
{
    if (!data.polyline || data.polyline == m_selectionSourcePolyline) {
        return;
    }

    QVector<int> indices;
    for (const mu::engraving::AutomationPointKey& ref : selection) {
        if (!isInPolyline(ref, key, data)) {
            continue;
        }

        const int pointIdx = pointIndexOf(data.pointsData, ref);
        if (pointIdx != -1 && !indices.contains(pointIdx)) {
            indices.push_back(pointIdx);
        }
    }

    m_applyingSelection = true;
    data.polyline->setSelectedPointsIndices(indices);
    m_applyingSelection = false;
}

void NotationAutomationController::showPoint(const PolylineKey& key, int pointIdx)
{
    const PolylineData data = polylineData(key);

    const muse::RectF regionRect = data.region.canvasRect(key.staffIdx);
    IF_ASSERT_FAILED(regionRect.isValid() && pointIdx >= 0 && pointIdx < static_cast<int>(data.pointsData.size())) {
        return;
    }

    // Points are positioned relative to their region - show a staff-high square around the point
    const double x = regionRect.x() + data.pointsData.at(pointIdx).pointF.x() * regionRect.width();
    const double size = regionRect.height();
    m_showRectRequested.send(muse::RectF(x - size / 2.0, regionRect.y(), size, size));
}

void NotationAutomationController::announcePoint(const PolylineKey& key, int pointIdx, bool includeScope, const muse::String& prefix)
{
    const PolylineData data = polylineData(key);

    const Staff* staff = score() ? score()->staff(key.staffIdx) : nullptr;
    IF_ASSERT_FAILED(staff && pointIdx >= 0 && pointIdx < static_cast<int>(data.pointsData.size())) {
        return;
    }

    const PointData& pointData = data.pointsData.at(pointIdx);

    NotationAutomationAccessibility::PointInfo info;
    info.lane = notationConfiguration()->currentAutomationLane();
    info.curveKey = currentCurveKey(staff);
    info.staff = staff;
    info.tick = pointData.tick;
    info.pointType = pointData.pointType;
    info.value = pointValue(key, pointData);

    const muse::String description = NotationAutomationAccessibility::pointDescription(info, includeScope);
    announce(prefix.isEmpty() ? description : muse::String(u"%1, %2").arg(prefix, description));
}

void NotationAutomationController::setAccessibleParent(muse::ui::AccessibleItem* parent)
{
    m_accessibleParent = parent;

    if (m_accessibleItem) {
        m_accessibleItem->setAccessibleParent(parent);
    }
}

//! NOTE: A single accessible item takes focus for the announcements - its name is changed to the announcement
void NotationAutomationController::announce(const muse::String& announcement)
{
    if (announcement.isEmpty()) {
        return;
    }

    if (!m_accessibleItem) {
        m_accessibleItem = new muse::ui::AccessibleItem(iocContext(), m_linesParent);
        m_accessibleItem->setRole(muse::ui::MUAccessible::Role::ElementOnScore);
        m_accessibleItem->setAccessibleParent(m_accessibleParent);
        m_accessibleItem->componentComplete();
    }

    // Otherwise the focused score element (e.g. the first measure) would be found as the focused item instead
    setScoreAccessibilityEnabled(false);

    // An unchanged name doesn't notify anything, so re-focus the item to have it announced again
    const QString name = announcement.toQString();
    if (m_accessibleItem->name() == name) {
        m_accessibleItem->setState(muse::ui::AccessibleItem::State::Focused, false);
    } else {
        m_accessibleItem->setName(name);
    }

    m_accessibleItem->setState(muse::ui::AccessibleItem::State::Focused, true);
}

//! NOTE: The tooltip stays on the first selected point until the selection changes (see hideValueTooltip)
void NotationAutomationController::showValueTooltip()
{
    int pointIdx = -1;
    const std::optional<PolylineKey> key = firstSelectedPolylinePoint(pointIdx);
    if (!key) {
        hideValueTooltip();
        return;
    }

    const PolylineData data = polylineData(*key);
    IF_ASSERT_FAILED(data.polyline && m_linesParent) {
        return;
    }

    const PointData& pointData = data.pointsData.at(pointIdx);
    const std::optional<muse::real_t> value = pointValue(*key, pointData);
    if (!value) {
        hideValueTooltip();
        return;
    }

    const QPointF pointPos(pointData.pointF.x() * data.polyline->width(), pointData.pointF.y() * data.polyline->height());
    const QPointF viewPos = data.polyline->mapToItem(m_linesParent, pointPos);

    m_valueTooltipShown = true;
    m_editedPointDataChannel.send(viewPos, NotationAutomationDisplayMapping::valueText(currentAutomationType(), *value).toQString());
}

void NotationAutomationController::hideValueTooltip()
{
    if (!m_valueTooltipShown) {
        return;
    }

    m_valueTooltipShown = false;
    m_editedPointDataChannel.send(QPointF(), QString());
}

void NotationAutomationController::announceSelectedPoint()
{
    if (!automation() || !automation()->isAutomationModeEnabled() || !m_linesParent || !m_linesParent->isVisible()) {
        return;
    }

    int pointIdx = -1;
    if (const std::optional<PolylineKey> key = firstSelectedPolylinePoint(pointIdx)) {
        announcePoint(*key, pointIdx, true);
    }
}

void NotationAutomationController::releaseAccessibleFocus(bool restoreScoreFocus)
{
    if (!m_accessibleItem || !m_accessibleItem->focused()) {
        return;
    }

    m_accessibleItem->setState(muse::ui::AccessibleItem::State::Focused, false);

    if (restoreScoreFocus) {
        setScoreAccessibilityEnabled(true);
    }
}

void NotationAutomationController::setScoreAccessibilityEnabled(bool enabled)
{
    if (const INotationPtr notation = currentNotation()) {
        notation->accessibility()->setEnabled(enabled);
    }
}

std::optional<muse::real_t> NotationAutomationController::pointValue(const PolylineKey& key, const PointData& pointData) const
{
    const Staff* staff = score() ? score()->staff(key.staffIdx) : nullptr;
    if (!staff || !automationData()) {
        return std::nullopt;
    }

    const mu::engraving::AutomationCurve& curve = automationData()->curve(currentCurveKey(staff));
    const auto it = curve.find(pointData.tick);
    if (it == curve.end()) {
        return std::nullopt;
    }

    return pointData.pointType == PointData::PointType::IN ? mu::engraving::resolveInValue(curve, it) : it->second.value.outValue;
}

muse::async::Channel<muse::RectF> NotationAutomationController::showRectRequested() const
{
    return m_showRectRequested;
}

AutomationType NotationAutomationController::currentAutomationType() const
{
    return automationTypeOf(notationConfiguration()->currentAutomationLane());
}

AutomationCurveKey NotationAutomationController::currentCurveKey(const Staff* staff) const
{
    return staff ? muse::value(m_staffCurveKeys, staff->idx()) : AutomationCurveKey();
}

INotationAutomationPtr NotationAutomationController::automation() const
{
    const IMasterNotationPtr masterNotation = projectSession()->masterNotation();
    return masterNotation ? masterNotation->automation() : nullptr;
}

INotationPtr NotationAutomationController::currentNotation() const
{
    return projectSession()->currentNotation();
}

mu::engraving::AutomationDataConstPtr NotationAutomationController::automationData() const
{
    const INotationAutomationPtr notationAutomation = automation();
    return notationAutomation ? notationAutomation->automationData() : nullptr;
}

mu::engraving::Score* NotationAutomationController::score() const
{
    return currentNotation() ? currentNotation()->elements()->msScore() : nullptr;
}
