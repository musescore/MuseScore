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

#include <cstdlib>
#include <string>
#include <vector>

#include <QContextMenuEvent>
#include <QDropEvent>
#include <QHoverEvent>
#include <QImage>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QUrl>
#include <QVariant>
#include <QWheelEvent>

#include "notation/types/mimedata.h"
#include "notation/view/viewtypes.h"

//! NOTE Conversion of the Qt events and types to the types of the notation view, and back.
//! The numeric values of keys, modifiers and buttons are the same as in Qt
namespace mu::notation {
inline engraving::KeyboardModifiers fromQtModifiers(Qt::KeyboardModifiers modifiers)
{
    return engraving::KeyboardModifiers(muse::Flag(int(modifiers)));
}

inline Qt::KeyboardModifiers toQtModifiers(engraving::KeyboardModifiers modifiers)
{
    return Qt::KeyboardModifiers::fromInt(int(modifiers));
}

//! NOTE Only the buttons that the engraving knows. The others (BackButton, ForwardButton, ...) are ignored
inline engraving::MouseButtons fromQtMouseButtons(Qt::MouseButtons buttons)
{
    constexpr int known = Qt::LeftButton | Qt::RightButton | Qt::MiddleButton;
    return engraving::MouseButtons(muse::Flag(int(buttons) & known));
}

inline engraving::MouseButton fromQtMouseButton(Qt::MouseButton button)
{
    switch (button) {
    case Qt::LeftButton: return engraving::LeftButton;
    case Qt::RightButton: return engraving::RightButton;
    case Qt::MiddleButton: return engraving::MiddleButton;
    default: break;
    }

    return engraving::NoButton;
}

inline KeyEvent fromQtKeyEvent(const QKeyEvent* event)
{
    KeyEvent result;
    result.type = event->type() == QEvent::KeyRelease ? KeyEvent::Type::Release : KeyEvent::Type::Press;
    result.key = event->key();
    result.modifiers = fromQtModifiers(event->modifiers());
    result.text = muse::String::fromQString(event->text());
    result.isAutoRepeat = event->isAutoRepeat();
    result.setAccepted(event->isAccepted());
    return result;
}

inline InputMethodEvent fromQtInputMethodEvent(const QInputMethodEvent* event)
{
    InputMethodEvent result;
    result.commitString = muse::String::fromQString(event->commitString());
    result.preeditString = muse::String::fromQString(event->preeditString());
    result.replacementStart = event->replacementStart();
    result.replacementLength = event->replacementLength();
    result.setAccepted(event->isAccepted());
    return result;
}

//! NOTE The position is rounded to whole pixels, like QMouseEvent::pos()
inline PointerEvent fromQtMouseEvent(const QMouseEvent* event)
{
    PointerEvent result;
    switch (event->type()) {
    case QEvent::MouseButtonPress: result.type = PointerEvent::Type::Press;
        break;
    case QEvent::MouseButtonRelease: result.type = PointerEvent::Type::Release;
        break;
    case QEvent::MouseButtonDblClick: result.type = PointerEvent::Type::DoubleClick;
        break;
    default: result.type = PointerEvent::Type::Move;
        break;
    }
    result.position = muse::PointF::fromQPointF(QPointF(event->position().toPoint()));
    result.button = fromQtMouseButton(event->button());
    result.buttons = fromQtMouseButtons(event->buttons());
    result.modifiers = fromQtModifiers(event->modifiers());
    result.setAccepted(event->isAccepted());
    return result;
}

//! NOTE The position of QContextMenuEvent is relative to the window, so the caller maps it to the view.
//! The mouse event always has a position, even (0, 0). The other events (e.g. sent by the menu key)
//! have no position if Qt gives a null one
inline ContextMenuEvent fromQtContextMenuEvent(const QContextMenuEvent* event, const QPointF& viewPosition)
{
    ContextMenuEvent result;
    switch (event->reason()) {
    case QContextMenuEvent::Mouse: result.reason = ContextMenuEvent::Reason::Mouse;
        break;
    case QContextMenuEvent::Keyboard: result.reason = ContextMenuEvent::Reason::Keyboard;
        break;
    default: result.reason = ContextMenuEvent::Reason::Other;
        break;
    }
    if (event->reason() == QContextMenuEvent::Mouse || !event->pos().isNull()) {
        result.position = muse::PointF::fromQPointF(viewPosition);
    }
    result.modifiers = fromQtModifiers(event->modifiers());
    result.setAccepted(event->isAccepted());
    return result;
}

inline HoverEvent fromQtHoverEvent(const QHoverEvent* event)
{
    HoverEvent result;
    result.position = muse::PointF::fromQPointF(event->position());
    result.oldPosition = muse::PointF::fromQPointF(event->oldPosF());
    result.modifiers = fromQtModifiers(event->modifiers());
    result.setAccepted(event->isAccepted());
    return result;
}

inline WheelEvent fromQtWheelEvent(const QWheelEvent* event)
{
    WheelEvent result;
    result.position = muse::PointF::fromQPointF(event->position());
    result.pixelDelta = muse::Point(event->pixelDelta().x(), event->pixelDelta().y());
    result.angleDelta = muse::Point(event->angleDelta().x(), event->angleDelta().y());
    result.modifiers = fromQtModifiers(event->modifiers());
#ifdef Q_OS_LINUX
    // pixelDelta is unreliable on X11, so ignore it unless Wayland is used
    if (std::getenv("WAYLAND_DISPLAY") == nullptr) {
        result.pixelDelta = muse::Point();
    }
#endif
    result.setAccepted(event->isAccepted());
    return result;
}

//! NOTE If the formats are given, only they are copied (it is for the frequent drag events),
//! otherwise everything is copied, including the image
inline std::shared_ptr<engraving::IMimeData> fromQtMimeData(const QMimeData* qdata, const std::vector<std::string>& formats = {})
{
    auto result = std::make_shared<MimeData>();
    if (!qdata) {
        return result;
    }

    if (formats.empty()) {
        for (const QString& format : qdata->formats()) {
            result->setData(format.toStdString(), muse::ByteArray::fromQByteArray(qdata->data(format)));
        }
    } else {
        for (const std::string& format : formats) {
            const QString qformat = QString::fromStdString(format);
            if (qdata->hasFormat(qformat)) {
                result->setData(format, muse::ByteArray::fromQByteArray(qdata->data(qformat)));
            }
        }
    }

    if (formats.empty() && qdata->hasImage()) {
        const QVariant image = qdata->imageData();
        if (image.canConvert<muse::draw::Pixmap>()) {
            result->setImageData(std::make_shared<muse::draw::Pixmap>(image.value<muse::draw::Pixmap>()));
        } else if (image.canConvert<QImage>()) {
            result->setImageData(std::make_shared<muse::draw::Pixmap>(muse::draw::Pixmap::fromQImage(image.value<QImage>())));
        }
    }

    return result;
}

//! NOTE The caller takes the ownership of the result
inline QMimeData* toQtMimeData(const engraving::IMimeData& data)
{
    QMimeData* result = new QMimeData();
    for (const std::string& format : data.formats()) {
        result->setData(QString::fromStdString(format), data.data(format).toQByteArray());
    }

    if (data.hasImage()) {
        //! NOTE QImage, because it is the standard type of the image data, that the receivers of Qt can read
        result->setImageData(muse::draw::Pixmap::toQImage(*data.imageData()));
    }

    return result;
}

//! NOTE Only the given mime formats are copied from the mime data
inline DragDropEvent fromQtDragEvent(const QDropEvent* event, const QMimeData* mimeData, const QObject* thisView,
                                     const std::vector<std::string>& formats)
{
    DragDropEvent result;
    result.position = muse::PointF::fromQPointF(event->position());
    result.modifiers = fromQtModifiers(event->modifiers());
    result.possibleActions = DropActions(muse::Flag(int(event->possibleActions())));
    result.dropAction = DropAction(int(event->dropAction()));
    result.isFromThisView = event->source() == thisView;
    result.setAccepted(event->isAccepted());

    result.mimeData = fromQtMimeData(mimeData, formats);

    if (mimeData) {
        for (const QUrl& url : mimeData->urls()) {
            if (url.isLocalFile()) {
                result.localFiles.push_back(muse::io::path_t(url.toLocalFile()));
            }
        }
    }

    return result;
}

inline void applyToQtDragEvent(const DragDropEvent& dragEvent, QDropEvent* event)
{
    event->setDropAction(Qt::DropAction(int(dragEvent.dropAction)));
    event->setAccepted(dragEvent.isAccepted());
}
}
