/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup editors
 *
 * iPad: where files can be saved. An app may only write in its own Documents, and in the folders
 * the user granted. The root of its container, one level above Documents, is locked.
 */

#pragma once

#include <cstddef>
#include <cstdlib>
#include <string>
#include <unistd.h>
#include <vector>

namespace blender {

/** A folder the user granted with Apple's folder picker. */
struct IOSGrantedFolder {
  std::string path;
  std::string name;
  /** Tested on a background queue when the folder was granted or restored. */
  bool writable = false;
};

/** Whether a file can be created in a folder: it is tried, `access()` is not enough. */
inline bool ED_file_place_probe_ios(const char *dir)
{
  std::string test = dir ? dir : "";
  if (test.empty()) {
    return false;
  }
  if (test.back() != '/') {
    test += '/';
  }
  test += ".blender-write-test-XXXXXX";
  const int file = mkstemp(test.data());
  if (file == -1) {
    return false;
  }
  close(file);
  unlink(test.c_str());
  return true;
}

/** The granted folders, for the main thread. These three are defined with the bookmarks. */
std::vector<IOSGrantedFolder> ED_fsmenu_ios_granted_folders();
/** A granted folder that could not be written to can now. */
void ED_file_place_set_writable_ios(const char *dir);
/** Claim the folders granted earlier, in the background. Saving must not need the file screen. */
void ED_file_places_restore_ios();
/** Whether that is done. */
bool ED_file_places_restored_ios();

/**
 * The long ID in the path of the container can change with an update. Point a path that was in
 * the old Documents to today's, when that exists.
 * \return true if the path changed.
 */
bool ED_file_place_remap_ios(char *path, size_t path_maxncpy);
/** Documents or a granted folder itself: "up" goes no further. */
bool ED_file_place_is_top_ios(const char *dir);
/** Without touching a granted folder, which can be slow. */
bool ED_file_place_writable_ios(const char *dir);
/** The same, tried once for a folder and not again: it is asked on every pass of the main loop. */
bool ED_file_place_writable_once_ios(const char *dir);
/** After an action that can have changed the answer. */
void ED_file_place_writable_again_ios();
/** How far the claim of a folder from Apple's picker is. */
enum class IOSClaim { Waiting, Ready, Unreadable };
IOSClaim ED_file_place_claim_ios(const char *picked);
/** Whether `file` in `dir` is something to open. Also a name inside a `.blend` file. */
bool ED_file_place_has_file_ios(const char *dir, const char *file);
/** Where saving starts: `dir` if it can be written, else Documents. */
void ED_file_place_start_ios(char *dir, size_t dir_maxncpy);

/** Note a folder a file was saved in among the recent ones, as the file screen does. */
void ED_file_recent_folder_add_ios(const char *dir);

}  // namespace blender
