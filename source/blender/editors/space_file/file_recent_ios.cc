/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spfile
 *
 * iPad: the save sheet adds to the recent folders.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <optional>
#  include <string>

#  include "BLI_path_utils.hh"
#  include "BLI_string.hh"

#  include "BKE_appdir.hh"

#  include "UI_resources.hh"

#  include "ED_file_places_ios.hh"
#  include "ED_fileselect.hh"

#  include "fsmenu.hh"

namespace blender {

void ED_file_recent_folder_add_ios(const char *dir)
{
  char folder[FILE_MAXDIR];
  BLI_strncpy(folder, dir, sizeof(folder));
  BLI_path_slash_ensure(folder, sizeof(folder));
  FSMenu *fsmenu = ED_fsmenu_get();
  fsmenu_insert_entry(fsmenu,
                      FS_CATEGORY_RECENT,
                      folder,
                      nullptr,
                      ICON_FILE_FOLDER,
                      FSMenuInsert(FS_INSERT_SAVE | FS_INSERT_FIRST));
  const std::optional<std::string> config = BKE_appdir_folder_id_create(BLENDER_USER_CONFIG,
                                                                        nullptr);
  if (config) {
    char filepath[FILE_MAX];
    BLI_path_join(filepath, sizeof(filepath), config->c_str(), BLENDER_BOOKMARK_FILE);
    fsmenu_write_file(fsmenu, filepath);
  }
}

}  // namespace blender

#endif /* OS_IOS */
