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

#pragma once

#include <map>
#include <optional>
#include <vector>
#include <QPointer>
#include <QQuickItem>

#include "project/iprojectsession.h"
#include "async/asyncable.h"
#include "global/async/channel.h"
#include "draw/types/geometry.h"
#include "global/types/string.h"
#include "ui/qml/Muse/Ui/qmlaccessible.h"
#include "ui/iuiconfiguration.h"
#include "ui/iuicontextconfiguration.h"
#include "notation/notationtypes.h"
#include "notation/inotationautomation.h"
#include "notation/inotationconfiguration.h"
#include "notation/view/inotationviewconfiguration.h"
#include "notation/inotationcontextconfiguration.h"
#include "engraving/automation/automationdata.h"
#include "engraving/automation/automationtypes.h"

#include "automation/notationautomationtypes.h"

namespace mu::engraving {
class Staff;
struct ScoreChanges;
}

namespace mu::notation {
class NotationAutomationController : public muse::Contextable, public muse::async::Asyncable
{
    muse::ContextInject<mu::project::IProjectSession> projectSession = { this };
    muse::ContextInject<muse::ui::IUiContextConfiguration> uiContextConfiguration = { this };
    muse::GlobalInject<muse::ui::IUiConfiguration> uiConfiguration;
    muse::GlobalInject<INotationConfiguration> notationConfiguration;
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;
    muse::ContextInject<INotationContextConfiguration> notationContextConfiguration = { this };
    muse::GlobalInject<mu::engraving::IEngravingConfiguration> engravingConfiguration;

public:
    NotationAutomationController(QQuickItem* linesParent, const muse::modularity::ContextPtr& iocCtx);

    void init();
    void setViewMatrix(const muse::draw::Transform& viewMatrix);

    void onActionFinished(const AutomationActionResult& result);

    void setAccessibleParent(muse::ui::AccessibleItem* parent);
    void announceSelectedPoint();
    void releaseAccessibleFocus(bool restoreScoreFocus);
    void hideValueTooltip();

    bool selectPointAtPosition(const QPointF& viewPos);

    muse::async::Channel</*viewPos*/ const QPointF&, /*val*/ const QString&> editedPointDataChannel() const;
    muse::async::Channel<muse::RectF> showRectRequested() const;

    // "anchor position" refers to the desired bottom left of a widget...
    std::vector<muse::PointF> automationWidgetAnchorPositions(const muse::RectF& viewport) const;

private:
    struct TickStaffRange {
        int tickFrom = -1;
        int tickTo = -1;
        staff_idx_t staffIdxFrom = muse::nidx;
        staff_idx_t staffIdxTo = muse::nidx;
    };

    struct PendingScoreState {
        bool hasChanges = false;
        bool structural = false;
        std::optional<TickStaffRange> boundary;
    };

    std::vector<PointData> pointsDataInStaffRegion(const mu::engraving::Staff* staff, const mu::engraving::AutomationRegion& region) const;

    mu::engraving::AutomationType currentAutomationType() const;
    mu::engraving::AutomationCurveKey currentCurveKey(const mu::engraving::Staff* staff) const;

    void applyPolylineStyle(muse::uicomponents::PolylinePlot* polyline, const PolylineKey& key) const;
    void applyPolylineColors(muse::uicomponents::PolylinePlot* polyline, const PolylineKey& key) const;
    // TODO: apply within a range? (for efficiency)
    void applyPolylineColorsUnderLine(muse::uicomponents::PolylinePlot* polyline, const PolylineKey& key) const;
    void applyPolylineEdgeValues(muse::uicomponents::PolylinePlot* polyline, const PolylineKey& key) const;

    QColor inversionRelativeColor(const muse::ui::ThemeStyleKey& key) const;

    void updatePolylinesGeometry();
    void updatePolylinesColors();
    void onCurrentNotationChanged();

    void deleteAllPolylines();
    void rebuildAllPolylines();
    void buildAndAddPolylinesForSystem(const System* system);
    void buildAndAddPolylinesForStaff(const System* system, staff_idx_t staffIdx);
    void buildAndAddPolylineForStaffRegion(const mu::engraving::Staff* staff, const mu::engraving::AutomationRegion& region);

