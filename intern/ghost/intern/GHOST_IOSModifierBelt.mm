/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 * The Keys button in the corner of the 3D view and its panel of six keys, see
 * `GHOST_IOSModifierBelt.hh`.
 *
 * Each of Shift, Control and Option can be held like a hardware key, tapped to apply to the next
 * click, or double tapped to stay on. The key logic lives in #GHOST_IOSModifierLatch; this file is
 * only the view. Cancel and Done press and release like their hardware keys, Undo acts once.
 */

#import <GameController/GameController.h>
#import <UIKit/UIKit.h>
#import <os/log.h>

#import <objc/runtime.h>

#include "GHOST_IOSColors.hh"
#include "GHOST_IOSModifierBelt.hh"
#include "GHOST_WindowIOS.hh"

#include <cstdlib>
#include <initializer_list>
#include <cstring>

static NSString *const GHOST_IOSKeysPanelOpen = @"GHOST_IOSKeysPanelOpen";

/* Sizes in points. */
static constexpr CGFloat button_width = 72.0f;
static constexpr CGFloat button_height = 68.0f;
static constexpr CGFloat key_width = 108.0f;
static constexpr CGFloat key_height = 60.0f;
static constexpr CGFloat key_gap = 6.0f;
static constexpr CGFloat panel_padding = 6.0f;
/** Both lines of a key start this far from its edge. */
static constexpr CGFloat key_text_inset = 9.0f;
static constexpr CGFloat panel_width = 3.0f * key_width + 2.0f * key_gap + 2.0f * panel_padding;
static constexpr CGFloat panel_height = 2.0f * key_height + key_gap + 2.0f * panel_padding;
static constexpr CGFloat edge_inset = 8.0f;
static constexpr CGFloat panel_button_gap = 6.0f;
/** Opacity while the app's finger cursor is over them. */
static constexpr CGFloat cursor_over_alpha = 0.3f;

/** Which view is the keys of a canvas. */
static char keys_key;

struct GHOST_IOSModifierKeyInfo {
  GHOST_IOSModifier modifier;
  int slot;
  NSString *caption;
  NSString *title;
  NSString *identifier;
};

static const GHOST_IOSModifierKeyInfo GHOST_IOS_MODIFIER_KEYS[] = {
    {GHOST_IOSModifier::Shift, GHOST_IOS_KEYS_SHIFT, @"\u21E7 Shift", @"Shift",
     @"blender_modifier_shift"},
    {GHOST_IOSModifier::Control, GHOST_IOS_KEYS_CONTROL, @"\u2303 Control", @"Control",
     @"blender_modifier_control"},
    {GHOST_IOSModifier::Alt, GHOST_IOS_KEYS_OPTION, @"\u2325 Option", @"Option",
     @"blender_modifier_alt"},
};

struct GHOST_IOSBeltActionKeyInfo {
  GHOST_IOSBeltKey key;
  bool is_undo;
  int slot;
  NSString *caption;
  NSString *title;
  NSString *identifier;
  NSString *hint;
};

static const GHOST_IOSBeltActionKeyInfo GHOST_IOS_ACTION_KEYS[] = {
    {GHOST_IOSBeltKey::Escape, true, GHOST_IOS_KEYS_UNDO, @"\u2318 Z", @"Undo",
     @"blender_key_undo", @"Undoes the last step"},
    {GHOST_IOSBeltKey::Escape, false, GHOST_IOS_KEYS_CANCEL, @"\u238B Esc", @"Cancel",
     @"blender_key_escape", @"Cancels the current tool"},
    {GHOST_IOSBeltKey::Return, false, GHOST_IOS_KEYS_DONE, @"\u21A9 Return", @"Done",
     @"blender_key_return", @"Confirms the current tool"},
};

static os_log_t GHOST_IOSModifierBeltLog()
{
  static os_log_t log = os_log_create("org.blender.ios", "modifier-belt");
  return log;
}

static NSString *GHOST_IOSModifierModeName(const GHOST_IOSModifierMode mode)
{
  switch (mode) {
    case GHOST_IOSModifierMode::Held:
      return @"held";
    case GHOST_IOSModifierMode::Latched:
      return @"latched";
    case GHOST_IOSModifierMode::Locked:
      return @"locked";
    case GHOST_IOSModifierMode::Off:
      break;
  }
  return @"off";
}

