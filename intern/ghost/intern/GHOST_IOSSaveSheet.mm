/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 * The save sheet, see `GHOST_IOSSaveSheet.hh`. Its sizes and colors are those of the approved
 * picture, `docs/ipad-ui/mockups/save-screens.html`, one CSS pixel being one point.
 */

#include "GHOST_IOSSaveSheet.hh"

#import <UIKit/UIKit.h>
#import <objc/runtime.h>

#include <algorithm>
#include <cstdlib>
#include <unistd.h>

#import "GHOST_IOSColors.hh"
#include "GHOST_IOSPlainPath.hh"
#import "GHOST_IOSFileAccess.hh"
#import "GHOST_WindowIOS.hh"

namespace {

constexpr CGFloat SHEET_WIDTH = 600.0;
constexpr CGFloat SHEET_TOP = 170.0;
constexpr CGFloat SHEET_MARGIN = 16.0;
constexpr CGFloat BAR_HEIGHT = 64.0;
constexpr CGFloat ROW_HEIGHT = 64.0;

constexpr uint32_t OUTLINE = 0x5a5e68;
constexpr uint32_t SEPARATOR = 0x3d4047;
constexpr uint32_t ROW_CHOSEN = 0x24365e;
constexpr uint32_t WARNING = 0xb3372f;
constexpr uint32_t WARNING_OUTLINE = 0xff7a70;
constexpr uint32_t WARNING_TEXT = 0xff9a92;

NSString *text(const std::string &string)
{
  NSString *result = [NSString stringWithUTF8String:string.c_str()];
  return result ? result : @"";
}

std::string utf8(NSString *string)
{
  const char *chars = string.UTF8String;
  return chars ? chars : "";
}

bool same_folder(const std::string &a, const std::string &b)
{
  return GHOST_IOS_plainPath(a) == GHOST_IOS_plainPath(b);
}

using ghost_ios_colors::color;

UILabel *label(const std::string &string, CGFloat size, uint32_t rgb, UIFontWeight weight)
{
  UILabel *view = [[[UILabel alloc] init] autorelease];
  view.text = text(string);
  view.font = [UIFont systemFontOfSize:size weight:weight];
  view.textColor = color(rgb);
  view.translatesAutoresizingMaskIntoConstraints = NO;
  return view;
}

UIImageView *symbol(NSString *name, uint32_t rgb)
{
  UIImageSymbolConfiguration *configuration = [UIImageSymbolConfiguration
      configurationWithPointSize:18.0
                          weight:UIImageSymbolWeightRegular];
  UIImageView *view = [[[UIImageView alloc]
      initWithImage:[UIImage systemImageNamed:name withConfiguration:configuration]] autorelease];
  view.tintColor = color(rgb);
  view.contentMode = UIViewContentModeCenter;
  view.translatesAutoresizingMaskIntoConstraints = NO;
  [view.widthAnchor constraintEqualToConstant:24.0].active = YES;
  return view;
}

}  // namespace

/** A row of a group, the whole of it is the button. */
@interface GHOSTIOSSaveRow : UIControl {
 @public
  std::string path;
}
@end

@implementation GHOSTIOSSaveRow
- (void)setHighlighted:(BOOL)highlighted
{
  [super setHighlighted:highlighted];
  self.alpha = highlighted && self.enabled ? 0.6 : (self.enabled ? 1.0 : 0.4);
}
@end

/* The mockup's switch, 52 x 31 with a round knob. The system's has another size and shape. */
@interface GHOSTIOSSaveSwitch : UIControl {
  UIView *knob;
}
@property(nonatomic, getter=isOn) BOOL on;
@end

@implementation GHOSTIOSSaveSwitch
- (instancetype)init
{
  self = [super initWithFrame:CGRectZero];
  if (!self) {
    return nil;
  }
  knob = [[[UIView alloc] initWithFrame:CGRectMake(2.0, 2.0, 27.0, 27.0)] autorelease];
  knob.backgroundColor = UIColor.whiteColor;
  knob.layer.cornerRadius = 13.5;
  knob.userInteractionEnabled = NO;
  [self addSubview:knob];
  self.layer.cornerRadius = 15.5;
  [self.widthAnchor constraintEqualToConstant:52.0].active = YES;
  [self.heightAnchor constraintEqualToConstant:31.0].active = YES;
  [self addTarget:self action:@selector(turn) forControlEvents:UIControlEventTouchUpInside];
  self.isAccessibilityElement = YES;
  self.accessibilityTraits = UIAccessibilityTraitButton | UIAccessibilityTraitToggleButton;
  self.on = NO;
  return self;
}
- (void)setOn:(BOOL)on
{
  _on = on;
  /* Off is not in the picture: the card's border color. */
  self.backgroundColor = color(on ? ghost_ios_colors::ACTIVE : 0x5a5e68);
  knob.frame = CGRectMake(on ? 23.0 : 2.0, 2.0, 27.0, 27.0);
  self.accessibilityValue = on ? @"1" : @"0";
}
- (void)turn
{
  [UIView animateWithDuration:0.15 animations:^{
    self.on = !self.on;
  }];
}
/* A finger gets 44 points of height. */
- (BOOL)pointInside:(CGPoint)point withEvent:(UIEvent *)event
{
  return CGRectContainsPoint(CGRectInset(self.bounds, 0.0, -6.5), point);
}
@end

