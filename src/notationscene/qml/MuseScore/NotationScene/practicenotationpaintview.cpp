/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 */

#include "practicenotationpaintview.h"

#include <algorithm>
#include <chrono>

#include "engraving/dom/note.h"
#include "engraving/dom/pitchspelling.h"
#include "engraving/dom/score.h"

#include "notation/inotationelements.h"
#include "notation/inotationpainting.h"

using namespace mu;
using namespace mu::notation;
using namespace muse;
using namespace muse::draw;

namespace {
const engraving::Note* resolveDisplayedNote(const engraving::Note* note, const engraving::Score* displayedScore)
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
    if (enabled) {
        initializePracticeMode();
    } else {
        setPlaybackCursorPracticeMode(false);
    }
    scheduleRedraw();
    emit practiceModeChanged();
}

void PracticeNotationPaintView::initializePracticeMode()
{
    if (!m_practiceMode) {
        return;
    }

    connectPracticeSignals();
    setPlaybackCursorPracticeMode(true);
    updatePlaybackCursorVisibility();

    const auto controller = m_practiceController();
    movePlaybackCursor(controller ? controller->sessionState().startPositionTick : 0);
}

void PracticeNotationPaintView::connectPracticeSignals()
{
    if (m_practiceSignalsConnected) {
        return;
    }

    const auto controller = m_practiceController();
    if (!controller) {
        return;
    }

    m_practiceSignalsConnected = true;
    controller->practicePositionChanged().onNotify(this, [this]() {
        if (!m_practiceMode) {
            return;
        }
        const auto controller = m_practiceController();
        if (!controller || !controller->sessionState().isActive) {
            movePlaybackCursor(controller ? controller->sessionState().startPositionTick : 0);
        } else {
            movePlaybackCursor(waitingCursorTick().value_or(controller->practicePositionTick()));
        }
        scheduleRedraw();
    });
    controller->feedbackChanged().onNotify(this, [this]() {
        if (!m_practiceMode) {
            return;
        }
        if (const auto tick = waitingCursorTick()) {
            movePlaybackCursor(*tick);
        }
        scheduleRedraw();
    });
}

bool PracticeNotationPaintView::shouldShowPlaybackCursor() const
{
    return m_practiceMode || NotationPaintView::shouldShowPlaybackCursor();
}

std::optional<muse::midi::tick_t> PracticeNotationPaintView::waitingCursorTick() const
{
    const auto controller = m_practiceController();
    if (!controller || !controller->sessionState().isActive
        || controller->sessionState().state != practice::PracticeState::Waiting) {
        return std::nullopt;
    }
    for (const engraving::Note* note : controller->feedback().expectedNotes) {
        if (note) {
            return note->tick().ticks();
        }
    }
    return std::nullopt;
}

void PracticeNotationPaintView::paintNotation(Painter* painter, const RectF& rect, bool isPrinting, bool isAutomation)
{
    notation()->painting()->paintView(painter, rect, isPrinting, isAutomation, practiceMode());
}

void PracticeNotationPaintView::paintOverlay(Painter* painter)
{
    if (!practiceMode()) {
        m_wrongMarkTimer.stop();
        return;
    }

    const auto controller = m_practiceController();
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
        const engraving::Note* note = resolveDisplayedNote(masterNote, score);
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

void PracticeNotationPaintView::paintWrongNoteMarks(Painter* painter, const practice::PracticeFeedback& feedback)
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
        const engraving::Note* note = resolveDisplayedNote(masterNote, displayedScore);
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
