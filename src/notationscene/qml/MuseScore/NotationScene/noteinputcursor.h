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
#ifndef MU_NOTATION_NOTEINPUTCURSOR_H
#define MU_NOTATION_NOTEINPUTCURSOR_H

#include <QColor>

#include "modularity/ioc.h"
#include "project/iprojectsession.h"
#include "notation/view/inotationviewconfiguration.h"

namespace muse::draw {
class Painter;
}

namespace mu::notation {
class NoteInputCursor : public muse::Contextable
{
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;
    muse::ContextInject<project::IProjectSession> projectSession = { this };

public:
    NoteInputCursor(const muse::modularity::ContextPtr& iocCtx, bool isThinLine = false);

    void paint(muse::draw::Painter* painter);

private:
    INotationNoteInputPtr currentNoteInput() const;

    bool m_isThinLine = false;
};
}

#endif // MU_NOTATION_NOTEINPUTCURSOR_H
