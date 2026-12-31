/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* Uses Blender's own code for splitting, joining, closing, moving and placing editors while the
 * iPad's Character Mode is on. See `test_character_mode_runtime.py`. */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "BKE_character_mode_ios.hh"
#include "BKE_context.hh"
#include "BKE_global.hh"
#include "BKE_layers_panel_ios.hh"
#include "BKE_screen.hh"
#include "BKE_wm_runtime.hh"
#include "BLI_math_base_c.hh"
#include "BLI_rand.hh"
#include "DNA_userdef_types.h"
#include "DNA_windowmanager_types.h"
#include "ED_screen.hh"
#include "WM_api.hh"
#include "WM_types.hh"

#include "screen_character_mode_ios.hh"
#include "screen_intern.hh"
#include "screen_panel_handle_ios.hh"

using namespace blender;
using namespace blender::character_mode_ios;

static std::string current;

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: %s line %d: %s\n", current.c_str(), __LINE__, #expr); \
      dump(); \
      exit(1); \
    } \
  } while (0)

extern "C" void test_missing(const char *name)
{
  printf("FAIL: %s needs %s\n", current.c_str(), name);
  exit(1);
}
void _BLI_assert_print_pos(const char *file, int line, const char * /*function*/, const char *id)
{
  printf("FAIL: %s: assert %s:%d: %s\n", current.c_str(), file, line, id);
  exit(1);
}
void _BLI_assert_print_backtrace() {}
void _BLI_assert_abort()
{
  exit(1);
}

/* -------------------------------------------------------------------- */
/* What the layout code needs from the rest of Blender. */

static bool mode_on = false;
static bScreen *g_screen = nullptr;
static rcti g_window = {0, 1640, 0, 2360};
static rcti g_screen_rect = {0, 1640, 0, 2250};
static wmWindow g_win = {};
static ScrArea *ctx_area = nullptr;
static ARegion *ctx_region = nullptr;

static void dump()
{
  for (const ScrArea &area : g_screen->areabase) {
    printf("  type %d corners %d %d %d %d shown %d %d %d %d %s\n",
           area.spacetype, area.v1->vec.x, area.v3->vec.x, area.v1->vec.y, area.v3->vec.y,
           area.totrct.xmin, area.totrct.xmax, area.totrct.ymin, area.totrct.ymax,
           timeline_get(area) ? "timeline" : "");
  }
}

