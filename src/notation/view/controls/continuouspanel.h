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

#pragma once

#include <memory>
#include <vector>

#include "modularity/ioc.h"
#include "notation/inotationconfiguration.h"
#include "notation/view/inotationviewconfiguration.h"
#include "engraving/iengravingconfiguration.h"
#include "engraving/rendering/iscorerenderer.h"

#include "draw/types/geometry.h"
#include "notation/inotation.h"
#include "notation/view/controls/icontinuouspanelcontrol.h"

namespace mu::engraving {
class Score;
class Text;
class Clef;
class KeySig;
class TimeSig;
class BarLine;
class Segment;
}

namespace muse::draw {
class Painter;
}

namespace mu::notation {
//! NOTE The panel of the continuous view: the names of the staves, the clefs, the key and time signatures at the left of the view
class ContinuousPanel : public IContinuousPanelControl
{
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;
    muse::GlobalInject<engraving::IEngravingConfiguration> engravingConfiguration;
    muse::GlobalInject<engraving::rendering::IScoreRenderer> scoreRender;

public:
    ContinuousPanel() = default;
    ~ContinuousPanel() override;

    void setNotation(INotationPtr notation) override;

    bool visible() const override;
    void setVisible(bool visible) override;

    muse::RectF geometry() const override;

    double width() const override;

    void paint(muse::draw::Painter* painter, const SceneControlContext& ctx) override;

    muse::async::Notification changed() const override;

private:
    void clearCache();
    void ensureCacheSize(size_t staffCount);

    INotationPtr m_notation;
    bool m_visible = false;
    double m_width = 0;
    muse::RectF m_rect;
    muse::RectF m_geometry;
    muse::async::Notification m_changed;

    mu::engraving::Text* m_cachedMeasureNumberText = nullptr;
    std::vector<mu::engraving::Text*> m_cachedStaffNameTexts;
    std::vector<mu::engraving::Clef*> m_cachedClefs;
    std::vector<mu::engraving::KeySig*> m_cachedKeySigs;
    std::vector<mu::engraving::TimeSig*> m_cachedTimeSigs;
    std::vector<mu::engraving::BarLine*> m_cachedBarLines;
};
}
