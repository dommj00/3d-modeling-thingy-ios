/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edscr
 *
 * The sidebar of the 3D view on the iPad, see `ED_sidebar_ios.hh`.
 */

#include "ED_sidebar_ios.hh"

#if OS_IOS

#  include <string>

#  include "BKE_character_mode_ios.hh"
#  include "BKE_context.hh"
#  include "BKE_screen.hh"
#  include "BKE_theme_ios.hh"
#  include "BLI_math_color_c.hh"

#  include "BLI_listbase.hh"
#  include "BLI_rect.hh"
#  include "BLI_string.hh"

#  include "BLT_translation.hh"

#  include "DNA_screen_types.h"
#  include "DNA_space_types.h"
#  include "DNA_userdef_types.h"

#  include "ED_screen.hh"

#  include "GPU_framebuffer.hh"
#  include "GPU_state.hh"

#  include "RNA_access.hh"
#  include "RNA_prototypes.hh"

#  include "UI_interface.hh"
#  include "UI_interface_c.hh"
#  include "UI_interface_icons.hh"
#  include "UI_resources.hh"
#  include "UI_tabs_ios.hh"
#  include "UI_view2d.hh"

#  include "WM_api.hh"
#  include "WM_types.hh"

#  include "screen_layers_panel_ios.hh"

