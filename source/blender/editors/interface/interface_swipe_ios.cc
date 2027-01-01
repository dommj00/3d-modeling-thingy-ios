/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * iPad: one finger scrolls the object list, the setting tabs, the settings, the toolbar and the
 * rows of the file screen.
 *
 * The press of a finger (and of a Pencil on empty space) is held back here until it is clear what
 * it is. A tap gets it back at once, as it lifts. A swipe scrolls, and the press never reaches a
 * button. A finger that rested first, or a sideways swipe on a number, gets it back and drags.
 * On the list of the file screen a second quick tap also counts only if it is on the same file as
 * the first. Apart from that nothing is kept once the finger is up.
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include <algorithm>
#  include <cmath>
#  include <string>

#  include "MEM_guardedalloc.h"

#  include "BLI_listbase.hh"
#  include "BLI_rect.hh"
#  include "BLI_time.hh"

#  include "BKE_context.hh"
#  include "BKE_global.hh"
#  include "BKE_screen.hh"
#  include "BKE_wm_runtime.hh"

#  include "DNA_screen_types.h"
#  include "DNA_space_types.h"
#  include "DNA_userdef_types.h"
#  include "DNA_windowmanager_types.h"

#  include "ED_file_screen_ios.hh"
#  include "ED_outliner.hh"
#  include "ED_screen.hh"
#  include "ED_sidebar_ios.hh"
#  include "ED_toolbar_ios.hh"

#  include "UI_view2d.hh"

#  include "WM_api.hh"
#  include "WM_types.hh"

#  include "GHOST_IOSFinger.hh"

#  include "interface_dropdown_ios.hh"
#  include "interface_intern.hh"
#  include "UI_swipe_ios.hh"
#  include "interface_swipe_rules_ios.hh"
#  include "wm_event_system.hh"

#  include "../screen/screen_intern.hh"

namespace blender::ui {

using dropdown_ios::Touch;
using dropdown_ios::touch_handle;
using dropdown_ios::TouchEvent;
using dropdown_ios::TouchResult;

namespace {

enum class Phase {
  Idle,
  /** The press is held back. */
  Waiting,
  Scrolling,
  /** Everything up to the release is used up. */
  Swallow,
  /** The press was given back: the buttons follow the finger. */
  Passed,
};

/** Where the finger is working. Checked before each use, as any of it can go away. */
struct Place {
  wmWindow *win = nullptr;
  const Main *bmain = nullptr;
  const bScreen *screen = nullptr;
  ScrArea *area = nullptr;
  ARegion *region = nullptr;
  int size[2] = {0, 0};
};

struct State {
  Phase phase = Phase::Idle;
  Place place;
  Touch touch;
  wmEvent press = {};
  /** The replayed press, which must not be held a second time. */
  const wmEvent *replayed = nullptr;
  SwipeSpeed speed;
  bool can_scroll = false;
  bool sideways_button = false;
  bool in_list = false;
  /** On the tabs of the sidebar, which scroll apart from the settings. */
  bool in_tabs = false;
  /** This touch only stopped the scrolling. */
  bool stops_glide = false;
  float list_rest = 0.0f;
  /** A finger rested on a file: this press and its release open the menu. */
  bool menu_press = false;
  /** A second tap that may do nothing, as its row isn't the one of the first. */
  bool refused = false;
  /** The row of the file screen under the held press, and under the last one that got through. */
  std::string pressed_row;
  std::string tapped_row;

  /** The finger rested, so its next press drags. */
  uint64_t held_finger = 0;
  Place held_place;
  int held_xy[2] = {0, 0};