namespace blender {
UserDef U = {};
Global G = {};
bool BKE_character_mode_enabled_ios()
{
  return mode_on;
}
void BKE_character_mode_set_enabled_ios(const bool enabled)
{
  mode_on = enabled;
}
bScreen *WM_window_get_active_screen(const wmWindow * /*win*/)
{
  return g_screen;
}
void WM_window_rect_calc(const wmWindow * /*win*/, rcti *r_rect)
{
  *r_rect = g_window;
}
void WM_window_screen_rect_calc(const wmWindow * /*win*/, rcti *r_rect)
{
  *r_rect = g_screen_rect;
}
wmWindowManager *CTX_wm_manager(const bContext * /*C*/)
{
  /* Only its empty message bus is read. */
  alignas(bke::WindowManagerRuntime) static char runtime[sizeof(bke::WindowManagerRuntime)] = {};
  static wmWindowManager wm = {};
  wm.runtime = reinterpret_cast<bke::WindowManagerRuntime *>(runtime);
  return &wm;
}
wmWindow *CTX_wm_window(const bContext * /*C*/)
{
  return &g_win;
}
bScreen *CTX_wm_screen(const bContext * /*C*/)
{
  return g_screen;
}
ScrArea *CTX_wm_area(const bContext * /*C*/)
{
  return ctx_area;
}
ARegion *CTX_wm_region(const bContext * /*C*/)
{
  return ctx_region;
}
void CTX_wm_window_set(bContext * /*C*/, wmWindow * /*win*/) {}
void CTX_wm_area_set(bContext * /*C*/, ScrArea *area)
{
  ctx_area = area;
  ctx_region = nullptr;
}
void CTX_wm_region_set(bContext * /*C*/, ARegion *region)
{
  ctx_region = region;
}
void WM_event_modal_handler_region_replace(wmWindow * /*win*/, const ARegion * /*a*/, ARegion * /*b*/)
{
}
void WM_draw_region_free(ARegion * /*region*/) {}
void WM_msgbus_clear_by_owner(wmMsgBus * /*mbus*/, void * /*owner*/) {}
void WM_event_remove_handlers(bContext * /*C*/, ListBaseT<wmEventHandler> * /*handlers*/) {}
void WM_event_modal_handler_area_replace(wmWindow * /*win*/, const ScrArea * /*a*/, ScrArea * /*b*/)
{
}
void ED_area_tag_redraw(ScrArea * /*area*/) {}
int ED_area_headersize()
{
  return int(26 * UI_SCALE_FAC);
}
bool ED_area_is_global(const ScrArea *area)
{
  return area->global != nullptr;
}
void BKE_icon_changed(int /*icon_id*/) {}
void BKE_report(ReportList * /*reports*/, eReportType /*type*/, const char * /*message*/) {}
void screen_animate_area_highlight(wmWindow * /*win*/,
                                   bScreen * /*screen*/,
                                   const rcti * /*rect*/,
                                   float * /*inner*/,
                                   float * /*outline*/,
                                   float /*seconds*/)
{
}
static SpaceLink *space_new(const int type, const int mode)
{
  SpaceLink *space;
  if (type == SPACE_ACTION) {
    SpaceAction *action = MEM_new<SpaceAction>("action");
    action->mode = eAnimEdit_Context(mode);
    space = reinterpret_cast<SpaceLink *>(action);
  }
  else {
    space = MEM_new<SpaceLink>("space");
  }
  space->spacetype = char(type);
  return space;
}
static ARegion *region_new()
{
  ARegion *region = MEM_new<ARegion>("region");
  region->runtime = MEM_new<bke::ARegionRuntime>("region runtime");
  static ARegionType type = {};
  region->runtime->type = &type;
  return region;
}
void ED_area_data_copy(ScrArea *area_dst, ScrArea *area_src, const bool /*do_free*/)
{
  area_dst->spacetype = area_src->spacetype;
  const SpaceAction *action = timeline_get(*area_src);
  BLI_addtail(&area_dst->spacedata, space_new(area_src->spacetype, action ? action->mode : 3));
  BLI_addtail(&area_dst->regionbase, region_new());
}
void BKE_screen_area_free(ScrArea *area)
{
  for (ARegion &region : area->regionbase.items_mutable()) {
    MEM_delete(region.runtime);
    MEM_delete(&region);
  }
  area->regionbase.clear_no_delete();
}
void BKE_spacedata_freelist(ListBaseT<SpaceLink> *spacedata)
{
  spacedata->clear_no_delete();
}
/* The layers panel's edge has a test of its own. */
void screen_panel_handle_place_ios(const bScreen * /*screen*/, ScrArea * /*area*/) {}
bool screen_panel_handle_clip_ios(const bScreen * /*screen*/,
                                  const ScrArea & /*area*/,
                                  rctf * /*rect*/,
                                  rcti * /*clip*/)
{
  return false;
}
#include "screen_parts.inc"
#include "area_parts.inc"
#include "screen_ops_parts.inc"
}  // namespace blender

/* -------------------------------------------------------------------- */
/* Layouts, from the files that come with Blender: type, mode of a dope sheet, corners. */

struct Rect {
  int type, mode, xmin, xmax, ymin, ymax;
};
static const int TIMELINE = SACTCONT_TIMELINE;

static const std::map<std::string, std::vector<Rect>> layouts = {
#include "layouts.inc"
    /* Two timelines on top of each other, side by side, and one between other editors. */
    {"stacked",
     {{SPACE_ACTION, TIMELINE, 0, 1000, 0, 200},
      {SPACE_ACTION, TIMELINE, 0, 1000, 200, 400},
      {SPACE_VIEW3D, 0, 0, 1000, 400, 1200}}},
    {"side by side",
     {{SPACE_ACTION, TIMELINE, 0, 500, 0, 200},
      {SPACE_ACTION, TIMELINE, 500, 1000, 0, 200},
      {SPACE_VIEW3D, 0, 0, 1000, 200, 1200}}},
    {"middle",
     {{SPACE_NODE, 0, 0, 1000, 0, 300},
      {SPACE_ACTION, TIMELINE, 0, 1000, 300, 500},
      {SPACE_VIEW3D, 0, 0, 400, 500, 1200},
      {SPACE_VIEW3D, 0, 400, 1000, 500, 1200}}},
    {"wide editor above",
     {{SPACE_ACTION, TIMELINE, 0, 700, 0, 200},
      {SPACE_OUTLINER, 0, 700, 1000, 0, 120},
      {SPACE_PROPERTIES, 0, 700, 1000, 120, 200},
      {SPACE_VIEW3D, 0, 0, 1000, 200, 1200}}},
};

static ScrArea *new_area(const int type, const int mode)
{
  ScrArea *area = MEM_new<ScrArea>("area");
  area->spacetype = char(type);
  BLI_addtail(&area->spacedata, space_new(type, mode));
  BLI_addtail(&area->regionbase, region_new());
  return area;
}

