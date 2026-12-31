/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spoutliner
 *
 * iPad sizes of the Outliner: taller rows, wider columns, and when the header has more than one
 * row. Only plain numbers in and out, so the rules can be tested without a window.
 *
 * All sizes are in pixels. "Units" are interface units, one unit is `ui_scale` pixels. At the
 * default iPad scale one unit is about 1.24 points.
 */

#pragma once

#include <algorithm>
#include <cmath>

namespace blender::ed::outliner {

/** Every iPad has two pixels per point. */
constexpr float PIXELS_PER_POINT_IOS = 2.0f;

inline int units_to_pixels_ios(const float units, const float ui_scale)
{
  return int(std::lround(units * ui_scale));
}

/* -------------------------------------------------------------------- */
/** \name Rows
 * \{ */

/** 36 points at the default scale, and never less at a smaller one. */
constexpr float ROW_HEIGHT_UNITS_IOS = 36.0f / 1.2375f;
constexpr float ROW_HEIGHT_POINTS_MIN_IOS = 36.0f;

inline int row_height_ios(const float ui_scale)
{
  return std::max(units_to_pixels_ios(ROW_HEIGHT_UNITS_IOS, ui_scale),
                  int(ROW_HEIGHT_POINTS_MIN_IOS * PIXELS_PER_POINT_IOS));
}

/** \} */

/** The arrow that opens and closes a row, a unit wide on desktop, takes 36 points here. */
inline bool close_toggle_hit_ios(const float x, const float start, const float unit_x, const float ui_scale)
{
  const float extra = std::max(0.0f, (36.0f * PIXELS_PER_POINT_IOS - unit_x) / 2.0f);
  return x > start - extra && x < start + unit_x + std::min(extra, 4.5f * ui_scale);
}

/* -------------------------------------------------------------------- */
/** \name Columns
 * \{ */

constexpr float COLUMN_WIDTH_UNITS_IOS = 30.0f;
constexpr float COLUMN_WIDTH_POINTS_MIN_IOS = 36.0f;
/** Kept free for the name while the columns are wider than on the desktop. */
constexpr float NAME_WIDTH_UNITS_IOS = 90.0f;
/** The three dots on the active row. */
constexpr float MENU_BUTTON_WIDTH_UNITS_IOS = 30.0f;

/**
 * Width of each column of buttons beside the items. With many columns they get narrower, down to
 * the desktop width `unit_x`, so the names keep their room.
 */
inline int column_width_ios(const int region_width,
                            const int columns_num,
                            const int scrollbar_width,
                            const int unit_x,
                            const float ui_scale)
{
  const int width = std::max({units_to_pixels_ios(COLUMN_WIDTH_UNITS_IOS, ui_scale),
                              int(COLUMN_WIDTH_POINTS_MIN_IOS * PIXELS_PER_POINT_IOS),
                              unit_x});
  if (columns_num <= 0) {
    return width;
  }
  const int reserved = scrollbar_width +
                       units_to_pixels_ios(NAME_WIDTH_UNITS_IOS + MENU_BUTTON_WIDTH_UNITS_IOS,
                                           ui_scale);
  return std::clamp((region_width - reserved) / columns_num, unit_x, width);
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Header
 * \{ */

/** About 40 points. */
constexpr float HEADER_ROW_UNITS_IOS = 32.0f;
/** The list must keep this height, otherwise the header is a single row that scrolls sideways. */
constexpr float HEADER_LIST_UNITS_MIN_IOS = 108.0f;
/** Extra height needed for going back to more rows, so it can't flicker at the limit. */
constexpr float HEADER_RETURN_MARGIN_UNITS_IOS = 12.0f;

struct HeaderInputIOS {
  int area_height = 0;
  /** This display mode can be searched. */
  bool has_search = false;
  /** This display mode has controls of its own. */
  bool has_mode_controls = false;
  /** The header has more than one row at the moment. */
  bool was_multi_row = false;
  float ui_scale = 1.0f;
};

/** Number of header rows, one when everything has to be in a single row. */
inline int header_rows_ios(const HeaderInputIOS &input)
{
  const int rows = 1 + int(input.has_search) + int(input.has_mode_controls);
  if (rows == 1) {
    return 1;
  }
  const float needed = rows * HEADER_ROW_UNITS_IOS + HEADER_LIST_UNITS_MIN_IOS +
                       (input.was_multi_row ? 0.0f : HEADER_RETURN_MARGIN_UNITS_IOS);
  return (input.area_height >= units_to_pixels_ios(needed, input.ui_scale)) ? rows : 1;
}

inline int header_height_ios(const int rows, const float ui_scale)
{
  return rows * units_to_pixels_ios(HEADER_ROW_UNITS_IOS, ui_scale);
}

/** \} */

}  // namespace blender::ed::outliner
