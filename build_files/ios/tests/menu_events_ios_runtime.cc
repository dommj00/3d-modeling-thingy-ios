/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* A finger in the menus of the iPad, from the events of the window to what a row does. All of
 * `interface_handlers.cc` is in this program, with the functions of the window manager that keep
 * and call its handlers. Only what builds and draws a menu is made up. See
 * `test_menu_events_ios_runtime.py`. */

#include "interface_handlers.cc"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

static std::string test_name;

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: %s line %d: %s\n", test_name.c_str(), __LINE__, #expr); \
      std::exit(1); \
    } \
  } while (0)

void _BLI_assert_print_pos(const char *file, int line, const char * /*function*/, const char *id)
{
  printf("FAIL: %s: assert %s:%d: %s\n", test_name.c_str(), file, line, id);
  std::exit(1);
}
void _BLI_assert_print_extra(const char *str)
{
  printf("%s\n", str);
}
void _BLI_assert_print_backtrace() {}
void _BLI_assert_abort() {}
void _BLI_assert_unreachable_print(const char *file, int line, const char * /*function*/)
{
  printf("FAIL: %s: unreachable %s:%d\n", test_name.c_str(), file, line);
  std::exit(1);
}

/** Called in place of every function that isn't in this program. */
extern "C" void test_missing(const char *name)
{
  printf("FAIL: %s: %s is needed by the test\n", test_name.c_str(), name);
  std::exit(1);
}

extern "C" bool GHOST_IOS_HasHardwareKeyboard()
{
  return false;
}

void CLG_logref_register(CLG_LogRef * /*clg_ref*/) {}

