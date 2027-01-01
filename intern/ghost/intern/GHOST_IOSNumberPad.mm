/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 * Look, keys and placement, see `GHOST_IOSNumberPad.hh` and
 * `docs/ipad-ui/mockups/number-pad.html`. This file is also compiled with manual reference
 * counting, and by tests on a Mac.
 */

#include "GHOST_IOSNumberPad.hh"
#include "GHOST_IOSColors.hh"

#include <algorithm>
#include <cmath>

using ghost_ios_colors::color;

static constexpr CGFloat PAD_WIDTH = 278, PAD_HEIGHT = 256, PAD_GAP = 8;
static constexpr uint32_t DIGIT_KEY = 0x3a3d43;
static constexpr uint32_t PAD_BORDER = 0x3d4047;
static constexpr uint32_t BAR_BORDER = 0x5a5e68;
static constexpr NSTimeInterval REPEAT_DELAY = 0.5, REPEAT_INTERVAL = 0.08;

static CGFloat clamped(const CGFloat value, const CGFloat low, const CGFloat high)
{
  return std::max(low, std::min(value, high));
}

CGRect GHOST_IOSNumberPad_place(const CGRect safe,
                                const CGRect field,
                                const CGRect holder,
                                const CGRect avoid,
                                const bool bar,
                                const CGRect previous)
{
  if (!CGRectIsNull(previous) && CGRectContainsRect(safe, previous) &&
      !CGRectIntersectsRect(previous, field))
  {
    return previous;
  }
  const CGFloat max_x = CGRectGetMaxX(safe) - PAD_WIDTH;
  const CGFloat max_y = CGRectGetMaxY(safe) - PAD_HEIGHT;
  const auto pad = [](const CGFloat x, const CGFloat y) {
    return CGRectMake(std::round(x), std::round(y), PAD_WIDTH, PAD_HEIGHT);
  };
  const CGFloat centered_x = clamped(
      CGRectGetMidX(field) - PAD_WIDTH / 2, CGRectGetMinX(safe), max_x);

  if (bar) {
    const CGFloat below = CGRectGetMaxY(holder) + PAD_GAP;
    const CGFloat y = below <= max_y ? below : CGRectGetMinY(holder) - PAD_GAP - PAD_HEIGHT;
    return pad(centered_x, clamped(y, CGRectGetMinY(safe), max_y));
  }

  /* Beside the holder. */
  const CGFloat left = CGRectGetMinX(holder) - PAD_GAP - PAD_WIDTH;
  const CGFloat right = CGRectGetMaxX(holder) + PAD_GAP;
  const CGFloat beside = left >= CGRectGetMinX(safe) ? left : right;
  if ((left >= CGRectGetMinX(safe) || right <= max_x) &&
      !CGRectIntersectsRect(pad(beside, clamped(CGRectGetMinY(field), CGRectGetMinY(safe), max_y)),
                            field))
  {
    const CGFloat x = beside;
    const CGFloat level = clamped(CGRectGetMinY(field), CGRectGetMinY(safe), max_y);
    CGRect result = pad(x, level);
    if (!CGRectIsNull(avoid) && CGRectIntersectsRect(result, avoid)) {
      /* As close to the field as there is room below or above what to keep clear of. */
      const CGFloat below = CGRectGetMaxY(avoid) + PAD_GAP;
      const CGFloat above = CGRectGetMinY(avoid) - PAD_GAP - PAD_HEIGHT;
      const bool fits_below = below <= max_y, fits_above = above >= CGRectGetMinY(safe);
      if (fits_below && (!fits_above || std::fabs(below - level) <= std::fabs(above - level))) {
        result = pad(x, below);
      }
      else if (fits_above) {
        result = pad(x, above);
      }
    }
    return result;
  }

  /* Below or above all of what holds the field, so that none of it is covered. */
  const CGFloat under = CGRectGetMaxY(holder) + PAD_GAP;
  const CGFloat over = CGRectGetMinY(holder) - PAD_GAP - PAD_HEIGHT;
  if (under <= max_y && !CGRectIntersectsRect(pad(centered_x, under), field)) {
    return pad(centered_x, under);
  }
  if (over >= CGRectGetMinY(safe) && !CGRectIntersectsRect(pad(centered_x, over), field)) {
    return pad(centered_x, over);
  }

  /* Below or above the field. */
  const CGFloat below = CGRectGetMaxY(field) + PAD_GAP;
  const CGFloat above = CGRectGetMinY(field) - PAD_GAP - PAD_HEIGHT;
  if (below <= max_y) {
    return pad(centered_x, below);
  }
  if (above >= CGRectGetMinY(safe)) {
    return pad(centered_x, above);
  }
  /* A window too low for that: beside the field, on the side with more room. */
  const bool on_left = CGRectGetMinX(field) - CGRectGetMinX(safe) >=
                       CGRectGetMaxX(safe) - CGRectGetMaxX(field);
  const CGFloat x = on_left ? CGRectGetMinX(field) - PAD_GAP - PAD_WIDTH :
                              CGRectGetMaxX(field) + PAD_GAP;
  return pad(clamped(x, CGRectGetMinX(safe), max_x),
             clamped(CGRectGetMidY(field) - PAD_HEIGHT / 2, CGRectGetMinY(safe), max_y));
}

