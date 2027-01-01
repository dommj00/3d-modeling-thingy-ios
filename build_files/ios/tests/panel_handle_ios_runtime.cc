/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* Presses and drags the layers panel's edge with the real code. See `test_panel_handle_ios.py`. */

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "screen_panel_handle_ios.cc"

namespace blender {
/* Cut out of `screen.cc` and `area.cc` by the test. */
#include "screen_verts_extract.inc"
#include "area_totrct_extract.inc"
UserDef U;
}  // namespace blender

using namespace blender;

static int failures = 0;
#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: line %d: %s\n", __LINE__, #expr); \
      failures++; \
    } \
  } while (0)

/* Stand-ins. A point is 2 pixels, as on every iPad. */
static bScreen *screen;
static wmWindow *win;
static wmOperatorType operator_type;
static wmOperator *running;
static bool claimed, character_mode;
static std::vector<float> colors;

static void result(const wmOperatorStatus status)
{
  if (!(status & OPERATOR_RUNNING_MODAL)) {
    MEM_delete(running);
    running = nullptr;
  }
}

namespace blender {
bool screen_character_mode_is_hidden_ios(const ScrArea * /*area*/)
{
  return character_mode;
}
bool screen_character_mode_place_ios(const bScreen * /*screen*/, ScrArea * /*area*/)
{
  return false;
}
bool ED_area_is_global(const ScrArea * /*area*/)
{
  return false;
}
ScrArea *ED_screen_areas_iter_first(const wmWindow * /*win*/, const bScreen *screen)
{
  return static_cast<ScrArea *>(screen->areabase.first_);
}
ScrArea *ED_screen_areas_iter_next(const bScreen * /*screen*/, const ScrArea *area)
{
  return area->next;
}
void ED_screen_global_areas_sync(wmWindow * /*win*/) {}
void ED_area_tag_redraw(ScrArea * /*area*/) {}
bool ED_operator_screenactive(bContext * /*C*/)
{
  return true;
}
bScreen *CTX_wm_screen(const bContext * /*C*/)
{
  return screen;
}
wmWindow *CTX_wm_window(const bContext * /*C*/)
{
  return win;
}
void CTX_wm_window_set(bContext * /*C*/, wmWindow * /*win*/) {}
bScreen *WM_window_get_active_screen(const wmWindow * /*win*/)
{
  return screen;
}
void WM_event_add_notifier(const bContext * /*C*/, uint /*type*/, void * /*reference*/) {}
wmEventHandler_Op *WM_event_add_modal_handler(bContext * /*C*/, wmOperator * /*op*/)
{
  return nullptr;
}
void WM_operatortype_append(void (*opfunc)(wmOperatorType *))
{
  opfunc(&operator_type);
}
wmOperatorStatus WM_operator_name_call(bContext *C,
                                       const char * /*idname*/,
                                       wm::OpCallContext /*context*/,
                                       PointerRNA * /*properties*/,
                                       const wmEvent *event)
{
  running = MEM_new<wmOperator>(__func__);
  running->type = &operator_type;
  result(operator_type.invoke(C, running, event));
  return OPERATOR_FINISHED;
}
namespace ui {
void draw_roundbox_corner_set(int /*type*/) {}
void draw_roundbox_4fv(const rctf * /*rect*/, bool /*filled*/, float /*rad*/, const float col[4])
{
  colors.push_back(col[0]);
}
}  // namespace ui
void GPU_blend(GPUBlend /*blend*/) {}
}  // namespace blender

void GHOST_IOSFinger_setClaimed(const bool value)
{
  claimed = value;
}

void _BLI_assert_print_pos(const char *file, int line, const char * /*function*/, const char *id)
{
  printf("FAIL: assert %s:%d: %s\n", file, line, id);
  exit(1);
}
void _BLI_assert_print_backtrace() {}

static ScrArea *add(const int type, const int xmin, const int xmax, const int ymin, const int ymax)
{
  ScrArea *area = MEM_new<ScrArea>("area");
  area->spacetype = char(type);
  if (type != SPACE_VIEW3D) {
    area->flag |= AREA_FLAG_IOS_PANEL;
  }
  BLI_addtail(&screen->areabase, area);
  layers_panel_ios::place_area(*screen, *area, {xmin, xmax, ymin, ymax});
  return area;
}

