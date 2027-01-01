/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * What the iPad's number pad and the bar above its keyboard are told about the field being edited:
 * where it is, what holds it, what to keep clear of and what it is called. See
 * `GHOST_IOSNumberPad.hh`.
 */

#include "BLI_listbase.hh"
#include "BLI_rect.hh"

#include "BKE_context.hh"
#include "BKE_screen.hh"

#include "WM_api.hh"
#include "WM_types.hh"

#include "DNA_screen_types.h"
#include "DNA_userdef_types.h"
#include "DNA_windowmanager_types.h"

#include "ED_screen.hh"
#include "ED_sidebar_ios.hh"

#include "RNA_access.hh"

#include "GHOST_IOSNumberPad.hh"

#include "interface_intern.hh"

namespace blender::ui {

/** Set by Tab, taken by the field it goes to. */
static bool g_from_tab = false;

void number_pad_tab_ios()
{
  g_from_tab = true;
}

static void copy_rect(
    float r_rect[4], const float xmin, const float ymin, const float xmax, const float ymax)
{
  r_rect[0] = xmin;
  r_rect[1] = ymin;
  r_rect[2] = xmax;
  r_rect[3] = ymax;
}

/** The gizmo and buttons of the largest 3D view, placed as `view3d_gizmo_navigate.cc` does. */
static void navigation_rect(const bScreen *screen, float r_rect[4])
{
  const ScrArea *view = nullptr;
  for (const ScrArea &area : screen->areabase) {
    if (area.spacetype == SPACE_VIEW3D &&
        (view == nullptr || area.winx * area.winy > view->winx * view->winy))
    {
      view = &area;
    }
  }
  ARegion *region = view ? BKE_area_find_region_type(view, RGN_TYPE_WINDOW) : nullptr;
  if (region == nullptr || (U.uiflag & USER_SHOW_GIZMO_NAVIGATE) == 0) {
    return;
  }
  const rcti *visible = ED_region_visible_rect(region);
  const int right = region->winrct.xmin + visible->xmax - ED_sidebar_gizmo_room_ios(view);
  const int top = region->winrct.ymin + visible->ymax;
  const float gizmo = U.gizmo_size_navigate_v3d;
  const float offset = UI_SCALE_FAC * (10.0f + gizmo / 2.0f);
  const float button = (28.0f + 2.0f) * UI_SCALE_FAC;
  /* The rotate gizmo, then four buttons below it. */
  const float lowest = top - offset * 2.2f - button * 3.5f;
  copy_rect(r_rect, right - offset - gizmo * UI_SCALE_FAC / 2.0f, lowest, right, top);
}

static std::string field_name(const Button *but)
{
  if (but->rnaprop == nullptr) {
    return but->drawstr;
  }
  std::string name = RNA_property_ui_name(but->rnaprop);
  if (RNA_property_array_check(but->rnaprop) && but->rnaindex >= 0) {
    const char item = RNA_property_array_item_char(but->rnaprop, but->rnaindex);
    if (item != '\0') {
      name += ' ';
      name += item;
    }
  }
  return name;
}

static GHOST_IOSFieldInfo field_info(const wmWindow *win,
                                     const ARegion *region,
                                     const Block *block,
                                     const Button *but)
{
  GHOST_IOSFieldInfo info;
  rctf rect;
  block_to_window_rctf(region, block, &rect, &but->rect);
  copy_rect(info.field, rect.xmin, rect.ymin, rect.xmax, rect.ymax);

  const ScrArea *area = nullptr;
  const bScreen *screen = WM_window_get_active_screen(win);
  for (const ScrArea &other : screen->areabase) {
    if (BLI_findindex(&other.regionbase, region) != -1) {
      area = &other;
    }
  }
  if (region->regiontype == RGN_TYPE_TEMPORARY) {
    /* A menu or dialog: its own frame, not the shadow around it. */
    block_to_window_rctf(region, block, &rect, &block->rect);
    copy_rect(info.holder, rect.xmin, rect.ymin, rect.xmax, rect.ymax);
  }
  else {
    const rcti &holder = region->winrct;
    copy_rect(info.holder, holder.xmin, holder.ymin, holder.xmax, holder.ymax);
    /* The top bar is no header, but its one region is a bar all the same. */
    info.bar = ELEM(region->regiontype, RGN_TYPE_HEADER, RGN_TYPE_TOOL_HEADER, RGN_TYPE_FOOTER) ||
               (area == nullptr || ELEM(area->spacetype, SPACE_TOPBAR, SPACE_STATUSBAR));
  }
  navigation_rect(screen, info.avoid);
  info.name = field_name(but);
  return info;
}

Button *number_pad_field_at_ios(
    const bContext *C, ARegion *from, const wmEvent *event, ScrArea **r_area, ARegion **r_region)
{
  wmWindow *win = CTX_wm_window(C);
  bScreen *screen = CTX_wm_screen(C);
  ARegion *region = from;
  ScrArea *area = nullptr;
  if (!region_contains_point_px(from, event->xy)) {
    /* A menu or dialog keeps its press. */
    if (from->regiontype == RGN_TYPE_TEMPORARY) {
      return nullptr;
    }
    region = nullptr;
    ED_screen_areas_iter (win, screen, other) {
      for (ARegion &candidate : other->regionbase) {
        if (candidate.runtime->visible && region_contains_point_px(&candidate, event->xy)) {
          area = other;
          region = &candidate;
        }
      }
    }
    if (region == nullptr) {
      return nullptr;
    }
  }
  Button *but = button_find_mouse_over_ex(region, event->xy, false, false, nullptr, nullptr);
  if (but == nullptr || !ELEM(but->type, ButtonType::Num, ButtonType::NumSlider) ||
      (but->flag & BUT_DISABLED))
  {
    return nullptr;
  }
  *r_area = area;
  *r_region = region;
  return but;
}

void number_pad_begin_ios(const wmWindow *win,
                          const ARegion *region,
                          const Block *block,
                          const Button *but)
{
  GHOST_IOSFieldInfo info = field_info(win, region, block, but);
  info.from_tab = g_from_tab;
  g_from_tab = false;
  GHOST_IOSNumberPad_begin(win->runtime->ghostwin, info);
}

void number_pad_draw_ios(const bContext *C, const ARegion *region, const Block *block)
{
  const wmWindow *win = CTX_wm_window(C);
  if (win == nullptr || region == nullptr || win->runtime->ghostwin == nullptr) {
    return;
  }
  for (const Button &but : block->buttons()) {
    if (but.editstr != nullptr) {
      GHOST_IOSNumberPad_moved(win->runtime->ghostwin, field_info(win, region, block, &but));
    }
  }
}

}  // namespace blender::ui
