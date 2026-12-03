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

#include "braillemodel.h"

using namespace mu::braille;
using namespace mu::notation;

BrailleModel::BrailleModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
}

QString BrailleModel::brailleInfo() const
{
    return notationBraille() ? QString::fromStdString(notationBraille()->brailleInfo().val) : QString();
}

QString BrailleModel::keys() const
{
    return notationBraille() ? QString::fromStdString(notationBraille()->keys().val) : QString();
}

int BrailleModel::cursorPosition() const
{
    return notationBraille() ? notationBraille()->cursorPosition().val : 0;
}

int BrailleModel::currentItemPositionStart() const
{
    return notationBraille() ? notationBraille()->currentItemPositionStart().val : 0;
}

int BrailleModel::currentItemPositionEnd() const
{
    return notationBraille() ? notationBraille()->currentItemPositionEnd().val : 0;
}

void BrailleModel::setCursorPosition(int pos)
{
    if (!notationBraille()) {
        return;
    }

    if (notationBraille()->cursorPosition().val == pos) {
        return;
    }

    notationBraille()->setCursorPosition(pos);
}

void BrailleModel::setKeys(const QString& sequence)
{
    if (!notationBraille()) {
        return;
    }
    notationBraille()->setKeys(sequence);
}

bool BrailleModel::enabled() const
{
    return brailleConfiguration()->braillePanelEnabled();
}

void BrailleModel::setEnabled(bool e)
{
    if (!notationBraille()) {
        return;
    }
    if (notationBraille()->enabled().val == e) {
        return;
    }
    notationBraille()->setEnabled(e);
    emit braillePanelEnabledChanged();
}

int BrailleModel::inputMethod() const
{
    return notationBraille() ? notationBraille()->inputMethod().val : 0;
}

bool BrailleModel::noteInputActive() const
{
    return notationBraille() && !notationBraille()->isNavigationMode();
}

void BrailleModel::toggleInputMethod()
{
    if (!notationBraille()) {
        return;
    }

    notationBraille()->toggleInputMethod();
}

bool BrailleModel::isNavigationMode()
{
    if (!notationBraille()) {
        return false;
    }
    return notationBraille()->isNavigationMode();
}

bool BrailleModel::isBrailleInputMode()
{
    if (!notationBraille()) {
        return false;
    }
    return notationBraille()->isBrailleInputMode();
}

QString BrailleModel::cursorColor() const
{
    QString color = notationBraille() ? QString::fromStdString(notationBraille()->cursorColor().val) : QString();
    return color;
}

void BrailleModel::load()
{
    TRACEFUNC;

    onCurrentNotationChanged();
    context()->currentNotationChanged().onNotify(this, [this]() {
        onCurrentNotationChanged();
    });
}

void BrailleModel::onCurrentNotationChanged()
{
    // NotationBraille exists without an open score, and its input method can change then too.
    listenChangesInnotationBraille();
    listenCurrentItemChanges();
    listenKeys();
    listenBraillePanelEnabledChanges();
    listenInputMethodChanges();
    listenCursorColorChanges();
    listenCursorPositionChanges();
}

void BrailleModel::listenChangesInnotationBraille()
{
    if (!notationBraille()) {
        return;
    }

    notationBraille()->brailleInfo().ch.onReceive(this, [this](const std::string&) {
        emit brailleInfoChanged();
    }, Mode::SetReplace);
}

void BrailleModel::listenKeys()
{
    if (!notationBraille()) {
        return;
    }

    notationBraille()->keys().ch.onReceive(this, [this](const std::string&) {
        emit keysFired();
    }, Mode::SetReplace);
}

void BrailleModel::listenCursorPositionChanges()
{
    if (!notationBraille()) {
        return;
    }
    notationBraille()->cursorPosition().ch.onReceive(this, [this](const int) {
        emit cursorPositionChanged();
    }, Mode::SetReplace);
}

void BrailleModel::listenCurrentItemChanges()
{
    if (!notationBraille()) {
        return;
    }
    notationBraille()->currentItemPositionStart().ch.onReceive(this, [this](int) {
        emit currentItemChanged();
    }, Mode::SetReplace);

    notationBraille()->currentItemPositionEnd().ch.onReceive(this, [this](int) {
        emit currentItemChanged();
    }, Mode::SetReplace);
}

void BrailleModel::listenBraillePanelEnabledChanges()
{
    if (!notationBraille()) {
        return;
    }
    notationBraille()->enabled().ch.onReceive(this, [this](const int) {
        emit braillePanelEnabledChanged();
    }, Mode::SetReplace);
}

void BrailleModel::listenInputMethodChanges()
{
    if (!notationBraille()) {
        return;
    }
    notationBraille()->inputMethod().ch.onReceive(this, [this](const int) {
        emit inputMethodChanged();
    }, Mode::SetReplace);
}

void BrailleModel::listenCursorColorChanges()
{
    if (!notationBraille()) {
        return;
    }

    notationBraille()->cursorColor().ch.onReceive(this, [this](const std::string&) {
        emit cursorColorChanged();
    }, Mode::SetReplace);
}
