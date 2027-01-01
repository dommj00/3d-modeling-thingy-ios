/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edscr
 *
 * Hooks for the iPad's Character Mode, which hides the timeline without changing the layout. They
 * do nothing on other platforms. The rules are in `BKE_character_mode_ios.hh`.
 */

#pragma once

#include "BLI_build_config.hh"

#include "DNA_screen_types.h"

#include "ED_screen_types.hh"

#include "screen_intern.hh"

namespace blender {

struct bContext;
struct wmWindow;

#if OS_IOS

/** Register `SCREEN_OT_ios_character_mode`. */
void screen_character_mode_operatortypes_ios();

/**
 * Give an area the rectangle where it is shown, before the space for borders is taken off.
 * \return true when it is hidden. It has no size then and nothing else should be placed.
 */
bool screen_character_mode_place_ios(const bScreen *screen, ScrArea *area);
/** Whether it was hidden when the areas were last placed. */
bool screen_character_mode_is_hidden_ios(const ScrArea *area);
/** Instead of initializing a hidden area: end what is running in it. */
void screen_character_mode_area_exit_ios(bContext *C, const wmWindow *win, ScrArea *area);

/** Whether an edge is below an editor that covers a hidden timeline, so it isn't there. */
bool screen_character_mode_edge_is_covered_ios(const ScrAreaMap *area_map, const ScrEdge *edge);
/** Where to look for an edge that the user sees at this place. \return false for nowhere else. */
bool screen_character_mode_edge_point_ios(const ScrAreaMap *area_map, int *x, int *y);

/** The width or height inside the borders that belongs to the layout, not what is shown. */
int screen_character_mode_area_size_ios(const ScrArea *area, eScreenAxis dir_axis);

/** The position of a split, limited to where the layout can be split. */
float screen_character_mode_split_limit_ios(const ScrArea *area, eScreenAxis dir_axis, float fac);
/** From the layout to what is shown, and back. */
float screen_character_mode_split_shown_ios(const ScrArea *area, eScreenAxis dir_axis, float fac);
float screen_character_mode_split_layout_ios(const ScrArea *area, eScreenAxis dir_axis, float fac);
/** The same for an editor that is dropped at a side of \a area. */
void screen_character_mode_dock_limit_ios(const ScrArea *area,
                                          AreaDockTarget *target,
                                          float *factor);
float screen_character_mode_dock_layout_ios(const ScrArea *area,
                                            AreaDockTarget target,
                                            float factor);

/** When \a area is closed: a hidden timeline only takes the space if nothing else can. */
float screen_character_mode_close_alignment_ios(const bScreen *screen,
                                                const ScrArea *area,
                                                const ScrArea *neighbor,
                                                float alignment);
/** The hidden timeline that takes a piece which is left over after joining, or null. */
ScrArea *screen_character_mode_piece_timeline_ios(const bScreen *screen,
                                                  const ScrArea *piece,
                                                  const ScrArea *joined);

#else

inline void screen_character_mode_operatortypes_ios() {}
inline bool screen_character_mode_place_ios(const bScreen * /*screen*/, ScrArea * /*area*/)
{
  return false;
}
inline bool screen_character_mode_is_hidden_ios(const ScrArea * /*area*/)
{
  return false;
}
inline void screen_character_mode_area_exit_ios(bContext * /*C*/,
                                                const wmWindow * /*win*/,
                                                ScrArea * /*area*/)
{
}
inline bool screen_character_mode_edge_is_covered_ios(const ScrAreaMap * /*area_map*/,
                                                      const ScrEdge * /*edge*/)
{
  return false;
}
inline bool screen_character_mode_edge_point_ios(const ScrAreaMap * /*area_map*/,
                                                 int * /*x*/,
                                                 int * /*y*/)
{
  return false;
}
inline int screen_character_mode_area_size_ios(const ScrArea *area, const eScreenAxis dir_axis)
{
  return dir_axis == SCREEN_AXIS_V ? area->winx : area->winy;
}
inline float screen_character_mode_split_limit_ios(const ScrArea * /*area*/,
                                                   eScreenAxis /*dir_axis*/,
                                                   const float fac)
{
  return fac;
}
inline float screen_character_mode_split_shown_ios(const ScrArea * /*area*/,
                                                   eScreenAxis /*dir_axis*/,
                                                   const float fac)
{
  return fac;
}
inline float screen_character_mode_split_layout_ios(const ScrArea * /*area*/,
                                                    eScreenAxis /*dir_axis*/,
                                                    const float fac)
{
  return fac;
}
inline void screen_character_mode_dock_limit_ios(const ScrArea * /*area*/,
                                                 AreaDockTarget * /*target*/,
                                                 float * /*factor*/)
{
}
inline float screen_character_mode_dock_layout_ios(const ScrArea * /*area*/,
                                                   AreaDockTarget /*target*/,
                                                   const float factor)
{
  return factor;
}
inline float screen_character_mode_close_alignment_ios(const bScreen * /*screen*/,
                                                       const ScrArea * /*area*/,
                                                       const ScrArea * /*neighbor*/,
                                                       const float alignment)
{
  return alignment;
}
inline ScrArea *screen_character_mode_piece_timeline_ios(const bScreen * /*screen*/,
                                                         const ScrArea * /*piece*/,
                                                         const ScrArea * /*joined*/)
{
  return nullptr;
}

#endif

}  // namespace blender
