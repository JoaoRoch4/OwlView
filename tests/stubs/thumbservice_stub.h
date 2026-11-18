// SPDX-License-Identifier: BSD-3-Clause

#ifndef THUMBSERVICE_STUB_H
#define THUMBSERVICE_STUB_H

#include <QStringList>

// What the frames told ThumbService through ThumbLevel.raise() and lower(),
// oldest first, as "raise <image>" and "lower <image>" (stubs/
// thumbservice_stub.cpp). A test clears it before it starts.
QStringList& thumbScreenCalls();

#endif  // THUMBSERVICE_STUB_H