static UIImage *GHOST_IOSModifierSymbol(NSString *name, const CGFloat size)
{
  UIImageSymbolConfiguration *config = [UIImageSymbolConfiguration
      configurationWithPointSize:size
                          weight:UIImageSymbolWeightSemibold];
  return [UIImage systemImageNamed:name withConfiguration:config];
}

/* -------------------------------------------------------------------- */
/** \name Key
 * \{ */

@interface GHOSTIOSModifierKeyView : UIView {
  GHOST_IOSModifier modifier_;
  /** Undo, Esc and Return send key events instead of going through the latch. */
  bool is_action_;
  bool is_undo_;
  bool undo_with_control_;
  bool enabled_;
  /** #setName: has run, and whether it gave a name for what the key does. */
  bool named_;
  bool has_name_;
  GHOST_IOSBeltKey action_;
  GHOST_IOSModifierMode mode_;
  int slot_;
  NSString *caption_;
  NSString *title_;
  id<GHOSTIOSModifierBeltDelegate> delegate_;
  UILabel *label_;
  UILabel *caption_label_;
  /** Not retained: only compared against the touches UIKit delivers. */
  UITouch *tracked_touch_;
}
- (instancetype)initWithKey:(const GHOST_IOSModifierKeyInfo &)info
                   delegate:(id<GHOSTIOSModifierBeltDelegate>)delegate;
- (instancetype)initWithActionKey:(const GHOST_IOSBeltActionKeyInfo &)info
                         delegate:(id<GHOSTIOSModifierBeltDelegate>)delegate;
- (void)cancelTracking;
/** Stop sending events; the window is going away. */
- (void)detach;
- (void)setMode:(GHOST_IOSModifierMode)mode;
/** What the key does now, or null to show only its name. */
- (void)setName:(const char *)name;
- (void)setEnabled:(bool)enabled withControl:(bool)with_control;
- (GHOST_IOSModifier)modifier;
- (int)slot;
@end

@implementation GHOSTIOSModifierKeyView

- (instancetype)initWithKey:(const GHOST_IOSModifierKeyInfo &)info
                   delegate:(id<GHOSTIOSModifierBeltDelegate>)delegate
{
  self = [self initWithCaption:info.caption
                         title:info.title
                    identifier:info.identifier
                          hint:@"Hold, tap for the next touch, or double tap to keep on"
                      delegate:delegate];
  if (self != nil) {
    modifier_ = info.modifier;
    slot_ = info.slot;
  }
  return self;
}

- (instancetype)initWithActionKey:(const GHOST_IOSBeltActionKeyInfo &)info
                         delegate:(id<GHOSTIOSModifierBeltDelegate>)delegate
{
  self = [self initWithCaption:info.caption
                         title:info.title
                    identifier:info.identifier
                          hint:info.hint
                      delegate:delegate];
  if (self != nil) {
    is_action_ = true;
    is_undo_ = info.is_undo;
    action_ = info.key;
    slot_ = info.slot;
  }
  return self;
}

- (instancetype)initWithCaption:(NSString *)caption
                          title:(NSString *)title
                     identifier:(NSString *)identifier
                           hint:(NSString *)hint
                       delegate:(id<GHOSTIOSModifierBeltDelegate>)delegate
{
  self = [super initWithFrame:CGRectMake(0.0f, 0.0f, key_width, key_height)];
  if (self == nil) {
    return nil;
  }
  modifier_ = GHOST_IOSModifier::Shift;
  is_action_ = false;
  is_undo_ = false;
  undo_with_control_ = false;
  enabled_ = true;
  named_ = false;
  has_name_ = false;
  action_ = GHOST_IOSBeltKey::Escape;
  mode_ = GHOST_IOSModifierMode::Off;
  slot_ = 0;
  caption_ = [caption copy];
  title_ = [title copy];
  delegate_ = delegate;
  tracked_touch_ = nil;

  self.layer.cornerRadius = 10.0f;
  self.layer.cornerCurve = kCACornerCurveContinuous;
  self.layer.borderColor = ghost_ios_colors::color(ghost_ios_colors::ACTIVE_OUTLINE).CGColor;
  self.isAccessibilityElement = YES;
  self.accessibilityTraits = UIAccessibilityTraitButton;
  self.accessibilityIdentifier = identifier;
  self.accessibilityHint = hint;

  label_ = [[UILabel alloc] init];
  label_.textAlignment = NSTextAlignmentLeft;
  label_.numberOfLines = 2;
  label_.adjustsFontSizeToFitWidth = YES;
  label_.minimumScaleFactor = 0.7f;

  caption_label_ = [[UILabel alloc] init];
  caption_label_.textAlignment = NSTextAlignmentLeft;
  caption_label_.font = [UIFont systemFontOfSize:11.0f];

  [self addSubview:label_];
  [self addSubview:caption_label_];
  [self setName:nullptr];
  [self setMode:GHOST_IOSModifierMode::Off];
  return self;
}