@interface GHOSTIOSSaveSheetController : UIViewController <UITextFieldDelegate,
                                                           UIDocumentPickerDelegate,
                                                           UIGestureRecognizerDelegate> {
 @public
  GHOST_IOSSaveSheetState state;
  GHOST_IOSSaveResult result;
  /** A folder just picked, shown until Blender has claimed it. */
  std::string claiming;
  std::string claiming_name;
  /** Whether the name is taken in the folder, and for which path that was looked up. */
  bool exists;
  bool is_folder;
  std::string checked_path;
  std::vector<std::string> unreachable;
  /** Rows that Blender could not write to when it claimed them, and can now. */
  std::vector<std::string> writable_again;
  /** Folders being looked at: a provider that hangs is not asked again meanwhile. */
  std::vector<std::string> checking;
  CFTimeInterval checked_at;

  UIView *card;
  UIView *bar;
  UIScrollView *scroll;
  UIStackView *content;
  UIButton *cancel_button;
  UIButton *save_button;
  UIView *field;
  UITextField *name_field;
  UILabel *extension_label;
  UILabel *exists_label;
  UIStackView *folder_group;
  GHOSTIOSSaveSwitch *smaller_switch;
  CGFloat keyboard_top;
  NSUInteger generation;
}
- (void)rebuildFolders;
- (void)nameChanged;
@end

@implementation GHOSTIOSSaveSheetController

- (void)dealloc
{
  [NSNotificationCenter.defaultCenter removeObserver:self];
  [super dealloc];
}

