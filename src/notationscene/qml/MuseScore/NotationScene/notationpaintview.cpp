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
#include "notationpaintview.h"

#include <algorithm>
#include <chrono>

#include "engraving/dom/note.h"
#include "engraving/dom/pitchspelling.h"

#include "notation/inotationelements.h"

using namespace mu;
using namespace muse::draw;
using namespace mu::notation;

NotationPaintView::NotationPaintView(QQuickItem* parent)
    : AbstractNotationPaintView(parent)
{
}

void NotationPaintView::onLoadNotation(INotationPtr notation)
{
    m_isLocalMatrixUpdate = true;
    setMatrix(notation->viewState()->matrix());
    m_isLocalMatrixUpdate = false;

    notation->viewState()->matrixChanged().onReceive(this, [this](const Transform& matrix, NotationPaintView* sender) {
        if (sender != this) {
            m_isLocalMatrixUpdate = true;
            setMatrix(matrix);
            m_isLocalMatrixUpdate = false;
        }
    });

    AbstractNotationPaintView::onLoadNotation(notation);
}

void NotationPaintView::onUnloadNotation(INotationPtr notation)
{
    AbstractNotationPaintView::onUnloadNotation(notation);

    notation->viewState()->matrixChanged().disconnect(this);
}

void NotationPaintView::initZoomAndPosition()
{
    if (notation() && !notation()->viewState()->isMatrixInited()) {
        inputController()->initZoom();
        inputController()->initCanvasPos();
    }
}

void NotationPaintView::onMatrixChanged(const Transform& oldMatrix, const Transform& newMatrix, bool overrideZoomType)
{
    AbstractNotationPaintView::onMatrixChanged(oldMatrix, newMatrix, overrideZoomType);

    if (!m_isLocalMatrixUpdate && notation()) {
        notation()->viewState()->setMatrix(newMatrix, this);

        if (overrideZoomType) {
            notation()->viewState()->setZoomType(ZoomType::Percentage);
        }
    }
}

namespace {
const engraving::Note* resolveDisplayedPracticeNote(
    const engraving::Note* note, const engraving::Score* displayedScore)
{
    if (!note || !displayedScore || note->score() == displayedScore) {
        return note;
    }

    for (const engraving::EngravingObject* linked : note->linkList()) {
        if (linked && linked->isNote() && linked->score() == displayedScore) {
            return engraving::toNote(linked);
        }
    }

    return nullptr;
}
}

PracticeNotationPaintView::PracticeNotationPaintView(QQuickItem* parent)
    : NotationPaintView(parent)
{
    connect(&m_wrongMarkTimer, &QTimer::timeout, this, [this]() {
        scheduleRedraw();
    });
}

void PracticeNotationPaintView::onNotationSetup()
{
    NotationPaintView::onNotationSetup();

    if (!practiceController()) {
        return;
    }

    practiceController()->sessionStateChanged().onNotify(this, [this]() {
        onPracticeSessionChanged();
    });
    practiceController()->practicePositionChanged().onNotify(this, [this]() {
        if (practiceController()->sessionState().isActive) {
            movePlaybackCursor(waitingCursorTick().value_or(practiceController()->practicePositionTick()));
        } else if (m_persistentPlaybackCursor) {
            movePlaybackCursor(practiceController()->sessionState().startPositionTick);
        }
        scheduleRedraw();
    });
    practiceController()->feedbackChanged().onNotify(this, [this]() {
        if (const auto tick = waitingCursorTick()) {
            movePlaybackCursor(*tick);
        }
        scheduleRedraw();
    });
}

void PracticeNotationPaintView::onPlayingChanged()
{
    if (!notation()) {
        return;
    }
    updatePlaybackCursorAppearance();
    const auto controller = practiceController();
    const bool active = controller && controller->sessionState().isActive;
    if (const auto tick = waitingCursorTick()) {
        movePlaybackCursor(*tick);
    } else if (active) {
        movePlaybackCursor(controller->practicePositionTick());
    } else if (m_persistentPlaybackCursor && controller) {
        movePlaybackCursor(controller->sessionState().startPositionTick);
    } else {
        NotationPaintView::onPlayingChanged();
    }
    scheduleRedraw();
}