namespace blender {

UserDef U;
Global G;
namespace colorspace {
float3x3 rec709_to_scene_linear;
bool scene_linear_is_rec709 = true;
}  // namespace colorspace
int BLI_sortutil_cmp_int(const void * /*a*/, const void * /*b*/)
{
  return 0;
}

/* -------------------------------------------------------------------- */
/* Context. */

struct bContext {
  wmWindowManager *wm;
  wmWindow *window;
  ScrArea *area;
  ARegion *region, *popup;
};

static bScreen *screen;

wmWindowManager *CTX_wm_manager(const bContext *C)
{
  return C->wm;
}
wmWindow *CTX_wm_window(const bContext *C)
{
  return C->window;
}
bScreen *CTX_wm_screen(const bContext * /*C*/)
{
  return screen;
}
bScreen *BKE_workspace_active_screen_get(const WorkSpaceInstanceHook * /*hook*/)
{
  return screen;
}
ScrArea *CTX_wm_area(const bContext *C)
{
  return C->area;
}
ARegion *CTX_wm_region(const bContext *C)
{
  return C->region;
}
ARegion *CTX_wm_region_popup(const bContext *C)
{
  return C->popup;
}
void CTX_wm_window_set(bContext *C, wmWindow *window)
{
  *C = {C->wm, window, nullptr, nullptr, nullptr};
}
void CTX_wm_area_set(bContext *C, ScrArea *area)
{
  C->area = area;
  C->region = nullptr;
}
void CTX_wm_region_set(bContext *C, ARegion *region)
{
  C->region = region;
}
void CTX_wm_region_popup_set(bContext *C, ARegion *region)
{
  C->popup = region;
}
Scene *CTX_data_scene(const bContext * /*C*/)
{
  return nullptr;
}
float BKE_scene_frame_get(const Scene * /*scene*/)
{
  return 1.0f;
}
void CTX_store_set(bContext * /*C*/, const bContextStore * /*store*/) {}
const PointerRNA *CTX_store_ptr_lookup(const bContextStore *store,
                                       const StringRef /*name*/,
                                       const StructRNA * /*type*/)
{
  /* The bar only stores its viewport. */
  return reinterpret_cast<const PointerRNA *>(store);
}

/* -------------------------------------------------------------------- */
/* What isn't about events. */

static int mousemoves_num = 0;
static std::vector<wmTimer *> timers;

void WM_event_add_mousemove(wmWindow * /*win*/)
{
  mousemoves_num++;
}
wmTimer *WM_event_timer_add(wmWindowManager * /*wm*/,
                            wmWindow * /*win*/,
                            const wmEventType /*event_type*/,
                            const double /*time_step*/)
{
  timers.push_back(MEM_new<wmTimer>(__func__));
  return timers.back();
}
void WM_event_timer_remove(wmWindowManager * /*wm*/, wmWindow * /*win*/, wmTimer *timer)
{
  timers.erase(std::find(timers.begin(), timers.end(), timer));
  MEM_delete(timer);
}
int WM_event_drag_threshold(const wmEvent * /*event*/)
{
  return 6;
}
int2 WM_window_native_pixel_size(const wmWindow *win)
{
  return {win->sizex, win->sizey};
}
/* No file screen is open here. */
void ED_file_screen_popup_room_ios(const wmWindow * /*win*/, float * /*low*/, float * /*high*/) {}
void WM_cursor_set(wmWindow * /*win*/, int /*cursor*/) {}
void WM_cursor_modal_restore(wmWindow * /*win*/) {}
void WM_cursor_grab_enable(wmWindow * /*win*/, eWM_CursorWrapAxis, const rcti *, bool) {}
void WM_cursor_grab_disable(wmWindow * /*win*/, const int * /*mouse_ungrab_xy*/) {}
bool WM_cursor_modal_is_set_ok(const wmWindow * /*win*/)
{
  return true;
}
void WM_tooltip_clear(bContext * /*C*/, wmWindow * /*win*/) {}
void WM_tooltip_timer_init_ex(bContext * /*C*/,
                              wmWindow * /*win*/,
                              ScrArea * /*area*/,
                              ARegion * /*region*/,
                              wmTooltipInitFn /*init*/,
                              double /*delay*/)
{
}
void WM_cursor_modal_set(wmWindow * /*win*/, int /*val*/) {}
double BLI_time_now_seconds()
{
  return 1000.0;
}
const char *BLT_translate_do_iface(const char * /*msgctxt*/, const char *msgid)
{
  return msgid;
}
bke::WindowManagerRuntime::WindowManagerRuntime() {}
void WM_tooltip_timer_clear(bContext * /*C*/, wmWindow * /*win*/) {}
bool WM_stereo3d_enabled(wmWindow * /*win*/, bool /*only_fullscreen_test*/)
{
  return false;
}
/* Pointing at a submenu, which a finger doesn't do. */
int isect_point_tri_v2(const float * /*pt*/, const float *, const float *, const float *)
{
  return 0;
}
void WM_gestures_remove(wmWindow * /*win*/) {}
void WM_operator_stack_clear(wmWindowManager * /*wm*/) {}
void ED_workspace_status_text(bContext * /*C*/, const char * /*str*/) {}
void ED_region_tag_redraw(ARegion * /*region*/) {}
void ED_region_tag_redraw_no_rebuild(ARegion * /*region*/) {}
void ED_region_floating_init(ARegion * /*region*/) {}
void ED_region_update_rect(ARegion * /*region*/) {}
void wmGetProjectionMatrix(float /*mat*/[4][4], const rcti * /*winrct*/) {}
Main *CTX_data_main(const bContext * /*C*/)
{
  return nullptr;
}
Depsgraph *CTX_data_depsgraph_pointer(const bContext * /*C*/)
{
  return nullptr;
}
void ED_region_tag_refresh_ui(ARegion * /*region*/) {}
void ED_undo_push(bContext * /*C*/, const char * /*str*/, UndoEncodeHints /*hints*/) {}
void ED_undo_grouped_push(bContext * /*C*/, const char * /*str*/, UndoEncodeHints /*hints*/) {}
void WM_window_dpi_set_userdef(const wmWindow * /*win*/) {}

WorkspaceStatus::WorkspaceStatus(bContext * /*C*/) {}
void WorkspaceStatus::item(std::string /*text*/, int /*icon1*/, int /*icon2*/) {}

static bool screen_temp_region_exists(const ARegion *region)
{
  return BLI_findindex(&screen->regionbase, region) != -1;
}
/* Cut out of `wm_event_system.cc` by the test. */
void wm_event_free_handler(wmEventHandler *handler)
{
  MEM_delete(reinterpret_cast<wmEventHandler_UI *>(handler));
}
#include "wm_handlers.inc"

namespace ui {

void button_update(Button * /*but*/) {}
bool button_draw_as_link(const Button * /*button*/)
{
  return false;
}
float tab_tile_text_scale_ios(const Button * /*but*/)
{
  return 0.0f;
}
bool button_supports_cycling(const Button * /*but*/)
{
  return false;
}
PropertyScaleType button_scale_type(const Button * /*but*/)
{
  return PROP_SCALE_LINEAR;
}
void region_views_clear_search_highlight(const ARegion * /*region*/) {}
namespace theme {
int get_menu_shadow_width()
{
  return 0;
}
}  // namespace theme
void button_update_edited(Button * /*but*/) {}
bool button_drag_is_draggable(const Button * /*but*/)
{
  return false;
}
bool button_menu_draw_as_popover(const Button * /*but*/)
{
  return false;
}
PanelType *button_paneltype_get(const Button * /*but*/)
{
  return nullptr;
}
MenuType *button_menutype_get(const Button * /*but*/)
{
  return nullptr;
}
bool button_is_bool(const Button *but)
{
  return ELEM(but->type, ButtonType::Checkbox, ButtonType::Toggle, ButtonType::Row);
}
bool button_is_float(const Button * /*but*/)
{
  return true;
}
double button_value_get(Button *but)
{
  return but->hardmin;
}
void button_value_set(Button *but, double value)
{
  but->hardmin = value;
}
void button_anim_autokey(bContext *, Button *, Scene *, float /*cfra*/) {}
void popup_menu_memory_set(Block * /*block*/, Button * /*but*/) {}
void layout_panel_popup_scroll_apply(Panel * /*panel*/, const float /*dy*/) {}
const short radial_dir_to_angle[8] = {};
int handler_panel_region(bContext * /*C*/,
                         const wmEvent * /*event*/,
                         ARegion * /*region*/,
                         const Button * /*active_but*/)
{
  return WM_UI_HANDLER_CONTINUE;
}
Block *block_func_COLOR(bContext * /*C*/, PopupBlockHandle * /*handle*/, void * /*arg_but*/)
{
  return nullptr;
}

void region_block_to_window(const ARegion *region, float *x, float *y)
{
  *x += region->winrct.xmin;
  *y += region->winrct.ymin;
}
/* Pop-up blocks use the pixels of their region. */
void block_to_window_fl(const ARegion *region, const Block * /*block*/, float *x, float *y)
{
  region_block_to_window(region, x, y);
}
void block_to_window_rctf(const ARegion *region, const Block *, rctf *dst, const rctf *src)
{
  *dst = *src;
  region_block_to_window(region, &dst->xmin, &dst->ymin);
  region_block_to_window(region, &dst->xmax, &dst->ymax);
}
float block_to_window_scale(const ARegion * /*region*/, const Block * /*block*/)
{
  return 1.0f;
}
void window_to_block_fl(const ARegion *region, const Block * /*block*/, float *x, float *y)
{
  *x -= region->winrct.xmin;
  *y -= region->winrct.ymin;
}
void window_to_block(const ARegion *region, const Block * /*block*/, int *x, int *y)
{
  *x -= region->winrct.xmin;
  *y -= region->winrct.ymin;
}
void window_to_region(const ARegion *region, int *x, int *y)
{
  *x -= region->winrct.xmin;
  *y -= region->winrct.ymin;
}
void window_to_region_rcti(const ARegion *region, rcti *dst, const rcti *src)
{
  *dst = *src;
  BLI_rcti_translate(dst, -region->winrct.xmin, -region->winrct.ymin);
}
void region_winrct_get_no_margin(const ARegion *region, rcti *r_rect)
{
  *r_rect = region->winrct;
}
void block_translate(Block *block, float x, float y)
{
  for (Button &but : block->buttons()) {
    BLI_rctf_translate(&but.rect, x, y);
  }
  BLI_rctf_translate(&block->rect, x, y);
}

int Block::but_index(const Button *but) const
{
  for (const int i : this->buttons_ptrs.index_range()) {
    if (this->buttons_ptrs[i].get() == but) {
      return i;
    }
  }
  return -1;
}
Button *Block::next_but(const Button *but) const
{
  const int i = this->but_index(but) + 1;
  return i < this->buttons_ptrs.size() ? this->buttons_ptrs[i].get() : nullptr;
}
Button *Block::prev_but(const Button *but) const
{
  const int i = this->but_index(but) - 1;
  return i >= 0 ? this->buttons_ptrs[i].get() : nullptr;
}
Button *Block::first_but() const
{
  return this->buttons_ptrs.is_empty() ? nullptr : this->buttons_ptrs.first().get();
}
Button *Block::last_but() const
{
  return this->buttons_ptrs.is_empty() ? nullptr : this->buttons_ptrs.last().get();
}

/* -------------------------------------------------------------------- */
/* Menus. */

constexpr int ROW = 88, WIDTH = 600, BAR = 120;
/** Two pixels are one point. */
static int WIN_X = 1640, WIN_Y = 2360;

struct TestMenu;
struct Row {
  ButtonType type = ButtonType::But;
  TestMenu *submenu = nullptr;
  std::string name;
};
struct TestMenu {
  std::vector<Row> rows;
  bool is_popover = false;
  /** Zero for the usual one. */
  char direction = 0;
  ARegion *region = nullptr;
};

static std::vector<std::string> ran;

static ARegion *add_region(ListBaseT<ARegion> *regions, const eRegion_Type type, const rcti &rect)
{
  ARegion *region = MEM_new<ARegion>(__func__);
  region->runtime = MEM_new<bke::ARegionRuntime>(__func__);
  region->regiontype = type;
  region->winrct = rect;
  region->winx = BLI_rcti_size_x(&rect) + 1;
  region->winy = BLI_rcti_size_y(&rect) + 1;
  region->runtime->visible = true;
  BLI_addtail(regions, region);
  return region;
}

static ARegion *region_temp_add(bScreen *screen)
{
  ARegion *region = add_region(&screen->regionbase, RGN_TYPE_TEMPORARY, {});
  region->alignment = RGN_ALIGN_FLOAT;
  return region;
}

static Button *add_button(Block *block, const Row &row, const rctf &rect)
{
  std::unique_ptr<Button> but;
  if (row.type == ButtonType::But) {
    but = std::make_unique<ButtonPush>();
  }
  else if (row.type == ButtonType::NumSlider) {
    but = std::make_unique<ButtonNumberSlider>();
  }
  else {
    but = std::make_unique<Button>();
  }
  but->type = row.type;
  but->str = but->drawstr = row.name;
  but->rect = rect;
  but->block = block;
  but->emboss = block->is_dropdown_ios ? EmbossType::Pulldown : EmbossType::Emboss;
  but->poin = reinterpret_cast<char *>(row.submenu);
  if (row.submenu) {
    but->menu_create_func = [](bContext *, Layout *, void *) {};
  }
  else {
    but->apply_func = [name = row.name](bContext & /*C*/) { ran.push_back(name); };
  }
  but->hardmax = but->softmax = 100.0f;
  block->buttons_ptrs.append(std::move(but));
  return block->buttons_ptrs.last().get();
}

/** The rows of a menu, as its layout makes them: from the top down, not in place yet. */
static Block *create_block(bContext * /*C*/, PopupBlockHandle *handle, void *arg)
{
  TestMenu *menu = static_cast<TestMenu *>(arg);
  menu->region = handle->region;
  Block *block = MEM_new<Block>(__func__);
  block->aspect = 1.0f;
  block->is_dropdown_ios = !menu->is_popover;
  block->flag = menu->is_popover ? BLOCK_LOOP | BLOCK_POPOVER | BLOCK_KEEP_OPEN :
                                   BLOCK_LOOP | BLOCK_MOVEMOUSE_QUIT | BLOCK_NUMSELECT;
  block->direction = menu->is_popover ? UI_DIR_DOWN | UI_DIR_CENTER_X : UI_DIR_DOWN;
  if (menu->direction) {
    block->direction = menu->direction;
  }
  /* A menu without a button is made where the finger is. */
  float y = handle->popup_create_vars.but ? 0 : 900;
  const float x = handle->popup_create_vars.but ? 0 : 700, ymax = y;
  for (const Row &row : menu->rows) {
    add_button(block, row, {x, x + WIDTH, y - ROW, y});
    y -= ROW;
  }
  block->rect = {x, x + WIDTH, y, ymax};
  BLI_addhead(&handle->region->runtime->uiblocks, block);
  return block;
}
void block_end_ex(const bContext * /*C*/,
                  Main * /*bmain*/,
                  wmWindow * /*window*/,
                  Scene * /*scene*/,
                  ARegion * /*region*/,
                  Depsgraph * /*depsgraph*/,
                  Block *block,
                  const int /*xy*/[2],
                  int /*r_xy*/[2],
                  bool /*postpone_callbacks*/)
{
  block->endblock = true;
}
void block_theme_style_set(Block * /*block*/, char /*theme_style*/) {}
void block_update_from_old(const bContext * /*C*/, Block * /*block*/) {}
void blocklist_free_inactive(const bContext * /*C*/, ARegion *region)
{
  while (region->runtime->uiblocks.first() != region->runtime->uiblocks.last()) {
    Block *block = region->runtime->uiblocks.last();
    BLI_remlink(&region->runtime->uiblocks, block);
    BLI_freelistN(&block->saferct);
    MEM_delete(block);
  }
}
static void block_region_draw(const bContext * /*C*/, ARegion * /*region*/) {}
static void block_region_refresh(const bContext * /*C*/, ARegion * /*region*/) {}
static void block_region_popup_window_listener(const wmRegionListenerParams * /*params*/) {}
/* The real functions: they place a menu, and decide in which region its buttons are used. */
#include "popup_block.inc"

PopupBlockHandle *popup_menu_create(bContext *C,
                                    ARegion *butregion,
                                    Button *but,
                                    MenuCreateFunc /*menu_func*/,
                                    void *arg,
                                    const bool can_refresh)
{
  return popup_block_create(C, butregion, but, nullptr, create_block, arg, nullptr, can_refresh);
}
PopupBlockHandle *popover_panel_create(bContext *C,
                                       ARegion *butregion,
                                       Button *but,
                                       PopoverCreateFunc /*popover_func*/,
                                       const PanelType *panel_type)
{
  return popup_menu_create(
      C, butregion, but, nullptr, const_cast<PanelType *>(panel_type), true);
}

void popup_block_free(bContext *C, PopupBlockHandle *handle)
{
  dropdown_closed_ios(handle);
  ARegion *region = handle->region;
  static_cast<TestMenu *>(handle->popup_create_vars.arg)->region = nullptr;
  if (handle->scrolltimer) {
    WM_event_timer_remove(nullptr, nullptr, handle->scrolltimer);
  }
  Block *block = region->runtime->uiblocks.first();
  for (Button &but : block->buttons()) {
    if (but.active) {
      button_active_free(C, &but);
    }
  }
  BLI_remlink(&screen->regionbase, region);
  BLI_freelistN(&block->saferct);
  MEM_delete(block);
  region->runtime->uiblocks.clear_no_delete();
  BLI_freelistN(&region->runtime->handlers);
  MEM_delete(region->runtime);
  MEM_delete(region);
  MEM_delete(handle);
}

}  // namespace ui

/* -------------------------------------------------------------------- */
/* The iPad: a bar with icons, and a viewport below it. */

using namespace ui;

struct Pad {
  bContext C = {};
  wmWindow *window = MEM_new<wmWindow>(__func__);
  ScrArea *bar_area = MEM_new<ScrArea>(__func__), *view_area = MEM_new<ScrArea>(__func__);
  ARegion *bar;
  PointerRNA target;
  wmEvent state = {};

