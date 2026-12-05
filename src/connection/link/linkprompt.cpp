// SPDX-License-Identifier: BSD-3-Clause

#include "linkprompt.h"

#include <QString>

namespace owl::connection::link::linkprompt {

bool asks(const QUrl& url, bool from_script) {
  if (from_script) return false;
  // QUrl keeps the scheme lower case.
  const QString scheme = url.scheme();
  return scheme == QLatin1String("http") || scheme == QLatin1String("https");
}

}  // namespace owl::connection::link::linkprompt
