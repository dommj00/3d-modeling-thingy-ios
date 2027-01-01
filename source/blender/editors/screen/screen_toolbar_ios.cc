/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edscr
 *
 * The toolbar on the iPad, see `ED_toolbar_ios.hh`.
 */

#include "ED_toolbar_ios.hh"

#if OS_IOS

#  include <algorithm>
#  include <cmath>

#  include "BKE_context.hh"
#  include "BKE_screen.hh"

#  include "BLI_listbase_iterator.hh"
#  include "BLI_rect.hh"

#  include "DNA_space_types.h"
#  include "DNA_userdef_types.h"

#  include "ED_screen.hh"

#  include "GPU_framebuffer.hh"

#  include "UI_interface.hh"
#  include "UI_interface_c.hh"
#  include "UI_resources.hh"
#  include "UI_view2d.hh"

namespace blender {

using namespace toolbar_ios;

static int gap_pixels()
{
  return int(points_to_units(GAP) * UI_SCALE_FAC);
}

struct KeysReserve {
  const void *window = nullptr;
  const ScrArea *area = nullptr;
  int toolbar = 0;
  int sidebar = 0;
};
/** One for each window, an iPad has few of them. */
static KeysReserve keys_reserves[8];

static const KeysReserve *keys_reserve_of(const ScrArea *area)
{
  for (const KeysReserve &reserve : keys_reserves) {
    if (area && reserve.area == area) {
      return &reserve;
    }
  }
  return nullptr;
}

int ED_keys_reserve_toolbar_ios(const ScrArea *area)
{
  const KeysReserve *reserve = keys_reserve_of(area);
  return reserve ? reserve->toolbar : 0;
}

int ED_keys_reserve_sidebar_ios(const ScrArea *area)
{
  const KeysReserve *reserve = keys_reserve_of(area);
  return reserve ? reserve->sidebar : 0;
}

bool ED_keys_reserve_set_ios(const void *window,
                             const ScrArea *area,
                             const int toolbar,
                             const int sidebar)
{
  KeysReserve *entry = nullptr;
  for (KeysReserve &reserve : keys_reserves) {
    if (reserve.window == window) {
      entry = &reserve;
      break;
    }
    if (entry == nullptr && reserve.window == nullptr) {
      entry = &reserve;
    }
  }
  if (entry == nullptr) {
    entry = &keys_reserves[0];
  }
  const bool changed = entry->area != area || entry->toolbar != toolbar ||
                       entry->sidebar != sidebar;
  *entry = {window, area, toolbar, sidebar};
  return changed;
}

/* -------------------------------------------------------------------- */
/** \name Placing
 * \{ */

bool ED_toolbar_is_bar_ios(const ARegion *region)
{
  return region->regiontype == RGN_TYPE_TOOLS && region->overlap &&
         ELEM(RGN_ALIGN_ENUM_FROM_MASK(region->alignment), RGN_ALIGN_LEFT, RGN_ALIGN_RIGHT);
}

int ED_toolbar_width_ios(const ScrArea *area, const ARegion *region, const int prefsizex)
{
  /* The folder list of the File Browser and the data sets of the spreadsheet are lists. */
  if (region->regiontype != RGN_TYPE_TOOLS ||
      ELEM(area->spacetype, SPACE_FILE, SPACE_SPREADSHEET))
  {
    return prefsizex;
  }
  const int width = region->sizex > 1 ? shown_width(region->sizex, region->sizey) : WIDTH;
  return int(UI_SCALE_FAC * (float(width) + 0.5f));
}

void ED_toolbar_resize_begin_ios(ARegion *region)
{
  if (region->regiontype == RGN_TYPE_TOOLS) {
    region->sizex = short(shown_width(region->sizex, region->sizey));
    region->sizey = WIDTH_IS_CHOSEN;
  }
}

void ED_toolbar_place_ios(const ScrArea *area,
                          ARegion *region,
                          const int alignment,
                          rcti *overlap_remainder)
{
  if (!ED_toolbar_is_bar_ios(region) || (region->flag & RGN_FLAG_TOO_SMALL)) {
    return;
  }
  const bool is_right = alignment == RGN_ALIGN_RIGHT;
  const int gap = gap_pixels();
  if (BLI_rcti_size_x(overlap_remainder) <= gap) {
    return;
  }
  rcti strip = region->winrct;
  /* Above the Keys button. */
  strip.ymin = std::min(strip.ymin + ED_keys_reserve_toolbar_ios(area), strip.ymax);
  region->winrct = bar_rect(
      strip, is_right, gap, region->runtime->toolbar_content_height_ios);
  if (is_right) {
    overlap_remainder->xmax -= gap;
  }
  else {
    overlap_remainder->xmin += gap;
  }
}

void ED_toolbar_covered_rect_ios(const ARegion *region, rcti *rect)
{
  if (!ED_toolbar_is_bar_ios(region)) {
    return;
  }
  if (RGN_ALIGN_ENUM_FROM_MASK(region->alignment) == RGN_ALIGN_RIGHT) {
    rect->xmax += gap_pixels();
  }
  else {
    rect->xmin -= gap_pixels();
  }
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Drawing
 * \{ */

int ED_toolbar_panel_space_ios(const PanelType *pt, const int space)
{
  if (!pt || pt->region_type != RGN_TYPE_TOOLS || !(pt->flag & PANEL_TYPE_NO_HEADER)) {
    return space;
  }
  return int(points_to_units((BAR_WIDTH - BUTTON_WIDTH) / 2.0f) * UI_SCALE_FAC);
}

static float region_aspect(const ARegion *region)
{
  return BLI_rctf_size_y(&region->v2d.cur) / float(BLI_rcti_size_y(&region->v2d.mask) + 1);
}

/** Runs before the sizes of regions are updated, and they are drawn after that. */
static void toolbar_layout(const bContext *C, ARegion *region)
{
  ScrArea *area = CTX_wm_area(C);
  wm::OpCallContext op_context = wm::OpCallContext::InvokeRegionWin;
  const char *mode_contexts[] = {nullptr, nullptr};
  const char **contexts = nullptr;
  /* As in the drawing functions of these editors. */
  if (area->spacetype == SPACE_VIEW3D) {
    mode_contexts[0] = CTX_data_mode_string(C);
    contexts = mode_contexts;
  }
  else if (area->spacetype == SPACE_SEQ && BKE_area_find_region_type(area, RGN_TYPE_PREVIEW)) {
    op_context = wm::OpCallContext::InvokeRegionPreview;
  }
  ED_region_panels_layout_ex(
      C, region, &region->runtime->type->paneltypes, op_context, contexts, nullptr);

  if (!ED_toolbar_is_bar_ios(region)) {
    return;
  }
  /* The panel layout turns the scroll bar on every time. A finger scrolls the bar. */
  region->v2d.scroll &= ~V2D_SCROLL_VERTICAL;
  /* Not `v2d.tot`, that is larger while it is scrolled. */
  int bottom = 0;
  for (const Panel &panel : region->panels) {
    if (ui::panel_is_active(&panel)) {
      bottom = std::min(bottom, panel.ofsy);
    }
  }
  const float aspect = region_aspect(region);
  const int height = aspect > 0.0f ? int(std::ceil(float(-bottom) / aspect)) : 0;
  if (height > 0 && height != region->runtime->toolbar_content_height_ios) {
    region->runtime->toolbar_content_height_ios = height;
    ED_area_tag_region_size_update(area, region);
  }
}

static void toolbar_draw(const bContext *C, ARegion *region)
{
  View2D *v2d = &region->v2d;
  if (ED_toolbar_is_bar_ios(region) && v2d->cur.ymax < 0.0f &&
      region->runtime->toolbar_content_height_ios <= region->winy)
  {
    /* It was scrolled while there were more tools, or while the iPad was held differently. */
    BLI_rctf_translate(&v2d->cur, 0.0f, -v2d->cur.ymax);
    ui::view2d_totRect_set(
        v2d, int(BLI_rctf_size_x(&v2d->tot)), int(-BLI_rctf_size_y(&v2d->cur)));
  }
  ED_region_panels_draw(C, region);
}

void ED_toolbar_regiontype_ios(ARegionType *art)
{
  art->layout = toolbar_layout;
  art->draw = toolbar_draw;
}

bool ED_toolbar_background_ios(const bContext *C, const ARegion *region, const int colorid)
{
  if (!ED_toolbar_is_bar_ios(region)) {
    return false;
  }
  ui::view2d_view_restore(C);
  GPU_clear_color(0.0f, 0.0f, 0.0f, 0.0f);

  float back[4];
  ui::theme::get_color_4fv(colorid, back);
  rctf rect;
  BLI_rctf_init(&rect, 0.0f, float(region->winx), 0.0f, float(region->winy));
  ui::draw_roundbox_corner_set(ui::CNR_ALL);
  ui::draw_roundbox_4fv(&rect, true, points_to_units(CORNER_RADIUS) * UI_SCALE_FAC, back);
  return true;
}

/** \} */

}  // namespace blender

#endif /* OS_IOS */
