#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""The rows around the file list. The real view runs on this Mac through Mac Catalyst, measured
against the approved picture, in portrait, landscape and a narrow window."""
from pathlib import Path
import platform
import shutil
import subprocess
import tempfile
import unittest

from test_ghost_keys_view_ios import CHECK, RGB, build_and_run

REPOSITORY = Path(__file__).resolve().parents[3]
GHOST = REPOSITORY / 'intern' / 'ghost'

PROGRAM = r'''
#define GHOST_IOS_FILE_SCREEN_TEST
#include "GHOST_IOSFileScreen.mm"
#include <cstdio>
''' + CHECK + RGB + r'''
UIDocumentPickerViewController *GHOST_IOSFileAccess_newFolderPicker(id<UIDocumentPickerDelegate>)
{
  return nil;
}
unsigned long GHOST_IOSFileAccess_grant(NSArray<NSURL *> *urls) { return urls.count; }

/* Relative luminance of a color laid over another, as WCAG has it. */
static double luminance(UIColor *over, UIColor *under, double alpha)
{
  CGFloat a[4], b[4];
  [over getRed:&a[0] green:&a[1] blue:&a[2] alpha:&a[3]];
  [under getRed:&b[0] green:&b[1] blue:&b[2] alpha:&b[3]];
  double sum = 0;
  const double weight[3] = {0.2126, 0.7152, 0.0722};
  for (int i = 0; i < 3; i++) {
    const double c = a[i] * a[3] * alpha + b[i] * (1 - a[3] * alpha);
    sum += weight[i] * (c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4));
  }
  return sum;
}
static UIView *canvas;
static GHOSTIOSFileScreenView *screen()
{
  return objc_getAssociatedObject(canvas, &screen_key);
}
static std::vector<GHOST_IOSFileScreenResult> update(const GHOST_IOSFileScreenState &state)
{
  auto results = update_canvas(canvas, &state);
  [screen() layoutIfNeeded];
  return results;
}
static CGRect at(UIView *view) { return [view convertRect:view.bounds toView:canvas]; }
static bool is(UIView *view, double x, double y, double w, double h)
{
  const CGRect r = at(view);
  const bool ok = fabs(r.origin.x - x) < 0.6 && fabs(r.origin.y - y) < 0.6 &&
                  fabs(r.size.width - w) < 0.6 && fabs(r.size.height - h) < 0.6;
  if (!ok) {
    printf("at %g %g %g %g, not %g %g %g %g\n", r.origin.x, r.origin.y, r.size.width,
           r.size.height, x, y, w, h);
  }
  return ok;
}
static NSArray<UIView *> *lines()
{
  NSMutableArray *found = [NSMutableArray array];
  for (UIView *view in screen()->scroll.subviews) {
    if ([view isKindOfClass:UIButton.class]) {
      [found addObject:view];
    }
  }
  return found;
}

int main()
{
  @autoreleasepool {
    canvas = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 820, 1180)];
    canvas.contentScaleFactor = 2.0;
    /* The two floating buttons of a child window. */
    UIButton *floating = [UIButton buttonWithType:UIButtonTypeSystem];
    floating.accessibilityIdentifier = @"blender_child_window_close";
    [canvas addSubview:floating];
    UIButton *add = [UIButton buttonWithType:UIButtonTypeSystem];
    add.accessibilityIdentifier = @"blender_file_browser_add_location";
    [canvas addSubview:add];

    GHOST_IOSFileScreenState state;
    state.rect[2] = 1640;
    state.rect[3] = 2360;
    state.title = "Open";
    state.execute = "Open";
    state.has_settings = true;
    state.can_back = state.can_up = state.can_new = true;
    state.folder = "Blender folder";
    state.folders = {{"/d", "Blender folder", true, false, false, true},
                     {"/c", "3D characters", false, false, true, false}};
    state.recent = {{"/r", "Renders"}};
    state.view = {{"", "Sort by", false, true}, {"e:sort_method:FILE_SORT_ALPHA", "Name", true}};
    state.file_name = "Round character.blend";
    update(state);
    CHECK(screen() && floating.hidden && add.hidden);

    /* The picture, 820 x 1180. */
    CHECK(is(screen()->top, 0, 0, 820, 173) && is(screen()->bottom, 0, 1108, 820, 72));
    CHECK(rgb(screen()->top.backgroundColor, 0x1b1c1f));
    CHECK(is(screen()->close_button, 14, 9, 44, 44) && is(screen()->settings_button, 762, 9, 44, 44));
    CHECK(is(screen()->back_button, 14, 63, 44, 44) && is(screen()->up_button, 68, 63, 44, 44));
    CHECK(is(screen()->folder_button, 122, 63, 630, 44) && is(screen()->new_button, 762, 63, 44, 44));
    const CGRect view_button = at(screen()->view_button);
    CHECK(view_button.size.height == 44 && fabs(CGRectGetMaxX(view_button) - 806) < 0.6);
    CHECK(fabs(view_button.size.width - 185) < 12);
    CHECK(is(screen()->search_field, 14, 117, 782 - view_button.size.width, 44));
    CHECK(rgb(screen()->close_button.backgroundColor, 0x2b2d31));
    CHECK(screen()->close_button.layer.cornerRadius == 11);
    CHECK(fabs(CGRectGetMaxX(at(screen()->execute_button)) - 806) < 0.6);
    CHECK(at(screen()->execute_button).origin.y == 1122);
    CHECK(at(screen()->execute_button).size.height == 44 && at(screen()->cancel_button).size.height == 44);
    CHECK(rgb(screen()->execute_button.backgroundColor, 0x3563c9));
    CHECK(!screen()->name_label.hidden && screen()->name_field.hidden);

    /* The list between the rows is Blender's, the rows are not. */
    CHECK([canvas hitTest:CGPointMake(400, 600) withEvent:nil] == canvas);
    CHECK([canvas hitTest:CGPointMake(36, 31) withEvent:nil] == screen()->close_button);
    CHECK(GHOST_IOSFileScreen_containsView(canvas, screen()->close_button));
    CHECK(!GHOST_IOSFileScreen_containsView(canvas, canvas));

    /* Taps are only noted, and handed over in order. */
    [screen() backTapped];
    [screen() upTapped];
    auto results = update(state);
    CHECK(results.size() == 2 && results[0].action == GHOST_IOSFileScreenAction::Back &&
          results[1].action == GHOST_IOSFileScreenAction::Up);
    CHECK(update(state).empty());

    /* The folder menu: where and how big the picture has it. */
    [screen() folderTapped];
    [screen() layoutIfNeeded];
    CHECK(screen()->card.frame.origin.x == 122 && screen()->card.frame.origin.y == 118);
    CHECK(screen()->card.frame.size.width == 400 && screen()->card.layer.cornerRadius == 14);
    CHECK(lines().count == 4 && lines()[0].frame.size.height == 56);
    CHECK(rgb(lines()[0].backgroundColor, 0x24365e));
    CHECK([lines()[2].accessibilityLabel isEqual:@"Recent folders"]);
    CHECK([lines()[3].accessibilityIdentifier isEqual:@"blender_file_browser_add_location"]);
    /* Every line says what it is, across the card. */
    for (NSUInteger i = 0; i < lines().count; i++) {
      UIView *line = lines()[i];
      CHECK(CGRectEqualToRect(line.frame, CGRectMake(0, i * 56, 400, 56)));
      bool named = false;
      for (UIView *part in line.subviews) {
        if ([part isKindOfClass:UILabel.class]) {
          named = ((UILabel *)part).text.length > 0 && part.frame.size.width > 200;
        }
      }
      CHECK(named);
    }
    /* The glass sits 20 points in, the words 54. */
    CHECK(fabs([screen()->search_field leftViewRectForBounds:screen()->search_field.bounds].size.width - 54) < 0.6);
    CHECK(GHOST_IOSFileScreen_containsView(canvas, lines()[0]));
    [screen() recentTapped];
    CHECK(lines().count == 2);
    [screen() recentPicked:(UIControl *)lines()[1]];
    results = update(state);
    CHECK(results.size() == 1 && results[0].action == GHOST_IOSFileScreenAction::Folder &&
          results[0].value == "/r" && screen()->menu == GHOSTIOSMenu::None);

    /* View and sort stays open, and shows what changed. */
    [screen() viewTapped];
    [screen() viewPicked:(UIControl *)lines()[1]];
    results = update(state);
    CHECK(results.size() == 1 && results[0].value == "e:sort_method:FILE_SORT_ALPHA");
    CHECK(screen()->menu == GHOSTIOSMenu::View);
    CHECK(CGRectGetMaxX(screen()->card.frame) == 806);
    state.view[1].checked = false;
    update(state);
    CHECK(rgb(lines()[1].backgroundColor, 0x1b1c1f));
    [screen() closeMenu];

    /* Saving: a field for the name, and "Replace" over a file that is there. */
    state.name_editable = true;
    state.execute = "Save As";
    update(state);
    CHECK(screen()->name_label.hidden && !screen()->name_field.hidden);
    CHECK([screen()->name_field.text isEqual:@"Round character.blend"]);
    screen()->name_field.text = @"Other.blend";
    [screen() nameChanged];
    results = update(state);
    CHECK(results.size() == 1 && results[0].value == "Other.blend");
    /* Return asks Blender to save, which it refuses for a file that is there. */
    [screen() textFieldShouldReturn:screen()->name_field];
    results = update(state);
    CHECK(results.size() == 1 && results[0].action != GHOST_IOSFileScreenAction::Execute);
    /* Return in Search only closes the keyboard. */
    [screen() textFieldShouldReturn:screen()->search_field];
    CHECK(update(state).empty());
    state.file_name = "Other.blend";
    state.exists = true;
    update(state);
    CHECK([[screen()->execute_button titleForState:UIControlStateNormal] isEqual:@"Replace"]);
    CHECK(rgb(screen()->execute_button.backgroundColor, 0xb3372f));

    /* Nothing changed, so nothing is laid out again. */
    const CGRect cancel_frame = screen()->cancel_button.frame;
    screen()->cancel_button.frame = CGRectMake(1, 2, 3, 4);
    update(state);
    CHECK(CGRectEqualToRect(screen()->cancel_button.frame, CGRectMake(1, 2, 3, 4)));
    screen()->cancel_button.frame = cancel_frame;

    /* "Open" is dimmed until there is something to open. */
    state.execute_enabled = false;
    update(state);
    CHECK(!screen()->execute_button.enabled);
    /* Dim, and its words can still be read: 4.5 to 1 against what is behind them. */
    const double behind = luminance(screen()->execute_button.backgroundColor, screen()->bottom.backgroundColor,
                                    screen()->execute_button.alpha);
    const double words = luminance([screen()->execute_button titleColorForState:UIControlStateDisabled],
                                   screen()->bottom.backgroundColor, screen()->execute_button.alpha);
    CHECK((MAX(words, behind) + 0.05) / (MIN(words, behind) + 0.05) >= 4.5);
    /* And it doesn't pass for "Cancel", a button that does work. */
    const double working = luminance(screen()->cancel_button.tintColor, screen()->bottom.backgroundColor, 1);
    CHECK((working + 0.05) / (words + 0.05) >= 2.0);
    CHECK(luminance(screen()->execute_button.backgroundColor, screen()->bottom.backgroundColor, 1) <
          luminance([UIColor colorWithRed:0x35 / 255.0 green:0x63 / 255.0 blue:0xc9 / 255.0 alpha:1],
                    screen()->bottom.backgroundColor, 1));
    state.execute_enabled = true;
    update(state);
    CHECK(screen()->execute_button.enabled && screen()->execute_button.alpha == 1.0);

    /* Without settings there is no button for them. */
    state.has_settings = false;
    state.can_back = false;
    update(state);
    CHECK(screen()->settings_button.hidden && !screen()->back_button.enabled);

    /* Landscape, and a narrow window: nothing under 44 points, nothing off the screen. */
    for (CGSize size : {CGSizeMake(1180, 820), CGSizeMake(375, 700)}) {
      canvas.frame = CGRectMake(0, 0, size.width, size.height);
      state.rect[2] = int(size.width) * 2;
      state.rect[3] = int(size.height) * 2;
      state.has_settings = true;
      update(state);
      [screen() setNeedsLayout];
      [screen() layoutIfNeeded];
      CHECK(is(screen()->top, 0, 0, size.width, 173));
      CHECK(is(screen()->bottom, 0, size.height - 72, size.width, 72));
      for (UIView *view in @[ screen()->close_button, screen()->settings_button, screen()->back_button,
                              screen()->up_button, screen()->folder_button, screen()->new_button,
                              screen()->search_field, screen()->view_button, screen()->cancel_button,
                              screen()->execute_button ])
      {
        const CGRect r = at(view);
        CHECK(r.size.width >= 44 && r.size.height >= 44);
        CHECK(r.origin.x >= 0 && CGRectGetMaxX(r) <= size.width);
      }
    }

    /* A folder picked with "Add a folder" is handed over, to be gone to. */
    [screen() documentPicker:(UIDocumentPickerViewController *)nil
        didPickDocumentsAtURLs:@[ [NSURL fileURLWithPath:@"/provider/Cats" isDirectory:YES] ]];
    results = update(state);
    CHECK(results.size() == 1 && results[0].action == GHOST_IOSFileScreenAction::Added &&
          results[0].value == "/provider/Cats");

    /* A part of a window, and gone again. */
    canvas.frame = CGRectMake(0, 0, 1180, 820);
    state.rect[0] = 200;
    state.rect[1] = 100;
    state.rect[2] = 1000;
    state.rect[3] = 1000;
    update(state);
    CHECK(is(screen(), 100, 270, 500, 500));
    update_canvas(canvas, nullptr);
    CHECK(screen() == nil && !floating.hidden && !add.hidden);
  }
  return 0;
}
'''


@unittest.skipUnless(platform.system() == 'Darwin' and shutil.which('xcrun'), 'requires the Xcode compiler')
class FileScreenViewTests(unittest.TestCase):
    def test_the_real_view(self):
        with tempfile.TemporaryDirectory(prefix='blender-file-screen-') as temporary:
            directory = Path(temporary).resolve()
            for name in ('intern/GHOST_IOSFileScreen.mm', 'intern/GHOST_IOSColors.hh',
                         'intern/GHOST_IOSFileAccess.hh', 'GHOST_IOSFileScreen.hh'):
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
