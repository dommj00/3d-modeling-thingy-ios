/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup GHOST
 * iPad: see `GHOST_IOSFileScreen.hh`. Sizes and colors are those of the approved picture,
 * `docs/ipad-ui/mockups/save-screens.html`.
 */

#import <UIKit/UIKit.h>
#import <objc/runtime.h>

#include "GHOST_IOSColors.hh"
#include "GHOST_IOSFileAccess.hh"
#include "GHOST_IOSFileScreen.hh"
#ifndef GHOST_IOS_FILE_SCREEN_TEST
#  include "GHOST_WindowIOS.hh"
#endif

namespace {

constexpr uint32_t BAR = 0x1b1c1f;
constexpr uint32_t BUTTON = 0x2b2d31;
constexpr uint32_t BORDER = 0x5a5e68;
constexpr uint32_t SEPARATOR = 0x3d4047;
constexpr uint32_t SELECTED = 0x24365e;
constexpr uint32_t REPLACE = 0xb3372f;
constexpr uint32_t REPLACE_TEXT = 0xff7a70;
/* The words of a button that can't be used yet: dim, and 5 to 1 against the row. */
constexpr uint32_t DIM_TEXT = 0x8e929b;

UIColor *color(uint32_t rgb, CGFloat alpha = 1.0)
{
  return [UIColor colorWithRed:((rgb >> 16) & 0xff) / 255.0
                         green:((rgb >> 8) & 0xff) / 255.0
                          blue:(rgb & 0xff) / 255.0
                         alpha:alpha];
}

NSString *text(const std::string &string)
{
  NSString *result = [NSString stringWithUTF8String:string.c_str()];
  return result ? result : @"";
}

UIImage *symbol(NSString *name)
{
  return [UIImage systemImageNamed:name
                 withConfiguration:[UIImageSymbolConfiguration
                                       configurationWithPointSize:17.0
                                                           weight:UIImageSymbolWeightRegular]];
}

bool same(const std::vector<GHOST_IOSFileScreenItem> &a,
          const std::vector<GHOST_IOSFileScreenItem> &b)
{
  if (a.size() != b.size()) {
    return false;
  }
  for (size_t i = 0; i < a.size(); i++) {
    if (a[i].id != b[i].id || a[i].label != b[i].label || a[i].checked != b[i].checked) {
      return false;
    }
  }
  return true;
}

}  // namespace

enum class GHOSTIOSMenu { None, Folders, Recent, View };

/* The parts of a menu line. The line's own tag is its number in the list. */
enum { LINE_TITLE = 10001, LINE_MARK, LINE_RULE };

@interface GHOSTIOSFileScreenView : UIView <UITextFieldDelegate, UIDocumentPickerDelegate> {
 @public
  GHOST_IOSFileScreenState state;
  std::vector<GHOST_IOSFileScreenResult> results;
  GHOSTIOSMenu menu;
  UIView *top;
  UIView *bottom;
  UILabel *title_label;
  UIButton *close_button;
  UIButton *settings_button;
  UIButton *back_button;
  UIButton *up_button;
  UIButton *folder_button;
  UIImageView *folder_icon;
  UILabel *folder_label;
  UIImageView *folder_chevron;
  UIButton *new_button;
  UITextField *search_field;
  UIButton *view_button;
  UILabel *name_label;
  UITextField *name_field;
  UIButton *cancel_button;
  UIButton *execute_button;
  /* The menu: a clear layer that closes it, and the card with the lines. */
  UIControl *shade;
  UIView *card;
  UIScrollView *scroll;
  UIDocumentPickerViewController *picker;
  CGFloat keyboard_top;
  /* A field was left: it shows what Blender has again. */
  BOOL stale;
}
- (void)apply:(const GHOST_IOSFileScreenState &)next;
@end

@implementation GHOSTIOSFileScreenView

