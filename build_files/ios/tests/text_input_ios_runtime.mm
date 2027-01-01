/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* Both sides of typing with the on-screen keyboard. The real methods of the iPad window and the real
 * text editing of Blender are pasted in by `test_ghost_text_input_ios.py`; what surrounds them are
 * stand-ins. Keys and taps share one queue, as they do in the app, so Blender runs behind UIKit. */

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <memory>
#include <optional>
#include <string>

#define OS_IOS 1
#define ELEM(v, a, ...) elem(v, a, ##__VA_ARGS__)
template<typename T, typename... A> bool elem(const T &v, const A &...a) { return ((v == a) || ...); }
#define CLAMP(a, b, c) a = std::min(std::max(a, b), c)
#define ATTR_FALLTHROUGH [[fallthrough]]
#define BLI_assert(a) assert(a)
#define IOS_INPUT_LOG(...)
#define GHOST_ASSERT(...)
#define FALSE 0

/* @GHOST_HEADER@ */

/* ------------------------------------------------------------------- UIKit */

@interface UITextPosition : NSObject {
 @public
  NSInteger offset;
}
@end
@implementation UITextPosition
@end
@interface UITextRange : NSObject {
 @public
  UITextPosition *start;
  UITextPosition *end;
}
- (UITextPosition *)start;
- (UITextPosition *)end;
@end
@implementation UITextRange
- (UITextPosition *)start
{
  return start;
}
- (UITextPosition *)end
{
  return end;
}
@end

enum { UIKeyboardTypeDefault, NSTextAlignmentLeft, UIKeyboardAppearanceDefault, UIKeyboardAppearanceDark,
       UITextAutocapitalizationTypeNone,
       UITextAutocorrectionTypeNo, UITextSpellCheckingTypeNo, UITextSmartDashesTypeNo, UITextSmartQuotesTypeNo };

@interface UILabel : NSObject
@property(nonatomic, copy) NSString *text;
@property(nonatomic, copy) NSString *accessibilityValue;
@property(nonatomic, copy) NSString *accessibilityLabel;
@end
@implementation UILabel
@end

@interface UIView : NSObject
- (instancetype)initWithFrame:(CGRect)frame;
@end
@implementation UIView
- (instancetype)initWithFrame:(CGRect)frame
{
  return [super init];
}
@end
@interface UITextInputAssistantItem : NSObject
@property(nonatomic, retain) NSArray *leadingBarButtonGroups, *trailingBarButtonGroups;
@end
@implementation UITextInputAssistantItem
@end
/* The bar above the full keyboard. */
@interface Bar : UIView {
 @public
  bool number;
  std::string name;
}
- (void)setNumberField:(bool)is_number name:(NSString *)text;
@end
@implementation Bar
- (void)setNumberField:(bool)is_number name:(NSString *)text
{
  number = is_number;
  name = text.UTF8String;
}
@end

@interface UITextField : NSObject {
  NSString *_text;
  NSInteger selection_start, selection_end;
}
@property(nonatomic, assign) id delegate;
@property(nonatomic) CGRect frame;
@property(nonatomic) BOOL hidden, userInteractionEnabled;
@property(nonatomic) int keyboardType, textAlignment, keyboardAppearance, autocapitalizationType,
    autocorrectionType, spellCheckingType, smartDashesType, smartQuotesType;
@property(nonatomic, retain) UIView *inputView, *inputAccessoryView;
@property(nonatomic, readonly) UITextInputAssistantItem *inputAssistantItem;
@property(nonatomic, readonly) BOOL isFirstResponder;
- (void)reloadInputViews;
@end

@protocol TextFieldListener
@optional
- (BOOL)textField:(UITextField *)field shouldChangeCharactersInRange:(NSRange)range replacementString:(NSString *)s;
- (void)textFieldDidChangeSelection:(UITextField *)field;
@end

