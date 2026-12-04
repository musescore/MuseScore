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

#include <functional>
#include <memory>

#include "async/asyncable.h"

#include "inotationscenecontrol.h"

namespace mu::notation {
//! NOTE The slot of a control in the scene: the host can put its own control into it, or leave the base one.
//! - nullptr returns the base control, the base control is created only when it is needed;
//! - the slot shares the ownership of the control while it is in the slot;
//! - the slot passes the notation and the visibility to the new control, and listens to its changes
//!   until the control is replaced or the slot is destroyed.
//! The control must not keep a shared pointer to the scene, so there are no cycles of the ownership
template<typename TControl>
class NotationSceneControlSlot : public muse::async::Asyncable
{
public:
    using ControlPtr = std::shared_ptr<TControl>;
    using CreateBase = std::function<ControlPtr ()>;

    explicit NotationSceneControlSlot(CreateBase createBase)
        : m_createBase(std::move(createBase)) {}

    ~NotationSceneControlSlot() override
    {
        unsubscribe();
    }

    NotationSceneControlSlot(const NotationSceneControlSlot&) = delete;
    NotationSceneControlSlot& operator=(const NotationSceneControlSlot&) = delete;

    //! NOTE nullptr puts the base control back
    void setControl(ControlPtr control)
    {
        unsubscribe();
        m_control = std::move(control);
        m_isBase = false;

        if (!m_control) {
            m_control = m_createBase();
            m_isBase = true;
        }

        install();
    }

    //! NOTE The control in the slot, the base one if nothing is set
    TControl* control()
    {
        if (!m_control) {
            setControl(nullptr);
        }

        return m_control.get();
    }

    TControl* operator->()
    {
        return control();
    }

    //! NOTE The control in the slot with the shared ownership, the base one if nothing is set
    const ControlPtr& sharedControl()
    {
        control();
        return m_control;
    }

    //! NOTE Whether a control is in the slot already (the base control is created only when it is needed)
    bool hasControl() const
    {
        return m_control != nullptr;
    }

    bool isBaseControl() const
    {
        return m_isBase;
    }

    void setNotation(INotationPtr notation)
    {
        m_notation = notation;
        if (m_control) {
            m_control->setNotation(notation);
        }
    }

    void setVisible(bool visible)
    {
        m_visible = visible;
        if (m_control) {
            m_control->setVisible(visible);
        }
    }

    //! NOTE Called when the control in the slot is changed (e.g. to schedule the redraw)
    void setOnChanged(std::function<void()> onChanged)
    {
        m_onChanged = std::move(onChanged);
    }

    //! NOTE Called when a control is put into the slot, to pass it the state of the scene (e.g. the tick)
    void setOnInstalled(std::function<void(TControl*)> onInstalled)
    {
        m_onInstalled = std::move(onInstalled);
    }

private:
    void install()
    {
        m_control->setNotation(m_notation);
        m_control->setVisible(m_visible);

        if (m_onInstalled) {
            m_onInstalled(m_control.get());
        }

        m_control->changed().onNotify(this, [this]() {
            if (m_onChanged) {
                m_onChanged();
            }
        });

        if (m_onChanged) {
            m_onChanged();
        }
    }

    void unsubscribe()
    {
        if (m_control) {
            m_control->changed().disconnect(this);
        }
    }

    CreateBase m_createBase;
    ControlPtr m_control;
    bool m_isBase = false;

    INotationPtr m_notation;
    bool m_visible = false;

    std::function<void()> m_onChanged;
    std::function<void(TControl*)> m_onInstalled;
};
}
