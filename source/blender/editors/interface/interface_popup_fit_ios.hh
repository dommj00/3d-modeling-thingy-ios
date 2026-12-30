/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * Where the menu of an iPad tab tile goes: beside the tile, moved up or down so all of it is on
 * the screen. Only plain numbers, so the rule can be tested without a window.
 */

#pragma once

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

}  // namespace blender::ui
