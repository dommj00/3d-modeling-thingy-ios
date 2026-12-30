/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* Runs the real panel rules on real screen structs. See `test_layers_panel_runtime.py`. */

#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "BKE_layers_panel_ios.hh"

namespace blender {
/* The real corner and edge clean-up, cut out of `blenkernel/intern/screen.cc` by the test. */
#include "screen_verts_extract.inc"
}  // namespace blender

using namespace blender;
using namespace blender::layers_panel_ios;

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL: %s line %d: %s\n", current.c_str(), __LINE__, #expr); \
      exit(1); \
    } \
  } while (0)

static std::string current;

void _BLI_assert_print_pos(const char *file, int line, const char * /*function*/, const char *id)
{
  printf("FAIL: %s: assert %s:%d: %s\n", current.c_str(), file, line, id);
  exit(1);
}
void _BLI_assert_print_backtrace() {}

struct Rect {
  char type;
  int xmin, xmax, ymin, ymax;
};

/* Built-in layouts, as stored in `release/datafiles/startup.blend` and the app templates. */
static const std::map<std::string, std::vector<Rect>> layouts = {
    {"Layout",
     {{SPACE_PROPERTIES, 1577, 1919, 21, 863},
      {SPACE_OUTLINER, 1577, 1919, 863, 1054},
      {SPACE_ACTION, 0, 1577, 21, 98},
      {SPACE_VIEW3D, 0, 1577, 98, 1054}}},
    {"Modeling",
     {{SPACE_PROPERTIES, 1577, 1919, 21, 863},
      {SPACE_OUTLINER, 1577, 1919, 863, 1054},
      {SPACE_VIEW3D, 0, 1577, 21, 1054}}},
    {"Animation",
     {{SPACE_PROPERTIES, 1577, 1919, 21, 863},
      {SPACE_OUTLINER, 1577, 1919, 863, 1054},
      {SPACE_VIEW3D, 0, 562, 457, 1054},
      {SPACE_ACTION, 0, 1577, 21, 457},
      {SPACE_VIEW3D, 562, 1577, 457, 1054}}},
    {"Geometry Nodes",
     {{SPACE_PROPERTIES, 1577, 1919, 21, 863},
      {SPACE_NODE, 0, 1577, 98, 578},
      {SPACE_VIEW3D, 657, 1577, 578, 1054},
      {SPACE_SPREADSHEET, 0, 657, 578, 1054},
      {SPACE_OUTLINER, 1577, 1919, 863, 1054},
      {SPACE_ACTION, 0, 1577, 21, 98}}},
    {"Scripting",
     {{SPACE_PROPERTIES, 1577, 1919, 21, 629},
      {SPACE_OUTLINER, 1577, 1919, 850, 1054},
      {SPACE_INFO, 0, 561, 21, 193},
      {SPACE_OUTLINER, 1577, 1919, 629, 850},
      {SPACE_TEXT, 561, 1577, 21, 1054},
      {SPACE_VIEW3D, 0, 561, 659, 1054},
      {SPACE_CONSOLE, 0, 561, 193, 659}}},
    {"Shading",
     {{SPACE_PROPERTIES, 1577, 1919, 21, 863},
      {SPACE_OUTLINER, 1577, 1919, 863, 1054},
      {SPACE_IMAGE, 0, 292, 21, 538},
      {SPACE_NODE, 292, 1577, 21, 538},
      {SPACE_FILE, 0, 292, 538, 1054},
      {SPACE_VIEW3D, 292, 1577, 538, 1054}}},
    {"UV Editing",
     {{SPACE_PROPERTIES, 1577, 1919, 21, 863},
      {SPACE_OUTLINER, 1577, 1919, 863, 1054},
      {SPACE_IMAGE, 0, 789, 21, 1054},
      {SPACE_VIEW3D, 789, 1577, 21, 1054}}},
    {"Storyboarding",
     {{SPACE_PROPERTIES, 1586, 1919, 21, 873},
      {SPACE_OUTLINER, 1586, 1919, 873, 1054},
      {SPACE_ACTION, 0, 1586, 195, 358},
      {SPACE_VIEW3D, 0, 1586, 358, 1054},
      {SPACE_SEQ, 0, 1586, 21, 195}}},
    {"VFX small",
     {{SPACE_PROPERTIES, 689, 799, 0, 413},
      {SPACE_OUTLINER, 689, 799, 413, 499},
      {SPACE_VIEW3D, 0, 234, 188, 499},
      {SPACE_ACTION, 0, 689, 26, 188},
      {SPACE_ACTION, 0, 689, 0, 26},
      {SPACE_VIEW3D, 234, 689, 188, 499}}},
    {"VFX tracking",
     {{SPACE_PROPERTIES, 1586, 1919, 21, 874},
      {SPACE_OUTLINER, 1586, 1919, 874, 1054},
      {SPACE_CLIP, 0, 1586, 50, 196},
      {SPACE_ACTION, 0, 1586, 21, 50},
      {SPACE_CLIP, 0, 1586, 196, 750},
      {SPACE_CLIP, 0, 835, 750, 1054},
      {SPACE_VIEW3D, 835, 1586, 750, 1054}}},
};