- (void)dealloc
{
  [caption_ release];
  [title_ release];
  [label_ release];
  [caption_label_ release];
  [super dealloc];
}

- (int)slot
{
  return slot_;
}

- (void)setName:(const char *)name
{
  NSString *does = name ? [NSString stringWithUTF8String:name] : nil;
  NSString *text = does ?: title_;
  /* This runs in each pass of the main loop, only a change lays the key out again. */
  if (named_ && has_name_ == (does != nil) && [label_.text isEqualToString:text]) {
    return;
  }
  named_ = true;
  has_name_ = does != nil;
  label_.text = text;
  /* Without a name for what it does, the name of the key, larger. The keys never move. */
  label_.font = [UIFont systemFontOfSize:does ? 14.0f : 18.0f weight:UIFontWeightSemibold];
  self.accessibilityLabel = does ? [NSString stringWithFormat:@"%@, %@", does, title_] : title_;
  [self updateCaption];
  [self setNeedsLayout];
}

- (void)updateCaption
{
  if (mode_ == GHOST_IOSModifierMode::Locked) {
    caption_label_.text = [NSString stringWithFormat:@"%@ \u00B7 on", title_];
  }
  else {
    caption_label_.text = caption_;
  }
}

- (void)layoutSubviews
{
  [super layoutSubviews];
  const CGFloat width = CGRectGetWidth(self.bounds) - 2.0f * key_text_inset;
  const CGFloat label_height = MIN(
      [label_ sizeThatFits:CGSizeMake(width, CGFLOAT_MAX)].height, 36.0f);
  const CGFloat top = (CGRectGetHeight(self.bounds) - label_height - 16.0f) * 0.5f;
  label_.frame = CGRectMake(key_text_inset, top, width, label_height);
  caption_label_.frame = CGRectMake(key_text_inset, top + label_height + 2.0f, width, 14.0f);
}

- (void)setEnabled:(bool)enabled withControl:(bool)with_control
{
  undo_with_control_ = with_control;
  if (enabled_ == enabled) {
    return;
  }
  enabled_ = enabled;
  self.alpha = enabled ? 1.0f : 0.35f;
  self.accessibilityTraits = enabled ? UIAccessibilityTraitButton :
                                       (UIAccessibilityTraitButton |
                                        UIAccessibilityTraitNotEnabled);
}

- (GHOST_IOSModifier)modifier
{
  return modifier_;
}

- (void)setMode:(GHOST_IOSModifierMode)mode
{
  mode_ = mode;
  self.layer.borderWidth = mode == GHOST_IOSModifierMode::Latched ? 2.0f : 0.0f;
  const bool on = mode == GHOST_IOSModifierMode::Held || mode == GHOST_IOSModifierMode::Locked;
  using namespace ghost_ios_colors;
  self.backgroundColor = color(on ? ACTIVE : SURFACE);
  label_.textColor = color(on ? TEXT_ACTIVE : TEXT);
  caption_label_.textColor = color(on ? TEXT_ACTIVE : TEXT_SECONDARY);
  self.accessibilityValue = GHOST_IOSModifierModeName(mode);
  [self updateCaption];
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
  (void)event;
  if (tracked_touch_ != nil || !enabled_) {
    return;
  }
  tracked_touch_ = touches.anyObject;
  if (is_undo_) {
    [self setMode:GHOST_IOSModifierMode::Held];
    [delegate_ modifierBeltUndoWithControl:undo_with_control_];
    return;
  }
  if (is_action_) {
    [self setMode:GHOST_IOSModifierMode::Held];
    [delegate_ modifierBeltActionKey:action_ down:YES];
    return;
  }
  [delegate_ modifierBeltKey:modifier_ down:YES timestamp:tracked_touch_.timestamp];
}