- (UIButton *)barButton:(const std::string &)title
             identifier:(NSString *)identifier
                 action:(SEL)action
{
  UIButton *button = [UIButton buttonWithType:UIButtonTypeCustom];
  button.translatesAutoresizingMaskIntoConstraints = NO;
  [button setTitle:text(title) forState:UIControlStateNormal];
  [button setTitleColor:color(ghost_ios_colors::TEXT) forState:UIControlStateNormal];
  button.titleLabel.font = [UIFont systemFontOfSize:17.0];
  button.backgroundColor = color(ghost_ios_colors::SURFACE);
  button.layer.cornerRadius = 11.0;
  button.layer.borderWidth = 1.0;
  button.layer.borderColor = color(OUTLINE).CGColor;
  button.accessibilityIdentifier = identifier;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
  button.contentEdgeInsets = UIEdgeInsetsMake(0.0, 21.0, 0.0, 21.0);
#pragma clang diagnostic pop
  [button.heightAnchor constraintEqualToConstant:44.0].active = YES;
  [button addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
  return button;
}

/** A line of text between groups, 22 from the side. */
- (UIView *)heading:(UILabel *)view top:(CGFloat)top bottom:(CGFloat)bottom
{
  UIView *holder = [[[UIView alloc] init] autorelease];
  [holder addSubview:view];
  view.numberOfLines = 0;
  [NSLayoutConstraint activateConstraints:@[
    [view.topAnchor constraintEqualToAnchor:holder.topAnchor constant:top],
    [view.bottomAnchor constraintEqualToAnchor:holder.bottomAnchor constant:-bottom],
    [view.leadingAnchor constraintEqualToAnchor:holder.leadingAnchor constant:22.0],
    [view.trailingAnchor constraintEqualToAnchor:holder.trailingAnchor constant:-22.0],
  ]];
  return holder;
}

/** A view 16 from the sides. */
- (UIView *)inset:(UIView *)view
{
  UIView *holder = [[[UIView alloc] init] autorelease];
  [holder addSubview:view];
  view.translatesAutoresizingMaskIntoConstraints = NO;
  [NSLayoutConstraint activateConstraints:@[
    [view.topAnchor constraintEqualToAnchor:holder.topAnchor],
    [view.bottomAnchor constraintEqualToAnchor:holder.bottomAnchor],
    [view.leadingAnchor constraintEqualToAnchor:holder.leadingAnchor constant:16.0],
    [view.trailingAnchor constraintEqualToAnchor:holder.trailingAnchor constant:-16.0],
  ]];
  return holder;
}

- (UIStackView *)group
{
  UIStackView *group = [[[UIStackView alloc] init] autorelease];
  group.axis = UILayoutConstraintAxisVertical;
  group.backgroundColor = color(ghost_ios_colors::SURFACE);
  group.layer.cornerRadius = 12.0;
  group.clipsToBounds = YES;
  return group;
}

- (GHOSTIOSSaveRow *)rowIcon:(NSString *)icon
                       title:(const std::string &)title
                      detail:(const std::string &)detail
                     trailing:(UIView *)trailing
                    separator:(bool)separator
{
  GHOSTIOSSaveRow *row = [[[GHOSTIOSSaveRow alloc] init] autorelease];
  row.translatesAutoresizingMaskIntoConstraints = NO;
  [row.heightAnchor constraintEqualToConstant:ROW_HEIGHT].active = YES;

  UIStackView *texts = [[[UIStackView alloc] init] autorelease];
  texts.axis = UILayoutConstraintAxisVertical;
  texts.spacing = 2.0;
  [texts addArrangedSubview:label(title, 18.0, ghost_ios_colors::TEXT, UIFontWeightRegular)];
  if (!detail.empty()) {
    [texts addArrangedSubview:label(detail, 14.0, ghost_ios_colors::TEXT_SECONDARY,
                                    UIFontWeightRegular)];
  }
  UIStackView *line = [[[UIStackView alloc] init] autorelease];
  line.translatesAutoresizingMaskIntoConstraints = NO;
  line.alignment = UIStackViewAlignmentCenter;
  line.spacing = 14.0;
  if (icon) {
    [line addArrangedSubview:symbol(icon, ghost_ios_colors::ACTIVE_OUTLINE)];
  }
  [line addArrangedSubview:texts];
  [texts setContentHuggingPriority:UILayoutPriorityDefaultLow
                           forAxis:UILayoutConstraintAxisHorizontal];
  if (trailing) {
    [trailing setContentHuggingPriority:UILayoutPriorityRequired
                                forAxis:UILayoutConstraintAxisHorizontal];
    [line addArrangedSubview:trailing];
  }
  /* The row takes the touch, only a switch takes its own. */
  line.userInteractionEnabled = [trailing isKindOfClass:GHOSTIOSSaveSwitch.class];
  [row addSubview:line];
  [NSLayoutConstraint activateConstraints:@[
    [line.leadingAnchor constraintEqualToAnchor:row.leadingAnchor constant:16.0],
    [line.trailingAnchor constraintEqualToAnchor:row.trailingAnchor constant:-16.0],
    [line.centerYAnchor constraintEqualToAnchor:row.centerYAnchor],
  ]];
  if (separator) {
    UIView *rule = [[[UIView alloc] init] autorelease];
    rule.translatesAutoresizingMaskIntoConstraints = NO;
    rule.backgroundColor = color(SEPARATOR);
    rule.userInteractionEnabled = NO;
    [row addSubview:rule];
    [NSLayoutConstraint activateConstraints:@[
      [rule.heightAnchor constraintEqualToConstant:1.0],
      [rule.leadingAnchor constraintEqualToAnchor:row.leadingAnchor],
      [rule.trailingAnchor constraintEqualToAnchor:row.trailingAnchor],
      [rule.bottomAnchor constraintEqualToAnchor:row.bottomAnchor],
    ]];
  }
  row.isAccessibilityElement = ![trailing isKindOfClass:GHOSTIOSSaveSwitch.class];
  row.accessibilityLabel = detail.empty() ? text(title) :
                                            [NSString stringWithFormat:@"%@, %@",
                                                                       text(title),
                                                                       text(detail)];
  row.accessibilityTraits = UIAccessibilityTraitButton;
  return row;
}

- (void)viewDidLoad
{
  [super viewDidLoad];
  self.view.backgroundColor = [UIColor colorWithWhite:0.0 alpha:0.6];
  self.view.accessibilityViewIsModal = YES;
  keyboard_top = CGFLOAT_MAX;

  card = [[[UIView alloc] init] autorelease];
  card.backgroundColor = color(ghost_ios_colors::BACKGROUND);
  card.layer.cornerRadius = 18.0;
  card.layer.borderWidth = 1.0;
  card.layer.borderColor = color(OUTLINE).CGColor;
  card.clipsToBounds = YES;
  card.accessibilityIdentifier = @"blender_save_sheet";
  [self.view addSubview:card];

  bar = [[[UIView alloc] init] autorelease];
  bar.translatesAutoresizingMaskIntoConstraints = NO;
  [card addSubview:bar];
  UILabel *title = label(state.title, 19.0, ghost_ios_colors::TEXT, UIFontWeightBold);
  title.textAlignment = NSTextAlignmentCenter;
  cancel_button = [self barButton:state.labels.cancel
                       identifier:@"blender_save_cancel"
                           action:@selector(cancelTapped)];
  save_button = [self barButton:state.labels.save
                     identifier:@"blender_save_confirm"
                         action:@selector(saveTapped)];
  save_button.titleLabel.font = [UIFont systemFontOfSize:17.0 weight:UIFontWeightSemibold];
  [bar addSubview:title];
  [bar addSubview:cancel_button];
  [bar addSubview:save_button];

  scroll = [[[UIScrollView alloc] init] autorelease];
  scroll.translatesAutoresizingMaskIntoConstraints = NO;
  scroll.alwaysBounceVertical = NO;
  [card addSubview:scroll];
  content = [[[UIStackView alloc] init] autorelease];
  content.translatesAutoresizingMaskIntoConstraints = NO;
  content.axis = UILayoutConstraintAxisVertical;
  [scroll addSubview:content];

  [content addArrangedSubview:[self heading:label(state.labels.name, 15.0,
                                                  ghost_ios_colors::TEXT_SECONDARY,
                                                  UIFontWeightRegular)
                                        top:18.0
                                     bottom:8.0]];
  field = [[[UIView alloc] init] autorelease];
  field.backgroundColor = color(ghost_ios_colors::SURFACE);
  field.layer.cornerRadius = 12.0;
  field.layer.borderWidth = 1.0;
  [field.heightAnchor constraintEqualToConstant:52.0].active = YES;
  name_field = [[[UITextField alloc] init] autorelease];
  name_field.translatesAutoresizingMaskIntoConstraints = NO;
  name_field.font = [UIFont systemFontOfSize:19.0];
  name_field.textColor = color(ghost_ios_colors::TEXT);
  name_field.tintColor = color(ghost_ios_colors::ACTIVE_OUTLINE);
  name_field.text = text(state.name);
  name_field.returnKeyType = UIReturnKeyDone;
  name_field.autocorrectionType = UITextAutocorrectionTypeNo;
  name_field.spellCheckingType = UITextSpellCheckingTypeNo;
  name_field.autocapitalizationType = UITextAutocapitalizationTypeNone;
  name_field.keyboardAppearance = UIKeyboardAppearanceDark;
  name_field.accessibilityIdentifier = @"blender_save_name";
  name_field.accessibilityLabel = text(state.labels.name);
  name_field.delegate = self;
  [name_field addTarget:self
                 action:@selector(nameChanged)
       forControlEvents:UIControlEventEditingChanged];
  UILabel *extension = label(state.extension, 19.0, ghost_ios_colors::TEXT_SECONDARY,
                             UIFontWeightRegular);
  extension_label = extension;
  [extension setContentCompressionResistancePriority:UILayoutPriorityRequired
                                             forAxis:UILayoutConstraintAxisHorizontal];
  [extension setContentHuggingPriority:UILayoutPriorityRequired
                               forAxis:UILayoutConstraintAxisHorizontal];
  [field addSubview:name_field];
  [field addSubview:extension];
  [NSLayoutConstraint activateConstraints:@[
    [name_field.leadingAnchor constraintEqualToAnchor:field.leadingAnchor constant:17.0],
    [name_field.topAnchor constraintEqualToAnchor:field.topAnchor],
    [name_field.bottomAnchor constraintEqualToAnchor:field.bottomAnchor],
    [name_field.trailingAnchor constraintEqualToAnchor:extension.leadingAnchor constant:-4.0],
    [extension.trailingAnchor constraintEqualToAnchor:field.trailingAnchor constant:-17.0],
    [extension.centerYAnchor constraintEqualToAnchor:field.centerYAnchor],
  ]];
  [content addArrangedSubview:[self inset:field]];

  exists_label = label(state.labels.exists, 15.0, WARNING_TEXT, UIFontWeightRegular);
  UIView *exists_holder = [self heading:exists_label top:9.0 bottom:0.0];
  exists_holder.hidden = YES;
  [content addArrangedSubview:exists_holder];

  [content addArrangedSubview:[self heading:label(state.labels.save_in, 15.0,
                                                  ghost_ios_colors::TEXT_SECONDARY,
                                                  UIFontWeightRegular)
                                        top:18.0
                                     bottom:8.0]];
  folder_group = [self group];
  [content addArrangedSubview:[self inset:folder_group]];

  [content addArrangedSubview:[self heading:label(state.labels.options, 15.0,
                                                  ghost_ios_colors::TEXT_SECONDARY,
                                                  UIFontWeightRegular)
                                        top:18.0
                                     bottom:8.0]];
  UIStackView *options = [self group];
  if (state.has_smaller) {
    smaller_switch = [[[GHOSTIOSSaveSwitch alloc] init] autorelease];
    smaller_switch.on = state.smaller;
    smaller_switch.accessibilityLabel = text(state.labels.smaller);
    smaller_switch.accessibilityIdentifier = @"blender_save_smaller";
    [options addArrangedSubview:[self rowIcon:nil
                                        title:state.labels.smaller
                                       detail:""
                                     trailing:smaller_switch
                                    separator:true]];
  }
  GHOSTIOSSaveRow *more = [self rowIcon:nil
                                  title:state.labels.more
                                 detail:""
                               trailing:symbol(@"chevron.right", ghost_ios_colors::TEXT)
                              separator:false];
  more.accessibilityIdentifier = @"blender_save_more";
  [more addTarget:self action:@selector(moreTapped) forControlEvents:UIControlEventTouchUpInside];
  [options addArrangedSubview:more];
  [content addArrangedSubview:[self inset:options]];

  [NSLayoutConstraint activateConstraints:@[
    /* Inside the card's 1 point outline. */
    [bar.topAnchor constraintEqualToAnchor:card.topAnchor constant:1.0],
    [bar.leadingAnchor constraintEqualToAnchor:card.leadingAnchor constant:1.0],
    [bar.trailingAnchor constraintEqualToAnchor:card.trailingAnchor constant:-1.0],
    [bar.heightAnchor constraintEqualToConstant:BAR_HEIGHT],
    [cancel_button.leadingAnchor constraintEqualToAnchor:bar.leadingAnchor constant:16.0],
    [cancel_button.centerYAnchor constraintEqualToAnchor:bar.centerYAnchor],
    [save_button.trailingAnchor constraintEqualToAnchor:bar.trailingAnchor constant:-16.0],
    [save_button.centerYAnchor constraintEqualToAnchor:bar.centerYAnchor],
    [title.centerXAnchor constraintEqualToAnchor:bar.centerXAnchor],
    [title.centerYAnchor constraintEqualToAnchor:bar.centerYAnchor],
    [title.widthAnchor constraintLessThanOrEqualToAnchor:bar.widthAnchor constant:-240.0],
    [scroll.topAnchor constraintEqualToAnchor:bar.bottomAnchor],
    [scroll.leadingAnchor constraintEqualToAnchor:card.leadingAnchor constant:1.0],
    [scroll.trailingAnchor constraintEqualToAnchor:card.trailingAnchor constant:-1.0],
    [scroll.bottomAnchor constraintEqualToAnchor:card.bottomAnchor constant:-1.0],
    [content.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor],
    [content.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor
                                         constant:-20.0],
    [content.leadingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.leadingAnchor],
    [content.trailingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.trailingAnchor],
    [content.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor],
  ]];

  UIPanGestureRecognizer *swipe = [[[UIPanGestureRecognizer alloc]
      initWithTarget:self
              action:@selector(swiped:)] autorelease];
  swipe.delegate = self;
  [card addGestureRecognizer:swipe];

  [NSNotificationCenter.defaultCenter addObserver:self
                                         selector:@selector(keyboardChanged:)
                                             name:UIKeyboardWillChangeFrameNotification
                                           object:nil];
  [self rebuildFolders];
  [self nameChanged];
}

- (void)viewDidAppear:(BOOL)animated
{
  [super viewDidAppear:animated];
  [name_field becomeFirstResponder];
  [name_field selectAll:nil];
}

- (void)viewDidLayoutSubviews
{
  [super viewDidLayoutSubviews];
  const CGRect bounds = self.view.bounds;
  const CGFloat width = MIN(SHEET_WIDTH, bounds.size.width - 2.0 * SHEET_MARGIN);
  [content layoutIfNeeded];
  const CGFloat whole = BAR_HEIGHT + 2.0 +
                        [content systemLayoutSizeFittingSize:CGSizeMake(width - 2.0, 0.0)
                                  withHorizontalFittingPriority:UILayoutPriorityRequired
                                        verticalFittingPriority:UILayoutPriorityFittingSizeLevel]
                            .height +
                        20.0;
  const CGFloat highest = self.view.safeAreaInsets.top + 8.0;
  const CGFloat lowest = MIN(bounds.size.height - self.view.safeAreaInsets.bottom, keyboard_top) -
                         8.0;
  /* Where the picture has it, higher when the window or the keyboard leave less room. */
  const CGFloat top = MAX(highest, MIN(SHEET_TOP, lowest - whole));
  card.frame = CGRectMake((bounds.size.width - width) / 2.0,
                          top,
                          width,
                          MAX(BAR_HEIGHT + ROW_HEIGHT, MIN(whole, lowest - top)));
}

- (void)keyboardChanged:(NSNotification *)notification
{
  const CGRect end = [notification.userInfo[UIKeyboardFrameEndUserInfoKey] CGRectValue];
  const CGRect here = [self.view convertRect:end
                         fromCoordinateSpace:self.view.window.screen.coordinateSpace];
  keyboard_top = end.size.height > 0.0 && CGRectIntersectsRect(here, self.view.bounds) ?
                     CGRectGetMinY(here) :
                     CGFLOAT_MAX;
  [self.view setNeedsLayout];
}

/* -------------------------------------------------------------------- */

- (const GHOST_IOSSaveFolder *)chosen
{
  for (const GHOST_IOSSaveFolder &folder : state.folders) {
    if (same_folder(folder.path, state.folder)) {
      return &folder;
    }
  }
  return nullptr;
}

- (bool)isUnreachable:(const std::string &)path
{
  return std::find(unreachable.begin(), unreachable.end(), path) != unreachable.end();
}

- (bool)canWrite:(const GHOST_IOSSaveFolder &)folder
{
  return folder.writable || std::find(writable_again.begin(), writable_again.end(), folder.path) !=
                                writable_again.end();
}

- (void)rebuildFolders
{
  for (UIView *view in [[folder_group.arrangedSubviews copy] autorelease]) {
    [view removeFromSuperview];
  }
  std::vector<GHOST_IOSSaveFolder> rows = state.folders;
  if (!claiming.empty()) {
    rows.push_back({claiming, claiming_name, "", false, false});
  }
  for (const GHOST_IOSSaveFolder &folder : rows) {
    const bool chosen = same_folder(folder.path, state.folder);
    const bool waiting = folder.path == claiming;
    const bool gone = [self isUnreachable:folder.path];
    std::string detail = gone ? state.labels.unreachable :
                         (![self canWrite:folder] && !waiting) ? state.labels.read_only :
                                                                 folder.detail;
    UIView *mark = chosen ? symbol(@"checkmark", ghost_ios_colors::ACTIVE_OUTLINE) : nil;
    if (waiting) {
      UIActivityIndicatorView *spinner = [[[UIActivityIndicatorView alloc]
          initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleMedium] autorelease];
      spinner.color = color(ghost_ios_colors::TEXT);
      [spinner startAnimating];
      mark = spinner;
    }
    GHOSTIOSSaveRow *row = [self rowIcon:folder.cloud ? @"icloud" : @"ipad"
                                   title:folder.name
                                  detail:detail
                                trailing:mark
                               separator:true];
    row->path = folder.path;
    row.backgroundColor = chosen ? color(ROW_CHOSEN) : UIColor.clearColor;
    row.enabled = !gone && ([self canWrite:folder] || waiting);
    row.alpha = row.enabled ? 1.0 : 0.4;
    if (chosen) {
      row.accessibilityTraits |= UIAccessibilityTraitSelected;
    }
    [row addTarget:self
                  action:@selector(folderTapped:)
        forControlEvents:UIControlEventTouchUpInside];
    [folder_group addArrangedSubview:row];
  }
  GHOSTIOSSaveRow *choose = [self rowIcon:@"folder.badge.plus"
                                    title:state.labels.choose
                                   detail:state.labels.choose_detail
                                 trailing:symbol(@"chevron.right", ghost_ios_colors::TEXT)
                                separator:false];
  choose.accessibilityIdentifier = @"blender_save_choose_folder";
  [choose addTarget:self
                action:@selector(chooseTapped)
      forControlEvents:UIControlEventTouchUpInside];
  [folder_group addArrangedSubview:choose];
  [self.view setNeedsLayout];
}

/** The name with its extension, empty when the name can't be used. */
- (std::string)fileName
{
  std::string name = utf8(name_field.text);
  const std::string &extension = state.extension;
  NSString *end = text(extension);
  if (!extension.empty() && name_field.text.length >= end.length &&
      [[name_field.text substringFromIndex:name_field.text.length - end.length]
          caseInsensitiveCompare:end] == NSOrderedSame)
  {
    name.resize(name.size() - extension.size());
  }
  const bool blank = name.find_first_not_of(" \t") == std::string::npos;
  if (blank || name[0] == '.' || name.find('/') != std::string::npos) {
    return "";
  }
  return name + extension;
}

/** The path that Save would write, empty when there is none. */
- (std::string)path
{
  const std::string name = [self fileName];
  return name.empty() ? "" : GHOST_IOS_plainPath(state.folder) + "/" + name;
}

/** Look in the background whether the name is taken: a provider can be slow. */
- (void)nameChanged
{
  const std::string path = [self path];
  generation++;
  const NSUInteger asked = generation;
  if (path.empty() || !claiming.empty()) {
    [self refresh];
    return;
  }
  NSString *file = text(path);
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
    BOOL directory = NO;
    const BOOL found = [NSFileManager.defaultManager fileExistsAtPath:file
                                                          isDirectory:&directory];
    dispatch_async(dispatch_get_main_queue(), ^{
      if (asked == generation) {
        checked_path = utf8(file);
        exists = found;
        is_folder = directory;
        [self refresh];
      }
    });
  });
  [self refresh];
}

