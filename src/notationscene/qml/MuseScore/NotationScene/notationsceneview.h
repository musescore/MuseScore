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
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include <QQuickPaintedItem>

#include "modularity/ioc.h"
#include "notation/view/inotationviewconfiguration.h"
#include "notation/view/notationviewbase.h"
#include "notationscene/internal/wallpaperloader.h"

namespace mu::notation {
//! NOTE The view of the notation scene on the desktop (QtQuick): the score of the scene.
//! The scene (NotationScene) keeps it and paints the controls over the score.
//! The redraw asks the item of the scene to update, the wallpaper of the pages is the one of the desktop
class NotationSceneView : public NotationViewBase
{
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;

public:
    NotationSceneView(QQuickPaintedItem* item, const muse::Contextable::GetContext& getContext);

    void scheduleRedraw(const muse::RectF& rect = muse::RectF()) override;
    muse::draw::Pixmap foregroundWallpaper() const override;

private:
    muse::RectF correctDrawRect(const muse::RectF& rect) const;

    QQuickPaintedItem* m_item = nullptr;
    mutable WallpaperLoader m_foregroundWallpaperLoader;
};
}
