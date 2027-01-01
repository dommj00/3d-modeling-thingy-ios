#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Where hardware keys go while a native field has the cursor. The window's press handlers are cut out
of `GHOST_WindowIOS.mm` and run on this Mac through Mac Catalyst, with made up presses."""
from pathlib import Path
import platform
import shutil
import subprocess
import tempfile
import unittest

from test_ghost_keys_view_ios import CHECK, build_and_run
from test_ghost_strip_touches_ios import method

WINDOW = Path(__file__).resolve().parents[3] / 'intern' / 'ghost' / 'intern' / 'GHOST_WindowIOS.mm'

PROGRAM = r'''
#import <UIKit/UIKit.h>
#include <cstdio>
#include <string>
''' + CHECK + r'''
typedef int GHOST_TKey;
enum GHOST_TEventType { GHOST_kEventKeyDown, GHOST_kEventKeyUp };
struct GHOST_IWindow {};
struct GHOST_WindowManager { GHOST_IWindow *getActiveWindow() { return nullptr; } };
struct GHOST_ISystem { static GHOST_ISystem *getSystem() { return nullptr; } };
struct GHOST_SystemIOS : GHOST_ISystem { GHOST_WindowManager *getWindowManager() { return nullptr; } };
struct GHOST_WindowIOS : GHOST_IWindow { UIWindow *rootWindow; };
static GHOST_TKey convertKeyboardHIDUsage(UIKeyboardHIDUsage usage) { return GHOST_TKey(usage); }
static GHOST_TKey IOS_key_from_layout(GHOST_TKey key, unichar) { return key; }

@interface Key : UIKey { @public long code; } @end
@implementation Key
- (UIKeyboardHIDUsage)keyCode { return UIKeyboardHIDUsage(code); }
- (NSString *)characters { return @""; }
- (NSString *)charactersIgnoringModifiers { return @""; }
@end
@interface Press : UIPress { @public Key *the_key; UIResponder *first; } @end
@implementation Press
- (UIKey *)key { return the_key; }
- (UIResponder *)responder { return first; }
@end

/* A text field that says whether it has the cursor. */
@interface Field : UITextField { @public BOOL has_cursor; } @end
@implementation Field
- (BOOL)isFirstResponder { return has_cursor; }
@end

/* What UIKit gets: the text system types into the field from these. */
static std::string system_got, blender_got;
@interface Base : UIResponder @end
@implementation Base
- (void)note:(NSSet<UIPress *> *)presses as:(char)phase
{
  for (UIPress *press in presses) {
    system_got += std::to_string(long(press.key.keyCode)) + phase + " ";
  }
}
- (void)pressesBegan:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event { [self note:presses as:'d']; }
- (void)pressesEnded:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event { [self note:presses as:'u']; }
- (void)pressesCancelled:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event { [self note:presses as:'c']; }
@end

@interface GHOSTUIWindow : Base {
 @public
  GHOST_WindowIOS *window;
  UITextField *text_field;
  bool onscreen_keyboard_active, text_field_stale;
  NSMutableSet *system_presses;
}
@end
@implementation GHOSTUIWindow
- (void)generateKeyEvent:(GHOST_TKey)key down:(bool)down utf8:(const char *)utf8
{
  blender_got += std::to_string(key) + (down ? "d " : "u ");
}
''' + '\n'.join(method(WINDOW, start) for start in (
    '- (void)generateHardwareKeyEvents:', '- (void)pressesBegan:', '- (void)pressesEnded:',
    '- (void)pressesCancelled:')) + (method(WINDOW, '- (NSSet<UIPress *> *)takeSystemPresses:')
    if '- (NSSet<UIPress *> *)takeSystemPresses:' in WINDOW.read_text(encoding='utf-8') else '') + r'''
@end

static Press *press(long code, UIResponder *responder)
{
  Press *made = [[Press alloc] init];
  made->the_key = [[Key alloc] init];
  made->the_key->code = code;
  made->first = responder;
  return made;
}
static void clear() { system_got.clear(); blender_got.clear(); }

int main()
{
  @autoreleasepool {
    GHOSTUIWindow *ghost = [[GHOSTUIWindow alloc] init];
    GHOST_WindowIOS window;
    ghost->window = &window;
    ghost->text_field = [[UITextField alloc] init];
    Field *name = [[Field alloc] init];
    name->has_cursor = YES;
    UIResponder *view = [[UIResponder alloc] init];

    /* Typing into a native field is iPadOS's alone. */
    Press *a = press(4, name);
    [ghost pressesBegan:[NSSet setWithObject:a] withEvent:nil];
    [ghost pressesEnded:[NSSet setWithObject:a] withEvent:nil];
    CHECK(system_got == "4d 4u " && blender_got.empty());

    /* Shift went down for Blender before the field had the cursor: its release is Blender's too. */
    clear();
    Press *shift = press(225, view);
    [ghost pressesBegan:[NSSet setWithObject:shift] withEvent:nil];
    shift->first = name;
    [ghost pressesEnded:[NSSet setWithObject:shift] withEvent:nil];
    CHECK(blender_got == "225d 225u " && system_got.empty());

    /* Return closes the field while held: Blender never saw it go down. */
    clear();
    Press *enter = press(40, name);
    [ghost pressesBegan:[NSSet setWithObject:enter] withEvent:nil];
    enter->first = view;
    [ghost pressesCancelled:[NSSet setWithObject:enter] withEvent:nil];
    CHECK(system_got == "40d 40c " && blender_got.empty());

    /* iPadOS goes on naming a field that has closed: those keys are Blender's again. */
    clear();
    name->has_cursor = NO;
    Press *after = press(6, name);
    [ghost pressesBegan:[NSSet setWithObject:after] withEvent:nil];
    [ghost pressesEnded:[NSSet setWithObject:after] withEvent:nil];
    CHECK(blender_got == "6d 6u " && system_got.empty());
    name->has_cursor = YES;

    /* Blender's own hidden field and Blender's views get keys as before. */
    for (UIResponder *responder in @[ ghost->text_field, view ]) {
      clear();
      Press *b = press(5, responder);
      [ghost pressesBegan:[NSSet setWithObject:b] withEvent:nil];
      [ghost pressesEnded:[NSSet setWithObject:b] withEvent:nil];
      CHECK(blender_got == "5d 5u " && system_got.empty());
    }
  }
  return 0;
}
'''


@unittest.skipUnless(platform.system() == 'Darwin' and shutil.which('xcrun'), 'requires the Xcode compiler')
class NativeFieldKeyTests(unittest.TestCase):
    def test_the_window_handlers(self):
        with tempfile.TemporaryDirectory(prefix='blender-field-keys-') as temporary:
            sdk = subprocess.run(['xcrun', '--sdk', 'macosx', '--show-sdk-path'], capture_output=True,
                                 text=True, check=True).stdout.strip()
            build_and_run(self, Path(temporary).resolve(), PROGRAM, [
                '-target', f'{platform.machine()}-apple-ios17.0-macabi', '-isysroot', sdk,
                '-iframework', f'{sdk}/System/iOSSupport/System/Library/Frameworks',
                '-framework', 'UIKit', '-framework', 'Foundation'])


if __name__ == '__main__':
    unittest.main()
