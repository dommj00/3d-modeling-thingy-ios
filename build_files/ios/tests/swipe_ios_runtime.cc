/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* A finger in the scrolling lists of the iPad. All of `interface_swipe_ios.cc` is in this program,
 * with the lines of the window manager that call it, mark a finger's events and queue its moves.
 * Only what is below the finger is made up. See `test_swipe_ios_runtime.py`. */

#include "interface_swipe_ios.cc"

#include "GHOST_Types.hh"

#include "BLI_math_vector_c.hh"

#include <cstdio>
#include <cstdlib>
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

static uint64_t finger_count = 0;
static bool finger_claimed = false;
uint64_t GHOST_IOSFinger_downCount()
{
  return finger_count;
}
void GHOST_IOSFinger_setClaimed(const bool claimed)
{
  finger_claimed = claimed;
}

namespace blender {

UserDef U;

/* -------------------------------------------------------------------- */
/* The window: one editor with one region, 400 x 600. */

static wmWindowManager *g_wm;
static wmWindow *window;
static bScreen *screen_now;
static ScrArea *area;
static ARegion *region;
static Main *main_now = reinterpret_cast<Main *>(1);
static double now = 100.0;

/* What is under the finger. */
static ui::Button *under = nullptr;
static bool under_is_editing = false;
static ui::Button *list_under = nullptr;
static bool in_edge_zone = false;
static bool row_under = false;

Main *CTX_data_main(const bContext * /*C*/)
{
  return main_now;
}
wmWindowManager *CTX_wm_manager(const bContext * /*C*/)
{
  return g_wm;
}
bScreen *CTX_wm_screen(const bContext * /*C*/)
{
  return screen_now;
}
ScrArea *CTX_wm_area(const bContext * /*C*/)
{
  return nullptr;
}
ARegion *CTX_wm_region(const bContext * /*C*/)
{
  return nullptr;
}
void CTX_wm_area_set(bContext * /*C*/, ScrArea * /*area*/) {}
void CTX_wm_region_set(bContext * /*C*/, ARegion * /*region*/) {}
bScreen *WM_window_get_active_screen(const wmWindow * /*win*/)
{
  return screen_now;
}
ScrArea *BKE_screen_find_area_xy(const bScreen * /*screen*/, int /*spacetype*/, const int[2])
{
  return area;
}
ARegion *BKE_area_find_region_xy(const ScrArea * /*area*/, int /*type*/, const int xy[2])
{
  return BLI_rcti_isect_pt_v(&region->winrct, xy) ? region : nullptr;
}
AZone *ED_area_actionzone_find_xy(ScrArea * /*area*/, const int[2])
{
  return in_edge_zone ? reinterpret_cast<AZone *>(1) : nullptr;
}
static bool file_screen = false;
bool ED_file_screen_area_ios(const ScrArea * /*area*/)
{
  return file_screen;
}
/* What is under the finger in the list, and whether the screen saves. */
static std::string file_row = "folder/Old versions";
static bool file_saves = false;
bool ED_file_screen_row_ios(const wmWindow * /*win*/,
                            const int /*xy*/[2],
                            std::string &r_row,
                            bool &r_saves)
{
  if (!file_screen || region->regiontype != RGN_TYPE_WINDOW) {
    return false;
  }
  r_row = file_row;
  r_saves = file_saves;
  return true;
}
bool ED_toolbar_is_bar_ios(const ARegion *region_test)
{
  return region_test->regiontype == RGN_TYPE_TOOLS;
}
/* The sidebar: tabs on the right, settings left of them. */
static bool sidebar = false;
static bool tabs_scroll = false;
static int tabs_scrolled = 0;
bool ED_sidebar_is_bars_ios(const ARegion * /*region*/)
{
  return sidebar;
}
bool ED_sidebar_on_tabs_ios(const ARegion * /*region*/, const int xy[2])
{
  return sidebar && xy[0] >= 330;
}
bool ED_sidebar_tabs_can_scroll_ios(const ARegion *region_test, const int xy[2])
{
  return tabs_scroll && ED_sidebar_on_tabs_ios(region_test, xy);
}
void ED_sidebar_tabs_scroll_ios(ARegion * /*region*/, const int pixels)
{
  tabs_scrolled += pixels;
}
bool ED_outliner_row_at_ios(const ScrArea * /*area*/, const ARegion *, int, rctf *)
{
  return row_under;
}
namespace ui {
Button *button_find_mouse_over_ex(const ARegion *, const int[2], bool, bool, ButtonFindPollFn, const void *)
{
  return under;
}
Button *listbox_find_mouse_over_ex(const ARegion *, const int[2])
{
  return list_under;
}
bool button_is_editing(const Button * /*but*/)
{
  return under_is_editing;
}
void window_to_block_fl(const ARegion *, const Block *, float *, float *) {}
void view2d_curRect_changed(const bContext * /*C*/, View2D *v2d)
{
  /* The view stays within its content. */
  const float height = BLI_rctf_size_y(&v2d->cur);
  v2d->cur.ymin = std::min(std::max(v2d->cur.ymin, v2d->tot.ymin), v2d->tot.ymax - height);
  v2d->cur.ymax = v2d->cur.ymin + height;
}
void view2d_sync(bScreen *, ScrArea *, View2D *, int) {}
void draw_roundbox_corner_set(int /*type*/) {}
void draw_roundbox_4fv(const rctf *, bool, float, const float[4]) {}
}  // namespace ui
void ED_region_tag_redraw(ARegion * /*region*/) {}
void ED_region_tag_redraw_no_rebuild(ARegion * /*region*/) {}
void ED_region_tag_refresh_ui(ARegion * /*region*/) {}
wmTimer *WM_event_timer_add(wmWindowManager *, wmWindow *win, wmEventType, double)
{
  wmTimer *timer = MEM_new<wmTimer>(__func__);
  timer->win = win;
  BLI_addtail(&g_wm->runtime->timers, timer);
  return timer;
}
void WM_event_timer_remove(wmWindowManager *, wmWindow *, wmTimer *timer)
{
  BLI_remlink(&g_wm->runtime->timers, timer);
  MEM_delete(timer);
}
int WM_event_drag_threshold(const wmEvent * /*event*/)
{
  return 10;
}
double BLI_time_now_seconds()
{
  return now;
}

/* -------------------------------------------------------------------- */
/* The lines of the window manager. */

#include "swipe_wm.inc"

static std::vector<std::string> delivered;

static void wm_event_free_last_handled(wmWindow * /*win*/, wmEvent *event)
{
  MEM_delete(event);
}

static std::string describe(const wmEvent *event)
{
  if (ISMOUSE_MOTION(event->type)) {
    return "move";
  }
  if (event->type == EVT_ESCKEY) {
    return "escape";
  }
  if (event->type == LEFTMOUSE) {
    return event->val == KM_PRESS     ? "press" :
           event->val == KM_DBL_CLICK ? "double" :
                                        "release";
  }
  if (event->type == RIGHTMOUSE) {
    return event->val == KM_PRESS ? "menu-press" : "menu-release";
  }
  return "other";
}

static void handle_events()
{
  bContext *C = nullptr;
  wmWindow &win = *window;
  wmEvent *event;
  while ((event = win.runtime->event_queue.first())) {
#include "swipe_hook.inc"
    delivered.push_back(describe(event));
    BLI_remlink(&win.runtime->event_queue, event);
    wm_event_free_last_handled(&win, event);
  }
}

/** Events other than moves, which the list of what arrived is about. */
static std::string got()
{
  std::string text;
  for (const std::string &name : delivered) {
    if (name != "move") {
      text += text.empty() ? name : " " + name;
    }
  }
  return text;
}

/* -------------------------------------------------------------------- */
/* What the iPad sends. */

static int finger_xy[2];

static void send(const wmEventType type, const short val, const float kind, const bool pencil = false)
{
  GHOST_TabletData tablet = GHOST_TABLET_DATA_NONE;
  tablet.Pressure = kind;
  wmEvent event = {};
  event.type = type;
  event.val = val;
  event.xy[0] = finger_xy[0];
  event.xy[1] = finger_xy[1];
  event.tablet.active = pencil ? EVT_TABLET_STYLUS : EVT_TABLET_NONE;
  event.flag = wm_event_flag_finger_ios(tablet);
  if (type == MOUSEMOVE) {
    wm_event_add_mousemove(window, &event);
  }
  else {
    wm_event_add_intern(window, &event);
  }
}

static void press(const int x = 200, const int y = 300, const float kind = GHOST_IOS_FINGER)
{
  finger_count++;
  finger_xy[0] = x;
  finger_xy[1] = y;
  send(LEFTMOUSE, KM_PRESS, kind);
  handle_events();
}
static void move(const int dx, const int dy)
{
  now += 0.016;
  finger_xy[0] += dx;
  finger_xy[1] += dy;
  send(MOUSEMOVE, KM_NOTHING, 1.0f);
  handle_events();
}
static void lift(const float kind = GHOST_IOS_FINGER)
{
  send(LEFTMOUSE, KM_RELEASE, kind);
  handle_events();
}
static void tick()
{
  now += 0.016;
  if (wmTimer *timer = g_wm->runtime->timers.first()) {
    wmEvent event = {};
    event.type = TIMER;
    event.customdata = timer;
    wm_event_add_intern(window, &event);
    handle_events();
  }
}
static void hold(const int x = 200, const int y = 300)
{
  finger_count++;
  finger_xy[0] = x;
  finger_xy[1] = y;
  send(MOUSEMOVE, KM_NOTHING, GHOST_IOS_FINGER_HELD);
  handle_events();
}

static float scrolled()
{
  return 600.0f - region->v2d.cur.ymin;
}

static ui::Button *button(const ui::ButtonType type)
{
  ui::Button *but = static_cast<ui::Button *>(calloc(1, sizeof(ui::Button)));
  but->type = type;
  return but;
}

static void build(const int spacetype, const int regiontype)
{
  U.scale_factor = 1.0f;
  U.widget_unit = 20;
  g_wm = MEM_new<wmWindowManager>(__func__);
  g_wm->runtime = static_cast<bke::WindowManagerRuntime *>(calloc(1, sizeof(bke::WindowManagerRuntime)));
  window = MEM_new<wmWindow>(__func__);
  window->runtime = static_cast<bke::WindowRuntime *>(calloc(1, sizeof(bke::WindowRuntime)));
  window->runtime->eventstate = MEM_new<wmEvent>(__func__);
  screen_now = MEM_new<bScreen>(__func__);
  area = MEM_new<ScrArea>(__func__);
  area->spacetype = spacetype;
  region = MEM_new<ARegion>(__func__);
  region->runtime = static_cast<bke::ARegionRuntime *>(calloc(1, sizeof(bke::ARegionRuntime)));
  region->runtime->visible = true;
  region->regiontype = eRegion_Type(regiontype);
  region->winx = 400;
  region->winy = 600;
  region->winrct = {0, 399, 0, 599};
  region->v2d.mask = {0, 399, 0, 599};
  /* Content three screens high, looking at the top third. */
  region->v2d.tot = {0, 400, -1200, 600};
  region->v2d.cur = {0, 400, 0, 600};
  BLI_addtail(&screen_now->areabase, area);
  BLI_addtail(&area->regionbase, region);
}

static float view_top()
{
  return region->v2d.cur.ymin;
}

/* -------------------------------------------------------------------- */
/* Cases. */

static void case_tap()
{
  under = button(ui::ButtonType::But);
  press();
  CHECK(got() == "");
  lift();
  CHECK(got() == "press release");
  CHECK(view_top() == 0.0f);
}

static void case_swipe()
{
  const ui::ButtonType types[] = {ui::ButtonType::But,
                                  ui::ButtonType::Checkbox,
                                  ui::ButtonType::Menu,
                                  ui::ButtonType::Num,
                                  ui::ButtonType::NumSlider,
                                  ui::ButtonType::IconToggle,
                                  ui::ButtonType::ViewItem,
                                  ui::ButtonType::Text,
                                  ui::ButtonType::Color,
                                  ui::ButtonType::Tab};
  for (const ui::ButtonType type : types) {
    /* Small and quick: one move past the threshold, then lifted at once. */
    for (const int step : {12, 200}) {
      delivered.clear();
      region->v2d.cur = {0, 400, 0, 600};
      under = button(type);
      press();
      move(0, step);
      move(0, 30);
      CHECK(view_top() == -float(step + 30));
      lift();
      CHECK(got() == "");
      CHECK(!finger_claimed);
      while (g_wm->runtime->timers.first()) {
        tick();
      }
    }
  }
}

static void case_sideways()
{
  for (const ui::ButtonType type : {ui::ButtonType::Num, ui::ButtonType::NumSlider}) {
    delivered.clear();
    under = button(type);
    press();
    move(30, 3);
    CHECK(got() == "press");
    CHECK(finger_claimed);
    move(30, 0);
    lift();
    CHECK(got() == "press release");
    CHECK(view_top() == 0.0f);
  }
  for (const ui::ButtonType type : {ui::ButtonType::But, ui::ButtonType::Checkbox}) {
    delivered.clear();
    under = button(type);
    press();
    move(30, 3);
    move(30, 100);
    lift();
    CHECK(got() == "");
    CHECK(view_top() == 0.0f);
  }
}

static void case_hold()
{
  hold();
  CHECK(got() == "");
  send(LEFTMOUSE, KM_PRESS, GHOST_IOS_FINGER);
  handle_events();
  CHECK(got() == "press");
  CHECK(finger_claimed);
  move(0, 100);
  lift();
  CHECK(got() == "press release");
  CHECK(view_top() == 0.0f);
}

static void case_cancelled()
{
  /* Before anything was decided: not a tap. */
  press();
  lift(GHOST_IOS_FINGER_CANCELLED);
  CHECK(got() == "");
  /* While scrolling: it stops where it is. */
  press();
  move(0, 100);
  lift(GHOST_IOS_FINGER_CANCELLED);
  CHECK(got() == "");
  CHECK(g_wm->runtime->timers.first() == nullptr);
  /* While a number follows the finger: the release ends it. */
  delivered.clear();
  under = button(ui::ButtonType::Num);
  press();
  move(30, 0);
  lift(GHOST_IOS_FINGER_CANCELLED);
  CHECK(got() == "press release");
  CHECK(!finger_claimed);
  /* While rows are dragged: called off instead of dropped. */
  delivered.clear();
  wmDrag *drag = static_cast<wmDrag *>(calloc(1, sizeof(wmDrag)));
  BLI_addtail(&g_wm->runtime->drags, drag);
  hold();
  send(LEFTMOUSE, KM_PRESS, GHOST_IOS_FINGER);
  handle_events();
  lift(GHOST_IOS_FINGER_CANCELLED);
  CHECK(got() == "press escape");
}

/** The editor closes, turns or is replaced by another file under the finger. */
static void interrupt(const int kind)
{
  if (kind == 0) {
    region->runtime->visible = false;
  }
  else if (kind == 1) {
    region->winx = 600;
  }
  else {
    main_now = reinterpret_cast<Main *>(2);
  }
}

static void restore()
{
  region->runtime->visible = true;
  region->winx = 400;
  main_now = reinterpret_cast<Main *>(1);
}

static void case_interrupted()
{
  for (const int kind : {0, 1, 2}) {
    /* Before anything was decided. */
    delivered.clear();
    under = button(ui::ButtonType::But);
    press();
    interrupt(kind);
    lift();
    CHECK(got() == "");
    restore();

    /* While scrolling. */
    press();
    move(0, 100);
    interrupt(kind);
    move(0, 100);
    move(0, 100);
    lift();
    CHECK(got() == "");
    restore();

    /* A number follows the finger: it is let go at once, and stays let go. */
    delivered.clear();
    under = button(ui::ButtonType::Num);
    press();
    move(30, 0);
    interrupt(kind);
    move(30, 0);
    CHECK(got() == "press release");
    CHECK(!finger_claimed);
    restore();

    /* The next tap works. */
    delivered.clear();
    under = button(ui::ButtonType::But);
    press();
    lift();
    CHECK(got() == "press release");
  }
}

static void case_glide()
{
  press();
  move(0, 60);
  move(0, 60);
  lift();
  CHECK(g_wm->runtime->timers.first() != nullptr);
  const float at_lift = view_top();
  tick();
  tick();
  CHECK(view_top() < at_lift);
  /* A finger lands: it stops, and that touch presses nothing. */
  finger_count++;
  tick();
  CHECK(g_wm->runtime->timers.first() == nullptr);
  const float stopped = view_top();
  finger_count--;
  press();
  lift();
  CHECK(got() == "");
  CHECK(view_top() == stopped);
  press();
  lift();
  CHECK(got() == "press release");

  /* A finger that rested before lifting leaves the list where it is. */
  press();
  move(0, 60);
  now += 0.5;
  lift();
  CHECK(g_wm->runtime->timers.first() == nullptr);

  /* It stops at the end of the content. */
  press();
  move(0, -300);
  move(0, -300);
  lift();
  for (int i = 0; i < 400; i++) {
    tick();
  }
  CHECK(g_wm->runtime->timers.first() == nullptr);
  CHECK(view_top() == 0.0f);
}

static void case_keeps_finger()
{
  for (const ui::ButtonType type : {ui::ButtonType::Curve,
                                    ui::ButtonType::CurveProfile,
                                    ui::ButtonType::ColorBand,
                                    ui::ButtonType::HsvCube,
                                    ui::ButtonType::HsvCircle,
                                    ui::ButtonType::Unitvec,
                                    ui::ButtonType::Grip,
                                    ui::ButtonType::Scroll})
  {
    delivered.clear();
    under = button(type);
    press();
    CHECK(got() == "press");
    move(0, 100);
    lift();
    CHECK(view_top() == 0.0f);
  }
  /* Text being edited. */
  delivered.clear();
  under = button(ui::ButtonType::Text);
  under_is_editing = true;
  press();
  CHECK(got() == "press");
  under_is_editing = false;
  lift();
  /* The edge of an editor. */
  delivered.clear();
  under = nullptr;
  in_edge_zone = true;
  press();
  CHECK(got() == "press");
  in_edge_zone = false;
}

static void case_pencil()
{
  auto pencil = [](const short val) {
    send(LEFTMOUSE, val, 0.5f, true);
    handle_events();
  };
  /* On a button it works as everywhere. */
  finger_xy[0] = 200;
  finger_xy[1] = 300;
  under = button(ui::ButtonType::But);
  pencil(KM_PRESS);
  CHECK(got() == "press");
  pencil(KM_RELEASE);
  /* On empty space it scrolls, and still taps. */
  delivered.clear();
  under = nullptr;
  pencil(KM_PRESS);
  move(0, 100);
  pencil(KM_RELEASE);
  CHECK(got() == "");
  CHECK(view_top() == -100.0f);
  pencil(KM_PRESS);
  pencil(KM_RELEASE);
  CHECK(got() == "press release");
}

/** The second of two quick taps. */
static void again(const float kind = GHOST_IOS_FINGER)
{
  finger_count++;
  send(LEFTMOUSE, KM_DBL_CLICK, kind);
  handle_events();
  lift(kind);
}

static void tap(const float kind = GHOST_IOS_FINGER)
{
  delivered.clear();
  press(200, 300, kind);
  lift(kind);
}

static void case_file_screen()
{
  file_screen = true;
  under = nullptr;
  /* A second flick right after the first arrives as a double click. It scrolls too, and does not
   * reach the row under the finger. */
  finger_count++;
  finger_xy[0] = 200;
  finger_xy[1] = 300;
  send(LEFTMOUSE, KM_DBL_CLICK, GHOST_IOS_FINGER);
  handle_events();
  CHECK(got() == "");
  move(0, 100);
  lift();
  CHECK(got() == "");
  CHECK(view_top() == -100.0f);
  while (g_wm->runtime->timers.first()) {
    tick();
  }
  /* A double tap on one file in one folder opens it. */
  file_row = "folder/Cat.blend";
  tap();
  delivered.clear();
  again();
  CHECK(got() == "double release");
}

static void case_file_folder_opened()
{
  /* The first tap opened a folder: something else is under the finger for the second, and it does
   * nothing. With a mouse too. */
  file_screen = true;
  under = nullptr;
  for (const float kind : {GHOST_IOS_FINGER, 1.0f}) {
    file_row = "folder/Old versions";
    tap(kind);
    CHECK(got() == "press release");
    file_row = "folder/Old versions/Cat.stl";
    delivered.clear();
    again(kind);
    CHECK(got() == "");
    /* The tap after that is an ordinary one. */
    tap(kind);
    CHECK(got() == "press release");
  }
}

static void case_file_saving()
{
  /* While saving, a double tap only picks the name, as one tap does. */
  file_screen = true;
  file_saves = true;
  under = nullptr;
  file_row = "folder/Cat.stl";
  for (const float kind : {GHOST_IOS_FINGER, 1.0f}) {
    tap(kind);
    delivered.clear();
    again(kind);
    CHECK(got() == "press release");
  }
}

static void case_double()
{
  /* In the settings and the object list too, a quick second flick only scrolls. */
  under = button(ui::ButtonType::But);
  finger_count++;
  finger_xy[0] = 200;
  finger_xy[1] = 300;
  send(LEFTMOUSE, KM_DBL_CLICK, GHOST_IOS_FINGER);
  handle_events();
  CHECK(got() == "");
  move(0, 100);
  lift();
  CHECK(got() == "");
  CHECK(view_top() == -100.0f);
  while (g_wm->runtime->timers.first()) {
    tick();
  }
  /* A real double tap is still one, which renames in the object list. */
  delivered.clear();
  again();
  CHECK(got() == "double release");
}

static void case_file_long_press()
{
  /* A finger that rests on a row opens its menu: a right click. */
  file_screen = true;
  under = nullptr;
  hold();
  delivered.clear();
  send(LEFTMOUSE, KM_PRESS, GHOST_IOS_FINGER);
  handle_events();
  lift();
  CHECK(got() == "menu-press menu-release");
  /* The next tap is an ordinary one, and a Pencil or mouse never does this. */
  tap();
  CHECK(got() == "press release");
}

static void case_file_settings()
{
  /* The operator's settings scroll by finger, they are longer than a landscape window. */
  file_screen = true;
  under = button(ui::ButtonType::But);
  press();
  move(0, 100);
  lift();
  CHECK(got() == "");
  CHECK(view_top() == -100.0f);
}

static void case_mouse()
{
  /* A mouse, a trackpad and the finger that moves the cursor have no mark. */
  press(200, 300, 1.0f);
  CHECK(got() == "press");
  move(0, 100);
  lift(1.0f);
  CHECK(got() == "press release");
  CHECK(view_top() == 0.0f);
}

static void case_fits()
{
  region->v2d.tot = {0, 400, 0, 600};
  under = button(ui::ButtonType::But);
  press();
  move(0, 100);
  lift();
  CHECK(got() == "");
  CHECK(view_top() == 0.0f);
}

static void case_sidebar()
{
  sidebar = true;
  under = button(ui::ButtonType::But);
  /* The settings scroll, and the button under the finger is not used. */
  press(200, 300);
  move(0, 100);
  lift();
  CHECK(got() == "");
  CHECK(view_top() == -100.0f && tabs_scrolled == 0);
  /* Tabs that all fit: nothing scrolls, not even the settings beside them. */
  press(360, 300);
  move(0, 100);
  lift();
  CHECK(view_top() == -100.0f && tabs_scrolled == 0);
  got();
  /* Tabs that don't fit scroll on their own, and no tab is opened by the swipe. */
  tabs_scroll = true;
  press(360, 300);
  move(0, 100);
  lift();
  CHECK(got() == "");
  CHECK(view_top() == -100.0f && tabs_scrolled == 100);
}

static void case_toolbar()
{
  under = button(ui::ButtonType::But);
  press();
  move(0, 100);
  lift();
  CHECK(got() == "");
  CHECK(view_top() == -100.0f);
  /* Sideways opens the tool's group: the button gets the finger. */
  press();
  move(-30, 0);
  lift();
  CHECK(got() == "press release");
}

static void case_long_list()
{
  ui::Button *listbox = button(ui::ButtonType::ListBox);
  listbox->rect = {0, 400, 200, 400};
  uiList *ui_list = MEM_new<uiList>(__func__);
  ui_list->dyn_data = new uiListDyn();
  ui_list->dyn_data->height = 20;
  ui_list->dyn_data->visual_height = 5;
  listbox->custom_data = ui_list;
  list_under = under = listbox;
  press();
  move(0, 80);
  move(0, 40);
  CHECK(ui_list->list_scroll == 3);
  CHECK(view_top() == 0.0f);
  lift();
  CHECK(got() == "");
  /* A list that fits lets the settings scroll. */
  ui_list->dyn_data->height = 5;
  press();
  move(0, 100);
  lift();
  CHECK(view_top() == -100.0f);
}

static void case_panel_handle()
{
  ui::Block *block = static_cast<ui::Block *>(calloc(1, sizeof(ui::Block)));
  Panel *panel = MEM_new<Panel>(__func__);
  panel->type = static_cast<PanelType *>(calloc(1, sizeof(PanelType)));
  block->panel = panel;
  block->rect = {0, 380, 200, 280};
  BLI_addtail(&region->runtime->uiblocks, block);
  /* On the dots of the title, the finger reorders. */
  press(370, 290);
  CHECK(got() == "press");
  lift();
  /* Elsewhere in the title, a swipe scrolls. */
  delivered.clear();
  press(100, 290);
  move(0, 100);
  lift();
  CHECK(got() == "");
}

static void case_something_else_has_the_say()
{
  /* A menu is open. */
  ARegion *popup = MEM_new<ARegion>(__func__);
  popup->regiontype = RGN_TYPE_TEMPORARY;
  BLI_addtail(&screen_now->regionbase, popup);
  press();
  CHECK(got() == "press");
  lift();
  BLI_remlink(&screen_now->regionbase, popup);
  /* A tool that takes all events is running. */
  delivered.clear();
  wmOperatorType *type = static_cast<wmOperatorType *>(calloc(1, sizeof(wmOperatorType)));
  type->flag = OPTYPE_BLOCKING;
  wmOperator *op = static_cast<wmOperator *>(calloc(1, sizeof(wmOperator)));
  op->type = type;
  wmEventHandler_Op *handler = static_cast<wmEventHandler_Op *>(
      calloc(1, sizeof(wmEventHandler_Op)));
  handler->head.type = WM_HANDLER_TYPE_OP;
  handler->op = op;
  BLI_addtail(&window->runtime->modalhandlers, &handler->head);
  press();
  CHECK(got() == "press");
}

}  // namespace blender

