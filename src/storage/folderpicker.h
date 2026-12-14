// SPDX-License-Identifier: BSD-3-Clause

#ifndef FOLDERPICKER_H
#define FOLDERPICKER_H

#include <QObject>
#include <QString>

/**
 * @file
 * Android's folder picker for Settings' folders (the downloads' folders,
 * the tag scan's): TreePicker.kt with a purpose, which hands the tree URI
 * picked straight back (no grant kept: they all work by path). picked runs
 * on the GUI thread with target, if target is still there. Nothing off
 * Android.
 */
namespace owl::storage::folderpicker {

/** What gets the tree URI picked: target, the purpose asked, the URI. */
using Picked = void (*)(QObject* target, int purpose, const QString& tree);

/**
 * The purposes: the downloads' DownloadManager::FolderKind (0 and 1), then
 * the tag scan's folder.
 */
inline constexpr int kTagScanFolder = 2;

/** Opens the picker; one waits at a time (a new pick replaces it). */
void pick(QObject* target, int purpose, Picked picked);

}  // namespace owl::storage::folderpicker

#endif  // FOLDERPICKER_H
