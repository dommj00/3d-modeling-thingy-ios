/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup wm
 *
 * iPad: the Keys button and panel, see `GHOST_IOSKeys.hh`. Each pass of the main loop looks
 * at the mode, the tool and what is running, to name each key by what it does now. A name is only
 * given when it is true, without one the panel shows the name of the key.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <algorithm>
#  include <cstdint>
#  include <cstring>

#  include "BLI_listbase.hh"
#  include "BLI_rect.hh"
#  include "BLI_set.hh"

#  include "BLT_translation.hh"

#  include "BKE_context.hh"
#  include "BKE_global.hh"
#  include "BKE_screen.hh"
#  include "BKE_wm_runtime.hh"

#  include "DNA_scene_types.h"
#  include "DNA_screen_types.h"
#  include "DNA_space_types.h"
#  include "DNA_windowmanager_types.h"
#  include "DNA_workspace_types.h"

#  include "ED_screen.hh"
#  include "ED_toolbar_ios.hh"

#  include "WM_api.hh"
#  include "WM_toolsystem.hh"
#  include "WM_types.hh"

#  include "GHOST_IOSKeys.hh"

#  include "wm_event_system.hh"
#  include "wm_keys_ios.hh"

namespace blender {

static Set<const wmWindow *> open_panels;
static uint64_t files_read = 1;

void wm_keys_file_read_ios()
{
  files_read++;
}

bool wm_keys_panel_is_open_ios(const wmWindow *win)
{
  return open_panels.contains(win);
}

/** The tool that is running in a window, the one of a macro that runs now. */
static const wmEventHandler_Op *running_tool(const wmWindow *win)
{
  for (const wmEventHandler &handler_base : win->runtime->modalhandlers) {
    if (handler_base.type == WM_HANDLER_TYPE_OP) {
      const wmEventHandler_Op &handler = reinterpret_cast<const wmEventHandler_Op &>(handler_base);
      if (handler.op) {
        return &handler;
      }
    }
  }
  return nullptr;
}

static bool is_select_tool(const char *tool)
{
  return STREQ(tool, "builtin.select") || STREQ(tool, "builtin.select_box") ||
         STREQ(tool, "builtin.select_circle") || STREQ(tool, "builtin.select_lasso");
}

/** What Shift, Control and Option do in a running tool. */
static void names_of_running(const bContext *C,
                             const wmEventHandler_Op &handler,
                             GHOST_IOSKeysState &state)
{
  const wmOperator *op = handler.op;
  while (op->opm) {
    op = op->opm;
  }
  const char *id = op->type->idname;
  if (STREQ(id, "MESH_OT_knife_tool")) {
    state.names[GHOST_IOS_KEYS_SHIFT] = IFACE_("Midpoint");
    state.names[GHOST_IOS_KEYS_CONTROL] = IFACE_("No snapping");
    return;
  }
  if (STREQ(id, "TRANSFORM_OT_translate") || STREQ(id, "TRANSFORM_OT_rotate") ||
      STREQ(id, "TRANSFORM_OT_resize"))
  {
    state.names[GHOST_IOS_KEYS_SHIFT] = IFACE_("Precise");
    const ScrArea *area = handler.context.area;
    if (area && area->spacetype == SPACE_VIEW3D) {
      const bool snapping = (CTX_data_tool_settings(C)->snap_flag & SCE_SNAP) != 0;
      state.names[GHOST_IOS_KEYS_CONTROL] = snapping ? IFACE_("No snap") : IFACE_("Snap");
    }
  }
}

/** What they do with the active tool of the 3D view. */
static void names_of_tool(const bContext *C, const ScrArea &area, GHOST_IOSKeysState &state)
{
  const bToolRef *tref = area.runtime.tool;
  if (area.spacetype != SPACE_VIEW3D || tref == nullptr) {
    return;
  }
  const enum eContextObjectMode mode = CTX_data_mode_enum(C);
  const char *tool = tref->idname;
  const bool brush = tref->runtime && (tref->runtime->flag & TOOLREF_FLAG_USE_BRUSHES);
  auto names = [&](const char *shift, const char *control, const char *option) {
    state.names[GHOST_IOS_KEYS_SHIFT] = shift;
    state.names[GHOST_IOS_KEYS_CONTROL] = control;
    state.names[GHOST_IOS_KEYS_OPTION] = option;
  };
  if (mode == CTX_MODE_OBJECT && is_select_tool(tool)) {
    names(IFACE_("Add to selection"), IFACE_("Remove"), IFACE_("Pick from list"));
  }
  else if (mode == CTX_MODE_EDIT_MESH && is_select_tool(tool)) {
    names(IFACE_("Add to selection"), IFACE_("Select path"), IFACE_("Select loop"));
  }
  else if (mode == CTX_MODE_SCULPT && brush) {
    names(IFACE_("Smooth"), IFACE_("Invert brush"), IFACE_("Mask"));
  }
  else if (ELEM(mode, CTX_MODE_PAINT_WEIGHT, CTX_MODE_PAINT_VERTEX) && brush) {
    names(IFACE_("Smooth"), IFACE_("Invert brush"), nullptr);
  }
  else if (mode == CTX_MODE_SCULPT && STREQ(tool, "builtin.box_mask")) {
    names(nullptr, IFACE_("Unmask"), nullptr);
  }
  else if (mode == CTX_MODE_SCULPT && STREQ(tool, "builtin.box_hide")) {
    names(nullptr, IFACE_("Show"), nullptr);
  }
}

/** Where the editor ends below, above the bars that are there. */
static int area_bottom(const ScrArea &area)
{
  int bottom = area.totrct.ymin;
  for (const ARegion &region : area.regionbase) {
    if (region.runtime->visible && region.regiontype != RGN_TYPE_UI &&
        RGN_ALIGN_ENUM_FROM_MASK(region.alignment) == RGN_ALIGN_BOTTOM)
    {
      bottom = std::max(bottom, region.winrct.ymax + 1);
    }
  }
  return bottom;
}

/**
 * The editor the keys are for: a 3D view, or the largest editor that uses them to paint or edit.
 * None in a temporary window such as the file window or the Preferences.
 */
static ScrArea *keys_area(bScreen *screen)
{
  if (screen->temp) {
    return nullptr;
  }
  ScrArea *best = nullptr;
  int best_size = 0;
  for (ScrArea &area : screen->areabase) {
    if (!ELEM(area.spacetype,
              SPACE_VIEW3D,
              SPACE_IMAGE,
              SPACE_NODE,
              SPACE_GRAPH,
              SPACE_ACTION,
              SPACE_NLA,
              SPACE_SEQ,
              SPACE_CLIP,
              SPACE_TEXT,
              SPACE_CONSOLE))
    {
      continue;
    }
    const bool is_view = area.spacetype == SPACE_VIEW3D;
    const bool best_is_view = best && best->spacetype == SPACE_VIEW3D;
    const int size = area.winx * area.winy;
    if (best == nullptr || (is_view && !best_is_view) ||
        (is_view == best_is_view && size > best_size))
    {
      best = &area;
      best_size = size;
    }
  }
  return best;
}

/** The toolbar and sidebar of the screen are to be placed again. */
static void tag_bars(bScreen *screen)
{
  for (ScrArea &other : screen->areabase) {
    for (ARegion &region : other.regionbase) {
      if (ELEM(region.regiontype, RGN_TYPE_TOOLS, RGN_TYPE_UI)) {
        ED_area_tag_region_size_update(&other, &region);
      }
    }
  }
}

static void window_update(bContext *C, wmWindow *win)
{
  bScreen *screen = WM_window_get_active_screen(win);
  ScrArea *area = keys_area(screen);
  if (area == nullptr) {
    /* No button, so every key is let go. */
    GHOST_IOSKeysState none;
    none.hidden = true;
    GHOST_IOSKeys_update(win->runtime->ghostwin, none);
    open_panels.remove(win);
    if (ED_keys_reserve_set_ios(win, nullptr, 0, 0)) {
      tag_bars(screen);
    }
    return;
  }
  CTX_wm_window_set(C, win);
  CTX_wm_area_set(C, area);
  CTX_wm_region_set(C, BKE_area_find_region_type(area, RGN_TYPE_WINDOW));

  GHOST_IOSKeysState state;
  state.title = IFACE_("Keys");
  state.context = (files_read << 8) | uint64_t(CTX_data_mode_enum(C));

  const ARegion *toolbar = BKE_area_find_region_type(area, RGN_TYPE_TOOLS);
  const bool has_toolbar = toolbar && toolbar->runtime->visible &&
                           !(toolbar->flag & (RGN_FLAG_HIDDEN | RGN_FLAG_TOO_SMALL));
  state.on_left = toolbar && RGN_ALIGN_ENUM_FROM_MASK(toolbar->alignment) == RGN_ALIGN_LEFT;

  /* Window pixels may differ from the pixels the screen is laid out in. */
  int zero_x = 0, zero_y = 0, unit_x = 1000, unit_y = 0;
  WM_window_native_pixel_coords(win, &zero_x, &zero_y);
  WM_window_native_pixel_coords(win, &unit_x, &unit_y);
  const float native = (unit_x != zero_x) ? float(unit_x - zero_x) / 1000.0f : 1.0f;
  int x = state.on_left ? area->totrct.xmin : area->totrct.xmax + 1;
  int y = area_bottom(*area);
  WM_window_native_pixel_coords(win, &x, &y);
  state.corner_x = x;
  state.bottom_y = y;
  state.width = has_toolbar ? int(toolbar->winx * native) : 0;

  const wmEventHandler_Op *running = running_tool(win);
  if (running) {
    names_of_running(C, *running, state);
  }
  else {
    names_of_tool(C, *area, state);
  }
  state.names[GHOST_IOS_KEYS_UNDO] = IFACE_("Undo");
  state.names[GHOST_IOS_KEYS_CANCEL] = IFACE_("Cancel");
  state.names[GHOST_IOS_KEYS_DONE] = IFACE_("Done");
  if (running) {
    /* Never an earlier step below a running tool, only what the tool undoes itself. */
    state.undo_with_control = STREQ(running->op->type->idname, "MESH_OT_knife_tool");
    state.undo_enabled = state.undo_with_control;
  }
  else {
    /* As the Undo icon of the top bar. */
    wmOperatorType *undo = WM_operatortype_find("ED_OT_undo", true);
    state.undo_enabled = undo && WM_operator_poll(C, undo);
  }

  const GHOST_IOSKeysShown shown = GHOST_IOSKeys_update(win->runtime->ghostwin, state);
  if (shown.panel) {
    open_panels.add(win);
  }
  else {
    open_panels.remove(win);
  }
  const int toolbar_reserve = int(shown.toolbar_reserve / native);
  int sidebar_reserve = int(shown.sidebar_reserve / native);
  /* Without a toolbar the sidebar is where the button is. */
  if (!has_toolbar) {
    sidebar_reserve = std::max(sidebar_reserve, toolbar_reserve);
  }
  if (ED_keys_reserve_set_ios(win, area, toolbar_reserve, sidebar_reserve)) {
    tag_bars(screen);
  }
}

void wm_keys_update_ios(bContext *C)
{
  wmWindowManager *wm = CTX_wm_manager(C);
  if (wm == nullptr || G.background) {
    return;
  }
  wmWindow *window_before = CTX_wm_window(C);
  ScrArea *area_before = CTX_wm_area(C);
  ARegion *region_before = CTX_wm_region(C);
  for (wmWindow &win : wm->windows) {
    if (win.runtime->ghostwin) {
      window_update(C, &win);
    }
  }
  CTX_wm_window_set(C, window_before);
  CTX_wm_area_set(C, area_before);
  CTX_wm_region_set(C, region_before);
}

}  // namespace blender

#endif /* OS_IOS */
