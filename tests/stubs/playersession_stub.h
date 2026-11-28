// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLAYERSESSION_STUB_H
#define PLAYERSESSION_STUB_H

#include <qqmlregistration.h>

#include <QObject>

#include "qtobj.h"

// The screen tests' PlayerSession (src/playersession.h): only what the
// drawer reads of it, the loop modes (the real one needs Qt Multimedia and
// Android). The drawer's taps reach the player through Main.qml, which the
// tests stand in for.
class PlayerSession : public QtObj {
  Q_OBJECT
  QML_ELEMENT

 public:
  enum LoopMode { LoopOff, LoopOne, LoopAll };
  Q_ENUM(LoopMode)

  using QtObj::QtObj;
};

#endif  // PLAYERSESSION_STUB_H
