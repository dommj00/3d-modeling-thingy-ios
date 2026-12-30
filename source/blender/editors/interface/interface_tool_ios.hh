/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 *
 * iPad tool buttons: icon above the name, and a tappable corner for tool groups.
 */

#pragma once

#include "BLI_build_config.hh"
#include "BLI_rect.hh"
#include "BLI_utildefines.hh"

#include "UI_interface_c.hh"
#include "UI_interface_icons.hh"

#include "interface_intern.hh"

namespace blender::ui {

/** A named tool button or tab tall enough to hold its icon above its name. */
inline bool tool_is_stacked_ios(const Button *but, const rcti *rect)
{
#if OS_IOS
  return but->icon != ICON_NONE && (but_is_tool(but) || but->type == ButtonType::Tab) &&
         !but->drawstr.empty() &&
         BLI_rcti_size_y(rect) >= 2.2f * UI_UNIT_Y / but->block->aspect;
#else
  UNUSED_VARS(but, rect);
  return false;
#endif
}

/** True when a point (in block space) is on the corner arrow of a tool group. */
inline bool tool_group_corner_hit_ios(const Button *but, const float x, const float y)
{
#if OS_IOS
  if (but->hold_func == nullptr || but->drawstr.empty() || !but_is_tool(but)) {
    return false;
  }
  /* Much larger than the drawn arrow, so it is easy to hit with a finger or Pencil. */
  return x >= but->rect.xmax - 0.4f * BLI_rctf_size_x(&but->rect) &&
         x <= but->rect.xmax && y >= but->rect.ymin &&
         y <= but->rect.ymin + 0.45f * BLI_rctf_size_y(&but->rect);
#else
  UNUSED_VARS(but, x, y);
  return false;
#endif
}

}  // namespace blender::ui
