#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""The save sheet's view. The real one runs on this Mac through Mac Catalyst, measured against the
approved picture, with real files behind it."""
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
#include "GHOST_IOSSaveSheet.mm"
#include <cstdio>
#include <sys/stat.h>
''' + CHECK + RGB + r'''
UIDocumentPickerViewController *GHOST_IOSFileAccess_newFolderPicker(id<UIDocumentPickerDelegate>)
{
  return nil;
}
unsigned long GHOST_IOSFileAccess_grant(NSArray<NSURL *> *urls) { return urls.count; }

static void settle(GHOSTIOSSaveSheetController *sheet)
{
  [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.2]];
  [sheet.view setNeedsLayout];
  [sheet.view layoutIfNeeded];
  [sheet viewDidLayoutSubviews];
  [sheet.view layoutIfNeeded];
}
static GHOSTIOSSaveSheetController *open(const GHOST_IOSSaveSheetState &state, double width = 820,
                                         double height = 1180)
{
  GHOSTIOSSaveSheetController *sheet = [[GHOSTIOSSaveSheetController alloc] init];
  sheet->state = state;
  sheet.view.frame = CGRectMake(0, 0, width, height);
  [sheet checkReachable];
  settle(sheet);
  return sheet;
}
static CGRect on_screen(GHOSTIOSSaveSheetController *sheet, UIView *view)
{
  return [view convertRect:view.bounds toView:sheet.view];
}
static bool near(double a, double b, double by = 0.5) { return fabs(a - b) <= by; }
static void type(GHOSTIOSSaveSheetController *sheet, NSString *name)
{
  sheet->name_field.text = name;
  [sheet nameChanged];
  settle(sheet);
}
static NSString *title(UIButton *button) { return [button titleForState:UIControlStateNormal]; }
static NSArray<UIView *> *rows(GHOSTIOSSaveSheetController *sheet)
{
  return sheet->folder_group.arrangedSubviews;
}

int main()
{
  @autoreleasepool {
    NSString *root = NSHomeDirectory();
    root = [NSString stringWithUTF8String:getenv("HOME")];
    NSString *documents = [root stringByAppendingPathComponent:@"Documents"];
    NSString *granted = [root stringByAppendingPathComponent:@"3D characters"];
    [NSFileManager.defaultManager createDirectoryAtPath:documents withIntermediateDirectories:YES attributes:nil error:nil];
    [NSFileManager.defaultManager createDirectoryAtPath:granted withIntermediateDirectories:YES attributes:nil error:nil];
    [@"x" writeToFile:[granted stringByAppendingPathComponent:@"Round character.stl"] atomically:YES
             encoding:NSUTF8StringEncoding error:nil];

    GHOST_IOSSaveSheetState state;
    state.title = "Save";
    state.name = "Round character";
    state.extension = ".blend";
    state.folders = {{documents.UTF8String, "Blender folder", "On My iPad"},
                     {granted.UTF8String, "3D characters", "iCloud Drive", true}};
    state.folder = documents.UTF8String;
    state.has_smaller = true;
    state.smaller = true;
    GHOSTIOSSaveSheetController *sheet = open(state);

    /* The approved picture: 600 wide, from 170 to 762, rows of 64, buttons of 44. */
    const CGRect card = sheet->card.frame;
    CHECK(card.origin.x == 110 && card.origin.y == 170 && card.size.width == 600);
    printf("save sheet height %.1f\n", card.size.height);
    CHECK(near(card.size.height, 592, 3));
    CHECK(sheet->card.layer.cornerRadius == 18 && rgb(sheet->card.backgroundColor, 0x1b1c1f));
    CHECK(rgb(sheet->card.layer.borderColor, 0x5a5e68) && sheet->card.layer.borderWidth == 1);
    CHECK(near(on_screen(sheet, sheet->cancel_button).origin.x, 127));
    CHECK(sheet->cancel_button.frame.size.height == 44 && sheet->save_button.frame.size.height == 44);
    CHECK(near(CGRectGetMaxX(on_screen(sheet, sheet->save_button)), 693));
    CHECK(rgb(sheet->save_button.backgroundColor, 0x3563c9) && [title(sheet->save_button) isEqual:@"Save"]);
    CHECK(rgb(sheet->cancel_button.backgroundColor, 0x2b2d31));
    const CGRect field = on_screen(sheet, sheet->field);
    CHECK(near(field.origin.x, 127) && near(field.size.width, 566) && field.size.height == 52);
    CHECK(near(field.origin.y, 279, 2) && rgb(sheet->field.layer.borderColor, 0x6ea8fe));
    CHECK(rows(sheet).count == 3);
    for (UIView *row in rows(sheet)) {
      CHECK(row.frame.size.height == 64);
    }
    CHECK(rgb(rows(sheet)[0].backgroundColor, 0x24365e));
    CHECK([rows(sheet)[0].accessibilityLabel isEqual:@"Blender folder, On My iPad"]);
    CHECK([rows(sheet)[2].accessibilityLabel hasPrefix:@"Choose another folder"]);
    CHECK(sheet->smaller_switch.on && sheet->save_button.enabled);
    /* The switch as drawn: 52 x 31, not the system's. A tap turns it. */
    const CGRect sw = sheet->smaller_switch.frame;
    CHECK(sw.size.width == 52 && sw.size.height == 31);
    CHECK(rgb(sheet->smaller_switch.backgroundColor, 0x3563c9));
    CHECK([sheet->smaller_switch.accessibilityValue isEqual:@"1"]);
    /* No running app here to send the touch, so check the wiring and call it. */
    CHECK([[sheet->smaller_switch actionsForTarget:sheet->smaller_switch
                                  forControlEvent:UIControlEventTouchUpInside] containsObject:@"turn"]);
    [sheet->smaller_switch turn];
    CHECK(!sheet->smaller_switch.on && [sheet->smaller_switch.accessibilityValue isEqual:@"0"]);
    CHECK([sheet->smaller_switch pointInside:CGPointMake(26, -6) withEvent:nil]);
    [sheet->smaller_switch turn];
    CHECK(sheet->smaller_switch.on);

    /* Names that can't be saved. */
    for (NSString *bad in @[ @"", @"   ", @"a/b", @".hidden", @".blend" ]) {
      type(sheet, bad);
      CHECK(!sheet->save_button.enabled && sheet->save_button.alpha < 1);
      [sheet saveTapped];
      CHECK(sheet->result.action == GHOST_IOSSaveAction::None);
    }
    /* A typed extension is not doubled. */
    type(sheet, @"Thing.BLEND");
    CHECK(sheet->save_button.enabled);
    CHECK([sheet fileName] == "Thing.blend");

    /* Return saves. */
    [sheet textFieldShouldReturn:sheet->name_field];
    CHECK(sheet->result.action == GHOST_IOSSaveAction::Save && sheet->result.name == "Thing");
    CHECK(sheet->result.folder == documents.UTF8String && sheet->result.smaller);

    /* The same name: red field, one line, "Replace". */
    state.title = "Export STL";
    state.extension = ".stl";
    state.has_smaller = false;
    state.folder = granted.UTF8String;
    sheet = open(state);
    CHECK([title(sheet->save_button) isEqual:@"Replace"] && sheet->save_button.enabled);
    CHECK(rgb(sheet->save_button.backgroundColor, 0xb3372f) && rgb(sheet->field.layer.borderColor, 0xff7a70));
    /* Return or Done never writes over it, only the button does. */
    [sheet textFieldShouldReturn:sheet->name_field];
    CHECK(sheet->result.action == GHOST_IOSSaveAction::None);
    CHECK(!sheet->exists_label.superview.hidden && rgb(sheet->exists_label.textColor, 0xff9a92));
    printf("replace sheet height %.1f\n", sheet->card.frame.size.height);
    CHECK(near(sheet->card.frame.size.height, 555, 3) && sheet->smaller_switch == nil);
    [sheet folderTapped:(GHOSTIOSSaveRow *)rows(sheet)[0]];
    settle(sheet);
    CHECK([title(sheet->save_button) isEqual:@"Save"] && sheet->exists_label.superview.hidden);
    CHECK(rgb(rows(sheet)[0].backgroundColor, 0x24365e));

    /* A folder that isn't there says so and can't be tapped. */
    state.folders.push_back({[root stringByAppendingPathComponent:@"gone"].UTF8String, "Old drive", "Files"});
    sheet = open(state);
    UIControl *gone = (UIControl *)rows(sheet)[2];
    CHECK(!gone.enabled && gone.alpha < 1 && [gone.accessibilityLabel isEqual:@"Old drive, Not reachable"]);
    state.folders.pop_back();

    /* A folder just picked is selected, and Save waits until it is claimed. */
    sheet = open(state);
    NSString *picked = [root stringByAppendingPathComponent:@"USB"];
    [NSFileManager.defaultManager createDirectoryAtPath:picked withIntermediateDirectories:YES attributes:nil error:nil];
    [sheet documentPicker:nil didPickDocumentsAtURLs:@[ [NSURL fileURLWithPath:picked] ]];
    settle(sheet);
    CHECK(rows(sheet).count == 4 && !sheet->save_button.enabled);
    CHECK(rgb(rows(sheet)[2].backgroundColor, 0x24365e));
    sheet->state.folders.push_back({picked.UTF8String, "USB", "Files"});
    sheet->claiming = "";
    [sheet rebuildFolders];
    [sheet nameChanged];
    settle(sheet);
    CHECK(rows(sheet).count == 4 && sheet->save_button.enabled);

    /* A small window: 16 from each side, and the keyboard leaves the bar in view. */
    state.has_smaller = true;
    sheet = open(state, 507, 700);
    CHECK(sheet->card.frame.size.width == 475 && sheet->card.frame.origin.x == 16);
    sheet->keyboard_top = 400;
    settle(sheet);
    CHECK(sheet->card.frame.origin.y == 8 && CGRectGetMaxY(sheet->card.frame) <= 392);
    CHECK(CGRectGetMaxY(on_screen(sheet, sheet->save_button)) < 392);
    CHECK(sheet->scroll.contentSize.height > sheet->scroll.bounds.size.height);

    /* Documents written the other way is still "Blender folder". */
    NSString *real = [NSString stringWithUTF8String:realpath(documents.UTF8String, nullptr)];
    CHECK([real hasPrefix:@"/private/var/"]);
    state.folders[0].path = [real substringFromIndex:8].UTF8String;
    state.folder = real.UTF8String;
    sheet = open(state);
    CHECK(rgb(rows(sheet)[0].backgroundColor, 0x24365e) && sheet->save_button.enabled);
    [sheet documentPicker:nil didPickDocumentsAtURLs:@[ [NSURL fileURLWithPath:real] ]];
    settle(sheet);
    CHECK(rows(sheet).count == 3 && sheet->claiming.empty() && sheet->save_button.enabled);
    CHECK(rgb(rows(sheet)[0].backgroundColor, 0x24365e));

    /* A folder that comes back can be used again, in the sheet that is open. */
    NSString *drive = [real.stringByDeletingLastPathComponent stringByAppendingPathComponent:@"drive"];
    state.folders.push_back({drive.UTF8String, "Drive", "Files", false, false});
    state.folder = drive.UTF8String;
    GHOST_WindowIOS window;
    window.view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 820, 1180)];
    sheet = open(state);
    objc_setAssociatedObject(window.view, &sheet_key, sheet, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    CHECK(!((UIControl *)rows(sheet)[2]).enabled && !sheet->save_button.enabled);
    [NSFileManager.defaultManager createDirectoryAtPath:drive withIntermediateDirectories:YES attributes:nil error:nil];
    for (int i = 0; i < 16; i++) {
      GHOST_IOSSaveSheet_update(&window, state.folders);
      settle(sheet);
    }
    CHECK(((UIControl *)rows(sheet)[2]).enabled && sheet->save_button.enabled);
    /* And picked again. */
    [NSFileManager.defaultManager removeItemAtPath:drive error:nil];
    sheet = open(state);
    CHECK(!((UIControl *)rows(sheet)[2]).enabled);
    [NSFileManager.defaultManager createDirectoryAtPath:drive withIntermediateDirectories:YES attributes:nil error:nil];
    [sheet documentPicker:nil didPickDocumentsAtURLs:@[ [NSURL fileURLWithPath:drive] ]];
    settle(sheet);
    CHECK(((UIControl *)rows(sheet)[2]).enabled && sheet->save_button.enabled);

    /* A folder that can be written again is told to Blender once, and no more test files are
     * written in it. */
    NSString *stick = [real.stringByDeletingLastPathComponent stringByAppendingPathComponent:@"stick"];
    [NSFileManager.defaultManager createDirectoryAtPath:stick withIntermediateDirectories:YES attributes:nil error:nil];
    state.folders.back() = {stick.UTF8String, "Stick", "Files", false, false};
    state.folder = stick.UTF8String;
    sheet = open(state);
    objc_setAssociatedObject(window.view, &sheet_key, sheet, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    CHECK(sheet->save_button.enabled);
    GHOST_IOSSaveResult told = GHOST_IOSSaveSheet_update(&window, state.folders);
    CHECK(told.action == GHOST_IOSSaveAction::None);
    CHECK(told.writable_again == std::vector<std::string>{stick.UTF8String});
    struct stat before, after;
    CHECK(stat(stick.UTF8String, &before) == 0);
    for (int i = 0; i < 22; i++) {
      CHECK(GHOST_IOSSaveSheet_update(&window, state.folders).writable_again.empty());
      settle(sheet);
    }
    CHECK(stat(stick.UTF8String, &after) == 0);
    CHECK(before.st_mtimespec.tv_sec == after.st_mtimespec.tv_sec &&
          before.st_mtimespec.tv_nsec == after.st_mtimespec.tv_nsec);

    [sheet cancelTapped];
    CHECK(sheet->result.action == GHOST_IOSSaveAction::Cancel);
    sheet->result = {};
    [sheet moreTapped];
    CHECK(sheet->result.action == GHOST_IOSSaveAction::More);
  }
  return 0;
}
'''


@unittest.skipUnless(platform.system() == 'Darwin' and shutil.which('xcrun'), 'requires the Xcode compiler')
class SaveSheetViewTests(unittest.TestCase):
    def test_the_real_view(self):
        with tempfile.TemporaryDirectory(prefix='blender-save-view-') as temporary:
            directory = Path(temporary).resolve()
            for name in ('intern/GHOST_IOSSaveSheet.mm', 'intern/GHOST_IOSColors.hh',
                         'intern/GHOST_IOSFileAccess.hh', 'GHOST_IOSSaveSheet.hh',
                         'GHOST_IOSPlainPath.hh'):
                shutil.copy(GHOST / name, directory)
            (directory / 'GHOST_WindowIOS.hh').write_text(
                '#pragma once\n#import <UIKit/UIKit.h>\nstruct GHOST_IWindow {};\n'
                'struct GHOST_WindowIOS : GHOST_IWindow {\n  UIView *view;\n  UIView *getView() { return view; }\n};\n')
            sdk = subprocess.run(['xcrun', '--sdk', 'macosx', '--show-sdk-path'], capture_output=True,
                                 text=True, check=True).stdout.strip()
            build_and_run(self, directory, PROGRAM, [
                '-target', f'{platform.machine()}-apple-ios17.0-macabi', '-isysroot', sdk,
                '-iframework', f'{sdk}/System/iOSSupport/System/Library/Frameworks',
                '-framework', 'UIKit', '-framework', 'Foundation', '-framework', 'CoreGraphics',
                '-framework', 'QuartzCore'])


if __name__ == '__main__':
    unittest.main()
