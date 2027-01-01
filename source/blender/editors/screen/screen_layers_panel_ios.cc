/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edscr
 *
 * iPad layers panel: show and hide it, and fit it to the window. The rules for which areas belong
 * to it and how areas move are in `BKE_layers_panel_ios.hh`.
 */

#include "screen_layers_panel_ios.hh"

#if OS_IOS

#  include <algorithm>

#  include "BKE_context.hh"
#  include "BKE_icons.hh"
#  include "BKE_idprop.hh"
#  include "BKE_report.hh"
#  include "BKE_screen.hh"
#  include "BKE_wm_runtime.hh"

#  include "BLI_listbase.hh"
#  include "BLI_rect.hh"

#  include "DNA_userdef_types.h"
#  include "DNA_windowmanager_types.h"

#  include "ED_screen.hh"
#  include "ED_sidebar_ios.hh"

#  include "MEM_guardedalloc.h"

#  include "WM_api.hh"
#  include "WM_types.hh"

#  include "screen_intern.hh"
#  include "screen_panel_handle_ios.hh"

namespace blender {

using namespace layers_panel_ios;

/* -------------------------------------------------------------------- */
/** \name Panel State
 *
 * Stored with the screen as custom properties, so it is saved with the layout and copied with the
 * workspace. Only numbers: nothing here can point to deleted data.
 * \{ */

/* `space_layers_ios.py` reads `visible` from this group. */
constexpr const char *STATE_NAME = "ios_layers_panel";

struct PanelState {
  WidthState width;
  /** Share of the height used by the Properties editor. */
  float factor = PROPERTIES_FACTOR;
  /** The sidebar was opened in portrait: hide the panel at the next chance. */
  int sidebar_opened = 0;
  int visible = 0;
};

static int state_get(const IDProperty *group, const char *name, const int fallback)
{
  const IDProperty *prop = IDP_GetPropertyTypeFromGroup(group, name, IDP_INT);
  return prop ? IDP_int_get(prop) : fallback;
}

static float state_get(const IDProperty *group, const char *name, const float fallback)
{
  const IDProperty *prop = IDP_GetPropertyTypeFromGroup(group, name, IDP_FLOAT);
  return prop ? IDP_float_get(prop) : fallback;
}

template<typename T> static void state_set(IDProperty *group, const char *name, const T value)
{
  IDP_ReplaceInGroup(group, bke::idprop::create(name, value).release());
}

static PanelState state_read(bScreen *screen)
{
  PanelState state;
  const IDProperty *properties = IDP_GetProperties(&screen->id);
  const IDProperty *group = properties ?
                                IDP_GetPropertyTypeFromGroup(properties, STATE_NAME, IDP_GROUP) :
                                nullptr;
  if (group) {
    state.width.width = state_get(group, "width", state.width.width);
    state.width.window_width = state_get(group, "window_width", state.width.window_width);
    state.width.ui_scale = state_get(group, "ui_scale", state.width.ui_scale);
    state.width.user_width = state_get(group, "user_width", state.width.user_width);
    state.factor = state_get(group, "factor", state.factor);
    state.sidebar_opened = state_get(group, "sidebar_opened", state.sidebar_opened);
    state.visible = state_get(group, "visible", state.visible);
  }
  return state;
}

static void state_write(bScreen *screen, const PanelState &state)
{
  IDProperty *properties = IDP_EnsureProperties(&screen->id);
  IDProperty *group = IDP_GetPropertyTypeFromGroup(properties, STATE_NAME, IDP_GROUP);
  if (!group) {
    group = bke::idprop::create_group(STATE_NAME).release();
    IDP_ReplaceInGroup(properties, group);
  }
  state_set(group, "width", state.width.width);
  state_set(group, "window_width", state.width.window_width);
  state_set(group, "ui_scale", state.width.ui_scale);
  state_set(group, "user_width", state.width.user_width);
  state_set(group, "factor", state.factor);
  state_set(group, "sidebar_opened", state.sidebar_opened);
  state_set(group, "visible", state.visible);
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Show and Hide
 * \{ */

static bool window_is_portrait(const wmWindow *win)
{
  rcti rect;
  WM_window_rect_calc(win, &rect);
  return BLI_rcti_size_y(&rect) > BLI_rcti_size_x(&rect);
}

/** Full screen and temporary windows use a screen of their own. */
static bool screen_can_have_panel(const wmWindow *win, const bScreen *screen)
{
  return screen->state == SCREENNORMAL && !WM_window_is_temp_screen(win);
}

/** All areas moved, and the button in the top bar shows whether the panel is open. */
static void tag_layout_changed(const wmWindow *win, bScreen *screen)
{
  ED_screen_areas_iter (win, screen, area) {
    ED_area_tag_redraw(area);
  }
  screen->do_refresh = true;
  BKE_icon_changed(screen->id.icon_id);
}

static void hide_sidebars(bContext *C, bScreen *screen)
{
  for (ScrArea &area : screen->areabase) {
    if (area.spacetype != SPACE_VIEW3D) {
      continue;
    }
    for (ARegion &region : area.regionbase) {
      if (region.regiontype == RGN_TYPE_UI && (region.flag & RGN_FLAG_HIDDEN) == 0) {
        /* The tabs stay beside the panel, that changes nothing in the file. */
        if (ED_sidebar_of_view_ios(&area, &region)) {
          ED_sidebar_tabs_only_set_ios(&region, true);
          ED_area_tag_region_size_update(&area, &region);
          continue;
        }
        region.flag |= RGN_FLAG_HIDDEN;
        /* The screen refresh initializes the area. */
        ED_region_visibility_change_update_ex(C, &area, &region, true, false);
      }
    }
  }
  screen->do_refresh = true;
}

/** Fill a new area, with the hidden editor when there is one. */
static ScrArea *panel_area_create(const Scene *scene,
                                  ListBaseT<SpaceLink> &hidden,
                                  const eSpace_Type space_type)
{
  ScrArea *area = MEM_new<ScrArea>(__func__);
  area->spacetype = space_type;
  area->type = BKE_spacetype_from_id(space_type);
  if (SpaceLink *space = pop_space(hidden, space_type)) {
    BLI_addhead(&area->spacedata, space);
    area->regionbase = space->regionbase;
    space->regionbase.clear_no_delete();
  }
  else {
    screen_area_spacelink_add(scene, area, space_type);
  }
  return area;
}

static bool panel_show(ReportList *reports, const wmWindow *win, bScreen *screen)
{
  PanelState state = state_read(screen);
  const ScreenRect bounds = screen_bounds(*screen);
  const int width = target_width(bounds.width(), UI_SCALE_FAC, state.width.user_width);
  if (!areas_fit(*screen,
                 {},
                 bounds.xmin,
                 bounds.xmin + width,
                 bounds.xmax,
                 int(AREAMINX * UI_SCALE_FAC)))
  {
    BKE_report(reports, RPT_WARNING, "Not enough room for the layers panel");
    return false;
  }

  /* Anything still flagged is an area the user turned into something else. */
  clear_area_flags(*screen);

  const Scene *scene = WM_window_get_active_scene(win);
  ListBaseT<SpaceLink> hidden = detach_hidden_spaces(*screen);
  PanelAreas panel;
  panel.outliner = panel_area_create(scene, hidden, SPACE_OUTLINER);
  panel.properties = panel_area_create(scene, hidden, SPACE_PROPERTIES);
  /* Normally empty: the panel has one editor of each type. */
  BKE_spacedata_freelist(&hidden);

  open_column(*screen, panel, width, std::clamp(state.factor, 0.1f, 0.9f));

  state.width.width = width;
  state.width.window_width = bounds.width();
  state.width.ui_scale = UI_SCALE_FAC;
  state.sidebar_opened = 0;
  state.visible = 1;
  state_write(screen, state);

  /* In portrait the screen refresh hides the sidebar. */
  tag_layout_changed(win, screen);
  return true;
}

/** Leave an editor of the hidden panel with its owner. */
static void hidden_space_store(ScrArea &owner, SpaceLink *space)
{
  ListBaseT<SpaceLink> spaces = {nullptr, nullptr};
  BLI_addtail(&spaces, space);
  attach_hidden_spaces(owner, spaces);
}

/** Free older hidden editors of a type, so the screen never has two. */
static void hidden_space_free(bScreen *screen, const eSpace_Type space_type)
{
  ListBaseT<SpaceLink> hidden = detach_hidden_spaces(*screen);
  ListBaseT<SpaceLink> old = {nullptr, nullptr};
  while (SpaceLink *space = pop_space(hidden, space_type)) {
    BLI_addtail(&old, space);
  }
  BKE_spacedata_freelist(&old);
  if (ScrArea *owner = largest_view3d(*screen)) {
    attach_hidden_spaces(*owner, hidden);
  }
  BKE_spacedata_freelist(&hidden);
}

/** Take the active editor out of an area that was exited, together with its regions. */
static SpaceLink *active_space_take(ScrArea &area)
{
  SpaceLink *space = area.spacedata.first();
  BLI_remlink(&area.spacedata, space);
  space->regionbase = area.regionbase;
  area.regionbase.clear_no_delete();
  return space;
}

/** The normal case: the panel is a column, so hiding it exactly undoes showing it. */
static void panel_hide_column(bContext *C, bScreen *screen, const PanelAreas &panel)
{
  const int xmin = screen_bounds(*screen).xmin;
  for (ScrArea *area : {panel.outliner, panel.properties}) {
    if (!area) {
      continue;
    }
    hidden_space_free(screen, eSpace_Type(area->spacetype));
    ED_area_exit(C, area);
    hidden_space_store(*largest_view3d(*screen), active_space_take(*area));
    BLI_remlink(&screen->areabase, area);
    BKE_screen_area_free(area);
    MEM_delete(area);
  }
  close_column(*screen, xmin);
}

/** The user rearranged the panel: close its areas the way Blender closes any area. */
static bool panel_hide_areas(bContext *C, ReportList *reports, bScreen *screen)
{
  for (int i = 0; i < 2; i++) {
    /* Closing an area can replace others, so look again each time. */
    const PanelAreas panel = find_areas(*screen);
    ScrArea *area = panel.properties ? panel.properties : panel.outliner;
    if (!area) {
      break;
    }
    /* Keep a copy, since the area is only gone once closing worked. */
    const eSpace_Type space_type = eSpace_Type(area->spacetype);
    ScrArea *copy = MEM_new<ScrArea>(__func__);
    BKE_area_copy(copy, area);
    SpaceLink *space = active_space_take(*copy);
    BKE_screen_area_free(copy);
    MEM_delete(copy);

    if (!screen_area_close(C, reports, screen, area)) {
      ListBaseT<SpaceLink> unused = {nullptr, nullptr};
      BLI_addtail(&unused, space);
      BKE_spacedata_freelist(&unused);
      return false;
    }
    hidden_space_free(screen, space_type);
    ScrArea *owner = largest_view3d(*screen);
    BLI_assert(owner);
    hidden_space_store(*owner, space);
  }
  return !find_areas(*screen).any();
}

/**
 * \note Frees areas, so callers must not use the context's area or region afterwards.
 */
static bool panel_hide(bContext *C, ReportList *reports, wmWindow *win, bScreen *screen)
{
  const PanelAreas panel = find_areas(*screen);
  if (!panel.any() || !largest_view3d(*screen)) {
    return false;
  }
  PanelState state = state_read(screen);

  wmWindow *prev_win = CTX_wm_window(C);
  CTX_wm_window_set(C, win);

  bool success = true;
  if (is_left_column(*screen, panel)) {
    if (panel.outliner && panel.properties) {
      state.factor = float(screen_geom_area_height(panel.properties)) /
                     float(screen_bounds(*screen).height());
    }
    panel_hide_column(C, screen, panel);
  }
  else {
    success = panel_hide_areas(C, reports, screen);
  }

  /* The context and the active region can be from a freed area. */
  CTX_wm_window_set(C, prev_win);
  screen->active_region = nullptr;

  if (success) {
    clear_area_flags(*screen);
  }
  state.visible = !success;
  state.sidebar_opened = 0;
  state_write(screen, state);
  tag_layout_changed(win, screen);
  return success;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Screen Refresh
 * \{ */

void screen_layers_panel_region_shown_ios(bContext *C, const ScrArea *area, const ARegion *region)
{
  if (!area || !region || area->spacetype != SPACE_VIEW3D || region->regiontype != RGN_TYPE_UI ||
      (region->flag & RGN_FLAG_HIDDEN) || ED_sidebar_tabs_only_ios(region))
  {
    return;
  }
  const wmWindow *win = CTX_wm_window(C);
  if (!win) {
    return;
  }
  bScreen *screen = WM_window_get_active_screen(win);
  if (!screen_can_have_panel(win, screen) || BLI_findindex(&screen->areabase, area) == -1 ||
      !window_is_portrait(win) || !find_areas(*screen).any())
  {
    return;
  }
  /* Areas are in use now, so hide the panel in the screen refresh. */
  PanelState state = state_read(screen);
  state.sidebar_opened = 1;
  state_write(screen, state);
  WM_event_add_notifier(C, NC_SCREEN | NA_EDITED, nullptr);
}

static bool sidebar_is_open(const bScreen *screen)
{
  for (const ScrArea &area : screen->areabase) {
    if (area.spacetype == SPACE_VIEW3D) {
      const ARegion *region = BKE_area_find_region_type(&area, RGN_TYPE_UI);
      if (region && (region->flag & RGN_FLAG_HIDDEN) == 0 && !ED_sidebar_tabs_only_ios(region)) {
        return true;
      }
    }
  }
  return false;
}

void screen_layers_panel_refresh_ios(bContext *C, wmWindow *win, bScreen *screen)
{
  if (!screen_can_have_panel(win, screen)) {
    return;
  }
  PanelState state = state_read(screen);
  const PanelAreas panel = find_areas(*screen);
  if (panel.any()) {
    update_width(*screen, panel, state.width, UI_SCALE_FAC, int(AREAMINX * UI_SCALE_FAC));
    screen_panel_handle_widen_ios(screen);
  }

  if (panel.any() && window_is_portrait(win) && sidebar_is_open(screen)) {
    if (!state.sidebar_opened) {
      /* The panel was opened, or the screen turned with both open. */
      hide_sidebars(C, screen);
    }
    else if (!WM_operator_find_modal_by_type(
                 win, WM_operatortype_find("SCREEN_OT_region_scale", false)))
    {
      state_write(screen, state);
      panel_hide(C, nullptr, win, screen);
      return;
    }
    /* Otherwise a finger is dragging the sidebar: the end of the drag refreshes again. */
  }
  else {
    state.sidebar_opened = 0;
  }
  if (state.visible != int(panel.any())) {
    state.visible = panel.any();
    tag_layout_changed(win, screen);
  }
  state_write(screen, state);
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Layers Panel Operator
 * \{ */

static bool layers_panel_poll(bContext *C)
{
  const wmWindow *win = CTX_wm_window(C);
  const bScreen *screen = CTX_wm_screen(C);
  return win && screen && screen_can_have_panel(win, screen) && largest_view3d(*screen);
}

static wmOperatorStatus layers_panel_exec(bContext *C, wmOperator *op)
{
  wmWindow *win = CTX_wm_window(C);
  bScreen *screen = CTX_wm_screen(C);

  if (!find_areas(*screen).any()) {
    if (!panel_show(op->reports, win, screen)) {
      return OPERATOR_CANCELLED;
    }
    WM_event_add_notifier(C, NC_SCREEN | NA_EDITED, nullptr);
    return OPERATOR_FINISHED;
  }

  const bool success = panel_hide(C, op->reports, win, screen);
  if (!success) {
    BKE_report(op->reports, RPT_WARNING, "Unable to hide the layers panel");
  }
  /* The button may have been in an area that is gone. Same as #SCREEN_OT_area_close. */
  CTX_wm_window_set(C, nullptr);
  WM_event_add_notifier(C, NC_SCREEN | NA_EDITED, nullptr);
  return success ? OPERATOR_FINISHED : OPERATOR_CANCELLED;
}

static void SCREEN_OT_ios_layers_panel(wmOperatorType *ot)
{
  ot->name = "Layers Panel";
  ot->description = "Show or hide the object list and its settings";
  ot->idname = "SCREEN_OT_ios_layers_panel";

  ot->exec = layers_panel_exec;
  ot->poll = layers_panel_poll;
}

void screen_layers_panel_operatortypes_ios()
{
  WM_operatortype_append(SCREEN_OT_ios_layers_panel);
}

/** \} */

}  // namespace blender

#endif /* OS_IOS */