static void build(const std::vector<Rect> &rects)
{
  g_screen = MEM_new<bScreen>("screen");
  int width = 0, height = 0, ymin = 100000;
  for (const Rect &rect : rects) {
    width = std::max(width, rect.xmax);
    height = std::max(height, rect.ymax);
    ymin = std::min(ymin, rect.ymin);
  }
  for (const Rect &rect : rects) {
    ScrArea *area = new_area(rect.type, rect.mode);
    BLI_addtail(&g_screen->areabase, area);
    const auto x = [&](const int value) { return value * (g_screen_rect.xmax - 1) / width; };
    const auto y = [&](const int value) {
      return (value - ymin) * (g_screen_rect.ymax - 1) / (height - ymin);
    };
    layers_panel_ios::place_area(
        *g_screen, *area, {x(rect.xmin), x(rect.xmax), y(rect.ymin), y(rect.ymax)});
  }
  layers_panel_ios::clean_geometry(*g_screen);
}

/** What happens in a refresh of the screen. */
static void refresh()
{
  /* As every operator that changes the layout does. */
  BKE_screen_remove_double_scrverts(g_screen);
  BKE_screen_remove_double_scredges(g_screen);
  BKE_screen_remove_unused_scredges(g_screen);
  BKE_screen_remove_unused_scrverts(g_screen);
  screen_geom_vertices_scale(&g_win, g_screen);
  for (ScrArea &area : g_screen->areabase) {
    area_calc_totrct(g_screen, &area, &g_screen_rect);
  }
}

static void turn_screen(const bool landscape)
{
  g_window = landscape ? rcti{0, 2360, 0, 1640} : rcti{0, 1640, 0, 2360};
  g_screen_rect = g_window;
  g_screen_rect.ymax -= 110;
}

struct Saved {
  const ScrArea *area;
  rcti corners;
  rcti shown;
};
static std::vector<Saved> save()
{
  std::vector<Saved> result;
  for (const ScrArea &area : g_screen->areabase) {
    result.push_back({&area, corners_rect(area), area.totrct});
  }
  return result;
}
static bool same(const std::vector<Saved> &a, const std::vector<Saved> &b)
{
  return a.size() == b.size() && memcmp(a.data(), b.data(), a.size() * sizeof(Saved)) == 0;
}

static int count_timelines()
{
  int count = 0;
  for (const ScrArea &area : g_screen->areabase) {
    count += timeline_get(area) != nullptr;
  }
  return count;
}
static int count_shown()
{
  int count = 0;
  for (const ScrArea &area : g_screen->areabase) {
    count += !is_marked_hidden(area);
  }
  return count;
}

/** No gap and no overlap, on the screen and in the saved layout. */
static void check_layout(const bool expect_hidden)
{
  const int gap = 2 * int(std::max(float(U.border_width) * UI_SCALE_FAC, UI_SCALE_FAC)) + 2;
  long long saved = 0, shown = 0;
  const Places places = mode_on ? calc_places(*AREAMAP_FROM_SCREEN(g_screen)) : Places{};
  for (const ScrArea &a : g_screen->areabase) {
    const rcti ca = corners_rect(a);
    CHECK(ca.xmin < ca.xmax && ca.ymin < ca.ymax);
    CHECK(a.v1->vec.x == a.v2->vec.x && a.v3->vec.x == a.v4->vec.x);
    CHECK(a.v1->vec.y == a.v4->vec.y && a.v2->vec.y == a.v3->vec.y);
    saved += (long long)(ca.xmax - ca.xmin) * (ca.ymax - ca.ymin);
    if (is_marked_hidden(a)) {
      CHECK(expect_hidden && timeline_get(a));
      CHECK(a.winx == 0 && a.winy == 0);
      continue;
    }
    CHECK(!expect_hidden || !timeline_get(a) || count_shown() == count_timelines());
    if (const Place *place = places.find(&a)) {
      shown += (long long)(place->rect.xmax - place->rect.xmin) *
               (place->rect.ymax - place->rect.ymin);
      /* The outline is drawn around `totrct`: it reaches to all four borders. */
      CHECK(abs(a.totrct.xmin - place->rect.xmin) <= gap && abs(a.totrct.xmax - place->rect.xmax) <= gap);
      CHECK(abs(a.totrct.ymin - place->rect.ymin) <= gap && abs(a.totrct.ymax - place->rect.ymax) <= gap);
    }
    for (const ScrArea &b : g_screen->areabase) {
      if (&a != &b && !is_marked_hidden(b)) {
        CHECK(!BLI_rcti_isect(&a.totrct, &b.totrct, nullptr));
      }
    }
  }
  const long long total = (long long)(g_screen_rect.xmax - 1) * (g_screen_rect.ymax - 1);
  CHECK(saved == total);
  CHECK(!mode_on || shown == total);

  /* Every point belongs to the editor that is seen there. */
  for (int x = 3; x < g_screen_rect.xmax; x += 41) {
    for (int y = 3; y < g_screen_rect.ymax; y += 41) {
      const int xy[2] = {x, y};
      const ScrArea *found = BKE_screen_find_area_xy(g_screen, SPACE_TYPE_ANY, xy);
      for (const ScrArea &area : g_screen->areabase) {
        if (BLI_rcti_isect_pt(&area.totrct, x, y)) {
          CHECK(found == &area);
        }
      }
      CHECK(!found || !is_marked_hidden(*found));
      /* No border can be grabbed inside an editor. */
      const ScrEdge *edge = screen_geom_area_map_find_active_scredge(
          AREAMAP_FROM_SCREEN(g_screen), &g_screen_rect, x, y, 2);
      if (edge && found) {
        const rcti &rect = found->totrct;
        CHECK(!(x > rect.xmin + 3 && x < rect.xmax - 3 && y > rect.ymin + 3 && y < rect.ymax - 3));
      }
    }
  }
}

