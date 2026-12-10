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

#include <QTimer>
#include <qqmlintegration.h>

#include "abstractnotationpaintview.h"
#include "practice/ipracticecontroller.h"

namespace mu::notation {
class NotationPaintView : public AbstractNotationPaintView
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit NotationPaintView(QQuickItem* parent = nullptr);

private:
    void onLoadNotation(INotationPtr notation) override;
    void onUnloadNotation(INotationPtr notation) override;

    void initZoomAndPosition() override;

    void onMatrixChanged(const muse::draw::Transform& oldMatrix, const muse::draw::Transform& newMatrix,
                         bool overrideZoomType = true) override;

    bool m_isLocalMatrixUpdate = false;
};

class PracticeNotationPaintView : public NotationPaintView
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool practiceMode READ practiceMode WRITE setPracticeMode NOTIFY practiceModeChanged)
    Q_PROPERTY(bool persistentPlaybackCursor READ persistentPlaybackCursor WRITE setPersistentPlaybackCursor
               NOTIFY persistentPlaybackCursorChanged)

    muse::ContextInject<practice::IPracticeController> practiceController = { this };

public:
    explicit PracticeNotationPaintView(QQuickItem* parent = nullptr);

    bool practiceMode() const;
    void setPracticeMode(bool practiceMode);
    bool persistentPlaybackCursor() const;
    void setPersistentPlaybackCursor(bool persistent);

signals:
    void practiceModeChanged();
    void persistentPlaybackCursorChanged();

protected:
    void onNotationSetup() override;
    void onPlayingChanged() override;
    void onPlaybackPositionChanged(muse::midi::tick_t tick) override;
    void updatePlaybackCursorAppearance() override;
    void paintOverlay(muse::draw::Painter* painter) override;
    bool practicePainting() const override;
    muse::RectF playbackCursorFollowRect(const muse::RectF& cursorRect) const override;
    bool shouldFollowPlaybackCursor() const override;

private:
    void onPracticeSessionChanged();
    std::optional<muse::midi::tick_t> waitingCursorTick() const;
    void paintWrongNoteMarks(muse::draw::Painter* painter, const mu::practice::PracticeFeedback& feedback);

    QTimer m_wrongMarkTimer;
    bool m_practiceMode = false;
    bool m_persistentPlaybackCursor = false;
};
}