@implementation UITextField
- (NSString *)text
{
  return _text ? _text : @"";
}
- (void)moveSelection:(NSInteger)start to:(NSInteger)end
{
  selection_start = start;
  selection_end = end;
  if ([self.delegate respondsToSelector:@selector(textFieldDidChangeSelection:)]) {
    [self.delegate textFieldDidChangeSelection:self];
  }
}
/* Setting the text from code puts the cursor at the end. */
- (void)setText:(NSString *)text
{
  [_text autorelease];
  _text = [text copy];
  [self moveSelection:_text.length to:_text.length];
}
- (UITextPosition *)at:(NSInteger)offset
{
  UITextPosition *position = [[[UITextPosition alloc] init] autorelease];
  position->offset = std::max<NSInteger>(0, std::min<NSInteger>(offset, self.text.length));
  return position;
}
- (UITextPosition *)beginningOfDocument
{
  return [self at:0];
}
- (UITextPosition *)endOfDocument
{
  return [self at:self.text.length];
}
- (UITextPosition *)positionFromPosition:(UITextPosition *)position offset:(NSInteger)offset
{
  return [self at:position->offset + offset];
}
- (NSInteger)offsetFromPosition:(UITextPosition *)from toPosition:(UITextPosition *)to
{
  return to->offset - from->offset;
}
- (UITextRange *)textRangeFromPosition:(UITextPosition *)from toPosition:(UITextPosition *)to
{
  UITextRange *range = [[[UITextRange alloc] init] autorelease];
  range->start = from;
  range->end = to;
  return range;
}
- (UITextRange *)selectedTextRange
{
  return [self textRangeFromPosition:[self at:selection_start] toPosition:[self at:selection_end]];
}
- (void)setSelectedTextRange:(UITextRange *)range
{
  [self moveSelection:range.start->offset to:range.end->offset];
}
- (void)selectAll:(id)sender
{
  [self moveSelection:0 to:self.text.length];
}
- (NSRange)selectedRange
{
  return NSMakeRange(selection_start, selection_end - selection_start);
}
- (BOOL)becomeFirstResponder
{
  return YES;
}
- (void)resignFirstResponder
{
}
- (UITextInputAssistantItem *)inputAssistantItem
{
  static UITextInputAssistantItem *item = nil;
  if (item == nil) {
    item = [[UITextInputAssistantItem alloc] init];
    /* What stands for the system's groups. */
    item.leadingBarButtonGroups = @[ @"undo", @"redo" ];
    item.trailingBarButtonGroups = @[ @"paste" ];
  }
  return item;
}
- (BOOL)isFirstResponder
{
  return NO;
}
- (void)reloadInputViews
{
}
/* What the keyboard does to replace a range. */
- (void)replace:(NSRange)range with:(NSString *)string
{
  if ([self.delegate respondsToSelector:@selector(textField:shouldChangeCharactersInRange:replacementString:)]) {
    if (![self.delegate textField:self shouldChangeCharactersInRange:range replacementString:string]) {
      return;
    }
  }
  NSString *changed = [self.text stringByReplacingCharactersInRange:range withString:string];
  [_text autorelease];
  _text = [changed copy];
  [self moveSelection:range.location + string.length to:range.location + string.length];
  [self.delegate performSelector:@selector(handleKeyboardEditChange:) withObject:self];
}
@end

/* ------------------------------------------------------------------- GHOST */

enum GHOST_TKey { GHOST_kKeyUnknown, GHOST_kKeyEnter, GHOST_kKeyEsc, GHOST_kKeyBackSpace, GHOST_kKeyTab };
enum GHOST_TEventType { GHOST_kEventKeyDown, GHOST_kEventKeyUp };
struct GHOST_KeyboardProperties {
  enum text_field_state { move_cursor_to_start, move_cursor_to_end, select_all_text, select_text_range };
  enum keyboard_type_desc { ascii_keyboard_type, decimal_numpad_keyboard_type };
  keyboard_type_desc keyboard_type;
  text_field_state inital_text_state;
  int text_select_range[2];
  const char *tip_text;
  const char *text_string;
};
enum GHOST_TSuccess { GHOST_kFailure, GHOST_kSuccess };
struct GHOST_IOSFieldInfo {
  bool from_tab = false;
  std::string name;
};

/* ------------------------------------------------------------- One queue */