/** Every border between two editors on the screen can be grabbed, also beside a hidden timeline. */
static void check_borders()
{
  for (const ScrArea &a : g_screen->areabase) {
    if (is_marked_hidden(a) || a.totrct.xmax >= g_screen_rect.xmax - 8) {
      continue;
    }
    const int gap = int(std::max(float(U.border_width) * UI_SCALE_FAC, UI_SCALE_FAC));
    for (int y = a.totrct.ymin + 8; y < a.totrct.ymax - 8; y += 37) {
      CHECK(screen_geom_area_map_find_active_scredge(
          AREAMAP_FROM_SCREEN(g_screen), &g_screen_rect, a.totrct.xmax + gap, y, 2));
    }
  }
}

/* -------------------------------------------------------------------- */

static bool has_hidden(const std::string &name)
{
  return name != "no timeline";
}

/** On and off, and turning the screen in between. */
static void case_toggle()
{
  for (const bool landscape : {false, true}) {
    for (const auto &[name, rects] : layouts) {
      current = "toggle " + name;
      turn_screen(landscape);
      mode_on = false;
      build(rects);
      refresh();
      refresh();
      const std::vector<Saved> before = save();
      const int timelines = count_timelines();
      check_layout(false);
      for (int round = 0; round < 3; round++) {
        mode_on = true;
        refresh();
        check_layout(true);
        check_borders();
        CHECK(count_shown() == int(before.size()) - timelines);
        /* What a file gets. */
        for (size_t i = 0; i < before.size(); i++) {
          const rcti corners = corners_rect(*before[i].area);
          CHECK(memcmp(&corners, &before[i].corners, sizeof(rcti)) == 0);
        }
        mode_on = false;
        refresh();
        CHECK(same(before, save()));
      }
      /* The same turns of the screen give the same layout with the mode on and off. */
      std::vector<Saved> turned[2];
      for (const bool on : {false, true}) {
        mode_on = false;
        build(rects);
        refresh();
        mode_on = on;
        for (const bool turn : {!landscape, landscape, !landscape, landscape}) {
          turn_screen(turn);
          refresh();
          check_layout(on);
        }
        mode_on = false;
        refresh();
        turned[on] = save();
      }
      CHECK(turned[0].size() == turned[1].size());
      for (size_t i = 0; i < turned[0].size(); i++) {
        CHECK(memcmp(&turned[0][i].corners, &turned[1][i].corners, sizeof(rcti)) == 0);
      }
    }
  }
}

static ScrArea *area_at(const int index)
{
  int i = 0;
  for (ScrArea &area : g_screen->areabase) {
    if (i++ == index) {
      return &area;
    }
  }
  return nullptr;
}

/** Turning the mode off shows every timeline again, with nothing over it. */
static void check_off(const int timelines)
{
  mode_on = false;
  refresh();
  check_layout(false);
  CHECK(count_timelines() == timelines);
  mode_on = true;
  refresh();
}

static bContext *C = nullptr;

