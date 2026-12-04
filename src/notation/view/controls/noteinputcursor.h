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

#include "modularity/ioc.h"
#include "notation/view/inotationviewconfiguration.h"
#include "notation/view/controls/inotationscenecontrol.h"

namespace mu::notation {
//! NOTE The cursor of the note input: the rectangle at the input position and its left line
class NoteInputCursor : public INotationSceneControl, public muse::Contextable
{
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;

public:
    NoteInputCursor(const muse::modularity::ContextPtr& iocCtx, bool isThinLine = false);

    void setNotation(INotationPtr notation) override;

    bool visible() const override;
    void setVisible(bool visible) override;

    muse::RectF geometry() const override;

    void paint(muse::draw::Painter* painter, const SceneControlContext& ctx) override;

    muse::async::Notification changed() const override;

private:
    INotationNoteInputPtr noteInput() const;

    INotationPtr m_notation;
    bool m_isThinLine = false;
    bool m_visible = false;
    muse::async::Notification m_changed;
};
}
