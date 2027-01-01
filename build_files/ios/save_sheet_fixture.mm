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

/* ---- For `simulator_number_pad.py`: taps, hovering and hardware keys, through the window's own
 * handlers, as UIKit calls them. ---- */

static UIWindow *blender_window()
{
  UIWindow *any = nil;
  for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
    if (![scene isKindOfClass:UIWindowScene.class]) {
      continue;
    }
    for (UIWindow *window in ((UIWindowScene *)scene).windows) {
      if ([window respondsToSelector:NSSelectorFromString(@"handleTap:")]) {
        if (window.isKeyWindow) {
          return window;
        }
        any = window;
      }
    }
  }
  return any;
}

/** A recognizer at a point in the window, in points. */
@interface BlenderTestPointer : NSObject {
 @public
  CGPoint point;
}
@end
@implementation BlenderTestPointer
- (UIGestureRecognizerState)state
{
  return UIGestureRecognizerStateEnded;
}
- (UITouchType)getTouchType
{
  return UITouchTypeDirect;
}
- (NSTimeInterval)getTouchTimestamp
{
  return NSProcessInfo.processInfo.systemUptime;
}
- (CGPoint)getScaledTouchPoint:(void *)ghost_window
{
  const CGFloat scale = blender_window().rootViewController.view.contentScaleFactor;
  return CGPointMake(point.x * scale, point.y * scale);
}
@end
@interface BlenderTestHover : BlenderTestPointer
@end
@implementation BlenderTestHover
- (UIGestureRecognizerState)state
{
  return UIGestureRecognizerStateChanged;
}
@end

/** A finger dragging: `point` is where it is, `start` where it landed. */
@interface BlenderTestPan : BlenderTestPointer {
 @public
  CGPoint start;
  UIGestureRecognizerState phase;
}
@end
@implementation BlenderTestPan
- (UIGestureRecognizerState)state
{
  return phase;
}
- (NSTimeInterval)getInitialTouchTimestamp
{
  return NSProcessInfo.processInfo.systemUptime - 0.2;
}
- (CGPoint)getScaledInitialTouchPoint:(void *)ghost_window
{
  const CGFloat scale = blender_window().rootViewController.view.contentScaleFactor;
  return CGPointMake(start.x * scale, start.y * scale);
}
@end

static void send_pointer(NSString *selector, BlenderTestPointer *sender, double x, double y)
{
  sender->point = CGPointMake(x, y);
  [blender_window() performSelector:NSSelectorFromString(selector) withObject:sender];
}

extern "C" void blender_test_click(double x, double y)
{
  send_pointer(@"handleTap:", [[BlenderTestPointer alloc] init], x, y);
}

extern "C" void blender_test_hover(double x, double y)
{
  send_pointer(@"handleHover:", [[BlenderTestHover alloc] init], x, y);
}

extern "C" void blender_test_drag(double x0, double y0, double x1, double y1)
{
  BlenderTestPan *pan = [[BlenderTestPan alloc] init];
  pan->start = CGPointMake(x0, y0);
  const UIGestureRecognizerState phases[] = {
      UIGestureRecognizerStateBegan, UIGestureRecognizerStateChanged, UIGestureRecognizerStateEnded};
  for (int i = 0; i < 3; i++) {
    pan->phase = phases[i];
    send_pointer(@"handlePan:", pan, x0 + (x1 - x0) * (i ? 1 : 0.5), y0 + (y1 - y0) * (i ? 1 : 0.5));
  }
}

/** "width height scale" of the window. */
extern "C" const char *blender_test_window_size(void)
{
  static char text[96];
  UIView *view = blender_window().rootViewController.view;
  snprintf(text, sizeof(text), "%g %g %g", view.bounds.size.width, view.bounds.size.height,
           view.contentScaleFactor);
  return text;
}

@interface BlenderTestKey : UIKey {
 @public
  long code;
  NSString *text;
}
@end
@implementation BlenderTestKey
- (UIKeyboardHIDUsage)keyCode
{
  return UIKeyboardHIDUsage(code);
}
- (NSString *)characters
{
  return text;
}
- (NSString *)charactersIgnoringModifiers
{
  return text;
}
- (UIKeyModifierFlags)modifierFlags
{
  return 0;
}
@end
@interface BlenderTestPress : UIPress {
 @public
  BlenderTestKey *the_key;
}
@end
@implementation BlenderTestPress
- (UIKey *)key
{
  return the_key;
}
- (UIResponder *)responder
{
  return nil;
}
@end

/** One key of a hardware keyboard, down and up. */
extern "C" void blender_test_hid(long usage, const char *text)
{
  BlenderTestPress *press = [[BlenderTestPress alloc] init];
  press->the_key = [[BlenderTestKey alloc] init];
  press->the_key->code = usage;
  press->the_key->text = [NSString stringWithUTF8String:text];
  UIWindow *window = blender_window();
  [window pressesBegan:[NSSet setWithObject:press] withEvent:nil];
  [window pressesEnded:[NSSet setWithObject:press] withEvent:nil];
}

/** What typing on the full keyboard does: text at the field's cursor. */
extern "C" void blender_test_insert(const char *identifier, const char *text)
{
  [(UITextField *)control(identifier) insertText:[NSString stringWithUTF8String:text]];
}

/** A finger going down and up on a control. */
extern "C" void blender_test_press(const char *identifier)
{
  UIControl *view = (UIControl *)control(identifier);
  [view sendActionsForControlEvents:UIControlEventTouchDown];
  [view sendActionsForControlEvents:UIControlEventTouchUpInside];
}

/** The accessibility value of a view, or the text of a label. */
extern "C" const char *blender_test_value(const char *identifier)
{
  UIView *view = control(identifier);
  NSString *value = view.accessibilityValue;
  if (value.length == 0 && [view isKindOfClass:UILabel.class]) {
    value = ((UILabel *)view).text;
  }
  return value.UTF8String ?: "";
}

/** Direct touch (a finger acts where it lands), or the on-screen pointer, as the menu sets it. */
extern "C" void blender_test_touch_mode(int direct)
{
  [NSUserDefaults.standardUserDefaults setBool:direct != 0 forKey:@"GHOST_IOSTouchMode"];
  [NSNotificationCenter.defaultCenter postNotificationName:@"GHOST_IOSTouchModeChanged" object:nil];
}
