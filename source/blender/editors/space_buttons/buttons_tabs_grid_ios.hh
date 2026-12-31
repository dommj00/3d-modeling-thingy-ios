/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spbuttons
 *
 * Rules for the iPad grid of Properties editor tabs: how many rows, how large the tiles are, when
 * the grid scrolls, and when the panel is too small so the usual column of icons is used instead.
 *
 * Only plain numbers in and out, no window, font or drawing, so the rules can be tested on their
 * own. All sizes are in pixels. "Units" are interface units, one unit is `ui_scale` pixels.
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <optional>

#include "BLI_span.hh"
#include "BLI_vector.hh"

namespace blender::ed::buttons {

constexpr int TABS_GRID_COLUMNS = 4;

/* At the default iPad scale one unit is about 1.24 points: 42 is 52 points, 3.2 is 4 points. */
constexpr float TABS_GRID_TILE_HEIGHT_UNITS = 42.0f;
constexpr float TABS_GRID_GAP_UNITS = 3.2f;
/** Free space kept on both sides of the longest name. */
constexpr float TABS_GRID_NAME_PADDING_UNITS = 2.0f;

/** Size of the names relative to normal interface text. The largest one that fits is used. */
constexpr float TABS_GRID_TEXT_SCALE_MAX = 11.0f / 14.0f;
/** Below this size the names are too small to read, so the column of icons is used. */
constexpr float TABS_GRID_TEXT_SCALE_MIN = 0.70f;
/** Going back to the grid needs a bit more room than staying in it, so it can't flicker. */
constexpr float TABS_GRID_TEXT_SCALE_RETURN = 0.73f;

/** Part of the editor's height the grid may use before it scrolls. */
constexpr float TABS_GRID_HEIGHT_FACTOR = 0.5f;
/** Show everything when only slightly more is needed, instead of scrolling by a few pixels. */
constexpr float TABS_GRID_HEIGHT_FACTOR_ALL = 0.55f;
/** Part of a tile left visible at the bottom, to show there is more to scroll to. */
constexpr float TABS_GRID_PEEK_FACTOR = 0.45f;
/** Height always left for the settings below the grid. */
constexpr float TABS_GRID_SETTINGS_MIN_UNITS = 80.0f;
/** Extra height needed for going back to the grid. */
constexpr float TABS_GRID_RETURN_MARGIN_UNITS = 10.0f;

struct TabsGridInput {
  /** Size of the whole editor. */
  int area_width = 0;
  int area_height = 0;
  int header_height = 0;
  /** Number of tiles, including the one for choosing the visible tabs. */
  int cells_num = 0;
  /** Width of the longest name at normal interface text size. */
  int name_width = 0;
  float ui_scale = 1.0f;
  /** The grid is used at the moment. */
  bool was_grid = false;
};

struct TabsGrid {
  /** False when the usual column of icons has to be used. Nothing else is valid then. */
  bool use_grid = false;
  int rows = 0;
  int tile_width = 0;
  int tile_height = 0;
  int gap = 0;
  /** Left edge of the first column. */
  int offset_x = 0;
  float text_scale = 0.0f;
  /** Height of all rows. */
  int content_height = 0;
  /** Height given to the grid. Less than #content_height when it scrolls. */
  int region_height = 0;
};

/** Pixels from the left, and down from the top of the grid. */
struct TabsGridTile {
  int left = 0;
  int right = 0;
  int top = 0;
  int bottom = 0;
};

/** A tab, and its index in the list that also has the separators. */
struct TabsGridCell {
  int value = 0;
  int list_index = 0;
};

inline int tabs_grid_rows(const int cells_num)
{
  return (std::max(cells_num, 1) + TABS_GRID_COLUMNS - 1) / TABS_GRID_COLUMNS;
}

namespace tabs_grid_detail {

inline TabsGrid calc(const TabsGridInput &input)
{
  TabsGrid grid;
  if (input.area_width <= 0 || input.area_height <= 0 || !(input.ui_scale > 0.0f)) {
    return grid;
  }
  const auto to_px = [&](const float units) { return int(std::lround(units * input.ui_scale)); };

  grid.gap = std::max(to_px(TABS_GRID_GAP_UNITS), 1);
  grid.tile_height = to_px(TABS_GRID_TILE_HEIGHT_UNITS);
  grid.rows = tabs_grid_rows(input.cells_num);

  /* The same gap around the grid as between the tiles. */
  const int tiles_width = input.area_width - (TABS_GRID_COLUMNS + 1) * grid.gap;
  grid.tile_width = tiles_width / TABS_GRID_COLUMNS;
  const int name_space = grid.tile_width - 2 * to_px(TABS_GRID_NAME_PADDING_UNITS);
  if (name_space <= 0) {
    return TabsGrid{};
  }
  grid.offset_x = grid.gap + (tiles_width - grid.tile_width * TABS_GRID_COLUMNS) / 2;

  grid.text_scale = TABS_GRID_TEXT_SCALE_MAX;
  if (input.name_width > 0) {
    grid.text_scale = std::min(grid.text_scale, float(name_space) / float(input.name_width));
  }
  if (grid.text_scale < (input.was_grid ? TABS_GRID_TEXT_SCALE_MIN : TABS_GRID_TEXT_SCALE_RETURN))
  {
    return TabsGrid{};
  }

  grid.content_height = grid.rows * (grid.tile_height + grid.gap) + grid.gap;

  /* The settings always keep a usable height. */
  const int available = input.area_height - input.header_height -
                        to_px(TABS_GRID_SETTINGS_MIN_UNITS) -
                        (input.was_grid ? 0 : to_px(TABS_GRID_RETURN_MARGIN_UNITS));
  if (grid.content_height <=
      std::min(available, int(input.area_height * TABS_GRID_HEIGHT_FACTOR_ALL)))
  {
    grid.region_height = grid.content_height;
    grid.use_grid = true;
    return grid;
  }

  /* Full rows, then part of the next one. */
  const int limit = std::min(available, int(input.area_height * TABS_GRID_HEIGHT_FACTOR));
  const int peek = int(std::lround(grid.tile_height * TABS_GRID_PEEK_FACTOR));
  const int full_rows = std::min((limit - grid.gap - peek) / (grid.tile_height + grid.gap),
                                 grid.rows - 1);
  if (limit - grid.gap - peek < 0 || full_rows < 1) {
    /* Not even one row fits. The column of icons can use the whole height. */
    return TabsGrid{};
  }
  grid.region_height = grid.gap + full_rows * (grid.tile_height + grid.gap) + peek;
  grid.use_grid = true;
  return grid;
}

}  // namespace tabs_grid_detail

/** Asking again with the result as #TabsGridInput::was_grid always gives the same result. */
inline TabsGrid tabs_grid_calc(const TabsGridInput &input)
{
  const TabsGrid grid = tabs_grid_detail::calc(input);
  if (!grid.use_grid || input.was_grid) {
    return grid;
  }
  /* The extra room is only needed for going back to the grid, not for its size. */
  TabsGridInput grid_input = input;
  grid_input.was_grid = true;
  return tabs_grid_detail::calc(grid_input);
}

inline TabsGridTile tabs_grid_tile(const TabsGrid &grid, const int cell)
{
  const int column = cell % TABS_GRID_COLUMNS;
  const int row = cell / TABS_GRID_COLUMNS;
  TabsGridTile tile;
  tile.left = grid.offset_x + column * (grid.tile_width + grid.gap);
  tile.right = tile.left + grid.tile_width;
  tile.top = grid.gap + row * (grid.tile_height + grid.gap);
  tile.bottom = tile.top + grid.tile_height;
  return tile;
}

/** The scroll position, kept within what there is to scroll. */
inline int tabs_grid_scroll_clamp(const TabsGrid &grid, const int view_height, const int scroll)
{
  return std::clamp(scroll, 0, std::max(grid.content_height - view_height, 0));
}

/** The scroll position nearest to `scroll` that shows all of the tile. */
inline int tabs_grid_scroll_to_cell(const TabsGrid &grid,
                                    const int view_height,
                                    const int scroll,
                                    const int cell)
{
  const TabsGridTile tile = tabs_grid_tile(grid, cell);
  int result = scroll;
  if (tile.bottom + grid.gap > result + view_height) {
    result = tile.bottom + grid.gap - view_height;
  }
  if (tile.top - grid.gap < result) {
    result = tile.top - grid.gap;
  }
  return tabs_grid_scroll_clamp(grid, view_height, result);
}

/**
 * The tabs that get a tile, in the same order. Separators don't get one, but search results are
 * numbered with the separators included, so the original index is kept.
 */
inline Vector<TabsGridCell> tabs_grid_cells(const Span<int> tabs, const int separator)
{
  Vector<TabsGridCell> cells;
  for (const int i : tabs.index_range()) {
    if (tabs[i] != separator) {
      cells.append({tabs[i], i});
    }
  }
  return cells;
}

inline std::optional<int> tabs_grid_cell_find(const Span<TabsGridCell> cells, const int value)
{
  for (const int i : cells.index_range()) {
    if (cells[i].value == value) {
      return i;
    }
  }
  return std::nullopt;
}

}  // namespace blender::ed::buttons