static void split_at(ScrArea *area, const eScreenAxis axis, const float shown)
{
  /* As in `area_join_modal`. */
  if (!area_split_allowed(area, axis)) {
    return;
  }
  const float limited = screen_character_mode_split_shown_ios(
      area, axis, screen_character_mode_split_layout_ios(area, axis, shown));
  const rcti rect = area->totrct;
  ScrArea *other = area_split(
      &g_win, g_screen, area, axis, screen_character_mode_split_layout_ios(area, axis, limited));
  refresh();
  if (!other) {
    CHECK(false);
  }
  /* The border is where the preview showed it. */
  const bool vertical = axis == SCREEN_AXIS_V;
  const float expected = vertical ? rect.xmin + limited * BLI_rcti_size_x(&rect) :
                                    rect.ymin + limited * BLI_rcti_size_y(&rect);
  /* Close to the edge, Blender itself makes room for a header. */
  const int smallest = vertical ? int(AREAMINX * UI_SCALE_FAC) : ED_area_headersize();
  const int from_start = expected - (vertical ? rect.xmin : rect.ymin);
  const int from_end = (vertical ? rect.xmax : rect.ymax) - expected;
  if (from_start < smallest + 10 || from_end < smallest + 10) {
    return;
  }
  const int border = vertical ? std::max(area->v1->vec.x, other->v1->vec.x) :
                                std::max(area->v1->vec.y, other->v1->vec.y);
  CHECK(fabsf(expected - border) <= 2.5f * UI_SCALE_FAC + ED_area_headersize() * 0.1f);
}

/** In four parts that run at the same time, since this is the slowest case. */
template<int part> static void case_split()
{
  int number = 0;
  for (const auto &[name, rects] : layouts) {
    if (number++ % 4 != part) {
      continue;
    }
    for (int index = 0; index < int(rects.size()); index++) {
      for (const eScreenAxis axis : {SCREEN_AXIS_H, SCREEN_AXIS_V}) {
        for (const float shown : {0.02f, 0.1f, 0.3f, 0.5f, 0.8f, 0.97f}) {
          current = "split " + name + " " + std::to_string(index) + " " + std::to_string(shown);
          build(rects);
          mode_on = true;
          refresh();
          const int timelines = count_timelines();
          ScrArea *area = area_at(index);
          if (is_marked_hidden(*area)) {
            continue;
          }
          split_at(area, axis, shown);
          check_layout(true);
          check_borders();
          check_off(timelines);
          check_layout(true);
        }
      }
    }
  }
}

static void case_join()
{
  for (const auto &[name, rects] : layouts) {
    for (int a = 0; a < int(rects.size()); a++) {
      for (int b = 0; b < int(rects.size()); b++) {
        current = "join " + name + " " + std::to_string(a) + " " + std::to_string(b);
        build(rects);
        mode_on = true;
        refresh();
        ScrArea *area_a = area_at(a), *area_b = area_at(b);
        if (a == b || is_marked_hidden(*area_a) || is_marked_hidden(*area_b) ||
            area_getorientation(area_a, area_b) == SCREEN_DIR_NONE)
        {
          continue;
        }
        const int timelines = count_timelines();
        const int before = count_shown();
        const rcti ra = area_a->totrct, rb = area_b->totrct;
        screen_area_join(C, nullptr, g_screen, area_a, area_b);
        refresh();
        check_layout(true);
        /* Two editors that are the same height or width on the screen become one. */
        const bool aligned = (abs(ra.ymin - rb.ymin) < 8 && abs(ra.ymax - rb.ymax) < 8) ||
                             (abs(ra.xmin - rb.xmin) < 8 && abs(ra.xmax - rb.xmax) < 8);
        CHECK(!aligned || count_shown() == before - 1);
        check_off(timelines);
        check_layout(true);
      }
    }
  }
}

static void case_close()
{
  for (const auto &[name, rects] : layouts) {
    for (int index = 0; index < int(rects.size()); index++) {
      current = "close " + name + " " + std::to_string(index);
      build(rects);
      mode_on = true;
      refresh();
      ScrArea *area = area_at(index);
      if (is_marked_hidden(*area)) {
        continue;
      }
      const int timelines = count_timelines();
      const int height = [&]() {
        for (const ScrArea &a : g_screen->areabase) {
          if (timeline_get(a)) {
            return corners_rect(a).ymax - corners_rect(a).ymin;
          }
        }
        return 0;
      }();
      const int before = count_shown();
      const bool closed = screen_area_close(C, nullptr, g_screen, area);
      refresh();
      CHECK(closed == (g_screen->areabase.count() < int(rects.size())));
      if (count_shown() > 0 && count_shown() > count_timelines()) {
        check_layout(true);
        CHECK(!closed || count_shown() == before - 1);
      }
      /* The timeline doesn't take the space of the editor above it. */
      if (before > 1 && timelines == 1 && name != "middle" && name != "wide editor above") {
        for (const ScrArea &a : g_screen->areabase) {
          if (timeline_get(a)) {
            CHECK(corners_rect(a).ymax - corners_rect(a).ymin == height);
          }
        }
      }
      check_off(timelines);
    }
  }
}