  wmTimer *glide_timer = nullptr;
  Place glide_place;
  uint64_t glide_finger = 0;
  float glide_speed = 0.0f;
  double glide_time = 0.0;
  /** A finger that landed to stop the scrolling: it presses nothing. */
  uint64_t stop_finger = 0;
};

State state;

bool place_valid(const Place &place, const bContext *C, wmWindow *win)
{
  if (place.win != win || place.bmain != CTX_data_main(C) ||
      place.screen != WM_window_get_active_screen(win))
  {
    return false;
  }
  if (BLI_findindex(&place.screen->areabase, place.area) == -1 ||
      BLI_findindex(&place.area->regionbase, place.region) == -1)
  {
    return false;
  }
  return place.region->runtime->visible && place.region->winx == place.size[0] &&
         place.region->winy == place.size[1];
}

bool region_scrolls_by_finger(const ScrArea *area, const ARegion *region)
{
  if (ED_toolbar_is_bar_ios(region) || ED_sidebar_is_bars_ios(region)) {
    return true;
  }
  if (area->spacetype == SPACE_OUTLINER) {
    return region->regiontype == RGN_TYPE_WINDOW;
  }
  /* The rows of the file screen, and the operator's settings over them. */
  if (ED_file_screen_area_ios(area)) {
    return ELEM(region->regiontype, RGN_TYPE_WINDOW, RGN_TYPE_TOOL_PROPS);
  }
  if (area->spacetype == SPACE_PROPERTIES) {
    return ELEM(region->regiontype, RGN_TYPE_WINDOW, RGN_TYPE_NAV_BAR);
  }
  return false;
}

/** The region under the finger, or nothing if something else has the say there. */
bool find_place(const bContext *C, wmWindow *win, const int xy[2], Place &r_place)
{
  const bScreen *screen = WM_window_get_active_screen(win);
  for (const ARegion &region : screen->regionbase) {
    /* A menu or popup is open: it has its own finger rule. */
    if (region.regiontype == RGN_TYPE_TEMPORARY &&
        !(screen->tool_tip && screen->tool_tip->region == &region))
    {
      return false;
    }
  }
  for (const wmEventHandler &handler_base : win->runtime->modalhandlers) {
    if (handler_base.type == WM_HANDLER_TYPE_OP) {
      const wmEventHandler_Op &handler = reinterpret_cast<const wmEventHandler_Op &>(handler_base);
      if (handler.op && (handler.op->type->flag & OPTYPE_BLOCKING)) {
        return false;
      }
    }
  }
  ScrArea *area = BKE_screen_find_area_xy(screen, SPACE_TYPE_ANY, xy);
  if (area == nullptr) {
    return false;
  }
  ARegion *region = BKE_area_find_region_xy(area, RGN_TYPE_ANY, xy);
  if (region == nullptr || !region_scrolls_by_finger(area, region) ||
      ED_area_actionzone_find_xy(area, xy) != nullptr)
  {
    return false;
  }
  r_place = {win, CTX_data_main(C), screen, area, region, {region->winx, region->winy}};
  return true;
}

bool view_can_scroll(const View2D &v2d)
{
  return !(v2d.keepofs & V2D_LOCKOFS_Y) &&
         BLI_rctf_size_y(&v2d.tot) > BLI_rctf_size_y(&v2d.cur) + 1.0f;
}

/** A list inside the settings, only if it has more rows than it shows. */
uiList *long_list_at(const ARegion *region, const int xy[2], float *r_row_height)
{
  Button *listbox = listbox_find_mouse_over_ex(region, xy);
  if (listbox == nullptr || listbox->custom_data == nullptr) {
    return nullptr;
  }
  uiList *ui_list = static_cast<uiList *>(listbox->custom_data);
  const uiListDyn *dyn = ui_list->dyn_data;
  if (dyn == nullptr || dyn->height <= dyn->visual_height || dyn->visual_height <= 0) {
    return nullptr;
  }
  const float aspect = BLI_rctf_size_y(&region->v2d.cur) /
                       float(BLI_rcti_size_y(&region->v2d.mask) + 1);
  *r_row_height = std::max(BLI_rctf_size_y(&listbox->rect) / aspect / dyn->visual_height, 1.0f);
  return ui_list;
}

/** The dotted handle at the right of a section title, which reorders the sections. */
bool on_panel_handle(const ARegion *region, const int xy[2])
{
  for (Block &block : region->runtime->uiblocks) {
    const Panel *panel = block.panel;
    if (panel == nullptr || panel->type == nullptr || panel->type->parent != nullptr ||
        (panel->type->flag & PANEL_TYPE_NO_HEADER))
    {
      continue;
    }
    float x = xy[0], y = xy[1];
    window_to_block_fl(region, &block, &x, &y);
    if (y > block.rect.ymax && y < block.rect.ymax + PNL_HEADER && x <= block.rect.xmax &&
        x > block.rect.xmax - UI_UNIT_X * 1.5f)
    {
      return true;
    }
  }
  return false;
}

/** Widgets that are drawn on or dragged in any direction keep the finger. */
bool button_keeps_finger(const Button *but)
{
  return ELEM(but->type,
              ButtonType::Curve,
              ButtonType::CurveProfile,
              ButtonType::ColorBand,
              ButtonType::HsvCube,
              ButtonType::HsvCircle,
              ButtonType::Unitvec,
              ButtonType::TrackPreview,
              ButtonType::Histogram,
              ButtonType::Waveform,
              ButtonType::Vectorscope,
              ButtonType::Grip,
              ButtonType::Scroll) ||
         button_is_editing(but);
}

bool outliner_row(const Place &place, const int xy[2], rctf *r_rect)
{
  if (place.area->spacetype != SPACE_OUTLINER) {
    return false;
  }
  return ED_outliner_row_at_ios(place.area, place.region, xy[1] - place.region->winrct.ymin, r_rect);
}

/** Scroll by a distance in screen pixels; positive follows a finger going up. */
bool scroll_view(bContext *C, const Place &place, const float pixels)
{
  View2D *v2d = &place.region->v2d;
  const float delta = pixels * BLI_rctf_size_y(&v2d->cur) /
                      float(BLI_rcti_size_y(&v2d->mask) + 1);
  const float before = v2d->cur.ymin;
  v2d->cur.ymin -= delta;
  v2d->cur.ymax -= delta;
  ScrArea *area_prev = CTX_wm_area(C);
  ARegion *region_prev = CTX_wm_region(C);
  CTX_wm_area_set(C, place.area);
  CTX_wm_region_set(C, place.region);
  view2d_curRect_changed(C, v2d);
  view2d_sync(CTX_wm_screen(C), place.area, v2d, V2D_LOCK_COPY);
  CTX_wm_area_set(C, area_prev);
  CTX_wm_region_set(C, region_prev);
  if (place.area->spacetype == SPACE_OUTLINER) {
    ED_region_tag_redraw_no_rebuild(place.region);
  }
  else {
    ED_region_tag_redraw(place.region);
  }
  return std::abs(v2d->cur.ymin - before) > 0.01f;
}

void glide_stop(bContext *C)
{
  if (state.glide_timer) {
    wmWindowManager *wm = CTX_wm_manager(C);
    /* The window the timer belongs to can have been closed, and its timers with it. */
    if (BLI_findindex(&wm->runtime->timers, state.glide_timer) != -1) {
      WM_event_timer_remove(wm, state.glide_timer->win, state.glide_timer);
    }
    state.glide_timer = nullptr;
    for (wmWindow &win : wm->windows) {
      if (&win == state.glide_place.win && place_valid(state.glide_place, C, &win)) {
        ED_region_tag_redraw(state.glide_place.region);
        /* Highlight what is under the cursor now. */
        win.addmousemove = 1;
      }
    }
  }
}

void glide_tick(bContext *C, wmWindow *win)
{
  if (GHOST_IOSFinger_downCount() != state.glide_finger || !place_valid(state.glide_place, C, win))
  {
    state.stop_finger = GHOST_IOSFinger_downCount();
    glide_stop(C);
    return;
  }
  const double now = BLI_time_now_seconds();
  const float duration = std::min(float(now - state.glide_time), 0.05f);
  state.glide_time = now;
  const float moved = swipe_glide_step(state.glide_speed, duration, 30.0f * UI_SCALE_FAC);
  if (!scroll_view(C, state.glide_place, moved) || state.glide_speed == 0.0f) {
    glide_stop(C);
  }
}

void reset(wmWindow *win)
{
  GHOST_IOSFinger_setClaimed(false);
  state.phase = Phase::Idle;
  state.replayed = nullptr;
  if (win) {
    win->addmousemove = 1;
  }
}

void clear_held(const bContext *C, wmWindow *win)
{
  if (state.held_finger != 0) {
    if (place_valid(state.held_place, C, win)) {
      ED_region_tag_redraw(state.held_place.region);
    }
    state.held_finger = 0;
  }
}

/** Put the held press back in front of the event being looked at. */
void replay_press(wmWindow *win, wmEvent *before)
{
  wmEvent *press = MEM_new<wmEvent>(__func__);
  *press = state.press;
  BLI_insertlinkbefore(&win->runtime->event_queue, before, press);
  state.replayed = press;
  state.phase = Phase::Passed;
  GHOST_IOSFinger_setClaimed(true);
}

/**
 * On the list of the file screen, a double tap may only open the file that the first tap was on,
 * in the same folder. While saving it only picks the name, as one tap does.
 */
void file_row_press(const wmWindow *win, wmEvent *event)
{
  const std::string before = state.tapped_row;
  state.tapped_row.clear();
  state.pressed_row.clear();
  state.refused = false;
  bool saves = false;
  if (!ED_file_screen_row_ios(win, event->xy, state.pressed_row, saves) ||
      event->val != KM_DBL_CLICK)
  {
    return;
  }
  if (before.empty()) {
    /* Nothing got through the first time, so this is the first tap. */
    event->val = KM_PRESS;
  }
  else if (before != state.pressed_row) {
    state.refused = true;
  }
  else if (saves) {
    event->val = KM_PRESS;
  }
}

bool press_event(bContext *C, wmWindow *win, wmEvent *event)
{
  const bool finger = event->flag & WM_EVENT_IS_FINGER;
  const bool pencil = !finger && event->tablet.active != EVT_TABLET_NONE;
  if (finger && state.glide_timer && GHOST_IOSFinger_downCount() != state.glide_finger) {
    state.stop_finger = GHOST_IOSFinger_downCount();
  }
  glide_stop(C);
  if (!(finger || pencil)) {
    return false;
  }
  Place place;
  if (!find_place(C, win, event->xy, place)) {
    return false;
  }
  if (finger && state.held_finger == GHOST_IOSFinger_downCount()) {
    /* The finger rested first, so this drags. */
    GHOST_IOSFinger_setClaimed(true);
    state.place = place;
    state.phase = Phase::Passed;
    if (ED_file_screen_area_ios(place.area) && place.region->regiontype == RGN_TYPE_WINDOW) {
      /* The rows have nothing to drag. A long press is a right click there. */
      event->type = RIGHTMOUSE;
      state.menu_press = true;
      state.tapped_row.clear();
      state.pressed_row.clear();
    }
    return false;
  }
  Button *but = button_find_mouse_over_ex(place.region, event->xy, false, false, nullptr, nullptr);
  if (but && button_keeps_finger(but)) {
    return false;
  }
  if (on_panel_handle(place.region, event->xy)) {
    return false;
  }
  if (pencil) {
    /* The Pencil works as it does elsewhere, except that empty space scrolls. */
    rctf row;
    const bool on_label = !but || ELEM(but->type, ButtonType::Label, ButtonType::Roundbox);
    if (!on_label || outliner_row(place, event->xy, &row)) {
      return false;
    }
  }

  float row_height;
  state.place = place;
  state.press = *event;
  state.press.next = state.press.prev = nullptr;
  state.in_list = long_list_at(place.region, event->xy, &row_height) != nullptr;
  state.list_rest = 0.0f;
  state.in_tabs = ED_sidebar_on_tabs_ios(place.region, event->xy);
  state.can_scroll = state.in_tabs ? ED_sidebar_tabs_can_scroll_ios(place.region, event->xy) :
                                     state.in_list || view_can_scroll(place.region->v2d);
  state.sideways_button = but && (ED_toolbar_is_bar_ios(place.region) ||
                                  ELEM(but->type, ButtonType::Num, ButtonType::NumSlider));
  state.speed = {};
  state.stops_glide = finger && state.stop_finger == GHOST_IOSFinger_downCount();
  int scroll;
  touch_handle(state.touch, TouchEvent::Press, event->xy, true, false, false, true, 0.0f, &scroll);
  state.phase = Phase::Waiting;
  return true;
}

void scroll_by(bContext *C, const int scroll, const int xy[2])
{
  state.speed.add(BLI_time_now_seconds(), xy[1]);
  if (scroll == 0) {
    return;
  }
  if (state.in_tabs) {
    ED_sidebar_tabs_scroll_ios(state.place.region, scroll);
    return;
  }
  if (!state.in_list) {
    scroll_view(C, state.place, scroll);
    return;
  }
  float row_height;
  if (uiList *ui_list = long_list_at(state.place.region, state.press.xy, &row_height)) {
    state.list_rest += scroll / row_height;
    const int rows = int(state.list_rest);
    if (rows != 0) {
      state.list_rest -= rows;
      /* The list template keeps this within the list. */
      ui_list->list_scroll = std::max(ui_list->list_scroll + rows, 0);
      ED_region_tag_redraw(state.place.region);
      ED_region_tag_refresh_ui(state.place.region);
    }
  }
}

bool motion_event(bContext *C, wmWindow *win, wmEvent *event)
{
  if (state.phase == Phase::Waiting) {
    int scroll;
    if (touch_handle(state.touch,
                     TouchEvent::Move,
                     event->xy,
                     true,
                     false,
                     false,
                     true,
                     WM_event_drag_threshold(&state.press),
                     &scroll) == TouchResult::Pass)
    {
      return true;
    }
    switch (swipe_use(event->xy[0] - state.press.xy[0],
                      event->xy[1] - state.press.xy[1],
                      state.can_scroll,
                      state.sideways_button))
    {
      case SwipeUse::Scroll:
        state.phase = Phase::Scrolling;
        GHOST_IOSFinger_setClaimed(true);
        break;
      case SwipeUse::Button:
        if (state.refused) {
          state.phase = Phase::Swallow;
          break;
        }
        /* It is a drag, not a second tap. */
        state.press.val = KM_PRESS;
        replay_press(win, event);
        return true;
      case SwipeUse::Nothing:
        state.phase = Phase::Swallow;
        break;
    }
    /* The distance moved while deciding counts too. */
    if (state.phase == Phase::Scrolling) {
      scroll_by(C, event->xy[1] - state.press.xy[1], event->xy);
    }
    return true;
  }
  if (state.phase == Phase::Scrolling) {
    int scroll;
    touch_handle(state.touch, TouchEvent::Move, event->xy, true, false, false, true, 0.0f, &scroll);
    scroll_by(C, scroll, event->xy);
    return true;
  }
  return state.phase == Phase::Swallow;
}

bool release_event(bContext *C, wmWindow *win, wmEvent *event)
{
  const bool cancelled = event->flag & WM_EVENT_FINGER_CANCELLED;
  switch (state.phase) {
    case Phase::Idle:
      clear_held(C, win);
      return false;
    case Phase::Waiting:
      if (cancelled || state.stops_glide || state.refused) {
        reset(win);
        return true;
      }
      /* A tap: the press goes first, then this release. */
      state.tapped_row = state.pressed_row;
      replay_press(win, event);
      return true;
    case Phase::Scrolling: {
      const float speed = cancelled ? 0.0f : state.speed.at(BLI_time_now_seconds());
      if (!state.in_list && !state.in_tabs && std::abs(speed) > 250.0f * UI_SCALE_FAC) {
        state.glide_place = state.place;
        state.glide_speed = speed;
        state.glide_time = BLI_time_now_seconds();
        state.glide_finger = GHOST_IOSFinger_downCount();
        state.glide_timer = WM_event_timer_add(CTX_wm_manager(C), win, TIMER, 1.0 / 60.0);
      }
      ED_region_tag_redraw(state.place.region);
      reset(win);
      return true;
    }
    case Phase::Swallow:
      reset(win);
      return true;
    case Phase::Passed: {
      clear_held(C, win);
      reset(win);
      if (state.menu_press) {
        state.menu_press = false;
        event->type = RIGHTMOUSE;
        return false;
      }
      if (cancelled) {
        /* A drag of objects or a box selection is called off rather than finished. */
        bool blocking = !CTX_wm_manager(C)->runtime->drags.is_empty();
        for (const wmEventHandler &handler_base : win->runtime->modalhandlers) {
          if (handler_base.type == WM_HANDLER_TYPE_OP) {
            const wmEventHandler_Op &handler = reinterpret_cast<const wmEventHandler_Op &>(
                handler_base);
            blocking = blocking || (handler.op && (handler.op->type->flag & OPTYPE_BLOCKING));
          }
        }
        if (blocking) {
          event->type = EVT_ESCKEY;
          event->val = KM_PRESS;
        }
      }
      return false;
    }
  }
  return false;
}

}  // namespace

bool swipe_event_ios(bContext *C, wmWindow *win, wmEvent *event)
{
  if (event->type == TIMER) {
    if (state.glide_timer && event->customdata == state.glide_timer) {
      glide_tick(C, win);
      return true;
    }
    return false;
  }
  if (event == state.replayed) {
    state.replayed = nullptr;
    return false;
  }

  if (state.phase != Phase::Idle && (ISMOUSE_MOTION(event->type) || event->type == LEFTMOUSE)) {
    if (win != state.place.win) {
      return false;
    }
    if (state.phase != Phase::Swallow && !place_valid(state.place, C, win)) {
      /* Closed, turned or replaced under the finger: nothing happens, and no drag goes on. */
      const bool dragging = state.phase == Phase::Passed;
      reset(win);
      clear_held(C, win);
      if (dragging) {
        if (ISMOUSE_MOTION(event->type)) {
          event->type = LEFTMOUSE;
          event->val = KM_RELEASE;
        }
        return false;
      }
      if (!(event->type == LEFTMOUSE && event->val == KM_RELEASE)) {
        state.phase = Phase::Swallow;
        state.place.win = win;
      }
      return true;
    }
  }

  if (ISMOUSE_MOTION(event->type)) {
    if (event->flag & WM_EVENT_FINGER_HELD) {
      Place place;
      if (state.phase == Phase::Idle && find_place(C, win, event->xy, place)) {
        state.held_finger = GHOST_IOSFinger_downCount();
        state.held_place = place;
        state.held_xy[0] = event->xy[0];
        state.held_xy[1] = event->xy[1];
        ED_region_tag_redraw(place.region);
      }
      return false;
    }
    if (state.phase == Phase::Idle && (event->flag & WM_EVENT_IS_FINGER)) {
      /* A finger that rested was lifted without moving. */
      clear_held(C, win);
    }
    return motion_event(C, win, event);
  }
  if (event->type == LEFTMOUSE) {
    /* A second press right after the first arrives as a double click. It is held like any other,
     * or a quick second flick would press what is under the finger. */
    if (ELEM(event->val, KM_PRESS, KM_DBL_CLICK)) {
      /* A press without the release of the one before: start over. */
      if (state.phase != Phase::Idle) {
        reset(win);
      }
      file_row_press(win, event);
      state.menu_press = false;
      if (press_event(C, win, event)) {
        return true;
      }
      if (state.refused) {
        /* A mouse, which isn't held. Everything up to its release is used up. */
        state.phase = Phase::Swallow;
        state.place.win = win;
        return true;
      }
      if (!state.menu_press) {
        state.tapped_row = state.pressed_row;
      }
      return false;
    }
    if (event->val == KM_RELEASE) {
      return release_event(C, win, event);
    }
    /* Clicks are made from the press and release that are handled. */
    return false;
  }
  if (ISKEYBOARD_OR_BUTTON(event->type)) {
    glide_stop(C);
  }
  return false;
}

void swipe_region_draw_ios(const ARegion *region)
{
  const View2D &v2d = region->v2d;
  const bool scrolling = (state.phase == Phase::Scrolling && !state.in_list && !state.in_tabs &&
                          state.place.region == region) ||
                         (state.glide_timer && state.glide_place.region == region);
  if (scrolling && view_can_scroll(v2d)) {
    const float total = BLI_rctf_size_y(&v2d.tot);
    const float shown = BLI_rctf_size_y(&v2d.cur);
    const float height = region->winy;
    const float length = std::max(height * shown / total, 24.0f * UI_SCALE_FAC);
    const float from_top = std::clamp((v2d.tot.ymax - v2d.cur.ymax) / (total - shown), 0.0f, 1.0f);
    rctf line;
    line.xmax = region->winx - 1.0f * UI_SCALE_FAC;
    line.xmin = line.xmax - 2.0f * UI_SCALE_FAC;
    line.ymax = height - from_top * (height - length);
    line.ymin = line.ymax - length;
    const float color[4] = {0.8f, 0.8f, 0.8f, 0.6f};
    draw_roundbox_corner_set(CNR_ALL);
    draw_roundbox_4fv(&line, true, UI_SCALE_FAC, color);
  }

  rctf row;
  if (state.held_finger != 0 && state.held_finger == GHOST_IOSFinger_downCount() &&
      state.held_place.region == region && outliner_row(state.held_place, state.held_xy, &row))
  {
    const float fill[4] = {1.0f, 1.0f, 1.0f, 0.12f};
    const float edge[4] = {1.0f, 1.0f, 1.0f, 0.9f};
    draw_roundbox_corner_set(CNR_ALL);
    draw_roundbox_4fv(&row, true, 6.0f * UI_SCALE_FAC, fill);
    draw_roundbox_4fv(&row, false, 6.0f * UI_SCALE_FAC, edge);
  }
}

}  // namespace blender::ui

#endif /* OS_IOS */
