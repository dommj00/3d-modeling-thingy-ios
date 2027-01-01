/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup bke
 *
 * iPad Character Mode: the timeline is hidden and the editor beside it uses its space.
 *
 * The layout itself is never changed. Corners and editors stay as they are, so files, other
 * windows and turning the mode off need nothing special. Only the place where editors are shown is
 * different, and this is where that place is calculated.
 *
 * Only call this from code inside `#if OS_IOS`.
 */

#pragma once

#include <algorithm>

#include "BLI_listbase.hh"
#include "BLI_rect.hh"
#include "BLI_utildefines.hh"

#include "DNA_action_types.h"
#include "DNA_screen_types.h"
#include "DNA_space_types.h"

namespace blender {

/** The one place to ask whether Character Mode is on. Belongs to the app, not to a file. */
bool BKE_character_mode_enabled_ios();
void BKE_character_mode_set_enabled_ios(bool enabled);

namespace character_mode_ios {

/* -------------------------------------------------------------------- */
/** \name Timelines
 * \{ */

/**
 * In #SpaceAction_Runtime.flag, which is never saved: a timeline that was opened by hand. It stays
 * visible until the mode is turned on again or the file is opened again.
 */
constexpr eSAction_Runtime_Flag RUNTIME_FLAG_KEEP = eSAction_Runtime_Flag(1 << 6);

inline SpaceAction *timeline_get(const ScrArea &area)
{
  if (area.spacetype != SPACE_ACTION) {
    return nullptr;
  }
  SpaceLink *space = area.spacedata.first();
  if (!space || space->spacetype != SPACE_ACTION) {
    return nullptr;
  }
  SpaceAction *action = reinterpret_cast<SpaceAction *>(space);
  return action->mode == SACTCONT_TIMELINE ? action : nullptr;
}

inline bool can_hide(const ScrArea &area)
{
  const SpaceAction *action = timeline_get(area);
  return action && (action->runtime.flag & RUNTIME_FLAG_KEEP) == 0;
}

/** Call for a timeline that the user opened, so it doesn't vanish under the finger. */
inline void keep_visible(SpaceAction &action)
{
  action.runtime.flag |= RUNTIME_FLAG_KEEP;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Placing
 * \{ */

enum class Side { None, Above, Below, Left, Right };

/** More editors than anyone can use on an iPad. With more, nothing is hidden. */
constexpr int AREAS_MAX = 64;

struct Place {
  const ScrArea *area = nullptr;
  /** Up to and including the shared borders, like the corners. */
  rcti rect = {0, 0, 0, 0};
  bool hidden = false;
  /** For hidden ones: where the editors are that use the space. */
  Side side = Side::None;
};

struct Places {
  Place items[AREAS_MAX];
  int size = 0;
  bool any_hidden = false;

  const Place *find(const ScrArea *area) const
  {
    for (int i = 0; i < size; i++) {
      if (items[i].area == area) {
        return &items[i];
      }
    }
    return nullptr;
  }
};

inline rcti corners_rect(const ScrArea &area)
{
  rcti rect;
  rect.xmin = area.v1->vec.x;
  rect.xmax = area.v3->vec.x;
  rect.ymin = area.v1->vec.y;
  rect.ymax = area.v3->vec.y;
  return rect;
}

/** Whether \a rect touches \a side of \a hidden with more than a corner. */
inline bool is_beside(const rcti &hidden, const rcti &rect, const Side side)
{
  const bool overlap_x = std::min(hidden.xmax, rect.xmax) > std::max(hidden.xmin, rect.xmin);
  const bool overlap_y = std::min(hidden.ymax, rect.ymax) > std::max(hidden.ymin, rect.ymin);
  switch (side) {
    case Side::Above:
      return overlap_x && rect.ymin == hidden.ymax;
    case Side::Below:
      return overlap_x && rect.ymax == hidden.ymin;
    case Side::Left:
      return overlap_y && rect.xmax == hidden.xmin;
    case Side::Right:
      return overlap_y && rect.xmin == hidden.xmax;
    case Side::None:
      break;
  }
  return false;
}

/** Whether the editors on this side can grow over the space without a gap or an overlap. */
inline bool can_fill(const Places &places, const Place &hidden, const Side side)
{
  const bool vertical = ELEM(side, Side::Above, Side::Below);
  int length = 0;
  for (int i = 0; i < places.size; i++) {
    const Place &place = places.items[i];
    if (place.hidden || &place == &hidden || !is_beside(hidden.rect, place.rect, side)) {
      continue;
    }
    if (vertical ? (place.rect.xmin < hidden.rect.xmin || place.rect.xmax > hidden.rect.xmax) :
                   (place.rect.ymin < hidden.rect.ymin || place.rect.ymax > hidden.rect.ymax))
    {
      return false;
    }
    length += vertical ? place.rect.xmax - place.rect.xmin : place.rect.ymax - place.rect.ymin;
  }
  return length > 0 && length == (vertical ? hidden.rect.xmax - hidden.rect.xmin :
                                             hidden.rect.ymax - hidden.rect.ymin);
}

inline void fill(Places &places, Place &hidden, const Side side)
{
  const rcti space = hidden.rect;
  for (int i = 0; i < places.size; i++) {
    Place &place = places.items[i];
    if (place.hidden || &place == &hidden || !is_beside(space, place.rect, side)) {
      continue;
    }
    switch (side) {
      case Side::Above:
        place.rect.ymin = space.ymin;
        break;
      case Side::Below:
        place.rect.ymax = space.ymax;
        break;
      case Side::Left:
        place.rect.xmax = space.xmax;
        break;
      case Side::Right:
        place.rect.xmin = space.xmin;
        break;
      case Side::None:
        break;
    }
  }
  hidden.hidden = true;
  hidden.side = side;
  places.any_hidden = true;
}

/**
 * Where every editor is shown while the mode is on. A timeline at the edge of the screen can
 * always be filled from one side. One that can't, in the middle of a spiral, stays visible.
 */
inline Places calc_places(const ScrAreaMap &area_map)
{
  Places places;
  for (const ScrArea &area : area_map.areabase) {
    if (places.size == AREAS_MAX) {
      return {};
    }
    Place &place = places.items[places.size++];
    place.area = &area;
    place.rect = corners_rect(area);
  }
  for (int i = 0; i < places.size; i++) {
    if (!can_hide(*places.items[i].area)) {
      continue;
    }
    for (const Side side : {Side::Above, Side::Below, Side::Left, Side::Right}) {
      if (can_fill(places, places.items[i], side)) {
        fill(places, places.items[i], side);
        break;
      }
    }
  }
  return places;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Shown Areas
 *
 * What was placed last is in #ScrArea.totrct. Not used to calculate anything new.
 * \{ */

/** An empty rectangle, so nothing is found or drawn there. */
inline void mark_hidden(ScrArea &area)
{
  area.totrct = {0, -1, 0, -1};
  area.winx = area.winy = 0;
}

inline bool is_marked_hidden(const ScrArea &area)
{
  return area.totrct.xmin > area.totrct.xmax;
}

/** Like the check of the corners in #BKE_screen_area_map_find_area_xy, for where it is shown. */
inline bool area_contains(const ScrArea &area, const int xy[2])
{
  if (is_marked_hidden(area)) {
    return false;
  }
  const rcti rect = corners_rect(area);
  return BLI_rcti_isect_pt(&rect, xy[0], xy[1]) ||
         BLI_rcti_isect_pt(&area.totrct, xy[0], xy[1]);
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Edges
 * \{ */

/** Whether an edge is inside an editor that is shown over it. */
inline bool edge_is_covered(const Places &places, const ScrEdge &edge)
{
  if (!places.any_hidden) {
    return false;
  }
  const int xmin = std::min(edge.v1->vec.x, edge.v2->vec.x);
  const int xmax = std::max(edge.v1->vec.x, edge.v2->vec.x);
  const int ymin = std::min(edge.v1->vec.y, edge.v2->vec.y);
  const int ymax = std::max(edge.v1->vec.y, edge.v2->vec.y);
  for (int i = 0; i < places.size; i++) {
    const Place &place = places.items[i];
    if (place.hidden) {
      continue;
    }
    if (ymin == ymax ?
            (ymin > place.rect.ymin && ymin < place.rect.ymax &&
             std::min(xmax, place.rect.xmax) > std::max(xmin, place.rect.xmin)) :
            (xmin > place.rect.xmin && xmin < place.rect.xmax &&
             std::min(ymax, place.rect.ymax) > std::max(ymin, place.rect.ymin)))
    {
      return true;
    }
  }
  return false;
}

inline bool is_inside(const rcti &rect, const int x, const int y)
{
  return x > rect.xmin && x < rect.xmax && y > rect.ymin && y < rect.ymax;
}

/**
 * Two editors side by side that both grew over the space have a border there which has no edge.
 * Move a point in the space to where the edge ends. \return false when there is nothing to move.
 *
 * A timeline can also grow over another one before it is hidden itself, so start with the last.
 */
inline bool move_to_edge(const Places &places, int &x, int &y)
{
  bool moved = false;
  for (int i = places.size - 1; i >= 0; i--) {
    const Place &place = places.items[i];
    if (!place.hidden || !is_inside(place.rect, x, y)) {
      continue;
    }
    switch (place.side) {
      case Side::Above:
        y = place.rect.ymax;
        break;
      case Side::Below:
        y = place.rect.ymin;
        break;
      case Side::Left:
        x = place.rect.xmin;
        break;
      case Side::Right:
        x = place.rect.xmax;
        break;
      case Side::None:
        break;
    }
    moved = true;
  }
  if (moved) {
    /* So that moving it again never does anything. */
    for (int i = 0; i < places.size; i++) {
      if (places.items[i].hidden && is_inside(places.items[i].rect, x, y)) {
        return false;
      }
    }
  }
  return moved;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Splitting
 *
 * Splitting uses the corners, but the finger is on what is shown. The part of an editor that covers
 * a hidden timeline can't be split, because the timeline has to fit there again.
 * \{ */

/** From a position in \a from, 0 to 1, to the same position in \a to. */
inline float convert_factor(
    const rcti &from, const rcti &to, const bool vertical_axis, const float factor)
{
  const int from_min = vertical_axis ? from.xmin : from.ymin;
  const int from_max = vertical_axis ? from.xmax : from.ymax;
  const int to_min = vertical_axis ? to.xmin : to.ymin;
  const int to_max = vertical_axis ? to.xmax : to.ymax;
  if (to_max <= to_min) {
    return factor;
  }
  return (float(from_min) + factor * float(from_max - from_min) - float(to_min)) /
         float(to_max - to_min);
}

/** Keep both parts at least \a min_size long. */
inline float clamp_factor(const rcti &rect,
                          const bool vertical_axis,
                          const float factor,
                          const int min_size)
{
  const int size = vertical_axis ? rect.xmax - rect.xmin : rect.ymax - rect.ymin;
  const float min_factor = size > 0 ? float(min_size) / float(size) : 0.5f;
  return min_factor < 0.5f ? std::clamp(factor, min_factor, 1.0f - min_factor) : 0.5f;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Closing and Joining
 * \{ */

/** Whether \a area is one of the editors that are shown over the hidden \a timeline. */
inline bool fills(const Places &places, const ScrArea &area, const ScrArea &timeline)
{
  const Place *place = places.find(&timeline);
  return place && place->hidden && is_beside(place->rect, corners_rect(area), place->side);
}

/**
 * Joining an editor with a neighbor leaves the piece beside a hidden timeline over. On the screen
 * both had the same size there, so nothing should be left. \return the timeline that can take the
 * piece, if \a joined can then be shown over both.
 */
inline const ScrArea *timeline_for_piece(const Places &places,
                                         const ScrArea &piece,
                                         const ScrArea &joined)
{
  const rcti rect = corners_rect(piece);
  for (int i = 0; i < places.size; i++) {
    if (!places.items[i].hidden || places.items[i].area == &piece) {
      continue;
    }
    const rcti timeline = corners_rect(*places.items[i].area);
    const bool same_height = rect.ymin == timeline.ymin && rect.ymax == timeline.ymax &&
                             (rect.xmax == timeline.xmin || rect.xmin == timeline.xmax);
    const bool same_width = rect.xmin == timeline.xmin && rect.xmax == timeline.xmax &&
                            (rect.ymax == timeline.ymin || rect.ymin == timeline.ymax);
    if (!same_height && !same_width) {
      continue;
    }
    /* The layout as it would be with the piece in the timeline. */
    Places after;
    Place *both = nullptr;
    for (int j = 0; j < places.size; j++) {
      if (places.items[j].area == &piece) {
        continue;
      }
      Place &place = after.items[after.size++];
      place.area = places.items[j].area;
      place.rect = corners_rect(*place.area);
      if (j == i) {
        BLI_rcti_union(&place.rect, &rect);
        both = &place;
      }
    }
    for (const Side side : {Side::Above, Side::Below, Side::Left, Side::Right}) {
      if (is_beside(both->rect, corners_rect(joined), side) && can_fill(after, *both, side)) {
        return places.items[i].area;
      }
    }
  }
  return nullptr;
}

/** \} */

}  // namespace character_mode_ios

}  // namespace blender
