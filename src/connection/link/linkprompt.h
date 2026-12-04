// SPDX-License-Identifier: BSD-3-Clause

#ifndef LINKPROMPT_H
#define LINKPROMPT_H

#include <QUrl>

/**
 * @file
 * Whether a link another app opens asks first: watch it, or download it
 * (AutorTodo, 2026-11-28; the question is MediaPlayer/LinkChoice.qml). A
 * web link (http, https) asks; a file or a content:// grant plays at once,
 * and so does a link the Image Board Helper sent (PlayerActivity's
 * EXTRA_MODE present, from_script), whose button already said which.
 */
namespace owl::connection::link::linkprompt {

bool asks(const QUrl& url, bool from_script);

}  // namespace owl::connection::link::linkprompt

#endif  // LINKPROMPT_H