/** Release an action key whose touch ended or was cancelled. */
- (void)releaseActionKey
{
  [self setMode:GHOST_IOSModifierMode::Off];
  if (!is_undo_) {
    [delegate_ modifierBeltActionKey:action_ down:NO];
  }
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
  (void)event;
  if (tracked_touch_ == nil || ![touches containsObject:tracked_touch_]) {
    return;
  }
  const NSTimeInterval timestamp = tracked_touch_.timestamp;
  tracked_touch_ = nil;
  if (is_action_) {
    [self releaseActionKey];
    return;
  }
  [delegate_ modifierBeltKey:modifier_ down:NO timestamp:timestamp];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
  (void)event;
  if (tracked_touch_ == nil || ![touches containsObject:tracked_touch_]) {
    return;
  }
  [self cancelTracking];
}

- (void)cancelTracking
{
  if (tracked_touch_ == nil) {
    return;
  }
  tracked_touch_ = nil;
  if (is_action_) {
    /* Blender already has the press, so the key must come back up. */
    [self releaseActionKey];
    return;
  }
  [delegate_ modifierBeltKeyCancelled:modifier_];
}

- (void)detach
{
  tracked_touch_ = nil;
  delegate_ = nil;
}

- (BOOL)accessibilityActivate
{
  if (!enabled_) {
    return NO;
  }
  if (is_undo_) {
    [delegate_ modifierBeltUndoWithControl:undo_with_control_];
    return YES;
  }
  if (is_action_) {
    [delegate_ modifierBeltActionKey:action_ down:YES];
    [delegate_ modifierBeltActionKey:action_ down:NO];
    return YES;
  }
  /* VoiceOver activation is a tap: apply the key to the next click. */
  const NSTimeInterval now = NSProcessInfo.processInfo.systemUptime;
  [delegate_ modifierBeltKey:modifier_ down:YES timestamp:now];
  [delegate_ modifierBeltKey:modifier_ down:NO timestamp:now];
  return YES;
}

@end

/** \} */

/* -------------------------------------------------------------------- */
/** \name Button and Panel
 * \{ */

@interface GHOSTIOSModifierBeltView : UIView {
  id<GHOSTIOSModifierBeltDelegate> delegate_;
  UIView *button_;
  UIImageView *button_icon_;
  UILabel *button_label_;
  UIView *panel_;
  /** The three modifier keys. */
  NSArray<GHOSTIOSModifierKeyView *> *keys_;
  /** #keys_ followed by Undo, Cancel and Done, row by row. */
  NSArray<GHOSTIOSModifierKeyView *> *all_keys_;
  UITapGestureRecognizer *tap_;
  id keyboard_connect_observer_;
  id keyboard_disconnect_observer_;
  id resign_observer_;
  unsigned long long context_;
  CGPoint corner_;
  CGFloat width_;
  BOOL on_left_;
  BOOL placed_;
  BOOL keyboard_;
  BOOL expanded_;
  BOOL cursor_over_;
}
- (instancetype)initWithInputView:(UIView *)input_view
                         delegate:(id<GHOSTIOSModifierBeltDelegate>)delegate;
- (void)teardown;
- (GHOST_IOSKeysShown)show:(const GHOST_IOSKeysState &)state;
- (void)setModes:(const GHOST_IOSModifierMode *)modes;
- (void)setCursor:(CGPoint)point visible:(bool)visible;
@end

@implementation GHOSTIOSModifierBeltView

