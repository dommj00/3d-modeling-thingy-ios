/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spfile
 *
 * iPad: where files can be saved, see `ED_file_places_ios.hh`.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <cstdio>
#  include <dirent.h>
#  include <cstring>
#  include <string_view>
#  include <sys/stat.h>

#  include "ED_file_places_ios.hh"
#  include "GHOST_IOSPlainPath.hh"

namespace blender {

const char *BKE_appdir_folder_default();

static std::string documents_path()
{
  const char *documents = BKE_appdir_folder_default();
  return documents ? GHOST_IOS_plainPath(documents) : std::string();
}

static bool is_inside(const std::string &path, const std::string &folder)
{
  return !folder.empty() && path.compare(0, folder.size(), folder) == 0 &&
         (path.size() == folder.size() || path[folder.size()] == '/');
}

bool ED_file_place_remap_ios(char *path, const size_t path_maxncpy)
{
  constexpr std::string_view containers = "/Containers/Data/Application/";
  const std::string documents = documents_path();
  const size_t documents_ids = documents.find(containers);
  const std::string given = path;
  const size_t ids = given.find(containers);
  if (documents_ids == std::string::npos || ids == std::string::npos ||
      is_inside(GHOST_IOS_plainPath(given), documents))
  {
    return false;
  }
  const size_t id_end = given.find('/', ids + containers.size());
  if (id_end == std::string::npos || !is_inside(GHOST_IOS_plainPath(given.substr(id_end)), "/Documents")) {
    return false;
  }
  /* The granted folder of another app looks the same, leave that. */
  for (const IOSGrantedFolder &folder : ED_fsmenu_ios_granted_folders()) {
    if (is_inside(GHOST_IOS_plainPath(given), GHOST_IOS_plainPath(folder.path))) {
      return false;
    }
  }
  std::string today = BKE_appdir_folder_default();
  while (today.size() > 1 && today.back() == '/') {
    today.pop_back();
  }
  const std::string mapped = today + given.substr(id_end + strlen("/Documents"));
  struct stat info;
  if (mapped.size() >= path_maxncpy || stat(mapped.c_str(), &info) != 0) {
    return false;
  }
  snprintf(path, path_maxncpy, "%s", mapped.c_str());
  return true;
}

bool ED_file_place_is_top_ios(const char *dir)
{
  const std::string path = GHOST_IOS_plainPath(dir);
  if (path == documents_path()) {
    return true;
  }
  for (const IOSGrantedFolder &folder : ED_fsmenu_ios_granted_folders()) {
    if (path == GHOST_IOS_plainPath(folder.path)) {
      return true;
    }
  }
  return false;
}

bool ED_file_place_writable_ios(const char *dir)
{
  const std::string path = GHOST_IOS_plainPath(dir);
  for (const IOSGrantedFolder &folder : ED_fsmenu_ios_granted_folders()) {
    if (is_inside(path, GHOST_IOS_plainPath(folder.path))) {
      return folder.writable;
    }
  }
  return ED_file_place_probe_ios(dir);
}

static std::string once_dir;
static bool once_writable = false;

bool ED_file_place_writable_once_ios(const char *dir)
{
  if (once_dir != dir) {
    once_dir = dir;
    once_writable = ED_file_place_writable_ios(dir);
  }
  return once_writable;
}

void ED_file_place_writable_again_ios()
{
  once_dir.clear();
}

IOSClaim ED_file_place_claim_ios(const char *picked)
{
  const std::string path = GHOST_IOS_plainPath(picked);
  for (const IOSGrantedFolder &folder : ED_fsmenu_ios_granted_folders()) {
    if (GHOST_IOS_plainPath(folder.path) == path) {
      DIR *listing = opendir(folder.path.c_str());
      if (listing == nullptr) {
        return IOSClaim::Unreadable;
      }
      closedir(listing);
      return IOSClaim::Ready;
    }
  }
  return IOSClaim::Waiting;
}

bool ED_file_place_has_file_ios(const char *dir, const char *file)
{
  if (file[0] == '\0') {
    return false;
  }
  std::string path = dir;
  if (path.find(".blend/") != std::string::npos) {
    return true;
  }
  if (!path.empty() && path.back() != '/') {
    path += '/';
  }
  struct stat info;
  return stat((path + file).c_str(), &info) == 0 && !S_ISDIR(info.st_mode);
}

void ED_file_place_start_ios(char *dir, const size_t dir_maxncpy)
{
  if (ED_file_place_writable_ios(dir)) {
    return;
  }
  const char *documents = BKE_appdir_folder_default();
  if (documents) {
    const size_t length = strlen(documents);
    snprintf(dir,
             dir_maxncpy,
             "%s%s",
             documents,
             length && documents[length - 1] == '/' ? "" : "/");
  }
}

}  // namespace blender

#endif /* OS_IOS */