static ScrArea *outliner, *properties, *view;

/* An iPad in portrait, 820 by 1180 points, with the panel 300 points wide. */
static void build(const int panel_width = 600)
{
  screen = MEM_new<bScreen>("screen");
  properties = add(SPACE_PROPERTIES, 0, panel_width, 0, 1500);
  outliner = add(SPACE_OUTLINER, 0, panel_width, 1500, 2300);
  view = add(SPACE_VIEW3D, panel_width, 1640, 0, 2300);
  layers_panel_ios::clean_geometry(*screen);
  running = nullptr;
}

static int width()
{
  return outliner->v3->vec.x - outliner->v1->vec.x;
}

static wmEvent event_make(const int type, const int val, const int x, const int y)
{
  wmEvent event = {};
  event.type = wmEventType(type);
  event.val = val;
  event.xy[0] = x;
  event.xy[1] = y;
  return event;
}

/** \return Whether the press was taken. */
static bool press(const int x, const int y)
{
  const wmEvent event = event_make(LEFTMOUSE, KM_PRESS, x, y);
  return ED_screen_panel_press_ios(nullptr, win, &event);
}

static void send(const int type, const int val, const int x, const int y = 1150)
{
  if (running) {
    const wmEvent event = event_make(type, val, x, y);
    result(operator_type.modal(nullptr, running, &event));
  }
}

static float handle_color()
{
  colors.clear();
  screen_panel_handle_draw_ios(win);
  if (colors.size() == 2) {
    return colors[1];
  }
  if (!colors.empty()) {
    printf("colors %zu %f\n", colors.size(), colors.back());
  }
  return -1.0f;
}

static void drag()
{
  build();
  CHECK(std::abs(handle_color() - 0xc4 / 255.0f) < 0.002f);
  CHECK(press(600, 1150));
  CHECK(running && claimed);
  CHECK(std::abs(handle_color() - 0x6e / 255.0f) < 0.002f);
  send(MOUSEMOVE, KM_NOTHING, 700);
  CHECK(width() == 700 && view->v1->vec.x == 700 && view->v3->vec.x == 1640);
  send(MOUSEMOVE, KM_NOTHING, 650);
  CHECK(width() == 650);
  send(LEFTMOUSE, KM_RELEASE, 650);
  CHECK(!running && !claimed);
  CHECK(std::abs(handle_color() - 0xc4 / 255.0f) < 0.002f);

  /* A tap, also an unsteady one, does nothing. */
  build();
  CHECK(press(600, 1150));
  send(MOUSEMOVE, KM_NOTHING, 605);
  send(LEFTMOUSE, KM_RELEASE, 605);
  CHECK(width() == 600 && !running);

  /* The panel keeps 260 points and the 3D view 300. */
  CHECK(press(600, 1150));
  send(MOUSEMOVE, KM_NOTHING, 0);
  CHECK(width() == 520);
  send(MOUSEMOVE, KM_NOTHING, 1640);
  CHECK(width() == 1040 && view->v3->vec.x - view->v1->vec.x == 600);
  send(EVT_ESCKEY, KM_PRESS, 1640);
  CHECK(width() == 600 && !running);

  /* A lost release: leaving the app, or the next press. */
  CHECK(press(600, 1150));
  send(WINDEACTIVATE, KM_NOTHING, 600);
  CHECK(!running && !claimed);
  CHECK(press(600, 1150));
  send(LEFTMOUSE, KM_PRESS, 100);
  CHECK(!running && !claimed);
}

/* A second quick press arrives as a double click. */
static void double_press()
{
  build();
  const wmEvent event = event_make(LEFTMOUSE, KM_DBL_CLICK, 600, 1150);
  CHECK(ED_screen_panel_press_ios(nullptr, win, &event));
  CHECK(running);
  send(MOUSEMOVE, KM_NOTHING, 700);
  CHECK(width() == 700);
  send(LEFTMOUSE, KM_RELEASE, 700);

  CHECK(press(700, 1150));
  send(LEFTMOUSE, KM_DBL_CLICK, 100);
  CHECK(!running && !claimed);
}

