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
#include <gtest/gtest.h>

#include <memory>

#include <QContextMenuEvent>
#include <QImage>
#include <QInputMethodEvent>
#include <QMimeData>
#include <QMouseEvent>

#include "notationscene/internal/qt/qtconvert.h"

using namespace mu::notation;
using namespace muse;
using namespace muse::draw;

namespace {
std::shared_ptr<Pixmap> makeImage()
{
    QImage image(4, 3, QImage::Format_ARGB32);
    image.fill(Qt::red);
    return std::make_shared<Pixmap>(Pixmap::fromQImage(image));
}
}

TEST(NotationScene_QtConvertTests, FromQtInputMethodEvent_CopiesTheCommitAndPreeditStrings)
{
    //! [GIVEN] An input method event with a preedit and a commit string
    QInputMethodEvent qevent(QString("pre"), {});
    qevent.setCommitString(QString("commit"));

    //! [WHEN] Converting it
    const InputMethodEvent event = fromQtInputMethodEvent(&qevent);

    //! [THEN] The strings are copied, there is no replacement: the commit string is inserted
    EXPECT_EQ(event.commitString, String(u"commit"));
    EXPECT_EQ(event.preeditString, String(u"pre"));
    EXPECT_EQ(event.replacementStart, 0);
    EXPECT_EQ(event.replacementLength, 0);
}

TEST(NotationScene_QtConvertTests, FromQtInputMethodEvent_CopiesTheReplacement)
{
    //! [GIVEN] An input method event that replaces 3 characters before the cursor
    QInputMethodEvent qevent;
    qevent.setCommitString(QString("commit"), -3, 3);

    //! [WHEN] Converting it
    const InputMethodEvent event = fromQtInputMethodEvent(&qevent);

    //! [THEN] The replacement is copied
    EXPECT_EQ(event.commitString, String(u"commit"));
    EXPECT_EQ(event.replacementStart, -3);
    EXPECT_EQ(event.replacementLength, 3);
}

TEST(NotationScene_QtConvertTests, FromQtMouseEvent_ButtonsThatEngravingDoesNotKnow_AreIgnored)
{
    //! [GIVEN] A mouse event of the back button, the left and the forward buttons are pressed too
    const Qt::MouseButtons pressed = Qt::LeftButton | Qt::ForwardButton;
    const QPointF position(10, 20);
    QMouseEvent qevent(QEvent::MouseButtonPress, position, position, position,
                       Qt::BackButton, pressed, Qt::NoModifier);

    //! [WHEN] Converting it
    const PointerEvent event = fromQtMouseEvent(&qevent);

    //! [THEN] The unknown buttons are dropped, the known one is kept
    EXPECT_EQ(event.button, mu::engraving::NoButton);
    EXPECT_EQ(int(event.buttons), int(mu::engraving::LeftButton));
    EXPECT_EQ(event.type, PointerEvent::Type::Press);
}

TEST(NotationScene_QtConvertTests, FromQtMouseEvent_LeftButton_IsConverted)
{
    //! [GIVEN] A mouse event of the left button with a modifier
    const QPointF position(10, 20);
    QMouseEvent qevent(QEvent::MouseButtonPress, position, position, position,
                       Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);

    //! [WHEN] Converting it
    const PointerEvent event = fromQtMouseEvent(&qevent);

    //! [THEN] The button, the modifier and the position are converted
    EXPECT_EQ(event.button, mu::engraving::LeftButton);
    EXPECT_TRUE(event.modifiers & mu::engraving::ControlModifier);
    EXPECT_EQ(event.position, PointF(10, 20));
}

TEST(NotationScene_QtConvertTests, ToQtMimeData_CopiesFormatsAndText)
{
    //! [GIVEN] Mime data with a format and a text
    MimeData data;
    data.setData("application/test", ByteArray("abc"));
    data.setText(u"hello");

    //! [WHEN] Converting it to Qt
    std::unique_ptr<QMimeData> qdata(toQtMimeData(data));

    //! [THEN] Qt has the format and the text
    EXPECT_TRUE(qdata->hasFormat("application/test"));
    EXPECT_EQ(qdata->data("application/test"), QByteArray("abc"));
    EXPECT_EQ(qdata->text(), QString("hello"));
}

