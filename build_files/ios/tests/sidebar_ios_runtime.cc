/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* The layout of the regions of a 3D view as `area.cc` does it, with the real placing of the toolbar
 * and sidebar, their hit testing and the choice of the shown tab. The rest of Blender is missing,
 * a case that needs more of it fails with the name. */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "area.cc"

#ifndef BEFORE_STEP_10
#  include "ED_sidebar_ios.hh"
#endif
#include "ED_toolbar_ios.hh"

#define CHECK(expr) \
  do { \
    if (!(expr)) { \
      printf("FAIL line %d: %s\n", __LINE__, #expr); \
      std::exit(1); \
    } \
  } while (0)

extern "C" void test_missing(const char *name)
{
  printf("FAIL: %s is needed by the test\n", name);
  std::exit(1);
}

void _BLI_assert_print_pos(const char *file, const int line, const char *, const char *id)
{
  printf("FAIL assert %s %d %s\n", file, line, id);
}
void _BLI_assert_print_extra(const char *text)
{
  printf("%s\n", text);
}
void _BLI_assert_print_backtrace() {}
void _BLI_assert_unreachable_print(const char *, const int, const char *) {}
void _BLI_assert_abort()
{
  std::exit(1);
}

namespace blender {

UserDef U = {};
static bool character_mode = false;

bool BKE_character_mode_enabled_ios()
{
  return character_mode;
}
bool BKE_regiontype_uses_category_tabs(const ARegionType *type)
{
  return type->regionid == RGN_TYPE_UI;
}
int ED_buttons_tabs_grid_height_ios(const ScrArea *, const ARegion *)
{
  return 0;
}
/* No file screen in these cases. */
void ED_file_screen_region_size_ios(const ScrArea *, const ARegion *, int *, int *) {}
bool ED_file_screen_region_overlap_ios(const ScrArea *, const ARegion *) { return false; }
bool ED_file_screen_area_ios(const ScrArea *) { return false; }
int ED_outliner_header_height_ios(const ScrArea *, const ARegion *)
{
  return 0;
}
int ED_icon_bar_region_height_ios(const ScrArea *)
{
  return 0;
}

/* A 3D view as wide and high as on an iPad in portrait, one pixel for a point. */
static constexpr int WIDTH = 820, HEIGHT = 1100;
static ScrArea *area;
static ARegion *tools, *sidebar, *window;

ScrArea *CTX_wm_area(const bContext *)
{
  return area;
}

static ARegion *region_new(const int type, const int alignment)
{
  ARegion *region = MEM_new<ARegion>(__func__);
  region->runtime = static_cast<bke::ARegionRuntime *>(calloc(1, sizeof(bke::ARegionRuntime)));
  region->runtime->type = static_cast<ARegionType *>(calloc(1, sizeof(ARegionType)));
  region->runtime->type->regionid = type;
  region->regiontype = eRegion_Type(type);
  region->alignment = eRegion_Alignment(alignment);
  region->flag = eRegion_Flag(0);
  region->v2d.mask = {0, 0, 0, 0};
  region->v2d.flag = V2D_IS_INIT;
  BLI_addtail(&area->regionbase, region);
  return region;
}

static void build(const float interface_scale)
{
  U.scale_factor = toolbar_ios::SCREEN_POINTS * interface_scale;
  U.pixelsize = 1.0f;
  U.widget_unit = 20;
  U.uiflag2 |= USER_REGION_OVERLAP;
  area = MEM_new<ScrArea>(__func__);
  area->spacetype = SPACE_VIEW3D;
  area->totrct = {0, WIDTH - 1, 0, HEIGHT - 1};
  tools = region_new(RGN_TYPE_TOOLS, RGN_ALIGN_RIGHT);
  tools->runtime->type->prefsizex = 72;
  tools->runtime->toolbar_content_height_ios = 500;
  sidebar = region_new(RGN_TYPE_UI, RGN_ALIGN_RIGHT);
  sidebar->runtime->type->prefsizex = 280;
  /* As a desktop file has it. */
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
  /* The views are one to one with the pixels. */
  for (ARegion &region : area->regionbase) {
    region.v2d.mask = {0, region.winx - 1, 0, region.winy - 1};
    region.v2d.cur = {0, float(region.winx), float(-region.winy), 0};
    region.v2d.tot = region.v2d.cur;
  }
}

static bool rect_is(const rcti &rect, const int xmin, const int ymin, const int w, const int h)
{
  if (rect.xmin == xmin && rect.ymin == ymin && BLI_rcti_size_x(&rect) + 1 == w &&
      BLI_rcti_size_y(&rect) + 1 == h)
  {
    return true;
  }
  printf("is x %d y %d w %d h %d\n",
         rect.xmin,
         rect.ymin,
         BLI_rcti_size_x(&rect) + 1,
         BLI_rcti_size_y(&rect) + 1);
  return false;
}

static void print_rect(const char *name, const ARegion *region)
{
  printf("%s: x %d, %d wide, %d high, ends %d above the bottom\n",
         name,
         region->winrct.xmin,
         region->winx,
         region->winy,
         region->winrct.ymin);
}

#ifndef BEFORE_STEP_10

static bool touches(const int x, const int y)
{
  const int xy[2] = {x, y};
  const bool contains = ED_region_contains_xy(sidebar, xy);
  CHECK(contains == ED_region_overlap_isect_xy(sidebar, xy));
  return contains;
}

static void saved_is_as_before()
{
  CHECK(sidebar->sizex == 280 && sidebar->sizey == 600);
  CHECK(sidebar->flag == 0);
}

static void case_bars()
{
  build(1.0f);
  /* What the sidebar's own layout reports: four tabs, and two short sections. */
  sidebar->runtime->sidebar_tabs_num_ios = 4;
  sidebar->runtime->sidebar_open_height_ios = 300;
  layout();
  print_rect("toolbar", tools);
  print_rect("sidebar", sidebar);
  CHECK(ED_sidebar_is_bars_ios(sidebar));
  CHECK(rect_is(tools->winrct, 740, HEIGHT - 8 - 500, 72, 500));
  /* 6 left of the toolbar, its top edge, 288 + 6 + 64 wide, as high as the sections. */
  CHECK(rect_is(sidebar->winrct, 376, HEIGHT - 8 - 300, 358, 300));
  CHECK(sidebar->winrct.ymax == tools->winrct.ymax);
  saved_is_as_before();

  const int top = sidebar->winrct.ymax;
  const rcti tabs = ED_sidebar_tabs_rect_ios(sidebar);
  CHECK(rect_is(tabs, 670, top - 259, 64, 260));
  CHECK(touches(670, top) && touches(733, top - 259) && touches(376, top - 299));
  CHECK(touches(663, top - 100));
  /* Between the bars, below the tabs and below the settings is the view. */
  CHECK(!touches(664, top - 100) && !touches(669, top - 100));
  CHECK(!touches(700, top - 260) && !touches(400, top - 300));
  CHECK(!touches(737, top - 10) && !touches(375, top - 10));
  rcti gutter;
  CHECK(ED_region_panel_category_gutter_calc_rect(sidebar, &gutter));
  CHECK(gutter.xmin == tabs.xmin && gutter.ymin == tabs.ymin);

  /* More sections than fit: the bar ends 8 above the bottom and scrolls. */
  sidebar->runtime->sidebar_open_height_ios = 3000;
  layout();
  CHECK(rect_is(sidebar->winrct, 376, 8, 358, HEIGHT - 16));
  saved_is_as_before();

  /* Only the tabs. */
  ED_sidebar_tabs_only_set_ios(sidebar, true);
  layout();
  print_rect("only the tabs", sidebar);
  CHECK(rect_is(sidebar->winrct, 670, HEIGHT - 8 - 260, 64, 260));
  CHECK(touches(670, top) && !touches(669, top) && !touches(700, top - 260));
  saved_is_as_before();

  /* The gizmos stay clear of the bars and the gap to the toolbar. */
  rcti covered = sidebar->winrct;
  ED_sidebar_covered_rect_ios(sidebar, &covered);
  CHECK(covered.xmax == tools->winrct.xmin - 1);
}

static void case_keys()
{
  build(1.0f);
  sidebar->runtime->sidebar_tabs_num_ios = 4;
  sidebar->runtime->sidebar_open_height_ios = 3000;
  tools->runtime->toolbar_content_height_ios = 3000;
  layout();
  print_rect("toolbar without the button", tools);
  CHECK(tools->winrct.ymin == 8);

  int window_a = 0;
  CHECK(ED_keys_reserve_set_ios(&window_a, area, 76, 0));
  CHECK(!ED_keys_reserve_set_ios(&window_a, area, 76, 0));
  layout();
  print_rect("toolbar above the button", tools);
  print_rect("sidebar, panel closed", sidebar);
  /* 8 above the button, which is 68 high and 8 from the bottom. */
  CHECK(tools->winrct.ymin == 8 + 68 + 8);
  CHECK(sidebar->winrct.ymin == 8);

  CHECK(ED_keys_reserve_set_ios(&window_a, area, 76, 146));
  layout();
  print_rect("sidebar, panel open", sidebar);
  CHECK(sidebar->winrct.ymin == 8 + 138 + 8);
  CHECK(tools->winrct.ymin == 84);
  CHECK(ED_keys_reserve_set_ios(&window_a, area, 0, 0));
}

static void case_scales()
{
  for (const float scale : {0.8f, 1.0f, 1.5f}) {
    build(scale);
    sidebar->runtime->sidebar_tabs_num_ios = 4;
    sidebar->runtime->sidebar_open_height_ios = int(300 * scale);
    layout();
    const rcti tabs = ED_sidebar_tabs_rect_ios(sidebar);
    CHECK(tabs.xmax < tools->winrct.xmin);
    CHECK(abs((tools->winrct.xmin - 1 - tabs.xmax) - int(6 * scale)) <= 1);
    CHECK(abs(BLI_rcti_size_x(&tabs) + 1 - int(64 * scale)) <= 1);
    CHECK(sidebar->winrct.ymax == tools->winrct.ymax);
    CHECK(!touches(tabs.xmin, tabs.ymin - 1) && touches(tabs.xmin, tabs.ymin));
    saved_is_as_before();
  }
}

/* Only dragging its edge on the iPad changes what is saved. */
static void case_width()
{
  build(1.0f);
  layout();
  saved_is_as_before();
  ED_sidebar_tabs_only_set_ios(sidebar, true);
  layout();
  saved_is_as_before();
  ED_sidebar_resize_begin_ios(sidebar);
  CHECK(sidebar->sizey == toolbar_ios::WIDTH_IS_CHOSEN && !ED_sidebar_tabs_only_ios(sidebar));
  CHECK(sidebar->sizex > 0);
  /* A chosen width is used again, and stays in the file as it was chosen. */
  sidebar->sizex = 300;
  layout();
  CHECK(sidebar->winx == int(U.scale_factor * 300.5f));
  CHECK(sidebar->sizex == 300 && sidebar->sizey == toolbar_ios::WIDTH_IS_CHOSEN);
  /* One too narrow for the sections, as saved by an earlier build, opens at the normal width. */
  sidebar->sizex = 1;
  layout();
  CHECK(sidebar->winx > int(U.scale_factor * 250.0f));
}

static void case_lists_are_not_toolbars()
{
  /* The folder list of a File Browser and the data sets of the spreadsheet are lists, as wide as
   * they were made, not as a toolbar. */
  for (const int spacetype : {SPACE_FILE, SPACE_SPREADSHEET}) {
    build(1.0f);
    area->spacetype = spacetype;
    tools->overlap = false;
    tools->sizex = 240;
    layout();
    print_rect("list", tools);
    CHECK(tools->winx >= 240);
  }
  /* The toolbars keep theirs. */
  for (const int spacetype : {SPACE_VIEW3D, SPACE_IMAGE, SPACE_NODE, SPACE_SEQ, SPACE_CLIP}) {
    build(1.0f);
    area->spacetype = spacetype;
    tools->sizex = 240;
    layout();
    CHECK(tools->winx < 200);
  }
}

static void category_add(const char *name)
{
  PanelCategoryDyn *pc_dyn = static_cast<PanelCategoryDyn *>(calloc(1, sizeof(PanelCategoryDyn)));
  strcpy(pc_dyn->idname, name);
  BLI_addtail(&sidebar->runtime->panels_category, pc_dyn);
}

static void case_character_mode()
{
  build(1.0f);
  layout();
  PanelCategoryStack *chosen = static_cast<PanelCategoryStack *>(
      calloc(1, sizeof(PanelCategoryStack)));
  strcpy(chosen->idname, "Animation");
  BLI_addtail(&sidebar->panels_category_active, chosen);
  category_add("Item");
  category_add("Animation");
  CHECK(std::string(ui::panel_category_active_get(sidebar, true)) == "Animation");
  /* Character Mode: the tab is hidden, the first one is shown, what is saved stays. */
  character_mode = true;
  CHECK(ED_sidebar_category_hidden_ios("Animation") && !ED_sidebar_category_hidden_ios("Item"));
  BLI_remlink(&sidebar->runtime->panels_category, sidebar->runtime->panels_category.last());
  CHECK(std::string(ui::panel_category_active_get(sidebar, true)) == "Item");
  CHECK(sidebar->panels_category_active.first() == chosen && !chosen->next);
  CHECK(std::string(chosen->idname) == "Animation");
  character_mode = false;
  category_add("Animation");
  CHECK(std::string(ui::panel_category_active_get(sidebar, true)) == "Animation");
}

static void case_hidden_and_arrow()
{
  build(1.0f);
  layout();
  sidebar->flag |= RGN_FLAG_HIDDEN;
  layout();
  AZone az = {};
  az.edge = AE_RIGHT_TO_TOPLEFT;
  region_azone_tab_plus(area, &az, sidebar);
  CHECK(az.x2 - az.x1 == 28 + 1 && az.y2 - az.y1 == 44);
  /* Shown again by the arrow or the View menu: only the tabs. */
  sidebar->flag &= ~RGN_FLAG_HIDDEN;
  ED_sidebar_shown_ios(area, sidebar);
  CHECK(ED_sidebar_tabs_only_ios(sidebar));
}

/* A file is opened with the panel there, before anything was placed. */
static void case_file_load()
{
  build(1.0f);
  CHECK(ED_sidebar_of_view_ios(area, sidebar));
  CHECK(!ED_sidebar_of_view_ios(area, tools));
  ED_sidebar_tabs_only_set_ios(sidebar, true);
  sidebar->runtime->sidebar_tabs_num_ios = 4;
  layout();
  CHECK(sidebar->winx == 64 && ED_sidebar_is_bars_ios(sidebar));
  saved_is_as_before();
}

/* The open bar is as high as what the panel layout reports to have filled. */
static void case_content_height()
{
  build(1.0f);
  layout();
  for (const char *name : {"Item", "Tool", "View", "Animation"}) {
    category_add(name);
  }
  bContext *C = nullptr;
  for (const int filled : {150, 420}) {
    ED_sidebar_layout_done_ios(C, sidebar, -filled);
    layout();
    printf("sections end %d below the top, open bar %d high\n", filled, sidebar->winy);
    CHECK(sidebar->winy == std::max(filled + 8 - int(UI_PANEL_MARGIN_Y), 260));
  }
}

#endif

static void case_measure()
{
  build(1.0f);
  sidebar->runtime->type->prefsizex = 280;
  tools->runtime->toolbar_content_height_ios = 3000;
  layout();
  print_rect("toolbar", tools);
  print_rect("sidebar", sidebar);
}

}  // namespace blender

int main(int argc, char **argv)
{
  using namespace blender;
  const std::string name = argc == 2 ? argv[1] : "";
  const std::pair<const char *, void (*)()> cases[] = {
#ifndef BEFORE_STEP_10
      {"bars", case_bars},
      {"keys", case_keys},
      {"scales", case_scales},
      {"width", case_width},
      {"lists_are_not_toolbars", case_lists_are_not_toolbars},
      {"character_mode", case_character_mode},
      {"hidden_and_arrow", case_hidden_and_arrow},
      {"file_load", case_file_load},
      {"content_height", case_content_height},
#endif
      {"measure", case_measure},
  };
  for (const auto &[case_name, run] : cases) {
    if (name == case_name) {
      run();
      printf("PASS: %s\n", argv[1]);
      std::fflush(stdout);
      std::_Exit(0);
    }
  }
  return 1;
}