/* These stay as they are: no 3D viewport, or no panel to move. */
static const std::map<std::string, std::vector<Rect>> layouts_unchanged = {
    {"Rendering",
     {{SPACE_PROPERTIES, 1577, 1919, 21, 1054},
      {SPACE_ACTION, 0, 1577, 21, 98},
      {SPACE_IMAGE, 0, 1577, 98, 1054}}},
    {"Compositing",
     {{SPACE_PROPERTIES, 1577, 1919, 578, 1054},
      {SPACE_IMAGE, 0, 1577, 578, 1054},
      {SPACE_ACTION, 0, 1919, 21, 73},
      {SPACE_NODE, 0, 1919, 73, 578}}},
    {"Video Editing",
     {{SPACE_FILE, 0, 768, 983, 2108},
      {SPACE_SEQ, 0, 3172, 43, 983},
      {SPACE_PROPERTIES, 3172, 3839, 43, 2108},
      {SPACE_SEQ, 768, 3172, 983, 2108}}},
    {"2D Full Canvas", {{SPACE_ACTION, 0, 1919, 0, 90}, {SPACE_VIEW3D, 0, 1919, 90, 1054}}},
};

static SpaceLink *add_space(ScrArea &area, const int type, const int link_flag = 0)
{
  SpaceLink *space = MEM_new<SpaceLink>("space");
  space->spacetype = char(type);
  space->link_flag = eSpace_Link_Flag(link_flag);
  BLI_addtail(&area.spacedata, space);
  return space;
}

static ScrArea *new_area(const int type)
{
  ScrArea *area = MEM_new<ScrArea>("area");
  area->spacetype = char(type);
  add_space(*area, type);
  return area;
}

static bScreen *build(const std::vector<Rect> &rects)
{
  bScreen *screen = MEM_new<bScreen>("screen");
  for (const Rect &rect : rects) {
    ScrArea *area = new_area(rect.type);
    BLI_addtail(&screen->areabase, area);
    place_area(*screen, *area, {rect.xmin, rect.xmax, rect.ymin, rect.ymax});
  }
  clean_geometry(*screen);
  return screen;
}

static std::vector<Rect> rects_of(const bScreen &screen)
{
  std::vector<Rect> rects;
  for (const ScrArea &area : screen.areabase) {
    rects.push_back(
        {area.spacetype, area.v1->vec.x, area.v3->vec.x, area.v1->vec.y, area.v3->vec.y});
  }
  return rects;
}

static bool same(const std::vector<Rect> &a, const std::vector<Rect> &b, const int tolerance)
{
  if (a.size() != b.size()) {
    return false;
  }
  for (size_t i = 0; i < a.size(); i++) {
    if (a[i].type != b[i].type || abs(a[i].xmin - b[i].xmin) > tolerance ||
        abs(a[i].xmax - b[i].xmax) > tolerance || a[i].ymin != b[i].ymin || a[i].ymax != b[i].ymax)
    {
      return false;
    }
  }
  return true;
}

