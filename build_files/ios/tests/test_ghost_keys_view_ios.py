#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""The Keys button and panel. The real view runs on this Mac through Mac Catalyst, with a made up window
and made up touches. The window's Undo and Blender's key names are cut out and run with stand-ins."""
from pathlib import Path
import platform
import re
import shutil
import subprocess
import tempfile
import unittest

from test_ghost_strip_touches_ios import method

REPOSITORY = Path(__file__).resolve().parents[3]
GHOST = REPOSITORY / 'intern' / 'ghost'
WINDOW = GHOST / 'intern' / 'GHOST_WindowIOS.mm'
NAMES = REPOSITORY / 'source' / 'blender' / 'windowmanager' / 'intern' / 'wm_keys_ios.cc'
CHECK = '#define CHECK(expr) do { if (!(expr)) { printf("FAIL line %d: %s\\n", __LINE__, #expr); exit(1); } } while (0)\n'


def build_and_run(test, directory, source, extra):
    (directory / 'main.mm').write_text(source, encoding='utf-8')
    build = subprocess.run(['xcrun', '--sdk', 'macosx', 'clang++', '-std=c++20', '-fno-objc-arc', '-w', '-g',
                            '-fsanitize=address,undefined', '-fno-sanitize-recover=all', *extra,
                            str(directory / 'main.mm'), '-o', str(directory / 'main')],
                           capture_output=True, text=True, timeout=300)
    test.assertEqual(build.returncode, 0, build.stderr)
    result = subprocess.run([str(directory / 'main')], capture_output=True, text=True, timeout=60,
                            env={'GHOST_IOS_MODIFIER_BELT': 'always', 'HOME': str(directory)})
    test.assertEqual(result.returncode, 0, result.stdout + result.stderr[-4000:])

RGB = r'''
static bool rgb(CGColorRef color, unsigned hex)
{
  CGFloat r = 0, g = 0, b = 0, a = 0;
  [[UIColor colorWithCGColor:color] getRed:&r green:&g blue:&b alpha:&a];
  return lround(r * 255) == long((hex >> 16) & 0xff) && lround(g * 255) == long((hex >> 8) & 0xff) &&
         lround(b * 255) == long(hex & 0xff) && a == 1;
}
static bool rgb(UIColor *color, unsigned hex) { return rgb(color.CGColor, hex); }
'''

VIEW_PROGRAM = r'''
#include "GHOST_IOSModifierBelt.mm"
#include <cstdio>
''' + CHECK + r'''
@interface Touch : NSObject {
 @public
  NSTimeInterval at;
}
@end
@implementation Touch
- (NSTimeInterval)timestamp { return at; }
@end

/* What the window does with the keys, on the real latch. */
@interface Owner : NSObject <GHOSTIOSModifierBeltDelegate> {
 @public
  GHOST_IOSModifierLatch latch;
  NSObject *belt;
  int releases, undos, control_undos, actions;
}
@end
@implementation Owner
- (void)show
{
  GHOST_IOSModifierMode modes[GHOST_IOS_MODIFIER_COUNT];
  for (int i = 0; i < GHOST_IOS_MODIFIER_COUNT; i++) {
    modes[i] = latch.mode(GHOST_IOSModifier(i));
  }
  GHOST_IOSModifierBelt_setModes(belt, modes);
}
- (void)modifierBeltKey:(GHOST_IOSModifier)modifier down:(BOOL)down timestamp:(NSTimeInterval)timestamp
{
  down ? latch.keyDown(modifier, timestamp) : latch.keyUp(modifier, timestamp);
  [self show];
}
- (void)modifierBeltKeyCancelled:(GHOST_IOSModifier)modifier { latch.keyCancelled(modifier); [self show]; }
- (void)modifierBeltActionKey:(GHOST_IOSBeltKey)key down:(BOOL)down { actions++; }
- (void)modifierBeltUndoWithControl:(BOOL)control { undos++; control_undos += control; }
- (void)modifierBeltDidHide { releases++; latch.clear(); if (belt) { [self show]; } }
@end

#define IV(object, name) ((id)[object valueForKey:@#name])

''' + RGB + r'''
static double now = 10.0;
static void touch(UIView *key, double seconds = 0.05, bool lift = true)
{
  Touch *t = [[Touch alloc] init];
  t->at = now;
  [key touchesBegan:[NSSet setWithObject:t] withEvent:nil];
  if (lift) {
    t->at = now + seconds;
    [key touchesEnded:[NSSet setWithObject:t] withEvent:nil];
  }
  now += seconds + 1.0;
}
static bool is(const CGRect r, double x, double y, double w, double h)
{
  return r.origin.x == x && r.origin.y == y && r.size.width == w && r.size.height == h;
}

int main()
{
  @autoreleasepool {
    [NSUserDefaults.standardUserDefaults removeObjectForKey:@"GHOST_IOSKeysPanelOpen"];
    GHOST_WindowIOS window;
    window.view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 820, 1180)];
    Owner *owner = [[Owner alloc] init];
    owner->belt = GHOST_IOSModifierBelt_create(window.view, owner);
    GHOSTIOSModifierBeltView *view = (GHOSTIOSModifierBeltView *)owner->belt;
    CHECK(view.hidden);

    GHOST_IOSKeysState state;
    state.corner_x = 820;
    state.bottom_y = 0;
    state.width = 72;
    state.context = 1;
    state.names[GHOST_IOS_KEYS_UNDO] = "Undo";
    state.names[GHOST_IOS_KEYS_CANCEL] = "Cancel";
    state.names[GHOST_IOS_KEYS_DONE] = "Done";
    GHOST_IOSKeysShown shown = GHOST_IOSKeys_update(&window, state);
    /* Closed: only the button, 72 by 68, 8 from the right and the bottom. */
    CHECK(!view.hidden && !shown.panel && shown.toolbar_reserve == 76 && shown.sidebar_reserve == 0);
    CHECK(((UIView *)IV(view, panel_)).hidden);
    CHECK(is([view convertRect:((UIView *)IV(view, button_)).frame toView:window.view], 740, 1104, 72, 68));

    [view setExpanded:YES];
    shown = GHOST_IOSKeys_update(&window, state);
    CHECK(shown.panel && shown.sidebar_reserve == 146);
    /* The panel is 6 left of the button, with the same bottom. */
    CHECK(is([view convertRect:((UIView *)IV(view, panel_)).frame toView:window.view], 386, 1034, 348, 138));
    /* Between them, and above the button, is the view. */
    CHECK(![view pointInside:[view convertPoint:CGPointMake(737, 1140) fromView:window.view] withEvent:nil]);
    CHECK(![view pointInside:[view convertPoint:CGPointMake(776, 1100) fromView:window.view] withEvent:nil]);
    CHECK(![view pointInside:[view convertPoint:CGPointMake(500, 1028) fromView:window.view] withEvent:nil]);
    CHECK([view pointInside:[view convertPoint:CGPointMake(387, 1038) fromView:window.view] withEvent:nil]);

    NSArray<GHOSTIOSModifierKeyView *> *keys = IV(view, all_keys_);
    CHECK(keys.count == 6);
    for (int i = 0; i < 6; i++) {
      CHECK(keys[i].slot == i);
      CHECK(is(keys[i].frame, 6 + (i % 3) * 114, 6 + (i / 3) * 66, 108, 60));
    }
    GHOSTIOSModifierKeyView *shift = keys[0], *control = keys[1], *option = keys[2], *undo = keys[3];
    CHECK([((UILabel *)IV(shift, label_)).text isEqualToString:@"Shift"] && ((UILabel *)IV(shift, label_)).font.pointSize == 18);
    CHECK([((UILabel *)IV(shift, caption_label_)).text isEqualToString:@"\u21E7 Shift"]);
    state.names[GHOST_IOS_KEYS_SHIFT] = "Add to selection";
    state.names[GHOST_IOS_KEYS_CONTROL] = "Remove";
    GHOST_IOSKeys_update(&window, state);
    CHECK([((UILabel *)IV(shift, label_)).text isEqualToString:@"Add to selection"] && ((UILabel *)IV(shift, label_)).font.pointSize == 14);
    CHECK([((UILabel *)IV(control, label_)).text isEqualToString:@"Remove"] && [((UILabel *)IV(option, label_)).text isEqualToString:@"Option"]);
    CHECK(is(shift.frame, 6, 6, 108, 60) && is(control.frame, 120, 6, 108, 60));
    [shift layoutSubviews];
    CHECK(CGRectContainsRect(shift.bounds, ((UIView *)IV(shift, label_)).frame));
    CHECK(CGRectContainsRect(shift.bounds, ((UIView *)IV(shift, caption_label_)).frame));

    /* Both lines start 9 from the edge of the key. */
    for (GHOSTIOSModifierKeyView *key in keys) {
      [key layoutSubviews];
      CHECK(((UIView *)IV(key, label_)).frame.origin.x == 9);
      CHECK(((UIView *)IV(key, caption_label_)).frame.origin.x == 9);
      CHECK(((UILabel *)IV(key, label_)).textAlignment == NSTextAlignmentLeft);
      CHECK(((UILabel *)IV(key, caption_label_)).textAlignment == NSTextAlignmentLeft);
      CHECK(key.layer.cornerRadius == 10);
    }
    UIView *panel = IV(view, panel_), *button = IV(view, button_);
    CHECK(panel.layer.cornerRadius == 14);
    CHECK(rgb(panel.backgroundColor, 0x1b1c1f) && rgb(button.layer.borderColor, 0x1b1c1f));
    CHECK(rgb(button.backgroundColor, 0x3563c9));
    CHECK(rgb(shift.backgroundColor, 0x2b2d31));
    CHECK(rgb(((UILabel *)IV(shift, label_)).textColor, 0xf2f3f5));
    CHECK(rgb(((UILabel *)IV(shift, caption_label_)).textColor, 0xc4c7ce));

    /* The same state again changes nothing: no key is laid out again. */
    [view.window ?: window.view layoutIfNeeded];
    for (GHOSTIOSModifierKeyView *key in keys) {
      [key layoutIfNeeded];
    }
    GHOST_IOSKeys_update(&window, state);
    for (GHOSTIOSModifierKeyView *key in keys) {
      CHECK(!key.layer.needsLayout);
    }
    /* One new name lays out its own key only. */
    state.names[GHOST_IOS_KEYS_OPTION] = "Mask";
    GHOST_IOSKeys_update(&window, state);
    CHECK(option.layer.needsLayout && !shift.layer.needsLayout && !control.layer.needsLayout);
    state.names[GHOST_IOS_KEYS_OPTION] = nullptr;
    GHOST_IOSKeys_update(&window, state);
    CHECK([((UILabel *)IV(option, label_)).text isEqualToString:@"Option"]);
    CHECK(((UILabel *)IV(option, label_)).font.pointSize == 18);

    /* One tap is for the next touch, with a blue outline. */
    touch(shift);
    CHECK(owner->latch.mode(GHOST_IOSModifier::Shift) == GHOST_IOSModifierMode::Latched);
    CHECK(shift.layer.borderWidth == 2 && rgb(shift.layer.borderColor, 0x6ea8fe));
    CHECK(rgb(shift.backgroundColor, 0x2b2d31));
    owner->latch.pointerPressed();
    CHECK(owner->latch.wantsDown(GHOST_IOSModifier::Shift));
    owner->latch.pointerReleased();
    [owner show];
    CHECK(shift.layer.borderWidth == 0);
    /* Two taps keep it on until the next. */
    touch(shift);
    now -= 0.9;
    touch(shift);
    CHECK(owner->latch.mode(GHOST_IOSModifier::Shift) == GHOST_IOSModifierMode::Locked);
    CHECK(rgb(shift.backgroundColor, 0x3563c9));
    CHECK(rgb(((UILabel *)IV(shift, label_)).textColor, 0xffffff));
    CHECK(rgb(((UILabel *)IV(shift, caption_label_)).textColor, 0xffffff));
    CHECK([((UILabel *)IV(shift, caption_label_)).text isEqualToString:@"Shift \u00B7 on"]);
    touch(shift);
    CHECK(owner->latch.mode(GHOST_IOSModifier::Shift) == GHOST_IOSModifierMode::Off);
    CHECK(rgb(shift.backgroundColor, 0x2b2d31));
    /* Held: down while the finger is on it. */
    touch(control, 0.05, false);
    CHECK(owner->latch.wantsDown(GHOST_IOSModifier::Control));

    /* Closing the panel lets every key go. */
    touch(option);
    const int before = owner->releases;
    [view setExpanded:NO];
    CHECK(owner->releases == before + 1);
    CHECK(!owner->latch.anyActive() && !owner->latch.wantsDown(GHOST_IOSModifier::Control));
    /* Whether it is open is remembered. */
    CHECK(![NSUserDefaults.standardUserDefaults boolForKey:@"GHOST_IOSKeysPanelOpen"]);
    CHECK(rgb(button.backgroundColor, 0x1b1c1f));
    [view setExpanded:YES];
    CHECK([NSUserDefaults.standardUserDefaults boolForKey:@"GHOST_IOSKeysPanelOpen"]);

    /* So do another mode or file, and leaving the app. */
    touch(shift);
    state.context = 2;
    GHOST_IOSKeys_update(&window, state);
    CHECK(!owner->latch.anyActive());
    touch(shift);
    GHOST_IOSKeys_update(&window, state);
    CHECK(owner->latch.anyActive());
    [NSNotificationCenter.defaultCenter postNotificationName:UIApplicationWillResignActiveNotification object:nil];
    [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
    CHECK(!owner->latch.anyActive());

    /* Undo is dimmed and deaf when there is nothing it may undo. */
    state.undo_enabled = false;
    GHOST_IOSKeys_update(&window, state);
    CHECK(undo.alpha < 0.5);
    touch(undo);
    CHECK(owner->undos == 0 && owner->actions == 0);
    state.undo_enabled = true;
    GHOST_IOSKeys_update(&window, state);
    touch(undo);
    CHECK(owner->undos == 1 && owner->control_undos == 0 && owner->actions == 0);
    state.undo_with_control = true;
    GHOST_IOSKeys_update(&window, state);
    touch(undo);
    CHECK(owner->undos == 2 && owner->control_undos == 1);
    /* Cancel and Done go down and up like their keys. */
    touch(keys[4]);
    touch(keys[5]);
    CHECK(owner->actions == 4);

    /* A toolbar on the left has them bottom left. */
    state.on_left = true;
    state.corner_x = 0;
    GHOST_IOSKeys_update(&window, state);
    CHECK(is([view convertRect:((UIView *)IV(view, button_)).frame toView:window.view], 8, 1104, 72, 68));
    CHECK(is([view convertRect:((UIView *)IV(view, panel_)).frame toView:window.view], 86, 1034, 348, 138));
    /* Above a timeline, and as wide as a smaller toolbar. */
    state.on_left = false;
    state.corner_x = 820;
    state.bottom_y = 200;
    state.width = 60;
    GHOST_IOSKeys_update(&window, state);
    CHECK(is([view convertRect:((UIView *)IV(view, button_)).frame toView:window.view], 752, 904, 60, 68));
    /* A window without an editor for them: no button, and nothing stays held. */
    touch(shift);
    CHECK(owner->latch.anyActive());
    GHOST_IOSKeysState none;
    none.hidden = true;
    shown = GHOST_IOSKeys_update(&window, none);
    CHECK(view.hidden && !shown.panel && shown.toolbar_reserve == 0 && !owner->latch.anyActive());
    /* Back where it was. */
    GHOST_IOSKeys_update(&window, state);
    CHECK(!view.hidden);
    CHECK(is([view convertRect:((UIView *)IV(view, button_)).frame toView:window.view], 752, 904, 60, 68));
    GHOST_IOSModifierBelt_destroy(owner->belt);
    owner->belt = nil;
    CHECK(!GHOST_IOSKeys_update(&window, state).panel);
  }
  return 0;
}
'''

STRIP_PROGRAM = r'''
#include "GHOST_IOSStrip.mm"
#include <cstdio>
#include <cmath>
''' + CHECK + RGB + r'''
int main()
{
  @autoreleasepool {
    GHOST_WindowIOS window;
    window.view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 820, 1180)];
    GHOST_IOSStripState state = {};
    state.show_cancel = state.show_done = true;
    state.cancel_label = "Cancel";
    state.done_label = "Done";
    state.message = "Saved";
    state.job = "Baking";
    state.job_can_stop = true;
    state.center_x = 410;
    state.top_y = 1100;
    state.max_width = 700;
    GHOST_IOSStrip_update(&window, state);
    GHOSTIOSStripView *strip = objc_getAssociatedObject(window.view, &strip_key);
    CHECK(strip != nil);
    for (UIView *row in strip.arrangedSubviews) {
      CHECK(rgb(row.backgroundColor, 0x1b1c1f));
    }
    CHECK(rgb(strip->cancel_button.backgroundColor, 0x2b2d31));
    CHECK(rgb([strip->cancel_button titleColorForState:UIControlStateNormal], 0xf2f3f5));
    CHECK(rgb(strip->done_button.backgroundColor, 0x3563c9));
    CHECK(rgb([strip->done_button titleColorForState:UIControlStateNormal], 0xffffff));
    CHECK(rgb(strip->message_label.textColor, 0xf2f3f5) && rgb(strip->job_label.textColor, 0xf2f3f5));
    CHECK(rgb(strip->stop_button.tintColor, 0xf2f3f5));
    CHECK(rgb(strip->progress_view.progressTintColor, 0x3563c9));
    /* Errors stay red. */
    state.message_is_error = true;
    GHOST_IOSStrip_update(&window, state);
    CGFloat r = 0, g = 0, b = 0, a = 0;
    [strip->message_row.backgroundColor getRed:&r green:&g blue:&b alpha:&a];
    CHECK(r > 0.4 && g < 0.2 && b < 0.2);
  }
  return 0;
}
'''

UNDO_PROGRAM = r'''
#import <Foundation/Foundation.h>
#include <cstdio>
#include <string>
#include <vector>
''' + CHECK + r'''
enum GHOST_TModifierKey { GHOST_kModifierKeyLeftShift, GHOST_kModifierKeyRightShift, GHOST_kModifierKeyLeftAlt,
  GHOST_kModifierKeyRightAlt, GHOST_kModifierKeyLeftControl, GHOST_kModifierKeyRightControl,
  GHOST_kModifierKeyLeftOS, GHOST_kModifierKeyRightOS, GHOST_kModifierKeyHyper, GHOST_kModifierKeyNum };
enum GHOST_TKey { GHOST_kKeyZ = 100 };
struct GHOST_ModifierKeys {
  bool down[GHOST_kModifierKeyNum] = {};
  bool get(GHOST_TModifierKey key) const { return down[key]; }
  static GHOST_TKey getModifierKeyCode(GHOST_TModifierKey key) { return GHOST_TKey(key); }
};
static GHOST_ModifierKeys held;
static std::string sent;
struct System { void getModifierKeys(GHOST_ModifierKeys &keys) { keys = held; } };
@interface Window : NSObject {
 @public
  System *system;
  void *window;
}
@end
@implementation Window
- (void)generateKeyEvent:(GHOST_TKey)key down:(bool)down utf8:(const char *)utf8
{
  const char *name = key == GHOST_kKeyZ ? "z" : key == GHOST_TKey(GHOST_kModifierKeyLeftShift) ? "shift" :
                     key == GHOST_TKey(GHOST_kModifierKeyLeftControl) ? "ctrl" :
                     key == GHOST_TKey(GHOST_kModifierKeyLeftOS) ? "cmd" : "?";
  sent += std::string(down ? "+" : "-") + name + " ";
  if (key != GHOST_kKeyZ) {
    held.down[key] = down;
  }
}
'''


@unittest.skipUnless(platform.system() == 'Darwin' and shutil.which('xcrun'), 'requires the Xcode compiler')
class KeysViewTests(unittest.TestCase):
    def catalyst(self, program, names):
        with tempfile.TemporaryDirectory(prefix='blender-keys-') as temporary:
            directory = Path(temporary)
            for name in names:
                if (GHOST / name).exists():
                    shutil.copy(GHOST / name, directory)
            (directory / 'GHOST_WindowIOS.hh').write_text(
                '#pragma once\n#import <UIKit/UIKit.h>\nstruct GHOST_IWindow {};\n'
                'struct GHOST_WindowIOS : GHOST_IWindow {\n'
                '  UIView *view;\n  UIView *getView() { return view; }\n'
                '  void sendStripKey(bool) {}\n  void noteActivity() {}\n};\n')
            sdk = subprocess.run(['xcrun', '--sdk', 'macosx', '--show-sdk-path'], capture_output=True,
                                 text=True, check=True).stdout.strip()
            build_and_run(self, directory, program, [
                '-target', f'{platform.machine()}-apple-ios17.0-macabi', '-isysroot', sdk,
                '-iframework', f'{sdk}/System/iOSSupport/System/Library/Frameworks',
                '-framework', 'UIKit', '-framework', 'Foundation', '-framework', 'GameController',
                '-framework', 'CoreGraphics', '-framework', 'QuartzCore'])

    def test_the_real_view(self):
        self.catalyst(VIEW_PROGRAM, ('intern/GHOST_IOSModifierBelt.mm', 'intern/GHOST_IOSModifierBelt.hh',
                                     'intern/GHOST_IOSModifierLatch.hh', 'intern/GHOST_IOSColors.hh',
                                     'GHOST_IOSKeys.hh'))

    def test_the_real_strip_has_the_same_colors(self):
        self.catalyst(STRIP_PROGRAM, ('intern/GHOST_IOSStrip.mm', 'intern/GHOST_IOSColors.hh', 'GHOST_IOSStrip.hh'))

    def test_the_colors_are_those_of_the_app(self):
        theme = (REPOSITORY / 'source/blender/blenkernel/BKE_theme_ios.hh').read_text(encoding='utf-8')
        ours = (GHOST / 'intern/GHOST_IOSColors.hh').read_text(encoding='utf-8')
        shared = ('BACKGROUND', 'SURFACE', 'ACTIVE', 'TEXT', 'TEXT_ACTIVE', 'TEXT_SECONDARY')
        for name in shared:
            pattern = rf'uint32_t {name} = (0x[0-9a-f]{{6}});'
            self.assertEqual(re.search(pattern, ours)[1], re.search(pattern, theme)[1], name)

    def test_undo_is_sent_without_the_keys_that_are_down(self):
        with tempfile.TemporaryDirectory(prefix='blender-undo-') as temporary:
            source = UNDO_PROGRAM + method(WINDOW, '- (void)modifierBeltUndoWithControl:(BOOL)control') + r'''
@end
int main()
{
  System system;
  Window *win = [[Window alloc] init];
  win->system = &system;
  win->window = &system;
  [win modifierBeltUndoWithControl:NO];
  CHECK(sent == "+cmd +z -z -cmd ");
  /* A held Shift would make it Redo. */
  sent.clear();
  held.down[GHOST_kModifierKeyLeftShift] = true;
  [win modifierBeltUndoWithControl:NO];
  CHECK(sent == "-shift +cmd +z -z -cmd +shift ");
  CHECK(held.down[GHOST_kModifierKeyLeftShift] && !held.down[GHOST_kModifierKeyLeftOS]);
  /* The knife's own undo. */
  sent.clear();
  held.down[GHOST_kModifierKeyLeftShift] = false;
  [win modifierBeltUndoWithControl:YES];
  CHECK(sent == "+ctrl +z -z -ctrl ");
  return 0;
}
'''
            build_and_run(self, Path(temporary), source, ['-framework', 'Foundation'])


if __name__ == '__main__':
    unittest.main()
