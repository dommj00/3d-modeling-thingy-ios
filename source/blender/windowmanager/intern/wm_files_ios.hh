/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup wm
 *
 * "Load UI" on iPad: opened files keep the iPad layout, new files load the startup layout.
 */

#pragma once

#include "BLI_build_config.hh"

#include "WM_types.hh"

#if OS_IOS
#  include "BKE_global.hh"
#  include "BLI_string.hh"
#  include "BLI_utildefines.hh"
#  include "DNA_userdef_types.h"
#  include "RNA_access.hh"
#endif

namespace blender {

/**
 * Use in an operator that reads a file, for as long as it runs.
 *
 * "Load UI" is an option of the operator, but the choice is kept in #G_FILE_NO_UI and used again
 * by whatever file is opened next. Here a choice only counts for its own file. Without one:
 * - `WM_OT_read_homefile` (File > New) loads the startup layout.
 * - `WM_OT_open_mainfile` follows the preference.
 * Afterwards the flag follows the preference again, which is what Revert and the recovery
 * operators use.
 *
 * Does nothing on other platforms.
 */
class LoadUIScopeIOS {
 public:
  explicit LoadUIScopeIOS([[maybe_unused]] wmOperator *op)
  {
#if OS_IOS
    PropertyRNA *prop = RNA_struct_find_property(op->ptr, "load_ui");
    if (prop == nullptr) {
      return;
    }
    if (!RNA_property_is_set(op->ptr, prop)) {
      const bool is_new_file = STREQ(op->type->idname, "WM_OT_read_homefile");
      RNA_property_boolean_set(op->ptr, prop, is_new_file || (U.flag & USER_FILENOUI) == 0);
    }
    SET_FLAG_FROM_TEST(G.fileflags, !RNA_property_boolean_get(op->ptr, prop), G_FILE_NO_UI);
#endif
  }

  ~LoadUIScopeIOS()
  {
#if OS_IOS
    SET_FLAG_FROM_TEST(G.fileflags, U.flag & USER_FILENOUI, G_FILE_NO_UI);
#endif
  }

  LoadUIScopeIOS(const LoadUIScopeIOS &) = delete;
  LoadUIScopeIOS &operator=(const LoadUIScopeIOS &) = delete;
};

}  // namespace blender
