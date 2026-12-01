// SPDX-License-Identifier: BSD-3-Clause

#ifndef APPBASE_H
#define APPBASE_H

/**
 * The root of every class of the app (the user's requests of 2026-11-28:
 * "cria uma classe chamada AppBase vazia onde todas herdam", then "AppBase
 * sem herança e QObject"): plain C++, empty, so what all of them share has
 * one place to go. A class of plain C++ inherits it straight; a class with
 * Qt's object model inherits QtObj (qtobj.h), which is a QObject and an
 * AppBase. The classes whose Qt base is another QObject
 * (QAbstractListModel, QQuickItem, QThread…) keep it: C++ has one QObject
 * per object. The structs (the JSON records reflect-cpp reads by their
 * fields, the value types) stay without one: a base would take the first
 * value of their brace initializers.
 *
 * Empty and without a virtual function, so it adds no size and no vtable:
 * nothing is ever deleted through an AppBase*.
 */
class AppBase {};

#endif  // APPBASE_H