int main(int argc, char **argv)
{
  using namespace blender;
  CHECK(argc == 2);
  test_name = argv[1];
  const bool toolbar = test_name == "toolbar";
  const bool in_view = toolbar || test_name == "sidebar";
  const bool files = test_name.rfind("file_", 0) == 0;
  build(files ? SPACE_FILE : (in_view ? SPACE_VIEW3D : SPACE_PROPERTIES),
        toolbar ? RGN_TYPE_TOOLS :
        test_name == "file_settings" ? RGN_TYPE_TOOL_PROPS :
                                       (in_view ? RGN_TYPE_UI : RGN_TYPE_WINDOW));
  const std::pair<const char *, void (*)()> cases[] = {
      {"tap", case_tap},
      {"file_screen", case_file_screen},
      {"file_folder_opened", case_file_folder_opened},
      {"file_saving", case_file_saving},
      {"file_long_press", case_file_long_press},
      {"file_settings", case_file_settings},
      {"double", case_double},
      {"swipe", case_swipe},
      {"sideways", case_sideways},
      {"hold", case_hold},
      {"cancelled", case_cancelled},
      {"interrupted", case_interrupted},
      {"glide", case_glide},
      {"keeps_finger", case_keeps_finger},
      {"pencil", case_pencil},
      {"mouse", case_mouse},
      {"fits", case_fits},
      {"toolbar", case_toolbar},
      {"sidebar", case_sidebar},
      {"long_list", case_long_list},
      {"panel_handle", case_panel_handle},
      {"something_else", case_something_else_has_the_say},
  };
  for (const auto &[name, run] : cases) {
    if (test_name == name) {
      run();
      printf("PASS: %s\n", argv[1]);
      /* The made up window is never freed. */
      std::fflush(stdout);
      std::_Exit(0);
    }
  }
  return 1;
}
