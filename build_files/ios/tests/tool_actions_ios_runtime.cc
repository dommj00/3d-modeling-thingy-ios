/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* Runs `view3d_tool_actions_ios.cc` with touches in a queue as in `wm_event_do_handlers`, see
 * `test_tool_actions_ios_runtime.py`. */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "BKE_context.hh"
#include "BKE_screen.hh"
#include "BKE_view_target_ios.hh"
#include "BKE_wm_runtime.hh"
#include "BLI_listbase.hh"
#include "BLI_math_vector_c.hh"
#include "BLI_rect.hh"
#include "DNA_screen_types.h"
#include "DNA_userdef_types.h"
#include "DNA_windowmanager_types.h"
#include "ED_screen.hh"
#include "ED_undo.hh"
#include "RNA_access.hh"
#include "RNA_define.hh"
#include "UI_interface_c.hh"
#include "WM_api.hh"
#include "WM_types.hh"
#include "wm_event_system.hh"
#include "wm_event_types.hh"

#include "view3d_tool_actions_ios.hh"

using namespace blender;

static std::string current;
#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: %s line %d: %s\n", current.c_str(), __LINE__, #expr); \
      exit(1); \
    } \
  } while (0)

extern "C" void test_missing(const char *name)
{
  printf("FAIL: %s needs %s\n", current.c_str(), name);
  exit(1);
}
void _BLI_assert_print_pos(const char *file, int line, const char *, const char *id)
{
  printf("FAIL: %s: assert %s:%d: %s\n", current.c_str(), file, line, id);
  exit(1);
}
void _BLI_assert_print_backtrace() {}
void _BLI_assert_abort()
{
  exit(1);
}

static wmWindowManager g_wm = {};
static wmWindow g_win[2] = {};
static bScreen g_screen[2] = {};
static wmWindow *ctx_win;
static ScrArea *ctx_area;
static ARegion *ctx_region;
static eContextObjectMode g_mode;
static std::map<std::string, wmOperatorType *> types;
/** Everything that was called, and every event that nothing held back. */
static std::vector<std::string> calls, passed;
static int draw_callbacks = 0;
static bool duplicate_works = true;

