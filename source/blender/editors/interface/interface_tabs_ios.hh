/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * Hooks for drawing and handling the iPad tab tiles, see `UI_tabs_ios.hh`.
 */

#pragma once

#include "BLI_build_config.hh"

namespace blender {

struct ARegion;
struct bContext;
struct wmEvent;

namespace ui {

struct Button;

/** Text size of a tab tile relative to normal text. Zero for all other buttons. */
#if OS_IOS
float tab_tile_text_scale_ios(const Button *but);
#else
inline float tab_tile_text_scale_ios(const Button * /*but*/)
{
  return 0.0f;
}
#endif

inline bool tab_tile_is_ios(const Button *but)
{
  return tab_tile_text_scale_ios(but) > 0.0f;
}

#if OS_IOS
/**
 * Handle movement while a tile is pressed.
 *
 * \param is_swipe: Stays true once the press became a swipe.
 * \param last_y: The last handled position of a swipe.
 * \return True when this is a swipe, the tile must not be used then.
 */
bool tab_tile_swipe_ios(const bContext *C,
                        ARegion *region,
                        Button *but,
                        const wmEvent *event,
                        bool *is_swipe,
                        int *last_y);
#endif

}  // namespace ui
}  // namespace blender