/* The icons of the mockup, in its 24 unit box, drawn 27 points large. */
static UIImage *pad_icon(const bool keyboard)
{
  UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc]
      initWithSize:CGSizeMake(27, 27)];
  UIImage *image = [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) {
    CGContextRef draw = context.CGContext;
    CGContextScaleCTM(draw, 27.0 / 24.0, 27.0 / 24.0);
    CGContextSetLineWidth(draw, 1.8);
    CGContextSetLineCap(draw, kCGLineCapRound);
    CGContextSetLineJoin(draw, kCGLineJoinRound);
    CGContextSetStrokeColorWithColor(draw, color(ghost_ios_colors::TEXT).CGColor);
    const auto move = [&](CGFloat x, CGFloat y) { CGContextMoveToPoint(draw, x, y); };
    const auto line = [&](CGFloat x, CGFloat y) { CGContextAddLineToPoint(draw, x, y); };
    if (keyboard) {
      CGContextAddRect(draw, CGRectMake(3, 6, 18, 12));
      for (const CGFloat y : {9.5, 12.5}) {
        for (const CGFloat x : {6.5, 10.0, 14.0, 17.5}) {
          move(x, y);
          line(x + 0.01, y);
        }
      }
      move(8.5, 15.5);
      line(15.5, 15.5);
    }
    else {
      move(9, 6);
      line(20, 6);
      line(20, 18);
      line(9, 18);
      line(4, 12);
      CGContextClosePath(draw);
      move(12, 9.5);
      line(17, 14.5);
      move(17, 9.5);
      line(12, 14.5);
    }
    CGContextStrokePath(draw);
  }];
  [renderer release];
  return image;
}

/** A key that gets lighter while pressed. */
@interface GHOSTIOSPadKey : UIButton
{
 @public
  uint32_t rgb_;
}
@end

@implementation GHOSTIOSPadKey
- (void)setHighlighted:(BOOL)highlighted
{
  [super setHighlighted:highlighted];
  const auto channel = [&](const int shift) {
    const CGFloat value = ((rgb_ >> shift) & 0xff) / 255.0;
    return highlighted ? value + (1.0 - value) * 0.18 : value;
  };
  self.backgroundColor = [UIColor colorWithRed:channel(16)
                                         green:channel(8)
                                          blue:channel(0)
                                         alpha:1.0];
}
@end

