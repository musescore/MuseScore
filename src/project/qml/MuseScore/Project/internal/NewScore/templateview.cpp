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

#include "templateview.h"

#include "stringutils.h"

#include "notation/imasternotation.h"
#include "notation/notationcommands.h"

#include "log.h"

using namespace mu::project;
using namespace mu::notation;
using namespace muse;

TemplateView::TemplateView(QQuickItem* parent)
    : NotationView(parent)
{
    setReadonly(true);
}

TemplateView::~TemplateView()
{
    resetNotation();
}

void TemplateView::load(const QString& templatePath)
{
    if (templatePath.isEmpty()) {
        return;
    }

    if (m_templatePath == templatePath) {
        return;
    }

    // The view must not keep the notation of the project that is destroyed
    resetNotation();

    m_notationProject = notationCreator()->newProject(iocContext());

    m_templatePath = templatePath;

    NotationView::load();
}

QString TemplateView::zoomInSequence() const
{
    return shortcutsTitleByCommand(ZoomInCommand::id);
}

QString TemplateView::zoomOutSequence() const
{
    return shortcutsTitleByCommand(ZoomOutCommand::id);
}

void TemplateView::adjustCanvas()
{
    qreal scaling = resolveDefaultScaling();

    if (qFuzzyIsNull(scaling) || scaling < 0) {
        return;
    }

    setScaling(scaling, PointF());
    moveCanvasToCenter();
}

qreal TemplateView::resolveDefaultScaling() const
{
    //! NOTE: this value was found experimentally
    constexpr qreal PROPORTION_FACTOR = 1.2;

    RectF notationRect = notationContentRect();

    qreal widthScaling = width() / notationRect.width() / PROPORTION_FACTOR;
    qreal heightScaling = height() / notationRect.height() / PROPORTION_FACTOR;

    return std::min(widthScaling, heightScaling);
}

void TemplateView::onViewSizeChanged()
{
    adjustCanvas();
}

void TemplateView::onNotationSetup()
{
    TRACEFUNC;

    resetNotation();

    m_notationProject = notationCreator()->newProject(iocContext());

    OpenParams params;
    params.disablePlayback = true;

    Ret ret = m_notationProject->load(m_templatePath, params);
    if (!ret) {
        LOGE() << ret.toString();
        return;
    }

    setNotation(m_notationProject->masterNotation()->notation());

    if (m_notationProject) {
        adjustCanvas();
    }
}

void TemplateView::resetNotation()
{
    setNotation(nullptr);

    m_notationProject = nullptr;
}

QString TemplateView::shortcutsTitleByCommand(const muse::rcommand::Command& command)const
{
    muse::shortcuts::Shortcut shortcut = commandShortcutsRegister()->shortcut(command);
    return muse::shortcuts::sequencesToNativeText(shortcut.sequences);
}