namespace blender {
UserDef U = {};
wmWindowManager *CTX_wm_manager(const bContext *) { return &g_wm; }
wmWindow *CTX_wm_window(const bContext *) { return ctx_win; }
bScreen *CTX_wm_screen(const bContext *) { return &g_screen[ctx_win - g_win]; }
ScrArea *CTX_wm_area(const bContext *) { return ctx_area; }
ARegion *CTX_wm_region(const bContext *) { return ctx_region; }
ARegion *CTX_wm_region_popup(const bContext *) { return nullptr; }
void CTX_wm_area_set(bContext *, ScrArea *area) { ctx_area = area; ctx_region = nullptr; }
void CTX_wm_region_set(bContext *, ARegion *region) { ctx_region = region; }
eContextObjectMode CTX_data_mode_enum(const bContext *) { return g_mode; }
bScreen *WM_window_get_active_screen(const wmWindow *win) { return &g_screen[win - g_win]; }
ARegionType *BKE_regiontype_from_id(const SpaceType *, int) { return nullptr; }
void *ED_region_draw_cb_activate(ARegionType *, void (*)(const bContext *, ARegion *, void *), void *, int)
{
  draw_callbacks++;
  return &draw_callbacks;
}
bool ED_region_draw_cb_exit(ARegionType *, void *)
{
  draw_callbacks--;
  return true;
}
void ED_area_tag_redraw(ScrArea *) {}
ARegion *ED_area_find_region_xy_visual(const ScrArea *area, int, const int xy[2])
{
  /* The toolbar is over the view. */
  for (const ARegion &region : area->regionbase) {
    if (region.regiontype != RGN_TYPE_HEADER && BLI_rcti_isect_pt(&region.winrct, xy[0], xy[1])) {
      return const_cast<ARegion *>(&region);
    }
  }
  return nullptr;
}
int WM_event_drag_threshold(const wmEvent *) { return 10; }
void WM_operatortype_append(void (*opfunc)(wmOperatorType *))
{
  wmOperatorType *ot = new wmOperatorType();
  opfunc(ot);
  types[ot->idname] = ot;
}
wmOperatorType *WM_operatortype_find(const char *name, bool)
{
  const std::string idname = name;
  wmOperatorType *&ot = types[idname];
  if (!ot) {
    ot = new wmOperatorType();
    ot->idname = strdup(name);
    ot->flag = idname == "MESH_OT_duplicate" ? 0 : OPTYPE_UNDO;
  }
  return ot;
}
PointerRNA WM_operator_properties_create_ptr(wmOperatorType *) { return {}; }
void WM_operator_properties_free(PointerRNA *) {}
void RNA_boolean_set(PointerRNA *, const char *name, bool value)
{
  calls.push_back(std::string(name) + (value ? "=1" : "=0"));
}
wmOperatorStatus WM_operator_name_call_ptr(
    bContext *, wmOperatorType *ot, wm::OpCallContext, PointerRNA *, const wmEvent *event)
{
  if (event) {
    CHECK(ctx_region && ctx_region->regiontype == RGN_TYPE_WINDOW);
    CHECK(event->type == LEFTMOUSE && event->val == KM_PRESS);
    CHECK(event->mval[0] == event->xy[0] - ctx_region->winrct.xmin);
    calls.push_back(std::string(ot->idname) + " from " + std::to_string(event->xy[0]));
    return OPERATOR_RUNNING_MODAL;
  }
  calls.push_back(ot->idname);
  return duplicate_works ? OPERATOR_FINISHED : OPERATOR_CANCELLED;
}
void ED_undo_push(bContext *, const char *name, UndoEncodeHints)
{
  calls.push_back(std::string("undo step ") + name);
}
PropertyRNA *RNA_def_enum(StructOrFunctionRNA *,
                          const char *,
                          const EnumPropertyItem *,
                          int,
                          const char *,
                          const char *)
{
  return nullptr;
}
#include "wm_parts.inc"
}  // namespace blender

static bContext *C = nullptr;

static ScrArea *area_add(bScreen &screen, const int type, const rcti &rect)
{
  static uint64_t id = 1;
  ScrArea *area = new ScrArea();
  area->spacetype = type;
  area->totrct = rect;
  const auto region_add = [&](const eRegion_Type region_type, const rcti &region_rect) {
    ARegion *region = new ARegion();
    region->regiontype = region_type;
    region->winrct = region_rect;
    region->runtime = new bke::ARegionRuntime();
    region->runtime->id_ios = id++;
    BLI_addtail(&area->regionbase, region);
  };
  region_add(RGN_TYPE_HEADER, {});
  region_add(RGN_TYPE_TOOLS, {rect.xmin + 8, rect.xmin + 80, rect.ymax - 300, rect.ymax - 8});
  region_add(RGN_TYPE_WINDOW, rect);
  BLI_addtail(&screen.areabase, area);
  return area;
}

/** What `wm_event_do_handlers` does with events and handlers in the list of the window. */
static void run_events(wmWindow &win)
{
  while (wmEvent *event = win.runtime->event_queue.first()) {
    ctx_win = &win;
    bool is_held = false;
    wmEventHandler *next;
    for (wmEventHandler *base = win.runtime->modalhandlers.first(); base && !is_held; base = next) {
      next = base->next;
      auto *handler = reinterpret_cast<wmEventHandler_UI *>(base);
      if (!(base->flag & WM_HANDLER_DO_FREE)) {
        ctx_area = handler->context.area;
        is_held = handler->handle_fn(C, event, handler->user_data) == WM_UI_HANDLER_BREAK;
      }
      if (base->flag & WM_HANDLER_DO_FREE) {
        BLI_remlink(&win.runtime->modalhandlers, base);
        MEM_delete(handler);
      }
    }
    if (!is_held) {
      passed.push_back(std::to_string(event->type) + ":" + std::to_string(event->val) + "@" +
                       std::to_string(event->xy[0]));
    }
    CHECK(win.runtime->event_queue.first() == event);
    BLI_remlink(&win.runtime->event_queue, event);
    MEM_delete(event);
  }
}
static void add(wmWindow &win, const wmEventType type, const short val, const int x, const int y)
{
  wmEvent event = {};
  event.type = type;
  event.val = val;
  event.xy[0] = x;
  event.xy[1] = y;
  WM_event_add(&win, &event);
}
static std::string text(const wmEventType type, const short val, const int x)
{
  return std::to_string(type) + ":" + std::to_string(val) + "@" + std::to_string(x);
}

