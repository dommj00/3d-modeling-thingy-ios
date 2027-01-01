/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup wm
 *
 * iPad: what the floating strip shows, see `GHOST_IOSStrip.hh`. Nothing of it is stored: each pass
 * of the main loop looks at what is running now.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <algorithm>
#  include <cstring>

#  include "BLI_listbase.hh"
#  include "BLI_rect.hh"

#  include "BLT_translation.hh"

#  include "BKE_context.hh"
#  include "BKE_global.hh"
#  include "BKE_main.hh"
#  include "BKE_report.hh"
#  include "BKE_screen.hh"
#  include "BKE_wm_runtime.hh"

#  include "DNA_scene_types.h"
#  include "DNA_screen_types.h"
#  include "DNA_space_types.h"
#  include "DNA_userdef_types.h"
#  include "DNA_windowmanager_types.h"

#  include "ED_file_screen_ios.hh"
#  include "ED_icon_bar_ios.hh"
#  include "ED_report_ios.hh"

#  include "WM_api.hh"
#  include "WM_types.hh"

#  include "GHOST_IOSFinger.hh"
#  include "GHOST_IOSStrip.hh"

#  include "wm_event_system.hh"
#  include "wm_keys_ios.hh"
#  include "wm_strip_ios.hh"

namespace blender {

enum class ToolButtons { None, Cancel, CancelDone };

/**
 * Which buttons a running tool gets. Done only where Return finishes the tool. Renders, bakes and
 * other jobs are not tools and are not listed.
 */
static ToolButtons tool_buttons(const wmOperator *op)
{
  /* A macro such as loop cut and slide runs one of its tools at a time. */
  while (op->opm) {
    op = op->opm;
  }
  const wmOperatorType *type = op->type;
  const char *id = type->idname;
  if (strncmp(id, "TRANSFORM_OT_", 13) == 0 || STREQ(id, "MESH_OT_loopcut") ||
      STREQ(id, "MESH_OT_knife_tool") || STREQ(id, "MESH_OT_bevel") || STREQ(id, "MESH_OT_inset") ||
      strncmp(id, "GREASE_PENCIL_OT_primitive_", 27) == 0 || STREQ(id, "UV_OT_stitch") ||
      STREQ(id, "POSE_OT_push") || STREQ(id, "POSE_OT_relax") || STREQ(id, "POSE_OT_breakdown") ||
      STREQ(id, "POSE_OT_blend_with_rest") || STREQ(id, "POSE_OT_blend_to_neighbor"))
  {
    return ToolButtons::CancelDone;
  }
  if (STREQ(id, "VIEW3D_OT_interactive_add") || STREQ(id, "MESH_OT_bisect") ||
      strncmp(id, "UI_OT_eyedropper", 16) == 0 || type->modal == WM_gesture_box_modal ||
      type->modal == WM_gesture_lasso_modal || type->modal == WM_gesture_circle_modal ||
      type->modal == WM_gesture_straightline_modal)
  {
    return ToolButtons::Cancel;
  }
  return ToolButtons::None;
}

static ToolButtons window_tool_buttons(const wmWindow *win)
{
  /* While the finger is down the tool is being used, not waiting. */
  if (GHOST_IOSFinger_isTouching()) {
    return ToolButtons::None;
  }
  for (const wmEventHandler &handler_base : win->runtime->modalhandlers) {
    if (handler_base.type == WM_HANDLER_TYPE_OP) {
      const wmEventHandler_Op &handler = reinterpret_cast<const wmEventHandler_Op &>(handler_base);
      if (handler.op) {
        const ToolButtons buttons = tool_buttons(handler.op);
        if (buttons != ToolButtons::None) {
          return buttons;
        }
      }
    }
  }
  return ToolButtons::None;
}

ScrArea *strip_area_ios(bScreen *screen)
{
  ScrArea *best = nullptr;
  int best_size = 0;
  bool best_is_view = false;
  for (ScrArea &area : screen->areabase) {
    const bool is_view = area.spacetype == SPACE_VIEW3D;
    const int size = area.winx * area.winy;
    if (best == nullptr || (is_view && !best_is_view) ||
        (is_view == best_is_view && size > best_size))
    {
      best = &area;
      best_size = size;
      best_is_view = is_view;
    }
  }
  return best;
}

/** Below the headers of the editor, between its toolbars. */
static void strip_place(wmWindow *win, GHOST_IOSStripState &state)
{
  const ScrArea *area = strip_area_ios(WM_window_get_active_screen(win));
  if (area == nullptr) {
    return;
  }
  int left = area->totrct.xmin, right = area->totrct.xmax, top = area->totrct.ymax;
  int sides = 0;
  for (const ARegion &region : area->regionbase) {
    if (!region.runtime->visible) {
      continue;
    }
    if (ELEM(region.regiontype, RGN_TYPE_HEADER, RGN_TYPE_TOOL_HEADER) &&
        region.winrct.ymax >= area->totrct.ymax - area->winy / 2)
    {
      top = std::min(top, region.winrct.ymin);
    }
    /* The lists beside the File Browser and the Preferences are not toolbars to stay between. */
    if (region.regiontype == RGN_TYPE_TOOLS && !ELEM(area->spacetype, SPACE_FILE, SPACE_USERPREF)) {
      sides = std::max(sides, int(region.winx));
    }
  }
  ED_file_screen_message_top_ios(area, &top);
  int x = (left + right) / 2, y = top;
  WM_window_native_pixel_coords(win, &x, &y);
  state.center_x = x;
  state.top_y = y;
  state.max_width = right - left - 2 * sides;
}

/** The scene or file whose running job has a progress to show. */
static const void *job_owner(const Main *bmain, const wmWindowManager *wm)
{
  for (const Scene &scene : bmain->scenes) {
    if (WM_jobs_progress_test(wm, &scene, WM_JOB_TYPE_ANY)) {
      return &scene;
    }
  }
  if (WM_jobs_progress_test(wm, bmain, WM_JOB_TYPE_GENERATE_TEXTURE_CACHE)) {
    return bmain;
  }
  return nullptr;
}

/** As the cancel button of the status bar does. */
static void job_stop(wmWindowManager *wm, const void *owner)
{
  const int stopped_by_owner[] = {WM_JOB_TYPE_COMPOSITE,
                                  WM_JOB_TYPE_SEQ_BUILD_PROXY,
                                  WM_JOB_TYPE_SEQ_BUILD_PREVIEW,
                                  WM_JOB_TYPE_SEQ_DRAW_THUMBNAIL,
                                  WM_JOB_TYPE_CLIP_BUILD_PROXY,
                                  WM_JOB_TYPE_CLIP_PREFETCH,
                                  WM_JOB_TYPE_CLIP_TRACK_MARKERS,
                                  WM_JOB_TYPE_CLIP_SOLVE_CAMERA};
  for (const int type : stopped_by_owner) {
    if (WM_jobs_progress_test(wm, owner, type)) {
      WM_jobs_stop_all_from_owner(wm, owner);
      return;
    }
  }
  G.is_break = true;
}

void wm_strip_update_ios(bContext *C)
{
  wmWindowManager *wm = CTX_wm_manager(C);
  const Main *bmain = CTX_data_main(C);
  if (wm == nullptr || G.background) {
    return;
  }

  /* With the status bar turned on, messages and jobs are there. */
  const bool report_here = !ED_statusbar_shown_ios();
  const Report *report = nullptr;
  if (report_here && wm->runtime->reports.reporttimer != nullptr) {
    report = BKE_reports_last_displayable(&wm->runtime->reports);
    /* An error that popped up is not shown a second time. */
    if (report && ED_report_has_popup_ios(report->message)) {
      report = nullptr;
    }
  }
  const void *owner = report_here ? job_owner(bmain, wm) : nullptr;

  for (wmWindow &win : wm->windows) {
    if (win.runtime->ghostwin == nullptr) {
      continue;
    }
    GHOST_IOSStripState state;
    if (report) {
      state.message = report->message;
      state.message_is_error = (report->type & RPT_ERROR_ALL) != 0;
    }
    if (owner) {
      state.job = (G.is_break || WM_jobs_is_stopped(wm, owner)) ? RPT_("Canceling...") :
                                                                  RPT_(WM_jobs_name(wm, owner));
      state.progress = WM_jobs_progress(wm, owner);
      state.job_can_stop = true;
    }
    /* The panel of keys has Cancel and Done, they are not shown a second time. */
    const ToolButtons buttons = wm_keys_panel_is_open_ios(&win) ? ToolButtons::None :
                                                                  window_tool_buttons(&win);
    state.show_cancel = buttons != ToolButtons::None;
    state.show_done = buttons == ToolButtons::CancelDone;
    state.cancel_label = IFACE_("Cancel");
    state.done_label = IFACE_("Done");
    if (state.message || state.job || state.show_cancel) {
      strip_place(&win, state);
    }
    if (GHOST_IOSStrip_update(win.runtime->ghostwin, state) && owner) {
      job_stop(wm, owner);
    }
  }
}

}  // namespace blender

#endif /* OS_IOS */