static void case_move()
{
  for (const auto &[name, rects] : layouts) {
    for (int step = 0; step < 60; step++) {
      current = "move " + name + " " + std::to_string(step);
      build(rects);
      mode_on = true;
      refresh();
      const int timelines = count_timelines();
      int index = 0;
      ScrEdge *edge = nullptr;
      for (ScrEdge &item : g_screen->edgebase) {
        if (index++ == step / 3) {
          edge = &item;
        }
      }
      if (!edge || screen_character_mode_edge_is_covered_ios(AREAMAP_FROM_SCREEN(g_screen), edge)) {
        continue;
      }
      const bool horizontal = screen_geom_edge_is_horizontal(edge);
      const int value = horizontal ? edge->v1->vec.y : edge->v1->vec.x;
      if (ELEM(value, 0, (horizontal ? g_screen_rect.ymax : g_screen_rect.xmax) - 1)) {
        continue;
      }
      screen_geom_select_connected_edge(&g_win, edge);
      for (ScrVert &vert : g_screen->vertbase) {
        vert.editflag = vert.flag;
      }
      int bigger, smaller;
      area_move_set_limits(&g_win,
                           g_screen,
                           horizontal ? SCREEN_AXIS_H : SCREEN_AXIS_V,
                           &bigger,
                           &smaller,
                           nullptr);
      /* The timeline keeps its smallest size, as if it was visible. */
      const std::vector<Saved> shown = save();
      int off_bigger, off_smaller;
      mode_on = false;
      refresh();
      area_move_set_limits(&g_win,
                           g_screen,
                           horizontal ? SCREEN_AXIS_H : SCREEN_AXIS_V,
                           &off_bigger,
                           &off_smaller,
                           nullptr);
      mode_on = true;
      refresh();
      CHECK(same(shown, save()));
      CHECK(abs(bigger - off_bigger) <= 4 && abs(smaller - off_smaller) <= 4);
      bigger = std::max(bigger, 0);
      smaller = std::max(smaller, 0);
      const int delta = step % 3 == 0 ? bigger : step % 3 == 1 ? -smaller : bigger / 2;
      for (ScrVert &vert : g_screen->vertbase) {
        if (vert.editflag) {
          (horizontal ? vert.vec.y : vert.vec.x) += short(delta);
        }
      }
      refresh();
      check_layout(true);
      check_off(timelines);
      check_layout(true);
    }
  }
}

/** Everything in any order, with the layers panel. */
static void case_mixed()
{
  RandomNumberGenerator rng(8);
  for (int round = 0; round < 600; round++) {
    auto item = layouts.begin();
    std::advance(item, round % layouts.size());
    build(item->second);
    turn_screen(rng.get_float() < 0.5f);
    mode_on = true;
    refresh();
    const int timelines = count_timelines();
    std::string steps = "mixed " + item->first;
    for (int step = 0; step < 12; step++) {
      std::vector<ScrArea *> shown;
      for (ScrArea &area : g_screen->areabase) {
        if (!is_marked_hidden(area) && !timeline_get(area)) {
          shown.push_back(&area);
        }
      }
      if (shown.size() < 2) {
        break;
      }
      ScrArea *area = shown[rng.get_int32(int(shown.size()))];
      ScrArea *other = shown[rng.get_int32(int(shown.size()))];
      const int action = rng.get_int32(6);
      /* Any editor can be the current one, and the pointer can be over any editor. */
      ScrArea *hovered = shown[rng.get_int32(int(shown.size()))];
      CTX_wm_area_set(C, shown[rng.get_int32(int(shown.size()))]);
      g_screen->active_region = hovered->regionbase.first();
      steps += " " + std::to_string(action);
      current = steps;
      if (action == 0 && shown.size() < 12) {
        split_at(area, SCREEN_AXIS_H, rng.get_float());
      }
      else if (action == 1 && shown.size() < 12) {
        split_at(area, SCREEN_AXIS_V, rng.get_float());
      }
      else if (action == 2 && area_getorientation(area, other) != SCREEN_DIR_NONE) {
        screen_area_join(C, nullptr, g_screen, area, other);
      }
      else if (action == 3) {
        screen_area_close(C, nullptr, g_screen, area);
      }
      else if (action == 4) {
        turn_screen(rng.get_float() < 0.5f);
      }
      else if (action == 5) {
        using namespace layers_panel_ios;
        const PanelAreas panel = find_areas(*g_screen);
        const ScreenRect bounds = screen_bounds(*g_screen);
        if (panel.outliner && panel.properties && is_left_column(*g_screen, panel)) {
          BLI_remlink(&g_screen->areabase, panel.outliner);
          BLI_remlink(&g_screen->areabase, panel.properties);
          close_column(*g_screen, bounds.xmin);
        }
        else if (!panel.any() &&
                 areas_fit(*g_screen, {}, bounds.xmin, bounds.xmin + 600, bounds.xmax, 60))
        {
          open_column(*g_screen,
                      {new_area(SPACE_OUTLINER, 0), new_area(SPACE_PROPERTIES, 0)},
                      600,
                      0.6f);
        }
      }
      /* Neither is left pointing at an editor that was closed. */
      bool region_found = g_screen->active_region == nullptr;
      for (const ScrArea &a : g_screen->areabase) {
        region_found |= BLI_findindex(&a.regionbase, g_screen->active_region) != -1;
      }
      CHECK(region_found || action == 5);
      CHECK(!ctx_area || action == 5 || BLI_findindex(&g_screen->areabase, ctx_area) != -1);
      CTX_wm_area_set(C, nullptr);
      g_screen->active_region = nullptr;
      refresh();
      refresh();
      long long total = 0;
      for (const ScrArea &a : g_screen->areabase) {
        const rcti rect = corners_rect(a);
        total += (long long)(rect.xmax - rect.xmin) * (rect.ymax - rect.ymin);
      }
      CHECK(total == (long long)(g_screen_rect.xmax - 1) * (g_screen_rect.ymax - 1));
      for (const ScrArea &a : g_screen->areabase) {
        for (const ScrArea &b : g_screen->areabase) {
          CHECK(&a == &b || !BLI_rcti_isect(&a.totrct, &b.totrct, nullptr) ||
                is_marked_hidden(a) || is_marked_hidden(b));
        }
      }
      CHECK(count_timelines() == timelines);
    }
  }
}