- (bool)canSave
{
  const GHOST_IOSSaveFolder *folder = [self chosen];
  const std::string path = [self path];
  return !path.empty() && claiming.empty() && folder && [self canWrite:*folder] &&
         ![self isUnreachable:folder->path] && checked_path == path && !is_folder;
}

- (void)refresh
{
  const bool replace = checked_path == [self path] && exists && !is_folder && claiming.empty() &&
                       !checked_path.empty();
  [save_button setTitle:text(replace ? state.labels.replace : state.labels.save)
               forState:UIControlStateNormal];
  save_button.backgroundColor = color(replace ? WARNING : ghost_ios_colors::ACTIVE);
  save_button.layer.borderColor = save_button.backgroundColor.CGColor;
  save_button.enabled = [self canSave];
  save_button.alpha = save_button.enabled ? 1.0 : 0.4;
  field.layer.borderColor = color(replace ? WARNING_OUTLINE : ghost_ios_colors::ACTIVE_OUTLINE)
                                .CGColor;
  if (exists_label.superview.hidden == replace) {
    exists_label.superview.hidden = !replace;
    [self.view setNeedsLayout];
  }
}

/** Look in the background whether each folder is there and, if it was not writable, is now. */
- (void)checkReachable
{
  checked_at = CACurrentMediaTime();
  for (const GHOST_IOSSaveFolder &folder : state.folders) {
    if (std::find(checking.begin(), checking.end(), folder.path) != checking.end()) {
      continue;
    }
    checking.push_back(folder.path);
    NSString *path = text(folder.path);
    const bool try_writing = ![self canWrite:folder];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
      BOOL directory = NO;
      const bool found = [NSFileManager.defaultManager fileExistsAtPath:path
                                                            isDirectory:&directory] &&
                         directory;
      bool written = false;
      if (found && try_writing) {
        std::string file = utf8(path) + "/.blender_write_XXXXXX";
        const int handle = mkstemp(file.data());
        if (handle >= 0) {
          close(handle);
          unlink(file.c_str());
          written = true;
        }
      }
      dispatch_async(dispatch_get_main_queue(), ^{
        [self checked:utf8(path) found:found written:written];
      });
    });
  }
}