  Pad(const std::vector<TestMenu *> &menus)
  {
    U.widget_unit = 49;
    U.pixelsize = 2.0f;
    U.scale_factor = 2.0f * text_ios::SCREEN_POINTS;
    U.menuthreshold1 = U.menuthreshold2 = 5;
    screen = MEM_new<bScreen>(__func__);
    C.wm = MEM_new<wmWindowManager>(__func__);
    C.wm->runtime = MEM_new<bke::WindowManagerRuntime>(__func__);
    window->sizex = WIN_X;
    window->sizey = WIN_Y;
    window->winid = 1;
    window->workspace_hook = MEM_new<WorkSpaceInstanceHook>(__func__);
    window->runtime = MEM_new<bke::WindowRuntime>(__func__);
    window->runtime->eventstate = &state;
    BLI_addtail(&C.wm->windows, window);
    C.window = window;

    BLI_addtail(&screen->areabase, view_area);
    view_area->spacetype = SPACE_VIEW3D;
    for (ScrVert **vert : {&view_area->v1, &view_area->v3}) {
      *vert = MEM_new<ScrVert>(__func__);
    }
    view_area->v3->vec.x = WIN_X;
    view_area->v3->vec.y = WIN_Y - BAR;
    add_region(&view_area->regionbase, RGN_TYPE_HEADER, {0, WIN_X, WIN_Y - BAR - 60, WIN_Y - BAR});
    add_region(&view_area->regionbase, RGN_TYPE_WINDOW, {0, WIN_X, 0, WIN_Y - BAR});
    target.data = view_area;

    BLI_addtail(&window->global_areas.areabase, bar_area);
    bar_area->spacetype = SPACE_TOPBAR;
    bar = add_region(&bar_area->regionbase, RGN_TYPE_HEADER, {0, WIN_X, WIN_Y - BAR, WIN_Y});
    Block *block = MEM_new<Block>(__func__);
    block->aspect = 1.0f;
    BLI_addtail(&bar->runtime->uiblocks, block);
    float x = 0;
    for (TestMenu *menu : menus) {
      const Row icon = {menu->is_popover ? ButtonType::Popover : ButtonType::Pulldown, menu, "icon"};
      Button *but = add_button(block, icon, {x, x + ROW, 16, 104});
      but->context = reinterpret_cast<const bContextStore *>(&target);
      but->is_icon_bar_ios = true;
      x += ROW;
    }
  }