- (instancetype)initWithInputView:(UIView *)input_view
                         delegate:(id<GHOSTIOSModifierBeltDelegate>)delegate
{
  self = [super initWithFrame:CGRectZero];
  if (self == nil) {
    return nil;
  }
  delegate_ = delegate;
  expanded_ = [NSUserDefaults.standardUserDefaults boolForKey:GHOST_IOSKeysPanelOpen];
  cursor_over_ = NO;
  placed_ = NO;
  keyboard_ = NO;
  context_ = 0;
  width_ = button_width;

  self.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
  self.accessibilityIdentifier = @"blender_modifier_belt";
  self.hidden = YES;

  UIColor *const background = ghost_ios_colors::color(ghost_ios_colors::BACKGROUND);
  button_ = [[UIView alloc] init];
  button_.layer.cornerRadius = 14.0f;
  button_.layer.cornerCurve = kCACornerCurveContinuous;
  button_.layer.borderWidth = 4.0f;
  button_.layer.borderColor = background.CGColor;
  button_.isAccessibilityElement = YES;
  button_.accessibilityTraits = UIAccessibilityTraitButton;
  button_.accessibilityLabel = @"Keys";
  button_.accessibilityHint = @"Shows Shift, Control, Option, Undo, Cancel and Done";
  button_.accessibilityIdentifier = @"blender_keys_button";
  button_icon_ = [[UIImageView alloc] initWithImage:GHOST_IOSModifierSymbol(@"command", 20.0f)];
  button_icon_.contentMode = UIViewContentModeCenter;
  button_label_ = [[UILabel alloc] init];
  button_label_.text = @"Keys";
  button_label_.font = [UIFont systemFontOfSize:11.0f weight:UIFontWeightSemibold];
  button_label_.textAlignment = NSTextAlignmentCenter;
  [button_ addSubview:button_icon_];
  [button_ addSubview:button_label_];
  [self addSubview:button_];

  panel_ = [[UIView alloc] init];
  panel_.backgroundColor = background;
  panel_.layer.cornerRadius = 14.0f;
  panel_.layer.cornerCurve = kCACornerCurveContinuous;
  [self addSubview:panel_];

  NSMutableArray<GHOSTIOSModifierKeyView *> *keys = [NSMutableArray array];
  for (const GHOST_IOSModifierKeyInfo &info : GHOST_IOS_MODIFIER_KEYS) {
    [keys addObject:[[[GHOSTIOSModifierKeyView alloc] initWithKey:info
                                                         delegate:delegate] autorelease]];
  }
  keys_ = [keys copy];
  for (const GHOST_IOSBeltActionKeyInfo &info : GHOST_IOS_ACTION_KEYS) {
    [keys addObject:[[[GHOSTIOSModifierKeyView alloc] initWithActionKey:info
                                                               delegate:delegate] autorelease]];
  }
  all_keys_ = [keys copy];
  for (GHOSTIOSModifierKeyView *key in all_keys_) {
    const int slot = key.slot;
    key.frame = CGRectMake(panel_padding + (slot % 3) * (key_width + key_gap),
                           panel_padding + (slot / 3) * (key_height + key_gap),
                           key_width,
                           key_height);
    [panel_ addSubview:key];
  }

  tap_ = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(handleTap:)];
  [button_ addGestureRecognizer:tap_];

  [input_view addSubview:self];
  objc_setAssociatedObject(input_view, &keys_key, self, OBJC_ASSOCIATION_ASSIGN);
  [self updateButton];

  NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
  GHOSTIOSModifierBeltView *belt = self;
  void (^keyboard_changed)(NSNotification *) = ^(NSNotification *) {
    [belt updateKeyboardVisibility];
  };
  keyboard_connect_observer_ = [[center addObserverForName:GCKeyboardDidConnectNotification
                                                    object:nil
                                                     queue:NSOperationQueue.mainQueue
                                                usingBlock:keyboard_changed] retain];
  keyboard_disconnect_observer_ = [[center addObserverForName:GCKeyboardDidDisconnectNotification
                                                       object:nil
                                                        queue:NSOperationQueue.mainQueue
                                                   usingBlock:keyboard_changed] retain];
  resign_observer_ = [[center addObserverForName:UIApplicationWillResignActiveNotification
                                          object:nil
                                           queue:NSOperationQueue.mainQueue
                                      usingBlock:^(NSNotification *) {
                                        [belt releaseKeys];
                                      }] retain];
  [self updateKeyboardVisibility];
  return self;
}

- (void)teardown
{
  NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
  /* A key's touch can end after the window closed. */
  for (GHOSTIOSModifierKeyView *key in all_keys_) {
    [key detach];
  }
  for (id *observer : {&keyboard_connect_observer_, &keyboard_disconnect_observer_,
                       &resign_observer_})
  {
    if (*observer != nil) {
      [center removeObserver:*observer];
      [*observer release];
      *observer = nil;
    }
  }
  [button_ removeGestureRecognizer:tap_];
  if (self.superview != nil) {
    objc_setAssociatedObject(self.superview, &keys_key, nil, OBJC_ASSOCIATION_ASSIGN);
  }
  delegate_ = nil;
  [self removeFromSuperview];
}