/** A timeline the user opened, and one that is alone. */
static void case_keep()
{
  current = "keep";
  build(layouts.at("Layout"));
  mode_on = true;
  refresh();
  ScrArea *timeline = nullptr, *view = nullptr;
  for (ScrArea &area : g_screen->areabase) {
    if (timeline_get(area)) {
      timeline = &area;
    }
    if (area.spacetype == SPACE_VIEW3D) {
      view = &area;
    }
  }
  CHECK(is_marked_hidden(*timeline));
  /* The user turns the 3D view into a timeline. */
  view->spacedata.clear_no_delete();
  view->spacetype = SPACE_ACTION;
  BLI_addtail(&view->spacedata, space_new(SPACE_ACTION, SACTCONT_TIMELINE));
  keep_visible(*timeline_get(*view));
  refresh();
  CHECK(!is_marked_hidden(*view) && is_marked_hidden(*timeline));
  /* A new file, a restart or the switch forgets that. */
  timeline_get(*view)->runtime.flag &= ~RUNTIME_FLAG_KEEP;
  refresh();
  CHECK(is_marked_hidden(*view) || is_marked_hidden(*timeline));

  current = "alone";
  build({{SPACE_ACTION, TIMELINE, 0, 1000, 0, 1000}});
  refresh();
  CHECK(count_shown() == 1);
  current = "only timelines";
  build({{SPACE_ACTION, TIMELINE, 0, 1000, 0, 500}, {SPACE_ACTION, TIMELINE, 0, 1000, 500, 1000}});
  refresh();
  CHECK(count_shown() == 1);
  current = "spiral";
  build({{SPACE_VIEW3D, 0, 0, 600, 0, 400},
         {SPACE_VIEW3D, 0, 600, 1000, 0, 600},
         {SPACE_VIEW3D, 0, 400, 1000, 600, 1000},
         {SPACE_VIEW3D, 0, 0, 400, 400, 1000},
         {SPACE_ACTION, TIMELINE, 400, 600, 400, 600}});
  refresh();
  CHECK(count_shown() == 5);
}

namespace swap {
#include "area_swap.inc"
}

/** Two editors change places, also a timeline that was opened by hand. */
static void case_swap()
{
  for (const auto &[name, rects] : layouts) {
    for (int a = 0; a < int(rects.size()); a++) {
      for (int b = a + 1; b < int(rects.size()); b++) {
        current = "swap " + name + " " + std::to_string(a) + " " + std::to_string(b);
        build(rects);
        const int timelines = count_timelines();
        mode_on = true;
        refresh();
        /* Only editors that are on the screen can be taken. */
        if (is_marked_hidden(*area_at(a)) || is_marked_hidden(*area_at(b))) {
          continue;
        }
        const int type_a = area_at(a)->spacetype, type_b = area_at(b)->spacetype;
        swap::ED_area_data_swap(area_at(a), area_at(b));
        refresh();
        CHECK(area_at(a)->spacetype == type_b && area_at(b)->spacetype == type_a);
        CHECK(count_timelines() == timelines);
        check_layout(true);
        check_borders();
        check_off(timelines);
      }
    }
  }
}