/* Areas are proper boxes that cover the screen without gaps or overlap, with all their edges. */
static void check_tiling(const bScreen &screen, const ScreenRect &expected)
{
  const ScreenRect bounds = screen_bounds(screen);
  CHECK(bounds.xmin == expected.xmin && bounds.xmax == expected.xmax);
  CHECK(bounds.ymin == expected.ymin && bounds.ymax == expected.ymax);
  long long total = 0;
  for (const ScrArea &a : screen.areabase) {
    CHECK(a.v1->vec.x == a.v2->vec.x && a.v3->vec.x == a.v4->vec.x);
    CHECK(a.v1->vec.y == a.v4->vec.y && a.v2->vec.y == a.v3->vec.y);
    CHECK(a.v1->vec.x < a.v3->vec.x && a.v1->vec.y < a.v3->vec.y);
    ScrVert *corners[4] = {a.v1, a.v2, a.v3, a.v4};
    for (int i = 0; i < 4; i++) {
      CHECK(BLI_findindex(&screen.vertbase, corners[i]) != -1);
      CHECK(BKE_screen_find_edge(&screen, corners[i], corners[(i + 1) % 4]) != nullptr);
    }
    total += (long long)(a.v3->vec.x - a.v1->vec.x) * (a.v3->vec.y - a.v1->vec.y);
    for (const ScrArea &b : screen.areabase) {
      if (&a != &b) {
        CHECK(a.v3->vec.x <= b.v1->vec.x || b.v3->vec.x <= a.v1->vec.x ||
              a.v3->vec.y <= b.v1->vec.y || b.v3->vec.y <= a.v1->vec.y);
      }
    }
  }
  CHECK(total == (long long)(bounds.width()) * bounds.height());
  for (const ScrVert &vert : screen.vertbase) {
    CHECK(vert.newv == nullptr);
    CHECK(vert.vec.x >= bounds.xmin && vert.vec.x <= bounds.xmax);
  }
}

static void remove_area(bScreen &screen, ScrArea *area)
{
  BLI_remlink(&screen.areabase, area);
}

static int count_type(const bScreen &screen, const int type)
{
  int count = 0;
  for (const ScrArea &area : screen.areabase) {
    count += area.spacetype == type;
  }
  return count;
}

static int count_hidden(const bScreen &screen)
{
  int count = 0;
  for (const ScrArea &area : screen.areabase) {
    for (const SpaceLink &space : area.spacedata) {
      count += is_hidden_space(space);
    }
  }
  return count;
}

static void scale_screen(bScreen &screen, const int width)
{
  const ScreenRect bounds = screen_bounds(screen);
  for (ScrVert &vert : screen.vertbase) {
    vert.vec.x = short(map_x(vert.vec.x, bounds.xmin, bounds.xmax, 0, width));
  }
}

static void case_startup()
{
  for (const auto &[name, rects] : layouts) {
    current = "startup " + name;
    bScreen *screen = build(rects);
    const ScreenRect before = screen_bounds(*screen);
    CHECK(move_right_column_to_left(*screen));
    check_tiling(*screen, before);
    const PanelAreas panel = find_areas(*screen);
    CHECK(panel.outliner && panel.properties);
    CHECK(is_left_column(*screen, panel));
    CHECK(panel.outliner->v1->vec.y == panel.properties->v3->vec.y);
    CHECK(screen->areabase.count() == int(rects.size()));
    /* Only once: a second pass must not move anything. */
    const std::vector<Rect> moved = rects_of(*screen);
    CHECK(!move_right_column_to_left(*screen));
    CHECK(same(moved, rects_of(*screen), 0));
    if (name == "Scripting") {
      CHECK(count_type(*screen, SPACE_OUTLINER) == 2);
      for (const ScrArea &area : screen->areabase) {
        if (area.spacetype == SPACE_OUTLINER && &area != panel.outliner) {
          /* The extra one stays on the right, over the full height. */
          CHECK(area.v3->vec.x == before.xmax && area.v1->vec.y == before.ymin &&
                area.v3->vec.y == before.ymax);
          CHECK((area.flag & AREA_FLAG_IOS_PANEL) == 0);
        }
      }
    }
  }
  for (const auto &[name, rects] : layouts_unchanged) {
    current = "startup " + name;
    bScreen *screen = build(rects);
    CHECK(!move_right_column_to_left(*screen));
    CHECK(same(rects, rects_of(*screen), 0));
    CHECK(!find_areas(*screen).any());
  }
}