TEST(NotationScene_QtConvertTests, ToQtMimeData_Image_IsStoredAsQImage)
{
    //! [GIVEN] Mime data with an image
    MimeData data;
    data.setImageData(makeImage());

    //! [WHEN] Converting it to Qt
    std::unique_ptr<QMimeData> qdata(toQtMimeData(data));

    //! [THEN] The image is a QImage, that the standard receivers of Qt can read
    ASSERT_TRUE(qdata->hasImage());
    const QVariant variant = qdata->imageData();
    EXPECT_EQ(variant.typeId(), QMetaType::QImage);

    const QImage image = qvariant_cast<QImage>(variant);
    EXPECT_EQ(image.width(), 4);
    EXPECT_EQ(image.height(), 3);
}

TEST(NotationScene_QtConvertTests, FromQtMimeData_AfterToQtMimeData_KeepsTheContent)
{
    //! [GIVEN] Mime data with a format, a text and an image, converted to Qt
    MimeData data;
    data.setData("application/test", ByteArray("abc"));
    data.setText(u"hello");
    data.setImageData(makeImage());
    std::unique_ptr<QMimeData> qdata(toQtMimeData(data));

    //! [WHEN] Converting it back
    const std::shared_ptr<mu::engraving::IMimeData> result = fromQtMimeData(qdata.get());

    //! [THEN] The content is the same
    EXPECT_EQ(result->data("application/test"), ByteArray("abc"));
    EXPECT_EQ(result->data(MimeData::TEXT_FORMAT), ByteArray("hello"));
    ASSERT_TRUE(result->hasImage());
    EXPECT_EQ(result->imageData()->width(), 4);
    EXPECT_EQ(result->imageData()->height(), 3);
}

TEST(NotationScene_QtConvertTests, FromQtMimeData_GivenFormats_CopiesOnlyThem)
{
    //! [GIVEN] Qt mime data with two formats
    QMimeData qdata;
    qdata.setData("application/first", QByteArray("1"));
    qdata.setData("application/second", QByteArray("2"));

    //! [WHEN] Converting only the first
    const std::shared_ptr<mu::engraving::IMimeData> result = fromQtMimeData(&qdata, { "application/first" });

    //! [THEN] The second is not copied
    EXPECT_TRUE(result->hasFormat("application/first"));
    EXPECT_FALSE(result->hasFormat("application/second"));
}

TEST(NotationScene_QtConvertTests, FromQtMimeData_NullData_ProvidesEmptyMimeData)
{
    EXPECT_TRUE(fromQtMimeData(nullptr)->formats().empty());
}

TEST(NotationScene_QtConvertTests, FromQtContextMenuEvent_Mouse_HasTheViewPosition)
{
    //! [GIVEN] A context menu event of the mouse, with a modifier
    QContextMenuEvent qevent(QContextMenuEvent::Mouse, QPoint(10, 20), QPoint(110, 220), Qt::ShiftModifier);

    //! [WHEN] Converting it with the position mapped to the view
    const ContextMenuEvent event = fromQtContextMenuEvent(&qevent, QPointF(5, 6));

    //! [THEN] The reason and the modifier are converted, the position is the view one
    EXPECT_EQ(event.reason, ContextMenuEvent::Reason::Mouse);
    EXPECT_TRUE(event.modifiers & mu::engraving::ShiftModifier);
    ASSERT_TRUE(event.position.has_value());
    EXPECT_EQ(*event.position, PointF(5, 6));
}

TEST(NotationScene_QtConvertTests, FromQtContextMenuEvent_MouseAtZero_HasTheViewPosition)
{
    //! [GIVEN] A context menu event of the mouse at the top left corner of the window
    QContextMenuEvent qevent(QContextMenuEvent::Mouse, QPoint(0, 0), QPoint(100, 200));

    //! [WHEN] Converting it with the position mapped to the view
    const ContextMenuEvent event = fromQtContextMenuEvent(&qevent, QPointF(0, 0));

    //! [THEN] The zero position is kept, it is not taken for the absence of a position
    ASSERT_TRUE(event.position.has_value());
    EXPECT_EQ(*event.position, PointF(0, 0));
}

TEST(NotationScene_QtConvertTests, FromQtContextMenuEvent_WithoutPosition_HasNoPosition)
{
    //! [GIVEN] A context menu event of the keyboard without a position
    QContextMenuEvent qevent(QContextMenuEvent::Keyboard, QPoint(), QPoint());

    //! [WHEN] Converting it
    const ContextMenuEvent event = fromQtContextMenuEvent(&qevent, QPointF(5, 6));

    //! [THEN] The receiver has to choose the position itself
    EXPECT_EQ(event.reason, ContextMenuEvent::Reason::Keyboard);
    EXPECT_FALSE(event.position.has_value());
}
