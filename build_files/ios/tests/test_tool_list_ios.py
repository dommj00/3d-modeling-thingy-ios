#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Blender Authors
# SPDX-License-Identifier: GPL-2.0-or-later
"""The list that opens beside the toolbar, along the path Blender takes: `item_menu_hold`, `popup_menu_end`,
`block_func_POPUP`, the column layout, the end of the block and the placing beside the button. The final size is
measured in points. Only fonts, the menu's Python drawing and the window are stand-ins."""
import ast
import importlib.util
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

REPOSITORY = Path(__file__).resolve().parents[3]
EDITORS = REPOSITORY / 'source' / 'blender' / 'editors'
INTERFACE = EDITORS / 'interface'
SCRIPTS = REPOSITORY / 'scripts' / 'startup' / 'bl_ui'
COMPILER = shutil.which('clang++') or shutil.which('c++')


def cut(name, start, end='\n}\n'):
    text = (INTERFACE / name).read_text(encoding='utf-8')
    begin = text.index('\n' + start) + 1
    return text[begin:text.index(end, begin) + len(end)]


def constants(space, path, names):
    lines = path.read_text(encoding='utf-8').splitlines()
    found = [next(line for line in lines if line.startswith(f'constexpr float {name} =')) for name in names]
    return 'namespace %s {\n%s\n}\n' % (space, '\n'.join(found))


