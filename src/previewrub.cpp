// SPDX-License-Identifier: BSD-3-Clause

#include "previewrub.h"

PreviewRub::PreviewRub(QObject* parent) : QObject(parent) {}

void PreviewRub::setSpan(qreal span) { span_ = span; }

void PreviewRub::setDuration(qint64 duration) { duration_ = duration; }

void PreviewRub::setPosition(qint64 position) { position_ = position; }

void PreviewRub::press(qreal /*x*/) {}

void PreviewRub::move(qreal /*x*/) {}

void PreviewRub::lift() {}

void PreviewRub::setActive(bool /*active*/) {}

void PreviewRub::seekNow() {}

#include "moc_previewrub.cpp"  // IWYU pragma: keep
