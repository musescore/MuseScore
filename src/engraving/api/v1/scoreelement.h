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

#include <QQmlEngine>
#include <QQmlListProperty>
#include <QVariant>

#include "engraving/dom/engravingobject.h"
#include "engraving/dom/property.h"

namespace mu::engraving {
class EngravingObject;
class EngravingItem;
}

namespace mu::engraving::apiv1 {
/** APIDOC
 * Base class for API score elements
 * @class ScoreElement
 * @memberof Engraving
 * @hideconstructor
*/
class ScoreElement : public QObject
{
    Q_OBJECT

    /** APIDOC
     * Type of this element.
     * @readonly
     * @q_property {Engraving.ElementType}
     */
    Q_PROPERTY(QJSValue type READ type)

    /** APIDOC
     * Name of this element's type, not localized.
     * Use {@link Engraving.ScoreElement.userName} to obtain a localized
     * @readonly
     * @q_property {String}
     */
    Q_PROPERTY(QString name READ name)

    /** APIDOC
     * The size of a spatium for this element.
     * @readonly
     * @q_property {Number}
     * @since 4.6
     */
    Q_PROPERTY(float spatium READ spatium)

    /** APIDOC
     * The EID of this element.
     * @readonly
     * @q_property {String}
     * @since 4.6
     */
    Q_PROPERTY(QString eid READ eid)

public:
    ScoreElement(mu::engraving::EngravingObject* m_e = nullptr, bool addedToScore = false)
        : QObject(), e(m_e), m_addedToScore(addedToScore) {}
    ScoreElement(const ScoreElement&) = delete;
    ScoreElement& operator=(const ScoreElement&) = delete;

    /// Whether the wrapped object has been added to the score, or was created by the plugin
    /// and not added yet. Either way, the wrapper does not own the object: like any engraving
    /// object, it is owned by its parent, which is the score's dummy for objects that are not
    /// attached to anything.
    bool addedToScore() const { return m_addedToScore; }
    void setAddedToScore(bool added) { m_addedToScore = added; }

    mu::engraving::EngravingObject* element() { return e; }
    const mu::engraving::EngravingObject* element() const { return e; }

    QString name() const;
    QJSValue type() const;
    qreal spatium() const;
    QString eid() const { return QString::fromStdString(element()->eid().toStdString()); }

    QVariant get(mu::engraving::Pid pid) const;
    void set(mu::engraving::Pid pid, const QVariant& val);
    void reset(mu::engraving::Pid pid);

    /** APIDOC
     * Name of this element's type, localized.
     * @method
     * @return {String} name
    */
    Q_INVOKABLE QString userName() const;

    /** APIDOC
     * Checks whether two variables represent the same object
     * @method
     * @param {Engraving.ScoreElement} other Object for comparison
     * @return {Boolean} result
    */
    Q_INVOKABLE bool is(apiv1::ScoreElement* other) { return other && element() == other->element(); }

    int apiversion() const;

protected:
    mu::engraving::EngravingObject* const e;

private:
    bool m_addedToScore = false;
    mutable int m_apiversion = -1;
};

template<class Wrapper, class T>
Wrapper* wrap(T* t, bool addedToScore = true)
{
    Wrapper* w = t ? new Wrapper(t, addedToScore) : nullptr;
    // All wrapper objects should belong to JavaScript code.
    QQmlEngine::setObjectOwnership(w, QQmlEngine::JavaScriptOwnership);
    return w;
}

extern ScoreElement* wrap(mu::engraving::EngravingObject* se, bool addedToScore = true);

class EngravingItem;
//! NOTE Declared here, not in elements.h: QmlListAccess calls wrap() with an argument
//! from mu::engraving only, so argument-dependent lookup does not find it in apiv1,
//! and it must be visible where QmlListAccess is defined
extern EngravingItem* wrap(mu::engraving::EngravingItem* e, bool addedToScore = true);

//  Can be used to construct wrappers which do not
//  take the addedToScore argument or require
//  additional arguments for initialization.
template<class Wrapper, class T, typename ... Args>
Wrapper* customWrap(T* t, Args... args)
{
    Wrapper* w = t ? new Wrapper(t, std::forward<Args>(args)...) : nullptr;
    // All wrapper objects should belong to JavaScript code.
    QQmlEngine::setObjectOwnership(w, QQmlEngine::JavaScriptOwnership);
    return w;
}

//   QML access to containers.
//   A wrapper which provides read-only access for various
//   items containers.
template<typename T, class Container>
class QmlListAccess : public QQmlListProperty<T>
{
public:
    QmlListAccess(QObject* obj, Container& container)
        : QQmlListProperty<T>(obj,
                              const_cast<void*>(static_cast<const void*>(&container)),
                              &count,
                              &at) {}

    static qsizetype count(QQmlListProperty<T>* l)
    {
        return static_cast<Container*>(l->data)->size();
    }

    static T* at(QQmlListProperty<T>* l, qsizetype i)
    {
        auto el = static_cast<Container*>(l->data)->at(i);
        // If a polymorphic wrap() function is available
        // for the requested type, use it for wrapping.
        if constexpr (std::is_same<T*, decltype(wrap(el))>::value) {
            return static_cast<T*>(wrap(el));
        } else { // Otherwise, wrap directly to the requested wrapper type.
            return wrap<T>(el);
        }
    }
};

template<typename T, class Container>
QmlListAccess<T, Container> wrapContainerProperty(const QObject* obj, Container& c)
{
    return QmlListAccess<T, Container>(const_cast<QObject*>(obj), c);
}
}
