#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""The number pad and the bar above the full keyboard: look, keys and where the pad goes. The real
views of `GHOST_IOSNumberPad.mm` run on this Mac through Mac Catalyst. Values are those of
`docs/ipad-ui/mockups/number-pad.html`. The whole path is `simulator_number_pad.py`."""
from pathlib import Path
import platform
import shutil
import subprocess
import tempfile
import unittest

from test_ghost_keys_view_ios import CHECK, RGB, build_and_run

REPOSITORY = Path(__file__).resolve().parents[3]
GHOST = REPOSITORY / 'intern' / 'ghost'
FILES = ('GHOST_IOSNumberPad.hh', 'intern/GHOST_IOSNumberPad.mm', 'intern/GHOST_IOSColors.hh')

PROGRAM = r'''
#include "GHOST_IOSNumberPad.mm"
#include <cstdio>
''' + CHECK + RGB + r'''
@interface Owner : NSObject <GHOSTIOSNumberPadDelegate> { @public NSMutableString *got; } @end
@implementation Owner
- (void)numberPadInsert:(NSString *)text { [got appendString:text]; }
- (void)numberPadDelete { [got appendString:@"<"]; }
- (void)numberPadDone { [got appendString:@"[done]"]; }
- (void)numberPadUndo { [got appendString:@"[undo]"]; }
- (void)numberPadKeyboard { [got appendString:@"[keyboard]"]; }
@end

static UIView *find(UIView *view, NSString *identifier)
{
  if ([view.accessibilityIdentifier isEqualToString:identifier]) {
    return view;
  }
  for (UIView *child in view.subviews) {
    if (UIView *found = find(child, identifier)) {
      return found;
    }
  }
  return nil;
}
static bool is(CGRect r, double x, double y, double w, double h)
{
  const bool same = fabs(r.origin.x - x) < 0.6 && fabs(r.origin.y - y) < 0.6 &&
                    fabs(r.size.width - w) < 0.6 && fabs(r.size.height - h) < 0.6;
  if (!same) {
    printf("got %g %g %g %g\n", r.origin.x, r.origin.y, r.size.width, r.size.height);
  }
  return same;
}
static CGRect place(CGRect safe, CGRect field, CGRect holder, CGRect avoid = CGRectNull,
                    bool bar = false, CGRect previous = CGRectNull)
{
  return GHOST_IOSNumberPad_place(safe, field, holder, avoid, bar, previous);
}

static void placement()
{
  const CGRect ipad = CGRectMake(0, 0, 820, 1180);
  /* The mockup: left of the panel, right below the gizmo and its buttons. */
  const CGRect field = CGRectMake(395, 206, 190, 23), panel = CGRectMake(376, 96, 286, 524);
  CHECK(is(place(ipad, field, panel, CGRectMake(310, 96, 66, 262)), 90, 366, 278, 256));
  /* With nothing to keep clear of, level with the field. */
  CHECK(is(place(ipad, field, panel), 90, 206, 278, 256));
  /* No room on the left: to the right of the panel. */
  CHECK(is(place(ipad, CGRectMake(140, 600, 180, 27), CGRectMake(0, 300, 367, 700)), 375, 600, 278, 256));
  /* Neither side: below the whole holder, above it at the bottom. */
  const CGRect popup = CGRectMake(150, 300, 520, 600);
  CHECK(is(place(ipad, CGRectMake(300, 400, 200, 24), popup), 261, 908, 278, 256));
  CHECK(is(place(ipad, CGRectMake(300, 700, 200, 24), CGRectMake(150, 500, 520, 600)), 261, 236, 278, 256));
  /* A holder with no room below or above it: below the field, or above it at the bottom. */
  const CGRect tall = CGRectMake(150, 100, 520, 1000);
  CHECK(is(place(ipad, CGRectMake(300, 400, 200, 24), tall), 261, 432, 278, 256));
  CHECK(is(place(ipad, CGRectMake(300, 1060, 200, 24), tall), 261, 796, 278, 256));
  /* A header: below the bar, above a bar at the bottom. */
  CHECK(is(place(ipad, CGRectMake(300, 32, 120, 28), CGRectMake(0, 24, 820, 44), CGRectNull, true),
           221, 76, 278, 256));
  CHECK(is(place(ipad, CGRectMake(300, 1136, 120, 28), CGRectMake(0, 1130, 820, 40), CGRectNull, true),
           221, 866, 278, 256));
  /* Inside the safe area. */
  const CGRect safe = CGRectMake(0, 24, 820, 1136);
  CHECK(CGRectContainsRect(safe, place(safe, CGRectMake(0, 1150, 80, 24), ipad)));
  CHECK(CGRectContainsRect(safe, place(safe, CGRectMake(760, 30, 60, 24), ipad)));
  /* An iPhone, on its side and upright. */
  CHECK(is(place(CGRectMake(47, 0, 750, 372), CGRectMake(600, 100, 120, 24), CGRectMake(470, 0, 327, 372)),
           184, 100, 278, 256));
  const CGRect phone = CGRectMake(0, 47, 393, 771);
  CHECK(is(place(phone, CGRectMake(100, 400, 190, 24), phone), 56, 432, 278, 256));
  /* Neither below nor above: beside the field. */
  const CGRect low = CGRectMake(0, 0, 900, 400);
  CHECK(is(place(low, CGRectMake(300, 190, 100, 24), low), 408, 74, 278, 256));
  /* It stays for the next field, unless it would cover it. */
  const CGRect old = CGRectMake(90, 366, 278, 256);
  CHECK(CGRectEqualToRect(place(ipad, CGRectMake(395, 240, 190, 23), panel, CGRectNull, false, old), old));
  CHECK(!CGRectIntersectsRect(place(ipad, CGRectMake(100, 400, 190, 23), panel, CGRectNull, false, old),
                              CGRectMake(100, 400, 190, 23)));
}

/* There is no application here to route a control's events, so its targets are called. */
static void send(UIControl *control, UIControlEvents event)
{
  for (id target in control.allTargets) {
    for (NSString *action in [control actionsForTarget:target forControlEvent:event]) {
      [target performSelector:NSSelectorFromString(action) withObject:control];
    }
  }
}
static void pad()
{
  Owner *owner = [[Owner alloc] init];
  owner->got = [[NSMutableString alloc] init];
  UIView *canvas = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 820, 1180)];
  GHOSTIOSNumberPadView *view = [[GHOSTIOSNumberPadView alloc] initWithDelegate:owner];
  view.frame = CGRectMake(90, 366, 278, 256);
  [canvas addSubview:view];
  [view layoutIfNeeded];
  CHECK([view.accessibilityIdentifier isEqualToString:@"blender_number_pad"]);
  CHECK(rgb(view.backgroundColor, 0x1b1c1f) && view.layer.cornerRadius == 16);
  CHECK(view.layer.borderWidth == 1 && rgb(view.layer.borderColor, 0x3d4047));

  /* Four columns, 10 around (with the border) and 6 between. */
  const char *names[] = {"1", "2", "3", "delete", "4", "5", "6", "done", "7", "8", "9", "undo",
                         "minus", "0", "point", "keyboard"};
  NSArray *labels = @[ @"1", @"2", @"3", @"Delete", @"4", @"5", @"6", @"Done", @"7", @"8", @"9",
                       @"Undo", @"Minus", @"0", @"Point", @"Full keyboard" ];
  for (int i = 0; i < 16; i++) {
    UIControl *key = (UIControl *)find(view, [NSString stringWithFormat:@"blender_pad_%s", names[i]]);
    CHECK(key != nil && [key.accessibilityLabel isEqualToString:labels[i]]);
    CHECK(is(key.frame, 11 + (i % 4) * 65.5, 11 + (i / 4) * 60, 59.5, 54));
    CHECK(key.layer.cornerRadius == 10);
    const unsigned color = i == 7 ? 0x3563c9 : (i == 3 || i == 11 || i == 15) ? 0x2b2d31 : 0x3a3d43;
    CHECK(rgb(key.backgroundColor, color));
  }
  UIButton *one = (UIButton *)find(view, @"blender_pad_1");
  CHECK(one.titleLabel.font.pointSize == 25);
  CHECK(((UIButton *)find(view, @"blender_pad_done")).titleLabel.font.pointSize == 17);
  CHECK(((UIButton *)find(view, @"blender_pad_undo")).titleLabel.font.pointSize == 17);
  /* Lighter while pressed. */
  one.highlighted = YES;
  CGFloat r = 0;
  [one.backgroundColor getRed:&r green:nil blue:nil alpha:nil];
  CHECK(r > 0x3a / 255.0 + 0.05);
  one.highlighted = NO;
  CHECK(rgb(one.backgroundColor, 0x3a3d43));

  for (NSString *name in @[ @"1", @"minus", @"point", @"0", @"done", @"undo", @"keyboard" ]) {
    send((UIControl *)find(view, [@"blender_pad_" stringByAppendingString:name]),
         UIControlEventTouchUpInside);
  }
  CHECK([owner->got isEqualToString:@"1-.0[done][undo][keyboard]"]);
  /* Delete acts on the press, repeats while held and stops on release. */
  [owner->got setString:@""];
  UIControl *erase = (UIControl *)find(view, @"blender_pad_delete");
  send(erase, UIControlEventTouchDown);
  CHECK([owner->got isEqualToString:@"<"]);
  [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.9]];
  send(erase, UIControlEventTouchUpInside);
  const NSUInteger held = owner->got.length;
  CHECK(held >= 3);
  [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.4]];
  CHECK(owner->got.length == held);

  /* Gaps count as the pad. */
  CHECK([view hitTest:CGPointMake(73, 30) withEvent:nil] != nil);
  CHECK(GHOST_IOSNumberPad_containsView(view, view) && GHOST_IOSNumberPad_containsView(view, one));
  CHECK(!GHOST_IOSNumberPad_containsView(view, canvas) && !GHOST_IOSNumberPad_containsView(nil, one));

  /* The on-screen pointer: over the pad its click is the pad's. */
  [owner->got setString:@""];
  CHECK([view covers:CGPointMake(100, 376)] && ![view covers:CGPointMake(80, 376)]);
  CHECK([view takesPointerButton:YES down:YES at:CGPointMake(130, 400)]);
  CHECK([view takesPointerButton:YES down:NO at:CGPointMake(130, 400)]);
  CHECK([owner->got isEqualToString:@"1"]);
  CHECK(![view takesPointerButton:YES down:YES at:CGPointMake(20, 20)]);
  /* A press that began on Blender is released on Blender. */
  CHECK(![view takesPointerButton:YES down:NO at:CGPointMake(130, 400)]);
}

static void bar()
{
  GHOSTIOSTextBar *view = [[GHOSTIOSTextBar alloc] initWithWidth:820];
  CHECK(view.frame.size.height == 60 && rgb(view.backgroundColor, 0x1b1c1f));
  [view setNumberField:YES name:@"Location X"];
  view.valueLabel.text = @"0.5*3";
  [view layoutIfNeeded];
  UIButton *left = view.leftButton, *pad_button = view.padButton, *done = view.doneButton;
  CHECK([left.currentTitle isEqualToString:@"Undo"] && [pad_button.currentTitle isEqualToString:@"123"]);
  CHECK([left.accessibilityIdentifier isEqualToString:@"blender_text_entry_cancel"]);
  CHECK([pad_button.accessibilityIdentifier isEqualToString:@"blender_text_entry_pad"]);
  CHECK([done.accessibilityIdentifier isEqualToString:@"blender_text_entry_done"]);
  CHECK(left.frame.origin.x == 14 && left.frame.size.height == 44 && left.frame.size.width >= 64);
  CHECK(pad_button.frame.origin.x == CGRectGetMaxX(left.frame) + 10);
  CHECK(CGRectGetMaxX(done.frame) == 820 - 14);
  CHECK(left.layer.cornerRadius == 11 && left.layer.borderWidth == 1 && rgb(left.layer.borderColor, 0x5a5e68));
  CHECK(rgb(left.backgroundColor, 0x2b2d31) && rgb(done.backgroundColor, 0x3563c9));
  CHECK(view.nameLabel.font.pointSize == 12 && rgb(view.nameLabel.textColor, 0xc4c7ce));
  CHECK(view.valueLabel.font.pointSize == 19 && rgb(view.valueLabel.textColor, 0xf2f3f5));
  /* Long names and values stay between the buttons. */
  [view setNumberField:YES name:@"A very long name of a property that goes on and on and on"];
  view.valueLabel.text = @"123456789.123456789*123456789.123456789+123456789";
  [view layoutIfNeeded];
  CHECK(CGRectGetMinX(view.valueLabel.frame) >= CGRectGetMaxX(pad_button.frame));
  CHECK(CGRectGetMaxX(view.valueLabel.frame) <= CGRectGetMinX(done.frame));
  CHECK(view.valueLabel.adjustsFontSizeToFitWidth && view.nameLabel.lineBreakMode == NSLineBreakByTruncatingTail);
  /* Text keeps "Cancel", without "123". */
  [view setNumberField:NO name:@"Name"];
  [view layoutIfNeeded];
  CHECK([left.currentTitle isEqualToString:@"Cancel"] && pad_button.hidden);
}

int main()
{
  @autoreleasepool {
    placement();
    pad();
    bar();
  }
  return 0;
}
'''


@unittest.skipUnless(platform.system() == 'Darwin' and shutil.which('xcrun'), 'requires the Xcode compiler')
class NumberPadTests(unittest.TestCase):
    def test_the_real_pad_bar_and_placement(self):
        with tempfile.TemporaryDirectory(prefix='blender-pad-') as temporary:
            directory = Path(temporary)
            for name in FILES:
                self.assertTrue((GHOST / name).exists(), name)
                shutil.copy(GHOST / name, directory)
            sdk = subprocess.run(['xcrun', '--sdk', 'macosx', '--show-sdk-path'], capture_output=True,
                                 text=True, check=True).stdout.strip()
            build_and_run(self, directory, PROGRAM, [
                '-target', f'{platform.machine()}-apple-ios17.0-macabi', '-isysroot', sdk,
                '-iframework', f'{sdk}/System/iOSSupport/System/Library/Frameworks',
                '-framework', 'UIKit', '-framework', 'Foundation', '-framework', 'CoreGraphics',
                '-framework', 'QuartzCore'])


if __name__ == '__main__':
    unittest.main()
