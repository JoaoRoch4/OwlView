// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLAYLISTDATA_H
#define PLAYLISTDATA_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace owl::library::playlist {

// What playlists.json holds, read and written by reflect-cpp as they are. A
// field a later version adds reads as its default from an older file
// (rfl::DefaultIfMissing), which is also how the single playlist.json of
// before 2026-10-24 ({current, entries}) reads as one SavedPlaylist.

struct SavedEntry {
  std::string source;
  int64_t duration = -1;
  std::optional<std::string> title; /**< A link's, from its page. */
  std::optional<double> aspect;     /**< The thumbnail's width / height. */
};

struct SavedPlaylist {
  std::string name;
  int current = -1;
  std::vector<SavedEntry> entries;
  /**
   * The entry played last, kept when the player is closed (current -1): a
   * tap on the playlist goes on from it. Since 2026-10-25.
   */
  std::optional<std::string> last;
  /** The entry at the top of the drawer's list, where it opens again. */
  std::optional<std::string> top;
};

struct SavedLibrary {
  int version = 1;
  int shown = 0;   /**< The playlist the drawer shows. */
  int playing = 0; /**< The one the player plays; -1 for none. */
  std::vector<SavedPlaylist> playlists;
};

/**
 * queue.json: what plays when it isn't a playlist (the history's, the online
 * list's or a folder's frozen list), or which playlist plays.
 */
struct SavedQueue {
  int version = 1;
  /**
   * A playlist's id (or, until ids, its row as text): that playlist plays.
   * Empty: the entries below do.
   */
  std::string playlist;
  int current = -1;
  std::vector<SavedEntry> entries;
};

}  // namespace owl::library::playlist

#endif  // PLAYLISTDATA_H
