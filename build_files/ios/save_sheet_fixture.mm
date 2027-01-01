/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* Simulator-only: lets `simulator_save_sheet.py` see and press the controls of the save sheet.
 * Called from Blender's Python on the main thread. No production code loads this library. */
#import <UIKit/UIKit.h>
#include <cstdio>

static UIView *find(UIView *view, NSString *identifier)
{
  if (view.hidden) {
    return nil;
  }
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

static UIView *control(const char *identifier)
{
  NSString *name = [NSString stringWithUTF8String:identifier];
  for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
    if (![scene isKindOfClass:UIWindowScene.class]) {
      continue;
    }
    for (UIWindow *window in ((UIWindowScene *)scene).windows) {
      if (UIView *found = find(window, name)) {
        return found;
      }
    }
  }
  return nil;
}

/** 0 when it isn't there, 1 when it is, 3 when it is there and enabled. */
extern "C" int blender_test_control(const char *identifier)
{
  UIView *view = control(identifier);
  if (view == nil) {
    return 0;
  }
  return [view isKindOfClass:UIControl.class] && ((UIControl *)view).enabled ? 3 : 1;
}

extern "C" const char *blender_test_title(const char *identifier)
{
  UIView *view = control(identifier);
  return [view isKindOfClass:UIButton.class] ?
             ((UIButton *)view).currentTitle.UTF8String :
             "";
}

/** "x y width height" in the window, in points. */
extern "C" const char *blender_test_frame(const char *identifier)
{
  static char text[128];
  UIView *view = control(identifier);
  const CGRect frame = view ? [view convertRect:view.bounds toView:nil] : CGRectMake(0, 0, 0, 0);
  snprintf(text,
           sizeof(text),
           "%g %g %g %g",
           frame.origin.x,
           frame.origin.y,
           frame.size.width,
           frame.size.height);
  return text;
}

extern "C" void blender_test_tap(const char *identifier)
{
  [(UIControl *)control(identifier) sendActionsForControlEvents:UIControlEventTouchUpInside];
}

/** As picking it in Apple's folder picker does, so the sheet lists a second folder. */
extern "C" void blender_test_grant(const char *path)
{
  NSURL *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path] isDirectory:YES];
  [NSNotificationCenter.defaultCenter postNotificationName:@"GHOST_IOSFileLocationDidGrantAccess"
                                                    object:url];
}

/** "Add a folder" on the file screen, as when a folder is picked in Apple's picker. */
extern "C" void blender_test_pick(const char *path)
{
  /* The close button is in the top row, which is in the screen's view. */
  UIView *screen = control("blender_child_window_close").superview.superview;
  NSURL *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path] isDirectory:YES];
  [(id<UIDocumentPickerDelegate>)screen documentPicker:(UIDocumentPickerViewController *)nil
                                didPickDocumentsAtURLs:@[ url ]];
}

/** What the field with the keyboard holds, or nothing. */
static UIView *typing(UIView *view)
{
  if (view.isFirstResponder && [view conformsToProtocol:@protocol(UITextInput)] &&
      [view respondsToSelector:@selector(text)])
  {
    return view;
  }
  for (UIView *child in view.subviews) {
    if (UIView *found = typing(child)) {
      return found;
    }
  }
  return nil;
}

/** Turns the iPad, as the person holding it does. */
extern "C" void blender_test_turn(int landscape)
{
  dispatch_async(dispatch_get_main_queue(), ^{
    UIWindowScene *scene = (UIWindowScene *)UIApplication.sharedApplication.connectedScenes.anyObject;
    UIWindowSceneGeometryPreferencesIOS *wanted = [[UIWindowSceneGeometryPreferencesIOS alloc]
        initWithInterfaceOrientations:landscape ? UIInterfaceOrientationMaskLandscapeRight :
                                                  UIInterfaceOrientationMaskPortrait];
    [scene requestGeometryUpdateWithPreferences:wanted
                                   errorHandler:^(NSError *error) {
                                     NSLog(@"turn refused: %@", error);
                                   }];
  });
}

extern "C" const char *blender_test_typing(void)
{
  for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
    if (![scene isKindOfClass:UIWindowScene.class]) {
      continue;
    }
    for (UIWindow *window in ((UIWindowScene *)scene).windows) {
      if (UIView *found = typing(window)) {
        return [[(UITextField *)found text] UTF8String] ?: "";
      }
    }
  }
  return "";
}

/** Return or Done in a field, as the keyboard says it. */
extern "C" void blender_test_return(const char *identifier)
{
  UITextField *field = (UITextField *)control(identifier);
  [field.delegate textFieldShouldReturn:field];
}

extern "C" void blender_test_type(const char *identifier, const char *text)
{
  UITextField *field = (UITextField *)control(identifier);
  field.text = [NSString stringWithUTF8String:text];
  [field sendActionsForControlEvents:UIControlEventEditingChanged];
}