enum { EVT_UNKNOWNKEY = 1, EVT_RETKEY, EVT_ESCKEY, EVT_BACKSPACEKEY, LEFTMOUSE, MOUSEMOVE, MOUSEPAN, RIGHTMOUSE,
       WHEELDOWNMOUSE, WHEELUPMOUSE, EVT_VKEY, EVT_XKEY, EVT_CKEY, EVT_AKEY, EVT_ZKEY, EVT_TABKEY, EVT_DELKEY,
       EVT_PADENTER, EVT_PADPERIOD, EVT_HOMEKEY, EVT_ENDKEY, EVT_UPARROWKEY, EVT_DOWNARROWKEY,
       EVT_LEFTARROWKEY, EVT_RIGHTARROWKEY };
enum { KM_PRESS = 1, KM_RELEASE, KM_DBL_CLICK };
enum { KM_SHIFT = 1, KM_CTRL = 2, KM_ALT = 4, KM_OSKEY = 8 };
struct wmEvent {
  int type = 0, val = 0, modifier = 0;
  int xy[2] = {0, 0};
  char utf8_buf[6] = {};
};
static std::deque<wmEvent> queue;

struct GHOST_EventKey {
  GHOST_TEventType type;
  GHOST_TKey key;
  GHOST_EventKey(uint64_t, GHOST_TEventType type, void *, GHOST_TKey key, bool, const char *) : type(type), key(key) {}
};
static void push_key(const GHOST_TKey key, const bool down, const char *utf8)
{
  wmEvent event;
  event.type = key == GHOST_kKeyEnter ? EVT_RETKEY : key == GHOST_kKeyEsc ? EVT_ESCKEY :
               key == GHOST_kKeyBackSpace ? EVT_BACKSPACEKEY : key == GHOST_kKeyTab ? EVT_TABKEY :
               EVT_UNKNOWNKEY;
  event.val = down ? KM_PRESS : KM_RELEASE;
  if (down && utf8) {
    strncpy(event.utf8_buf, utf8, sizeof(event.utf8_buf) - 1);
  }
  queue.push_back(event);
}
struct System {
  uint64_t getMilliSeconds() { return 0; }
  void pushEvent(std::unique_ptr<GHOST_EventKey> event) { push_key(event->key, event->type == GHOST_kEventKeyDown, nullptr); }
  void notifyExternalEventProcessed() {}
};
static System the_system;

@interface GHOSTUIWindow : NSObject <TextFieldListener> {
 @public
  UITextField *text_field;
  NSString *original_text;
  bool onscreen_keyboard_active, text_field_stale, toolbar_enabled;
  std::string text_field_string;
  UILabel *toolbar_tip_label, *toolbar_value_label;
  Bar *toolbar;
  GHOST_IOSFieldInfo field_info;
  bool keyboard_number, keyboard_pad;
  NSArray *assistant_leading, *assistant_trailing;
  std::string blender_text;
  int blender_selection[2];
  System *system;
  void *window;
  /* @GHOST_IVARS@ */
}
@property(nonatomic, assign) id rootViewController;
- (void)initUITextField;
- (BOOL)becomeFirstResponder;
- (void)generateKeyEvent:(GHOST_TKey)key down:(bool)is_down utf8:(const char *)utf8;
- (void)generateKeyboardReturnEvent;
- (void)generateKeyboardCompletionEvent:(GHOST_TKey)key;
- (void)applyKeyboardSelection:(const GHOST_KeyboardProperties &)keyboard_properties;
- (void)updateNumberPad;
/* @GHOST_DECLARATIONS@ */
@end

@implementation GHOSTUIWindow
- (void)initUITextField
{
}
- (BOOL)becomeFirstResponder
{
  return YES;
}
- (void)generateKeyEvent:(GHOST_TKey)key down:(bool)is_down utf8:(const char *)utf8
{
  push_key(key, is_down, utf8);
}
/* Placing the pad needs the window's view: `test_ios_number_pad.py` and the simulator case. */
- (void)updateNumberPad
{
}
/* @GHOST_METHODS@ */
@end

static GHOSTUIWindow *ui_window;

/* @GHOST_FUNCTIONS@ */

struct GHOST_IWindow {};
struct GHOST_ISystem {
  static GHOST_ISystem *getSystem()
  {
    static GHOST_ISystem system;
    return &system;
  }
  int getCapabilities() { return 1; }
  void hideOnScreenKeyboard(GHOST_IWindow *) { [ui_window hideOnscreenKeyboard]; }
  const char *getKeyboardInput(GHOST_IWindow *) { return [ui_window getLastKeyboardString]; }
};
enum { GHOST_kCapabilityOnScreenKeyboard = 1 };