void PracticeNotationPaintView::onPlaybackPositionChanged(muse::midi::tick_t tick)
{
    if (!practiceController() || !practiceController()->sessionState().isActive) {
        movePlaybackCursor(waitingCursorTick().value_or(tick));
    }
}

void PracticeNotationPaintView::updatePlaybackCursorAppearance()
{
    const bool active = practiceController() && practiceController()->sessionState().isActive;
    setPlaybackCursorAppearance(m_persistentPlaybackCursor || active, m_persistentPlaybackCursor || active);
}

void PracticeNotationPaintView::onPracticeSessionChanged()
{
    updatePlaybackCursorAppearance();
    onPlayingChanged();
}

std::optional<muse::midi::tick_t> PracticeNotationPaintView::waitingCursorTick() const
{
    if (!practiceController() || !practiceController()->sessionState().isActive
        || practiceController()->sessionState().state != practice::PracticeState::Waiting) {
        return std::nullopt;
    }
    for (const engraving::Note* note : practiceController()->feedback().expectedNotes) {
        if (note) {
            return note->tick().ticks();
        }
    }
    return std::nullopt;
}

bool PracticeNotationPaintView::practiceMode() const
{
    return m_practiceMode;
}

void PracticeNotationPaintView::setPracticeMode(bool enabled)
{
    if (m_practiceMode == enabled) {
        return;
    }
    m_practiceMode = enabled;
    emit practiceModeChanged();
    update();
}

bool PracticeNotationPaintView::persistentPlaybackCursor() const
{
    return m_persistentPlaybackCursor;
}

void PracticeNotationPaintView::setPersistentPlaybackCursor(bool persistent)
{
    if (m_persistentPlaybackCursor == persistent) {
        return;
    }
    m_persistentPlaybackCursor = persistent;
    emit persistentPlaybackCursorChanged();
    onPlayingChanged();
}

void PracticeNotationPaintView::paintOverlay(muse::draw::Painter* painter)
{
    if (!practiceMode()) {
        m_wrongMarkTimer.stop();
        return;
    }

    const auto controller = practiceController();
    if (!controller || !controller->sessionState().isActive) {
        m_wrongMarkTimer.stop();
        return;
    }

    const practice::PracticeFeedback feedback = controller->feedback();
    const engraving::Score* score = notation()->elements()->msScore();
    if (!score) {
        return;
    }

    const double outlineWidth = std::max(score->style().spatium() * 0.1, 0.75);
    for (const engraving::Note* masterNote : feedback.expectedNotes) {
        const engraving::Note* note = resolveDisplayedPracticeNote(masterNote, score);
        if (!note) {
            continue;
        }

        const RectF noteRect = note->canvasBoundingRect();
        if (noteRect.isNull()) {
            continue;
        }

        const bool matched = std::find(feedback.matchedPitches.begin(), feedback.matchedPitches.end(), note->pitch())
                             != feedback.matchedPitches.end();
        const QColor color = matched ? QColor(45, 170, 90, 225) : QColor(245, 160, 35, 235);
        const RectF outline = noteRect.padded(outlineWidth);
        painter->fillRect(RectF(outline.left(), outline.top(), outline.width(), outlineWidth), color);
        painter->fillRect(RectF(outline.left(), outline.bottom() - outlineWidth,
                                outline.width(), outlineWidth), color);
        painter->fillRect(RectF(outline.left(), outline.top(), outlineWidth, outline.height()), color);
        painter->fillRect(RectF(outline.right() - outlineWidth, outline.top(), outlineWidth, outline.height()), color);
    }

    paintWrongNoteMarks(painter, feedback);
}