@implementation GHOSTIOSNumberPadView
{
  id<GHOSTIOSNumberPadDelegate> delegate_;
  UIButton *keys_[16];
  NSTimer *repeat_;
  /* The key the on-screen pointer holds down, or nil. */
  UIButton *pointer_key_;
  bool pointer_held_;
}

- (instancetype)initWithDelegate:(id<GHOSTIOSNumberPadDelegate>)delegate
{
  self = [super initWithFrame:CGRectMake(0, 0, PAD_WIDTH, PAD_HEIGHT)];
  if (self == nil) {
    return nil;
  }
  delegate_ = delegate;
  self.accessibilityIdentifier = @"blender_number_pad";
  self.backgroundColor = color(ghost_ios_colors::BACKGROUND);
  self.layer.cornerRadius = 16;
  self.layer.borderWidth = 1;
  self.layer.borderColor = color(PAD_BORDER).CGColor;
  self.layer.shadowColor = UIColor.blackColor.CGColor;
  self.layer.shadowOpacity = 0.53;
  self.layer.shadowRadius = 15;
  self.layer.shadowOffset = CGSizeMake(0, 10);

  static const struct {
    const char *name, *title, *label;
  } KEYS[16] = {
      {"1", "1", "1"},
      {"2", "2", "2"},
      {"3", "3", "3"},
      {"delete", nullptr, "Delete"},
      {"4", "4", "4"},
      {"5", "5", "5"},
      {"6", "6", "6"},
      {"done", "Done", "Done"},
      {"7", "7", "7"},
      {"8", "8", "8"},
      {"9", "9", "9"},
      {"undo", "Undo", "Undo"},
      {"minus", "\u2212", "Minus"},
      {"0", "0", "0"},
      {"point", ".", "Point"},
      {"keyboard", nullptr, "Full keyboard"},
  };
  for (int i = 0; i < 16; i++) {
    GHOSTIOSPadKey *key = [GHOSTIOSPadKey buttonWithType:UIButtonTypeCustom];
    const bool done = i == 7, action = i == 3 || i == 11 || i == 15;
    key->rgb_ = done ? ghost_ios_colors::ACTIVE : action ? ghost_ios_colors::SURFACE : DIGIT_KEY;
    key.tag = i;
    key.highlighted = NO;
    key.layer.cornerRadius = 10;
    key.accessibilityLabel = [NSString stringWithUTF8String:KEYS[i].label];
    key.accessibilityIdentifier = [NSString stringWithFormat:@"blender_pad_%s", KEYS[i].name];
    if (KEYS[i].title) {
      [key setTitle:[NSString stringWithUTF8String:KEYS[i].title] forState:UIControlStateNormal];
    }
    else {
      [key setImage:pad_icon(i == 15) forState:UIControlStateNormal];
    }
    [key setTitleColor:color(done ? ghost_ios_colors::TEXT_ACTIVE : ghost_ios_colors::TEXT)
              forState:UIControlStateNormal];
    key.titleLabel.font = [UIFont
        systemFontOfSize:done || action ? 17 : 25
                  weight:done ? UIFontWeightSemibold : UIFontWeightMedium];
    if (i == 3) {
      /* Delete acts on the press, and again while held. */
      [key addTarget:self action:@selector(deleteDown) forControlEvents:UIControlEventTouchDown];
      [key addTarget:self
                    action:@selector(deleteUp)
          forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside |
                           UIControlEventTouchCancel | UIControlEventTouchDragExit];
    }
    else {
      [key addTarget:self
                    action:@selector(keyTapped:)
          forControlEvents:UIControlEventTouchUpInside];
    }
    const CGFloat width = (PAD_WIDTH - 22 - 3 * 6) / 4;
    key.frame = CGRectMake(11 + (i % 4) * (width + 6), 11 + (i / 4) * 60, width, 54);
    [self addSubview:key];
    keys_[i] = key;
  }
  return self;
}