- (void)dealloc
{
  [button_ release];
  [button_icon_ release];
  [button_label_ release];
  [panel_ release];
  [keys_ release];
  [all_keys_ release];
  [tap_ release];
  [super dealloc];
}

/** A finger still on a key must not stay held, nor must a tapped or locked key stay on. */
- (void)releaseKeys
{
  for (GHOSTIOSModifierKeyView *key in all_keys_) {
    [key cancelTracking];
  }
  [delegate_ modifierBeltDidHide];
}

/** Only the button and the panel take touches, the space between them is the view. */
- (BOOL)pointInside:(CGPoint)point withEvent:(UIEvent *)event
{
  (void)event;
  return CGRectContainsPoint(button_.frame, point) ||
         (!panel_.hidden && CGRectContainsPoint(panel_.frame, point));
}

- (void)arrange
{
  UIView *parent = self.superview;
  if (parent == nil || !placed_) {
    return;
  }
  const CGFloat button_x = on_left_ ? edge_inset : panel_width + panel_button_gap;
  const CGFloat panel_x = on_left_ ? width_ + panel_button_gap + edge_inset : 0.0f;
  const CGFloat whole_width = panel_width + panel_button_gap + width_ + edge_inset;
  const CGFloat whole_height = panel_height + edge_inset;
  CGFloat x = on_left_ ? corner_.x : corner_.x - whole_width;
  /* A narrow window of Stage Manager still shows every key. */
  x = MAX(0.0f, MIN(x, CGRectGetWidth(parent.bounds) - whole_width));
  self.frame = CGRectMake(x, corner_.y - whole_height, whole_width, whole_height);
  button_.frame = CGRectMake(button_x, whole_height - edge_inset - button_height, width_,
                             button_height);
  panel_.frame = CGRectMake(panel_x, 0.0f, panel_width, panel_height);
  button_icon_.frame = CGRectMake(0.0f, 14.0f, width_, 24.0f);
  button_label_.frame = CGRectMake(0.0f, 42.0f, width_, 14.0f);
}

- (GHOST_IOSKeysShown)show:(const GHOST_IOSKeysState &)state
{
  UIView *parent = self.superview;
  GHOST_IOSKeysShown shown;
  if (parent == nil) {
    return shown;
  }
  if (state.hidden) {
    if (placed_) {
      placed_ = NO;
      self.hidden = YES;
      [self releaseKeys];
    }
    return shown;
  }
  if (context_ != state.context) {
    if (context_ != 0) {
      [self releaseKeys];
    }
    context_ = state.context;
  }
  const CGFloat scale = parent.contentScaleFactor;
  const CGPoint corner = CGPointMake(
      state.corner_x / scale, CGRectGetHeight(parent.bounds) - state.bottom_y / scale);
  const CGFloat width = state.width > 0 ? state.width / scale : button_width;
  if (!placed_ || !CGPointEqualToPoint(corner, corner_) || width != width_ ||
      on_left_ != state.on_left)
  {
    placed_ = YES;
    corner_ = corner;
    width_ = width;
    on_left_ = state.on_left;
    [self arrange];
  }
  NSString *title = state.title ? [NSString stringWithUTF8String:state.title] : nil;
  if (title && ![title isEqualToString:button_label_.text]) {
    button_label_.text = title;
  }
  for (GHOSTIOSModifierKeyView *key in all_keys_) {
    [key setName:state.names[key.slot]];
    if (key.slot == GHOST_IOS_KEYS_UNDO) {
      [key setEnabled:state.undo_enabled withControl:state.undo_with_control];
    }
  }
  if (self.hidden != keyboard_) {
    self.hidden = keyboard_;
  }
  if (keyboard_) {
    return shown;
  }
  shown.panel = expanded_;
  shown.toolbar_reserve = int((edge_inset + button_height) * scale);
  shown.sidebar_reserve = expanded_ ? int((edge_inset + panel_height) * scale) : 0;
  return shown;
}

- (void)updateButton
{
  panel_.hidden = !expanded_;
  using namespace ghost_ios_colors;
  button_.backgroundColor = color(expanded_ ? ACTIVE : BACKGROUND);
  button_label_.textColor = color(expanded_ ? TEXT_ACTIVE : TEXT);
  button_icon_.tintColor = color(expanded_ ? TEXT_ACTIVE : TEXT);
  button_.accessibilityValue = expanded_ ? @"expanded" : @"collapsed";
}

