// SPDX-License-Identifier: BSD-3-Clause

#ifndef QTOBJ_H
#define QTOBJ_H

#include <qqmlregistration.h>

#include <QObject>

#include "appbase.h"

/**
 * The root of the app's classes with Qt's object model (signals, properties,
 * QML; the user's request of 2026-11-28: "uma subclasse QtObj que herda de
 * AppBase ... com Qt de QtObj"): a QObject and an AppBase, so every class
 * that was a QObject is one. QObject comes first, as moc requires.
 *
 * Named in QML as every base of the app's types is (Draw, Animations): the
 * type registrar then resolves each type's chain of bases, which the
 * compiler category of qmllint needs.
 */
class QtObj : public QObject, public AppBase {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("QtObj is the root of the app's Qt classes: use one of them")

 public:
  using QObject::QObject;
  ~QtObj() override;
};

#endif  // QTOBJ_H