static ScrArea *view, *props, *other_view;

static void begin(const char *name, const eContextObjectMode mode = CTX_MODE_OBJECT)
{
  current = name;
  /* The next event removes what is left of the last case. */
  for (wmWindow &win : g_win) {
    add(win, EVT_ESCKEY, KM_PRESS, 1, 1);
    run_events(win);
    CHECK(win.runtime->modalhandlers.first() == nullptr);
  }
  CHECK(draw_callbacks == 0);
  g_mode = mode;
  g_wm.file_saved = 1;
  calls.clear();
  passed.clear();
  ctx_win = &g_win[0];
  ctx_area = view;
  ctx_region = view->regionbase.last();
  wmOperator op = {};
  op.type = types.at("VIEW3D_OT_ios_tool_duplicate");
  CHECK(op.type->exec(C, &op) == OPERATOR_FINISHED);
  CHECK(ctx_area == view && ctx_region == view->regionbase.last());
  CHECK(draw_callbacks == 1);
  g_wm.file_saved = 0;
  /* The finger leaves the button, then the pointer moves. */
  add(g_win[0], LEFTMOUSE, KM_RELEASE, 40, 900);
  add(g_win[0], MOUSEMOVE, KM_NOTHING, 41, 900);
  run_events(g_win[0]);
  CHECK(passed.size() == 2 && draw_callbacks == 1);
  passed.clear();
}
using Strings = std::vector<std::string>;

