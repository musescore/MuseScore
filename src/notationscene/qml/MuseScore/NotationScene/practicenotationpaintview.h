/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 */

#pragma once

#include <optional>

#include <QTimer>
#include <qqmlintegration.h>

#include "notationpaintview.h"
#include "practice/ipracticecontroller.h"

namespace mu::notation {
class PracticeNotationPaintView : public NotationPaintView
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool practiceMode READ practiceMode WRITE setPracticeMode NOTIFY practiceModeChanged)

public:
    explicit PracticeNotationPaintView(QQuickItem* parent = nullptr);
    bool practiceMode() const;
    void setPracticeMode(bool enabled);
    Q_INVOKABLE void initializePracticeMode();

signals:
    void practiceModeChanged();

protected:
    void paintNotation(muse::draw::Painter* painter, const muse::RectF& rect,
                       bool isPrinting, bool isAutomation) override;
    void paintOverlay(muse::draw::Painter* painter) override;
    bool shouldShowPlaybackCursor() const override;

private:
    void connectPracticeSignals();
    void paintWrongNoteMarks(muse::draw::Painter* painter, const mu::practice::PracticeFeedback& feedback);
    std::optional<muse::midi::tick_t> waitingCursorTick() const;

    muse::ContextInject<practice::IPracticeController> m_practiceController = { this };
    QTimer m_wrongMarkTimer;
    bool m_practiceMode = false;
    bool m_practiceSignalsConnected = false;
};
}
