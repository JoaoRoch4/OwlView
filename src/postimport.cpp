// SPDX-License-Identifier: BSD-3-Clause

#include "postimport.h"

Import importPost(const QStringList&, const PostInfo&, const QString&,
                  const QString&, MediaDb*, bool) {
  return {};
}

Import importGalleryRun(const gallerydl::Run&, const QUrl&, const QString&,
                        const QString&, MediaDb*) {
  return {};
}