- (void)checked:(const std::string &)path found:(bool)found written:(bool)written
{
  checking.erase(std::remove(checking.begin(), checking.end(), path), checking.end());
  const bool was_gone = [self isUnreachable:path];
  bool changed = was_gone == found;
  if (changed) {
    if (found) {
      unreachable.erase(std::remove(unreachable.begin(), unreachable.end(), path),
                        unreachable.end());
    }
    else {
      unreachable.push_back(path);
    }
  }
  if (written &&
      std::find(writable_again.begin(), writable_again.end(), path) == writable_again.end())
  {
    writable_again.push_back(path);
    result.writable_again.push_back(path);
    changed = true;
  }
  if (changed) {
    [self rebuildFolders];
    /* Whether the name is taken there, too. */
    [self nameChanged];
  }
}

/* -------------------------------------------------------------------- */
/* Taps only note what is wanted, Blender takes it in its own loop. */

- (void)finish:(GHOST_IOSSaveAction)action
{
  if (result.action != GHOST_IOSSaveAction::None) {
    return;
  }
  result.action = action;
  result.folder = state.folder;
  result.smaller = smaller_switch ? smaller_switch.on : state.smaller;
  const std::string name = [self fileName];
  result.name = name.empty() ? "" : name.substr(0, name.size() - state.extension.size());
  [name_field resignFirstResponder];
}

