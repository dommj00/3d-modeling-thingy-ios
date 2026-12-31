/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edscr
 *
 * iPad: a single bar of icons, see `ED_icon_bar_ios.hh`.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <CoreFoundation/CoreFoundation.h>

#  include "BLI_rect.hh"

#  include "BKE_context.hh"
#  include "BKE_global.hh"
#  include "BKE_main.hh"
#  include "BKE_screen.hh"
#  include "BKE_theme_ios.hh"
#  include "BKE_view_target_ios.hh"
#  include "BKE_workspace.hh"

#  include "DNA_screen_types.h"
#  include "DNA_userdef_types.h"
#  include "DNA_windowmanager_types.h"

#  include "RNA_access.hh"
#  include "RNA_prototypes.hh"

#  include "ED_icon_bar_ios.hh"
#  include "ED_screen.hh"

#  include "GPU_state.hh"

#  include "UI_icon_bar_ios.hh"
#  include "UI_interface_c.hh"
#  include "UI_resources.hh"
#  include "UI_view2d.hh"

#  include "WM_api.hh"
#  include "WM_types.hh"
#  include "wm_event_types.hh"

namespace blender {

/* -------------------------------------------------------------------- */
/** \name The Bar
 * \{ */

bool ED_icon_bar_is_used_ios(const wmWindow *win)
{
  const bScreen *screen = win ? BKE_workspace_active_screen_get(win->workspace_hook) : nullptr;
  return screen && WM_window_is_main_top_level(win) && screen->state != SCREENFULL;
}

static const wmWindow *window_of_screen(const bContext *C, const bScreen *screen)
{
  if (const wmWindowManager *wm = CTX_wm_manager(C)) {
    for (const wmWindow &win : wm->windows) {
      if (BKE_workspace_active_screen_get(win.workspace_hook) == screen) {
        return &win;
      }
    }
  }
  return nullptr;
}

short ED_icon_bar_size_ios()
{
  return ui::icon_bar_ios::HEIGHT_UNITS;
}

int ED_icon_bar_region_height_ios(const ScrArea *area)
{
  return area->spacetype == SPACE_TOPBAR ? BLI_rcti_size_y(&area->totrct) + 1 : 0;
}

bool ED_icon_bar_region_poll_ios(const RegionPollParams *params)
{
  /* Messages and jobs are shown by the floating strip while the bottom bar is hidden. */
  return RGN_ALIGN_ENUM_FROM_MASK(params->region->alignment) != RGN_ALIGN_RIGHT;
}

#  define STATUSBAR_SETTING CFSTR("BlenderIOSStatusBar")

/* Read once: this is asked for every time the layout is placed. */
static bool &statusbar_shown_cache()
{
  static bool shown = CFPreferencesGetAppBooleanValue(
                          STATUSBAR_SETTING, kCFPreferencesCurrentApplication, nullptr) != 0;
  return shown;
}

bool ED_statusbar_shown_ios()
{
  return statusbar_shown_cache();
}

void ED_statusbar_set_shown_ios(const bool shown)
{
  statusbar_shown_cache() = shown;
  CFPreferencesSetAppValue(STATUSBAR_SETTING,
                           shown ? kCFBooleanTrue : kCFBooleanFalse,
                           kCFPreferencesCurrentApplication);
  CFPreferencesAppSynchronize(kCFPreferencesCurrentApplication);
  if (wmWindowManager *wm = static_cast<wmWindowManager *>(G_MAIN->wm.first())) {
    for (wmWindow &win : wm->windows) {
      WM_window_get_active_screen(&win)->do_refresh = true;
    }
  }
}

void ED_icon_bar_region_layout_ios(const bContext *C, ARegion *region)
{
  if (RGN_ALIGN_ENUM_FROM_MASK(region->alignment) == RGN_ALIGN_RIGHT) {
    ED_region_header_layout(C, region);
    return;
  }

  /* What `space_topbar_ios.py` can't find out by itself. */
  bContextStore store;
  bScreen *screen = CTX_wm_screen(C);
  if (const view_target_ios::Place place = view_target_ios::find(screen,
                                                                 view_target_ios::current(screen)))
  {
    store.entries.append(
        {"ios_target_area", RNA_pointer_create_discrete(&screen->id, RNA_Area, place.area)});
  }
  store.entries.append({"ios_icon_first", int64_t(ICON_IOS_BAR_BLENDER)});

  const bContextStore *previous = CTX_store_get(C);
  CTX_store_set(const_cast<bContext *>(C), &store);
  ED_region_header_layout(C, region);
  CTX_store_set(const_cast<bContext *>(C), previous);

  ui::view2d_totRect_set(&region->v2d, ui::icon_bar_place_ios(region), region->winy);
}

void ED_icon_bar_region_listener_ios(const wmRegionListenerParams *params)
{
  const wmNotifier *wmn = params->notifier;
  bool redraw = false;
  switch (wmn->category) {
    case NC_WM:
      redraw = ELEM(wmn->data, ND_HISTORY, ND_UNDO, ND_JOB, ND_FILEREAD, ND_FILESAVE);
      break;
    case NC_SCENE:
      redraw = ELEM(wmn->data,
                    ND_SCENEBROWSE,
                    ND_MODE,
                    ND_TOOLSETTINGS,
                    ND_OB_ACTIVE,
                    ND_LAYER,
                    ND_RENDER_OPTIONS);
      break;
    case NC_SPACE:
      /* Info is for messages, in the right part. */
      redraw = ELEM(wmn->data, ND_SPACE_VIEW3D, ND_SPACE_INFO);
      break;
    case NC_SCREEN:
    case NC_WORKSPACE:
    case NC_BRUSH:
      redraw = true;
      break;
    case NC_GPENCIL:
      redraw = (wmn->data & ND_GPENCIL_EDITMODE) != 0;
      break;
    case NC_ASSET:
      /* Asset menus may be the only entries that a mode has. */
      redraw = ELEM(wmn->data, ND_ASSET_CATALOGS, ND_ASSET_LIST, ND_ASSET_LIST_READING);
      break;
  }
  if (redraw) {
    ED_region_tag_redraw(params->region);
  }
}

void ED_icon_bar_undo_pushed_ios()
{
  WM_main_add_notifier(NC_WM | ND_HISTORY, nullptr);
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name The Rows of the Viewport
 * \{ */

bool ED_view3d_header_poll_ios(const RegionPollParams *params)
{
  return !ED_icon_bar_is_used_ios(window_of_screen(params->context, params->screen));
}

void ED_view3d_tool_header_polled_ios(const bContext *C, ARegion *region)
{
  region->runtime->is_kept_ios = ED_icon_bar_is_used_ios(window_of_screen(C, CTX_wm_screen(C)));
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name The Viewport It Works On
 * \{ */

void ED_view_target_event_ios(bContext *C, wmWindow *win, const wmEvent *event)
{
  if (!(ISMOUSE_BUTTON(event->type) && event->val == KM_PRESS) && !ISMOUSE_GESTURE(event->type)) {
    return;
  }
  if (!ED_icon_bar_is_used_ios(win)) {
    return;
  }
  bScreen *screen = CTX_wm_screen(C);
  ScrArea *area = BKE_screen_find_area_xy(screen, SPACE_TYPE_ANY, event->xy);
  if (area == nullptr || !view_target_ios::touch(
                             screen,
                             *area,
                             BKE_area_find_region_xy(area, RGN_TYPE_ANY, event->xy)))
  {
    return;
  }

  for (ScrArea &global_area : win->global_areas.areabase) {
    if (global_area.spacetype == SPACE_TOPBAR) {
      ED_area_tag_redraw(&global_area);
    }
  }
  if (view_target_ios::viewports_num(*screen) > 1) {
    for (ScrArea &other : screen->areabase) {
      if (other.spacetype != SPACE_VIEW3D) {
        continue;
      }
      for (ARegion &region : other.regionbase) {
        if (region.regiontype == RGN_TYPE_WINDOW) {
          /* Doesn't start a render in the viewport again. */
          ED_region_tag_redraw_editor_overlays(&region);
        }
      }
    }
  }
}

void ED_view_target_outline_draw_ios(const bContext *C, const ARegion *region)
{
  const bScreen *screen = CTX_wm_screen(C);
  if (!ED_icon_bar_is_used_ios(CTX_wm_window(C)) || view_target_ios::viewports_num(*screen) < 2 ||
      view_target_ios::find(screen, view_target_ios::current(screen)).region != region)
  {
    return;
  }
  const uint32_t rgb = bke::theme_ios::ACTIVE;
  const float color[4] = {
      ((rgb >> 16) & 0xff) / 255.0f, ((rgb >> 8) & 0xff) / 255.0f, (rgb & 0xff) / 255.0f, 1.0f};
  const float width = 2.0f * U.pixelsize;

  wmOrtho2_region_pixelspace(region);
  GPU_blend(GPU_BLEND_ALPHA);
  ui::draw_roundbox_corner_set(ui::CNR_NONE);
  /* Four sides: an outline that is wider than a pixel isn't sharp at the edge of the region. */
  const float xmax = region->winx, ymax = region->winy;
  const rctf sides[4] = {{0.0f, xmax, 0.0f, width},
                         {0.0f, xmax, ymax - width, ymax},
                         {0.0f, width, 0.0f, ymax},
                         {xmax - width, xmax, 0.0f, ymax}};
  for (const rctf &side : sides) {
    ui::draw_roundbox_4fv(&side, true, 0.0f, color);
  }
  GPU_blend(GPU_BLEND_NONE);
}

/** \} */

}  // namespace blender

#endif /* OS_IOS */
