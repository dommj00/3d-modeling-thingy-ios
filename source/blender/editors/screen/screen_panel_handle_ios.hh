/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edscr
 *
 * The iPad layers panel's right edge: it touches the editors beside it, and has a handle to resize
 * the panel with. The hooks do nothing on other platforms.
 */

#pragma once

#include "BLI_build_config.hh"

namespace blender {

struct bContext;
struct bScreen;
struct rctf;
struct rcti;
struct ScrArea;
struct wmEvent;
struct wmWindow;

#if OS_IOS

/** Register `SCREEN_OT_ios_panel_resize`. */
void screen_panel_handle_operatortypes_ios();
/** Call after an area got its borders: takes away the ones along the panel's edge. */
void screen_panel_handle_place_ios(const bScreen *screen, ScrArea *area);
/**
 * Call before an area's border or outline is drawn with \a rect. Along the panel's edge, moves the
 * side of \a rect out and sets \a clip, so neither the line nor the rounded corners are seen there.
 * \return false when the area isn't along that edge.
 */
bool screen_panel_handle_clip_ios(const bScreen *screen,
                                  const ScrArea &area,
                                  rctf *rect,
                                  rcti *clip);
/** Widen a panel saved so narrow that its buttons are cut off. */
void screen_panel_handle_widen_ios(bScreen *screen);
/** Draw the handle over the editors. */
void screen_panel_handle_draw_ios(const wmWindow *win);

#else

inline void screen_panel_handle_place_ios(const bScreen * /*screen*/, ScrArea * /*area*/) {}
inline bool screen_panel_handle_clip_ios(const bScreen * /*screen*/,
                                         const ScrArea & /*area*/,
                                         rctf * /*rect*/,
                                         rcti * /*clip*/)
{
  return false;
}
inline void screen_panel_handle_draw_ios(const wmWindow * /*win*/) {}

#endif /* OS_IOS */

}  // namespace blender
