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

#include "notation/view/notationscenebase.h"

namespace mu::notation {
class AbstractNotationPaintView;

//! NOTE The scene of the desktop: the platform part of the scene is done by the QtQuick item of the view
class NotationScene : public NotationSceneBase
{
public:
    NotationScene(AbstractNotationPaintView* view, const muse::modularity::ContextPtr& iocCtx);

    void scheduleRedraw(const muse::RectF& viewRect = muse::RectF()) override;

    void setViewCursor(ViewCursor cursor) override;

    void startOutgoingDrag(const OutgoingDrag& drag, const muse::PointF& hotSpot) override;
    bool isOutgoingDragStarted() const override;
    void endOutgoingDrag() override;

    void showContextMenu(engraving::ElementType elementType, const muse::PointF& viewPos) override;
    void hideContextMenu() override;

    void showSearch() override;

    void showElementPopup(engraving::ElementType elementType) override;
    void hideElementPopup(ElementPopupType popupType = ElementPopupType::Undefined) override;
    void toggleElementPopup(engraving::ElementType elementType) override;
    bool isElementPopupOpen(ElementPopupType popupType) const override;

protected:
    void onMatrixChanged(const muse::draw::Transform& oldMatrix, const muse::draw::Transform& newMatrix, bool overrideZoomType) override;
    void scheduleAdvance() override;
    void onPlayingChanged(bool isPlaying) override;
    void onPlaybackCursorChanged() override;
    muse::PointF pointerPosition() const override;
    void onNoteInputStateChanged() override;
    muse::draw::Pixmap foregroundWallpaper() const override;

private:
    AbstractNotationPaintView* m_view = nullptr;
};
}