/* ----------------------------------------------------------------- Blender */

enum class ButtonType { Text, TextBox, Num, NumSlider, SearchMenu };
enum { BUT_TEXTEDIT_UPDATE = 1, BUT_ACTIVATE_ON_INIT_NO_SELECT = 2, BUT_TEXTEDIT_AUTOCOMPLETE_KEEP_ACTIVE = 4 };
enum { WM_UI_HANDLER_CONTINUE, WM_UI_HANDLER_BREAK };
enum eStrCursorJumpDirection { STRCUR_DIR_PREV, STRCUR_DIR_NEXT };
enum eStrCursorJumpType { STRCUR_JUMP_NONE, STRCUR_JUMP_DELIM, STRCUR_JUMP_ALL };
enum { BUTTON_STATE_EXIT, BUTTON_STATE_TEXT_EDITING, BUTTON_STATE_TEXT_SELECTING };
enum { BUTTON_ACTIVATE_TEXT_EDITING, AUTOCOMPLETE_NO_MATCH = 0, AUTOCOMPLETE_FULL_MATCH = 2 };
enum { UI_TEXTEDIT_PASTE = 1, UI_TEXTEDIT_COPY, UI_TEXTEDIT_CUT };

struct Button {
  ButtonType type = ButtonType::Text;
  char *editstr = nullptr;
  int pos = 0, selsta = 0, selend = 0, ofs = 0, flag = 0;
  void *autocomplete_func = nullptr;
  bool changed = false;
};
struct ButtonTextBox : Button {
  struct { void reset() {} } wrap_cache;
};
struct TextEdit {
  char *edit_string = nullptr;
  int max_string_size = 256;
  bool is_str_dynamic = false;
  int sel_pos_init = 0;
  void *undo_stack_text = nullptr;
};
struct WindowRuntime { GHOST_IWindow *ghostwin; };
struct wmWindow { WindowRuntime *runtime; };
struct HandleButtonData {
  TextEdit text_edit;
  wmWindow *window = nullptr;
  void *region = nullptr, *searchbox = nullptr, *postbut = nullptr;
  int posttype = 0, state = BUTTON_STATE_TEXT_EDITING;
  bool cancel = false, escapecancel = false, is_semi_modal = false, interactive = false;
};
struct Block {};
struct bContext {};

static GHOST_IWindow ghost_window;
static WindowRuntime window_runtime = {&ghost_window};
static wmWindow the_window = {&window_runtime};
static wmWindow *CTX_wm_window(bContext *) { return &the_window; }
static std::string clipboard, committed;
static bool finished = false;

static bool but_is_utf8(const Button *) { return true; }
static void button_update(Button *) {}
static void textedit_string_ensure_max_length(Button *, TextEdit &, int) {}
static void textedit_string_set(Button *, TextEdit &edit, const char *str)
{
  snprintf(edit.edit_string, edit.max_string_size, "%s", str);
}
static size_t BLI_strnlen_utf8_ex(const char *, size_t n, size_t *bytes) { *bytes = n; return n; }
static int utf8_step(const char *s, int len, int pos, const int dir)
{
  if (dir == STRCUR_DIR_NEXT) {
    if (pos < len) {
      pos++;
      while (pos < len && (s[pos] & 0xc0) == 0x80) { pos++; }
    }
  }
  else if (pos > 0) {
    pos--;
    while (pos > 0 && (s[pos] & 0xc0) == 0x80) { pos--; }
  }
  return pos;
}
static void BLI_str_cursor_step_utf8(const char *s, int len, int *pos, eStrCursorJumpDirection dir, eStrCursorJumpType, bool)
{
  *pos = utf8_step(s, len, *pos, dir);
}
/* A word, ended by the same kind of marks as in Blender. */
static void BLI_str_cursor_step_bounds_utf8(const char *s, int len, int pos, int *start, int *end)
{
  auto mark = [](char c) { return c == ' ' || c == '.' || c == '*' || c == '/'; };
  *start = *end = pos;
  while (*start > 0 && !mark(s[*start - 1])) { (*start)--; }
  while (*end < len && !mark(s[*end])) { (*end)++; }
}
static int BLI_str_utf8_size_or_error(const char *s)
{
  const unsigned char c = s[0];
  return c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : 4;
}
static void WM_clipboard_text_set(const char *s, bool) { clipboard = s; }
static void MEM_delete_array(char *p) { delete[] p; }

