#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""A touch on the floating strip belongs to the strip: it must not hide the strip's buttons, and Blender must
not see it. The real methods are cut out of the window and run with stand-ins for the views and touches."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
GHOST = REPOSITORY / 'intern' / 'ghost'
WINDOW = GHOST / 'intern' / 'GHOST_WindowIOS.mm'
STRIP = GHOST / 'intern' / 'GHOST_IOSStrip.mm'
TOOLS = REPOSITORY / 'source' / 'blender' / 'windowmanager' / 'intern' / 'wm_strip_ios.cc'


def cut(path, start, end='\n}\n'):
    text = path.read_text(encoding='utf-8')
    begin = text.index(start)
    return text[begin:text.index(end, begin) + len(end)]


def method(path, start):
    """The implementation, which comes after any declaration of the same words."""
    text = path.read_text(encoding='utf-8')
    begin = text.rindex(start)
    return text[begin:text.index('\n}\n', begin) + 3]


def optional(path, start):
    return method(path, start) if start + '\n{' in path.read_text(encoding='utf-8') else ''


PRELUDE = r'''
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <objc/runtime.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <unordered_set>
#include <vector>
#define CHECK(expr) do { if (!(expr)) { printf("FAIL line %d: %s\n", __LINE__, #expr); return 1; } } while (0)

typedef NS_ENUM(NSInteger, UITouchPhase) {
  UITouchPhaseBegan, UITouchPhaseMoved, UITouchPhaseStationary, UITouchPhaseEnded, UITouchPhaseCancelled
};
typedef NS_ENUM(NSInteger, UITouchType) {
  UITouchTypeDirect, UITouchTypeIndirect, UITouchTypePencil, UITouchTypeIndirectPointer
};
typedef NS_ENUM(NSInteger, UIEventType) { UIEventTypeTouches };

@interface UIView : NSObject {
 @public
  UIView *parent;
  CGRect frame;
  BOOL hidden;
  NSMutableArray *rows;
}
- (BOOL)isDescendantOfView:(UIView *)view;
- (CGRect)frame;
- (BOOL)isHidden;
@property(nonatomic, readonly) BOOL hidden;
- (NSArray *)arrangedSubviews;
- (BOOL)pointInside:(CGPoint)point withEvent:(id)event;
- (CGPoint)convertPoint:(CGPoint)point toView:(UIView *)view;
@end
@implementation UIView
- (BOOL)isDescendantOfView:(UIView *)view
{
  for (UIView *at = self; at; at = at->parent) {
    if (at == view) {
      return YES;
    }
  }
  return NO;
}
- (CGRect)frame { return frame; }
- (BOOL)isHidden { return hidden; }
- (BOOL)hidden { return hidden; }
- (NSArray *)arrangedSubviews { return rows; }
- (BOOL)pointInside:(CGPoint)point withEvent:(id)event
{
  return point.x >= 0 && point.y >= 0 && point.x < frame.size.width && point.y < frame.size.height;
}
- (CGPoint)convertPoint:(CGPoint)point toView:(UIView *)view
{
  return CGPointMake(point.x - view->frame.origin.x, point.y - view->frame.origin.y);
}
@end

@interface UITouch : NSObject {
 @public
  UITouchPhase phase;
  UITouchType type;
  UIView *view;
}
@property(nonatomic, readonly) UITouchPhase phase;
@property(nonatomic, readonly) UITouchType type;
@property(nonatomic, readonly) UIView *view;
- (CGPoint)locationInView:(UIView *)view;
@end
@implementation UITouch
- (UITouchPhase)phase { return phase; }
- (UITouchType)type { return type; }
- (UIView *)view { return view; }
- (CGPoint)locationInView:(UIView *)v { return CGPointZero; }
@end

@interface UIEvent : NSObject {
 @public
  NSMutableSet *touches;
}
- (NSSet *)allTouches;
- (UIEventType)type;
- (NSUInteger)buttonMask;
@end
@implementation UIEvent
- (NSSet *)allTouches { return touches; }
- (UIEventType)type { return UIEventTypeTouches; }
- (NSUInteger)buttonMask { return 1; }
@end

@interface Recognizer : NSObject {
 @public
  BOOL enabled;
}
@property(nonatomic) BOOL enabled;
@end
@implementation Recognizer
@synthesize enabled;
@end
typedef Recognizer UIGestureRecognizer;

struct GHOST_WindowIOS {
  UIView *canvas;
  UIView *getView() { return canvas; }
  CGPoint scalePointToWindow(CGPoint p) { return p; }
};

static const char strip_key = 0;

/* The number pad, which counts like the strip. */
static UIView *number_pad = nil;
static bool GHOST_IOSNumberPad_containsView(UIView *pad, UIView *view)
{
  return pad != nil && [view isDescendantOfView:pad];
}

/* The keys, which count like the strip. */
static UIView *modifier_belt = nil;
static bool GHOST_IOSModifierBelt_containsView(UIView *belt, UIView *view)
{
  return belt != nil && [view isDescendantOfView:belt];
}
'''

