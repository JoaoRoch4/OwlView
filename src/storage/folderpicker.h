// SPDX-License-Identifier: BSD-3-Clause

#ifndef FOLDERPICKER_H
#define FOLDERPICKER_H

#include "downloadmanager.h"

/**
 * @file
 * Android's folder picker for the downloads' folders (Settings' rows):
 * TreePicker.kt with a purpose, the kind, which hands the tree URI picked
 * straight back (no grant kept: the downloads write by path). It reaches
 * target->setFolderFromTree() on the GUI thread, if target is still there.
 * Nothing off Android.
 */
namespace owl::storage::folderpicker {

void pick(owl::jobs::DownloadManager* target,
          owl::jobs::DownloadManager::FolderKind kind);

}  // namespace owl::storage::folderpicker

#endif  // FOLDERPICKER_H