/* Every character is ten pixels wide in the field, which starts at zero. */
static void textedit_set_cursor_pos(Button *but, const void *, const float *xy)
{
  const char *s = but->editstr;
  int pos = 0;
  const int len = int(strlen(s));
  for (int i = 0; i < int(xy[0]) / 10 && pos < len; i++) { pos = utf8_step(s, len, pos, STRCUR_DIR_NEXT); }
  but->pos = pos;
}
struct float2 {
  float v[2];
  float2(const int *i) : v{float(i[0]), float(i[1])} {}
  operator const float *() const { return v; }
};

static void textedit_move(Button *, TextEdit &, eStrCursorJumpDirection, bool, eStrCursorJumpType, bool = false) {}
static bool textedit_copypaste(Button *, TextEdit &, int) { return false; }
static int textedit_autocomplete(bContext *, Button *, HandleButtonData *) { return 0; }
static eStrCursorJumpType textedit_jump_type_from_event(const wmEvent *) { return STRCUR_JUMP_NONE; }
static const char *textedit_undo(void *, int, int *) { return nullptr; }
static void textedit_undo_push(void *, const char *, int) {}
static void textedit_next_but(Block *, Button *, HandleButtonData *) {}
static void textedit_prev_but(Block *, Button *, HandleButtonData *) {}
static void number_pad_tab_ios() {}
static void textbox_jump_line(ButtonTextBox *, eStrCursorJumpDirection, bool) {}
static void textbox_scroll_to_cursor(ButtonTextBox *) {}
static bool searchbox_event(bContext *, void *, Button *, void *, const wmEvent *) { return false; }
static bool searchbox_inside(void *, const int *) { return false; }
static void searchbox_update(bContext *, void *, Button *, bool) {}
static void do_but_extra_operator_icons_mousemove(Button *, HandleButtonData *, const wmEvent *) {}
static bool do_but_extra_operator_icon(bContext *, Button *, HandleButtonData *, const wmEvent *) { return false; }
static void window_to_block_fl(const void *, const Block *, float *, float *) {}
/* The field is in the first row, anything below it is outside. */
static bool button_contains_pt(const Button *, float, float y) { return y < 20; }
static void button_edit_unit_hint_refresh(bContext *, Button *, HandleButtonData *) {}
static void apply_but(bContext *, Block *, Button *, HandleButtonData *, bool) {}
static void button_update_edited(Button *) {}
static void ED_region_tag_redraw(void *) {}
static void ED_region_tag_refresh_ui(void *) {}
static void textedit_end(bContext *C, Button *but, HandleButtonData *data);
static void button_activate_state(bContext *C, Button *but, int state)
{
  HandleButtonData *data = static_cast<HandleButtonData *>(C ? nullptr : nullptr);
  extern HandleButtonData *active_data;
  data = active_data;
  data->state = state;
  if (state == BUTTON_STATE_EXIT && !finished) {
    finished = true;
    textedit_end(C, but, data);
  }
}
HandleButtonData *active_data;

/* @BLENDER@ */

static void textedit_end(bContext *C, Button *but, HandleButtonData *data)
{
  TextEdit &text_edit = data->text_edit;
  wmWindow *win = data->window;
  (void)C;
  /* @END_BLOCK@ */
  committed = data->cancel ? "<cancelled>" : text_edit.edit_string;
  but->editstr = nullptr;
}

/* ------------------------------------------------------------------- Tests */

static Button but;
static HandleButtonData data;
static Block block;
static bContext context;
static const char *scenario = "";
static int failures = 0;

