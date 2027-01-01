/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup bke
 *
 * Where the iPad app keeps the choice for Character Mode: in the settings of the app, like the
 * choice for the finger cursor in `GHOST_IOSTouchMode.mm`. Off until it is turned on.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <CoreFoundation/CoreFoundation.h>

#  include "BKE_character_mode_ios.hh"

namespace blender {

#  define SETTING_NAME CFSTR("BlenderIOSCharacterMode")

/* Read once: this is asked for every editor whenever the layout is placed. */
static bool &enabled_cache()
{
  static bool enabled = CFPreferencesGetAppBooleanValue(
                            SETTING_NAME, kCFPreferencesCurrentApplication, nullptr) != 0;
  return enabled;
}

bool BKE_character_mode_enabled_ios()
{
  return enabled_cache();
}

void BKE_character_mode_set_enabled_ios(const bool enabled)
{
  enabled_cache() = enabled;
  CFPreferencesSetAppValue(SETTING_NAME,
                           enabled ? kCFBooleanTrue : kCFBooleanFalse,
                           kCFPreferencesCurrentApplication);
  CFPreferencesAppSynchronize(kCFPreferencesCurrentApplication);
}

}  // namespace blender

#endif /* OS_IOS */