namespace blender {

using namespace sidebar_ios;

static float point_size()
{
  return pixels_per_point(UI_SCALE_FAC);
}

static bool is_right(const ARegion *region)
{
  return RGN_ALIGN_ENUM_FROM_MASK(region->alignment) == RGN_ALIGN_RIGHT;
}

static bool is_sidebar_of_view(const ScrArea *area, const ARegion *region)
{
  /* Not `region->overlap`, which is only set once the area was laid out. */
  return area && area->spacetype == SPACE_VIEW3D && region->regiontype == RGN_TYPE_UI &&
         ED_region_is_overlap(area->spacetype, region->regiontype) &&
         ELEM(RGN_ALIGN_ENUM_FROM_MASK(region->alignment), RGN_ALIGN_LEFT, RGN_ALIGN_RIGHT);
}

/** The smallest width of the open sidebar, in the unit of #ARegion.sizex. */
static short size_min()
{
  return short(std::ceil(float(open_min_width(point_size())) / UI_SCALE_FAC));
}

bool ED_sidebar_is_bars_ios(const ARegion *region)
{
  return region->runtime->sidebar_ios;
}

bool ED_sidebar_tabs_only_ios(const ARegion *region)
{
  return region->runtime->sidebar_ios && region->runtime->sidebar_tabs_only_ios;
}

bool ED_sidebar_of_view_ios(const ScrArea *area, const ARegion *region)
{
  return is_sidebar_of_view(area, region);
}

void ED_sidebar_tabs_only_set_ios(ARegion *region, const bool tabs_only)
{
  region->runtime->sidebar_ios = true;
  region->runtime->sidebar_tabs_only_ios = tabs_only;
}

/* -------------------------------------------------------------------- */
/** \name Placing
 * \{ */

int ED_sidebar_width_ios(const ScrArea *area, const ARegion *region, const int prefsizex)
{
  if (!is_sidebar_of_view(area, region)) {
    return prefsizex;
  }
  if (ED_sidebar_tabs_only_ios(region)) {
    return tabs_width(point_size());
  }
  /* A width too small for the sections is not a choice, files saved with one open normally. */
  if (region->sizey == toolbar_ios::WIDTH_IS_CHOSEN && region->sizex >= size_min()) {
    return int(UI_SCALE_FAC * (float(region->sizex) + 0.5f));
  }
  return open_width(point_size());
}

static int needed_height(const ARegion *region)
{
  const bke::ARegionRuntime &runtime = *region->runtime;
  const int tabs = tabs_height(runtime.sidebar_tabs_num_ios, point_size());
  if (runtime.sidebar_tabs_only_ios) {
    return tabs;
  }
  return std::max(tabs, runtime.sidebar_open_height_ios);
}

void ED_sidebar_place_ios(const ScrArea *area,
                          ARegion *region,
                          const int alignment,
                          rcti *overlap_remainder,
                          const bool is_hidden)
{
  region->runtime->sidebar_ios = is_sidebar_of_view(area, region);
  if (!region->runtime->sidebar_ios || is_hidden || (region->flag & RGN_FLAG_TOO_SMALL)) {
    return;
  }
  const float point = point_size();
  const bool right = alignment == RGN_ALIGN_RIGHT;
  const int width = BLI_rcti_size_x(&region->winrct) + 1;

  /* Beside the toolbar, or at the same distance from the edge as the toolbar. */
  const bool beside = right ? region->winrct.xmax < area->totrct.xmax - 1 :
                              region->winrct.xmin > area->totrct.xmin + 1;
  const int shift = int((beside ? TOOLBAR_GAP : toolbar_ios::GAP) * point);
  region->runtime->sidebar_shift_ios = shift;
  if (right) {
    region->winrct.xmax -= shift;
    region->winrct.xmin = std::max(region->winrct.xmax - width + 1, area->totrct.xmin);
    overlap_remainder->xmax = region->winrct.xmin - 1;
  }
  else {
    region->winrct.xmin += shift;
    region->winrct.xmax = std::min(region->winrct.xmin + width - 1, area->totrct.xmax);
    overlap_remainder->xmin = region->winrct.xmax + 1;
  }

  const int gap = int(toolbar_ios::GAP * point);
  const int top = region->winrct.ymax - gap;
  const int bottom = region->winrct.ymin + gap + ED_keys_reserve_sidebar_ios(area);
  if (top <= bottom) {
    return;
  }
  int height = top - bottom + 1;
  if (region->runtime->sidebar_tabs_num_ios > 0) {
    height = std::min(height, needed_height(region));
  }
  region->winrct.ymax = top;
  region->winrct.ymin = top - height + 1;
}

bool ED_sidebar_zone_only_shows_ios(const ScrArea *area, const ARegion *region)
{
  return is_sidebar_of_view(area, region) &&
         ((region->flag & RGN_FLAG_HIDDEN) || ED_sidebar_tabs_only_ios(region));
}

void ED_sidebar_resize_width_ios(ARegion *region)
{
  if (!region->runtime->sidebar_ios) {
    return;
  }
  /* Dragging it out again after it was hidden on the way shows the tabs, keep it open instead. */
  region->runtime->sidebar_tabs_only_ios = false;
  region->sizex = std::max(region->sizex, size_min());
}

void ED_sidebar_resize_begin_ios(ARegion *region)
{
  if (!region->runtime->sidebar_ios) {
    return;
  }
  region->runtime->sidebar_tabs_only_ios = false;
  region->sizex = short((region->winx > 1 && region->winx > tabs_width(point_size()) ?
                             region->winx :
                             open_width(point_size())) /
                        UI_SCALE_FAC);
  region->sizex = std::max(region->sizex, size_min());
  region->sizey = toolbar_ios::WIDTH_IS_CHOSEN;
}

void ED_sidebar_shown_ios(const ScrArea *area, ARegion *region)
{
  if (is_sidebar_of_view(area, region) && !(region->flag & RGN_FLAG_HIDDEN)) {
    region->runtime->sidebar_ios = true;
    region->runtime->sidebar_tabs_only_ios = true;
  }
}

void ED_sidebar_covered_rect_ios(const ARegion *region, rcti *rect)
{
  if (!region->runtime->sidebar_ios || (region->flag & RGN_FLAG_HIDDEN)) {
    return;
  }
  if (is_right(region)) {
    rect->xmax += region->runtime->sidebar_shift_ios;
  }
  else {
    rect->xmin -= region->runtime->sidebar_shift_ios;
  }
}

static Bars region_bars(const ARegion *region)
{
  const bke::ARegionRuntime &runtime = *region->runtime;
  return bars(region->winx,
              region->winy,
              is_right(region),
              runtime.sidebar_tabs_only_ios,
              tabs_height(runtime.sidebar_tabs_num_ios, point_size()),
              runtime.sidebar_open_height_ios,
              point_size());
}

bool ED_sidebar_contains_ios(const ARegion *region, const int xy[2])
{
  return contains(region_bars(region), xy[0] - region->winrct.xmin, xy[1] - region->winrct.ymin);
}

rcti ED_sidebar_tabs_rect_ios(const ARegion *region)
{
  rcti rect = region_bars(region).tabs;
  BLI_rcti_translate(&rect, region->winrct.xmin, region->winrct.ymin);
  return rect;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Layout
 * \{ */

int ED_sidebar_margin_ios(const ARegion *region, const int margin_other)
{
  if (!region->runtime->sidebar_ios) {
    return margin_other;
  }
  const float point = point_size();
  if (region->runtime->sidebar_tabs_only_ios) {
    return margin(point);
  }
  /* An editor too small for the sidebar lets the sections reach under the tabs, rather than
   * laying them out with a width below the smallest or below zero. */
  return std::min(margin(point),
                  int(BLI_rctf_size_x(&region->v2d.cur)) - int(PANEL_MIN_WIDTH * point));
}

int ED_sidebar_top_ios(const ARegion *region, const int top)
{
  return region->runtime->sidebar_ios ? top - int(TITLE_HEIGHT * point_size()) : top;
}

void ED_sidebar_layout_done_ios(const bContext *C, ARegion *region, const int panels_y)
{
  if (!region->runtime->sidebar_ios) {
    return;
  }
  bke::ARegionRuntime &runtime = *region->runtime;
  /* A finger scrolls both bars, without scroll bars. */
  region->v2d.scroll &= ~(V2D_SCROLL_VERTICAL | V2D_SCROLL_HORIZONTAL);

  int tabs_num = 0;
  for (const PanelCategoryDyn &pc_dyn : runtime.panels_category) {
    UNUSED_VARS(pc_dyn);
    tabs_num++;
  }
  const float aspect = BLI_rctf_size_y(&region->v2d.cur) /
                       float(BLI_rcti_size_y(&region->v2d.mask) + 1);
  int open_height = runtime.sidebar_open_height_ios;
  if (!runtime.sidebar_tabs_only_ios && panels_y < 0 && aspect > 0.0f) {
    const float margin_below = std::max(
        BOTTOM_MARGIN * point_size() - float(UI_PANEL_MARGIN_Y), 0.0f);
    open_height = int(float(-panels_y) / aspect + margin_below);
  }
  if (tabs_num != runtime.sidebar_tabs_num_ios || open_height != runtime.sidebar_open_height_ios)
  {
    runtime.sidebar_tabs_num_ios = tabs_num;
    runtime.sidebar_open_height_ios = open_height;
    ED_area_tag_region_size_update(CTX_wm_area(C), region);
  }
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Drawing
 * \{ */

static void bar_draw(const rcti &rect, const float color[4])
{
  rctf rectf;
  BLI_rctf_init(&rectf,
                float(rect.xmin),
                float(rect.xmax + 1),
                float(rect.ymin),
                float(rect.ymax + 1));
  ui::draw_roundbox_corner_set(ui::CNR_ALL);
  ui::draw_roundbox_4fv(&rectf, true, toolbar_ios::CORNER_RADIUS * point_size(), color);
}

bool ED_sidebar_background_ios(const bContext *C, const ARegion *region)
{
  if (!region->runtime->sidebar_ios) {
    return false;
  }
  ui::view2d_view_restore(C);
  GPU_clear_color(0.0f, 0.0f, 0.0f, 0.0f);

  float back[4];
  ui::theme::get_color_4fv(TH_BACK, back);
  back[3] = 1.0f;
  const Bars shown = region_bars(region);
  bar_draw(shown.tabs, back);
  if (shown.has_panel) {
    bar_draw(shown.panel, back);
  }
  return true;
}

static int tab_icon(const char *category, const int icon)
{
  if (STREQ(category, "Item")) {
    return ICON_IOS_FRAME_SELECTED;
  }
  if (STREQ(category, "Tool")) {
    return ICON_TOOL_SETTINGS;
  }
  if (STREQ(category, "View")) {
    return ICON_IOS_EYE;
  }
  if (STREQ(category, "Animation")) {
    return ICON_IOS_ANIMATION;
  }
  return icon != ICON_NONE ? icon : ICON_PLUGIN;
}

static int tabs_scroll_limit(const ARegion *region)
{
  return std::max(
      tabs_height(region->runtime->sidebar_tabs_num_ios, point_size()) - region->winy, 0);
}

/** The name of the open tab, over the sections that scroll below it. */
static void title_draw(const bContext *C,
                       ARegion *region,
                       const rcti &panel,
                       const char *category)
{
  const float point = point_size();
  const int height = int(TITLE_HEIGHT * point);
  float back[4];
  ui::theme::get_color_4fv(TH_BACK, back);
  back[3] = 1.0f;
  rctf rect;
  BLI_rctf_init(&rect,
                float(panel.xmin),
                float(panel.xmax + 1),
                float(panel.ymax + 1 - height),
                float(panel.ymax + 1));
  ui::draw_roundbox_corner_set(ui::CNR_TOP_LEFT | ui::CNR_TOP_RIGHT);
  ui::draw_roundbox_4fv(&rect, true, toolbar_ios::CORNER_RADIUS * point, back);

  ui::Block *block = block_begin(C, region, "sidebar_title_ios", ui::EmbossType::Emboss);
  tab_title_button_ios(block,
                       IFACE_(category),
                       panel.xmin + int(6.0f * point),
                       int(rect.ymin),
                       BLI_rcti_size_x(&panel) - int(12.0f * point),
                       height);
  /* Sections scrolled below the name are not to be touched through it. */
  ui::block_flag_enable(block, ui::BLOCK_CLIP_EVENTS);
  ui::block_bounds_set_normal(block, 0);
  ui::block_end(C, block);
  ui::block_draw(C, block);
}

bool ED_sidebar_tabs_draw_ios(const bContext *C, ARegion *region, const char *category_id_active)
{
  if (!region->runtime->sidebar_ios) {
    return false;
  }
  bke::ARegionRuntime &runtime = *region->runtime;
  const float point = point_size();
  const Bars shown = region_bars(region);
  const bool tabs_only = runtime.sidebar_tabs_only_ios;
  if (shown.has_panel && category_id_active) {
    title_draw(C, region, shown.panel, category_id_active);
  }

  ui::Block *block = block_begin(C, region, "panel_category_tabs_ios", ui::EmbossType::Emboss);
  PointerRNA ptr = RNA_pointer_create_discrete(
      reinterpret_cast<ID *>(CTX_wm_screen(C)), RNA_Region, region);
  PropertyRNA *prop = RNA_struct_find_property(&ptr, "active_panel_category");

  runtime.sidebar_tabs_scroll_ios = std::clamp(
      runtime.sidebar_tabs_scroll_ios, 0, tabs_scroll_limit(region));
  const int x = shown.tabs.xmin + int((TABS_WIDTH - TAB_WIDTH) / 2.0f * point);
  float top = float(region->winy + runtime.sidebar_tabs_scroll_ios) - PADDING * point;
  for (auto [i, pc_dyn] : runtime.panels_category.enumerate()) {
    ui::Button *but = uiDefIconTextButR_prop(block,
                                             ui::ButtonType::Row,
                                             tab_icon(pc_dyn.idname, pc_dyn.icon),
                                             IFACE_(pc_dyn.idname),
                                             x,
                                             int(top - TAB_HEIGHT * point),
                                             int(TAB_WIDTH * point),
                                             int(TAB_HEIGHT * point),
                                             &ptr,
                                             prop,
                                             -1,
                                             0,
                                             i,
                                             "");
    ui::button_sidebar_tab_set_ios(but);
    const bool is_shown = !tabs_only && category_id_active &&
                          STREQ(pc_dyn.idname, category_id_active);
    ui::button_func_pushed_state_set(but, [is_shown](const ui::Button &) { return is_shown; });
    ui::button_func_set(but, [is_shown](bContext &C) {
      ARegion *region = CTX_wm_region(&C);
      ScrArea *area = CTX_wm_area(&C);
      /* The open tab goes back to only the tabs. */
      region->runtime->sidebar_tabs_only_ios = is_shown;
      if (!is_shown) {
        ui::view2d_offset(&region->v2d, -1.0f, 1.0f);
        screen_layers_panel_region_shown_ios(&C, area, region);
      }
      ED_area_tag_region_size_update(area, region);
      ED_region_tag_redraw(region);
      ED_region_tag_refresh_ui(region);
    });
    top -= (TAB_HEIGHT + TAB_GAP) * point;
  }

  ui::Button *hide = uiDefIconButO(block,
                                   ui::ButtonType::But,
                                   "SCREEN_OT_region_toggle",
                                   wm::OpCallContext::InvokeRegionWin,
                                   is_right(region) ? ICON_IOS_CHEVRON_RIGHT :
                                                      ICON_IOS_CHEVRON_LEFT,
                                   x,
                                   int(top - HIDE_HEIGHT * point),
                                   int(TAB_WIDTH * point),
                                   int(HIDE_HEIGHT * point),
                                   TIP_("Hide the sidebar"));
  RNA_enum_set(ui::button_operator_ptr_ensure(hide), "region_type", RGN_TYPE_UI);

  ui::block_end(C, block);
  ui::block_draw(C, block);
  return true;
}

bool ED_sidebar_covers_sections_ios(const ARegion *region, const int xy[2])
{
  if (!region->runtime->sidebar_ios) {
    return false;
  }
  if (ED_sidebar_on_tabs_ios(region, xy)) {
    return true;
  }
  const Bars shown = region_bars(region);
  const int y = xy[1] - region->winrct.ymin;
  return shown.has_panel && inside(shown.panel, xy[0] - region->winrct.xmin, y) &&
         y > shown.panel.ymax - int(TITLE_HEIGHT * point_size());
}

bool ED_sidebar_on_tabs_ios(const ARegion *region, const int xy[2])
{
  return region->runtime->sidebar_ios && inside(ED_sidebar_tabs_rect_ios(region), xy[0], xy[1]);
}

bool ED_sidebar_tabs_can_scroll_ios(const ARegion *region, const int xy[2])
{
  return ED_sidebar_on_tabs_ios(region, xy) && tabs_scroll_limit(region) > 0;
}

void ED_sidebar_tabs_scroll_ios(ARegion *region, const int pixels)
{
  region->runtime->sidebar_tabs_scroll_ios = std::clamp(
      region->runtime->sidebar_tabs_scroll_ios + pixels, 0, tabs_scroll_limit(region));
  ED_region_tag_redraw(region);
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Arrow and Hidden Tabs
 * \{ */

bool ED_sidebar_arrow_ios(const ScrArea *area, const ARegion *region, AZone *az)
{
  if (!is_sidebar_of_view(area, region)) {
    return false;
  }
  const float point = point_size();
  const int width = int(ARROW_WIDTH * point);
  if (is_right(region)) {
    az->x1 = region->winrct.xmin - width;
    az->x2 = region->winrct.xmin + 1;
  }
  else {
    az->x1 = region->winrct.xmax - 1;
    az->x2 = region->winrct.xmax + width;
  }
  /* Below the top of the toolbar, as far as it is below the headers. */
  az->y2 = region->winrct.ymax - int(ARROW_TOP * point);
  az->y1 = az->y2 - int(ARROW_HEIGHT * point);
  BLI_rcti_init(&az->rect, az->x1, az->x2, az->y1, az->y2);
  return true;
}

bool ED_sidebar_arrow_draw_ios(const ScrArea *area, const ARegion *region, const AZone *az)
{
  if (!is_sidebar_of_view(area, region)) {
    return false;
  }
  const float point = point_size();
  const bool right = is_right(region);
  GPU_blend(GPU_BLEND_ALPHA);
  /* Not from the theme: this is drawn with the theme of the viewport, where the background is
   * that of the 3D view. */
  uchar solid[3];
  bke::theme_ios::set_rgb(solid, bke::theme_ios::BACKGROUND);
  float back[4];
  rgb_uchar_to_float(back, solid);
  back[3] = 1.0f;
  rctf rect;
  BLI_rctf_init(&rect, float(az->x1), float(az->x2), float(az->y1), float(az->y2));
  ui::draw_roundbox_corner_set(right ? (ui::CNR_TOP_LEFT | ui::CNR_BOTTOM_LEFT) :
                                       (ui::CNR_TOP_RIGHT | ui::CNR_BOTTOM_RIGHT));
  ui::draw_roundbox_4fv(&rect, true, 10.0f * point, back);
  const float size = 16.0f * point;
  uchar color[4] = {0, 0, 0, 255};
  bke::theme_ios::set_rgb(color, bke::theme_ios::TEXT_SECONDARY);
  ui::icon_draw_ex((rect.xmin + rect.xmax - size) / 2.0f,
                   (rect.ymin + rect.ymax - size) / 2.0f,
                   right ? ICON_IOS_CHEVRON_LEFT : ICON_IOS_CHEVRON_RIGHT,
                   float(ICON_DEFAULT_HEIGHT) / size,
                   1.0f,
                   0.0f,
                   color,
                   false,
                   UI_NO_ICON_OVERLAY_TEXT);
  GPU_blend(GPU_BLEND_NONE);
  return true;
}

int ED_sidebar_gizmo_room_ios(const ScrArea *area)
{
  const ARegion *region = area ? BKE_area_find_region_type(area, RGN_TYPE_UI) : nullptr;
  if (!region || !is_sidebar_of_view(area, region) || !is_right(region) ||
      !(region->flag & RGN_FLAG_HIDDEN))
  {
    return 0;
  }
  return int(ARROW_WIDTH * point_size());
}

bool ED_sidebar_category_hidden_ios(const char *category)
{
  return BKE_character_mode_enabled_ios() && STREQ(category, "Animation");
}

const char *ED_sidebar_category_ios(const ARegion *region)
{
  if (!region->runtime->sidebar_ios) {
    return nullptr;
  }
  /* Only what is shown changes, the list of chosen tabs is saved in the file and stays. */
  const PanelCategoryStack *chosen = region->panels_category_active.first();
  if (!chosen || !ED_sidebar_category_hidden_ios(chosen->idname)) {
    return nullptr;
  }
  const PanelCategoryDyn *first = region->runtime->panels_category.first();
  return first ? first->idname : nullptr;
}

/** \} */

}  // namespace blender

#endif /* OS_IOS */