static void zones()
{
  build();
  /* The handle is touched 16 points to each side and 44 up and down. */
  for (const auto &[x, y, taken] : {std::tuple{569, 1150, true},
                                    {631, 1236, true},
                                    {567, 1150, false},
                                    {631, 1240, false},
                                    /* The rest of the edge, 6 points to each side. */
                                    {589, 100, true},
                                    {611, 2000, true},
                                    {586, 100, false},
                                    {614, 2000, false}})
  {
    const bool got = press(x, y);
    if (got != taken) {
      printf("FAIL: press at %d, %d was %staken\n", x, y, got ? "" : "not ");
      failures++;
    }
    send(LEFTMOUSE, KM_RELEASE, x, y);
  }

  ARegion *menu = MEM_new<ARegion>("menu");
  BLI_rcti_init(&menu->winrct, 500, 700, 1000, 1300);
  BLI_addtail(&screen->regionbase, menu);
  CHECK(!press(600, 1150));
  BLI_remlink(&screen->regionbase, menu);

  wmOperatorType blocking = {};
  blocking.flag = OPTYPE_BLOCKING;
  wmOperator other = {};
  other.type = &blocking;
  wmEventHandler_Op handler = {};
  handler.head.type = WM_HANDLER_TYPE_OP;
  handler.op = &other;
  BLI_addtail(&win->runtime->modalhandlers, &handler.head);
  CHECK(!press(600, 1150));
  BLI_remlink(&win->runtime->modalhandlers, &handler.head);

  character_mode = true;
  CHECK(!press(600, 1150) && handle_color() == -1.0f);
  character_mode = false;
  screen->state = SCREENFULL;
  CHECK(!press(600, 1150));
}

static void borders()
{
  build();
  const rcti window = {0, 1640, 0, 2360};
  for (ScrArea *area : {outliner, properties, view}) {
    area_calc_totrct(screen, area, &window);
  }
  /* The panel and the 3D view touch. The gap inside the panel stays. */
  CHECK(outliner->totrct.xmax + 1 == view->totrct.xmin && view->totrct.xmin == 600);
  CHECK(properties->totrct.xmax + 1 == view->totrct.xmin);
  CHECK(outliner->totrct.ymin - properties->totrct.ymax >= 4);
  CHECK(view->totrct.xmax < 1640);

  for (ScrArea *area : {outliner, view}) {
    rctf rect = {float(area->totrct.xmin), float(area->totrct.xmax), 0.0f, 100.0f};
    rcti clip;
    CHECK(screen_panel_handle_clip_ios(screen, *area, &rect, &clip));
    if (area == outliner) {
      CHECK(clip.xmax == 600 && rect.xmax > 640 && rect.xmin == area->totrct.xmin);
    }
    else {
      CHECK(clip.xmin == 600 && rect.xmin < 560 && rect.xmax == area->totrct.xmax);
    }
  }
}

static void widen()
{
  build(300);
  screen_panel_handle_widen_ios(screen);
  CHECK(width() == 520 && view->v1->vec.x == 520);
  screen_panel_handle_widen_ios(screen);
  CHECK(width() == 520);
}

int main(int /*argc*/, char **argv)
{
  U.scale_factor = 2.0f * toolbar_ios::SCREEN_POINTS;
  U.border_width = 2;
  U.pixelsize = 1.0f;
  win = MEM_new<wmWindow>("window");
  win->runtime = MEM_new<bke::WindowRuntime>("runtime");
  screen_panel_handle_operatortypes_ios();
  const std::string name = argv[1];
  if (name == "drag") { drag(); }
  if (name == "zones") { zones(); }
  if (name == "double") { double_press(); }
  if (name == "borders") { borders(); }
  if (name == "widen") { widen(); }
  if (failures) {
    return 1;
  }
  printf("PASS: %s\n", name.c_str());
  return 0;
}
