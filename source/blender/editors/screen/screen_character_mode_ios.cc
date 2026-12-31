/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edscr
 *
 * iPad Character Mode: the switch, and the timeline that is hidden while it is on. The layout
 * stays as it is, see `BKE_character_mode_ios.hh`.
 */

#include "screen_character_mode_ios.hh"

#if OS_IOS

#  include <algorithm>

#  include "BKE_character_mode_ios.hh"
#  include "BKE_context.hh"
#  include "BKE_main.hh"
#  include "BKE_screen.hh"

#  include "BLI_listbase.hh"
#  include "BLI_rect.hh"

#  include "DNA_space_types.h"
#  include "DNA_userdef_types.h"
#  include "DNA_windowmanager_types.h"

#  include "ED_screen.hh"

#  include "WM_api.hh"
#  include "WM_types.hh"

namespace blender {

using namespace character_mode_ios;

/** Places as they are, when the mode is off. */
static Places places_get(const ScrAreaMap *area_map)
{
  return BKE_character_mode_enabled_ios() ? calc_places(*area_map) : Places{};
}

/* -------------------------------------------------------------------- */
/** \name Placing
 * \{ */

bool screen_character_mode_place_ios(const bScreen *screen, ScrArea *area)
{
  if (!BKE_character_mode_enabled_ios()) {
    return false;
  }
  const Places places = calc_places(*AREAMAP_FROM_SCREEN(screen));
  const Place *place = places.find(area);
  /* The bars at the edges of the window are not part of the layout. */
  if (!place) {
    return false;
  }
  if (place->hidden) {
    mark_hidden(*area);
    return true;
  }
  area->totrct = place->rect;
  return false;
}

bool screen_character_mode_is_hidden_ios(const ScrArea *area)
{
  return is_marked_hidden(*area);
}

void screen_character_mode_area_exit_ios(bContext *C, const wmWindow *win, ScrArea *area)
{
  wmWindow *prev_win = CTX_wm_window(C);
  ScrArea *prev_area = CTX_wm_area(C);
  ARegion *prev_region = CTX_wm_region(C);
  CTX_wm_window_set(C, const_cast<wmWindow *>(win));
  ED_area_exit(C, area);
  CTX_wm_window_set(C, prev_win);
  CTX_wm_area_set(C, prev_area);
  CTX_wm_region_set(C, prev_region);

  bScreen *screen = WM_window_get_active_screen(win);
  for (ARegion &region : area->regionbase) {
    region.runtime->visible = false;
    region.winrct = {0, -1, 0, -1};
    if (screen->active_region == &region) {
      screen->active_region = nullptr;
    }
  }
  area->actionzones.free_no_destruct();
  area->flag &= ~AREA_FLAG_REGION_SIZE_UPDATE;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Edges
 * \{ */

bool screen_character_mode_edge_is_covered_ios(const ScrAreaMap *area_map, const ScrEdge *edge)
{
  return edge_is_covered(places_get(area_map), *edge);
}

bool screen_character_mode_edge_point_ios(const ScrAreaMap *area_map, int *x, int *y)
{
  const int prev_x = *x;
  const int prev_y = *y;
  return move_to_edge(places_get(area_map), *x, *y) && (*x != prev_x || *y != prev_y);
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Moving and Splitting
 * \{ */

/** Whether an area is shown somewhere else than its corners say. */
static bool is_shown_different(const ScrArea *area)
{
  if (is_marked_hidden(*area)) {
    return true;
  }
  const rcti rect = corners_rect(*area);
  return !BLI_rcti_inside_rcti(&rect, &area->totrct);
}

int screen_character_mode_area_size_ios(const ScrArea *area, const eScreenAxis dir_axis)
{
  if (!is_shown_different(area)) {
    return dir_axis == SCREEN_AXIS_V ? area->winx : area->winy;
  }
  const int border = int(std::max(float(U.border_width) * UI_SCALE_FAC, UI_SCALE_FAC));
  const int size = dir_axis == SCREEN_AXIS_V ? screen_geom_area_width(area) :
                                               screen_geom_area_height(area);
  return std::max(size - 2 * border, 0);
}

static int split_min_size(const eScreenAxis dir_axis)
{
  return dir_axis == SCREEN_AXIS_V ? int(AREAMINX * UI_SCALE_FAC) : 2 * ED_area_headersize();
}

float screen_character_mode_split_limit_ios(const ScrArea *area,
                                            const eScreenAxis dir_axis,
                                            const float fac)
{
  if (!is_shown_different(area)) {
    return fac;
  }
  return clamp_factor(
      corners_rect(*area), dir_axis == SCREEN_AXIS_V, fac, split_min_size(dir_axis));
}

float screen_character_mode_split_shown_ios(const ScrArea *area,
                                            const eScreenAxis dir_axis,
                                            const float fac)
{
  if (!is_shown_different(area)) {
    return fac;
  }
  return convert_factor(corners_rect(*area), area->totrct, dir_axis == SCREEN_AXIS_V, fac);
}

float screen_character_mode_split_layout_ios(const ScrArea *area,
                                             const eScreenAxis dir_axis,
                                             const float fac)
{
  if (!is_shown_different(area)) {
    return fac;
  }
  const float layout_fac = convert_factor(
      area->totrct, corners_rect(*area), dir_axis == SCREEN_AXIS_V, fac);
  return screen_character_mode_split_limit_ios(area, dir_axis, layout_fac);
}

static bool dock_is_vertical_axis(const AreaDockTarget target)
{
  return ELEM(target, AreaDockTarget::Left, AreaDockTarget::Right);
}

/** The factor of a dropped editor is its own share, a split counts from the left or the bottom. */
static float dock_flip(const AreaDockTarget target, const float factor)
{
  return ELEM(target, AreaDockTarget::Right, AreaDockTarget::Top) ? 1.0f - factor : factor;
}

float screen_character_mode_dock_layout_ios(const ScrArea *area,
                                            const AreaDockTarget target,
                                            const float factor)
{
  if (ELEM(target, AreaDockTarget::None, AreaDockTarget::Center) || !is_shown_different(area)) {
    return factor;
  }
  const eScreenAxis dir_axis = dock_is_vertical_axis(target) ? SCREEN_AXIS_V : SCREEN_AXIS_H;
  return dock_flip(
      target,
      screen_character_mode_split_layout_ios(area, dir_axis, dock_flip(target, factor)));
}

void screen_character_mode_dock_limit_ios(const ScrArea *area,
                                          AreaDockTarget *target,
                                          float *factor)
{
  if (!area || ELEM(*target, AreaDockTarget::None, AreaDockTarget::Center) ||
      !is_shown_different(area))
  {
    return;
  }
  const eScreenAxis dir_axis = dock_is_vertical_axis(*target) ? SCREEN_AXIS_V : SCREEN_AXIS_H;
  if (screen_character_mode_area_size_ios(area, dir_axis) <= 2 * split_min_size(dir_axis)) {
    /* No room for two in the layout: replace the editor instead. */
    *target = AreaDockTarget::Center;
    *factor = 0.5f;
    return;
  }
  const float layout_factor = screen_character_mode_dock_layout_ios(area, *target, *factor);
  *factor = dock_flip(*target,
                      screen_character_mode_split_shown_ios(
                          area, dir_axis, dock_flip(*target, layout_factor)));
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Closing and Joining
 * \{ */

float screen_character_mode_close_alignment_ios(const bScreen *screen,
                                                const ScrArea *area,
                                                const ScrArea *neighbor,
                                                const float alignment)
{
  const Places places = places_get(AREAMAP_FROM_SCREEN(screen));
  return fills(places, *area, *neighbor) ? alignment * 0.0001f : alignment;
}

ScrArea *screen_character_mode_piece_timeline_ios(const bScreen *screen,
                                                  const ScrArea *piece,
                                                  const ScrArea *joined)
{
  if (!piece || !joined) {
    return nullptr;
  }
  return const_cast<ScrArea *>(
      timeline_for_piece(places_get(AREAMAP_FROM_SCREEN(screen)), *piece, *joined));
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Switch
 * \{ */

static wmOperatorStatus character_mode_exec(bContext *C, wmOperator * /*op*/)
{
  const bool enabled = !BKE_character_mode_enabled_ios();
  BKE_character_mode_set_enabled_ios(enabled);

  if (enabled) {
    /* Also those that were opened by hand while the mode was on before. */
    for (bScreen &screen : CTX_data_main(C)->screens) {
      for (ScrArea &area : screen.areabase) {
        for (SpaceLink &space : area.spacedata) {
          if (space.spacetype == SPACE_ACTION) {
            reinterpret_cast<SpaceAction &>(space).runtime.flag &= ~RUNTIME_FLAG_KEEP;
          }
        }
      }
    }
  }

  for (wmWindow &win : CTX_wm_manager(C)->windows) {
    bScreen *screen = WM_window_get_active_screen(&win);
    screen->do_refresh = true;
    screen->do_draw = true;
    ED_screen_areas_iter (&win, screen, area) {
      ED_area_tag_redraw(area);
    }
  }
  WM_event_add_notifier(C, NC_SCREEN | NA_EDITED, nullptr);
  return OPERATOR_FINISHED;
}

static void SCREEN_OT_ios_character_mode(wmOperatorType *ot)
{
  ot->name = "Character Mode";
  ot->description = "Hide the timeline in every workspace. Nothing is removed";
  ot->idname = "SCREEN_OT_ios_character_mode";

  ot->exec = character_mode_exec;
}

void screen_character_mode_operatortypes_ios()
{
  WM_operatortype_append(SCREEN_OT_ios_character_mode);
}

/** \} */

}  // namespace blender

#endif /* OS_IOS */