- (void)setExpanded:(BOOL)expanded
{
  if (expanded_ == expanded) {
    return;
  }
  expanded_ = expanded;
  [NSUserDefaults.standardUserDefaults setBool:expanded forKey:GHOST_IOSKeysPanelOpen];
  if (!expanded) {
    [self releaseKeys];
  }
  [self updateButton];
}

- (void)handleTap:(UITapGestureRecognizer *)sender
{
  if (sender.state == UIGestureRecognizerStateEnded) {
    [self setExpanded:!expanded_];
  }
}

- (void)setModes:(const GHOST_IOSModifierMode *)modes
{
  for (GHOSTIOSModifierKeyView *key in keys_) {
    [key setMode:modes[int(key.modifier)]];
  }
}

- (void)setCursor:(CGPoint)point visible:(bool)visible
{
  const BOOL over = visible && !self.hidden &&
                    [self pointInside:[self convertPoint:point fromView:self.superview]
                            withEvent:nil];
  if (over == cursor_over_) {
    return;
  }
  cursor_over_ = over;
  [UIView animateWithDuration:0.15
                        delay:0.0
                      options:UIViewAnimationOptionAllowUserInteraction |
                              UIViewAnimationOptionBeginFromCurrentState
                   animations:^{
                     self.alpha = over ? cursor_over_alpha : 1.0f;
                   }
                   completion:nil];
}

- (void)updateKeyboardVisibility
{
  /* `GHOST_IOS_MODIFIER_BELT=always` keeps the keys with a keyboard attached. The Simulator
   * always reports one, so UI tests use this too. */
  const char *belt_mode = getenv("GHOST_IOS_MODIFIER_BELT");
  const bool always = belt_mode != nullptr && strcmp(belt_mode, "always") == 0;
  const BOOL hide = !always && GCKeyboard.coalescedKeyboard != nil;
  if (keyboard_ == hide) {
    return;
  }
  os_log_info(GHOST_IOSModifierBeltLog(),
              "Modifier keys %{public}s: hardware keyboard %{public}s",
              hide ? "hidden" : "shown",
              hide ? "connected" : "disconnected");
  keyboard_ = hide;
  self.hidden = hide || !placed_;
  if (hide) {
    [self releaseKeys];
  }
}

@end

/** \} */

/* -------------------------------------------------------------------- */
/** \name C API
 * \{ */

NSObject *GHOST_IOSModifierBelt_create(UIView *input_view,
                                       id<GHOSTIOSModifierBeltDelegate> delegate)
{
  if (input_view == nil) {
    return nil;
  }
  return [[GHOSTIOSModifierBeltView alloc] initWithInputView:input_view
                                                   delegate:delegate];
}

void GHOST_IOSModifierBelt_destroy(NSObject *belt)
{
  if (belt == nil) {
    return;
  }
  [(GHOSTIOSModifierBeltView *)belt teardown];
  [belt release];
}

bool GHOST_IOSModifierBelt_containsView(NSObject *belt, UIView *view)
{
  if (belt == nil || view == nil) {
    return false;
  }
  return [view isDescendantOfView:(GHOSTIOSModifierBeltView *)belt];
}

void GHOST_IOSModifierBelt_setModes(NSObject *belt,
                                    const GHOST_IOSModifierMode modes[GHOST_IOS_MODIFIER_COUNT])
{
  [(GHOSTIOSModifierBeltView *)belt setModes:modes];
}

void GHOST_IOSModifierBelt_setCursor(NSObject *belt, CGPoint point, bool visible)
{
  [(GHOSTIOSModifierBeltView *)belt setCursor:point visible:visible];
}

GHOST_IOSKeysShown GHOST_IOSKeys_update(void *ghost_window, const GHOST_IOSKeysState &state)
{
  GHOST_WindowIOS *window = static_cast<GHOST_WindowIOS *>(
      static_cast<GHOST_IWindow *>(ghost_window));
  UIView *canvas = window ? window->getView() : nil;
  GHOSTIOSModifierBeltView *belt = canvas ? objc_getAssociatedObject(canvas, &keys_key) : nil;
  return belt ? [belt show:state] : GHOST_IOSKeysShown();
}

/* Used by the menus, see `interface_dropdown_ios.cc`. */
extern "C" bool GHOST_IOS_HasHardwareKeyboard()
{
  return GCKeyboard.coalescedKeyboard != nil;
}

/** \} */
