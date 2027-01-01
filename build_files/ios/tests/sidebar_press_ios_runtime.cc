/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* Taps and drags the toolbar, the sidebar and its arrows through the real region handler, operators,
 * layout and drawing. See `test_sidebar_press_ios.py`. */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "area.cc"
#include "interface_intern.hh"
#include "ED_sidebar_ios.hh"
#include "BLI_map.hh"
#include "BKE_global.hh"
#include "UI_interface_layout.hh"
#include "UI_view2d.hh"
#include "WM_api.hh"
#include "WM_types.hh"
#include <algorithm>
#include <vector>
#include "wm_event_types.hh"

#define CHECK(expr) do { if (!(expr)) { printf("FAIL line %d: %s\n", __LINE__, #expr); std::exit(1); } } while (0)
void _BLI_assert_print_pos(const char *f, int l, const char *, const char *id) { printf("FAIL assert %s:%d %s\n", f, l, id); std::fflush(stdout); std::abort(); }
void _BLI_assert_print_extra(const char *t) { printf("%s\n", t); }
void _BLI_assert_print_backtrace() {}
void _BLI_assert_abort() { std::abort(); }
void _BLI_assert_unreachable_print(const char *f, int l, const char *) { printf("unreachable %s:%d\n", f, l); }
extern "C" void test_missing(const char *name) { printf("FAIL: %s is needed by the test\n", name); std::fflush(stdout); std::abort(); }

