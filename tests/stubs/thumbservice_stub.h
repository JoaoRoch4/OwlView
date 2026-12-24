// SPDX-License-Identifier: BSD-3-Clause

#ifndef THUMBSERVICE_STUB_H
#define THUMBSERVICE_STUB_H

#include <QHash>
#include <QList>
#include <QStringList>
#include <QUrl>

#include "thumbservice.h"

namespace owl::media::thumbs {

// What the frames told ThumbService through ThumbLevel.raise() and lower(),
// oldest first, as "raise <image>" and "lower <image>" (stubs/
// thumbservice_stub.cpp). A test clears it before it starts.
QStringList& thumbScreenCalls();

// The facts ThumbService::facts() answers, by the source's text; a test
// fills it and clears it before it starts.
QHash<QString, ThumbService::Facts>& thumbFacts();

// How many times ThumbService::facts() was asked: what a list made again
// costs (one per tile). A test sets it to 0 before it counts.
int& thumbFactsCalls();

// What withoutPage() gives: the files "Create the thumbnail cache" makes,
// 20 ms each. A test fills it and clears it before it starts.
QList<QUrl>& thumbsMissing();

}  // namespace owl::media::thumbs

#endif  // THUMBSERVICE_STUB_H