- (void)keyTapped:(UIButton *)key
{
  switch (key.tag) {
    case 7:
      [delegate_ numberPadDone];
      break;
    case 11:
      [delegate_ numberPadUndo];
      break;
    case 15:
      [delegate_ numberPadKeyboard];
      break;
    case 12:
      /* The key shows a minus sign, Blender reads a hyphen. */
      [delegate_ numberPadInsert:@"-"];
      break;
    default:
      [delegate_ numberPadInsert:key.currentTitle];
      break;
  }
}

- (void)deleteDown
{
  [self deleteUp];
  [delegate_ numberPadDelete];
  repeat_ = [[NSTimer scheduledTimerWithTimeInterval:REPEAT_DELAY
                                              target:self
                                            selector:@selector(deleteRepeat)
                                            userInfo:nil
                                             repeats:NO] retain];
}

- (void)deleteRepeat
{
  [repeat_ release];
  repeat_ = [[NSTimer scheduledTimerWithTimeInterval:REPEAT_INTERVAL
                                              target:self
                                            selector:@selector(deleteAgain)
                                            userInfo:nil
                                             repeats:YES] retain];
  [delegate_ numberPadDelete];
}

- (void)deleteAgain
{
  [delegate_ numberPadDelete];
}

- (void)deleteUp
{
  [repeat_ invalidate];
  [repeat_ release];
  repeat_ = nil;
}

/* A pad that goes away lets go of its key: the timer would keep it alive. */
- (void)willMoveToSuperview:(UIView *)superview
{
  if (superview == nil) {
    [self deleteUp];
  }
  [super willMoveToSuperview:superview];
}

- (bool)covers:(CGPoint)point
{
  return !self.hidden && CGRectContainsPoint(self.frame, point);
}

- (bool)takesPointerButton:(bool)primary down:(bool)down at:(CGPoint)point
{
  const bool over = [self covers:point];
  const CGPoint local = CGPointMake(point.x - self.frame.origin.x, point.y - self.frame.origin.y);
  if (down) {
    if (!over) {
      return false;
    }
    pointer_held_ = true;
    pointer_key_ = nil;
    if (primary) {
      for (UIButton *key : keys_) {
        if (CGRectContainsPoint(key.frame, local)) {
          pointer_key_ = key;
          key.highlighted = YES;
          if (key.tag == 3) {
            [self deleteDown];
          }
        }
      }
    }
    return true;
  }
  if (!pointer_held_) {
    return false;
  }
  pointer_held_ = false;
  UIButton *key = pointer_key_;
  pointer_key_ = nil;
  if (key != nil) {
    key.highlighted = NO;
    if (key.tag == 3) {
      [self deleteUp];
    }
    else if (CGRectContainsPoint(key.frame, local)) {
      [self keyTapped:key];
    }
  }
  return true;
}

/* Touches on the gaps stop here, they are not Blender's. */
- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
}
- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
}
- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
}
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
}

- (void)dealloc
{
  [self deleteUp];
  [super dealloc];
}

@end

bool GHOST_IOSNumberPad_containsView(UIView *pad, UIView *view)
{
  return pad != nil && view != nil && [view isDescendantOfView:pad];
}

static UIButton *bar_button(NSString *title, NSString *identifier, const bool done)
{
  UIButton *button = [UIButton buttonWithType:UIButtonTypeCustom];
  [button setTitle:title forState:UIControlStateNormal];
  [button setTitleColor:color(done ? ghost_ios_colors::TEXT_ACTIVE : ghost_ios_colors::TEXT)
               forState:UIControlStateNormal];
  [button setTitleColor:color(ghost_ios_colors::TEXT_SECONDARY)
               forState:UIControlStateHighlighted];
  button.titleLabel.font = [UIFont
      systemFontOfSize:17
                weight:done ? UIFontWeightSemibold : UIFontWeightRegular];
  button.backgroundColor = color(done ? ghost_ios_colors::ACTIVE : ghost_ios_colors::SURFACE);
  button.layer.cornerRadius = 11;
  button.layer.borderWidth = 1;
  button.layer.borderColor = color(BAR_BORDER).CGColor;
  button.accessibilityIdentifier = identifier;
  return button;
}