def toolbar():
    spec = importlib.util.spec_from_file_location('toolsystem_ios', SCRIPTS / 'space_toolsystem_ios.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def all_tool_names():
    """Every name a tool of any mode can have in a list, as the iPad writes it."""
    names = toolbar()._NAMES
    tree = ast.parse((SCRIPTS / 'space_toolsystem_toolbar.py').read_text(encoding='utf-8'))
    found = {}
    for node in ast.walk(tree):
        if isinstance(node, ast.Call) and getattr(node.func, 'id', '') == 'dict':
            values = {k.arg: k.value.value for k in node.keywords if isinstance(k.value, ast.Constant)}
            if 'idname' in values and 'label' in values:
                found[values['idname']] = names.get(values['idname'], values['label'])
    return sorted(set(found.values()))


LISTS = {
    'Select': ['Tweak', 'Select', 'Circle Select', 'Lasso Select'],
    'Move': ['Move', 'Rotate', 'Scale', 'Scale Cage', 'Transform'],
    'Annotate': ['Annotate', 'Line', 'Polygon', 'Eraser'],
    'Cube': ['Cube', 'Cone', 'Cylinder', 'UV Sphere', 'Ico Sphere'],
    'Breakdowner': ['Break\u00addowner', 'Push', 'Relax'],
    'Mirror': ['X', 'Y', 'Z'],
    'Edit extrude': ['Region', 'Manifold', 'Along Normals', 'Individual', 'To Cursor'],
    'Edit inset': ['Inset', 'Bevel'],
    'Edit loop cut': ['Loop Cut', 'Offset Loop Cut'],
    'Sculpt': ['Box Mask', 'Lasso Mask', 'Line Mask', 'Polyline Mask'],
}


def c_string(text):
    return '"' + ''.join(f'\\{byte:03o}' for byte in text.encode('utf-8')) + '"'


def program():
    lists = dict(LISTS)
    names = all_tool_names()
    for i in range(0, len(names), 5):
        lists[f'all {i}'] = names[i:i + 5]
    tables = ',\n'.join('{%s, {%s}}' % (c_string(key), ', '.join(map(c_string, value)))
                        for key, value in lists.items())
    module = toolbar()
    layout = 'interface_layout.cc'
    menu = 'regions/interface_region_menu_popup.cc'
    popup = 'regions/interface_region_popup.cc'
    block = 'interface.cc'
    end_of_block = cut(block, '  /* handle pending stuff */', '  /* Update bounds of all views')
    end_of_block = end_of_block[:end_of_block.rindex('  /* Update bounds of all views')]
    return ''.join((
        PRELUDE, f'static const float TOOL_SCALE_Y = {module.TOOL_SCALE_Y}f, SUBMENU_WIDTH = {module.SUBMENU_WIDTH}f;\n',
        BUTTONS,
        constants('toolbar_ios', EDITORS / 'include/ED_toolbar_ios.hh',
                  ('SCREEN_POINTS', 'BUTTON_WIDTH')),
        constants('tool_ios', INTERFACE / 'interface_tool_ios.hh', ('TOOL_LIST_BORDER', 'TOOL_LIST_GAP')),
        'using namespace toolbar_ios;\nusing namespace tool_ios;\n', cut('interface_tool_ios.cc', 'bool tool_list_fit_ios('),
        cut(layout, 'constexpr TextIconPadFactor text_pad_default', '\n'),
        cut(layout, 'constexpr TextIconPadFactor text_pad_compact', '\n'),
        cut(layout, 'static int text_icon_width_ex('), cut(layout, 'int2 Item::size() const'),
        cut(layout, 'int2 Item::offset() const'), cut(layout, 'static void item_position('),
        cut(layout, 'static void item_scale('),
        cut(layout, 'void LayoutInternal::layout_add_but(').split('  if (layout->child_items_layout_) {')[0],
        '  layout->items_.append(bitem);\n  but->layout = layout;\n}\n',
        cut(layout, 'static int spaces_after_column_item('), cut(layout, 'void LayoutColumn::estimate_impl()'),
        cut(layout, 'void LayoutColumn::resolve_impl()'), cut(layout, 'void Layout::estimate()'),
        cut(layout, 'void Layout::resolve()'), cut(layout, 'static int2 layout_end('),
        cut(layout, 'static void layout_add_padding_button('), cut(layout, 'Layout &block_layout('),
        cut(layout, 'int2 block_layout_resolve('),
        cut(block, 'void block_translate('), cut(block, 'static bool but_is_row_alignment_group('),
        cut(block, 'static void block_bounds_calc_text('), cut(block, 'void block_bounds_calc(Block *block)'),
        cut(block, 'static void block_bounds_calc_popup('), cut(block, 'void block_bounds_set_menu('),
        cut(block, 'void block_bounds_set_normal('), cut(block, 'void block_bounds_set_text('),
        'static void block_end(Block *block, wmWindow *window, const int xy[2])\n{\n  int *r_xy = nullptr;\n'
        '  ARegion *region = nullptr;\n  const bContext *C = nullptr;\n',
        end_of_block, '}\n',
        cut(menu, 'struct PopupMenu {', '\n};\n'), cut(menu, 'static void popup_menu_create_block('),
        cut(menu, 'static Block *block_func_POPUP('), cut(menu, 'PopupMenu *popup_menu_begin_ex('),
        cut(menu, 'PopupMenu *popup_menu_begin('), cut(menu, 'void popup_menu_but_set('),
        CREATE, cut(menu, 'void popup_menu_end('), cut(menu, 'Layout *popup_menu_layout('),
        MENU_DRAW, cut(layout, 'static void item_menu_hold('),
        cut(popup, 'static void popup_block_position('),
        cut('interface_popup_fit_ios.hh', 'inline float popup_fit_offset_ios('),
        cut(popup, 'static void popup_block_clip('),
        cut('interface_dropdown_ios.cc', 'static void tool_list_place_ios('),
        cut('interface_dropdown_ios.cc', 'void dropdown_place_ios('),
        MAIN.replace('@LISTS@', tables)))


PRELUDE = r'''
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#define OS_IOS 1
#define ELEM(v, a, ...) elem(v, a, ##__VA_ARGS__)
template<typename T, typename... A> bool elem(const T &v, const A &...a) { return ((v == a) || ...); }
#define BLI_assert(a) do { if (!(a)) { printf("assert line %d\n", __LINE__); exit(1); } } while (0)
#define ATTR_UNUSED
#define IFACE_(s) s
#define RPT_(s) s
struct int2 {
  int x, y;
  int2() : x(0), y(0) {}
  int2(int x, int y) : x(x), y(y) {}
  int operator[](int i) const { return i ? y : x; }
  int &operator[](int i) { return i ? y : x; }
};
struct float2 {
  float v[2];
  operator const float *() const { return v; }
};
struct StringRef : std::string_view {
  using std::string_view::string_view;
  StringRef(std::string_view s) : std::string_view(s) {}
  bool is_empty() const { return empty(); }
};
#define STRPREFIX(a, b) (strncmp(a, b, strlen(b)) == 0)
struct rctf { float xmin, xmax, ymin, ymax; };
struct rcti { int xmin, xmax, ymin, ymax; };
static float BLI_rctf_size_x(const rctf *r) { return r->xmax - r->xmin; }
static float BLI_rctf_size_y(const rctf *r) { return r->ymax - r->ymin; }
static int BLI_rcti_size_x(const rcti *r) { return r->xmax - r->xmin; }
static int BLI_rcti_size_y(const rcti *r) { return r->ymax - r->ymin; }
static float BLI_rctf_cent_x(const rctf *r) { return (r->xmin + r->xmax) / 2; }
static float BLI_rctf_cent_y(const rctf *r) { return (r->ymin + r->ymax) / 2; }
static void BLI_rctf_translate(rctf *r, float x, float y) { r->xmin += x; r->xmax += x; r->ymin += y; r->ymax += y; }
static void BLI_rctf_init_minmax(rctf *r) { *r = {FLT_MAX, -FLT_MAX, FLT_MAX, -FLT_MAX}; }
static void BLI_rctf_union(rctf *a, const rctf *b)
{
  a->xmin = std::min(a->xmin, b->xmin); a->xmax = std::max(a->xmax, b->xmax);
  a->ymin = std::min(a->ymin, b->ymin); a->ymax = std::max(a->ymax, b->ymax);
}
static bool BLI_rcti_clamp(rcti *r, const rcti *bounds, int *)
{
  if (r->xmax > bounds->xmax) { r->xmin -= r->xmax - bounds->xmax; r->xmax = bounds->xmax; }
  if (r->xmin < bounds->xmin) { r->xmax += bounds->xmin - r->xmin; r->xmin = bounds->xmin; }
  if (r->ymax > bounds->ymax) { r->ymin -= r->ymax - bounds->ymax; r->ymax = bounds->ymax; }
  if (r->ymin < bounds->ymin) { r->ymax += bounds->ymin - r->ymin; r->ymin = bounds->ymin; }
  return true;
}
static float max_ff(float a, float b) { return a > b ? a : b; }
static int min_ii(int a, int b) { return a < b ? a : b; }
static void copy_v2_v2_int(int *a, const int *b) { a[0] = b[0]; a[1] = b[1]; }
static void zero_v2_int(int *a) { a[0] = a[1] = 0; }

/* An iPad: two pixels for each point of the screen at the default scale. */
static struct { float pixelsize = 2; int widget_unit = 40; int flag = 0; float scale_factor = 2; } U;
#define UI_SCALE_FAC U.scale_factor
#define UI_UNIT_X U.widget_unit
#define UI_UNIT_Y U.widget_unit
#define UI_MENU_PADDING int(0.2f * UI_UNIT_Y)
#define UI_MENU_WIDTH_MIN (UI_UNIT_Y * 9)
#define UI_MENU_SUBMENU_PADDING (6 * UI_SCALE_FAC)
#define UI_SCREEN_MARGIN 10
#define UI_POPUP_MENU_TOP int(10 * UI_SCALE_FAC)
#define USER_MENU_CLOSE_LEAVE 1
static float points(const float pixels) { return pixels * 1.2375f / U.scale_factor; }

enum class ButtonType { But, Label, Sepr, SeprLine, SeprSpacer, Pulldown, Color, Popover };
struct SafetyRect { rctf safety, parent; };
struct bContextStore;
enum class ItemType { Button, LayoutRow, LayoutColumn, LayoutRoot, LayoutBox, LayoutPanelHeader, LayoutPanelBody };
enum class LayoutType { Panel, Header, Toolbar, Menu, VerticalBar, PieMenu };
enum class LayoutDirection { Horizontal, Vertical };
enum class LayoutAlign { Expand, Left, Center, Right };
enum class EmbossType { Emboss, Pulldown, Undefined };
namespace wm { enum class OpCallContext { InvokeRegionWin, ExecRegionWin }; }
enum { BLOCK_LOOP = 1, BLOCK_POPUP_HOLD = 2, BLOCK_POPUP_MEMORY = 4, BLOCK_MOVEMOUSE_QUIT = 8, BLOCK_NUMSELECT = 16,
       BLOCK_NO_WIN_CLIP = 32 };
enum BlockBoundsCalc { BLOCK_BOUNDS_NONE, BLOCK_BOUNDS, BLOCK_BOUNDS_TEXT, BLOCK_BOUNDS_POPUP_MOUSE,
                       BLOCK_BOUNDS_POPUP_MENU, BLOCK_BOUNDS_POPUP_CENTER, BLOCK_BOUNDS_PIE_CENTER };
enum { BLOCK_THEME_STYLE_POPUP = 1, BLOCK_CONTAINS_SUBMENU_BUT = 1 };
enum { UI_DIR_UP = 1, UI_DIR_DOWN = 2, UI_DIR_LEFT = 4, UI_DIR_RIGHT = 8, UI_DIR_CENTER_X = 16,
       UI_DIR_CENTER_Y = 32, UI_DIR_ALL = 15 };
enum { BUT_ALIGN_TOP = 1, BUT_ALIGN_LEFT = 2, BUT_TEXT_LEFT = 4, BUT_INACTIVE = 8, BUT_DISABLED = 16,
       BUT_BOX_ITEM = 32, UI_SELECT_DRAW = 64 };
enum { RGN_TYPE_TOOLS = 1, RGN_TYPE_HEADER = 2 };
enum { RGN_ALIGN_LEFT = 1, RGN_ALIGN_RIGHT = 2, RGN_ALIGN_BOTTOM = 3 };
#define RGN_ALIGN_ENUM_FROM_MASK(a) (a)
#define RGN_TYPE_IS_HEADER_ANY(a) ((a) == RGN_TYPE_HEADER)
#define ICON_NONE 0

struct Block;
struct Layout;
struct LayoutRoot;
struct Button {
  ButtonType type = ButtonType::But;
  rctf rect = {};
  std::string drawstr, str;
  int alignnr = 0, drawflag = 0, flag = 0, icon = 0;
  Layout *layout = nullptr;
  Block *block = nullptr;
  const bContextStore *context = nullptr;
  const char *hold_argN = nullptr;
};
struct Buttons {
  std::vector<std::unique_ptr<Button>> list;
  bool is_empty() const { return list.empty(); }
  std::unique_ptr<Button> *begin() { return list.data(); }
  std::unique_ptr<Button> *end() { return list.data() + list.size(); }
};
struct Layouts {
  std::vector<LayoutRoot *> list;
  void *first_ = nullptr;
  std::vector<std::reference_wrapper<LayoutRoot>> items_mutable();
  void clear_no_delete() { list.clear(); }
};
struct Panel;
struct Block {
  Buttons buttons_ptrs;
  rctf rect = {}, safety = {};
  int flag = 0, content_hints = 0, direction = 0, alignnr = 0, puphash = 0;
  BlockBoundsCalc bounds_type = BLOCK_BOUNDS_NONE;
  int bounds = 0, minbounds = 0, bounds_offset[2] = {};
  float aspect = 1.0f;
  bool active = true, is_dropdown_ios = false;
  Layouts layouts;
  Layout *curlayout = nullptr;
  struct PopupBlockHandle *handle = nullptr;
  struct SafetyList : std::vector<SafetyRect *> {
    void free_no_destruct() { clear(); }
  } saferct;
  Panel *panel = nullptr;
  struct PieData *pie_data = nullptr;
  Button *first_but() { return buttons_ptrs.list[0].get(); }
  std::vector<std::reference_wrapper<Button>> buttons()
  {
    std::vector<std::reference_wrapper<Button>> all;
    for (auto &but : buttons_ptrs.list) { all.push_back(*but); }
    return all;
  }
};

template<typename T> struct List {
  std::vector<T> all;
  bool is_empty() const { return all.empty(); }
  size_t size() const { return all.size(); }
  const T *begin() const { return all.data(); }
  const T *end() const { return all.data() + all.size(); }
  T first() const { return all.front(); }
  T last() const { return all.back(); }
  void append(T item) { all.push_back(item); }
};
struct Item {
  ItemType type_;
  bool fixed_ = false;
  ItemType type() const { return type_; }
  int2 size() const;
  int2 offset() const;
  bool fixed_size() const { return fixed_; }
  void fixed_size_set(bool f) { fixed_ = f; }
};
struct ButtonItem : Item { Button *but = nullptr; ButtonItem() { type_ = ItemType::Button; } };
struct uiStyle;
struct LayoutRoot {
  LayoutType type;
  const uiStyle *style;
  Block *block;
  int padding, emw = 0, emh = 0;
  wm::OpCallContext opcontext;
  LayoutDirection direction;
  Layout *layout;
};
struct bContextStore;
struct Layout : Item {
  List<Item *> items_;
  LayoutRoot *root_;
  int x_ = 0, y_ = 0, w_ = 0, h_ = 0, space_ = 0;
  float scale_x_ = 0, scale_y_ = 0, units_x_ = 0, units_y_ = 0;
  Layout(ItemType type, LayoutRoot *root) : root_(root) { type_ = type; }
  virtual ~Layout() = default;
  const List<Item *> &items() const { return items_; }
  int2 size() const { return {w_, h_}; }
  float scale_x() const { return scale_x_; }
  float scale_y() const { return scale_y_; }
  float ui_units_x() const { return units_x_; }
  float ui_units_y() const { return units_y_; }
  LayoutRoot *root() const { return root_; }
  Block *block() const { return root_->block; }
  bool align() const { return false; }
  bool active() const { return true; }
  bool enabled() const { return true; }
  bool variable_size() const { return false; }
  LayoutAlign alignment() const { return LayoutAlign::Expand; }
  void active_set(bool) {}
  void enabled_set(bool) {}
  void emboss_set(EmbossType) {}
  void use_property_decorate_set(bool) {}
  void operator_context_set(wm::OpCallContext) {}
  void context_copy(const bContextStore *) {}
  void context_set_from_but(const Button *) {}
  void label(const char *, int) {}
  void separator() {}
  void estimate();
  void resolve();
  virtual void estimate_impl() {}
  virtual void resolve_impl() {}
};
struct LayoutColumn : Layout {
  LayoutColumn(LayoutRoot *root) : Layout(ItemType::LayoutColumn, root) {}
  LayoutColumn(ItemType type, LayoutRoot *root) : Layout(type, root) {}
  void estimate_impl() override;
  void resolve_impl() override;
};
struct LayoutRow : Layout { LayoutRow(ItemType type, LayoutRoot *root) : Layout(type, root) {} };
struct LayoutRootPieMenu : Layout { LayoutRootPieMenu(LayoutRoot *root) : Layout(ItemType::LayoutRoot, root) {} };
std::vector<std::reference_wrapper<LayoutRoot>> Layouts::items_mutable()
{
  std::vector<std::reference_wrapper<LayoutRoot>> all;
  for (LayoutRoot *root : list) { all.push_back(*root); }
  return all;
}
struct LayoutInternal {
  static void layout_add_but(Layout *layout, Button *but);
  static void layout_offset_size_set(Layout *l, int x, int y, int w, int h) { l->x_ = x; l->y_ = y; l->w_ = w; l->h_ = h; }
  static void layout_space_set(Layout *l, int space) { l->space_ = space; }
  static void layout_estimate(Layout *l) { l->estimate(); }
  static void layout_resolve(Layout *l) { l->resolve(); }
};
struct ItemInternal {
  static bool box_item(const Item *) { return false; }
  static void box_item_set(Item *, bool) {}
};
template<typename T, typename... A> T *MEM_new(const char *, A &&...args) { return new T(std::forward<A>(args)...); }
template<typename T> T *MEM_new_zeroed(const char *) { return new T(); }
template<typename T> void MEM_delete(T *p) { delete p; }
static void create_title_button(Layout &, const char *, int) {}
static bool button_menu_draw_as_popover(const Button *) { return false; }
static void BLI_addhead(Block::SafetyList *list, SafetyRect *r) { list->push_back(r); }
static void BLI_duplicatelist(Block::SafetyList *, const Block::SafetyList *) {}
static void BLI_addtail(Layouts *list, LayoutRoot *root) { list->list.push_back(root); list->first_ = root; }
static void layout_free(Layout *layout)
{
  for (Item *item : layout->items_) {
    if (item->type() == ItemType::Button) { static_cast<ButtonItem *>(item)->but->layout = nullptr; delete static_cast<ButtonItem *>(item); }
  }
  delete layout;
}
static void item_align(Layout *, int) {}
static void dropdown_rows_stretch_ios(Block *) {}
static void label_markdown_create_link_buttons(Block *) {}
static void item_flag(Layout *, int) {}
static void button_update(Button *but) { but->drawstr = but->str; }

struct Widget { int uifont_id = 0; };
struct uiStyle { Widget widget; int templatespace = 8; };
using uiFontStyle = Widget;
static const uiStyle *style_get() { static uiStyle style; return &style; }
static const uiStyle *style_get_dpi() { return style_get(); }
#define UI_FSTYLE_WIDGET (&style_get()->widget)
static void fontstyle_set(const Widget *) {}
/* About what the widget font takes on the iPad. */
static float BLF_width(int, const char *, size_t length) { return 10.0f * length; }
static float fontstyle_string_width_with_block_aspect(const Widget *, std::string_view text, float) { return 10.0f * text.size(); }
static float dropdown_text_scale_ios(const Block *) { return 1.0f; }
struct TextIconPadFactor { float text, icon, icon_only; };
static bool layout_variable_size(Layout *) { return true; }

struct wmEvent { int xy[2]; };
struct WindowRuntime { wmEvent *eventstate; int modalhandlers; };
struct wmWindow { WindowRuntime *runtime; };
struct ARegionRuntime { std::vector<Block *> uiblocks; };
struct ARegion { int regiontype; int alignment; rcti winrct; ARegionRuntime *runtime; };
struct MenuType { const std::vector<const char *> *names; };
struct bContext { wmWindow *window; ARegion *region; };
static wmWindow *CTX_wm_window(bContext *C) { return C->window; }
static ARegion *CTX_wm_region(bContext *C) { return C->region; }
static int2 WM_window_native_pixel_size(const wmWindow *) { return {1640, 2360}; }
static void WM_event_add_mousemove(wmWindow *) {}
static float rows_low = 0.0f, rows_high = 0.0f;
static void ED_file_screen_popup_room_ios(const wmWindow *, float *low, float *high)
{
  if (rows_high != 0.0f) {
    *low = std::max(*low, rows_low);
    *high = std::min(*high, rows_high);
  }
}
static MenuType the_menu;
static MenuType *WM_menutype_find(const char *, bool) { return &the_menu; }
struct PopupRangeIOS { float low = 0, high = 0; bool is_above = false; };
struct PopupBlockHandle {
  ARegion *region = nullptr;
  bool refresh = false, popup = false, is_covered_ios = false;
  int grab_xy_prev[2] = {};
  rctf prev_butrct = {}, prev_block_rect = {};
  float max_size_x = 0, max_size_y = 0;
  int prev_dir1 = 0, prev_dir2 = 0, direction = 0, prev_bounds_offset[2] = {};
  int window_size_ios[2] = {};
  PopupRangeIOS range_ios;
  float limit_ios = 0;
};
struct LayoutPanelBody { float start_y, end_y; };
struct Panel { float sizex, sizey; struct R { struct { std::vector<LayoutPanelBody> bodies, headers; } layout_panels; } *runtime; };
using LayoutPanelHeader = LayoutPanelBody;
static void block_to_window_rctf(const ARegion *region, const Block *, rctf *dst, const rctf *src)
{
  *dst = *src;
  BLI_rctf_translate(dst, region->winrct.xmin, region->winrct.ymin);
}
static void block_region_set(Block *block, ARegion *region) { region->runtime->uiblocks.push_back(block); }
static int BLI_findindex(const std::vector<Block *> *list, const Block *block)
{
  for (size_t i = 0; i < list->size(); i++) { if ((*list)[i] == block) { return int(i); } }
  return -1;
}
static void block_flag_enable(Block *block, int flag) { block->flag |= flag; }
static void block_theme_style_set(Block *, int) {}
static void block_direction_set(Block *block, char direction) { block->direction = direction; }
static Block *block_begin(bContext *, ARegion *, std::string_view, EmbossType) { return new Block(); }
static int popup_menu_hash(std::string_view) { return 1; }
static Button *popup_menu_memory_get(Block *) { return nullptr; }
static bool button_is_editable(const Button *but) { return but->type == ButtonType::But; }
static void button_activate_over(bContext *, ARegion *, Button *) {}
static bool view_target_is_gone_ios(bContext *, PopupBlockHandle *) { return false; }
static void dropdown_header_ios(Block *, Button *, bool) {}
static void dropdown_header_finish_ios(Block *) {}
static float dropdown_min_width_ios(const Block *, const Button *, float width) { return width; }
static bool tool_is_action_ios(const Button *) { return false; }
static bool dropdown_is_touch_ios(const Block *block) { return block->is_dropdown_ios && (block->flag & BLOCK_POPUP_HOLD) == 0; }
static bool block_is_menu(const Block *) { return false; }
static bool is_menu_or_popover(const Block *block) { return block->is_dropdown_ios; }
static bool tab_tile_is_ios(const Button *) { return false; }
static bool block_is_popover(const Block *) { return false; }
static void ED_region_tag_redraw(ARegion *) {}
static void range_init(ARegion *, Button *, Block *, float, const float *, const float *) {}
static void popup_place_in_range_ios(const PopupRangeIOS &, float &, float &) {}
static void submenu_offset(const rctf &, const rctf &, const float *, const float *, float *) {}
static void block_bounds_calc_centered(wmWindow *, Block *) {}
static Button *block_active_default_button_find(Block *) { return nullptr; }
enum { BLOCK_NO_ACCELERATOR_KEYS = 64, BLOCK_SHOW_SHORTCUT_ALWAYS = 128 };
static void block_align_calc(Block *, const ARegion *) {}
static void menu_block_set_keyaccels(Block *) {}
static void menu_block_set_keymaps(const bContext *, Block *) {}
void block_bounds_set_normal(Block *block, int addval);
static void block_bounds_calc_post_centered(Block *) {}
static void block_bounds_calc_centered_pie(Block *) {}
'''

BUTTONS = r'''
/* What `uiDefBut` does for a button made in a layout. */
static Button *uiDefBut(Block *block, ButtonType type, const char *str, int x, int y, int w, int h, void *, float,
                        float, const char *)
{
  auto but = std::make_unique<Button>();
  but->type = type;
  but->str = but->drawstr = str;
  but->rect = {float(x), float(x + w), float(y), float(y + h)};
  but->block = block;
  Button *result = but.get();
  block->buttons_ptrs.list.push_back(std::move(but));
  if (block->curlayout) {
    LayoutInternal::layout_add_but(block->curlayout, result);
  }
  return result;
}
'''

# `popup_block_create` runs the block function and ends the block, as `popup_block_refresh` does.
CREATE = r'''
static Block *opened = nullptr;
static PopupBlockHandle *opened_handle = nullptr;
static PopupBlockHandle *popup_block_create(bContext *C, ARegion *, Button *, void *,
                                            Block *(*create)(bContext *, PopupBlockHandle *, void *), void *arg,
                                            void *, bool)
{
  static ARegionRuntime runtime;
  static ARegion region = {0, 0, {}, &runtime};
  runtime.uiblocks.clear();
  auto *handle = new PopupBlockHandle();
  handle->region = &region;
  Block *block = create(C, handle, arg);
  block->handle = handle;
  block->flag |= BLOCK_LOOP;
  const int xy[2] = {static_cast<PopupMenu *>(arg)->mx, static_cast<PopupMenu *>(arg)->my};
  block_end(block, C->window, xy);
  opened = block;
  opened_handle = handle;
  return handle;
}
static void popup_handlers_add(bContext *, int *, PopupBlockHandle *, int) {}
'''

MENU_DRAW = r'''
static void menutype_draw(bContext *, MenuType *type, Layout *layout)
{
  /* What `WM_MT_toolsystem_submenu.draw` and the menu of Mirror do. */
  layout->scale_y_ = TOOL_SCALE_Y;
  layout->units_x_ = SUBMENU_WIDTH;
  Block *block = layout->block();
  for (const char *name : *type->names) {
    const int w = text_icon_width_ex(layout, name, 1, text_pad_default, UI_FSTYLE_WIDGET);
    uiDefBut(block, ButtonType::But, name, 0, 0, w, UI_UNIT_Y, nullptr, 0, 0, "");
  }
}
'''

MAIN = r'''
struct ToolList { const char *title; std::vector<const char *> names; };
static int failures = 0;
#define EXPECT(expr, ...) do { if (!(expr)) { failures++; printf("%s: line %d: %s  ", list.title, __LINE__, #expr); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main()
{
  const std::vector<ToolList> lists = {@LISTS@};
  wmEvent event = {{1500, 1500}};
  WindowRuntime window_runtime = {&event, 0};
  wmWindow window = {&window_runtime};

  /* The toolbar at the right and at the left edge of a portrait window, 72 points wide, and a button of
   * 64 x 60 points near its top, in the middle and near its bottom. */
  const float wide = 64 / 1.2375f * U.scale_factor, high = 60 / 1.2375f * U.scale_factor;
  const int bar = int(72 / 1.2375f * U.scale_factor), gap = int(8 / 1.2375f * U.scale_factor);
  for (const ToolList &list : lists) {
    for (const bool right : {true, false}) {
      for (const float button_y : {1700.0f, 900.0f, 20.0f}) {
        ARegion toolbar = {RGN_TYPE_TOOLS, right ? RGN_ALIGN_RIGHT : RGN_ALIGN_LEFT,
                           {right ? 1640 - gap - bar : gap, right ? 1640 - gap : gap + bar, 100, 2000}, nullptr};
        bContext C = {&window, &toolbar};
        Block toolbar_block;
        Button but;
        const float inset = (bar - wide) / 2;
        but.rect = {inset, inset + wide, button_y, button_y + high};
        but.drawstr = but.str = list.names[0];
        but.block = &toolbar_block;
        but.hold_argN = "menu";
        the_menu.names = &list.names;

        item_menu_hold(&C, &toolbar, &but);

        Block *block = opened;
        block->aspect = but.block->aspect;
        popup_block_position(&window, &toolbar, &but, block);
        dropdown_place_ios(&window, &toolbar, &but, block);
        popup_block_clip(&window, block);

        const float width = points(BLI_rctf_size_x(&block->rect));
        if (right && button_y == 900.0f) {
          printf("WIDTH %s %.1f\n", list.title, width);
        }
        EXPECT(width >= 76 && width <= 80, "the list is %.1f points wide", width);
        std::vector<Button *> items;
        for (Button &item : block->buttons()) {
          if (item.type != ButtonType::Sepr) {
            items.push_back(&item);
          }
        }
        EXPECT(items.size() == list.names.size(), "%zu buttons", items.size());
        for (const Button *item : items) {
          const float w = points(BLI_rctf_size_x(&item->rect)), h = points(BLI_rctf_size_y(&item->rect));
          EXPECT(w >= 63 && w <= 65 && h >= 59 && h <= 61, "a button is %.1f x %.1f", w, h);
          EXPECT(item->rect.xmin >= block->rect.xmin && item->rect.xmax <= block->rect.xmax &&
                     item->rect.ymin >= block->rect.ymin && item->rect.ymax <= block->rect.ymax,
                 "a button is outside the list");
        }
        /* The border is the same all around. */
        const float side = points(items[0]->rect.xmin - block->rect.xmin);
        const float top = points(block->rect.ymax - items.front()->rect.ymax);
        const float bottom = points(items.back()->rect.ymin - block->rect.ymin);
        EXPECT(std::abs(side - 7) <= 1.5f && std::abs(top - 7) <= 1.5f && std::abs(bottom - 7) <= 1.5f,
               "border %.1f, %.1f above, %.1f below", side, top, bottom);
        const float space = points(right ? toolbar.winrct.xmin - block->rect.xmax :
                                           block->rect.xmin - toolbar.winrct.xmax);
        EXPECT(space >= 4 && space <= 8, "%.1f points between the list and the toolbar", space);
        EXPECT(block->rect.ymin >= UI_SCREEN_MARGIN && block->rect.ymax <= 2360 - UI_POPUP_MENU_TOP, "off the screen");
        /* Next to the button that opened it. */
        const float low = toolbar.winrct.ymin + button_y, top_of_button = low + high;
        EXPECT(block->rect.ymin < top_of_button && block->rect.ymax > low, "not beside its button");
      }
    }
  }
  /* The file screen's native rows cover the top and the bottom of the window. A list that would
   * reach under them moves clear, with its entries, and a very tall one keeps its first in sight. */
  const ToolList list = {"file screen", {}};
  rows_low = 230.0f;
  rows_high = 1900.0f;
  for (const rctf rect : {rctf{400, 800, 40, 700}, rctf{400, 800, 1700, 2300}, rctf{400, 800, 100, 2300}}) {
    Block block;
    Button *top = uiDefBut(&block, ButtonType::But, "X", 400, int(rect.ymax) - 60, 400, 60, nullptr, 0, 0, "");
    Button *bottom = uiDefBut(&block, ButtonType::But, "-Z", 400, int(rect.ymin), 400, 60, nullptr, 0, 0, "");
    block.rect = rect;
    popup_block_clip(&window, &block);
    EXPECT(block.rect.ymin >= rows_low && block.rect.ymax <= rows_high, "%.0f to %.0f", block.rect.ymin,
           block.rect.ymax);
    EXPECT(top->rect.ymax <= rows_high && top->rect.ymin >= rows_low, "the first entry is covered");
    if (rect.ymax - rect.ymin <= rows_high - rows_low) {
      EXPECT(bottom->rect.ymin >= rows_low, "the last entry is covered");
    }
  }
  return failures ? 1 : 0;
}
'''


@unittest.skipUnless(COMPILER, 'requires a C++ compiler')
class ToolListTests(unittest.TestCase):
    def test_every_list_is_as_narrow_as_the_toolbar_and_opens_beside_it(self):
        with tempfile.TemporaryDirectory(prefix='blender-tool-list-') as directory:
            root = Path(directory)
            (root / 'main.cc').write_text(program(), encoding='utf-8')
            build = subprocess.run([COMPILER, '-std=c++20', '-w', '-g', '-fsanitize=address,undefined',
                                    '-fno-sanitize-recover=all', str(root / 'main.cc'), '-o', str(root / 'main')],
                                   capture_output=True, text=True, timeout=300)
            self.assertEqual(build.returncode, 0, build.stderr)
            result = subprocess.run([str(root / 'main')], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout[:3000] + result.stderr[:3000])


if __name__ == '__main__':
    unittest.main()
