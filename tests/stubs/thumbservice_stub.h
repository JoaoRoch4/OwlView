// SPDX-License-Identifier: BSD-3-Clause

#ifndef THUMBSERVICE_STUB_H
#define THUMBSERVICE_STUB_H

#include <QStringList>

namespace owl::media::thumbs {

// What the frames told ThumbService through ThumbLevel.raise() and lower(),
// oldest first, as "raise <image>" and "lower <image>" (stubs/
// thumbservice_stub.cpp). A test clears it before it starts.
QStringList& thumbScreenCalls();

}  // namespace owl::media::thumbs

#endif  // THUMBSERVICE_STUB_H