- (void)cancelTapped
{
  [self finish:GHOST_IOSSaveAction::Cancel];
}

- (void)saveTapped
{
  if ([self canSave]) {
    [self finish:GHOST_IOSSaveAction::Save];
  }
}

- (void)moreTapped
{
  [self finish:GHOST_IOSSaveAction::More];
}

- (BOOL)textFieldShouldReturn:(UITextField *)text_field
{
  (void)text_field;
  /* Only the "Replace" button writes over a file: here the keyboard just closes. */
  if (exists && !is_folder && checked_path == [self path]) {
    [name_field resignFirstResponder];
    /* Blender's view takes the hardware keys again. */
    [self.view.window becomeFirstResponder];
  }
  else {
    [self saveTapped];
  }
  return NO;
}

- (void)folderTapped:(GHOSTIOSSaveRow *)row
{
  state.folder = row->path;
  [self rebuildFolders];
  [self nameChanged];
}

- (void)chooseTapped
{
  if (self.presentedViewController) {
    return;
  }
  [name_field resignFirstResponder];
  UIDocumentPickerViewController *picker = GHOST_IOSFileAccess_newFolderPicker(self);
  [self presentViewController:picker animated:YES completion:nil];
  [picker release];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller
    didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls
{
  (void)controller;
  NSURL *url = urls.firstObject;
  if (url == nil || GHOST_IOSFileAccess_grant(urls) == 0) {
    return;
  }
  const std::string path = utf8(url.path);
  state.folder = path;
  claiming = "";
  [self checkReachable];
  if ([self chosen] == nullptr) {
    /* Selected, but Save waits until it is claimed and tried. */
    claiming = path;
    claiming_name = utf8(url.lastPathComponent);
  }
  [self rebuildFolders];
  [self nameChanged];
}

- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)recognizer
{
  const CGPoint velocity = [(UIPanGestureRecognizer *)recognizer velocityInView:card];
  return velocity.y > ABS(velocity.x) && scroll.contentOffset.y <= 0.0;
}

