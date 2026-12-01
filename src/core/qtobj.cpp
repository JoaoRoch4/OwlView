// SPDX-License-Identifier: BSD-3-Clause

#include "qtobj.h"

/** Out of line, so the class's vtable and meta-object live in this file. */
QtObj::~QtObj() = default;

#include "moc_qtobj.cpp"  // IWYU pragma: keep
