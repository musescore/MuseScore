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
#include "notationscene.h"

#include <QCursor>

#include "abstractnotationpaintview.h"
#include "qtplaybackcursor.h"

using namespace muse;
using namespace muse::draw;
using namespace mu::notation;
using namespace mu::engraving;

NotationScene::NotationScene(AbstractNotationPaintView* view, const muse::modularity::ContextPtr& iocCtx)
    : NotationSceneBase(iocCtx), m_view(view)
{
    // The cursor of the playback is painted by a separate item, the view only moves it
    setPlaybackCursorControl(std::make_shared<QtPlaybackCursor>(iocCtx));
}

void NotationScene::scheduleRedraw(const RectF& viewRect)
{
    m_view->scheduleRedraw(viewRect);
}

void NotationScene::setViewCursor(ViewCursor cursor)
{
    m_view->setViewCursor(cursor);
}

void NotationScene::startOutgoingDrag(const OutgoingDrag& drag, const PointF& hotSpot)
{
    m_view->startOutgoingDrag(drag, hotSpot);
}

bool NotationScene::isOutgoingDragStarted() const
{
    return m_view->isOutgoingDragStarted();
}

void NotationScene::endOutgoingDrag()
{
    m_view->endOutgoingDrag();
}

void NotationScene::showSearch()
{
    emit m_view->showSearchRequested();
}

void NotationScene::openContextMenu(ElementType elementType, const PointF& viewPos)
{
    emit m_view->showContextMenuRequested(static_cast<int>(elementType), viewPos.toQPointF());
}

void NotationScene::closeContextMenu()
{
    emit m_view->hideContextMenuRequested();
}

void NotationScene::openElementPopup(ElementPopupType popupType)
{
    emit m_view->showElementPopupRequested(static_cast<AbstractElementPopupModel::PopupModelType>(popupType));
}

void NotationScene::closeElementPopup()
{
    emit m_view->hideElementPopupRequested();
}

void NotationScene::requestFocus()
{
    emit m_view->activeFocusRequested();
}

void NotationScene::setTextInputActive(bool active)
{
    m_view->setFlag(QQuickItem::ItemAcceptsInputMethod, active);
    m_view->setFocus(false); // Remove focus once so that the IME reloads the state
    m_view->forceFocusIn();
}

void NotationScene::onMatrixChanged(const Transform& oldMatrix, const Transform& newMatrix, bool overrideZoomType)
{
    NotationSceneBase::onMatrixChanged(oldMatrix, newMatrix, overrideZoomType);
    m_view->onMatrixChanged(oldMatrix, newMatrix, overrideZoomType);
}

void NotationScene::scheduleAdvance()
{
    m_view->scheduleSceneAdvance();
}

void NotationScene::onPlayingChanged(bool isPlaying)
{
    m_view->onPlayingChanged(isPlaying);
}

void NotationScene::onPlaybackCursorChanged()
{
    // The cursor is a separate item, it is moved without the redraw of the view
    m_view->onPlaybackCursorRectChanged();
}

PointF NotationScene::pointerPosition() const
{
    return PointF::fromQPointF(m_view->mapFromGlobal(QCursor::pos()));
}

void NotationScene::onNoteInputStateChanged()
{
    m_view->onNoteInputStateChanged();
    NotationSceneBase::onNoteInputStateChanged();
}

Pixmap NotationScene::foregroundWallpaper() const
{
    return m_view->m_foregroundWallpaperLoader.pixmap(m_view->notationViewConfiguration()->foregroundWallpaperPath());
}