bool PracticeNotationPaintView::practicePainting() const
{
    return m_practiceMode
           || (practiceController() && practiceController()->sessionState().isActive);
}

muse::RectF PracticeNotationPaintView::playbackCursorFollowRect(const muse::RectF& cursorRect) const
{
    if (!practiceController() || !practiceController()->sessionState().isActive || !notation()) {
        return cursorRect;
    }
    RectF targetRect;
    const engraving::Score* displayedScore = notation()->elements()->msScore();
    for (const engraving::Note* masterNote : practiceController()->feedback().expectedNotes) {
        const engraving::Note* note = resolveDisplayedPracticeNote(masterNote, displayedScore);
        const RectF noteRect = note ? note->canvasBoundingRect() : RectF();
        if (!noteRect.isNull()) {
            targetRect = targetRect.isNull() ? noteRect : targetRect.united(noteRect);
        }
    }
    return targetRect.isNull() ? cursorRect : targetRect;
}

bool PracticeNotationPaintView::shouldFollowPlaybackCursor() const
{
    return AbstractNotationPaintView::shouldFollowPlaybackCursor()
           || (practiceController() && practiceController()->sessionState().isActive);
}

void PracticeNotationPaintView::paintWrongNoteMarks(muse::draw::Painter* painter,
                                                    const practice::PracticeFeedback& feedback)
{
    if (feedback.wrongMarks.empty()) {
        m_wrongMarkTimer.stop();
        return;
    }

    if (!m_wrongMarkTimer.isActive()) {
        m_wrongMarkTimer.start(30);
    }

    const engraving::Score* displayedScore = notation()->elements()->msScore();
    const engraving::Note* reference = nullptr;
    RectF united;
    for (const engraving::Note* masterNote : feedback.expectedNotes) {
        const engraving::Note* note = resolveDisplayedPracticeNote(masterNote, displayedScore);
        if (!note) {
            continue;
        }
        const RectF rect = note->canvasBoundingRect();
        if (rect.isNull()) {
            continue;
        }
        united = united.isNull() ? rect : united.united(rect);
        if (!reference) {
            reference = note;
        }
    }
    if (!reference) {
        return;
    }

    static const int stepForSemitone[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
    const int referenceDiatonic = engraving::playingOctave(reference->pitch(), reference->tpc()) * 7
                                  + engraving::tpc2step(reference->tpc());
    const double halfSpace = reference->spatium() * 0.5;
    const double referenceY = reference->canvasBoundingRect().center().y();
    const double radius = reference->spatium() * 0.7;
    const long long nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();

    for (const practice::WrongNoteMark& mark : feedback.wrongMarks) {
        const double age = double(nowMs - mark.timestampMs) / practice::WRONG_NOTE_MARK_DURATION_MS;
        if (age < 0.0 || age >= 1.0) {
            continue;
        }
        const int alpha = int(255 * (age < 0.5 ? 1.0 : (1.0 - age) * 2.0));
        const int diatonic = (mark.pitch / 12 - 1) * 7 + stepForSemitone[mark.pitch % 12];
        const int offset = std::clamp(referenceDiatonic - diatonic, -14, 14);
        const double cx = united.right() + radius * 0.4;
        const double cy = referenceY + offset * halfSpace;

        painter->setPen(Pen(Color(255, 255, 255, alpha), radius * 0.15));
        painter->setBrush(Brush(Color(200, 20, 30, alpha)));
        painter->drawEllipse(PointF(cx, cy), radius, radius);

        const double barHalfWidth = radius * 0.62;
        const double barHalfHeight = radius * 0.16;
        painter->setPen(Pen(Color(255, 255, 255, 0), 0));
        painter->setBrush(Brush(Color(255, 255, 255, alpha)));
        painter->drawRect(RectF(cx - barHalfWidth, cy - barHalfHeight, barHalfWidth * 2, barHalfHeight * 2));
    }
}