namespace blender {
UserDef U = {};
int test_region_handler(bContext *C, const wmEvent *event);

static ScrArea *area;
static ARegion *tools, *sidebar, *window;
static bScreen *screen;
static wmWindow *win;
static ARegion *context_region;

ScrArea *CTX_wm_area(const bContext *) { return area; }
ARegion *CTX_wm_region(const bContext *) { return context_region; }
bScreen *CTX_wm_screen(const bContext *) { return screen; }
wmWindow *CTX_wm_window(const bContext *) { return win; }
bool BKE_regiontype_uses_category_tabs(const ARegionType *type) { return type->regionid == RGN_TYPE_UI; }
bool BKE_regiontype_uses_categories(const ARegionType *type) { return type->regionid == RGN_TYPE_UI; }

int ED_buttons_tabs_grid_height_ios(const ScrArea *, const ARegion *) { return 0; }
/* No file screen in these cases. */
void ED_file_screen_region_size_ios(const ScrArea *, const ARegion *, int *, int *) {}
bool ED_file_screen_region_overlap_ios(const ScrArea *, const ARegion *) { return false; }
bool ED_file_screen_area_ios(const ScrArea *) { return false; }
int ED_outliner_header_height_ios(const ScrArea *, const ARegion *) { return 0; }
int ED_icon_bar_region_height_ios(const ScrArea *) { return 0; }
static bool character_mode;
bool BKE_character_mode_enabled_ios() { return character_mode; }

PointerRNA RNA_pointer_create_discrete(ID *id, StructRNA *type, void *data)
{
  PointerRNA ptr = {};
  ptr.owner_id = id;
  ptr.type = type;
  ptr.data = data;
  return ptr;
}
static int tab_property_storage;
static PropertyRNA *const tab_property = reinterpret_cast<PropertyRNA *>(&tab_property_storage);
PropertyRNA *RNA_struct_find_property(PointerRNA *, const char *name)
{
  return strcmp(name, "active_panel_category") == 0 ? tab_property : nullptr;
}

static Scene *scene_now;
Scene *CTX_data_scene(const bContext *) { return scene_now; }
Panel *BKE_panel_new(PanelType *panel_type)
{
  Panel *panel = MEM_new<Panel>(__func__);
  panel->runtime = MEM_new<Panel_Runtime>(__func__);
  panel->type = panel_type;
  if (panel_type) {
    STRNCPY(panel->panelname, panel_type->idname);
  }
  return panel;
}
namespace ui {
static uiStyle style_now;
const uiStyle *style_get_dpi()
{
  style_now.panelspace = 8;
  style_now.buttonspacex = style_now.buttonspacey = 8;
  return &style_now;
}
const uiStyle *style_get() { return style_get_dpi(); }
}  // namespace ui
const char *BLT_pgettext(const char *, const char *m) { return m; }
StringRef BLT_pgettext(StringRef, StringRef m) { return m; }
const char *BLT_translate_do(const char *, const char *m) { return m; }
StringRef BLT_translate_do(StringRef, StringRef m) { return m; }
const char *BLT_translate_do_iface(const char *, const char *m) { return m; }
StringRef BLT_translate_do_iface(StringRef, StringRef m) { return m; }
const char *BLT_translate_do_tooltip(const char *, const char *m) { return m; }
StringRef BLT_translate_do_tooltip(StringRef, StringRef m) { return m; }
namespace ui::theme {
const bTheme *theme_get()
{
  static bTheme *theme = MEM_new<bTheme>(__func__);
  return theme;
}
}  // namespace ui::theme
Global G;
static bool screen_refresh;
static int failures;
}  // namespace blender
static bool pointer_down, claimed;
bool GHOST_IOSPointer_isLeftDown() { return pointer_down; }
void GHOST_IOSFinger_setClaimed(bool value) { claimed = value; }
namespace blender {
static ARegion *region_new(const int type, const int alignment)
{
  ARegion *region = MEM_new<ARegion>(__func__);
  region->runtime = MEM_new<bke::ARegionRuntime>(__func__);
  region->runtime->type = MEM_new<ARegionType>(__func__);
  region->runtime->type->regionid = type;
  region->regiontype = eRegion_Type(type);
  region->alignment = eRegion_Alignment(alignment);
  /* Set up by the region init, as in the app. */
  BLI_addtail(&area->regionbase, region);
  region->runtime->type->init = [](wmWindowManager *wm_arg, ARegion *r) { ED_region_panels_init(wm_arg, r); };
  return region;
}

static void build()
{
  U.scale_factor = toolbar_ios::SCREEN_POINTS;
  U.pixelsize = 1.0f;
  U.widget_unit = 20;
  U.uiflag2 |= USER_REGION_OVERLAP;
  win = MEM_new<wmWindow>(__func__);
  screen = MEM_new<bScreen>(__func__);
  area = MEM_new<ScrArea>(__func__);
  area->spacetype = SPACE_VIEW3D;
  area->totrct = {0, 819, 0, 1099};
  BLI_addtail(&screen->areabase, area);
  tools = region_new(RGN_TYPE_TOOLS, RGN_ALIGN_RIGHT);
  tools->runtime->type->prefsizex = 72;
  tools->runtime->toolbar_content_height_ios = 500;
  sidebar = region_new(RGN_TYPE_UI, RGN_ALIGN_RIGHT);
  sidebar->runtime->type->prefsizex = 280;
  sidebar->sizex = 280;
  sidebar->sizey = 600;
  window = region_new(RGN_TYPE_WINDOW, RGN_ALIGN_NONE);
}

static void layout()
{
  for (ARegion &region : area->regionbase) {
    region.v2d.mask = {0, 0, 0, 0};
    region.v2d.cur = {0, 1, 0, 1};
  }
  rcti rect = area->totrct, overlap = area->totrct;
  region_rect_recursive(area, area->regionbase.first(), &rect, &overlap, 0);
  for (ARegion &region : area->regionbase) {
    region.v2d.mask = {0, region.winx - 1, 0, region.winy - 1};
    region.v2d.cur = {0, float(region.winx), float(-region.winy), 0};
    region.v2d.tot = region.v2d.cur;
  }
}

/* The window: the screen, the one 3D view and what Blender asks about them. */
static wmWindowManager *g_wm;
struct Handler { wmUIHandlerFunc handle; wmUIHandlerRemoveFunc remove; void *data; };
static std::vector<Handler> handlers;

wmWindowManager *CTX_wm_manager(const bContext *) { return g_wm; }
bScreen *WM_window_get_active_screen(const wmWindow *) { return screen; }
void WM_window_screen_rect_calc(const wmWindow *, rcti *r) { *r = {0, 819, 0, 1099}; }
wmEventHandler_UI *WM_event_add_ui_handler(const bContext *, ListBaseT<wmEventHandler> *, wmUIHandlerFunc handle,
                                           wmUIHandlerRemoveFunc remove, void *data, eWM_EventHandlerFlag)
{
  handlers.push_back({handle, remove, data});
  return nullptr;
}
void WM_event_remove_ui_handler(ListBaseT<wmEventHandler> *, wmUIHandlerFunc handle, wmUIHandlerRemoveFunc,
                                void *data, bool)
{
  for (size_t i = 0; i < handlers.size(); i++) {
    if (handlers[i].handle == handle && handlers[i].data == data) {
      handlers.erase(handlers.begin() + i);
      return;
    }
  }
}

PropertyType RNA_property_type(PropertyRNA *) { return PROP_ENUM; }
int RNA_property_flag(PropertyRNA *) { return PROP_EDITABLE; }
bool RNA_property_array_check(PropertyRNA *) { return false; }
bool RNA_property_editable_info(const PointerRNA *, PropertyRNA *, const char **) { return true; }
bool RNA_property_editable(const PointerRNA *, PropertyRNA *) { return true; }
int RNA_property_enum_get(PointerRNA *, PropertyRNA *)
{
  return ui::panel_category_index_find(sidebar, ui::panel_category_active_get(sidebar, false));
}
void RNA_property_enum_set(PointerRNA *, PropertyRNA *, int value)
{
  ui::panel_category_index_active_set(sidebar, value);
}
static wmOperatorType hide_operator;
wmOperatorType *WM_operatortype_find(const char *idname, bool)
{
  if (strcmp(idname, "SCREEN_OT_region_toggle") != 0) {
    return nullptr;
  }
  hide_operator.idname = "SCREEN_OT_region_toggle";
  return &hide_operator;
}
wmOperatorStatus WM_operator_name_call_ptr(bContext *C, wmOperatorType *, wm::OpCallContext,
                                           PointerRNA *, const wmEvent *)
{
  ED_region_toggle_hidden(C, sidebar);
  return OPERATOR_FINISHED;
}

static const EnumPropertyItem tab_items[] = {
    {0, "Item", 0, "Item", ""}, {1, "Tool", 0, "Tool", ""}, {2, "View", 0, "View", ""},
    {3, "Animation", 0, "Animation", ""}, {0, nullptr, 0, nullptr, nullptr}};
void RNA_property_enum_items_gettexted(bContext *, PointerRNA *, PropertyRNA *, const EnumPropertyItem **items,
                                       int *total, bool *free)
{
  *items = tab_items;
  if (total) {
    *total = 4;
  }
  *free = false;
}
void RNA_property_enum_items(bContext *C, PointerRNA *ptr, PropertyRNA *prop, const EnumPropertyItem **items,
                             int *total, bool *free)
{
  RNA_property_enum_items_gettexted(C, ptr, prop, items, total, free);
}
PointerRNA WM_operator_properties_create_ptr(wmOperatorType *) { return PointerRNA{}; }
void WM_operator_properties_free(PointerRNA *) {}
const bContextStore *CTX_store_get(const bContext *) { return nullptr; }
static float projection[4][4];
void wmOrtho2(float x1, float x2, float y1, float y2)
{
  memset(projection, 0, sizeof(projection));
  projection[0][0] = 2.0f / (x2 - x1);
  projection[1][1] = 2.0f / (y2 - y1);
  projection[2][2] = 1.0f;
  projection[3][0] = -(x2 + x1) / (x2 - x1);
  projection[3][1] = -(y2 + y1) / (y2 - y1);
  projection[3][3] = 1.0f;
}
void wmOrtho2_region_pixelspace(const ARegion *region)
{
  wmOrtho2(-0.01f, region->winx - 0.01f, -0.01f, region->winy - 0.01f);
}
void wmGetProjectionMatrix(float mat[4][4], const rcti *r)
{
  wmOrtho2(-0.01f, BLI_rcti_size_x(r) + 0.99f, -0.01f, BLI_rcti_size_y(r) + 0.99f);
  memcpy(mat, projection, sizeof(projection));
}
#undef GPU_matrix_projection_get
const float (*GPU_matrix_projection_get(float m[4][4]))[4]
{
  memcpy(m, projection, sizeof(projection));
  return m;
}
std::optional<std::string> WM_prop_pystring_assign(bContext *, PointerRNA *, PropertyRNA *, int)
{
  return std::nullopt;
}
static std::vector<wmTimer *> timers;
static double now_seconds = 1000.0;
double BLI_time_now_seconds() { return now_seconds; }
wmTimer *WM_event_timer_add(wmWindowManager *, wmWindow *, wmEventType type, double)
{
  wmTimer *timer = MEM_new<wmTimer>(__func__);
  timer->event_type = type;
  timers.push_back(timer);
  return timer;
}
void WM_event_timer_remove(wmWindowManager *, wmWindow *, wmTimer *timer)
{
  std::erase(timers, timer);
  MEM_delete(timer);
}
SpaceType *BKE_spacetype_from_id(int) { return area->type; }
ARegionType *BKE_regiontype_from_id(const SpaceType *, int regionid)
{
  for (ARegion &region : area->regionbase) {
    if (region.regiontype == regionid) {
      return region.runtime->type;
    }
  }
  return nullptr;
}
bScreen *BKE_workspace_active_screen_get(const WorkSpaceInstanceHook *) { return screen; }
Main *CTX_data_main(const bContext *)
{
  static Main *bmain = static_cast<Main *>(calloc(1, 65536));
  return bmain;
}
void WM_event_add_notifier(const bContext *, uint type, void *)
{
  if ((type & NOTE_CATEGORY) == NC_SCREEN && (type & NOTE_ACTION) == NA_EDITED) {
    screen_refresh = true;
  }
}
void WM_operator_name_call_ptr_with_depends_on_cursor(bContext *C, wmOperatorType *ot, wm::OpCallContext context,
                                                      PointerRNA *properties, const wmEvent *event, StringRef)
{
  WM_operator_name_call_ptr(C, ot, context, properties, event);
}
bool WM_operator_poll_context(bContext *, wmOperatorType *, wm::OpCallContext) { return true; }
static void section_draw(const bContext *, Panel *panel)
{
  for (int i = 0; i < 3; i++) {
    panel->layout->label("A setting", ICON_NONE);
  }
}

static int laid_out_for;

static void panels_register()
{
  static const char *const tabs[] = {"Item", "Tool", "View", "Animation"};
  ARegionType *type = sidebar->runtime->type;
  for (const char *tab : tabs) {
    PanelType *pt = MEM_new<PanelType>(__func__);
    BLI_snprintf(pt->idname, sizeof(pt->idname), "VIEW3D_PT_%s", tab);
    STRNCPY(pt->label, "Section");
    STRNCPY(pt->category, tab);
    pt->draw = section_draw;
    BLI_addtail(&type->paneltypes, pt);
  }
  type->init = [](wmWindowManager *wm_arg, ARegion *region) { ED_region_panels_init(wm_arg, region); };
  type->layout = [](const bContext *C, ARegion *region) {
    ED_region_panels_layout(C, region);
    const int room = int(BLI_rctf_size_x(&region->v2d.cur)) -
                     ED_sidebar_margin_ios(region, 0);
    laid_out_for = region->winx;
    if (!ED_sidebar_tabs_only_ios(region) && region->runtime->sidebar_ios && room < 220) {
      printf("WRONG: the sections were laid out %d wide\n", room);
      failures++;
    }
  };
  type->draw = [](const bContext *C, ARegion *region) {
    if (laid_out_for && !ED_sidebar_tabs_only_ios(region) && laid_out_for != region->winx) {
      printf("WRONG: laid out for %d wide, drawn %d wide\n", laid_out_for, region->winx);
      failures++;
    }
    ED_region_panels_draw(C, region);
  };
}

static void corner(ScrVert *&vert, const int x, const int y)
{
  vert = MEM_new<ScrVert>(__func__);
  vert->vec = {short(x), short(y)};
}

static bContext *C_fake = reinterpret_cast<bContext *>(16);
wmOperatorType *test_region_scale_type();
wmOperatorStatus test_region_scale_invoke(bContext *C, wmOperator *op, ScrArea *area, AZone *az, int x, int y);
wmOperatorStatus test_area_move_press(bContext *C, short val);

/** As `wm_draw_area_offscreen()`: lay out, apply new sizes, draw. */
static void frame()
{
  /* An edited screen is initialized again, as by wm_event_do_refresh_wm_and_depsgraph(). */
  if (screen_refresh) {
    screen_refresh = false;
    context_region = sidebar;
    ED_area_init(C_fake, win, area);
    context_region = nullptr;
  }
  if (!getenv("OLD_ORDER")) {
    ED_area_update_region_sizes(g_wm, win, area);
  }
  for (ARegion &region : area->regionbase) {
    if (region.runtime->visible && region.runtime->type->layout) {
      context_region = &region;
      ED_region_do_layout(C_fake, &region);
    }
  }
  context_region = nullptr;
  ED_area_update_region_sizes(g_wm, win, area);
  for (ARegion &region : area->regionbase) {
    if (region.runtime->visible && region.runtime->type->draw) {
      context_region = &region;
      ED_region_do_draw(C_fake, &region);
    }
  }
  context_region = nullptr;
}

static void open_window()
{
  build();
  g_wm = MEM_new<wmWindowManager>(__func__);
  g_wm->runtime = static_cast<bke::WindowManagerRuntime *>(calloc(1, sizeof(bke::WindowManagerRuntime)));
  g_wm->runtime->defaultconf = static_cast<wmKeyConfig *>(calloc(1, sizeof(wmKeyConfig)));
  win->runtime = static_cast<bke::WindowRuntime *>(calloc(1, sizeof(bke::WindowRuntime)));
  win->runtime->eventstate = MEM_new<wmEvent>(__func__);
  area->type = MEM_new<SpaceType>(__func__);
  corner(area->v1, 0, 0);
  corner(area->v2, 0, 1099);
  corner(area->v3, 819, 1099);
  corner(area->v4, 819, 0);
  panels_register();
  win->workspace_hook = static_cast<WorkSpaceInstanceHook *>(calloc(1, 512));
  U.uiflag |= USER_REDUCE_MOTION;
  scene_now = MEM_new<Scene>(__func__);
  STRNCPY(scene_now->id.name, "SCScene");
  area->flag |= AREA_FLAG_REGION_SIZE_UPDATE;
  ED_area_update_region_sizes(g_wm, win, area);
  frame();
  frame();
  frame();
}

static void report(const char *what)
{
  printf("[%s] ", ui::panel_category_active_get(sidebar, false));
  printf("%s: sidebar %d x %d at %d, tabs only %d, sizex %d sizey %d flag %d\n", what, sidebar->winx,
         sidebar->winy, sidebar->winrct.xmin, int(sidebar->runtime->sidebar_tabs_only_ios), sidebar->sizex,
         sidebar->sizey, int(sidebar->flag));
  std::fflush(stdout);
}

static wmOperator *modal_op;

static void operator_result(const wmOperatorStatus result)
{
  if (modal_op && (result & (OPERATOR_FINISHED | OPERATOR_CANCELLED))) {
    MEM_delete(modal_op);
    modal_op = nullptr;
  }
}

static void deliver(wmEvent &event)
{
  if (modal_op) {
    /* A running modal operator has the event first, and keeps it. */
    context_region = nullptr;
    operator_result(modal_op->type->modal(C_fake, modal_op, &event));
    return;
  }
  context_region = sidebar;
  int result = WM_UI_HANDLER_CONTINUE;
  const std::vector<Handler> now = handlers;
  for (auto it = now.rbegin(); it != now.rend() && result != WM_UI_HANDLER_BREAK; ++it) {
    result = it->handle(C_fake, &event, it->data);
    context_region = sidebar;
  }
  if (result != WM_UI_HANDLER_BREAK && event.type != TIMER) {
    test_region_handler(C_fake, &event);
  }
  context_region = nullptr;
}

static void send(const wmEventType type, const short val, const int x, const int y)
{
  wmEvent event = {};
  event.type = type;
  event.val = val;
  event.xy[0] = x;
  event.xy[1] = y;
  event.prev_press_xy[0] = x;
  event.prev_press_xy[1] = y;
  event.mval[0] = x - sidebar->winrct.xmin;
  event.mval[1] = y - sidebar->winrct.ymin;
  win->runtime->eventstate->xy[0] = x;
  win->runtime->eventstate->xy[1] = y;
  deliver(event);
}

/** Let every running timer go off, long after it was started. */
static void run_timers()
{
  now_seconds += 10.0;
  const std::vector<wmTimer *> running = timers;
  for (wmTimer *timer : running) {
    if (std::find(timers.begin(), timers.end(), timer) == timers.end()) {
      continue;
    }
    wmEvent event = {};
    event.type = TIMER;
    event.val = KM_NOTHING;
    event.customdata = timer;
    event.xy[0] = win->runtime->eventstate->xy[0];
    event.xy[1] = win->runtime->eventstate->xy[1];
    deliver(event);
    frame();
  }
}

static void tap(const int x, const int y)
{
  /* The second one is what WM_event_add_mousemove() sends after a button lets go. */
  send(MOUSEMOVE, KM_NOTHING, x, y);
  send(MOUSEMOVE, KM_NOTHING, x, y);
  send(LEFTMOUSE, KM_PRESS, x, y);
  frame();
  send(LEFTMOUSE, KM_RELEASE, x, y);
  frame();
  run_timers();
  frame();
}

static void tap_tab(const int index)
{
  const rcti tabs = ED_sidebar_tabs_rect_ios(sidebar);
  tap((tabs.xmin + tabs.xmax) / 2, tabs.ymax - 4 - 54 * index - 26);
}

/** The action zone that stands for the sidebar: its arrow while hidden, else its edge. */
static AZone *sidebar_zone()
{
  for (AZone &az : area->actionzones) {
    if (az.type == AZONE_REGION && az.region == sidebar) {
      return &az;
    }
  }
  return nullptr;
}

/** As the action zone operator does on a press in the zone: it queues this for the resize. */
static void start_resize(const int x, const int y)
{
  AZone *az = sidebar_zone();
  if (!az) {
    printf("no action zone\n");
    return;
  }
  win->runtime->eventstate->xy[0] = x;
  win->runtime->eventstate->xy[1] = y;
  modal_op = MEM_new<wmOperator>(__func__);
  modal_op->type = test_region_scale_type();
  context_region = nullptr;
  const wmOperatorStatus result = test_region_scale_invoke(C_fake, modal_op, area, az, x, y);
  operator_result(result);
}

static void release(const int x, const int y)
{
  pointer_down = false;
  send(LEFTMOUSE, KM_RELEASE, x, y);
  frame();
  run_timers();
  frame();
}

/** A press on the arrow or edge, moved sideways in small steps (left is positive), then lifted. */
static void drag_zone(const std::vector<int> &stops)
{
  AZone *az = sidebar_zone();
  const int x = (az->rect.xmin + az->rect.xmax) / 2;
  const int y = (az->rect.ymin + az->rect.ymax) / 2;
  pointer_down = true;
  start_resize(x, y);
  frame();
  int at = 0;
  for (const int stop : stops) {
    while (at != stop) {
      at += std::clamp(stop - at, -7, 7);
      send(MOUSEMOVE, KM_NOTHING, x - at, y);
      frame();
    }
  }
  release(x - at, y);
}

static void hide_sidebar()
{
  context_region = sidebar;
  if (!(sidebar->flag & RGN_FLAG_HIDDEN)) {
    ED_region_toggle_hidden(C_fake, sidebar);
  }
  context_region = nullptr;
  frame();
  run_timers();
  frame();
}

static void check(const char *what)
{
  report(what);
  for (ARegion *bar : {tools, sidebar}) {
    if (bar->runtime->visible && (bar->v2d.scroll & (V2D_SCROLL_VERTICAL | V2D_SCROLL_HORIZONTAL))) {
      printf("WRONG: the %s has a scroll bar after %s\n", bar == tools ? "toolbar" : "sidebar", what);
      failures++;
    }
  }
  const bool hidden = sidebar->flag & RGN_FLAG_HIDDEN;
  const bool tabs = !hidden && sidebar->winx == 64;
  const bool open = !hidden && sidebar->winx >= 290;
  if (!(hidden || tabs || open)) {
    printf("WRONG: the sidebar is %d wide after %s\n", sidebar->winx, what);
    failures++;
  }
  if (modal_op) {
    printf("WRONG: the resize is still running after %s\n", what);
    failures++;
  }
}

static void case_arrow()
{
  open_window();
  const std::vector<std::pair<const char *, std::vector<int>>> drags = {
      {"a tap on the arrow", {}},
      {"a short drag", {9}},
      {"a slow drag halfway", {40}},
      {"a drag past the bar", {200}},
      {"a drag out and back", {120, 0}},
      {"a drag back past the start", {60, -60}},
  };
  for (const auto &[name, stops] : drags) {
    hide_sidebar();
    report("hidden");
    printf("zone %p\n", static_cast<void *>(sidebar_zone()));
    const short sizex = sidebar->sizex, sizey = sidebar->sizey;
    drag_zone(stops);
    check(name);
    if ((sidebar->flag & RGN_FLAG_HIDDEN) || sidebar->winx != 64) {
      printf("WRONG: %s should show the tabs\n", name);
      failures++;
    }
    if (sidebar->sizex != sizex || sidebar->sizey != sizey) {
      printf("WRONG: %s changed the saved size %d,%d to %d,%d\n", name, sizex, sizey, sidebar->sizex, sidebar->sizey);
      failures++;
    }
    tap_tab(1);
    check("then a tab");
  }
  /* The edge of the open sidebar. */
  for (const int stop : {40, -40, -150, -250}) {
    if (sidebar->winx < 290 || (sidebar->flag & RGN_FLAG_HIDDEN)) {
      hide_sidebar();
      drag_zone({});
      tap_tab(0);
    }
    printf("edge drag by %d:\n", stop);
    drag_zone({stop});
    check("an edge drag");
  }
  hide_sidebar();
  drag_zone({});
  if (sidebar_zone()) {
    drag_zone({80});
    check("dragging the edge of the bar of tabs");
  }
}

/** What the layers panel opening and closing does to the 3D view: its left side moves. */
static void set_editor_left(const int x)
{
  area->v1->vec.x = area->v2->vec.x = short(x);
  area->flag |= AREA_FLAG_REGION_SIZE_UPDATE;
  ED_region_tag_redraw(sidebar);
}

static void press_hide()
{
  const rcti tabs = ED_sidebar_tabs_rect_ios(sidebar);
  tap((tabs.xmin + tabs.xmax) / 2, tabs.ymin + 22);
}

static void press_arrow()
{
  drag_zone({});
}

static void tap_fast(const int index)
{
  /* No redraw between the parts of the tap. */
  const rcti tabs = ED_sidebar_tabs_rect_ios(sidebar);
  const int x = (tabs.xmin + tabs.xmax) / 2, y = tabs.ymax - 4 - 54 * index - 26;
  send(MOUSEMOVE, KM_NOTHING, x, y);
  send(MOUSEMOVE, KM_NOTHING, x, y);
  send(LEFTMOUSE, KM_PRESS, x, y);
  send(LEFTMOUSE, KM_RELEASE, x, y);
}

static void key(const wmEventType type, const short modifier, const int x, const int y)
{
  wmEvent event = {};
  event.type = type;
  event.val = KM_PRESS;
  event.modifier = wmEventModifierFlag(modifier);
  event.xy[0] = x;
  event.xy[1] = y;
  event.mval[0] = x - sidebar->winrct.xmin;
  event.mval[1] = y - sidebar->winrct.ymin;
  deliver(event);
  frame();
}

/** A tap so quick that the finger is up before the resize starts, on whatever zone there is. */
static void quick_tap(ARegion *region, const char *what)
{
  AZone *zone = nullptr;
  for (AZone &az : area->actionzones) {
    if (az.type == AZONE_REGION && az.region == region) {
      zone = &az;
      break;
    }
  }
  if (!zone) {
    printf("WRONG: no zone for %s\n", what);
    failures++;
    return;
  }
  const int x = (zone->rect.xmin + zone->rect.xmax) / 2, y = (zone->rect.ymin + zone->rect.ymax) / 2;
  pointer_down = false;
  modal_op = MEM_new<wmOperator>(__func__);
  modal_op->type = test_region_scale_type();
  win->runtime->eventstate->xy[0] = x;
  win->runtime->eventstate->xy[1] = y;
  operator_result(test_region_scale_invoke(C_fake, modal_op, area, zone, x, y));
  frame();
  if (modal_op) {
    printf("WRONG: the resize waits for a release after %s\n", what);
    failures++;
    MEM_delete(modal_op);
    modal_op = nullptr;
  }
}

static void case_ends()
{
  open_window();
  const int open = sidebar->winx;
  quick_tap(sidebar, "a quick tap on the sidebar's edge");
  if (sidebar->winx != open || (sidebar->flag & RGN_FLAG_HIDDEN)) {
    printf("WRONG: a tap on the edge changed the sidebar\n");
    failures++;
  }
  hide_sidebar();
  quick_tap(sidebar, "a quick tap on the arrow");
  check("the quick arrow tap");
  tap_tab(0);
  context_region = tools;
  ED_region_toggle_hidden(C_fake, tools);
  context_region = nullptr;
  frame();
  quick_tap(tools, "a quick tap on the toolbar's arrow");
  if (tools->flag & RGN_FLAG_HIDDEN) {
    printf("WRONG: the toolbar's arrow did not show it\n");
    failures++;
  }
  quick_tap(tools, "a quick tap on the toolbar's edge");

  /* Leaving the app, or a new press, while an edge is being dragged. */
  for (const int lost : {0, 1, 2}) {
    const bool leave = lost == 0;
    AZone *az = sidebar_zone();
    const int x = (az->rect.xmin + az->rect.xmax) / 2, y = (az->rect.ymin + az->rect.ymax) / 2;
    pointer_down = true;
    start_resize(x, y);
    send(MOUSEMOVE, KM_NOTHING, x - 30, y);
    frame();
    if (!claimed) {
      printf("WRONG: a second finger would not end this drag\n");
      failures++;
    }
    if (leave) {
      wmEvent event = {};
      event.type = WINDEACTIVATE;
      deliver(event);
    }
    else {
      send(LEFTMOUSE, lost == 1 ? KM_PRESS : KM_DBL_CLICK, 10, 10);
    }
    pointer_down = false;
    frame();
    if (modal_op) {
      printf("WRONG: still dragging after %s\n",
             leave ? "leaving the app" : lost == 1 ? "a new press" : "a double press");
      failures++;
      MEM_delete(modal_op);
      modal_op = nullptr;
    }
    if (claimed) {
      printf("WRONG: the finger stays claimed\n");
      failures++;
    }
  }
}

/** Hide the toolbar with a width saved, as chosen on the iPad. */
static void hide_toolbar(const int sizex)
{
  tools->sizex = short(sizex);
  tools->sizey = toolbar_ios::WIDTH_IS_CHOSEN;
  screen_refresh = true;
  frame();
  if (!(tools->flag & RGN_FLAG_HIDDEN)) {
    context_region = tools;
    ED_region_toggle_hidden(C_fake, tools);
    context_region = nullptr;
  }
  frame();
  run_timers();
  frame();
}

static AZone *toolbar_zone()
{
  for (AZone &az : area->actionzones) {
    if (az.type == AZONE_REGION && az.region == tools) {
      return &az;
    }
  }
  return nullptr;
}

/** Press in the toolbar's zone, move by `moved` with the finger down, and let go. */
static void toolbar_drag(const int moved)
{
  AZone *az = toolbar_zone();
  if (!az) {
    printf("WRONG: the toolbar has no zone\n");
    failures++;
    return;
  }
  const int x = (az->rect.xmin + az->rect.xmax) / 2, y = (az->rect.ymin + az->rect.ymax) / 2;
  pointer_down = true;
  modal_op = MEM_new<wmOperator>(__func__);
  modal_op->type = test_region_scale_type();
  win->runtime->eventstate->xy[0] = x;
  win->runtime->eventstate->xy[1] = y;
  operator_result(test_region_scale_invoke(C_fake, modal_op, area, az, x, y));
  frame();
  send(MOUSEMOVE, KM_NOTHING, x + moved, y);
  frame();
  send(LEFTMOUSE, KM_RELEASE, x + moved, y);
  pointer_down = false;
  frame();
  run_timers();
  frame();
}

static void expect_toolbar(const int saved, const int winx, const char *what)
{
  if ((tools->flag & RGN_FLAG_HIDDEN) || tools->winx != winx || (saved && tools->sizex != saved)) {
    printf("WRONG: after %s the toolbar is %s, %d wide with %d saved; expected %d and %d\n",
           what,
           (tools->flag & RGN_FLAG_HIDDEN) ? "hidden" : "shown",
           tools->winx,
           tools->sizex,
           winx,
           saved);
    failures++;
  }
}

static void case_toolbar()
{
  open_window();
  const int normal = tools->winx;
  tools->sizex = 100;
  tools->sizey = toolbar_ios::WIDTH_IS_CHOSEN;
  screen_refresh = true;
  frame();
  const int chosen = tools->winx;
  if (chosen <= normal) {
    printf("WRONG: the chosen width %d is not wider than %d\n", chosen, normal);
    failures++;
  }

  hide_toolbar(100);
  quick_tap(tools, "a tap on the hidden toolbar's arrow");
  expect_toolbar(100, chosen, "a tap on the arrow");

  for (const int moved : {-60, 60}) {
    hide_toolbar(100);
    toolbar_drag(moved);
    expect_toolbar(100, chosen, "a drag of the arrow");
  }

  /* Saved too narrow for the buttons. */
  for (const int narrow : {1, 20, 40}) {
    hide_toolbar(narrow);
    quick_tap(tools, "a tap on the arrow with a narrow width saved");
    expect_toolbar(0, normal, "showing a narrow width");
  }

  /* The edge of the shown toolbar still resizes it, never narrower than the buttons. */
  tools->sizex = 100;
  screen_refresh = true;
  frame();
  /* It is on the right, so its left edge moves right to make it narrower. */
  toolbar_drag(30);
  if (tools->winx >= chosen || tools->winx <= normal) {
    printf("WRONG: dragging the edge gave %d\n", tools->winx);
    failures++;
  }
  toolbar_drag(-30);
  expect_toolbar(0, chosen, "dragging the edge back");
  toolbar_drag(tools->winx - normal + 10);
  if (!(tools->flag & RGN_FLAG_HIDDEN) && tools->winx < normal) {
    printf("WRONG: dragging the edge left it %d wide\n", tools->winx);
    failures++;
  }
}

/* A second quick press while a border of an editor is moved. */
static void case_border()
{
  open_window();
  for (const short val : {short(KM_PRESS), short(KM_DBL_CLICK)}) {
    if (!(test_area_move_press(C_fake, val) & OPERATOR_FINISHED)) {
      printf("WRONG: the border move goes on after %s\n",
             val == KM_PRESS ? "a new press" : "a double press");
      failures++;
    }
  }
}

static void case_hide()
{
  open_window();
  press_hide();
  report("after hide");
  for (ARegion &r : area->regionbase) {
    printf("region %d x %d..%d y %d..%d flag %d overlap %d\n", r.regiontype, r.winrct.xmin, r.winrct.xmax, r.winrct.ymin, r.winrct.ymax, int(r.flag), int(r.overlap));
    if (r.regiontype == RGN_TYPE_WINDOW) {
      const rcti *v = ED_region_visible_rect(&r);
      printf("visible %d..%d\n", v->xmin, v->xmax);
    }
  }
  AZone *az = sidebar_zone();
  printf("arrow x %d..%d y %d..%d shift %d\n", az->x1, az->x2, az->y1, az->y2, int(sidebar->runtime->sidebar_shift_ios));
}

static void case_stress()
{
  open_window();
  for (int round = 0; round < 24; round++) {
    character_mode = round % 3 == 1;
    set_editor_left(round % 4 < 2 ? 0 : 300);
    ED_region_tag_redraw(sidebar);
    frame();
    for (int i = 0; i < 4; i++) {
      if (sidebar->flag & RGN_FLAG_HIDDEN) {
        press_arrow();
        check("the arrow");
      }
      tap_tab((i + round) % (character_mode ? 3 : 4));
      check("a tab");
      if (i % 2 == 0) {
        set_editor_left(round % 2 ? 0 : 300);
        frame();
      }
    }
    tap_fast(round % 3);
    tap_fast((round + 1) % 3);
    frame();
    run_timers();
    frame();
    check("two fast taps");
    if (!(sidebar->flag & RGN_FLAG_HIDDEN)) {
      const rcti tabs = ED_sidebar_tabs_rect_ios(sidebar);
      const int x = tabs.xmin + 20, y = tabs.ymax - 30;
      key(EVT_TABKEY, KM_CTRL, x, y);
      key(WHEELDOWNMOUSE, 0, x, y);
      key(EVT_PADPERIOD, 0, x, y);
      key(RIGHTMOUSE, 0, x, y);
      context_region = sidebar;
      ui::panel_category_show_tab(*C_fake, sidebar, "Tool");
      context_region = nullptr;
      frame();
      check("keys and the search jump");
      press_hide();
      check("the hide button");
      if (!(sidebar->flag & RGN_FLAG_HIDDEN)) {
        printf("WRONG: the hide button did not hide\n");
        failures++;
      }
    }
  }
  /* What files saved since step 10 can hold: a chosen width of nothing, or of a sliver. */
  character_mode = false;
  set_editor_left(0);
  for (const int saved : {0, 1, 30}) {
    hide_sidebar();
    sidebar->sizex = short(saved);
    sidebar->sizey = -7272;
    press_arrow();
    tap_tab(0);
    check("a saved width that is too small");
    if (sidebar->winx != 358) {
      printf("WRONG: a saved width of %d opens %d wide\n", saved, sidebar->winx);
      failures++;
    }
  }
  /* An editor too narrow for the open sidebar. */
  for (const int left : {560, 640, 700, 760}) {
    set_editor_left(left);
    frame();
    frame();
    report("narrow editor");
    tap(sidebar->winrct.xmin + 5, sidebar->winrct.ymax - 5);
  }
}

static void case_tabs()
{
  open_window();
  report("start");
  for (int i = 0; i < 4; i++) {
    tap_tab(i);
    report("tab");
  }
  tap_tab(3);
  report("same tab again");
  tap_tab(0);
  report("open");
  tap(sidebar->winrct.xmin + 100, sidebar->winrct.ymax - 15);
  report("title");
  tap(sidebar->winrct.xmin + 100, sidebar->winrct.ymax - 60);
  report("section");
}
}  // namespace blender

int main(int argc, char **argv)
{
  using namespace blender;
  const std::string name = argc == 2 ? argv[1] : "";
  if (name == "tabs") { case_tabs(); }
  if (name == "arrow") { case_arrow(); }
  if (name == "stress") { case_stress(); }
  if (name == "hide") { case_hide(); }
  if (name == "ends") { case_ends(); }
  if (name == "toolbar") { case_toolbar(); }
  if (name == "border") { case_border(); }
  if (failures) { printf("%d WRONG\n", failures); return 1; }
  else if (name != "tabs" && name != "arrow" && name != "stress" && name != "hide" && name != "ends" && name != "toolbar" && name != "border") { return 2; }
  printf("PASS\n");
  std::fflush(stdout);
  std::_Exit(0);
}
