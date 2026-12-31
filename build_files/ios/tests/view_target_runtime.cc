/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* The real rules for which 3D viewport the icon bar works on, and the real function that does what
 * was chosen in a menu, on real screens. See `test_view_target_runtime.py`. */

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include "interface_intern.hh"

#include "BLI_listbase.hh"
#include "BLI_string.hh"

#include "BKE_blender_undo.hh"
#include "BKE_view_target_ios.hh"

#include "DNA_workspace_types.h"

#include "ED_undo.hh"

#include "RNA_access.hh"

#include "UI_interface.hh"

#include "WM_api.hh"

static std::string test_name;

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: %s line %d: %s\n", test_name.c_str(), __LINE__, #expr); \
      exit(1); \
    } \
  } while (0)

void _BLI_assert_print_pos(const char *file, int line, const char * /*function*/, const char *id)
{
  printf("FAIL: %s: assert %s:%d: %s\n", test_name.c_str(), file, line, id);
  exit(1);
}
void _BLI_assert_print_backtrace() {}
void _BLI_assert_abort() {}
void _BLI_assert_unreachable_print(const char * /*file*/, int /*line*/, const char * /*function*/)
{
  exit(1);
}

namespace blender {

/* -------------------------------------------------------------------- */
/* What the rules need from the rest of the program. */

struct bContext {
  wmWindowManager *wm;
  wmWindow *window;
  ScrArea *area;
  ARegion *region, *popup;
};

wmWindowManager *CTX_wm_manager(const bContext *C)
{
  return C->wm;
}
wmWindow *CTX_wm_window(const bContext *C)
{
  return C->window;
}
bScreen *BKE_workspace_active_screen_get(const WorkSpaceInstanceHook *hook)
{
  return reinterpret_cast<bScreen *>(hook->act_layout);
}
bScreen *CTX_wm_screen(const bContext *C)
{
  return C->window ? BKE_workspace_active_screen_get(C->window->workspace_hook) : nullptr;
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
void CTX_store_set(bContext * /*C*/, const bContextStore * /*store*/) {}

/* Every step of an action writes down where it ran. */
struct Ran {
  std::string step;
  ScrArea *area;
  ARegion *region;
};
static std::vector<Ran> ran;
static std::function<void(bContext &)> during_operator;

static void record(const bContext *C, const char *step)
{
  ran.push_back({step, C->area, C->region});
}

void WM_operator_name_call_ptr_with_depends_on_cursor(bContext *C,
                                                      wmOperatorType * /*ot*/,
                                                      wm::OpCallContext /*opcontext*/,
                                                      PointerRNA * /*properties*/,
                                                      const wmEvent * /*event*/,
                                                      StringRef /*drawstr*/)
{
  record(C, "operator");
  if (during_operator) {
    during_operator(*C);
  }
}
void WM_operator_properties_free(PointerRNA * /*ptr*/) {}
void WM_operator_stack_clear(wmWindowManager * /*wm*/) {}
void RNA_property_update(bContext *C, PointerRNA * /*ptr*/, PropertyRNA * /*prop*/)
{
  record(C, "update");
}
void ED_undo_push(bContext *C, const char * /*str*/, UndoEncodeHints /*hints*/)
{
  record(C, "undo");
}
void ED_undo_grouped_push(bContext *C, const char * /*str*/, UndoEncodeHints /*hints*/)
{
  record(C, "undo");
}

namespace ui {

struct BlockInteraction_Handle {
  int user_count;
};
static void popup_check(bContext *C, wmOperator * /*op*/)
{
  record(C, "check");
}
static void block_interaction_update(bContext * /*C*/,
                                     BlockInteraction_CallbackData * /*callbacks*/,
                                     BlockInteraction_Handle * /*interaction*/)
{
}
static void block_interaction_end(bContext * /*C*/,
                                  BlockInteraction_CallbackData * /*callbacks*/,
                                  BlockInteraction_Handle * /*interaction*/)
{
}

/* Cut out of `interface_handlers.cc` by the test. */
#include "afterfunc_struct.inc"
static ListBaseT<AfterFunc> UIAfterFuncs = {nullptr, nullptr};
static void afterfunc_update_preferences_dirty(AfterFunc * /*after*/) {}
/* Has a test of its own, for the position. */
StartInViewIOS::StartInViewIOS(bContext *C, const ViewTargetIOS & /*target*/) : C_(C)
{
  (void)C_;
  (void)xy_before_;
  (void)window_id_;
}
StartInViewIOS::~StartInViewIOS() {}
#include "afterfunc_apply.inc"

}  // namespace ui

/* -------------------------------------------------------------------- */
/* Screens. */

using namespace view_target_ios;

static ARegion *add_region(ScrArea *area, const eRegion_Type type)
{
  ARegion *region = MEM_new<ARegion>(__func__);
  region->runtime = MEM_new<bke::ARegionRuntime>(__func__);
  region->regiontype = type;
  BLI_addtail(&area->regionbase, region);
  return region;
}

static void free_region(ScrArea *area, ARegion *region)
{
  BLI_remlink(&area->regionbase, region);
  MEM_delete(region->runtime);
  MEM_delete(region);
}

static ScrArea *add_area(ListBaseT<ScrArea> *areas, const eSpace_Type type, const int xmin, const int xmax)
{
  ScrArea *area = MEM_new<ScrArea>(__func__);
  area->spacetype = type;
  area->region_active_win = -1;
  area->v1 = MEM_new<ScrVert>(__func__);
  area->v3 = MEM_new<ScrVert>(__func__);
  area->v1->vec.x = xmin;
  area->v3->vec.x = xmax;
  area->v3->vec.y = 1000;
  add_region(area, RGN_TYPE_HEADER);
  add_region(area, RGN_TYPE_TOOLS);
  add_region(area, RGN_TYPE_WINDOW);
  BLI_addtail(areas, area);
  return area;
}

static void free_area(ListBaseT<ScrArea> *areas, ScrArea *area)
{
  while (ARegion *region = area->regionbase.first()) {
    free_region(area, region);
  }
  BLI_remlink(areas, area);
  MEM_delete(area->v1);
  MEM_delete(area->v3);
  MEM_delete(area);
}

static ARegion *view_of(const ScrArea *area)
{
  for (ARegion &region : area->regionbase) {
    if (region.regiontype == RGN_TYPE_WINDOW) {
      return &region;
    }
  }
  return nullptr;
}

static void quad_view(ScrArea *area)
{
  for (int i = 0; i < 3; i++) {
    add_region(area, RGN_TYPE_WINDOW);
  }
}

/** A window with a bar at the top. */
struct Window {
  wmWindow *window;
  bScreen *screen;
  ScrArea *bar;

  Window(wmWindowManager *wm, const int id)
  {
    window = MEM_new<wmWindow>(__func__);
    window->winid = id;
    window->workspace_hook = MEM_new<WorkSpaceInstanceHook>(__func__);
    screen = MEM_new<bScreen>(__func__);
    show(screen);
    bar = add_area(&window->global_areas.areabase, SPACE_TOPBAR, 0, 1000);
    BLI_addtail(&wm->windows, window);
  }
  void show(bScreen *screen)
  {
    window->workspace_hook->act_layout = reinterpret_cast<WorkSpaceLayout *>(screen);
  }
};

struct Program {
  wmWindowManager *wm = MEM_new<wmWindowManager>("wm");
  Window one = Window(wm, 1);
  bContext C = {};

  Program()
  {
    touched_targets() = {};
    ran.clear();
    during_operator = {};
    C.wm = wm;
    in_bar(one);
  }
  void in_bar(Window &window)
  {
    C.window = window.window;
    C.area = window.bar;
    C.region = window.bar->regionbase.first();
  }
};

/** A row of a menu, with every kind of step. The menu was opened for `target`. */
static void choose(const Target &target)
{
  ui::AfterFunc *after = MEM_new<ui::AfterFunc>(__func__);
  after->target_ios = target;
  after->popup_op = reinterpret_cast<wmOperator *>(1);
  after->optype = reinterpret_cast<wmOperatorType *>(1);
  static StructRNA *type = reinterpret_cast<StructRNA *>(1);
  after->rnapoin.type = type;
  after->rnapoin.data = type;
  after->func = [](bContext *C, void *, void *) { record(C, "func"); };
  after->apply_func = [](bContext &C) { record(&C, "apply"); };
  after->funcN = [](bContext *C, void *, void *) { record(C, "funcN"); };
  after->handle_func = [](bContext *C, void *, int) { record(C, "handle"); };
  after->rename_func = [](bContext &C, StringRefNull) { record(&C, "rename"); };
  after->rename_orig = MEM_new<char>(__func__, '\0');
  BLI_addtail(&ui::UIAfterFuncs, after);
}

static bool all_ran_in(const ScrArea *area, const ARegion *region, const size_t steps = 8)
{
  bool result = ran.size() == steps;
  for (const Ran &step : ran) {
    result &= step.area == area && step.region == region;
  }
  return result;
}

/* -------------------------------------------------------------------- */
/* Cases. */

static void case_two_views()
{
  Program p;
  ScrArea *small = add_area(&p.one.screen->areabase, SPACE_VIEW3D, 0, 300);
  ScrArea *large = add_area(&p.one.screen->areabase, SPACE_VIEW3D, 300, 1000);
  ScrArea *other = add_area(&p.one.screen->areabase, SPACE_OUTLINER, 1000, 5000);
  CHECK(viewports_num(*p.one.screen) == 2);
  /* The largest, until one is touched. Other editors don't matter. */
  CHECK(find(p.one.screen, current(p.one.screen)).area == large);
  CHECK(!touch(p.one.screen, *other, view_of(other)));
  CHECK(find(p.one.screen, current(p.one.screen)).area == large);
  CHECK(touch(p.one.screen, *small, view_of(small)));
  CHECK(!touch(p.one.screen, *small, view_of(small)));
  CHECK(find(p.one.screen, current(p.one.screen)).area == small);
  /* Its toolbar counts as well. */
  CHECK(touch(p.one.screen, *large, large->regionbase.first()));
  CHECK(find(p.one.screen, current(p.one.screen)).region == view_of(large));
  touch(p.one.screen, *small, view_of(small));

  choose(current(p.one.screen));
  /* Another one is touched while the menu is open: the menu keeps the one it was opened for. */
  touch(p.one.screen, *large, view_of(large));
  ui::apply_but_funcs_after(&p.C);
  CHECK(all_ran_in(small, view_of(small)));
  CHECK(p.C.area == p.one.bar && p.C.region == p.one.bar->regionbase.first());
  CHECK(!running_target());
}

static void case_closed_while_open()
{
  Program p;
  ScrArea *first = add_area(&p.one.screen->areabase, SPACE_VIEW3D, 0, 300);
  add_area(&p.one.screen->areabase, SPACE_VIEW3D, 300, 1000);
  touch(p.one.screen, *first, view_of(first));
  const Target target = current(p.one.screen);
  choose(target);
  free_area(&p.one.screen->areabase, first);
  /* New viewports, that may get the memory of the old one. */
  for (int i = 0; i < 50; i++) {
    add_area(&p.one.screen->areabase, SPACE_VIEW3D, 0, 300);
  }
  ui::apply_but_funcs_after(&p.C);
  CHECK(ran.empty());
  CHECK(p.C.area == p.one.bar);
  CHECK(!find(p.one.screen, target));

  /* Changed into another editor, with the same memory. */
  ScrArea *second = add_area(&p.one.screen->areabase, SPACE_VIEW3D, 0, 5000);
  touch(p.one.screen, *second, view_of(second));
  choose(current(p.one.screen));
  second->spacetype = SPACE_IMAGE;
  ui::apply_but_funcs_after(&p.C);
  CHECK(ran.empty());
}

static void case_closed_by_action()
{
  Program p;
  ScrArea *view = add_area(&p.one.screen->areabase, SPACE_VIEW3D, 0, 900);
  add_area(&p.one.screen->areabase, SPACE_VIEW3D, 900, 1000);
  choose(current(p.one.screen));
  during_operator = [&](bContext &C) {
    free_area(&p.one.screen->areabase, view);
    C.area = nullptr;
    C.region = nullptr;
  };
  ui::apply_but_funcs_after(&p.C);
  CHECK(ran.size() == 2 && ran[0].step == "check" && ran[1].step == "operator");
  CHECK(p.C.area == p.one.bar);
}

static void case_screen_changed()
{
  Program p;
  ScrArea *view = add_area(&p.one.screen->areabase, SPACE_VIEW3D, 0, 1000);
  bScreen *other = MEM_new<bScreen>(__func__);
  add_area(&other->areabase, SPACE_VIEW3D, 0, 1000);
  choose(current(p.one.screen));
  during_operator = [&](bContext & /*C*/) { p.one.show(other); };
  ui::apply_but_funcs_after(&p.C);
  CHECK(all_ran_in(view, view_of(view), 2));
  /* The bar belongs to the window, and is still there. */
  CHECK(p.C.area == p.one.bar);

  /* Before: nothing happens. Afterwards the other screen has its own. */
  ran.clear();
  p.one.show(p.one.screen);
  choose(current(p.one.screen));
  p.one.show(other);
  ui::apply_but_funcs_after(&p.C);
  CHECK(ran.empty());
  CHECK(find(other, current(other)).area == other->areabase.first());

  /* Maximized: Blender moves the viewport to a new screen, it is still the same one. */
  p.one.show(p.one.screen);
  choose(current(p.one.screen));
  bScreen *maximized = MEM_new<bScreen>(__func__);
  ScrArea *large = add_area(&maximized->areabase, SPACE_VIEW3D, 0, 1000);
  ARegion *region = view_of(view);
  during_operator = [&](bContext & /*C*/) {
    std::swap(large->regionbase, view->regionbase);
    p.one.show(maximized);
  };
  ui::apply_but_funcs_after(&p.C);
  CHECK(ran.size() == 8 && ran.back().area == large && ran.back().region == region);
}

static void case_file_loaded()
{
  Program p;
  add_area(&p.one.screen->areabase, SPACE_VIEW3D, 0, 1000);
  choose(current(p.one.screen));
  during_operator = [&](bContext &C) {
    /* Everything is replaced, some of it in the same memory. */
    free_area(&p.one.window->global_areas.areabase, p.one.bar);
    free_area(&p.one.screen->areabase, p.one.screen->areabase.first());
    BLI_remlink(&p.wm->windows, p.one.window);
    MEM_delete(p.one.window->workspace_hook);
    MEM_delete(p.one.window);
    MEM_delete(p.one.screen);
    MEM_delete(p.wm);
    p.wm = MEM_new<wmWindowManager>(__func__);
    p.one = Window(p.wm, 1);
    add_area(&p.one.screen->areabase, SPACE_VIEW3D, 0, 1000);
    C.wm = p.wm;
    C.window = p.one.window;
    C.area = nullptr;
    C.region = nullptr;
  };
  ui::apply_but_funcs_after(&p.C);
  CHECK(ran.size() == 2);
  CHECK(p.C.area == nullptr && p.C.region == nullptr && p.C.window == p.one.window);

  /* While reading a file there may be no window at all. */
  ran.clear();
  p.in_bar(p.one);
  choose(current(p.one.screen));
  during_operator = [&](bContext &C) { C = {p.wm, nullptr, nullptr, nullptr, nullptr}; };
  ui::apply_but_funcs_after(&p.C);
  CHECK(ran.size() == 2 && p.C.area == p.one.bar);
}

static void case_quad_view()
{
  Program p;
  ScrArea *area = add_area(&p.one.screen->areabase, SPACE_VIEW3D, 0, 1000);
  add_area(&p.one.screen->areabase, SPACE_VIEW3D, 0, 900);
  quad_view(area);
  ARegion *last = area->regionbase.last();
  CHECK(touch(p.one.screen, *area, last));
  /* The toolbar is of all four. */
  CHECK(!touch(p.one.screen, *area, area->regionbase.first()));
  choose(current(p.one.screen));
  ui::apply_but_funcs_after(&p.C);
  CHECK(all_ran_in(area, last));

  /* Turned off while the menu is open: not in one of the views that are left. */
  ran.clear();
  choose(current(p.one.screen));
  free_region(area, last);
  ui::apply_but_funcs_after(&p.C);
  CHECK(ran.empty());
  /* But the bar stays on this viewport. */
  CHECK(find(p.one.screen, current(p.one.screen)).area == area);
  CHECK(find(p.one.screen, current(p.one.screen)).region == view_of(area));
}

static void case_two_windows()
{
  Program p;
  Window two(p.wm, 2);
  ScrArea *view_one = add_area(&p.one.screen->areabase, SPACE_VIEW3D, 0, 1000);
  ScrArea *view_two = add_area(&two.screen->areabase, SPACE_VIEW3D, 0, 1000);
  touch(p.one.screen, *view_one, view_of(view_one));
  touch(two.screen, *view_two, view_of(view_two));
  CHECK(find(p.one.screen, current(p.one.screen)).area == view_one);
  CHECK(find(two.screen, current(two.screen)).area == view_two);

  choose(current(p.one.screen));
  /* The action makes the other window active. */
  during_operator = [&](bContext &C) { CTX_wm_window_set(&C, two.window); };
  ui::apply_but_funcs_after(&p.C);
  CHECK(all_ran_in(view_one, view_of(view_one), 2));
  CHECK(p.C.window == p.one.window && p.C.area == p.one.bar);

  /* The action closes its own window. */
  ran.clear();
  p.in_bar(two);
  choose(current(two.screen));
  during_operator = [&](bContext &C) {
    BLI_remlink(&p.wm->windows, two.window);
    C = {p.wm, p.one.window, nullptr, nullptr, nullptr};
  };
  ui::apply_but_funcs_after(&p.C);
  CHECK(all_ran_in(view_two, view_of(view_two), 2));
  CHECK(p.C.window == p.one.window && p.C.area == nullptr);
}

static void case_nested()
{
  /* An action opens a dialog: the dialog gets the same viewport. */
  Program p;
  ScrArea *view = add_area(&p.one.screen->areabase, SPACE_VIEW3D, 0, 1000);
  const Target target = current(p.one.screen);
  choose(target);
  during_operator = [&](bContext & /*C*/) { CHECK(running_target() == target); };
  ui::apply_but_funcs_after(&p.C);
  CHECK(all_ran_in(view, view_of(view)));
  CHECK(!running_target());

  /* Undo is kept if the viewport is gone, since the setting was changed. */
  ran.clear();
  ui::AfterFunc *after = MEM_new<ui::AfterFunc>(__func__);
  after->target_ios = {12345, 12345};
  after->undostr[0] = 'C';
  BLI_addtail(&ui::UIAfterFuncs, after);
  ui::apply_but_funcs_after(&p.C);
  CHECK(all_ran_in(nullptr, nullptr, 1));
}

static void case_without_target()
{
  /* All other menus and buttons are as before, also if the action goes elsewhere. */
  Program p;
  ScrArea *view = add_area(&p.one.screen->areabase, SPACE_VIEW3D, 0, 1000);
  choose({});
  during_operator = [&](bContext &C) {
    C.area = view;
    C.region = view_of(view);
  };
  ui::apply_but_funcs_after(&p.C);
  CHECK(ran.size() == 8 && ran[1].area == p.one.bar && ran[2].area == view);
  CHECK(p.C.area == view);
}

static void case_start()
{
  ARegion region = {};
  region.winrct = {100, 900, 50, 700};
  int above[2] = {2000, 1500}, inside[2] = {300, 400}, below[2] = {-10, -10};
  clamp_to_view(region, 16, above);
  clamp_to_view(region, 16, inside);
  clamp_to_view(region, 16, below);
  CHECK(above[0] == 884 && above[1] == 684);
  CHECK(inside[0] == 300 && inside[1] == 400);
  CHECK(below[0] == 116 && below[1] == 66);
  region.winrct = {100, 110, 50, 50};
  clamp_to_view(region, 16, above);
  CHECK(above[0] == 105 && above[1] == 50);
}

}  // namespace blender

int main(int /*argc*/, char **argv)
{
  using namespace blender;
  test_name = argv[1];
  const std::pair<const char *, void (*)()> cases[] = {
      {"two_views", case_two_views},
      {"closed_while_open", case_closed_while_open},
      {"closed_by_action", case_closed_by_action},
      {"screen_changed", case_screen_changed},
      {"file_loaded", case_file_loaded},
      {"quad_view", case_quad_view},
      {"two_windows", case_two_windows},
      {"nested", case_nested},
      {"without_target", case_without_target},
      {"start", case_start},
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