static void case_toggle()
{
  /* Portrait and landscape of an 11 inch iPad. */
  for (const int width : {1667, 2387}) {
    for (const auto &[name, rects] : layouts) {
      current = "toggle " + name;
      bScreen *screen = build(rects);
      CHECK(move_right_column_to_left(*screen));
      scale_screen(*screen, width);
      const ScreenRect full = screen_bounds(*screen);
      resize_column(*screen, find_areas(*screen), target_width(width, 2.475f, 0.0f));
      check_tiling(*screen, full);

      std::vector<Rect> hidden;
      for (int round = 0; round < 6; round++) {
        PanelAreas panel = find_areas(*screen);
        CHECK(is_left_column(*screen, panel));
        CHECK(column_width(panel) == target_width(width, 2.475f, 0.0f));
        remove_area(*screen, panel.outliner);
        remove_area(*screen, panel.properties);
        close_column(*screen, full.xmin);
        check_tiling(*screen, full);
        CHECK(!find_areas(*screen).any());
        if (round > 0) {
          /* Rounding must not add up. */
          CHECK(same(hidden, rects_of(*screen), 0));
        }
        hidden = rects_of(*screen);
        CHECK(count_type(*screen, SPACE_OUTLINER) == (name == "Scripting" ? 1 : 0));

        panel = {new_area(SPACE_OUTLINER), new_area(SPACE_PROPERTIES)};
        const int target = target_width(width, 2.475f, 0.0f);
        CHECK(areas_fit(*screen, panel, full.xmin, full.xmin + target, full.xmax, 72));
        open_column(*screen, panel, target, PROPERTIES_FACTOR);
        check_tiling(*screen, full);
      }
    }
  }
}

static void case_width()
{
  current = "width";
  /* Interface units become pixels, limited to 45% of the screen. */
  CHECK(target_width(2387, 2.475f, 0.0f) == 792);
  CHECK(target_width(1667, 2.475f, 0.0f) == 750);
  CHECK(target_width(2387, 2.475f, 200.0f) == 495);
  CHECK(target_width(1667, 2.475f, 200.0f) == 495);
  CHECK(target_width(1667, 2.475f, 900.0f) == 750);

  bScreen *screen = build(layouts.at("Shading"));
  CHECK(!areas_fit(*screen, {}, 0, 1500, 1919, 100));
  CHECK(areas_fit(*screen, {}, 0, 700, 1919, 100));
}

static void drag_to(bScreen &screen, const int width)
{
  resize_column(screen, find_areas(screen), width);
}

static void case_rotate()
{
  constexpr float scale = 2.475f;
  for (const auto &[name, rects] : layouts) {
    current = "rotate " + name;
    bScreen *screen = build(rects);
    CHECK(move_right_column_to_left(*screen));
    const PanelAreas panel = find_areas(*screen);
    WidthState state;
    const auto rotate = [&](const int width) {
      scale_screen(*screen, width);
      update_width(*screen, panel, state, scale, 72);
      check_tiling(*screen, screen_bounds(*screen));
      return column_width(panel);
    };

    /* The normal width for each orientation, however often it turns. */
    for (int i = 0; i < 4; i++) {
      CHECK(rotate(2387) == 792);
      CHECK(rotate(1667) == 750);
    }
    CHECK(state.user_width == 0.0f);

    /* A slow drag, with a refresh for every pixel. */
    CHECK(rotate(2387) == 792);
    for (int width = 791; width >= 600; width--) {
      drag_to(*screen, width);
      CHECK(rotate(2387) == width);
    }
    CHECK(abs(state.user_width * scale - 600.0f) <= 4.0f);
    CHECK(abs(rotate(1667) - 600) <= 4);
    CHECK(abs(rotate(2387) - 600) <= 4);

    /* Wider than the limit is fine until the screen turns. */
    drag_to(*screen, 1300);
    CHECK(rotate(2387) == 1300);
    CHECK(rotate(1667) == 750);
    CHECK(rotate(2387) == 1074);
  }
}

