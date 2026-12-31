/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup editorui
 *
 * iPad tab tiles: icon above the name. A tap opens the tab, a swipe scrolls the tiles.
 */

#pragma once

#include <string>

#include "BLI_span.hh"

#include "DNA_vec_types.h"

namespace blender {

struct ARegion;
struct PointerRNA;
struct PropertyRNA;
struct bContext;

namespace ui {

struct Layout;

struct TabTile {
  /** Value of the enum property that is set by this tile. */
  int value = 0;
  int icon = 0;
  std::string name;
  /** Shown in the tooltip, only needed when #name is a shorter version of it. */
  std::string full_name;
  rcti rect = {};
  /** Dimmed, for tabs without a search result. */
  bool dimmed = false;
};

/** Width of a name in pixels at normal interface text size. */
int tab_tile_name_width_ios(const std::string &name);

/**
 * Add a block with a tile for every tab, and one more tile that opens a popover.
 * The rectangles are in the space of the region's view.
 */
void tab_tiles_block_ios(const bContext *C,
                         ARegion *region,
                         PointerRNA *ptr,
                         PropertyRNA *prop,
                         Span<TabTile> tiles,
                         float text_scale,
                         const char *popover_panel,
                         const TabTile &popover_tile);

/**
 * Add the name of the open tab as a title: to `beside` when everything that is in the block so far
 * still fits next to it, or else to `above`.
 */
void tab_title_ios(Layout &above, Layout &beside, const char *name);

/** The name of the open tab of the sidebar, at a fixed place. */
void tab_title_button_ios(Block *block, const char *name, int x, int y, int width, int height);
/** A tab of the sidebar: the icon above the name, on up to two lines, as in the toolbar. */
void button_sidebar_tab_set_ios(Button *but);

}  // namespace ui
}  // namespace blender
