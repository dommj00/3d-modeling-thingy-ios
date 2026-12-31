/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 * The strip of #GHOST_IOSStrip.hh.
 */

#import <GameController/GameController.h>
#import <UIKit/UIKit.h>
#include <objc/runtime.h>

#include "GHOST_IOSColors.hh"
#include "GHOST_IOSStrip.hh"
#include "GHOST_WindowIOS.hh"

/** A column of rows that takes touches on its rows and between them, not on the space beside them. */
@interface GHOSTIOSStripView : UIStackView {
 @public
  UIStackView *tool_row;
  UIButton *cancel_button;
  UIButton *done_button;
  UIView *message_row;
  UILabel *message_label;
  UIView *job_row;
  UILabel *job_label;
  UIProgressView *progress_view;
  UIButton *stop_button;
  GHOST_WindowIOS *ghost_window;
  bool stop_tapped;
}
@end

@implementation GHOSTIOSStripView

- (BOOL)pointInside:(CGPoint)point withEvent:(UIEvent *)event
{
  UIView *above = nil;
  for (UIView *row in self.arrangedSubviews) {
    if (row.hidden) {
      continue;
    }
    if ([row pointInside:[self convertPoint:point toView:row] withEvent:event]) {
      return YES;
    }
    /* The gap under the row above is the strip's too. */
    if (above) {
      const CGRect both = CGRectUnion(above.frame, row.frame);
      if (point.y >= CGRectGetMaxY(above.frame) && point.y < CGRectGetMinY(row.frame) &&
          point.x >= CGRectGetMinX(both) && point.x < CGRectGetMaxX(both))
      {
        return YES;
      }
    }
    above = row;
  }
  return NO;
}

- (void)tapCancel
{
  ghost_window->sendStripKey(false);
}

- (void)tapDone
{
  ghost_window->sendStripKey(true);
}

- (void)tapStop
{
  stop_tapped = true;
  ghost_window->noteActivity();
}

