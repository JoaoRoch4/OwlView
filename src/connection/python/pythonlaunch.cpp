// SPDX-License-Identifier: BSD-3-Clause
#include "connection/python/pythonlaunch.h"

namespace owl::connection::python {

owl::async::process_spec ytDlpSpec(const PythonPaths& /*paths*/,
                                   const QStringList& /*options*/,
                                   const QUrl& /*url*/, const QString& /*id*/) {
  return {};
}

owl::async::process_spec galleryDlSpec(const PythonPaths& /*paths*/,
                                       const QString& /*zip*/,
                                       const QStringList& /*args*/,
                                       const QString& /*id*/) {
  return {};
}

PythonPaths pythonPaths() { return {}; }

}  // namespace owl::connection::python
