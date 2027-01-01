/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 */

#include "GHOST_IOSTouchMode.hh"

#import <Foundation/Foundation.h>
/* Not there where only the settings are compiled, such as in tests on a Mac. */
#if __has_include(<UIKit/UIKit.h>)
#  import <UIKit/UIKit.h>
#endif

NSString *const GHOST_IOSTouchModeChanged = @"GHOST_IOSTouchModeChanged";

static NSString *const GHOST_IOSTouchModeKey = @"GHOST_IOSTouchMode";
static bool g_during_setup = false;

bool GHOST_IOSTouchMode_enabled()
{
  return [NSUserDefaults.standardUserDefaults boolForKey:GHOST_IOSTouchModeKey];
}

void GHOST_IOSTouchMode_setEnabled(const bool enabled)
{
  [NSUserDefaults.standardUserDefaults setBool:enabled forKey:GHOST_IOSTouchModeKey];
  [NSNotificationCenter.defaultCenter postNotificationName:GHOST_IOSTouchModeChanged object:nil];
}

/* Not the key of the old belt: the button is shown until it is turned off again. */
static NSString *const GHOST_IOSKeysKey = @"GHOST_IOSKeysButton";

bool GHOST_IOSKeys_shown()
{
  NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
  return [defaults objectForKey:GHOST_IOSKeysKey] == nil || [defaults boolForKey:GHOST_IOSKeysKey];
}

void GHOST_IOSKeys_setShown(const bool shown)
{
  [NSUserDefaults.standardUserDefaults setBool:shown forKey:GHOST_IOSKeysKey];
#if __has_include(<UIKit/UIKit.h>)
  /* Every window adds or removes its button. */
  const SEL update = NSSelectorFromString(@"updateModifierBelt");
  for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
    if (![scene isKindOfClass:UIWindowScene.class]) {
      continue;
    }
    for (UIWindow *window in static_cast<UIWindowScene *>(scene).windows) {
      if ([window respondsToSelector:update]) {
        [window performSelector:update];
      }
    }
  }
#endif
}

void GHOST_IOSTouchMode_setDuringSetup(const bool during_setup)
{
  if (g_during_setup == during_setup) {
    return;
  }
  g_during_setup = during_setup;
  [NSNotificationCenter.defaultCenter postNotificationName:GHOST_IOSTouchModeChanged object:nil];
}

bool GHOST_IOSTouchMode_active()
{
  return g_during_setup || GHOST_IOSTouchMode_enabled();
}