    void rebuildPolylinePoints(const PolylineKey& key);

    void mergePendingChanges(const mu::engraving::AutomationChanges& changes);
    void mergePendingScoreChanges(const mu::engraving::ScoreChanges& changes);
    void scheduleUpdate();
    void processPendingChanges();
    void applyAutomationChanges(const mu::engraving::AutomationChanges& changes);

    std::optional<mu::engraving::AutomationPointKey> requestEditPoint(const PointData& oldPointData, const PolylineKey& key, qreal x,
                                                                      qreal y);
    std::optional<mu::engraving::AutomationPointKey> requestAddPoint(const PolylineKey& key, qreal x, qreal y, bool useCurveValue);
    bool requestRemovePoint(const PointData& pointData, const PolylineKey& key);
    void editAutomationPoints(const mu::engraving::AutomationCurveKey& key, mu::engraving::AutomationPointEdits& edits);

    PolylineData polylineData(const PolylineKey& key) const;
    void setPolylinePointsData(const PolylineKey& key, const std::vector<PointData>& pointsData);

    const mu::engraving::AutomationPoint* automationPointAt(const PolylineKey& key, int tick) const;

    bool isMuseSamplerDynamics(const mu::engraving::Staff* staff, int tick) const;

    void updateEditedPoint(muse::uicomponents::PolylinePlot* polyline, qreal x, qreal y);

    mu::engraving::AutomationPointKey pointKey(const PolylineKey& key, const PointData& pointData) const;
    bool isInPolyline(const mu::engraving::AutomationPointKey& ref, const PolylineKey& key, const PolylineData& data) const;
    std::optional<PolylineKey> findPolylinePoint(const mu::engraving::AutomationPointKey& ref, int& pointIdx) const;
    std::optional<PolylineKey> firstSelectedPolylinePoint(int& pointIdx) const;
    const mu::engraving::Staff* staffOfCurve(const mu::engraving::AutomationCurveKey& key) const;

    void selectPoints(const std::vector<mu::engraving::AutomationPointKey>& points);
    void onPolylineSelectionChanged(const PolylineKey& key);
    void applySelectedPoints();
    void applySelectedPoints(const std::vector<mu::engraving::AutomationPointKey>& selection, const PolylineKey& key,
                             const PolylineData& data);

    void showPoint(const PolylineKey& key, int pointIdx);
    void announcePoint(const PolylineKey& key, int pointIdx, bool includeScope, const muse::String& prefix = muse::String());
    void announce(const muse::String& announcement);
    void showValueTooltip();
    void setScoreAccessibilityEnabled(bool enabled);
    std::optional<muse::real_t> pointValue(const PolylineKey& key, const PointData& pointData) const;

    INotationAutomationPtr automation() const;
    mu::engraving::AutomationDataConstPtr automationData() const;
    INotationPtr currentNotation() const;
    mu::engraving::Score* score() const;

    QQuickItem* m_linesParent = nullptr;
    QPointer<muse::ui::AccessibleItem> m_accessibleParent;
    QPointer<muse::ui::AccessibleItem> m_accessibleItem;

    PolylineMap m_polylinesDataMap;
    mu::engraving::AutomationCurveKeyList m_staffCurveKeys;
    muse::draw::Transform m_viewMatrix;

    mu::engraving::AutomationChanges m_pendingChanges;
    PendingScoreState m_pendingScoreState;
    bool m_updateScheduled = false;

    muse::uicomponents::PolylinePlot* m_currentlyEditedPolyline = nullptr;
    const muse::uicomponents::PolylinePlot* m_selectionSourcePolyline = nullptr;
    bool m_applyingSelection = false;
    bool m_valueTooltipShown = false;

    muse::async::Channel</*viewPos*/ const QPointF&, /*val*/ const QString&> m_editedPointDataChannel;
    muse::async::Channel<muse::RectF> m_showRectRequested;
};
}