- (UIButton *)button:(NSString *)image identifier:(NSString *)identifier action:(SEL)action
{
  UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
  button.backgroundColor = color(BUTTON);
  button.layer.borderColor = color(BORDER).CGColor;
  button.layer.borderWidth = 1.0;
  button.layer.cornerRadius = 11.0;
  button.tintColor = color(ghost_ios_colors::TEXT);
  button.titleLabel.font = [UIFont systemFontOfSize:17.0];
  if (image) {
    [button setImage:symbol(image) forState:UIControlStateNormal];
  }
  button.accessibilityIdentifier = identifier;
  [button addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
  return button;
}

- (UITextField *)field:(NSString *)identifier
{
  UITextField *field = [[[UITextField alloc] init] autorelease];
  field.font = [UIFont systemFontOfSize:17.0];
  field.textColor = color(ghost_ios_colors::TEXT);
  field.autocorrectionType = UITextAutocorrectionTypeNo;
  field.autocapitalizationType = UITextAutocapitalizationTypeNone;
  field.keyboardAppearance = UIKeyboardAppearanceDark;
  field.returnKeyType = UIReturnKeyDone;
  field.delegate = self;
  field.accessibilityIdentifier = identifier;
  return field;
}

- (instancetype)init
{
  self = [super initWithFrame:CGRectZero];
  if (!self) {
    return nil;
  }
  keyboard_top = CGFLOAT_MAX;
  top = [[[UIView alloc] init] autorelease];
  top.backgroundColor = color(BAR);
  bottom = [[[UIView alloc] init] autorelease];
  bottom.backgroundColor = color(BAR);
  [self addSubview:top];
  [self addSubview:bottom];

  title_label = [[[UILabel alloc] init] autorelease];
  title_label.font = [UIFont systemFontOfSize:19.0 weight:UIFontWeightBold];
  title_label.textColor = color(ghost_ios_colors::TEXT);
  title_label.textAlignment = NSTextAlignmentCenter;
  [top addSubview:title_label];

  close_button = [self button:@"xmark" identifier:@"blender_child_window_close" action:@selector(cancelTapped)];
  close_button.accessibilityLabel = @"Close";
  settings_button = [self button:@"slider.horizontal.3"
                      identifier:@"blender_file_settings"
                          action:@selector(settingsTapped)];
  settings_button.accessibilityLabel = @"Settings";
  back_button = [self button:@"chevron.left" identifier:@"blender_file_back" action:@selector(backTapped)];
  back_button.accessibilityLabel = @"Back";
  up_button = [self button:@"arrow.up" identifier:@"blender_file_up" action:@selector(upTapped)];
  up_button.accessibilityLabel = @"Up";
  folder_button = [self button:nil identifier:@"blender_file_folder" action:@selector(folderTapped)];
  folder_icon = [[[UIImageView alloc] init] autorelease];
  folder_icon.contentMode = UIViewContentModeCenter;
  folder_icon.tintColor = color(ghost_ios_colors::ACTIVE_OUTLINE);
  folder_label = [[[UILabel alloc] init] autorelease];
  folder_label.font = [UIFont systemFontOfSize:17.0];
  folder_label.textColor = color(ghost_ios_colors::TEXT);
  folder_label.lineBreakMode = NSLineBreakByTruncatingMiddle;
  folder_chevron = [[[UIImageView alloc] initWithImage:symbol(@"chevron.down")] autorelease];
  folder_chevron.contentMode = UIViewContentModeCenter;
  folder_chevron.tintColor = color(ghost_ios_colors::TEXT);
  [folder_button addSubview:folder_icon];
  [folder_button addSubview:folder_label];
  [folder_button addSubview:folder_chevron];
  new_button = [self button:@"folder.badge.plus"
                 identifier:@"blender_file_new_folder"
                     action:@selector(newTapped)];
  new_button.accessibilityLabel = @"New Folder";

  search_field = [self field:@"blender_file_search"];
  search_field.backgroundColor = color(BUTTON);
  search_field.layer.borderColor = color(BORDER).CGColor;
  search_field.layer.borderWidth = 1.0;
  search_field.layer.cornerRadius = 11.0;
  UIImageView *glass = [[[UIImageView alloc] initWithImage:symbol(@"magnifyingglass")] autorelease];
  glass.contentMode = UIViewContentModeCenter;
  glass.tintColor = color(ghost_ios_colors::TEXT_SECONDARY);
  glass.frame = CGRectMake(20.0, 0.0, 24.0, 44.0);
  UIView *lead = [[[UIView alloc] initWithFrame:CGRectMake(0.0, 0.0, 54.0, 44.0)] autorelease];
  [lead addSubview:glass];
  [lead.widthAnchor constraintEqualToConstant:54.0].active = YES;
  [lead.heightAnchor constraintEqualToConstant:44.0].active = YES;
  search_field.leftView = lead;
  search_field.leftViewMode = UITextFieldViewModeAlways;
  search_field.clearButtonMode = UITextFieldViewModeAlways;
  [search_field addTarget:self
                   action:@selector(searchChanged)
         forControlEvents:UIControlEventEditingChanged];
  view_button = [self button:@"line.3.horizontal.decrease"
                  identifier:@"blender_file_view"
                      action:@selector(viewTapped)];

  for (UIView *view in @[
         close_button, settings_button, back_button, up_button, folder_button, new_button,
         search_field, view_button
       ])
  {
    [top addSubview:view];
  }

  name_label = [[[UILabel alloc] init] autorelease];
  name_label.font = [UIFont systemFontOfSize:17.0];
  name_label.textColor = color(ghost_ios_colors::TEXT_SECONDARY);
  name_label.lineBreakMode = NSLineBreakByTruncatingMiddle;
  name_field = [self field:@"blender_file_name"];
  name_field.backgroundColor = color(BUTTON);
  name_field.layer.borderWidth = 1.0;
  name_field.layer.cornerRadius = 11.0;
  name_field.leftView = [[[UIView alloc] initWithFrame:CGRectMake(0, 0, 14, 1)] autorelease];
  name_field.leftViewMode = UITextFieldViewModeAlways;
  [name_field addTarget:self
                 action:@selector(nameChanged)
       forControlEvents:UIControlEventEditingChanged];
  cancel_button = [self button:nil identifier:@"blender_file_cancel" action:@selector(cancelTapped)];
  execute_button = [self button:nil identifier:@"blender_file_execute" action:@selector(executeTapped)];
  execute_button.titleLabel.font = [UIFont systemFontOfSize:17.0 weight:UIFontWeightSemibold];
  for (UIView *view in @[ name_label, name_field, cancel_button, execute_button ]) {
    [bottom addSubview:view];
  }

  NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
  [center addObserver:self
             selector:@selector(keyboardMoved:)
                 name:UIKeyboardWillChangeFrameNotification
               object:nil];
  return self;
}

- (void)dealloc
{
  [NSNotificationCenter.defaultCenter removeObserver:self];
  picker.delegate = nil;
  [picker release];
  [super dealloc];
}

- (void)keyboardMoved:(NSNotification *)notification
{
  const CGRect end = [notification.userInfo[UIKeyboardFrameEndUserInfoKey] CGRectValue];
  keyboard_top = self.window ? [self convertRect:end fromView:nil].origin.y : CGFLOAT_MAX;
  [self setNeedsLayout];
}

/* Only the rows and the menu take touches, the list between them is Blender's. */
- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event
{
  UIView *hit = [super hitTest:point withEvent:event];
  return hit == self ? nil : hit;
}

- (void)layoutSubviews
{
  [super layoutSubviews];
  const CGFloat width = self.bounds.size.width;
  const CGFloat height = self.bounds.size.height;
  top.frame = CGRectMake(0, 0, width, GHOST_IOS_FILE_SCREEN_TOP);
  /* The bottom row stays above the keyboard. */
  const CGFloat foot = name_field.isFirstResponder ? MIN(height, keyboard_top) : height;
  bottom.frame = CGRectMake(
      0, foot - GHOST_IOS_FILE_SCREEN_BOTTOM, width, GHOST_IOS_FILE_SCREEN_BOTTOM);

  close_button.frame = CGRectMake(14, 9, 44, 44);
  settings_button.frame = CGRectMake(width - 58, 9, 44, 44);
  title_label.frame = CGRectMake(68, 9, width - 136, 44);
  back_button.frame = CGRectMake(14, 63, 44, 44);
  up_button.frame = CGRectMake(68, 63, 44, 44);
  new_button.frame = CGRectMake(width - 58, 63, 44, 44);
  folder_button.frame = CGRectMake(122, 63, MAX(44, width - 190), 44);
  const CGFloat inside = folder_button.frame.size.width;
  folder_icon.frame = CGRectMake(20, 10, 24, 24);
  folder_label.frame = CGRectMake(54, 0, MAX(0, inside - 100), 44);
  folder_chevron.frame = CGRectMake(inside - 44, 10, 24, 24);

  const CGFloat view_width = [view_button.titleLabel sizeThatFits:CGSizeMake(width, 44)].width + 74;
  view_button.frame = CGRectMake(width - 14 - view_width, 117, view_width, 44);
  search_field.frame = CGRectMake(14, 117, MAX(44, width - 38 - view_width), 44);

  const CGFloat execute_width = MAX(
      86.0, [execute_button.titleLabel sizeThatFits:CGSizeMake(width, 44)].width + 42);
  const CGFloat cancel_width = [cancel_button.titleLabel sizeThatFits:CGSizeMake(width, 44)].width +
                               42;
  execute_button.frame = CGRectMake(width - 14 - execute_width, 14, execute_width, 44);
  cancel_button.frame = CGRectMake(
      execute_button.frame.origin.x - 10 - cancel_width, 14, cancel_width, 44);
  name_label.frame = CGRectMake(14, 14, MAX(0, cancel_button.frame.origin.x - 24), 44);
  name_field.frame = name_label.frame;

  [self layoutMenu];
}

- (void)apply:(const GHOST_IOSFileScreenState &)next
{
  const bool menu_changed = !same(next.folders, state.folders) || !same(next.recent, state.recent) ||
                            !same(next.view, state.view);
  const bool folder_changed = next.folder != state.folder;
  state = next;

  title_label.text = text(state.title);
  settings_button.hidden = !state.has_settings;
  settings_button.backgroundColor = color(state.settings_open ? SELECTED : BUTTON);
  back_button.enabled = state.can_back;
  up_button.enabled = state.can_up;
  new_button.enabled = state.can_new;
  for (UIButton *button in @[ back_button, up_button, new_button ]) {
    button.alpha = button.enabled ? 1.0 : 0.4;
  }
  folder_label.text = text(state.folder);
  folder_icon.image = symbol(state.folder_cloud ? @"cloud" : @"ipad");
  folder_button.accessibilityLabel = text(state.folder);
  search_field.attributedPlaceholder = [[[NSAttributedString alloc]
      initWithString:text(state.search_label)
          attributes:@{NSForegroundColorAttributeName : color(ghost_ios_colors::TEXT_SECONDARY)}]
      autorelease];
  if (!search_field.isFirstResponder || folder_changed) {
    search_field.text = text(state.search);
  }
  [view_button setTitle:[@"  " stringByAppendingString:text(state.view_label)]
               forState:UIControlStateNormal];

  name_label.hidden = state.name_editable;
  name_field.hidden = !state.name_editable;
  name_label.text = text(state.file_name);
  if (!name_field.isFirstResponder) {
    name_field.text = text(state.file_name);
  }
  name_field.layer.borderColor = color(state.exists ? REPLACE_TEXT : ghost_ios_colors::ACTIVE_OUTLINE)
                                     .CGColor;
  [cancel_button setTitle:text(state.cancel) forState:UIControlStateNormal];
  [execute_button setTitle:text(state.exists ? state.replace : state.execute)
                  forState:UIControlStateNormal];
  execute_button.enabled = state.execute_enabled;
  /* Dim means hollow, with grey words that can still be read. */
  execute_button.backgroundColor = color(!state.execute_enabled ? BAR :
                                         state.exists          ? REPLACE :
                                                                 ghost_ios_colors::ACTIVE);
  execute_button.layer.borderColor = state.execute_enabled ?
                                         execute_button.backgroundColor.CGColor :
                                         color(BORDER).CGColor;
  [execute_button setTitleColor:color(DIM_TEXT)
                       forState:UIControlStateDisabled];

  if (menu != GHOSTIOSMenu::None && menu_changed) {
    [self buildMenu];
  }
  [self setNeedsLayout];
}

/* -------------------------------------------------------------------- */
/* The menus. */

- (void)closeMenu
{
  menu = GHOSTIOSMenu::None;
  [shade removeFromSuperview];
  [card removeFromSuperview];
  shade = nil;
  card = nil;
  scroll = nil;
}

- (UIControl *)line:(NSString *)label
               icon:(NSString *)icon
            checked:(bool)checked
           trailing:(NSString *)trailing
             action:(SEL)action
{
  UIButton *line = [UIButton buttonWithType:UIButtonTypeCustom];
  line.backgroundColor = checked ? color(SELECTED) : color(BAR);
  line.accessibilityLabel = label;
  CGFloat x = 16.0;
  if (icon) {
    UIImageView *image = [[[UIImageView alloc] initWithImage:symbol(icon)] autorelease];
    image.contentMode = UIViewContentModeCenter;
    image.tintColor = color(ghost_ios_colors::ACTIVE_OUTLINE);
    image.frame = CGRectMake(x, 16, 24, 24);
    [line addSubview:image];
    x += 38.0;
  }
  UILabel *title = [[[UILabel alloc] init] autorelease];
  title.font = [UIFont systemFontOfSize:18.0];
  title.textColor = color(ghost_ios_colors::TEXT);
  title.text = label;
  title.tag = LINE_TITLE;
  title.frame = CGRectMake(x, 0, 0, 56);
  [line addSubview:title];
  if (checked || trailing) {
    UIImageView *image = [[[UIImageView alloc]
        initWithImage:symbol(trailing ? trailing : @"checkmark")] autorelease];
    image.contentMode = UIViewContentModeCenter;
    image.tintColor = color(trailing ? ghost_ios_colors::TEXT : ghost_ios_colors::ACTIVE_OUTLINE);
    image.tag = LINE_MARK;
    [line addSubview:image];
    if (checked) {
      line.accessibilityTraits |= UIAccessibilityTraitSelected;
    }
  }
  if (action) {
    [line addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
  }
  return line;
}

- (void)buildMenu
{
  const CGPoint offset = scroll.contentOffset;
  for (UIView *view in scroll.subviews) {
    [view removeFromSuperview];
  }
  if (menu == GHOSTIOSMenu::Folders) {
    NSInteger index = 0;
    for (const GHOST_IOSFileScreenItem &folder : state.folders) {
      UIControl *line = [self line:text(folder.label)
                              icon:folder.cloud ? @"cloud" : (folder.local ? @"ipad" : @"folder")
                           checked:folder.checked
                          trailing:nil
                            action:@selector(folderPicked:)];
      line.tag = index++;
      [scroll addSubview:line];
    }
    if (!state.recent.empty()) {
      [scroll addSubview:[self line:text(state.recent_label)
                               icon:@"folder"
                            checked:false
                           trailing:@"chevron.right"
                             action:@selector(recentTapped)]];
    }
    UIControl *add = [self line:text(state.add_label)
                           icon:@"folder.badge.plus"
                        checked:false
                       trailing:nil
                         action:@selector(addTapped)];
    add.accessibilityIdentifier = @"blender_file_browser_add_location";
    [scroll addSubview:add];
  }
  else if (menu == GHOSTIOSMenu::Recent) {
    [scroll addSubview:[self line:text(state.recent_label)
                             icon:@"chevron.left"
                          checked:false
                         trailing:nil
                           action:@selector(backToFolders)]];
    NSInteger index = 0;
    for (const GHOST_IOSFileScreenItem &folder : state.recent) {
      UIControl *line = [self line:text(folder.label)
                              icon:@"folder"
                           checked:folder.checked
                          trailing:nil
                            action:@selector(recentPicked:)];
      line.tag = index++;
      [scroll addSubview:line];
    }
  }
  else {
    NSInteger index = 0;
    for (const GHOST_IOSFileScreenItem &item : state.view) {
      UIControl *line = [self line:text(item.label)
                              icon:nil
                           checked:item.checked
                          trailing:nil
                            action:item.header ? nil : @selector(viewPicked:)];
      line.tag = index++;
      if (item.header) {
        UILabel *title = [line viewWithTag:LINE_TITLE];
        title.font = [UIFont systemFontOfSize:15.0];
        title.textColor = color(ghost_ios_colors::TEXT_SECONDARY);
        line.userInteractionEnabled = NO;
        line.accessibilityTraits = UIAccessibilityTraitHeader;
      }
      [scroll addSubview:line];
    }
  }
  scroll.contentOffset = offset;
  [self layoutMenu];
}

- (void)layoutMenu
{
  if (menu == GHOSTIOSMenu::None) {
    return;
  }
  const CGFloat width = self.bounds.size.width;
  shade.frame = self.bounds;
  const bool view_menu = menu == GHOSTIOSMenu::View;
  const CGFloat card_width = MIN(width - 28, view_menu ? 320.0 : 400.0);
  const CGFloat x = view_menu ? width - 14 - card_width : MIN(122.0, width - 14 - card_width);
  const CGFloat y = view_menu ? 166.0 : 118.0;
  CGFloat line_y = 0.0;
  for (UIView *line in scroll.subviews) {
    if (![line isKindOfClass:UIButton.class]) {
      continue;
    }
    line.frame = CGRectMake(0, line_y, card_width, 56);
    UIView *title = [line viewWithTag:LINE_TITLE];
    title.frame = CGRectMake(title.frame.origin.x, 0, card_width - title.frame.origin.x - 48, 56);
    [line viewWithTag:LINE_MARK].frame = CGRectMake(card_width - 44, 16, 24, 24);
    /* The line between two. */
    UIView *rule = [line viewWithTag:LINE_RULE];
    if (!rule) {
      rule = [[[UIView alloc] init] autorelease];
      rule.tag = LINE_RULE;
      rule.backgroundColor = color(SEPARATOR);
      [line addSubview:rule];
    }
    rule.frame = CGRectMake(0, 55, card_width, 1);
    line_y += 56.0;
  }
  const CGFloat room = self.bounds.size.height - y - GHOST_IOS_FILE_SCREEN_BOTTOM - 10;
  card.frame = CGRectMake(x, y, card_width, MIN(line_y + 1, MAX(56.0, room)));
  scroll.frame = CGRectInset(card.bounds, 1, 1);
  scroll.contentSize = CGSizeMake(card_width - 2, MAX(0.0, line_y - 1));
}

- (void)openMenu:(GHOSTIOSMenu)next
{
  [self closeMenu];
  [self endEditing:YES];
  menu = next;
  shade = [[[UIControl alloc] init] autorelease];
  shade.accessibilityIdentifier = @"blender_file_menu_close";
  [shade addTarget:self action:@selector(closeMenu) forControlEvents:UIControlEventTouchUpInside];
  card = [[[UIView alloc] init] autorelease];
  card.backgroundColor = color(BAR);
  card.layer.borderColor = color(BORDER).CGColor;
  card.layer.borderWidth = 1.0;
  card.layer.cornerRadius = 14.0;
  card.layer.shadowColor = UIColor.blackColor.CGColor;
  card.layer.shadowOpacity = 0.66;
  card.layer.shadowRadius = 20.0;
  card.layer.shadowOffset = CGSizeMake(0, 14);
  scroll = [[[UIScrollView alloc] init] autorelease];
  scroll.layer.cornerRadius = 13.0;
  scroll.clipsToBounds = YES;
  [card addSubview:scroll];
  [self addSubview:shade];
  [self addSubview:card];
  [self buildMenu];
}

/* -------------------------------------------------------------------- */
/* Taps. */

- (void)send:(GHOST_IOSFileScreenAction)action value:(const std::string &)value
{
  results.push_back({action, value});
}
- (void)cancelTapped
{
  [self endEditing:YES];
  [self send:GHOST_IOSFileScreenAction::Cancel value:""];
}
- (void)executeTapped
{
  [self endEditing:YES];
  [self send:GHOST_IOSFileScreenAction::Execute value:""];
}
- (void)settingsTapped
{
  [self send:GHOST_IOSFileScreenAction::Settings value:""];
}
- (void)backTapped
{
  [self send:GHOST_IOSFileScreenAction::Back value:""];
}
- (void)upTapped
{
  [self send:GHOST_IOSFileScreenAction::Up value:""];
}
- (void)newTapped
{
  [self send:GHOST_IOSFileScreenAction::NewFolder value:""];
}
- (void)folderTapped
{
  [self openMenu:GHOSTIOSMenu::Folders];
}
- (void)viewTapped
{
  [self openMenu:GHOSTIOSMenu::View];
}
- (void)recentTapped
{
  menu = GHOSTIOSMenu::Recent;
  [self buildMenu];
}
- (void)backToFolders
{
  menu = GHOSTIOSMenu::Folders;
  [self buildMenu];
}
- (void)folderPicked:(UIControl *)line
{
  if (line.tag < NSInteger(state.folders.size())) {
    [self send:GHOST_IOSFileScreenAction::Folder value:state.folders[line.tag].id];
  }
  [self closeMenu];
}
- (void)recentPicked:(UIControl *)line
{
  if (line.tag < NSInteger(state.recent.size())) {
    [self send:GHOST_IOSFileScreenAction::Folder value:state.recent[line.tag].id];
  }
  [self closeMenu];
}
/* This menu stays open, more than one thing is set there. */
- (void)viewPicked:(UIControl *)line
{
  if (line.tag < NSInteger(state.view.size())) {
    [self send:GHOST_IOSFileScreenAction::View value:state.view[line.tag].id];
  }
}
- (void)searchChanged
{
  [self send:GHOST_IOSFileScreenAction::Search
       value:search_field.text ? search_field.text.UTF8String : ""];
}
- (void)nameChanged
{
  [self send:GHOST_IOSFileScreenAction::Name value:name_field.text ? name_field.text.UTF8String : ""];
}
- (BOOL)textFieldShouldClear:(UITextField *)field
{
  if (field == search_field) {
    [self send:GHOST_IOSFileScreenAction::Search value:""];
  }
  return YES;
}
- (BOOL)textFieldShouldReturn:(UITextField *)field
{
  [field resignFirstResponder];
  /* Blender's view takes the hardware keys again. */
  [self.window becomeFirstResponder];
  if (field == name_field) {
    [self send:GHOST_IOSFileScreenAction::Return value:""];
  }
  return NO;
}
- (void)textFieldDidEndEditing:(UITextField *)field
{
  stale = YES;
  [self setNeedsLayout];
}

- (void)addTapped
{
  [self closeMenu];
  UIViewController *host = self.window.rootViewController;
  if (host == nil || host.presentedViewController != nil) {
    return;
  }
  picker.delegate = nil;
  [picker release];
  picker = GHOST_IOSFileAccess_newFolderPicker(self);
  [host presentViewController:picker animated:YES completion:nil];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller
    didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls
{
  for (NSURL *url in urls) {
    if (url.isFileURL && url.path) {
      [self send:GHOST_IOSFileScreenAction::Added value:url.path.UTF8String];
    }
  }
  GHOST_IOSFileAccess_grant(urls);
}

@end

/* The two floating buttons of a child window, both are in the rows here. */
static void floating_buttons_hide(UIView *canvas, bool hide)
{
  for (UIView *view in canvas.subviews) {
    if ([view isKindOfClass:GHOSTIOSFileScreenView.class]) {
      continue;
    }
    if ([view.accessibilityIdentifier isEqualToString:@"blender_child_window_close"] ||
        [view.accessibilityIdentifier isEqualToString:@"blender_file_browser_add_location"])
    {
      view.hidden = hide;
    }
  }
}

static const char screen_key = 0;

bool GHOST_IOSFileScreen_containsView(UIView *canvas, UIView *view)
{
  UIView *screen = canvas ? objc_getAssociatedObject(canvas, &screen_key) : nil;
  return screen != nil && view != nil && [view isDescendantOfView:screen];
}

static std::vector<GHOST_IOSFileScreenResult> update_canvas(UIView *canvas,
                                                            const GHOST_IOSFileScreenState *state)
{
  if (canvas == nil) {
    return {};
  }
  GHOSTIOSFileScreenView *screen = objc_getAssociatedObject(canvas, &screen_key);
  if (state == nullptr) {
    if (screen) {
      [screen endEditing:YES];
      [screen removeFromSuperview];
      objc_setAssociatedObject(canvas, &screen_key, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
      floating_buttons_hide(canvas, false);
    }
    return {};
  }
  if (screen == nil) {
    screen = [[GHOSTIOSFileScreenView alloc] init];
    [canvas addSubview:screen];
    objc_setAssociatedObject(canvas, &screen_key, screen, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [screen release];
  }
  floating_buttons_hide(canvas, true);
  /* The window's pixels count from the bottom. */
  const CGFloat scale = canvas.contentScaleFactor > 0 ? canvas.contentScaleFactor : 1.0;
  const CGRect frame = CGRectMake(
      state->rect[0] / scale,
      canvas.bounds.size.height - (state->rect[1] + state->rect[3]) / scale,
      state->rect[2] / scale,
      state->rect[3] / scale);
  if (!CGRectEqualToRect(screen.frame, frame)) {
    screen.frame = frame;
  }
  /* Called on each pass of the main loop: nothing is laid out again for what hasn't changed. */
  if (screen->stale || !(screen->state == *state)) {
    screen->stale = NO;
    [screen apply:*state];
  }
  std::vector<GHOST_IOSFileScreenResult> results;
  results.swap(screen->results);
  return results;
}

#ifndef GHOST_IOS_FILE_SCREEN_TEST
std::vector<GHOST_IOSFileScreenResult> GHOST_IOSFileScreen_update(
    void *ghost_window, const GHOST_IOSFileScreenState *state)
{
  GHOST_WindowIOS *window = static_cast<GHOST_WindowIOS *>(
      static_cast<GHOST_IWindow *>(ghost_window));
  return update_canvas(window ? window->getView() : nil, state);
}
#endif

float GHOST_IOSFileScreen_scale()
{
  return float(UIScreen.mainScreen.scale);
}

static NSString *const thumbnails_key = @"BlenderIOSFileScreenThumbnails";

bool GHOST_IOSFileScreen_thumbnails()
{
  return [NSUserDefaults.standardUserDefaults boolForKey:thumbnails_key];
}

void GHOST_IOSFileScreen_setThumbnails(const bool thumbnails)
{
  [NSUserDefaults.standardUserDefaults setBool:thumbnails forKey:thumbnails_key];
}