@implementation GHOSTIOSTextBar

@synthesize leftButton = _leftButton, padButton = _padButton, doneButton = _doneButton;
@synthesize nameLabel = _nameLabel, valueLabel = _valueLabel;

- (instancetype)initWithWidth:(CGFloat)width
{
  self = [super initWithFrame:CGRectMake(0, 0, width, 60)];
  if (self == nil) {
    return nil;
  }
  self.autoresizingMask = UIViewAutoresizingFlexibleWidth;
  self.backgroundColor = color(ghost_ios_colors::BACKGROUND);
  self.accessibilityIdentifier = @"blender_text_entry_toolbar";
  _leftButton = bar_button(@"Cancel", @"blender_text_entry_cancel", false);
  _padButton = bar_button(@"123", @"blender_text_entry_pad", false);
  _padButton.accessibilityLabel = @"Number pad";
  _doneButton = bar_button(@"Done", @"blender_text_entry_done", true);

  _nameLabel = [[UILabel alloc] init];
  _nameLabel.font = [UIFont systemFontOfSize:12];
  _nameLabel.textColor = color(ghost_ios_colors::TEXT_SECONDARY);
  _nameLabel.textAlignment = NSTextAlignmentCenter;
  _nameLabel.lineBreakMode = NSLineBreakByTruncatingTail;
  _nameLabel.accessibilityIdentifier = @"blender_text_entry_description";

  _valueLabel = [[UILabel alloc] init];
  _valueLabel.font = [UIFont monospacedDigitSystemFontOfSize:19 weight:UIFontWeightSemibold];
  _valueLabel.textColor = color(ghost_ios_colors::TEXT);
  _valueLabel.textAlignment = NSTextAlignmentCenter;
  _valueLabel.adjustsFontSizeToFitWidth = YES;
  _valueLabel.minimumScaleFactor = 0.65;
  /* The end of a long value is where the typing is. */
  _valueLabel.lineBreakMode = NSLineBreakByTruncatingHead;
  _valueLabel.accessibilityIdentifier = @"blender_text_entry_value";

  for (UIView *view in @[ _leftButton, _padButton, _nameLabel, _valueLabel, _doneButton ]) {
    [self addSubview:view];
  }
  return self;
}

- (void)setNumberField:(bool)number name:(NSString *)name
{
  [_leftButton setTitle:number ? @"Undo" : @"Cancel" forState:UIControlStateNormal];
  _padButton.hidden = !number;
  _nameLabel.text = name;
  [self setNeedsLayout];
}

- (void)layoutSubviews
{
  [super layoutSubviews];
  const auto width_of = [](UIButton *button) {
    return std::max<CGFloat>(64, std::ceil(button.intrinsicContentSize.width) + 36);
  };
  const CGFloat left = 14 + self.safeAreaInsets.left;
  const CGFloat right = self.bounds.size.width - 14 - self.safeAreaInsets.right;
  CGFloat x = left;
  _leftButton.frame = CGRectMake(x, 8, width_of(_leftButton), 44);
  x += _leftButton.frame.size.width + 10;
  if (!_padButton.hidden) {
    _padButton.frame = CGRectMake(x, 8, width_of(_padButton), 44);
    x += _padButton.frame.size.width + 10;
  }
  const CGFloat done_width = width_of(_doneButton);
  _doneButton.frame = CGRectMake(right - done_width, 8, done_width, 44);
  const CGFloat room = std::max<CGFloat>(0, right - done_width - 10 - x);
  _nameLabel.frame = CGRectMake(x, 10, room, 16);
  _valueLabel.frame = CGRectMake(x, 27, room, 24);
}

- (void)dealloc
{
  [_nameLabel release];
  [_valueLabel release];
  [super dealloc];
}

@end
