/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 *
 * The number pad of the iPad, and the bar above the full keyboard. Blender edits the field; the
 * pad types into it at Blender's own cursor, see `GHOST_IOSTextInput.hh`. Blender says where the
 * field and what holds it are, and the window places the pad beside them.
 */

#pragma once

#include <string>

/** A field that is being edited. Rectangles are xmin, ymin, xmax, ymax in window pixels, counted
 * from the bottom as Blender does. An empty one means there is none. */
struct GHOST_IOSFieldInfo {
  float field[4] = {};
  /** The panel, menu, dialog or bar that holds the field. */
  float holder[4] = {};
  /** The view's gizmo and buttons, which the pad keeps clear of when there is room. */
  float avoid[4] = {};
  /** The holder is a header or a bar. */
  bool bar = false;
  /** Reached with Tab: the keyboard in use stays. */
  bool from_tab = false;
  std::string name;
};

/** Before the keyboard is asked for. */
void GHOST_IOSNumberPad_begin(void *ghostwin, const GHOST_IOSFieldInfo &info);
/** Where things are now, every time the field is drawn. */
void GHOST_IOSNumberPad_moved(void *ghostwin, const GHOST_IOSFieldInfo &info);

#ifdef __OBJC__
#  import <UIKit/UIKit.h>

/**
 * Where the pad goes, in the view's points: beside what holds the field, to the left if it fits,
 * otherwise to the right, otherwise below or above all of it, otherwise below or above the field.
 * Below or above a bar. It never covers the field, and stays where it was unless it would.
 */
CGRect GHOST_IOSNumberPad_place(
    CGRect safe, CGRect field, CGRect holder, CGRect avoid, bool bar, CGRect previous);

@protocol GHOSTIOSNumberPadDelegate <NSObject>
- (void)numberPadInsert:(NSString *)text;
- (void)numberPadDelete;
- (void)numberPadDone;
- (void)numberPadUndo;
- (void)numberPadKeyboard;
@end

/** The delegate is not retained. */
@interface GHOSTIOSNumberPadView : UIView
- (instancetype)initWithDelegate:(id<GHOSTIOSNumberPadDelegate>)delegate;
/** Whether a point of the superview is on the pad, gaps included. */
- (bool)covers:(CGPoint)point;
/** A button of the on-screen pointer. \return whether it was the pad's, and not Blender's. */
- (bool)takesPointerButton:(bool)primary down:(bool)down at:(CGPoint)point;
@end

bool GHOST_IOSNumberPad_containsView(UIView *pad, UIView *view);

/** Above the full keyboard: Cancel or Undo, "123", the name and value, Done. */
@interface GHOSTIOSTextBar : UIView
@property(nonatomic, readonly) UIButton *leftButton, *padButton, *doneButton;
@property(nonatomic, readonly) UILabel *nameLabel, *valueLabel;
- (instancetype)initWithWidth:(CGFloat)width;
- (void)setNumberField:(bool)number name:(NSString *)name;
@end
#endif