- (UIButton *)buttonWithAction:(SEL)action
{
  UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
  button.titleLabel.font = [UIFont systemFontOfSize:16.0 weight:UIFontWeightSemibold];
  [button setTitleColor:ghost_ios_colors::color(ghost_ios_colors::TEXT)
               forState:UIControlStateNormal];
  button.tintColor = ghost_ios_colors::color(ghost_ios_colors::TEXT);
  button.layer.cornerRadius = 10.0;
  [button addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
  [button.heightAnchor constraintGreaterThanOrEqualToConstant:40.0].active = YES;
  [button.widthAnchor constraintGreaterThanOrEqualToConstant:40.0].active = YES;
  return button;
}

/** A dark rounded row around the given views. */
- (UIStackView *)rowOf:(NSArray<UIView *> *)views
{
  UIStackView *row = [[[UIStackView alloc] initWithArrangedSubviews:views] autorelease];
  row.axis = UILayoutConstraintAxisHorizontal;
  row.alignment = UIStackViewAlignmentCenter;
  row.spacing = 10.0;
  row.layoutMarginsRelativeArrangement = YES;
  row.directionalLayoutMargins = NSDirectionalEdgeInsetsMake(5.0, 10.0, 5.0, 10.0);
  row.backgroundColor = ghost_ios_colors::color(ghost_ios_colors::BACKGROUND);
  row.layer.cornerRadius = 12.0;
  return row;
}

- (instancetype)initWithWindow:(GHOST_WindowIOS *)window
{
  self = [super initWithFrame:CGRectZero];
  ghost_window = window;
  self.axis = UILayoutConstraintAxisVertical;
  self.alignment = UIStackViewAlignmentCenter;
  self.spacing = 6.0;

  cancel_button = [self buttonWithAction:@selector(tapCancel)];
  cancel_button.backgroundColor = ghost_ios_colors::color(ghost_ios_colors::SURFACE);
  done_button = [self buttonWithAction:@selector(tapDone)];
  done_button.backgroundColor = ghost_ios_colors::color(ghost_ios_colors::ACTIVE);
  [done_button setTitleColor:ghost_ios_colors::color(ghost_ios_colors::TEXT_ACTIVE)
                    forState:UIControlStateNormal];
  [cancel_button.widthAnchor constraintGreaterThanOrEqualToConstant:96.0].active = YES;
  [done_button.widthAnchor constraintGreaterThanOrEqualToConstant:96.0].active = YES;
  tool_row = [self rowOf:@[ cancel_button, done_button ]];

  message_label = [[[UILabel alloc] init] autorelease];
  message_label.font = [UIFont systemFontOfSize:15.0];
  message_label.textColor = ghost_ios_colors::color(ghost_ios_colors::TEXT);
  message_label.numberOfLines = 3;
  message_row = [self rowOf:@[ message_label ]];

  job_label = [[[UILabel alloc] init] autorelease];
  job_label.font = message_label.font;
  job_label.textColor = ghost_ios_colors::color(ghost_ios_colors::TEXT);
  progress_view = [[[UIProgressView alloc]
      initWithProgressViewStyle:UIProgressViewStyleDefault] autorelease];
  progress_view.progressTintColor = ghost_ios_colors::color(ghost_ios_colors::ACTIVE);
  progress_view.trackTintColor = ghost_ios_colors::color(ghost_ios_colors::SURFACE);
  [progress_view.widthAnchor constraintEqualToConstant:120.0].active = YES;
  stop_button = [self buttonWithAction:@selector(tapStop)];
  [stop_button setImage:[UIImage systemImageNamed:@"xmark.circle.fill"]
               forState:UIControlStateNormal];
  stop_button.accessibilityLabel = @"Stop";
  job_row = [self rowOf:@[ job_label, progress_view, stop_button ]];

  [self addArrangedSubview:tool_row];
  [self addArrangedSubview:job_row];
  [self addArrangedSubview:message_row];
  return self;
}

@end

static const char strip_key = 0;

bool GHOST_IOSStrip_containsView(UIView *canvas, UIView *view)
{
  UIView *strip = canvas ? objc_getAssociatedObject(canvas, &strip_key) : nil;
  return strip != nil && view != nil && [view isDescendantOfView:strip];
}

static NSString *text_or_empty(const char *text)
{
  NSString *string = text ? [NSString stringWithUTF8String:text] : nil;
  return string ? string : @"";
}

bool GHOST_IOSStrip_update(void *ghost_window, const GHOST_IOSStripState &state)
{
  GHOST_WindowIOS *window = static_cast<GHOST_WindowIOS *>(
      static_cast<GHOST_IWindow *>(ghost_window));
  UIView *canvas = window ? window->getView() : nil;
  if (canvas == nil) {
    return false;
  }
  GHOSTIOSStripView *strip = objc_getAssociatedObject(canvas, &strip_key);
  const bool keyboard = GCKeyboard.coalescedKeyboard != nil;
  const bool cancel = state.show_cancel && !keyboard;
  const bool done = state.show_done && !keyboard;
  if (!(cancel || done || state.message || state.job)) {
    const bool stop = strip && strip->stop_tapped;
    if (strip) {
      strip->stop_tapped = false;
      strip.hidden = YES;
    }
    return stop;
  }
  if (strip == nil) {
    strip = [[GHOSTIOSStripView alloc] initWithWindow:window];
    [canvas addSubview:strip];
    /* The view keeps it, and lets it go with itself. */
    objc_setAssociatedObject(canvas, &strip_key, strip, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [strip release];
  }

  strip->tool_row.hidden = !(cancel || done);
  strip->cancel_button.hidden = !cancel;
  strip->done_button.hidden = !done;
  [strip->cancel_button setTitle:text_or_empty(state.cancel_label) forState:UIControlStateNormal];
  [strip->done_button setTitle:text_or_empty(state.done_label) forState:UIControlStateNormal];
  strip->message_row.hidden = state.message == nullptr;
  strip->message_label.text = text_or_empty(state.message);
  strip->message_row.backgroundColor = state.message_is_error ?
                                           [UIColor colorWithRed:0.45
                                                           green:0.12
                                                            blue:0.12
                                                           alpha:0.96] :
                                           ghost_ios_colors::color(ghost_ios_colors::BACKGROUND);
  strip->job_row.hidden = state.job == nullptr;
  strip->job_label.text = text_or_empty(state.job);
  strip->progress_view.progress = state.progress;
  strip->stop_button.hidden = !state.job_can_stop;
  strip.hidden = NO;

  /* Window pixels, from the bottom left, to points from the top left. */
  const CGFloat scale = canvas.contentScaleFactor;
  const CGFloat height = canvas.bounds.size.height;
  const CGFloat max_width = MAX(state.max_width / scale, 120.0);
  strip->message_label.preferredMaxLayoutWidth = max_width - 20.0;
  CGSize size = [strip systemLayoutSizeFittingSize:UILayoutFittingCompressedSize];
  size.width = MIN(size.width, max_width);
  size = [strip systemLayoutSizeFittingSize:CGSizeMake(size.width, 0.0)
              withHorizontalFittingPriority:UILayoutPriorityRequired
                    verticalFittingPriority:UILayoutPriorityFittingSizeLevel];
  const CGRect frame = CGRectMake(state.center_x / scale - size.width / 2.0,
                                  height - state.top_y / scale + 6.0,
                                  size.width,
                                  size.height);
  if (!CGRectEqualToRect(strip.frame, frame)) {
    strip.frame = frame;
  }
  [canvas bringSubviewToFront:strip];

  const bool stop = strip->stop_tapped;
  strip->stop_tapped = false;
  return stop;
}