VIEWS = r'''
static UIView *view_in(UIView *parent, CGRect frame = CGRectZero)
{
  UIView *view = [[UIView alloc] init];
  view->parent = parent;
  view->frame = frame;
  view->rows = [[NSMutableArray alloc] init];
  return view;
}
static UITouch *touch_on(UIView *view, UITouchType type = UITouchTypeDirect)
{
  UITouch *touch = [[UITouch alloc] init];
  touch->view = view;
  touch->type = type;
  touch->phase = UITouchPhaseBegan;
  return touch;
}
static UIEvent *event_of(NSArray *touches)
{
  UIEvent *event = [[UIEvent alloc] init];
  event->touches = [NSMutableSet setWithArray:touches];
  return event;
}
'''


@unittest.skipUnless(shutil.which('xcrun'), 'requires Apple clang')
class StripTouchTests(unittest.TestCase):
    def run_program(self, source):
        with tempfile.TemporaryDirectory(prefix='blender-strip-') as directory:
            root = Path(directory)
            (root / 'main.mm').write_text(source, encoding='utf-8')
            build = subprocess.run(['xcrun', 'clang++', '-std=c++20', '-fno-objc-arc', '-w', '-g',
                                    '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                                    '-framework', 'Foundation', '-framework', 'CoreGraphics', str(root / 'main.mm'), '-o', str(root / 'main')],
                                   capture_output=True, text=True, timeout=300)
            self.assertEqual(build.returncode, 0, build.stderr)
            result = subprocess.run([str(root / 'main')], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_a_touch_on_the_strip_keeps_the_buttons_and_one_in_the_view_hides_them(self):
        self.run_program(PRELUDE + cut(STRIP, 'bool GHOST_IOSStrip_containsView(') + finger_counters() + r'''
static bool GHOST_IOSFileScreen_containsView(id, UIView *) { return false; }
/* The add-shape tool, as `wm_strip_ios.cc` sees it. */
struct wmOperatorType { const char *idname; void (*modal)(); };
struct wmOperator { wmOperatorType *type; wmOperator *opm; };
enum { WM_HANDLER_TYPE_OP = 1 };
struct wmEventHandler { int type; };
struct wmEventHandler_Op : wmEventHandler { wmOperator *op; };
struct WindowRuntime { std::vector<std::reference_wrapper<wmEventHandler>> modalhandlers; };
struct wmWindow { WindowRuntime *runtime; };
#define STREQ(a, b) (strcmp(a, b) == 0)
static void WM_gesture_box_modal() {}
static void WM_gesture_lasso_modal() {}
static void WM_gesture_circle_modal() {}
static void WM_gesture_straightline_modal() {}
''' + cut(TOOLS, 'enum class ToolButtons', ';\n') + cut(TOOLS, 'static ToolButtons tool_buttons(') +
                         cut(TOOLS, 'static ToolButtons window_tool_buttons(') + r'''
@interface Window : NSObject {
 @public
  GHOST_WindowIOS *window;
  Recognizer *pan_gesture_recognizer;
  BOOL touch_drag_active;
}
@end
@implementation Window
''' + optional(WINDOW, '- (bool)beganOnStrip:(UITouch *)touch') + method(WINDOW, '- (void)trackFingers:(UIEvent *)event') + r'''
@end
''' + VIEWS + r'''
int main()
{
  GHOST_WindowIOS ghost = {view_in(nil)};
  UIView *strip = view_in(ghost.canvas), *row = view_in(strip), *button = view_in(row);
  objc_setAssociatedObject(ghost.canvas, &strip_key, strip, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
  Window *win = [[Window alloc] init];
  win->window = &ghost;
  win->pan_gesture_recognizer = [[Recognizer alloc] init];
  wmOperatorType type = {"VIEW3D_OT_interactive_add", nullptr};
  wmOperator op = {&type, nullptr};
  wmEventHandler_Op handler;
  handler.type = WM_HANDLER_TYPE_OP;
  handler.op = &op;
  WindowRuntime runtime;
  runtime.modalhandlers.push_back(handler);
  wmWindow wm = {&runtime};

  /* A button, the row around it, and a mouse on the button. */
  for (UITouch *touch : {touch_on(button), touch_on(row), touch_on(strip), touch_on(button, UITouchTypePencil),
                         touch_on(button, UITouchTypeIndirectPointer)})
  {
    UIEvent *event = event_of(@[ touch ]);
    [win trackFingers:event];
    CHECK(window_tool_buttons(&wm) == ToolButtons::Cancel);
    CHECK(GHOST_IOSFinger_downCount() == 0);
    /* The strip changes under the finger: the touch stays the strip's. */
    button->parent = nil;
    touch->phase = UITouchPhaseMoved;
    [win trackFingers:event];
    CHECK(window_tool_buttons(&wm) == ToolButtons::Cancel);
    button->parent = row;
    touch->phase = UITouchPhaseEnded;
    [win trackFingers:event];
  }

  UITouch *in_view = touch_on(ghost.canvas);
  [win trackFingers:event_of(@[ in_view ])];
  CHECK(window_tool_buttons(&wm) == ToolButtons::None);
  CHECK(GHOST_IOSFinger_downCount() == 1);

  /* A second finger on the strip doesn't end a drag; one in the view does. */
  GHOST_IOSFinger_setClaimed(true);
  win->touch_drag_active = YES;
  in_view->phase = UITouchPhaseStationary;
  UITouch *on_strip = touch_on(button);
  [win trackFingers:event_of(@[ in_view, on_strip ])];
  CHECK(g_finger_claimed && GHOST_IOSFinger_downCount() == 1);
  on_strip->phase = UITouchPhaseEnded;
  [win trackFingers:event_of(@[ in_view, on_strip ])];
  [win trackFingers:event_of(@[ in_view, touch_on(ghost.canvas) ])];
  CHECK(!g_finger_claimed);
  return 0;
}
''')

    def test_a_finger_holding_a_key_is_no_finger_on_blender(self):
        self.run_program(PRELUDE + finger_counters() + r'''
static bool GHOST_IOSFileScreen_containsView(id, UIView *) { return false; }
static bool GHOST_IOSStrip_containsView(UIView *, UIView *) { return false; }
@interface Window : NSObject {
 @public
  GHOST_WindowIOS *window;
  Recognizer *pan_gesture_recognizer;
  BOOL touch_drag_active;
}
@end
@implementation Window
''' + optional(WINDOW, '- (bool)beganOnStrip:(UITouch *)touch') + method(WINDOW, '- (void)trackFingers:(UIEvent *)event') + r'''
@end
''' + VIEWS + r'''
int main()
{
  GHOST_WindowIOS ghost = {view_in(nil)};
  Window *win = [[Window alloc] init];
  win->window = &ghost;
  win->pan_gesture_recognizer = [[Recognizer alloc] init];
  modifier_belt = view_in(ghost.canvas);
  UIView *key = view_in(modifier_belt);
  UITouch *holding = touch_on(key);
  [win trackFingers:event_of(@[ holding ])];
  CHECK(GHOST_IOSFinger_downCount() == 0 && g_touch_count == 0);
  /* A finger on the number pad is none either. */
  number_pad = view_in(ghost.canvas);
  UITouch *typing = touch_on(view_in(number_pad));
  [win trackFingers:event_of(@[ typing ])];
  CHECK(GHOST_IOSFinger_downCount() == 0 && g_touch_count == 0);
  /* The other finger draws: it is the only finger, its drag goes on. */
  holding->phase = UITouchPhaseStationary;
  UITouch *drawing = touch_on(ghost.canvas);
  [win trackFingers:event_of(@[ holding, drawing ])];
  CHECK(GHOST_IOSFinger_downCount() == 1 && g_touch_count == 1);
  return 0;
}
''')

    def test_blender_does_not_get_a_touch_on_the_strip(self):
        self.run_program(PRELUDE + cut(STRIP, 'bool GHOST_IOSStrip_containsView(') + finger_counters() + r'''
static bool GHOST_IOSFileScreen_containsView(id, UIView *) { return false; }
static bool GHOST_IOSFileAccess_containsView(id, UIView *) { return false; }
enum class GHOST_IOSPointerSource { Hardware };
struct Pointer {
  int moves = 0, presses = 0;
  bool touchMode() { return true; }
  bool usesRelativeMouse() { return false; }
  bool wantsPointerLock() { return false; }
  void moveAbsolute(double, double, GHOST_IOSPointerSource) { moves++; }
  void hardwareButtons(unsigned int buttons) { presses += buttons != 0; }
};
struct Contact { int began = 0; void touchBegan(double, double) { began++; } };
@interface Button : NSObject
- (BOOL)isPressed;
@end
@interface MouseInput : NSObject
- (Button *)leftButton;
- (Button *)rightButton;
- (Button *)middleButton;
@end
@interface GCMouse : NSObject
+ (NSArray<GCMouse *> *)mice;
- (MouseInput *)mouseInput;
@end
@implementation GCMouse
+ (NSArray<GCMouse *> *)mice { return @[]; }
- (MouseInput *)mouseInput { return nil; }
@end
@interface Controller : NSObject
- (id)presentedViewController;
@end
@implementation Controller
- (id)presentedViewController { return nil; }
@end

@interface Base : NSObject
- (void)sendEvent:(UIEvent *)event;
- (void)touchesBegan:(NSSet *)touches withEvent:(UIEvent *)event;
@end
@implementation Base
- (void)sendEvent:(UIEvent *)event {}
- (void)touchesBegan:(NSSet *)touches withEvent:(UIEvent *)event {}
@end
@interface Window : Base {
 @public
  GHOST_WindowIOS *window;
  Pointer *virtual_pointer;
  Contact pencil_contact;
  bool onscreen_keyboard_active;
  id close_window_button, file_access_controls, modifier_belt;
  UIGestureRecognizer *double_tap_drag_gesture_recognizer, *triple_tap_gesture_recognizer;
}
- (Controller *)rootViewController;
- (void)trackFingers:(UIEvent *)event;
- (bool)beganOnStrip:(UITouch *)touch;
- (void)updateTabletDataFromTouch:(UITouch *)touch;
- (CGPoint)scaledPencilPoint:(UITouch *)touch;
@end
@implementation Window
- (Controller *)rootViewController { return [[Controller alloc] init]; }
- (void)updateTabletDataFromTouch:(UITouch *)touch {}
- (CGPoint)scaledPencilPoint:(UITouch *)touch { return CGPointZero; }
''' + counters_for_events() + method(WINDOW, '- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gestureRecognizer\n       shouldReceiveTouch:') +
                         method(WINDOW, '- (void)sendEvent:(UIEvent *)event') +
                         method(WINDOW, '- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event') + r'''
@end
''' + VIEWS + r'''
int main()
{
  GHOST_WindowIOS ghost = {view_in(nil)};
  UIView *strip = view_in(ghost.canvas), *row = view_in(strip), *button = view_in(row);
  objc_setAssociatedObject(ghost.canvas, &strip_key, strip, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
  Pointer pointer;
  Window *win = [[Window alloc] init];
  win->window = &ghost;
  win->virtual_pointer = &pointer;

  for (UIView *view : {button, row, strip}) {
    for (const UITouchType type : {UITouchTypeDirect, UITouchTypePencil, UITouchTypeIndirectPointer}) {
      UITouch *touch = touch_on(view, type);
      CHECK(![win gestureRecognizer:nil shouldReceiveTouch:touch]);
      [win sendEvent:event_of(@[ touch ])];
      [win touchesBegan:[NSSet setWithObject:touch] withEvent:nil];
      touch->phase = UITouchPhaseEnded;
      [win sendEvent:event_of(@[ touch ])];
    }
  }
  CHECK(pointer.moves == 0 && pointer.presses == 0 && win->pencil_contact.began == 0);

  /* The same in the view still arrives. */
  UITouch *mouse = touch_on(ghost.canvas, UITouchTypeIndirectPointer);
  CHECK([win gestureRecognizer:nil shouldReceiveTouch:mouse]);
  [win sendEvent:event_of(@[ mouse ])];
  [win touchesBegan:[NSSet setWithObject:touch_on(ghost.canvas, UITouchTypePencil)] withEvent:nil];
  CHECK(pointer.moves == 1 && pointer.presses == 1 && win->pencil_contact.began == 1);
  return 0;
}
''')

    def test_the_gaps_between_rows_are_the_strip_and_beside_them_is_not(self):
        self.run_program(PRELUDE + r'''
@interface Strip : UIView
@end
@implementation Strip
''' + cut(STRIP, '- (BOOL)pointInside:') + r'''
@end
''' + VIEWS + r'''
int main()
{
  Strip *strip = [[Strip alloc] init];
  /* A narrow row of buttons over a wide message, with a hidden row between them. */
  UIView *tools = view_in(strip, CGRectMake(50, 0, 200, 50));
  UIView *job = view_in(strip, CGRectMake(0, 50, 300, 0));
  job->hidden = YES;
  UIView *message = view_in(strip, CGRectMake(0, 56, 300, 30));
  strip->rows = [NSMutableArray arrayWithArray:@[ tools, job, message ]];
  CHECK([strip pointInside:CGPointMake(150, 25) withEvent:nil]);
  CHECK([strip pointInside:CGPointMake(10, 70) withEvent:nil]);
  CHECK([strip pointInside:CGPointMake(150, 53) withEvent:nil]);
  CHECK(![strip pointInside:CGPointMake(10, 25) withEvent:nil]);
  CHECK(![strip pointInside:CGPointMake(150, 90) withEvent:nil]);
  return 0;
}
''')


def finger_counters():
    text = WINDOW.read_text(encoding='utf-8')
    begin = text.index('static uint64_t g_finger_down_count')
    return text[begin:text.index('\n}\n', text.index('void GHOST_IOSFinger_setClaimed')) + 3]


def counters_for_events():
    """`sendEvent:` calls these two; here only which touches began on the strip matters."""
    text = WINDOW.read_text(encoding='utf-8')
    helper = optional(WINDOW, '- (bool)beganOnStrip:(UITouch *)touch')
    track = '- (void)trackFingers:(UIEvent *)event\n{\n'
    if not helper:
        return track + '}\n'
    return helper + track + '  for (UITouch *touch in event.allTouches) {\n    [self beganOnStrip:touch];\n  }\n}\n'


if __name__ == '__main__':
    unittest.main()
