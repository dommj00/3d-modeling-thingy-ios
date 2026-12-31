/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * How high menus and pop-overs are on the iPad, and where they go. The menu of a tab tile is beside
 * the tile, moved up or down so all of it is on the screen. All others are below or above what
 * opened them, and never cover it. Only plain numbers, so the rules can be tested without a window.
 */

#pragma once

#include <algorithm>

namespace blender::ui {

/**
 * How far to move a menu from `ymin..ymax` so it is within `low..high`. A menu that is taller than
 * the screen keeps its first entries visible, the rest can be scrolled to.
 */
inline float popup_fit_offset_ios(const float ymin,
                                  const float ymax,
                                  const float low,
                                  const float high)
{
  if (ymax > high || ymax - ymin > high - low) {
    return high - ymax;
  }
  return ymin < low ? low - ymin : 0.0f;
}

/** The part of the screen that a menu may use for as long as it is open. */
struct PopupRangeIOS {
  float low = 0.0f;
  float high = 0.0f;
  /** Above the button, else below it. */
  bool is_above = false;
};

/** Below the button if it fits there, else on the side with the most room. */
inline PopupRangeIOS popup_range_ios(const float button_low,
                                     const float button_high,
                                     const float height,
                                     const float low,
                                     const float high)
{
  const float below = button_low - low;
  if (height <= below || below >= high - button_high) {
    return {low, button_low, false};
  }
  return {button_high, high, true};
}

/** Next to the button, and not higher than the range: the rest can be scrolled to. */
inline void popup_place_in_range_ios(const PopupRangeIOS &range, float &ymin, float &ymax)
{
  const float height = std::min(ymax - ymin, range.high - range.low);
  ymin = range.is_above ? range.low : range.high - height;
  ymax = ymin + height;
}

}  // namespace blender::ui