  /** What `wm_handlers_do_intern` does with the handlers of the window, then of the bar. */
  void send_one(const wmEventType type, const short val, const int x, const int y)
  {
    copy_v2_v2_int(state.prev_xy, state.xy);
    state.xy[0] = x;
    state.xy[1] = y;
    state.type = type;
    state.val = val;
    wmEvent event = state;
    event.mval[0] = x;
    event.mval[1] = y - (WIN_Y - BAR);
    if (type == TIMER) {
      event.customdata = timers.back();
    }
    ListBaseT<wmEventHandler> *handlers = &window->runtime->modalhandlers;
    bool handled = false;
    for (wmEventHandler *base = handlers->first(), *next; base && !handled; base = next) {
      next = base->next;
      if ((base->flag & WM_HANDLER_DO_FREE) == 0) {
        C.area = nullptr;
        C.region = C.popup = nullptr;
        handled = wm_handler_ui_call(
                      &C, reinterpret_cast<wmEventHandler_UI *>(base), &event, false) ==
                  WM_HANDLER_BREAK;
      }
    }
    for (wmEventHandler *base = handlers->first(), *next; base; base = next) {
      next = base->next;
      if (base->flag & WM_HANDLER_DO_FREE) {
        BLI_remlink(handlers, base);
        wm_event_free_handler(base);
      }
    }
    if (!handled && y >= WIN_Y - BAR) {
      C.area = bar_area;
      C.region = bar;
      region_handler(&C, &event, nullptr);
    }
    C.area = nullptr;
    C.region = C.popup = nullptr;
  }
  /** With the moves that the main loop adds when they are asked for, one in every pass. */
  void send(const wmEventType type, const short val, const int x, const int y)
  {
    send_one(type, val, x, y);
    for (int passes = 0; mousemoves_num != 0; passes++) {
      /* It doesn't go on forever. */
      CHECK(passes < 5);
      mousemoves_num = 0;
      send_one(MOUSEMOVE, KM_NOTHING, x, y);
    }
  }
  /** The finger stays where it is. */
  void wait(const double seconds, const int x, const int y)
  {
    for (double time = 0.0; time < seconds; time += 1.0 / 60.0) {
      if (!timers.empty()) {
        timers.back()->time_delta = 1.0 / 60.0;
        timers.back()->time_duration += 1.0 / 60.0;
        send(TIMER, KM_NOTHING, x, y);
      }
    }
  }
  void move(const int x, const int y)
  {
    send(MOUSEMOVE, KM_NOTHING, x, y);
  }
  /** As in `GHOST_WindowIOS.mm`: the pointer jumps to the finger, then the button goes down. */
  void down(const int x, const int y)
  {
    move(x, y);
    send(LEFTMOUSE, KM_PRESS, x, y);
  }
  void up(const int x, const int y)
  {
    send(LEFTMOUSE, KM_RELEASE, x, y);
    move(x, y);
  }
  void tap(const int x, const int y)
  {
    down(x, y);
    up(x, y);
  }
  void drag(const int x, const int y, const int x_end, const int y_end)
  {
    down(x, y);
    /* Small steps, so the first ones are too short for a drag. */
    const int steps = std::max(std::abs(x_end - x), std::abs(y_end - y)) / 8 + 1;
    for (int i = 1; i <= steps; i++) {
      move(x + (x_end - x) * i / steps, y + (y_end - y) * i / steps);
    }
    up(x_end, y_end);
  }
  void tap_icon(const int i)
  {
    tap(ROW * i + ROW / 2, WIN_Y - BAR / 2);
  }
  int handlers_num() const
  {
    return BLI_listbase_count(&window->runtime->modalhandlers);
  }
};

/** The middle of a row that is on screen, from the top. */
static int row_y(const int i)
{
  return WIN_Y - BAR - ROW * i - ROW / 2;
}
static float scroll_of(const TestMenu &menu)
{
  return menu.region->runtime->uiblocks.first()->handle->scrolloffset;
}
static bool is_open(const TestMenu &menu)
{
  return menu.region != nullptr;
}

/** Nothing stays behind, and the bar still works. */
static void check_all_closed_and_alive(Pad &pad, TestMenu &menu, const int icon = 0)
{
  CHECK(screen->regionbase.is_empty());
  CHECK(pad.handlers_num() == 0);
  CHECK(timers.empty());
  pad.tap_icon(icon);
  CHECK(is_open(menu));
  pad.tap(1500, 100);
  CHECK(!is_open(menu));
  CHECK(pad.handlers_num() == 0);
}

static TestMenu long_menu(const ButtonType type, const int rows_num = 40)
{
  TestMenu menu;
  for (int i = 0; i < rows_num; i++) {
    menu.rows.push_back({type, nullptr, "row " + std::to_string(i)});
  }
  return menu;
}

static rctf rect_of(const TestMenu &menu)
{
  rctf rect;
  const Block *block = menu.region->runtime->uiblocks.first();
  block_to_window_rctf(menu.region, block, &rect, &block->rect);
  return rect;
}
static PopupBlockHandle *handle_of(const TestMenu &menu)
{
  return menu.region->runtime->uiblocks.first()->handle;
}

static TestMenu menu_with_rows(const int rows_num)
{
  TestMenu menu;
  for (int i = 0; i < rows_num; i++) {
    menu.rows.push_back({ButtonType::But, nullptr, "row"});
  }
  return menu;
}

/** What a changed setting or an opened section does. */
static void refresh(Pad &pad, TestMenu &menu, const int rows_num)
{
  PopupBlockHandle *handle = handle_of(menu);
  menu.rows.resize(rows_num, menu.rows.back());
  popup_block_refresh(
      &pad.C, handle, handle->popup_create_vars.butregion, handle->popup_create_vars.but);
}

/** The margin at the edges of the screen, and the arrow of a pop-over. */
constexpr float MARGIN = 10.0f, ARROW = 24.5f;

static bool is_near(const float a, const float b)
{
  return std::abs(a - b) <= 1.5f;
}
static void check_on_screen(const rctf &rect)
{
  CHECK(rect.xmin >= MARGIN - 0.1f && rect.xmax <= WIN_X - MARGIN + 0.1f);
  CHECK(rect.ymin >= MARGIN - 0.1f && rect.ymax <= WIN_Y - MARGIN + 0.1f);
}

/* -------------------------------------------------------------------- */
/* Cases. */

/** A row is used, and the app goes on. */
static void case_tap()
{
  TestMenu menu = long_menu(ButtonType::But);
  Pad pad({&menu});
  pad.tap_icon(0);
  CHECK(is_open(menu));
  pad.tap(300, row_y(3));
  CHECK(ran == std::vector<std::string>{"row 3"});
  CHECK(!is_open(menu));
  check_all_closed_and_alive(pad, menu);
}

/** Once a row was touched, a slider was moved or a submenu was opened, the menu can still be closed.
 * Before, all events went to a handler that looked for the menu in the viewport, forever. */
static void case_freeze()
{
  for (const ButtonType type : {ButtonType::But, ButtonType::NumSlider, ButtonType::Pulldown}) {
    TestMenu submenu = long_menu(ButtonType::But), menu = long_menu(type);
    menu.is_popover = type == ButtonType::NumSlider;
    menu.rows[3].submenu = &submenu;
    Pad pad({&menu});
    pad.tap_icon(0);
    pad.down(300, row_y(3));
    const int x = type == ButtonType::NumSlider ? 400 : 310;
    pad.move(x - 5, row_y(3));
    pad.move(x, row_y(3));
    pad.up(x, row_y(3));
    pad.tap(1500, 100);
    CHECK(!is_open(menu) && !is_open(submenu));
    check_all_closed_and_alive(pad, menu);
  }
}

/** Menus of other places aren't tied to a viewport. */
static void case_without_target()
{
  TestMenu submenu = long_menu(ButtonType::But), menu = long_menu(ButtonType::But);
  menu.rows[4] = {ButtonType::Pulldown, &submenu, "submenu"};
  Pad pad({&menu});
  pad.bar->runtime->uiblocks.first()->first_but()->context = nullptr;
  pad.tap_icon(0);
  pad.tap(300, row_y(3));
  CHECK(ran == std::vector<std::string>{"row 3"});
  pad.tap_icon(0);
  pad.tap(300, row_y(4));
  CHECK(is_open(submenu));
  pad.tap(300, row_y(2));
  CHECK(ran.size() == 2 && ran[1] == "row 2");
  check_all_closed_and_alive(pad, menu);
}

/** A drag from any row scrolls, uses nothing, and the menu still works after it. */
static void check_drag(const bool has_target)
{
  for (const ButtonType type : {ButtonType::But,
                                ButtonType::ButMenu,
                                ButtonType::Checkbox,
                                ButtonType::Row,
                                ButtonType::Label})
  {
    ran.clear();
    TestMenu menu = long_menu(type);
    Pad pad({&menu, &menu});
    if (!has_target) {
      for (Button &icon : pad.bar->runtime->uiblocks.first()->buttons()) {
        icon.context = nullptr;
      }
    }
    pad.tap_icon(0);
    pad.drag(300, row_y(10), 300, row_y(5));
    CHECK(is_open(menu));
    CHECK(ran.empty());
    CHECK(scroll_of(menu) > ROW * 3);
    /* Ends on the row where it started, over the bar, outside, below the menu. */
    pad.down(300, row_y(10));
    pad.move(300, row_y(8));
    pad.move(300, row_y(10));
    pad.up(300, row_y(10));
    pad.drag(300, row_y(3), 44, WIN_Y - 60);
    pad.drag(300, row_y(3), 900, row_y(3));
    pad.drag(300, row_y(15), 300, 20);
    CHECK(is_open(menu));
    CHECK(ran.empty());
    CHECK(timers.empty());
    CHECK(pad.handlers_num() == 1);
    pad.tap(1500, 100);
    CHECK(!is_open(menu));
    CHECK(ran.empty());
    check_all_closed_and_alive(pad, menu);
  }
}

static void case_drag()
{
  check_drag(true);
}

/** Such as the menus of the object list. */
static void case_drag_without_target()
{
  check_drag(false);
}

/** The finger may go over the other icons while it scrolls. */
static void case_drag_over_bar()
{
  TestMenu menu = long_menu(ButtonType::But), other = long_menu(ButtonType::But);
  Pad pad({&menu, &other});
  pad.tap_icon(0);
  pad.down(ROW + 40, row_y(4));
  for (int y = row_y(4); y < WIN_Y - 40; y += 40) {
    pad.move(ROW + 40, y);
  }
  CHECK(is_open(menu) && !is_open(other));
  pad.up(ROW + 40, WIN_Y - 60);
  CHECK(is_open(menu) && !is_open(other));
  pad.move(ROW + 40, WIN_Y - 60);
  CHECK(is_open(menu) && !is_open(other));
  /* A tap on it still changes to that menu, or closes this one. */
  pad.tap_icon(1);
  CHECK(!is_open(menu));
}

/** Submenus, three deep. */
static void case_submenu()
{
  TestMenu third = long_menu(ButtonType::But), second = long_menu(ButtonType::But),
       first = long_menu(ButtonType::But);
  second.rows[2] = {ButtonType::Pulldown, &third, "third"};
  first.rows[4] = {ButtonType::Pulldown, &second, "second"};
  Pad pad({&first});
  pad.tap_icon(0);
  pad.tap(300, row_y(4));
  CHECK(is_open(first) && is_open(second));
  pad.drag(300, row_y(12), 300, row_y(9));
  CHECK(is_open(second) && scroll_of(second) > ROW && scroll_of(first) == 0);
  pad.drag(300, row_y(5), 300, row_y(19));
  CHECK(is_open(second) && scroll_of(second) == 0);
  pad.tap(300, row_y(2));
  CHECK(is_open(third));
  pad.drag(300, row_y(12), 300, row_y(9));
  CHECK(is_open(third) && scroll_of(third) > ROW);
  CHECK(ran.empty());
  /* Outside: all of them close. */
  pad.tap(1500, 100);
  CHECK(!is_open(first) && !is_open(second) && !is_open(third));
  check_all_closed_and_alive(pad, first);

  /* A row in the last one. */
  pad.tap_icon(0);
  pad.tap(300, row_y(4));
  pad.tap(300, row_y(2));
  pad.tap(300, row_y(7));
  CHECK(ran == std::vector<std::string>{"row 7"});
  check_all_closed_and_alive(pad, first);
}

/** The first row of a submenu goes back to the menu it was opened from. */
static void case_back()
{
  TestMenu second = long_menu(ButtonType::But), first = long_menu(ButtonType::But);
  first.rows[4] = {ButtonType::Pulldown, &second, "second"};
  Pad pad({&first});
  pad.tap_icon(0);
  pad.tap(300, row_y(4));
  CHECK(is_open(second));
  second.region->runtime->uiblocks.first()->first_but()->is_menu_back_ios = true;
  pad.tap(300, row_y(0));
  CHECK(is_open(first) && !is_open(second));
  pad.tap(300, row_y(1));
  CHECK(!is_open(first));
  check_all_closed_and_alive(pad, first);
}

/** Pop-overs stay open, sliders keep the finger, everything else scrolls. */
static void case_popover()
{
  TestMenu menu = long_menu(ButtonType::Checkbox);
  menu.is_popover = true;
  menu.rows[2] = {ButtonType::NumSlider, nullptr, "slider"};
  menu.rows[3] = {ButtonType::But, nullptr, "button"};
  Pad pad({&menu, &menu});
  pad.tap_icon(0);
  CHECK(is_open(menu));
  pad.drag(300, row_y(2), 500, row_y(2));
  CHECK(is_open(menu) && scroll_of(menu) == 0);
  CHECK(pad.handlers_num() == 1);
  ran.clear();
  pad.tap(300, row_y(6));
  CHECK(ran == std::vector<std::string>{"row 6"});
  pad.tap(300, row_y(3));
  CHECK(ran.size() == 2 && ran[1] == "button");
  ran.clear();
  /* A drag from a checkbox or a button changes nothing. */
  for (const int start : {10, 3}) {
    pad.drag(300, row_y(start), 300, row_y(start - 3));
    CHECK(ran.empty());
    CHECK(scroll_of(menu) > ROW);
    pad.drag(300, row_y(10), 300, row_y(18));
    CHECK(ran.empty() && scroll_of(menu) == 0);
  }
  /* A tap close to the end doesn't make it scroll by itself. */
  pad.tap(300, 45);
  CHECK(timers.empty());
  CHECK(is_open(menu));
  pad.tap(1500, 100);
  CHECK(!is_open(menu));
  check_all_closed_and_alive(pad, menu);
}

/** Everything from the bar starts at its bottom edge, and ends on screen. */
static void case_place_bar()
{
  for (const bool is_portrait : {true, false}) {
    WIN_X = is_portrait ? 1640 : 2360;
    WIN_Y = is_portrait ? 2360 : 1640;
    for (const bool is_popover : {false, true}) {
      for (const int rows_num : {1, 5, 15, 18, 19, 25, 26, 80}) {
        for (const int icon : {0, 9, 17}) {
          TestMenu third = menu_with_rows(rows_num), second = menu_with_rows(rows_num),
                   first = menu_with_rows(rows_num);
          first.is_popover = is_popover;
          second.rows[0] = {ButtonType::Pulldown, &third, "third"};
          first.rows[0] = {is_popover ? ButtonType::Menu : ButtonType::Pulldown, &second, "second"};
          Pad pad(std::vector<TestMenu *>(18, &first));
          pad.tap_icon(icon);
          CHECK(is_open(first));
          const float bar = WIN_Y - BAR, top = bar - (is_popover ? ARROW : 0.0f);
          rctf rect = rect_of(first);
          check_on_screen(rect);
          CHECK(is_near(rect.ymax, top));
          CHECK(is_near(rect.ymin, std::max(top - rows_num * ROW, MARGIN)));
          CHECK((handle_of(first)->scrollmax > 1.0f) == (top - rows_num * ROW < MARGIN - 1.0f));
          CHECK(handle_of(first)->direction & UI_DIR_DOWN);
          if (is_popover) {
            /* It doesn't move when something in it changes. */
            for (const int changed : {rows_num + 1, 90, rows_num, 1, rows_num}) {
              refresh(pad, first, changed);
              rect = rect_of(first);
              CHECK(is_near(rect.ymax, top));
              CHECK(is_near(rect.ymin, std::max(top - changed * ROW, MARGIN)));
            }
          }

          Button *but = first.region->runtime->uiblocks.first()->first_but();
          popup_menu_create(&pad.C, first.region, but, nullptr, &second, true);
          rect = rect_of(second);
          check_on_screen(rect);
          CHECK(rect.ymax <= bar + 1.0f);
          if (!is_popover) {
            CHECK(is_near(rect.ymax, bar));
          }
          but = second.region->runtime->uiblocks.first()->first_but();
          popup_menu_create(&pad.C, second.region, but, nullptr, &third, true);
          rect = rect_of(third);
          check_on_screen(rect);
          CHECK(rect.ymax <= bar + 1.0f);
          CHECK(is_near(rect.ymax, rect_of(second).ymax));
        }
      }
    }
  }
}

/** Other buttons: below, else on the side with the most room, and never over the button. */
static void case_place_button()
{
  for (const bool is_portrait : {true, false}) {
    WIN_X = is_portrait ? 1640 : 2360;
    WIN_Y = is_portrait ? 2360 : 1640;
    for (const bool is_popover : {false, true}) {
      for (const char direction : {0, int(UI_DIR_LEFT), int(UI_DIR_UP)}) {
        for (const int rows_num : {1, 5, 12, 60}) {
          for (int y = 12; y < WIN_Y - 100; y += 97) {
            for (const int x : {12, WIN_X / 2, WIN_X - 112}) {
              TestMenu second = menu_with_rows(rows_num), menu = menu_with_rows(rows_num);
              menu.is_popover = is_popover;
              menu.direction = direction;
              menu.rows[0] = {ButtonType::Pulldown, &second, "second"};
              Pad pad({});
              ARegion *region = add_region(&pad.view_area->regionbase, RGN_TYPE_UI, {x, x + 100, y, y + 60});
              Block *block = MEM_new<Block>(__func__);
              block->aspect = 1.0f;
              Button *but = add_button(block, {ButtonType::Menu, &menu, "menu"}, {0, 100, 0, 60});
              BLI_addtail(&region->runtime->uiblocks, block);
              popup_menu_create(&pad.C, region, but, nullptr, &menu, true);

              const float gap = is_popover ? ARROW : 0.0f, height = rows_num * ROW;
              const float below = y - gap - MARGIN, above = WIN_Y - MARGIN - 14.75f - (y + 60 + gap);
              const rctf rect = rect_of(menu);
              const auto is_beside = [&](const rctf &rect) {
                return rect.xmax <= x + 4 || rect.xmin >= x + 96;
              };
              const auto check_free = [&](const rctf &rect) {
                check_on_screen(rect);
                CHECK(is_beside(rect) || rect.ymax <= y + 1.0f || rect.ymin >= y + 59.0f);
              };
              check_free(rect);
              if (direction != UI_DIR_LEFT) {
                if (height <= below || below > above) {
                  CHECK(is_near(rect.ymax, y - gap));
                  CHECK(is_near(rect.ymin, std::max(y - gap - height, MARGIN)));
                }
                else {
                  CHECK(is_near(rect.ymin, y + 60 + gap));
                }
              }
              for (const int changed : {rows_num + 3, 90, 1}) {
                refresh(pad, menu, changed);
                check_free(rect_of(menu));
                CHECK(is_near(rect_of(menu).ymax, rect.ymax));
              }
              refresh(pad, menu, rows_num);
              if (!is_popover) {
                but = menu.region->runtime->uiblocks.first()->first_but();
                popup_menu_create(&pad.C, menu.region, but, nullptr, &second, true);
                check_free(rect_of(second));
              }
            }
          }
        }
      }
    }
  }
}

/** Menus at the finger stay where they are, their submenus can use the whole screen. */
static void case_place_finger()
{
  for (const int rows_num : {3, 60}) {
    TestMenu second = menu_with_rows(rows_num), menu = menu_with_rows(4);
    menu.rows[0] = {ButtonType::Pulldown, &second, "second"};
    Pad pad({});
    popup_menu_create(&pad.C, nullptr, nullptr, nullptr, &menu, true);
    const rctf rect = rect_of(menu);
    CHECK(is_near(rect.xmin, 700) && is_near(rect.ymax, 900));
    Button *but = menu.region->runtime->uiblocks.first()->first_but();
    popup_menu_create(&pad.C, menu.region, but, nullptr, &second, true);
    check_on_screen(rect_of(second));
    const rctf rect_second = rect_of(second);
    CHECK(BLI_rctf_size_y(&rect_second) >= std::min(rows_num * ROW, WIN_Y - 60));
  }
}

/** The arrows at the ends of a menu that doesn't fit, in menus, submenus and pop-overs. */
static void check_arrow(Pad &pad, TestMenu &menu)
{
  ran.clear();
  const PopupBlockHandle *handle = handle_of(menu);
  const rctf rect = rect_of(menu);
  const float height = BLI_rctf_size_y(&rect);
  const int bottom = rect_of(menu).ymin + 12, top = rect_of(menu).ymax - 12;
  CHECK(scroll_of(menu) == 0);

  /* A tap scrolls by about a page, but not by more: no row is skipped. */
  pad.tap(300, bottom);
  const float page = scroll_of(menu);
  CHECK(page > height * 0.7f && page < height);
  pad.tap(300, top);
  CHECK(scroll_of(menu) == 0);

  /* To the end, where the arrow is gone. What is there is not used by the same finger. */
  for (int i = 0; i < 10 && scroll_of(menu) != handle->scrollmax; i++) {
    pad.tap(300, bottom);
  }
  CHECK(scroll_of(menu) == handle->scrollmax);
  for (int i = 0; i < 10 && scroll_of(menu) != 0; i++) {
    pad.tap(300, top);
  }
  CHECK(scroll_of(menu) == 0);

  /* Holding goes on, and stops when the finger is lifted. */
  pad.down(300, bottom);
  CHECK(scroll_of(menu) == 0);
  pad.wait(0.3, 300, bottom);
  CHECK(scroll_of(menu) == 0);
  pad.wait(0.5, 300, bottom);
  const float after_half = scroll_of(menu);
  CHECK(after_half > ROW);
  pad.wait(0.5, 300, bottom + 5);
  CHECK(scroll_of(menu) > after_half + ROW);
  const float held = scroll_of(menu);
  pad.up(300, bottom);
  CHECK(scroll_of(menu) == held);
  CHECK(timers.empty());
  pad.wait(1.0, 300, bottom);
  CHECK(scroll_of(menu) == held);
  /* All the way: it stops at the end, also with the finger still down. */
  pad.down(300, bottom);
  pad.wait(20.0, 300, bottom);
  CHECK(scroll_of(menu) == handle->scrollmax);
  pad.up(300, bottom);
  CHECK(ran.empty() && is_open(menu));
  pad.down(300, top);
  pad.wait(20.0, 300, top);
  pad.up(300, top);
  CHECK(scroll_of(menu) == 0);

  /* A drag from the arrow follows the finger. */
  pad.down(300, bottom);
  pad.move(300, bottom + 60);
  pad.move(300, bottom + 260);
  CHECK(timers.empty());
  CHECK(is_near(scroll_of(menu), 200));
  pad.up(300, bottom + 260);
  CHECK(is_near(scroll_of(menu), 200));

  /* A drag that ends on the arrow doesn't start it. */
  pad.drag(300, bottom + 260, 300, bottom);
  CHECK(scroll_of(menu) == 0);
  CHECK(timers.empty());
  pad.wait(1.0, 300, bottom);
  CHECK(scroll_of(menu) == 0);
  CHECK(ran.empty() && is_open(menu));

  /* The last row that can be seen as a whole is still a row. */
  int y = bottom;
  const Block *block = menu.region->runtime->uiblocks.first();
  for (const Button &but : block->buttons()) {
    if (but.rect.ymin >= block->rect.ymin + UI_MENU_SCROLL_MOUSE) {
      y = menu.region->winrct.ymin + but.rect.ymin + 4;
    }
  }
  pad.tap(300, y);
  CHECK(ran.size() == 1);
}

static void case_arrow()
{
  for (const bool is_popover : {false, true}) {
    TestMenu menu = long_menu(is_popover ? ButtonType::Checkbox : ButtonType::But, 90);
    menu.is_popover = is_popover;
    Pad pad({&menu});
    pad.tap_icon(0);
    check_arrow(pad, menu);
    if (is_open(menu)) {
      pad.tap(1500, 100);
    }
    check_all_closed_and_alive(pad, menu);
  }
  TestMenu second = long_menu(ButtonType::But, 90), first = long_menu(ButtonType::But);
  first.rows[4] = {ButtonType::Pulldown, &second, "second"};
  Pad pad({&first});
  pad.tap_icon(0);
  pad.tap(300, row_y(4));
  check_arrow(pad, second);
  check_all_closed_and_alive(pad, first);

  /* Closed with the finger still on it. */
  pad.tap_icon(0);
  pad.down(300, rect_of(first).ymin + 12);
  CHECK(timers.size() == 1);
  std::swap(pad.window->sizex, pad.window->sizey);
  pad.move(300, rect_of(first).ymin + 12);
  CHECK(!is_open(first) && timers.empty());
}

/** A menu that fits has no arrows: its first and last row are used. */
static void case_no_arrow()
{
  for (const int row : {0, 4}) {
    TestMenu menu = long_menu(ButtonType::But);
    menu.rows.resize(5);
    Pad pad({&menu});
    ran.clear();
    pad.tap_icon(0);
    pad.tap(300, row == 0 ? int(rect_of(menu).ymax) - 6 : int(rect_of(menu).ymin) + 6);
    CHECK(ran == std::vector<std::string>{"row " + std::to_string(row)});
  }
}

}  // namespace blender

int main(int /*argc*/, char **argv)
{
  using namespace blender;
  setvbuf(stdout, nullptr, _IONBF, 0);
  test_name = argv[1];
  const std::pair<const char *, void (*)()> cases[] = {
      {"tap", case_tap},
      {"freeze", case_freeze},
      {"without_target", case_without_target},
      {"drag", case_drag},
      {"drag_without_target", case_drag_without_target},
      {"drag_over_bar", case_drag_over_bar},
      {"submenu", case_submenu},
      {"back", case_back},
      {"popover", case_popover},
      {"arrow", case_arrow},
      {"no_arrow", case_no_arrow},
      {"place_bar", case_place_bar},
      {"place_button", case_place_button},
      {"place_finger", case_place_finger},
  };
  for (const auto &[name, function] : cases) {
    if (test_name == name) {
      function();
      printf("PASS: %s\n", name);
      return 0;
    }
  }
  return 1;
}