- (void)swiped:(UIPanGestureRecognizer *)recognizer
{
  const CGFloat moved = MAX(0.0, [recognizer translationInView:self.view].y);
  const bool ended = recognizer.state == UIGestureRecognizerStateEnded;
  if (ended && (moved > 120.0 || [recognizer velocityInView:self.view].y > 900.0)) {
    [self finish:GHOST_IOSSaveAction::Cancel];
    return;
  }
  card.transform = ended || recognizer.state == UIGestureRecognizerStateCancelled ?
                       CGAffineTransformIdentity :
                       CGAffineTransformMakeTranslation(0.0, moved);
}

@end

/* -------------------------------------------------------------------- */
/** \name C API
 * \{ */

static const char sheet_key = 0;

static UIView *canvas_of(void *ghost_window)
{
  GHOST_WindowIOS *window = static_cast<GHOST_WindowIOS *>(
      static_cast<GHOST_IWindow *>(ghost_window));
  return window ? window->getView() : nil;
}

static GHOSTIOSSaveSheetController *sheet_of(void *ghost_window)
{
  UIView *canvas = canvas_of(ghost_window);
  return canvas ? objc_getAssociatedObject(canvas, &sheet_key) : nil;
}

bool GHOST_IOSSaveSheet_open(void *ghost_window, const GHOST_IOSSaveSheetState &state)
{
  GHOST_IOSSaveSheet_close(ghost_window);
  UIView *canvas = canvas_of(ghost_window);
  UIViewController *host = canvas.window.rootViewController;
  while (host.presentedViewController && !host.presentedViewController.beingDismissed) {
    host = host.presentedViewController;
  }
  if (host == nil) {
    return false;
  }
  GHOSTIOSSaveSheetController *sheet = [[GHOSTIOSSaveSheetController alloc] init];
  sheet->state = state;
  sheet.modalPresentationStyle = UIModalPresentationOverFullScreen;
  sheet.modalTransitionStyle = UIModalTransitionStyleCrossDissolve;
  [host presentViewController:sheet animated:YES completion:nil];
  [sheet loadViewIfNeeded];
  [sheet checkReachable];
  objc_setAssociatedObject(canvas, &sheet_key, sheet, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
  [sheet release];
  return true;
}

GHOST_IOSSaveResult GHOST_IOSSaveSheet_update(void *ghost_window,
                                              const std::vector<GHOST_IOSSaveFolder> &folders)
{
  GHOSTIOSSaveSheetController *sheet = sheet_of(ghost_window);
  if (sheet == nil) {
    return {};
  }
  bool changed = folders.size() != sheet->state.folders.size();
  for (size_t i = 0; !changed && i < folders.size(); i++) {
    changed = folders[i].path != sheet->state.folders[i].path ||
              folders[i].writable != sheet->state.folders[i].writable;
  }
  if (!changed && CACurrentMediaTime() - sheet->checked_at > 2.0) {
    /* A drive can be plugged in, or a provider come back, while the sheet is open. */
    [sheet checkReachable];
  }
  if (changed) {
    sheet->state.folders = folders;
    for (const GHOST_IOSSaveFolder &folder : folders) {
      if (same_folder(folder.path, sheet->claiming)) {
        sheet->claiming = "";
      }
    }
    [sheet rebuildFolders];
    [sheet nameChanged];
    [sheet checkReachable];
  }
  const GHOST_IOSSaveResult result = sheet->result;
  sheet->result = {};
  return result;
}

void GHOST_IOSSaveSheet_setName(void *ghost_window,
                                const std::string &name,
                                const std::string &extension)
{
  GHOSTIOSSaveSheetController *sheet = sheet_of(ghost_window);
  if (sheet) {
    sheet->state.extension = extension;
    sheet->extension_label.text = text(extension);
    sheet->name_field.text = text(name);
    [sheet nameChanged];
  }
}

void GHOST_IOSSaveSheet_close(void *ghost_window)
{
  UIView *canvas = canvas_of(ghost_window);
  GHOSTIOSSaveSheetController *sheet = sheet_of(ghost_window);
  if (sheet == nil) {
    return;
  }
  [sheet->name_field resignFirstResponder];
  /* Asked of the presenter: takes a folder picker over the sheet along. */
  [sheet.presentingViewController dismissViewControllerAnimated:NO completion:nil];
  objc_setAssociatedObject(canvas, &sheet_key, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
  /* Blender's view takes the hardware keys again. */
  [canvas.window becomeFirstResponder];
}

static NSString *last_folder_key(const bool is_blend)
{
  return is_blend ? @"BlenderIOSSaveFolderBlend" : @"BlenderIOSSaveFolderExport";
}

std::string GHOST_IOSSaveSheet_lastFolder(const bool is_blend)
{
  return utf8([NSUserDefaults.standardUserDefaults stringForKey:last_folder_key(is_blend)]);
}

void GHOST_IOSSaveSheet_rememberFolder(const bool is_blend, const std::string &folder)
{
  [NSUserDefaults.standardUserDefaults setObject:text(folder) forKey:last_folder_key(is_blend)];
}

/** \} */
