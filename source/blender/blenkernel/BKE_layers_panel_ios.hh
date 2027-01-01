/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup bke
 *
 * iPad layers panel: an Outliner above a Properties editor, as a column at the left edge of the
 * screen. This is the part that only needs screen data: which areas belong to the panel, where the
 * editors of a hidden panel are kept, and how areas move to make room for the column.
 *
 * Only call this from code inside `#if OS_IOS`.
 */

#pragma once

#include <algorithm>
#include <cmath>

#include "MEM_guardedalloc.h"

#include "BLI_assert.hh"
#include "BLI_listbase.hh"
#include "BLI_utildefines.hh"

#include "BKE_screen.hh"

#include "DNA_screen_types.h"
#include "DNA_space_types.h"

namespace blender::layers_panel_ios {

/** Normal width in interface units, the same units as region sizes. Not screen points. */
constexpr int PANEL_WIDTH = 320;
/** The most of the screen's width the panel takes when it is placed for the user. */
constexpr float PANEL_WIDTH_FACTOR_MAX = 0.45f;
/** Share of the panel's height used by the Properties editor, below the Outliner. */
constexpr float PROPERTIES_FACTOR = 0.65f;

/* -------------------------------------------------------------------- */
/** \name Panel Areas
 * \{ */

struct PanelAreas {
  ScrArea *outliner = nullptr;
  ScrArea *properties = nullptr;

