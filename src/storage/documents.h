// SPDX-License-Identifier: BSD-3-Clause

#ifndef DOCUMENTS_H
#define DOCUMENTS_H

#include <QString>
#include <QUrl>

/**
 * @file
 * Documents of a content:// tree that Android's folder picker granted for
 * good (the file browser's Termux place: Termux's home, through its own
 * documents provider). Their URIs are DocumentsContract's,
 * `content://<authority>/tree/<tree id>/document/<document id>`, the ids
 * percent-encoded. Termux's ids are absolute paths.
 */
namespace owl::storage::documents {

struct TreeDocument {
  QString authority;
  QString tree;     /**< The granted tree's root document. */
  QString document; /**< This one. */

  bool valid() const { return !authority.isEmpty() && !tree.isEmpty(); }
  bool isRoot() const { return document == tree; }
};

/** What url names, or an invalid TreeDocument for any other URL. */
TreeDocument treeDocumentOf(const QUrl& url);
QUrl treeDocumentUrl(const QString& authority, const QString& tree,
                     const QString& document);
inline QUrl urlOf(const TreeDocument& at) {
  return treeDocumentUrl(at.authority, at.tree, at.document);
}
/**
 * The folder a tree document is in, within the tree; empty at its root.
 * Only for ids that are paths (Termux's; "primary:Movies/clip" too).
 */
QUrl parentOf(const QUrl& url);

/**
 * Android only (elsewhere they fail):
 * Makes an empty file called name (the provider adds " (2)" if taken) in the
 * tree folder; its URL, or empty.
 */
QUrl create(const QUrl& folder, const QString& name);
/** Deletes a tree document (a file, or an empty folder for Termux's). */
bool remove(const QUrl& url);

/**
 * Copies a file between any two of a local path's URL and a tree document
 * (QFile reads and writes content:// URIs on Android).
 */
bool copyFile(const QUrl& from, const QUrl& to);

}  // namespace owl::storage::documents

#endif  // DOCUMENTS_H