static void case_identity()
{
  current = "identity";
  bScreen *screen = build(layouts.at("Scripting"));
  CHECK(!find_areas(*screen).any());
  CHECK(move_right_column_to_left(*screen));
  PanelAreas panel = find_areas(*screen);
  ScrArea *upper = panel.outliner;
  ScrArea *lower = panel.properties;

  /* Changed to another editor: no longer ours, and ours again when changed back. */
  upper->spacetype = SPACE_TEXT;
  panel = find_areas(*screen);
  CHECK(!panel.outliner && panel.properties == lower);
  CHECK(!is_left_column(*screen, panel));
  upper->spacetype = SPACE_OUTLINER;
  CHECK(find_areas(*screen).outliner == upper);

  /* Both halves the same editor: only the one in its normal place counts. */
  upper->spacetype = SPACE_PROPERTIES;
  panel = find_areas(*screen);
  CHECK(!panel.outliner && panel.properties == lower);
  upper->spacetype = lower->spacetype = SPACE_OUTLINER;
  panel = find_areas(*screen);
  CHECK(panel.outliner == upper && !panel.properties);
  lower->spacetype = SPACE_PROPERTIES;

  /* A half on its own over the full height is still a column. */
  clear_area_flags(*screen);
  CHECK(!find_areas(*screen).any());
  screen = build({{SPACE_OUTLINER, 0, 500, 0, 1000}, {SPACE_VIEW3D, 500, 2000, 0, 1000}});
  screen->areabase.first()->flag |= AREA_FLAG_IOS_PANEL;
  CHECK(is_left_column(*screen, find_areas(*screen)));
}

static void case_hidden()
{
  current = "hidden";
  bScreen *screen = build(layouts.at("Animation"));
  ScrArea *first = nullptr, *second = nullptr;
  for (ScrArea &area : screen->areabase) {
    if (area.spacetype == SPACE_VIEW3D) {
      (first ? second : first) = &area;
    }
  }
  CHECK(largest_view3d(*screen) == second);
  CHECK(largest_view3d(*screen, second) == first);

  SpaceLink *older = add_space(*second, SPACE_IMAGE);
  ListBaseT<SpaceLink> spaces = {nullptr, nullptr};
  SpaceLink *outliner = MEM_new<SpaceLink>("space");
  outliner->spacetype = SPACE_OUTLINER;
  outliner->link_flag = SPACE_FLAG_TYPE_WAS_ACTIVE;
  SpaceLink *properties = MEM_new<SpaceLink>("space");
  properties->spacetype = SPACE_PROPERTIES;
  BLI_addtail(&spaces, outliner);
  BLI_addtail(&spaces, properties);
  attach_hidden_spaces(*second, spaces);
  CHECK(spaces.is_empty());
  CHECK(second->spacedata.count() == 4 && count_hidden(*screen) == 2);
  CHECK(outliner->link_flag == SPACE_FLAG_IOS_PANEL_HIDDEN);

  /* "Back to previous editor" reaches the area's own editors only. */
  CHECK(next_own_space(*second->spacedata.first()) == older);
  CHECK(next_own_space(*older) == nullptr);
  CHECK(!move_right_column_to_left(*screen));

  /* The owner is removed: the other viewport takes the editors, the area keeps its own. */
  rescue_hidden_spaces(*screen, *second);
  CHECK(second->spacedata.count() == 2 && first->spacedata.count() == 3);
  CHECK(count_hidden(*screen) == 2);

  /* No other viewport: they stay in the area that is removed. */
  second->spacetype = SPACE_IMAGE;
  rescue_hidden_spaces(*screen, *first);
  CHECK(first->spacedata.count() == 3);

  /* An active editor with the flag is in use, and is not taken. */
  first->spacedata.first()->link_flag |= SPACE_FLAG_IOS_PANEL_HIDDEN;
  ListBaseT<SpaceLink> taken = detach_hidden_spaces(*screen);
  CHECK(taken.count() == 2 && count_hidden(*screen) == 0);
  CHECK(first->spacedata.count() == 1);
  CHECK(pop_space(taken, SPACE_PROPERTIES) == properties && properties->link_flag == 0);
  CHECK(pop_space(taken, SPACE_PROPERTIES) == nullptr);
  CHECK(pop_space(taken, SPACE_OUTLINER) == outliner);
  CHECK(taken.is_empty());
}

int main(int argc, char **argv)
{
  const std::map<std::string, void (*)()> cases = {{"startup", case_startup},
                                                   {"toggle", case_toggle},
                                                   {"width", case_width},
                                                   {"rotate", case_rotate},
                                                   {"identity", case_identity},
                                                   {"hidden", case_hidden}};
  if (argc != 2 || !cases.count(argv[1])) {
    return 2;
  }
  cases.at(argv[1])();
  printf("PASS: %s\n", argv[1]);
  /* Test data is not freed. */
  fflush(stdout);
  _Exit(0);
}
