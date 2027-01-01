/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edscr
 */

#include "screen_panel_handle_ios.hh"

#if OS_IOS

#  include <algorithm>
#  include <cmath>
#  include <cstdlib>

#  include "BKE_context.hh"
#  include "BKE_layers_panel_ios.hh"
#  include "BKE_screen.hh"

#  include "BLI_listbase.hh"
#  include "BLI_math_color_c.hh"
#  include "BLI_rect.hh"

#  include "DNA_screen_types.h"
#  include "DNA_userdef_types.h"
#  include "DNA_windowmanager_types.h"

#  include "BKE_wm_runtime.hh"

#  include "ED_screen.hh"
#  include "ED_sidebar_ios.hh"

#  include "GPU_state.hh"

#  include "UI_interface_c.hh"

#  include "WM_api.hh"
#  include "WM_types.hh"

#  include "GHOST_IOSFinger.hh"

#  include "wm_event_system.hh"

#  include "screen_character_mode_ios.hh"
#  include "screen_intern.hh"

namespace blender {

using namespace layers_panel_ios;

/* Sizes in screen points. */

/** Narrower, and the buttons at the top of the panel are cut off. */
constexpr float PANEL_MIN = 260.0f;
constexpr float VIEW_MIN = 300.0f;
constexpr float HANDLE_WIDTH = 6.0f, HANDLE_HEIGHT = 48.0f, HANDLE_BORDER = 2.0f;
constexpr float TOUCH_WIDTH = 32.0f, TOUCH_HEIGHT = 88.0f;
/** How near the rest of the edge a press resizes the panel. */
constexpr float EDGE_REACH = 6.0f;
/** A finger that moves less than this has tapped. */
constexpr float TAP_REACH = 4.0f;

/** Set while the edge is dragged. */
static const bScreen *g_dragged = nullptr;

static float point_size()
{
  return sidebar_ios::pixels_per_point(UI_SCALE_FAC);
}

/** The panel's areas and the x of its right edge, while it is open. */
static bool edge_find(const bScreen *screen, PanelAreas &panel, int &x)
{
  if (screen->state != SCREENNORMAL || screen->temp) {
    return false;
  }
  panel = find_areas(*screen);
  if (!is_left_column(*screen, panel) ||
      screen_character_mode_is_hidden_ios(panel.outliner ? panel.outliner : panel.properties))
  {
    return false;
  }
  x = screen_bounds(*screen).xmin + column_width(panel);
  return true;
}

void screen_panel_handle_place_ios(const bScreen *screen, ScrArea *area)
{
  PanelAreas panel;
  int x;
  if (ED_area_is_global(area) || !edge_find(screen, panel, x)) {
    return;
  }
  if (area->v4->vec.x == x && (area == panel.outliner || area == panel.properties)) {
    area->totrct.xmax = x - 1;
  }
  else if (area->v1->vec.x == x) {
    area->totrct.xmin = x;
  }
}

bool screen_panel_handle_clip_ios(const bScreen *screen,
                                  const ScrArea &area,
                                  rctf *rect,
                                  rcti *clip)
{
  PanelAreas panel;
  int x;
  if (!edge_find(screen, panel, x)) {
    return false;
  }
  const bool in_panel = &area == panel.outliner || &area == panel.properties;
  if (!in_panel && area.v1->vec.x != x) {
    return false;
  }
  /* Far enough for the corner and the line to fall outside. */
  const float out = 32.0f * point_size();
  BLI_rcti_init(clip, 0, 32767, 0, 32767);
  if (in_panel) {
    rect->xmax += out;
    clip->xmax = x;
  }
  else {
    rect->xmin -= out;
    clip->xmin = x;
  }
  return true;
}

static int edge_middle(const bScreen *screen)
{
  const ScreenRect bounds = screen_bounds(*screen);
  return (bounds.ymin + bounds.ymax) / 2;
}

static void box_draw(const float x, const float y, const float width, const float height,
                     const float radius, const uint color)
{
  uchar rgba[4] = {uchar(color >> 16), uchar(color >> 8), uchar(color), 255};
  float fill[4];
  rgba_uchar_to_float(fill, rgba);
  rctf rect;
  BLI_rctf_init(&rect, x - width / 2, x + width / 2, y - height / 2, y + height / 2);
  ui::draw_roundbox_corner_set(ui::CNR_ALL);
  ui::draw_roundbox_4fv(&rect, true, radius, fill);
}

void screen_panel_handle_draw_ios(const wmWindow *win)
{
  const bScreen *screen = WM_window_get_active_screen(win);
  PanelAreas panel;
  int x;
  if (!edge_find(screen, panel, x)) {
    return;
  }
  const float point = point_size();
  const float y = edge_middle(screen);
  GPU_blend(GPU_BLEND_ALPHA);
  /* The border is around the handle's size, as in the mockup. */
  box_draw(x,
           y,
           (HANDLE_WIDTH + 2.0f * HANDLE_BORDER) * point,
           (HANDLE_HEIGHT + 2.0f * HANDLE_BORDER) * point,
           (3.0f + HANDLE_BORDER) * point,
           0x1b1c1f);
  box_draw(x,
           y,
           HANDLE_WIDTH * point,
           HANDLE_HEIGHT * point,
           3.0f * point,
           g_dragged == screen ? 0x6ea8fe : 0xc4c7ce);
  GPU_blend(GPU_BLEND_NONE);
}

/** The width the panel may have, in pixels. */
static int width_clamp(const bScreen &screen, const PanelAreas &panel, const int width)
{
  const float point = point_size();
  const ScreenRect bounds = screen_bounds(screen);
  const int now = column_width(panel);
  int min = int(std::ceil(PANEL_MIN * point));
  int max = bounds.width() - int(std::ceil(VIEW_MIN * point));
  /* Everything right of the panel is scaled into the room that is left, the 3D view with it. */
  int view_width = 0;
  for (const ScrArea &area : screen.areabase) {
    if (area.spacetype == SPACE_VIEW3D) {
      view_width = std::max(view_width, area.v3->vec.x - area.v1->vec.x);
    }
  }
  if (view_width > 0) {
    const float room = float(bounds.width() - now);
    max = bounds.width() - int(std::ceil(VIEW_MIN * point * room / float(view_width)));
  }
  min = std::min(min, std::max(max, now));
  return std::clamp(width, min, std::max(max, min));
}

static void width_apply(bContext *C, wmWindow *win, bScreen *screen, const int width)
{
  const PanelAreas panel = find_areas(*screen);
  if (!is_left_column(*screen, panel)) {
    return;
  }
  const int target = width_clamp(*screen, panel, width);
  const ScreenRect bounds = screen_bounds(*screen);
  if (target == column_width(panel) || !areas_fit(*screen,
                                                  panel,
                                                  bounds.xmin + column_width(panel),
                                                  bounds.xmin + target,
                                                  bounds.xmax,
                                                  int(AREAMINX * UI_SCALE_FAC)))
  {
    return;
  }
  resize_column(*screen, panel, target);
  screen->do_refresh = true;
  ED_screen_areas_iter (win, screen, area) {
    ED_area_tag_redraw(area);
  }
  ED_screen_global_areas_sync(win);
  WM_event_add_notifier(C, NC_SCREEN | NA_EDITED, nullptr);
}

void screen_panel_handle_widen_ios(bScreen *screen)
{
  PanelAreas panel;
  int x;
  if (!edge_find(screen, panel, x) ||
      column_width(panel) >= int(std::ceil(PANEL_MIN * point_size())))
  {
    return;
  }
  const ScreenRect bounds = screen_bounds(*screen);
  const int target = width_clamp(*screen, panel, column_width(panel));
  if (target > column_width(panel) && areas_fit(*screen,
                                                panel,
                                                bounds.xmin + column_width(panel),
                                                bounds.xmin + target,
                                                bounds.xmax,
                                                int(AREAMINX * UI_SCALE_FAC)))
  {
    resize_column(*screen, panel, target);
  }
}

/* -------------------------------------------------------------------- */
/** \name Resize Operator
 * \{ */

struct PanelDrag {
  int press_x = 0;
  int width = 0;
  bool moved = false;
};

static void panel_resize_end(bContext *C, wmOperator *op)
{
  MEM_delete(static_cast<PanelDrag *>(op->customdata));
  op->customdata = nullptr;
  g_dragged = nullptr;
  GHOST_IOSFinger_setClaimed(false);
  WM_event_add_notifier(C, NC_SCREEN | NA_EDITED, nullptr);
}

static wmOperatorStatus panel_resize_invoke(bContext *C, wmOperator *op, const wmEvent *event)
{
  const bScreen *screen = CTX_wm_screen(C);
  PanelAreas panel;
  int x;
  if (!edge_find(screen, panel, x)) {
    return OPERATOR_CANCELLED;
  }
  PanelDrag *drag = MEM_new<PanelDrag>(__func__);
  drag->press_x = event->xy[0];
  drag->width = column_width(panel);
  op->customdata = drag;
  g_dragged = screen;
  GHOST_IOSFinger_setClaimed(true);
  WM_event_add_modal_handler(C, op);
  WM_event_add_notifier(C, NC_SCREEN | NA_EDITED, nullptr);
  return OPERATOR_RUNNING_MODAL;
}

static wmOperatorStatus panel_resize_modal(bContext *C, wmOperator *op, const wmEvent *event)
{
  PanelDrag *drag = static_cast<PanelDrag *>(op->customdata);
  if (event->type == MOUSEMOVE) {
    const int delta = event->xy[0] - drag->press_x;
    drag->moved = drag->moved || std::abs(delta) > int(TAP_REACH * point_size());
    if (drag->moved) {
      width_apply(C, CTX_wm_window(C), CTX_wm_screen(C), drag->width + delta);
    }
  }
  else if (event->type == WINDEACTIVATE ||
           (event->type == LEFTMOUSE && ELEM(event->val, KM_PRESS, KM_DBL_CLICK)))
  {
    /* The release is lost. A new press belongs to what it touched. */
    panel_resize_end(C, op);
    return OPERATOR_FINISHED | OPERATOR_PASS_THROUGH;
  }
  else if (event->type == LEFTMOUSE && event->val == KM_RELEASE) {
    panel_resize_end(C, op);
    return OPERATOR_FINISHED;
  }
  else if (ELEM(event->type, EVT_ESCKEY, RIGHTMOUSE) && event->val == KM_PRESS) {
    width_apply(C, CTX_wm_window(C), CTX_wm_screen(C), drag->width);
    panel_resize_end(C, op);
    return OPERATOR_CANCELLED;
  }
  return OPERATOR_RUNNING_MODAL;
}

static void panel_resize_cancel(bContext *C, wmOperator *op)
{
  panel_resize_end(C, op);
}

static void SCREEN_OT_ios_panel_resize(wmOperatorType *ot)
{
  ot->name = "Resize Layers Panel";
  ot->description = "Drag the right edge of the layers panel";
  ot->idname = "SCREEN_OT_ios_panel_resize";

  ot->invoke = panel_resize_invoke;
  ot->modal = panel_resize_modal;
  ot->cancel = panel_resize_cancel;
  ot->poll = ED_operator_screenactive;

  ot->flag = OPTYPE_BLOCKING | OPTYPE_INTERNAL;
}

void screen_panel_handle_operatortypes_ios()
{
  WM_operatortype_append(SCREEN_OT_ios_panel_resize);
}

/** \} */

bool ED_screen_panel_press_ios(bContext *C, wmWindow *win, const wmEvent *event)
{
  /* A second quick press is a double click. */
  if (event->type != LEFTMOUSE || !ELEM(event->val, KM_PRESS, KM_DBL_CLICK)) {
    return false;
  }
  bScreen *screen = WM_window_get_active_screen(win);
  PanelAreas panel;
  int x;
  if (!edge_find(screen, panel, x)) {
    return false;
  }
  const float point = point_size();
  const int across = std::abs(event->xy[0] - x);
  const bool on_handle = across <= int(TOUCH_WIDTH / 2 * point) &&
                         std::abs(event->xy[1] - edge_middle(screen)) <=
                             int(TOUCH_HEIGHT / 2 * point);
  const ScreenRect bounds = screen_bounds(*screen);
  const bool on_edge = across <= int(EDGE_REACH * point) && event->xy[1] >= bounds.ymin &&
                       event->xy[1] <= bounds.ymax;
  if (!on_handle && !on_edge) {
    return false;
  }
  /* A menu or a popup over the edge keeps its presses. */
  for (const ARegion &region : screen->regionbase) {
    if (BLI_rcti_isect_pt_v(&region.winrct, event->xy)) {
      return false;
    }
  }
  /* So does an operator that waits for them, like moving an object. */
  for (const wmEventHandler &handler : win->runtime->modalhandlers) {
    if (handler.type != WM_HANDLER_TYPE_OP) {
      continue;
    }
    const wmOperator *op = reinterpret_cast<const wmEventHandler_Op &>(handler).op;
    if (op && (op->type->flag & OPTYPE_BLOCKING)) {
      return false;
    }
  }

  wmWindow *window_prev = CTX_wm_window(C);
  CTX_wm_window_set(C, win);
  WM_operator_name_call(
      C, "SCREEN_OT_ios_panel_resize", wm::OpCallContext::InvokeDefault, nullptr, event);
  CTX_wm_window_set(C, window_prev);
  return true;
}

}  // namespace blender

#endif /* OS_IOS */
