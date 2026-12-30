/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup bke
 *
 * iPad defaults for preferences.
 */

#pragma once

#include "BLI_build_config.hh"

#include "DNA_userdef_types.h"

namespace blender {

/**
 * Turn "Load UI" off, once. The marker is saved with the preferences, so turning the option on
 * again and saving keeps it on. No-op outside iOS.
 */
inline void userdef_load_ui_default_ios([[maybe_unused]] UserDef *userdef)
{
#if OS_IOS
  if ((userdef->flag & USER_FLAG_IOS_LOAD_UI_DEFAULT) == 0) {
    userdef->flag |= USER_FILENOUI | USER_FLAG_IOS_LOAD_UI_DEFAULT;
  }
#endif
}

}  // namespace blender