int main()
{
  U.scale_factor = 1.0f;
  U.pixelsize = 1.0f;
  for (wmWindow &win : g_win) {
    win.runtime = new bke::WindowRuntime();
    BLI_addtail(&g_wm.windows, &win);
  }
  view = area_add(g_screen[0], SPACE_VIEW3D, {0, 599, 0, 999});
  props = area_add(g_screen[0], SPACE_PROPERTIES, {600, 999, 0, 999});
  other_view = area_add(g_screen[1], SPACE_VIEW3D, {0, 999, 0, 999});
  view3d_tool_actions_operatortypes_ios();
  wmWindow &win = g_win[0];

  begin("a drag moves the copy");
  CHECK(calls == Strings{"OBJECT_OT_duplicate"});
  add(win, MOUSEPAN, KM_NOTHING, 300, 300);
  add(win, MOUSEZOOM, KM_NOTHING, 300, 300);
  add(win, LEFTMOUSE, KM_PRESS, 300, 300);
  add(win, MOUSEMOVE, KM_NOTHING, 304, 300);
  add(win, MOUSEMOVE, KM_NOTHING, 330, 300);
  add(win, MOUSEMOVE, KM_NOTHING, 350, 300);
  add(win, LEFTMOUSE, KM_RELEASE, 350, 300);
  run_events(win);
  CHECK(calls == (Strings{"OBJECT_OT_duplicate", "release_confirm=1", "use_proportional_edit=0",
                          "mirror=0", "TRANSFORM_OT_translate from 300"}));
  /* The press belongs to the move. Then the finger's place comes again, in the right order. */
  CHECK(passed == (Strings{text(MOUSEPAN, KM_NOTHING, 300), text(MOUSEZOOM, KM_NOTHING, 300),
                           text(MOUSEMOVE, KM_NOTHING, 330), text(MOUSEMOVE, KM_NOTHING, 350),
                           text(LEFTMOUSE, KM_RELEASE, 350)}));
  CHECK(draw_callbacks == 0);

  begin("a tap in the view is not lost");
  add(win, LEFTMOUSE, KM_PRESS, 300, 300);
  add(win, LEFTMOUSE, KM_RELEASE, 302, 300);
  add(win, MOUSEMOVE, KM_NOTHING, 303, 300);
  run_events(win);
  CHECK(passed == (Strings{text(LEFTMOUSE, KM_PRESS, 300), text(LEFTMOUSE, KM_RELEASE, 302),
                           text(MOUSEMOVE, KM_NOTHING, 303)}));
  CHECK(calls == Strings{"OBJECT_OT_duplicate"} && draw_callbacks == 0);

  for (const auto &[name, x, y] : {std::tuple{"on the toolbar", 40, 900}, {"in another editor", 700, 300}}) {
    begin(name);
    add(win, LEFTMOUSE, KM_PRESS, x, y);
    add(win, MOUSEMOVE, KM_NOTHING, x + 90, y);
    run_events(win);
    CHECK(passed == (Strings{text(LEFTMOUSE, KM_PRESS, x), text(MOUSEMOVE, KM_NOTHING, x + 90)}));
    CHECK(calls.size() == 1 && draw_callbacks == 0);
  }

  begin("in another window");
  add(g_win[1], MOUSEMOVE, KM_NOTHING, 300, 300);
  run_events(g_win[1]);
  CHECK(draw_callbacks == 1);
  add(g_win[1], LEFTMOUSE, KM_PRESS, 300, 300);
  run_events(g_win[1]);
  CHECK(passed.size() == 2 && draw_callbacks == 0);

  begin("undo");
  add(win, EVT_ZKEY, KM_PRESS, 300, 300);
  run_events(win);
  CHECK(passed == Strings{text(EVT_ZKEY, KM_PRESS, 300)} && draw_callbacks == 0);

  begin("saved");
  g_wm.file_saved = 1;
  add(win, MOUSEMOVE, KM_NOTHING, 300, 300);
  add(win, LEFTMOUSE, KM_PRESS, 300, 300);
  add(win, MOUSEMOVE, KM_NOTHING, 400, 300);
  run_events(win);
  CHECK(passed.size() == 3 && calls.size() == 1 && draw_callbacks == 0);

  begin("another mode");
  g_mode = CTX_MODE_SCULPT;
  add(win, LEFTMOUSE, KM_PRESS, 300, 300);
  add(win, MOUSEMOVE, KM_NOTHING, 400, 300);
  run_events(win);
  CHECK(passed.size() == 2 && calls.size() == 1 && draw_callbacks == 0);

  begin("the viewport is closed");
  BLI_remlink(&g_screen[0].areabase, view);
  add(win, LEFTMOUSE, KM_PRESS, 300, 300);
  run_events(win);
  CHECK(passed.size() == 1 && draw_callbacks == 0);
  BLI_addtail(&g_screen[0].areabase, view);

  /* Twice without an event in between. */
  begin("twice");
  ctx_win = &win;
  ctx_area = view;
  ctx_region = view->regionbase.last();
  wmOperator op = {};
  op.type = types.at("VIEW3D_OT_ios_tool_duplicate");
  op.type->exec(C, &op);
  CHECK(draw_callbacks == 1);
  add(win, LEFTMOUSE, KM_PRESS, 300, 300);
  add(win, MOUSEMOVE, KM_NOTHING, 330, 300);
  run_events(win);
  CHECK(std::count(calls.begin(), calls.end(), "TRANSFORM_OT_translate from 300") == 1);
  CHECK(draw_callbacks == 0);

  begin("a mesh has its own undo step", CTX_MODE_EDIT_MESH);
  CHECK(calls == (Strings{"MESH_OT_duplicate", "undo step Duplicate"}));

  /* A window is closed or a file is opened: the handlers are freed with this. */
  begin("closing");
  auto *handler = reinterpret_cast<wmEventHandler_UI *>(win.runtime->modalhandlers.first());
  handler->remove_fn(C, handler->user_data);
  CHECK(draw_callbacks == 0);

  begin("nothing was copied");
  add(win, EVT_ESCKEY, KM_PRESS, 1, 1);
  run_events(win);
  duplicate_works = false;
  ctx_area = view;
  CHECK(op.type->exec(C, &op) == OPERATOR_CANCELLED && draw_callbacks == 0);

  printf("PASS\n");
  return 0;
}
