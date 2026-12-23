// SPDX-License-Identifier: BSD-3-Clause

#ifndef LOCALADDRESS_H
#define LOCALADDRESS_H

#include <QString>
#include <QtGlobal>

/**
 * @file
 * Where the app's own servers are, drawn and never written in the code (the
 * user, 2026-12-23: "ele já cria um IP, uma porta e uma senha", "em vez de
 * ficar uma porta fixa no código"). All of 127.0.0.0/8 is the phone's own:
 * nothing on the network reaches it, and what tries every port of 127.0.0.1,
 * a page or another app, finds nothing.
 */
namespace owl::core {

/** An address of the loopback; drawn, never 127.0.0.1. */
struct LocalAddress {
  QString host;
  quint16 port = 0; /**< 0: any free one. */

  /** "127.4.52.9:41234". */
  QString text() const;
  /** From text(); without a host when it isn't one. */
  static LocalAddress parse(const QString& text);
  /** Some 16 million hosts by 50 thousand ports. */
  static LocalAddress draw();

  bool operator==(const LocalAddress&) const = default;
};

/** 24 letters and digits, none that another could be taken for. */
QString drawSecret();

}  // namespace owl::core

#endif  // LOCALADDRESS_H