/* What `textedit_begin` does: everything selected, and the keyboard opens with the same. */
static void begin(const char *value, ButtonType type = ButtonType::Num)
{
  static char buffer[256];
  [ui_window hideOnscreenKeyboard];
  queue.clear();
  snprintf(buffer, sizeof(buffer), "%s", value);
  but = Button();
  but.type = type;
  but.editstr = buffer;
  data = HandleButtonData();
  data.window = &the_window;
  data.text_edit.edit_string = buffer;
  active_data = &data;
  finished = false;
  committed = "<none>";
  but.selsta = 0;
  but.selend = but.pos = int(strlen(buffer));
  GHOST_KeyboardProperties keyboard = {};
  keyboard.inital_text_state = GHOST_KeyboardProperties::select_text_range;
  keyboard.text_select_range[0] = but.selsta;
  keyboard.text_select_range[1] = but.selend;
  keyboard.text_string = buffer;
  keyboard.keyboard_type = type == ButtonType::Num || type == ButtonType::NumSlider ?
                               GHOST_KeyboardProperties::decimal_numpad_keyboard_type :
                               GHOST_KeyboardProperties::ascii_keyboard_type;
  [ui_window popupOnscreenKeyboard:keyboard];
}
/* Blender catches up with everything that happened. */
static void run()
{
  while (!queue.empty() && !finished) {
    const wmEvent event = queue.front();
    queue.pop_front();
    if (data.state == BUTTON_STATE_TEXT_SELECTING) {
      do_but_textedit_select(&context, &block, &but, &data, &event);
    }
    else {
      do_but_textedit(&context, &block, &but, &data, &event);
    }
  }
}
static void mouse(int type, int val, int column, int y = 0)
{
  wmEvent event;
  event.type = type;
  event.val = val;
  event.xy[0] = column * 10;
  event.xy[1] = y;
  queue.push_back(event);
}
static void tap(int column) { mouse(LEFTMOUSE, KM_PRESS, column); mouse(LEFTMOUSE, KM_RELEASE, column); }
static void double_tap(int column) { tap(column); mouse(LEFTMOUSE, KM_DBL_CLICK, column); mouse(LEFTMOUSE, KM_RELEASE, column); }
static void drag(int from, int to)
{
  mouse(LEFTMOUSE, KM_PRESS, from);
  mouse(MOUSEMOVE, 0, to);
  mouse(LEFTMOUSE, KM_RELEASE, to);
}
/* The keyboard: typing replaces the selection, delete takes the selection or the character before. */
static void type(const char *text)
{
  [ui_window->text_field replace:[ui_window->text_field selectedRange] with:[NSString stringWithUTF8String:text]];
}
static void erase()
{
  UITextField *field = ui_window->text_field;
  NSRange range = [field selectedRange];
  if (range.length == 0) {
    if (range.location == 0) {
      return;
    }
    range = [field.text rangeOfComposedCharacterSequenceAtIndex:range.location - 1];
  }
  [field replace:range with:@""];
}
static void slide_cursor(int index) { [ui_window->text_field moveSelection:index to:index]; }
static std::string shown() { return ui_window->text_field.text.UTF8String; }
static std::string selected() { return [ui_window->text_field.text substringWithRange:[ui_window->text_field selectedRange]].UTF8String; }
static void done() { [ui_window handleDoneButton]; run(); }

#define EXPECT(a, b) do { const std::string got = (a), want = (b); if (got != want) { failures++; \
  printf("%s: line %d: %s is \"%s\", wanted \"%s\"\n", scenario, __LINE__, #a, got.c_str(), want.c_str()); } } while (0)
#define SAME() do { EXPECT(shown(), std::string(but.editstr)); \
  EXPECT(selected(), std::string(but.editstr).substr(std::min(but.selsta, but.selend), std::abs(but.selend - but.selsta))); \
  EXPECT(std::string(ui_window->toolbar_value_label.text.UTF8String), shown()); } while (0)
/* Where the cursor of the keyboard is, in characters from the start. */
#define CURSOR(n) EXPECT(std::to_string([ui_window->text_field selectedRange].location), std::to_string(n))

int main(int argc, char **argv)
{
  @autoreleasepool {
    ui_window = [[GHOSTUIWindow alloc] init];
    ui_window->text_field = [[UITextField alloc] init];
    ui_window->text_field.delegate = ui_window;
    ui_window->toolbar_value_label = [[UILabel alloc] init];
    ui_window->toolbar_tip_label = [[UILabel alloc] init];
    ui_window->toolbar = [[Bar alloc] init];
    ui_window->system = &the_system;
    ui_window->toolbar_enabled = true;
    /* @SCENARIOS@ */
  }
  return failures ? 1 : 0;
}