/* The loops of `ED_screen_draw_edges`, with what they draw kept in a list. */
namespace lines {
static std::vector<rctf> borders, outlines;
struct Batch {};
static Batch *batch_screen_edges_get(void * /*corner_len*/)
{
  return nullptr;
}
static void border_add(const char *name, const float *rect)
{
  CHECK(std::string(name) == "rect");
  borders.push_back(*reinterpret_cast<const rctf *>(rect));
}
namespace gpu {
using Batch = lines::Batch;
}
namespace ui {
static void draw_roundbox_4fv_ex(
    const rctf *rect, const void *, const void *, float, const float *, float, float)
{
  outlines.push_back(*rect);
}
}  // namespace ui
#undef GPU_batch_program_set_builtin
#undef GPU_batch_uniform_4fv
#undef GPU_batch_draw
#define GPU_batch_program_set_builtin(batch, shader)
#define GPU_batch_uniform_4fv(batch, name, val) border_add(name, val)
#define GPU_batch_draw(batch)
static void GPU_scissor_get(int * /*coords*/) {}
static void GPU_scissor(int /*x*/, int /*y*/, int /*width*/, int /*height*/) {}
#include "screen_draw_parts.inc"
}  // namespace lines

static void check_lines()
{
  lines::borders.clear();
  lines::outlines.clear();
  lines::draw(g_screen);
  CHECK(int(lines::borders.size()) == count_shown());
  CHECK(int(lines::outlines.size()) == count_shown());
  int i = 0;
  for (const ScrArea &area : g_screen->areabase) {
    if (is_marked_hidden(area)) {
      continue;
    }
    /* Around all of what is shown, and `check_layout` has that this reaches to the borders. */
    for (const auto &[rect, pad] : {std::pair{lines::borders[i], 4.0f}, {lines::outlines[i], 0.5f}}) {
      CHECK(rect.xmin == area.totrct.xmin - pad && rect.xmax == area.totrct.xmax + pad);
      CHECK(rect.ymin == area.totrct.ymin - pad && rect.ymax == area.totrct.ymax + pad);
    }
    i++;
  }
}

/** Nothing is drawn where the timeline was. */
static void case_lines()
{
  for (const auto &[name, rects] : layouts) {
    for (const bool landscape : {false, true}) {
      current = "lines " + name;
      turn_screen(landscape);
      build(rects);
      for (const bool on : {false, true, false}) {
        mode_on = on;
        refresh();
        check_layout(on);
        check_lines();
      }
    }
  }
}

/** Another window has its own layout, the switch is for both. */
static void case_windows()
{
  for (const auto &[name, rects] : layouts) {
    current = "windows " + name;
    mode_on = false;
    build(rects);
    refresh();
    bScreen *first = g_screen;
    const std::vector<Saved> first_before = save();
    build(layouts.at("Animation"));
    refresh();
    bScreen *second = g_screen;
    CHECK(first != second);
    const std::vector<Saved> second_before = save();
    mode_on = true;
    for (bScreen *screen : {first, second}) {
      g_screen = screen;
      refresh();
      check_layout(true);
      check_lines();
    }
    mode_on = false;
    for (bScreen *screen : {first, second}) {
      g_screen = screen;
      refresh();
      CHECK(same(save(), screen == first ? first_before : second_before));
    }
  }
}

int main(int argc, char **argv)
{
  U.scale_factor = 2.475f;
  U.pixelsize = 2.0f;
  U.border_width = 2;
  const std::string name = argc > 1 ? argv[1] : "";
  const std::map<std::string, void (*)()> cases = {{"toggle", case_toggle},
                                                   {"split0", case_split<0>},
                                                   {"split1", case_split<1>},
                                                   {"split2", case_split<2>},
                                                   {"split3", case_split<3>},
                                                   {"join", case_join},
                                                   {"close", case_close},
                                                   {"move", case_move},
                                                   {"mixed", case_mixed},
                                                   {"keep", case_keep},
                                                   {"swap", case_swap},
                                                   {"lines", case_lines},
                                                   {"windows", case_windows}};
  cases.at(name)();
  printf("PASS: %s\n", name.c_str());
  return 0;
}