  bool any() const
  {
    return outliner || properties;
  }
};

/**
 * An area is part of the panel while it has the panel's flag and still shows the panel's editor.
 * When the user turned one half into a second Outliner or Properties editor, only the one in its
 * normal place counts: the upper Outliner and the lower Properties editor.
 */
inline PanelAreas find_areas(const bScreen &screen)
{
  PanelAreas panel;
  for (ScrArea &area : screen.areabase) {
    if ((area.flag & AREA_FLAG_IOS_PANEL) == 0) {
      continue;
    }
    if (area.spacetype == SPACE_OUTLINER) {
      if (!panel.outliner || area.v1->vec.y > panel.outliner->v1->vec.y) {
        panel.outliner = &area;
      }
    }
    else if (area.spacetype == SPACE_PROPERTIES) {
      if (!panel.properties || area.v1->vec.y < panel.properties->v1->vec.y) {
        panel.properties = &area;
      }
    }
  }
  return panel;
}

inline void clear_area_flags(bScreen &screen)
{
  for (ScrArea &area : screen.areabase) {
    area.flag &= ~AREA_FLAG_IOS_PANEL;
  }
}

/** The largest 3D viewport, measured by its corners since `winx` can be out of date. */
inline ScrArea *largest_view3d(const bScreen &screen, const ScrArea *exclude = nullptr)
{
  ScrArea *largest = nullptr;
  int largest_size = -1;
  for (ScrArea &area : screen.areabase) {
    if (area.spacetype != SPACE_VIEW3D || &area == exclude) {
      continue;
    }
    const int size = (area.v3->vec.x - area.v1->vec.x) * (area.v3->vec.y - area.v1->vec.y);
    if (size > largest_size) {
      largest_size = size;
      largest = &area;
    }
  }
  return largest;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Editors of the Hidden Panel
 *
 * They wait in the list of inactive editors of a 3D viewport, which Blender already saves, copies
 * and keeps up to date when data is deleted.
 * \{ */

inline bool is_hidden_space(const SpaceLink &space)
{
  return (space.link_flag & SPACE_FLAG_IOS_PANEL_HIDDEN) != 0;
}

/** The first editor after \a space that belongs to the area itself. */
inline SpaceLink *next_own_space(const SpaceLink &space)
{
  SpaceLink *next = space.next;
  while (next && is_hidden_space(*next)) {
    next = next->next;
  }
  return next;
}

/**
 * Take the hidden editors out of an area. An active editor stays: if it has the flag, for example
 * because a file was edited on a desktop, it is in use and the flag is wrong.
 */
inline ListBaseT<SpaceLink> detach_hidden_spaces(ScrArea &area)
{
  ListBaseT<SpaceLink> hidden = {nullptr, nullptr};
  if (SpaceLink *active = area.spacedata.first()) {
    active->link_flag &= ~SPACE_FLAG_IOS_PANEL_HIDDEN;
  }
  for (SpaceLink &space : area.spacedata.items_mutable()) {
    if (is_hidden_space(space)) {
      BLI_remlink(&area.spacedata, &space);
      BLI_addtail(&hidden, &space);
    }
  }
  return hidden;
}

/** Always at the end, so the area's own editors keep their order. */
inline void attach_hidden_spaces(ScrArea &area, ListBaseT<SpaceLink> &spaces)
{
  BLI_assert(spaces.is_empty() || !area.spacedata.is_empty());
  for (SpaceLink &space : spaces.items_mutable()) {
    BLI_remlink(&spaces, &space);
    space.link_flag = eSpace_Link_Flag(SPACE_FLAG_IOS_PANEL_HIDDEN);
    BLI_addtail(&area.spacedata, &space);
  }
}

/** Take the hidden editors out of every area of the screen. */
inline ListBaseT<SpaceLink> detach_hidden_spaces(bScreen &screen)
{
  ListBaseT<SpaceLink> hidden = {nullptr, nullptr};
  for (ScrArea &area : screen.areabase) {
    ListBaseT<SpaceLink> spaces = detach_hidden_spaces(area);
    for (SpaceLink &space : spaces.items_mutable()) {
      BLI_remlink(&spaces, &space);
      BLI_addtail(&hidden, &space);
    }
  }
  return hidden;
}

/** Take the first editor of a type out of a list, null when there is none. */
inline SpaceLink *pop_space(ListBaseT<SpaceLink> &spaces, const int space_type)
{
  for (SpaceLink &space : spaces) {
    if (space.spacetype == space_type) {
      BLI_remlink(&spaces, &space);
      space.link_flag = eSpace_Link_Flag(0);
      return &space;
    }
  }
  return nullptr;
}

/**
 * Before an area is removed: hand its hidden editors to another 3D viewport of the screen. Without
 * one they stay where they are.
 */
inline void rescue_hidden_spaces(bScreen &screen, ScrArea &area)
{
  ScrArea *owner = largest_view3d(screen, &area);
  if (!owner) {
    return;
  }
  ListBaseT<SpaceLink> spaces = detach_hidden_spaces(area);
  attach_hidden_spaces(*owner, spaces);
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Screen Geometry
 * \{ */

struct ScreenRect {
  int xmin = 0, xmax = 0, ymin = 0, ymax = 0;

  int width() const
  {
    return xmax - xmin;
  }
  int height() const
  {
    return ymax - ymin;
  }
};

inline ScreenRect screen_bounds(const bScreen &screen)
{
  ScreenRect bounds;
  bool first = true;
  for (const ScrArea &area : screen.areabase) {
    if (first) {
      bounds = {area.v1->vec.x, area.v3->vec.x, area.v1->vec.y, area.v3->vec.y};
      first = false;
      continue;
    }
    bounds.xmin = std::min<int>(bounds.xmin, area.v1->vec.x);
    bounds.xmax = std::max<int>(bounds.xmax, area.v3->vec.x);
    bounds.ymin = std::min<int>(bounds.ymin, area.v1->vec.y);
    bounds.ymax = std::max<int>(bounds.ymax, area.v3->vec.y);
  }
  return bounds;
}

/** Whether the panel's areas are exactly one column over the full height of the left edge. */
inline bool is_left_column(const bScreen &screen, const PanelAreas &panel)
{
  if (!panel.any()) {
    return false;
  }
  const ScrArea *lower = panel.properties ? panel.properties : panel.outliner;
  const ScrArea *upper = panel.outliner ? panel.outliner : panel.properties;
  const ScreenRect bounds = screen_bounds(screen);
  return lower->v1->vec.x == bounds.xmin && upper->v1->vec.x == bounds.xmin &&
         lower->v3->vec.x == upper->v3->vec.x && lower->v3->vec.x < bounds.xmax &&
         lower->v1->vec.y == bounds.ymin && upper->v3->vec.y == bounds.ymax &&
         (lower == upper || lower->v3->vec.y == upper->v1->vec.y);
}

inline int column_width(const PanelAreas &panel)
{
  const ScrArea *area = panel.outliner ? panel.outliner : panel.properties;
  return area->v3->vec.x - area->v1->vec.x;
}

/** The width to give the panel. \a user_width is in interface units, 0 for the normal width. */
inline int target_width(const int screen_width, const float ui_scale, const float user_width)
{
  const float width = (user_width > 0.0f ? user_width : float(PANEL_WIDTH)) * ui_scale;
  return int(std::lround(std::min(width, float(screen_width) * PANEL_WIDTH_FACTOR_MAX)));
}

inline int map_x(
    const int x, const int from_min, const int from_max, const int to_min, const int to_max)
{
  if (from_max <= from_min) {
    return to_min;
  }
  return to_min + int(std::lround(double(x - from_min) * double(to_max - to_min) /
                                  double(from_max - from_min)));
}

/** Whether every area outside the panel keeps at least \a min_width when squeezed or stretched. */
inline bool areas_fit(const bScreen &screen,
                      const PanelAreas &panel,
                      const int from_min,
                      const int to_min,
                      const int xmax,
                      const int min_width)
{
  for (const ScrArea &area : screen.areabase) {
    if (ELEM(&area, panel.outliner, panel.properties)) {
      continue;
    }
    if (map_x(area.v3->vec.x, from_min, xmax, to_min, xmax) -
            map_x(area.v1->vec.x, from_min, xmax, to_min, xmax) <
        min_width)
    {
      return false;
    }
  }
  return true;
}

/** Move all corners from \a from_min to the right edge, so they start at \a to_min instead. */
inline void remap_columns(bScreen &screen, const int from_min, const int to_min, const int xmax)
{
  for (ScrVert &vert : screen.vertbase) {
    if (vert.vec.x >= from_min) {
      vert.vec.x = short(map_x(vert.vec.x, from_min, xmax, to_min, xmax));
    }
  }
}

/** Merge corners that meet, and drop edges and corners no area uses. */
inline void clean_geometry(bScreen &screen)
{
  /* These are only valid while an operation runs, and files can hold old values. */
  for (ScrVert &vert : screen.vertbase) {
    vert.newv = nullptr;
    vert.flag = 0;
  }
  for (ScrEdge &edge : screen.edgebase) {
    edge.flag = 0;
  }
  BKE_screen_remove_double_scrverts(&screen);
  BKE_screen_remove_double_scredges(&screen);
  BKE_screen_remove_unused_scredges(&screen);
  BKE_screen_remove_unused_scrverts(&screen);
}

inline ScrVert *add_vert(bScreen &screen, const int x, const int y)
{
  ScrVert *vert = MEM_new<ScrVert>(__func__);
  vert->vec.x = short(x);
  vert->vec.y = short(y);
  BLI_addtail(&screen.vertbase, vert);
  return vert;
}

inline void add_edge(bScreen &screen, ScrVert *v1, ScrVert *v2)
{
  ScrEdge *edge = MEM_new<ScrEdge>(__func__);
  edge->v1 = v1;
  edge->v2 = v2;
  BLI_addtail(&screen.edgebase, edge);
}

/** Give an area new corners. Call #clean_geometry once all areas are placed. */
inline void place_area(bScreen &screen, ScrArea &area, const ScreenRect &rect)
{
  area.v1 = add_vert(screen, rect.xmin, rect.ymin);
  area.v2 = add_vert(screen, rect.xmin, rect.ymax);
  area.v3 = add_vert(screen, rect.xmax, rect.ymax);
  area.v4 = add_vert(screen, rect.xmax, rect.ymin);
  add_edge(screen, area.v1, area.v2);
  add_edge(screen, area.v2, area.v3);
  add_edge(screen, area.v3, area.v4);
  add_edge(screen, area.v4, area.v1);
}

/** Place both halves of the panel in a free column. \a factor is the Properties editor's share. */
inline void place_panel(bScreen &screen,
                        const PanelAreas &panel,
                        const ScreenRect &column,
                        const float factor)
{
  ScreenRect lower = column;
  ScreenRect upper = column;
  lower.ymax = upper.ymin = column.ymin + int(std::lround(float(column.height()) * factor));
  place_area(screen, *panel.properties, lower);
  place_area(screen, *panel.outliner, upper);
  panel.properties->flag |= AREA_FLAG_IOS_PANEL;
  panel.outliner->flag |= AREA_FLAG_IOS_PANEL;
}

/** Squeeze all areas to the right and put two areas, not in the screen yet, in the free column. */
inline void open_column(bScreen &screen,
                        const PanelAreas &panel,
                        const int width,
                        const float factor)
{
  const ScreenRect bounds = screen_bounds(screen);
  remap_columns(screen, bounds.xmin, bounds.xmin + width, bounds.xmax);
  ScreenRect column = bounds;
  column.xmax = bounds.xmin + width;
  place_panel(screen, panel, column, factor);
  BLI_addtail(&screen.areabase, panel.properties);
  BLI_addtail(&screen.areabase, panel.outliner);
  clean_geometry(screen);
}

/** Stretch the other areas over the panel's column, after its areas left the screen. */
inline void close_column(bScreen &screen, const int xmin)
{
  clean_geometry(screen);
  const ScreenRect bounds = screen_bounds(screen);
  remap_columns(screen, bounds.xmin, xmin, bounds.xmax);
}

/** Change the width of the panel. Only for a panel that #is_left_column. */
inline void resize_column(bScreen &screen, const PanelAreas &panel, const int width)
{
  const ScreenRect bounds = screen_bounds(screen);
  remap_columns(screen, bounds.xmin + column_width(panel), bounds.xmin + width, bounds.xmax);
}

/** Where the panel was last placed, to tell a width the user dragged from a changed window. */
struct WidthState {
  /** Panel and window width in pixels. A window width of 0 means the panel was never placed. */
  int width = 0;
  int window_width = 0;
  float ui_scale = 0.0f;
  /** Width the user dragged the panel to, in interface units. 0 for the normal width. */
  float user_width = 0.0f;
};

/**
 * Call after the areas were fitted to the window, which scales the panel like everything else.
 * Remembers a width the user dragged, and places the panel again when the window or the interface
 * scale changed. The panel keeps its scaled width if the other areas would get too narrow.
 */
inline void update_width(bScreen &screen,
                         const PanelAreas &panel,
                         WidthState &state,
                         const float ui_scale,
                         const int min_width)
{
  if (!is_left_column(screen, panel)) {
    return;
  }
  const ScreenRect bounds = screen_bounds(screen);
  const int width = column_width(panel);
  if (state.window_width > 0) {
    const float window_scale = float(bounds.width()) / float(state.window_width);
    /* A slow drag moves a pixel at a time, so compare with where the panel was placed. */
    if (std::abs(float(width) - float(state.width) * window_scale) > 3.0f) {
      state.user_width = float(width) / window_scale / state.ui_scale;
      state.width = int(std::lround(float(width) / window_scale));
    }
  }
  if (bounds.width() == state.window_width && ui_scale == state.ui_scale) {
    return;
  }
  const int target = target_width(bounds.width(), ui_scale, state.user_width);
  if (areas_fit(screen, panel, bounds.xmin + width, bounds.xmin + target, bounds.xmax, min_width))
  {
    resize_column(screen, panel, target);
  }
  state.width = column_width(panel);
  state.window_width = bounds.width();
  state.ui_scale = ui_scale;
}

/**
 * Built-in layouts have the Outliner and the Properties editor in a column on the right: make them
 * the panel, and move them to the left. Another editor in that column stays on the right.
 *
 * \return false, with nothing changed, for a layout without a 3D viewport or without that column,
 * and for one that already has a panel, shown or hidden.
 */
inline bool move_right_column_to_left(bScreen &screen)
{
  if (!largest_view3d(screen)) {
    return false;
  }
  for (const ScrArea &area : screen.areabase) {
    if (area.flag & AREA_FLAG_IOS_PANEL) {
      return false;
    }
    for (const SpaceLink &space : area.spacedata) {
      if (is_hidden_space(space)) {
        return false;
      }
    }
  }

  const ScreenRect bounds = screen_bounds(screen);
  PanelAreas panel;
  ScrArea *other = nullptr;
  int column_xmin = bounds.xmax;
  int column_height = 0;
  for (const ScrArea &area : screen.areabase) {
    if (area.v3->vec.x == bounds.xmax) {
      column_xmin = std::min<int>(column_xmin, area.v1->vec.x);
    }
  }
  for (ScrArea &area : screen.areabase) {
    if (area.v3->vec.x != bounds.xmax) {
      continue;
    }
    if (area.v1->vec.x != column_xmin) {
      return false;
    }
    column_height += area.v3->vec.y - area.v1->vec.y;

    ScrArea *extra = &area;
    if (area.spacetype == SPACE_PROPERTIES && !panel.properties) {
      std::swap(extra, panel.properties);
    }
    else if (area.spacetype == SPACE_OUTLINER &&
             (!panel.outliner || area.v1->vec.y > panel.outliner->v1->vec.y))
    {
      std::swap(extra, panel.outliner);
    }
    if (extra) {
      if (other) {
        return false;
      }
      other = extra;
    }
  }
  if (!panel.outliner || !panel.properties || column_height != bounds.height() ||
      column_xmin <= bounds.xmin)
  {
    return false;
  }

  const int width = bounds.xmax - column_xmin;
  const float factor = other ? PROPERTIES_FACTOR :
                               float(panel.properties->v3->vec.y - bounds.ymin) /
                                   float(bounds.height());
  if (other) {
    ScreenRect right = bounds;
    right.xmin = column_xmin;
    place_area(screen, *other, right);
    remap_columns(screen, bounds.xmin, bounds.xmin + width, bounds.xmax);
  }
  else {
    for (ScrVert &vert : screen.vertbase) {
      vert.vec.x = short(std::min<int>(vert.vec.x + width, bounds.xmax));
    }
  }
  ScreenRect column = bounds;
  column.xmax = bounds.xmin + width;
  place_panel(screen, panel, column, factor);
  clean_geometry(screen);
  return true;
}

/** \} */

}  // namespace blender::layers_panel_ios
